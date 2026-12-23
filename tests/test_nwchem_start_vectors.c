// Where a DFT run starts from: the start that the input names, else the
// orbitals of the run before it, else the atoms.

#include "nwchemc.h"
#include "nwchem_test_files.h"

#include <fcntl.h>
#include <math.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <cmocka.h>

#define ORBITAL_FILE "/nwchemc.movecs"
#define OUTPUT_FILE "/start-vectors.out"

// Rank of the process in Global Arrays. Rank 0 prints for NWChem.
extern int GA_Nodeid(void);
// NWChem's flush of a Fortran unit, whose integer kind the build chooses.
extern void util_flush_(const long long *unit);

static const char *g_named_start_blocks_path = NULL;
static const char *g_named_start_config_path = NULL;
static const char *g_default_start_path = NULL;
static const char *g_iteration_limit_path = NULL;

static const int kHydrogen[2] = {1, 1};
static const double kHydrogenAng[6] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.74};

static int setup_nwchem_dirs(void **state) {
  (void)state;
  if (ensure_dir(NWCHEMC_TEST_SCRATCH_DIR) != 0 ||
      ensure_dir(NWCHEMC_TEST_PERMANENT_DIR) != 0 ||
      ensure_dir(NWCHEMC_TEST_SCRATCH_DIR "-config") != 0)
    return 1;
  return ensure_dir(NWCHEMC_TEST_PERMANENT_DIR "-config");
}

static int teardown_nwchem(void **state) {
  (void)state;
  nwchemc_finalize();
  return 0;
}

static void remove_file(const char *path) {
  if (remove(path) != 0 && errno != ENOENT)
    fail_msg("cannot remove %s: %s", path, strerror(errno));
}

static NWChemCSession *open_session(const char *path, int is_config) {
  size_t size = 0;
  unsigned char *message = read_file(path, &size);
  assert_non_null(message);
  NWChemCSession *session = is_config
                                ? nwchemc_session_create_from_config(message, size)
                                : nwchemc_session_create(message, size);
  free(message);
  if (!session)
    fail_msg("no session from %s: %s", path, nwchemc_last_error());
  return session;
}

static double hydrogen_energy(NWChemCSession *session, const char *label) {
  double gradient[6] = {0.0};
  NWChemCResult result = nwchemc_session_energy_gradient(
      session, 2, kHydrogenAng, kHydrogen, gradient);
  if (!result.ok)
    fail_msg("%s failed: %s", label, result.message);
  return result.energy_h;
}

// Energy of the first call of a new session.
static double first_hydrogen_energy(const char *path, int is_config,
                                    const char *label) {
  NWChemCSession *session = open_session(path, is_config);
  const double energy = hydrogen_energy(session, label);
  nwchemc_session_destroy(session);
  return energy;
}

static void assert_same_energy(const char *label, double actual,
                               double expected) {
  if (!(fabs(actual - expected) <= 1.0e-12))
    fail_msg("%s: %.17g Hartree instead of %.17g", label, actual, expected);
}

// H2 in a minimal basis converges at once, and NWChem screens the grid tightly
// from the first iteration only when it starts from orbitals. A start from
// orbitals therefore ends 1.4e-8 Hartree below a start from the atoms, and the
// energy tells where a run started.
static void test_a_named_start_is_used(void **state) {
  (void)state;
  // Without an orbital file the first run starts from the atoms in any case.
  remove_file(NWCHEMC_TEST_PERMANENT_DIR ORBITAL_FILE);
  remove_file(NWCHEMC_TEST_PERMANENT_DIR "-config" ORBITAL_FILE);
  const double expected =
      first_hydrogen_energy(g_named_start_blocks_path, 0, "text blocks");

  // Each run leaves an orbital file. The inputs name the atoms.
  const char *label = "text blocks next to an orbital file";
  assert_same_energy(
      label, first_hydrogen_energy(g_named_start_blocks_path, 0, label),
      expected);
  label = "a configuration";
  assert_same_energy(
      label, first_hydrogen_energy(g_named_start_config_path, 1, label),
      expected);
  label = "a configuration next to an orbital file";
  assert_same_energy(
      label, first_hydrogen_energy(g_named_start_config_path, 1, label),
      expected);
}

static void test_a_session_continues_from_its_orbitals(void **state) {
  (void)state;
  remove_file(NWCHEMC_TEST_PERMANENT_DIR ORBITAL_FILE);

  NWChemCSession *session = open_session(g_default_start_path, 0);
  const double from_atoms = hydrogen_energy(session, "the first call");
  const double continued = hydrogen_energy(session, "the second call");
  nwchemc_session_destroy(session);
  if (!(from_atoms - continued > 1.0e-9))
    fail_msg("the second call has %.17g Hartree, the first %.17g", continued,
             from_atoms);

  // A new session in the same directory starts from the orbital file.
  assert_same_energy(
      "the second call", continued,
      first_hydrogen_energy(g_default_start_path, 0, "a new session"));
}

static int g_terminal = -1;

static void flush_output(void) {
  const long long fortran_stdout = 6;
  util_flush_(&fortran_stdout);
  fflush(stdout);
}

// Sends what rank 0 prints to a file, up to the call of captured_output.
static void capture_output(void) {
  if (GA_Nodeid() != 0)
    return;
  flush_output();
  const int file = open(NWCHEMC_TEST_SCRATCH_DIR OUTPUT_FILE,
                        O_CREAT | O_TRUNC | O_WRONLY, 0666);
  g_terminal = dup(STDOUT_FILENO);
  assert_true(file >= 0 && g_terminal >= 0);
  assert_true(dup2(file, STDOUT_FILENO) >= 0);
  close(file);
}

// The caller frees the text. It is NULL on the ranks that do not print.
static char *captured_output(void) {
  if (GA_Nodeid() != 0)
    return NULL;
  flush_output();
  assert_true(dup2(g_terminal, STDOUT_FILENO) >= 0);
  close(g_terminal);
  size_t size = 0;
  unsigned char *bytes = read_file(NWCHEMC_TEST_SCRATCH_DIR OUTPUT_FILE, &size);
  assert_non_null(bytes);
  char *text = (char *)realloc(bytes, size + 1);
  assert_non_null(text);
  text[size] = '\0';
  return text;
}

static void assert_printed_once(const char *text, const char *line) {
  int count = 0;
  for (const char *at = strstr(text, line); at; at = strstr(at + 1, line))
    ++count;
  if (count != 1)
    fail_msg("NWChem printed \"%s\" %d times", line, count);
}

// The second geometry is the mirror image of the first, so from the atoms both
// converge in the same number of iterations: five, the limit of the input.
// From the orbitals of the first geometry the mirror image takes six, so that
// run fails and the call begins again from the atoms.
static void test_a_failed_gradient_begins_again_from_the_atoms(void **state) {
  (void)state;
  static const int numbers[3] = {8, 1, 1};
  static const double water[9] = {0.0,   0.0, 0.10,  0.0,  0.76,
                                  -0.47, 0.0, -0.76, -0.47};
  double mirrored[9];
  for (int i = 0; i < 9; ++i)
    mirrored[i] = i % 3 == 2 ? -water[i] : water[i];
  double gradient[9] = {0.0};
  remove_file(NWCHEMC_TEST_PERMANENT_DIR ORBITAL_FILE);

  NWChemCSession *session = open_session(g_iteration_limit_path, 0);
  const NWChemCResult first =
      nwchemc_session_energy_gradient(session, 3, water, numbers, gradient);
  if (!first.ok)
    fail_msg("water failed: %s", first.message);

  capture_output();
  const NWChemCResult second =
      nwchemc_session_energy_gradient(session, 3, mirrored, numbers, gradient);
  char *output = captured_output();
  if (!second.ok)
    fail_msg("the mirror image failed: %s", second.message);
  if (output) {
    assert_printed_once(output, "Loading old vectors");
    assert_printed_once(output, "Calculation failed to converge");
    assert_printed_once(output, "Superposition of Atomic Density Guess");
    free(output);
  }
  // The convergence limit of the energy is 1e-6 Hartree.
  if (!(fabs(second.energy_h - first.energy_h) <= 1.0e-6))
    fail_msg("the mirror image has %.17g Hartree instead of %.17g",
             second.energy_h, first.energy_h);
  nwchemc_session_destroy(session);
}

int main(int argc, char **argv) {
  if (argc != 5) {
    fprintf(stderr,
            "usage: %s NAMED_START_BLOCKS_BIN NAMED_START_CONFIG_BIN "
            "DEFAULT_START_BIN ITERATION_LIMIT_BIN\n",
            argv[0]);
    return 2;
  }
  g_named_start_blocks_path = argv[1];
  g_named_start_config_path = argv[2];
  g_default_start_path = argv[3];
  g_iteration_limit_path = argv[4];
  const struct CMUnitTest tests[] = {
      cmocka_unit_test(test_a_named_start_is_used),
      cmocka_unit_test(test_a_session_continues_from_its_orbitals),
      cmocka_unit_test(test_a_failed_gradient_begins_again_from_the_atoms),
  };
  return cmocka_run_group_tests(tests, setup_nwchem_dirs, teardown_nwchem);
}
