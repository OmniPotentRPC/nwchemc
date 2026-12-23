// Where a DFT run starts from: the start that the input names, else the
// orbitals of the run before it, else the atoms.

#include "nwchemc.h"
#include "nwchem_test_files.h"

#include <math.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <cmocka.h>

#define ORBITAL_FILE "/nwchemc.movecs"

static const char *g_named_start_blocks_path = NULL;
static const char *g_named_start_config_path = NULL;
static const char *g_default_start_path = NULL;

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

int main(int argc, char **argv) {
  if (argc != 4) {
    fprintf(stderr,
            "usage: %s NAMED_START_BLOCKS_BIN NAMED_START_CONFIG_BIN "
            "DEFAULT_START_BIN\n",
            argv[0]);
    return 2;
  }
  g_named_start_blocks_path = argv[1];
  g_named_start_config_path = argv[2];
  g_default_start_path = argv[3];
  const struct CMUnitTest tests[] = {
      cmocka_unit_test(test_a_named_start_is_used),
      cmocka_unit_test(test_a_session_continues_from_its_orbitals),
  };
  return cmocka_run_group_tests(tests, setup_nwchem_dirs, teardown_nwchem);
}
