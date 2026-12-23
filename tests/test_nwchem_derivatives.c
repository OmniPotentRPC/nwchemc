// NWChem's Hessian against central differences of its gradient.

#include "nwchem_test_files.h"
#include "nwchemc.h"

#include <math.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <cmocka.h>

#include "params_messages.h"

enum { N_ATOMS = 3, N_COORDS = 3 * N_ATOMS };

// Water in a general orientation, so that no element vanishes by symmetry.
static const int kWater[N_ATOMS] = {8, 1, 1};
static const double kWaterAng[N_COORDS] = {0.01,  -0.02, 0.10,  0.31, 0.74,
                                           -0.40, -0.24, -0.74, -0.47};

// The factor of NWChem's geometry module. It differs from today's value by
// 7e-8, which a closed form in the distances would show.
static const double kAngstromToBohr = 1.88972598858;

static const char kThresholds[] =
    "scf\n  thresh 1e-9\n  tol2e 1e-13\nend\nset cphf:thresh double 1d-9";

// Errors of single values with these thresholds. An energy has an error of the
// second order in the orbitals and keeps that of the integrals. A gradient has
// one of the first order: the orbital gradient of 1e-9 times an operator of the
// size 10 for a force on oxygen.
static const double kEnergyError = 1.0e-10;
static const double kGradientError = 1.0e-8;
// NWChem's own differences of gradients have a step of 0.001 Bohr. Its square
// times a sixth of the fourth derivative of the energy adds less than 1e-6.
static const double kHessianError = 1.1e-5;

// What the input of a Hartree-Fock calculation has in addition.
struct setting {
  const char *text;
  int n_charges;
  double (*charges)[4];
};

static const struct setting kFreeWater = {0};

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

static unsigned char *water_message(const struct setting *setting,
                                    size_t *size) {
  char text[512];
  const int length = snprintf(text, sizeof(text), "%s\n%s\n", kThresholds,
                              setting->text ? setting->text : "");
  assert_true(length > 0 && (size_t)length < sizeof(text));
  const struct test_params params = {
      .basis = "6-31g",
      .theory = "scf",
      .scf_type = "rhf",
      .task = "gradient",
      .scratch_dir = NWCHEMC_TEST_SCRATCH_DIR,
      .permanent_dir = NWCHEMC_TEST_PERMANENT_DIR,
      .input_text = text,
      .n_charges = setting->n_charges,
      .charges = setting->charges,
  };
  return make_params_message(&params, size);
}

static double energy_of(NWChemCResult result, unsigned char *message,
                        const char *call) {
  free(message);
  if (!result.ok)
    fail_msg("%s: %s", call, result.message);
  return result.energy_h;
}

static double energy_at(const struct setting *setting, const double *x) {
  size_t size = 0;
  unsigned char *message = water_message(setting, &size);
  return energy_of(nwchemc_energy(N_ATOMS, x, kWater, message, size), message,
                   "nwchemc_energy");
}

static double gradient_at(const struct setting *setting, const double *x,
                          double *gradient) {
  size_t size = 0;
  unsigned char *message = water_message(setting, &size);
  return energy_of(
      nwchemc_energy_gradient(N_ATOMS, x, kWater, message, size, gradient),
      message, "nwchemc_energy_gradient");
}

static double hessian_at(const struct setting *setting, const double *x,
                         double *hessian) {
  size_t size = 0;
  unsigned char *message = water_message(setting, &size);
  return energy_of(nwchemc_hessian(N_ATOMS, x, kWater, message, size, hessian),
                   message, "nwchemc_hessian");
}

static const double kStepBohr = 0.01;
// Values belong to these multiples of the step.
static const double kSteps[4] = {1.0, -1.0, 2.0, -2.0};

static void move(double *x, int coordinate, int step) {
  memcpy(x, kWaterAng, sizeof(kWaterAng));
  x[coordinate] += kSteps[step] * kStepBohr / kAngstromToBohr;
}

struct slope {
  double value;
  double error;
};

// Central differences D(h) and D(2h) are off by c h^2 and 4 c h^2, so that
// (4 D(h) - D(2h)) / 3 has no error of this order. |D(h) - D(2h)| / 3 is the
// error of D(h), and more than what is left in the combination. An error e of
// the values adds at most (4 e / h + e / (2 h)) / 3 = 1.5 e / h.
static struct slope slope_of(const double value[4], double value_error) {
  const double h = kStepBohr;
  const double d1 = (value[0] - value[1]) / (2.0 * h);
  const double d2 = (value[2] - value[3]) / (4.0 * h);
  const struct slope slope = {(4.0 * d1 - d2) / 3.0,
                              fabs(d1 - d2) / 3.0 + 1.5 * value_error / h};
  return slope;
}

struct worst {
  double difference;
  double allowed;
};

static void compare(struct worst *worst, double value, struct slope slope,
                    double value_error, const char *what, int row, int column) {
  const double difference = fabs(value - slope.value);
  const double allowed = slope.error + value_error;
  if (difference > allowed)
    fail_msg("%s %d %d is %.10f, the differences give %.10f, allowed %.1e",
             what, row, column, value, slope.value, allowed);
  if (difference >= worst->difference) {
    worst->difference = difference;
    worst->allowed = allowed;
  }
}

static void report(const char *what, struct worst worst) {
  print_message("%s: largest difference %.1e, allowed there %.1e\n", what,
                worst.difference, worst.allowed);
}

// The gradients may come from another setting that describes the same molecule.
static void check_hessian(const struct setting *setting,
                          const struct setting *gradients_of) {
  double hessian[N_COORDS * N_COORDS] = {0.0};
  const double energy = hessian_at(setting, kWaterAng, hessian);
  assert_true(fabs(energy - energy_at(setting, kWaterAng)) < kEnergyError);
  struct worst worst = {0.0, 0.0};
  for (int column = 0; column < N_COORDS; ++column) {
    double gradients[4][N_COORDS];
    for (int k = 0; k < 4; ++k) {
      double x[N_COORDS];
      move(x, column, k);
      gradient_at(gradients_of, x, gradients[k]);
    }
    for (int row = 0; row < N_COORDS; ++row) {
      const double values[4] = {gradients[0][row], gradients[1][row],
                                gradients[2][row], gradients[3][row]};
      compare(&worst, hessian[row * N_COORDS + column],
              slope_of(values, kGradientError), kHessianError, "Hessian", row,
              column);
    }
  }
  report("Hessian", worst);
}

// NWChem's last gradient belongs to a displaced geometry. The energy that
// comes with the Hessian does not.
// "task:numerical" makes NWChem take differences of energies for a gradient
// too, so the gradients come from the same method without it.
static void test_hessian_from_differences_of_nwchem(void **state) {
  (void)state;
  const struct setting numerical = {.text =
                                        "set task:numerical logical .true."};
  check_hessian(&numerical, &kFreeWater);
}

int main(void) {
  const struct CMUnitTest tests[] = {
      cmocka_unit_test(test_hessian_from_differences_of_nwchem),
  };
  return cmocka_run_group_tests(tests, setup_nwchem_dirs, teardown_nwchem);
}
