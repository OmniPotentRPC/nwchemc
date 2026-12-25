// The electronic state that a calculation runs in, and that of the orbitals it
// starts from.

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

// From NWChem 7.3.1, each in an empty directory.
static const double kWaterTriplet = -75.728184;
static const double kDicationSinglet = -74.545722;
static const double kDicationTriplet = -74.636393;
static const double kCH2Uhf = -38.909296;
static const double kCH2Rohf = -38.903645;
static const double kCH2SingletPbe0 = -39.021688;
static const double kEnergyError = 2.0e-6;

static const int kWater[3] = {8, 1, 1};
static const double kWaterAng[9] = {0.0,     0.0, 0.1173,  0.0,    0.7572,
                                    -0.4692, 0.0, -0.7672, -0.4692};
static const int kCH2[3] = {6, 1, 1};
static const double kCH2Ang[9] = {0.0,  0.0, 0.0,   0.0, 0.99,
                                  0.33, 0.0, -0.99, 0.33};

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

static struct test_params hartree_fock(const char *scf_type, int multiplicity) {
  const struct test_params params = {
      .basis = "6-31g",
      .theory = "scf",
      .scf_type = scf_type,
      .task = "energy",
      .multiplicity = multiplicity,
      .scratch_dir = NWCHEMC_TEST_SCRATCH_DIR,
      .permanent_dir = NWCHEMC_TEST_PERMANENT_DIR,
  };
  return params;
}

static NWChemCResult energy_of(const double *positions, const int *numbers,
                               const struct test_params *params) {
  size_t size = 0;
  unsigned char *message = make_params_message(params, &size);
  const NWChemCResult result =
      nwchemc_energy(3, positions, numbers, message, size);
  free(message);
  return result;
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

static NWChemCResult water(int charge, int multiplicity, const char *text) {
  struct test_params params = hartree_fock("uhf", multiplicity);
  params.input_text = text;
  size_t size = 0, input_size = 0;
  unsigned char *message = make_params_message(&params, &size);
  NWChemCSession *session = nwchemc_session_create(message, size);
  free(message);
  assert_non_null(session);
  unsigned char *input = make_force_input_message(
      3, kWaterAng, kWater, charge, multiplicity, &input_size);
  const NWChemCResult result =
      nwchemc_session_calculate_energy(session, input, input_size);
  free(input);
  nwchemc_session_destroy(session);
  return result;
}

// From the orbitals of the triplet the singlet converges to -74.576278.
static void test_a_state_after_another(void **state) {
  (void)state;
  assert_energy("triplet", water(0, 3, NULL), kWaterTriplet);
  assert_energy("singlet with charge 2", water(2, 1, NULL), kDicationSinglet);
}

// Two iterations are enough from converged orbitals and not from the atoms.
static void test_the_same_state_starts_from_its_orbitals(void **state) {
  (void)state;
  static const char *const text = "scf\n  maxiter 2\nend";
  assert_energy("triplet", water(2, 3, NULL), kDicationTriplet);
  assert_energy("triplet again", water(2, 3, text), kDicationTriplet);
  assert_false(water(2, 1, text).ok);
}

static void test_the_requested_wavefunction(void **state) {
  (void)state;
  static const struct {
    const char *what;
    const char *scf_type;
    const char *stanza;
    const char *text;
    double expected;
  } cases[] = {
      {"no request", "rhf", NULL, NULL, kCH2Rohf},
      {"scf stanza", "rhf", "uhf", NULL, kCH2Uhf},
      {"input block", "rhf", NULL, "scf\n  uhf\nend", kCH2Uhf},
      {"the same twice", "uhf", "UHF", NULL, kCH2Uhf},
  };
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
    struct test_params params = hartree_fock(cases[i].scf_type, 3);
    params.wavefunction_type = cases[i].stanza;
    params.input_text = cases[i].text;
    assert_energy(cases[i].what, energy_of(kCH2Ang, kCH2, &params),
                  cases[i].expected);
  }
}

static void test_two_wavefunctions(void **state) {
  (void)state;
  static const struct {
    const char *scf_type;
    const char *stanza;
    const char *text;
  } cases[] = {
      {"uhf", "rohf", NULL},
      {"uhf", NULL, "scf\n  rohf\nend"},
      {"rhf", "uhf", "scf\n  rohf\nend"},
  };
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
    struct test_params params = hartree_fock(cases[i].scf_type, 3);
    params.wavefunction_type = cases[i].stanza;
    params.input_text = cases[i].text;
    const NWChemCResult result = energy_of(kCH2Ang, kCH2, &params);
    assert_false(result.ok);
    if (!strstr(result.message, "two wavefunction types"))
      fail_msg("case %zu: %s", i, result.message);
  }
}

static void test_a_singlet_gradient_with_odft(void **state) {
  (void)state;
  struct test_params params = hartree_fock("pbe0", 1);
  params.theory = "dft";
  params.odft = 1;
  params.task = "gradient";
  size_t size = 0;
  unsigned char *message = make_params_message(&params, &size);
  double gradient[9] = {0.0};
  const NWChemCResult result =
      nwchemc_energy_gradient(3, kCH2Ang, kCH2, message, size, gradient);
  free(message);
  assert_energy("odft", result, kCH2SingletPbe0);
}

static void test_plane_waves(void **state) {
  (void)state;
  static const struct {
    const char *theory;
    int multiplicity;
    double expected;
  } cases[] = {
      {"pspw", 1, -6.616747},
      {"pspw", 3, -6.665732},
      {"pspw", 1, -6.616747},
      {"band", 3, -6.665732},
  };
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
    struct test_params params = hartree_fock("rhf", cases[i].multiplicity);
    params.theory = cases[i].theory;
    params.input_text = "nwpw\n  simulation_cell\n    SC 12.0\n  end\n"
                        "  cutoff 15.0\n  ewald_ncut 1\nend";
    const NWChemCResult result = energy_of(kCH2Ang, kCH2, &params);
    if (!result.ok && strstr(result.message, "is not in this build")) {
      print_message("%s\n", result.message);
      skip();
    }
    assert_energy(cases[i].theory, result, cases[i].expected);
  }
}

int main(void) {
  const struct CMUnitTest tests[] = {
      cmocka_unit_test(test_a_state_after_another),
      cmocka_unit_test(test_the_same_state_starts_from_its_orbitals),
      cmocka_unit_test(test_the_requested_wavefunction),
      cmocka_unit_test(test_two_wavefunctions),
      cmocka_unit_test(test_a_singlet_gradient_with_odft),
      cmocka_unit_test(test_plane_waves),
  };
  return cmocka_run_group_tests(tests, setup_nwchem_dirs, teardown_nwchem);
}
