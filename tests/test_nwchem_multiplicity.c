// The multiplicity of a Hartree-Fock calculation.

#include "nwchem_test_files.h"
#include "nwchemc.h"

#include <math.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <cmocka.h>

#include "params_messages.h"

// Methylene in 6-31G, from NWChem 7.3.1 on its own.
static const double kSinglet = -38.826578;
static const double kTripletUhf = -38.909296;
static const double kTripletRohf = -38.903645;
static const double kEnergyError = 2.0e-6;

static const int kCH2[3] = {6, 1, 1};
static const double kCH2Ang[9] = {0.0,  0.0, 0.0,   0.0, 0.99,
                                  0.33, 0.0, -0.99, 0.33};
// The mirror image has the same energy, and NWChem has to compute it anew.
static const double kMirroredAng[9] = {0.0,   0.0, 0.0,   0.0, 0.99,
                                       -0.33, 0.0, -0.99, -0.33};

static int setup_nwchem_dirs(void **state) {
  (void)state;
  if (ensure_dir(NWCHEMC_TEST_SCRATCH_DIR) != 0)
    return 1;
  return ensure_dir(NWCHEMC_TEST_PERMANENT_DIR);
}

static int teardown_nwchem(void **state) {
  (void)state;
  nwchemc_finalize();
  return 0;
}

static unsigned char *params_for(const char *scf_type, int multiplicity,
                                 const char *text, size_t *size) {
  const struct test_params params = {
      .basis = "6-31g",
      .theory = "scf",
      .scf_type = scf_type,
      .task = "gradient",
      .multiplicity = multiplicity,
      .scratch_dir = NWCHEMC_TEST_SCRATCH_DIR,
      .permanent_dir = NWCHEMC_TEST_PERMANENT_DIR,
      .input_text = text,
  };
  return make_params_message(&params, size);
}

static void assert_energy(const char *what, NWChemCResult result,
                          double expected) {
  if (!result.ok)
    fail_msg("%s: %s", what, result.message);
  print_message("%s: %.9f\n", what, result.energy_h);
  if (!(fabs(result.energy_h - expected) < kEnergyError))
    fail_msg("%s: %.9f Hartree instead of %.9f", what, result.energy_h,
             expected);
}

static void test_methylene(void **state) {
  (void)state;
  static const struct {
    const char *what;
    const char *scf_type;
    int multiplicity;
    const char *text;
    double expected;
  } cases[] = {
      {"singlet", "rhf", 1, NULL, kSinglet},
      {"triplet, UHF", "uhf", 3, NULL, kTripletUhf},
      {"triplet, ROHF", "rohf", 3, NULL, kTripletRohf},
      {"triplet, RHF", "rhf", 3, NULL, kTripletRohf},
      {"nopen of the input", "uhf", 1, "scf\n  nopen 2\nend", kTripletUhf},
      {"multiplicity over nopen", "uhf", 3, "scf\n  nopen 0\nend", kTripletUhf},
  };
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
    size_t size = 0;
    unsigned char *params = params_for(cases[i].scf_type, cases[i].multiplicity,
                                       cases[i].text, &size);
    double gradient[9] = {0.0};
    assert_energy(cases[i].what, nwchemc_energy(3, kCH2Ang, kCH2, params, size),
                  cases[i].expected);
    assert_energy(
        cases[i].what,
        nwchemc_energy_gradient(3, kCH2Ang, kCH2, params, size, gradient),
        cases[i].expected);
    free(params);
  }
}

// NWChem ends the process when the open shells do not fit the electrons.
static void test_an_odd_number_of_electrons(void **state) {
  (void)state;
  static const int numbers[3] = {1, 1, 1};
  static const double positions[9] = {-0.93, 0.0, 0.0,  0.0, 0.0,
                                      0.0,   0.95, 0.0, 0.0};
  size_t size = 0;
  unsigned char *params = params_for("uhf", 2, NULL, &size);
  double gradient[9] = {0.0};
  assert_energy(
      "H3 doublet",
      nwchemc_energy_gradient(3, positions, numbers, params, size, gradient),
      -1.596506);
  free(params);
}

// The SCF module leaves the open shells of its last run in the database.
static void test_a_singlet_after_a_triplet_in_one_session(void **state) {
  (void)state;
  size_t size = 0;
  unsigned char *params = params_for("rhf", 1, NULL, &size);
  NWChemCSession *session = nwchemc_session_create(params, size);
  free(params);
  assert_non_null(session);
  unsigned char *input =
      make_force_input_message(3, kCH2Ang, kCH2, 0, 3, &size);
  assert_energy("triplet", nwchemc_session_calculate_energy(session, input, size),
                kTripletRohf);
  free(input);
  input = make_force_input_message(3, kMirroredAng, kCH2, 0, 1, &size);
  assert_energy("singlet after it",
                nwchemc_session_calculate_energy(session, input, size),
                kSinglet);
  free(input);
  nwchemc_session_destroy(session);
}

int main(void) {
  const struct CMUnitTest tests[] = {
      cmocka_unit_test(test_methylene),
      cmocka_unit_test(test_an_odd_number_of_electrons),
      cmocka_unit_test(test_a_singlet_after_a_triplet_in_one_session),
  };
  return cmocka_run_group_tests(tests, setup_nwchem_dirs, teardown_nwchem);
}
