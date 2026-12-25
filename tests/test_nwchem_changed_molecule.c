// A call computes the molecule, the charge and the multiplicity that it is
// given, whatever the call before it computed.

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

// NWChem 7.3.1 on its own, in 6-31G.
static const double kHydrogenFluoride = -99.983425;
static const double kLithiumHydride = -7.979322;
static const double kWater = -75.983987;
static const double kWaterDication = -74.545722;
static const double kEnergyError = 2.0e-6;
static const double kGradientError = 1.0e-5;

static const int kHF[2] = {9, 1};
static const double kHFAng[6] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.92};
static const int kLiH[2] = {3, 1};
static const double kLiHAng[6] = {0.0, 0.0, 0.0, 0.0, 0.0, 1.6};
static const int kH2O[3] = {8, 1, 1};
static const double kH2OAng[9] = {0.0,     0.0, 0.1173,  0.0,    0.7572,
                                  -0.4692, 0.0, -0.7672, -0.4692};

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

static unsigned char *params_for(const char *theory, const char *scf_type,
                                 size_t *size) {
  const struct test_params params = {
      .basis = "6-31g",
      .theory = theory,
      .scf_type = scf_type,
      .task = "gradient",
      .scratch_dir = NWCHEMC_TEST_SCRATCH_DIR,
      .permanent_dir = NWCHEMC_TEST_PERMANENT_DIR,
  };
  return make_params_message(&params, size);
}

static double energy_of(NWChemCResult result) {
  if (!result.ok)
    fail_msg("the call failed: %s", result.message);
  return result.energy_h;
}

static void assert_energy(const char *what, double energy, double expected) {
  print_message("%s: %.9f\n", what, energy);
  if (!(fabs(energy - expected) < kEnergyError))
    fail_msg("%s: %.9f Hartree instead of %.9f", what, energy, expected);
}

// The unchanged parameters let the second call skip the setup of the method.
static void test_another_molecule_of_the_same_size(void **state) {
  (void)state;
  size_t size = 0;
  unsigned char *params = params_for("scf", "rhf", &size);
  double alone[6] = {0.0};
  double after[6] = {0.0};
  assert_energy("LiH",
                energy_of(nwchemc_energy_gradient(2, kLiHAng, kLiH, params,
                                                  size, alone)),
                kLithiumHydride);
  assert_energy("HF after LiH",
                energy_of(nwchemc_energy_gradient(2, kHFAng, kHF, params, size,
                                                  after)),
                kHydrogenFluoride);
  assert_energy("LiH after HF",
                energy_of(nwchemc_energy_gradient(2, kLiHAng, kLiH, params,
                                                  size, after)),
                kLithiumHydride);
  for (int i = 0; i < 6; ++i)
    assert_true(fabs(after[i] - alone[i]) < kGradientError);
  assert_energy("HF, energy only",
                energy_of(nwchemc_energy(2, kHFAng, kHF, params, size)),
                kHydrogenFluoride);
  free(params);
}

typedef double (*water_call)(NWChemCSession *session, const void *input,
                             size_t size);

static double gradient_call(NWChemCSession *session, const void *input,
                            size_t size) {
  double gradient[9] = {0.0};
  return energy_of(
      nwchemc_session_calculate_gradient(session, input, size, gradient, 9));
}

static double energy_call(NWChemCSession *session, const void *input,
                          size_t size) {
  return energy_of(nwchemc_session_calculate_energy(session, input, size));
}

static double water(NWChemCSession *session, water_call call, int charge,
                    int multiplicity) {
  size_t size = 0;
  unsigned char *input = make_force_input_message(3, kH2OAng, kH2O, charge,
                                                  multiplicity, &size);
  const double energy = call(session, input, size);
  free(input);
  return energy;
}

static NWChemCSession *open_session(const char *theory, const char *scf_type) {
  size_t size = 0;
  unsigned char *params = params_for(theory, scf_type, &size);
  NWChemCSession *session = nwchemc_session_create(params, size);
  free(params);
  assert_non_null(session);
  return session;
}

// The geometry stays the same, so that NWChem takes the orbitals of the call
// before as converged unless it learns of the change.
static void test_another_charge_in_one_session(void **state) {
  (void)state;
  static const water_call calls[] = {gradient_call, energy_call};
  for (size_t first = 0; first < 2; ++first)
    for (size_t second = 0; second < 2; ++second) {
      NWChemCSession *session = open_session("scf", "rhf");
      assert_energy("water", water(session, calls[first], 0, 1), kWater);
      assert_energy("water 2+", water(session, calls[second], 2, 1),
                    kWaterDication);
      assert_energy("water again", water(session, calls[first], 0, 1), kWater);
      nwchemc_session_destroy(session);
    }
}

static void test_another_multiplicity_in_one_session(void **state) {
  (void)state;
  static const water_call calls[] = {gradient_call, energy_call};
  NWChemCSession *session = open_session("dft", "pbe0");
  const double triplet = water(session, gradient_call, 0, 3);
  nwchemc_session_destroy(session);
  for (size_t i = 0; i < 2; ++i) {
    session = open_session("dft", "pbe0");
    const double singlet = water(session, calls[i], 0, 1);
    assert_true(triplet - singlet > 0.1);
    assert_energy("triplet after singlet", water(session, calls[i], 0, 3),
                  triplet);
    nwchemc_session_destroy(session);
  }
}

int main(void) {
  const struct CMUnitTest tests[] = {
      cmocka_unit_test(test_another_molecule_of_the_same_size),
      cmocka_unit_test(test_another_charge_in_one_session),
      cmocka_unit_test(test_another_multiplicity_in_one_session),
  };
  return cmocka_run_group_tests(tests, setup_nwchem_dirs, teardown_nwchem);
}
