// NWChem's gradient and Hessian against central differences of its energy and
// its gradient. Point charges and constraints of the input have to act in every
// call.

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
  // "scf" when NULL.
  const char *theory;
  // "rhf" when NULL.
  const char *scf_type;
  const char *text;
  // 1 when 0.
  int multiplicity;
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
      .theory = setting->theory ? setting->theory : "scf",
      .scf_type = setting->scf_type ? setting->scf_type : "rhf",
      .task = "gradient",
      .multiplicity = setting->multiplicity,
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

static double analytic_hessian_at(const struct setting *setting,
                                  const double *x, double *hessian) {
  size_t size = 0;
  unsigned char *message = water_message(setting, &size);
  return energy_of(
      nwchemc_analytic_hessian(N_ATOMS, x, kWater, message, size, hessian),
      message, "nwchemc_analytic_hessian");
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

static void check_gradient(const struct setting *setting) {
  double gradient[N_COORDS] = {0.0};
  const double energy = gradient_at(setting, kWaterAng, gradient);
  assert_true(fabs(energy - energy_at(setting, kWaterAng)) < kEnergyError);
  struct worst worst = {0.0, 0.0};
  for (int i = 0; i < N_COORDS; ++i) {
    double energies[4];
    for (int k = 0; k < 4; ++k) {
      double x[N_COORDS];
      move(x, i, k);
      energies[k] = energy_at(setting, x);
    }
    compare(&worst, gradient[i], slope_of(energies, kEnergyError),
            kGradientError, "gradient", i, 0);
  }
  report("gradient", worst);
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

static void test_analytic_hessian_is_that_of_the_gradients(void **state) {
  (void)state;
  double analytic[N_COORDS * N_COORDS] = {0.0};
  double hessian[N_COORDS * N_COORDS] = {0.0};
  const double energy = analytic_hessian_at(&kFreeWater, kWaterAng, analytic);
  assert_true(fabs(energy - energy_at(&kFreeWater, kWaterAng)) < kEnergyError);
  check_hessian(&kFreeWater, &kFreeWater);
  hessian_at(&kFreeWater, kWaterAng, hessian);
  for (int i = 0; i < N_COORDS * N_COORDS; ++i)
    assert_true(fabs(analytic[i] - hessian[i]) < kHessianError);
}

// NWChem ends the process for most of these functionals, so this
// test also shows that no calculation starts.
static void test_methods_without_an_analytic_hessian(void **state) {
  (void)state;
  double charge[1][4] = {{0.4, -0.3, 2.6, 0.5}};
  const struct {
    struct setting setting;
    const char *reason;
  } refused[] = {
      {{.theory = "mp2"}, "theory mp2"},
      {{.theory = "ccsd"}, "theory ccsd"},
      {{.text = "set task:numerical logical .true."}, "numerical Hessian"},
      {{.scf_type = "rohf"}, "ROHF"},
      {{.n_charges = 1, .charges = charge}, "point charges"},
      {{.text = "constraints\n  spring bond 1 2 0.05 1.5\nend"},
       "constraint springs"},
      {{.text = "cosmo\n  dielec 78.4\nend"}, "COSMO"},
      {{.theory = "dft", .text = "dft\n  xc ft97\nend"},
       "FT97"},
      {{.theory = "dft", .text = "dft\n  xc bop\nend"}, "OP "},
      {{.theory = "dft", .text = "dft\n  xc pbeop\nend"}, "OP "},
      {{.theory = "dft", .text = "dft\n  xc optx lyp\nend"}, "OPTX"},
      {{.theory = "dft", .text = "dft\n  xc optc\nend"}, "OPTC"},
      {{.theory = "dft", .text = "dft\n  xc sogga\nend"}, "SOGGA"},
      {{.theory = "dft", .text = "dft\n  xc xpbe96 cvpbe09\nend"},
       "CVPBE09"},
      {{.theory = "dft",
        .multiplicity = 3,
        .text = "dft\n  xc xperdew91 perdew91\nend"},
       "PERDEW91"},
      {{.theory = "dft",
        .multiplicity = 3,
        .text = "dft\n  xc slater vwn_3\nend"},
       "VWN_3"},
      {{.theory = "dft",
        .multiplicity = 3,
        .text = "dft\n  xc ssb-d\nend"},
       "SSB-D"},
      {{.theory = "dft", .text = "dft\n  xc becke86b perdew91\nend"},
       "B86b"},
      {{.theory = "dft", .text = "dft\n  xc m06-L\nend"}, "meta-GGA"},
      {{.theory = "dft",
        .text = "dft\n  xc xcamb88 1.00 lyp 0.81 vwn_5 0.19 hfexch 1.00\n"
                "  cam 0.33 cam_alpha 0.19 cam_beta 0.46\nend"},
       "range-separated"},
      {{.theory = "dft", .text = "dft\n  xc pbe0\n  smear 0.01\nend"},
       "smearing"},
      {{.theory = "dft", .text = "dft\n  xc pbe0\n  rodft\nend"},
       "restricted open-shell"},
  };
  for (size_t i = 0; i < sizeof(refused) / sizeof(refused[0]); ++i) {
    double hessian[N_COORDS * N_COORDS] = {0.0};
    size_t size = 0;
    unsigned char *message = water_message(&refused[i].setting, &size);
    const NWChemCResult result = nwchemc_analytic_hessian(
        N_ATOMS, kWaterAng, kWater, message, size, hessian);
    free(message);
    print_message("%s\n", result.message);
    assert_int_equal(result.ok, 0);
    assert_ptr_equal(strstr(result.message, "no analytic Hessian: "),
                     result.message);
    if (!strstr(result.message, refused[i].reason))
      fail_msg("no \"%s\" in the reason", refused[i].reason);
  }
}

// A term that is wrong for open shells only is no reason to refuse others.
static void test_open_shell_functionals_with_an_analytic_hessian(void **state) {
  (void)state;
  double hessian[N_COORDS * N_COORDS] = {0.0};
  const struct setting triplet = {
      .theory = "dft", .multiplicity = 3, .text = "dft\n  xc pbe96\nend"};
  analytic_hessian_at(&triplet, kWaterAng, hessian);
  const struct setting closed = {.theory = "dft",
                                 .text = "dft\n  xc xperdew91 perdew91\nend"};
  analytic_hessian_at(&closed, kWaterAng, hessian);
}

// NWChem keeps the functional of its last DFT calculation, and its response
// equations took a Hartree-Fock calculation after it for DFT.
static void test_hartree_fock_hessian_after_dft(void **state) {
  (void)state;
  const struct setting dft = {.theory = "dft", .text = "dft\n  xc pbe0\nend"};
  double hartree_fock[N_COORDS * N_COORDS] = {0.0};
  double after_dft[N_COORDS * N_COORDS] = {0.0};
  double gradient[N_COORDS] = {0.0};
  analytic_hessian_at(&kFreeWater, kWaterAng, hartree_fock);
  gradient_at(&dft, kWaterAng, gradient);
  analytic_hessian_at(&kFreeWater, kWaterAng, after_dft);
  for (int i = 0; i < N_COORDS * N_COORDS; ++i)
    assert_true(fabs(after_dft[i] - hartree_fock[i]) < kHessianError);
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

// The text of this bq stanza has about 7000 characters. The only charge that
// is not zero stands in the last line.
static void test_the_last_charge_of_a_long_list_counts(void **state) {
  (void)state;
  enum { N_ZERO = 100 };
  double charges[N_ZERO + 1][4] = {{0.0}};
  for (int i = 0; i < N_ZERO; ++i) {
    charges[i][0] = 5.0 + i / 3.0;
    charges[i][1] = 5.0 + i / 7.0;
    charges[i][2] = 5.0 + i / 11.0;
  }
  charges[N_ZERO][2] = 3.0;
  charges[N_ZERO][3] = 0.5;
  const struct setting one = {.n_charges = 1, .charges = &charges[N_ZERO]};
  const struct setting many = {.n_charges = N_ZERO + 1, .charges = charges};
  const double energy = energy_at(&one, kWaterAng);
  assert_true(fabs(energy - energy_at(&kFreeWater, kWaterAng)) > 1.0e-3);
  assert_true(fabs(energy - energy_at(&many, kWaterAng)) < kEnergyError);
}

static void test_forces_and_hessian_next_to_a_charge(void **state) {
  (void)state;
  double charge[1][4] = {{0.4, -0.3, 2.6, 0.5}};
  const struct setting next_to_it = {.n_charges = 1, .charges = charge};
  check_gradient(&next_to_it);
  check_hessian(&next_to_it, &next_to_it);
}

// E = K (r - R0)^2 in Hartree and Bohr adds 2 K (r - R0) u to the gradient and
// 2 K (u u^T + (r - R0) / r (1 - u u^T)) to the Hessian, with the unit vector u
// from the first hydrogen to the oxygen.
static void test_spring_adds_its_closed_form(void **state) {
  (void)state;
  const double k = 0.05, r0 = 1.5;
  const struct setting on_a_spring = {
      .text = "constraints\n  spring bond 1 2 0.05 1.5\nend"};
  double u[3], r = 0.0;
  for (int i = 0; i < 3; ++i) {
    u[i] = (kWaterAng[i] - kWaterAng[3 + i]) * kAngstromToBohr;
    r += u[i] * u[i];
  }
  r = sqrt(r);
  for (int i = 0; i < 3; ++i)
    u[i] /= r;

  const double energy = k * (r - r0) * (r - r0);
  assert_true(fabs(energy_at(&on_a_spring, kWaterAng) -
                   energy_at(&kFreeWater, kWaterAng) - energy) <
              2.0 * kEnergyError);
  double without[N_COORDS], with[N_COORDS];
  assert_true(fabs(gradient_at(&on_a_spring, kWaterAng, with) -
                   gradient_at(&kFreeWater, kWaterAng, without) - energy) <
              2.0 * kEnergyError);
  const double force = 2.0 * k * (r - r0);
  for (int i = 0; i < N_COORDS; ++i) {
    const double expected =
        i < 3 ? force * u[i] : (i < 6 ? -force * u[i - 3] : 0.0);
    assert_true(fabs(with[i] - without[i] - expected) < 2.0 * kGradientError);
  }

  double hessian[2][N_COORDS * N_COORDS];
  hessian_at(&kFreeWater, kWaterAng, hessian[0]);
  hessian_at(&on_a_spring, kWaterAng, hessian[1]);
  double largest = 0.0;
  for (int i = 0; i < N_COORDS; ++i) {
    for (int j = 0; j < N_COORDS; ++j) {
      double expected = 0.0;
      if (i < 6 && j < 6) {
        const double along = u[i % 3] * u[j % 3];
        const double across = (i % 3 == j % 3 ? 1.0 : 0.0) - along;
        expected =
            (i / 3 == j / 3 ? 2.0 : -2.0) * k * (along + (r - r0) / r * across);
      }
      const int at = i * N_COORDS + j;
      largest = fmax(largest, fabs(hessian[1][at] - hessian[0][at] - expected));
    }
  }
  print_message("spring, Hessian: largest difference %.1e\n", largest);
  assert_true(largest < kGradientError + kHessianError);
}

// The first hydrogen stands 0.14 Angstrom too far from the oxygen.
static const double kStretchedAng[N_COORDS] = {0.01,  -0.02, 0.10,  0.36, 0.86,
                                               -0.48, -0.24, -0.74, -0.47};

static void optimum_of(const struct setting *setting, double *optimum) {
  size_t size = 0;
  unsigned char *message = water_message(setting, &size);
  energy_of(
      nwchemc_optimize(N_ATOMS, kStretchedAng, kWater, message, size, optimum),
      message, "nwchemc_optimize");
}

// NWChem's optimizer stops below 4.5e-4 Hartree/Bohr in every component.
static void test_optimum_on_a_spring(void **state) {
  (void)state;
  const struct setting on_a_spring = {
      .text = "constraints\n  spring bond 1 2 0.05 2.6\nend"};
  double optimum[N_COORDS], gradient[N_COORDS];
  optimum_of(&on_a_spring, optimum);
  gradient_at(&on_a_spring, optimum, gradient);
  for (int i = 0; i < N_COORDS; ++i)
    assert_true(fabs(gradient[i]) < 4.5e-4);
}

static void test_fixed_atom_stays(void **state) {
  (void)state;
  const struct setting with_fixed_oxygen = {
      .text = "constraints\n  fix atom 1\nend"};
  double moved[N_COORDS], fixed[N_COORDS];
  optimum_of(&kFreeWater, moved);
  optimum_of(&with_fixed_oxygen, fixed);
  double shift = 0.0;
  for (int i = 0; i < 3; ++i) {
    shift = fmax(shift, fabs(moved[i] - kStretchedAng[i]));
    assert_true(fabs(fixed[i] - kStretchedAng[i]) < 1.0e-12);
  }
  assert_true(shift > 1.0e-3);
}

int main(void) {
  const struct CMUnitTest tests[] = {
      cmocka_unit_test(test_analytic_hessian_is_that_of_the_gradients),
      cmocka_unit_test(test_methods_without_an_analytic_hessian),
      cmocka_unit_test(test_open_shell_functionals_with_an_analytic_hessian),
      cmocka_unit_test(test_hartree_fock_hessian_after_dft),
      cmocka_unit_test(test_hessian_from_differences_of_nwchem),
      cmocka_unit_test(test_the_last_charge_of_a_long_list_counts),
      cmocka_unit_test(test_forces_and_hessian_next_to_a_charge),
      cmocka_unit_test(test_spring_adds_its_closed_form),
      cmocka_unit_test(test_optimum_on_a_spring),
      cmocka_unit_test(test_fixed_atom_stays),
  };
  return cmocka_run_group_tests(tests, setup_nwchem_dirs, teardown_nwchem);
}
