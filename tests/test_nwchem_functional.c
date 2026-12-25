// The functional of a DFT calculation: scfType names it, and so does the xc
// line of an input block.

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

static const int kWater[3] = {8, 1, 1};
static const double kWaterAng[9] = {0.0, 0.0,   0.118, 0.0,  0.755,
                                    -0.471, 0.0, -0.755, -0.471};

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

static NWChemCResult run_with(const char *scf_type, const char *text) {
  const struct test_params params = {
      .basis = "sto-3g",
      .theory = "dft",
      .scf_type = scf_type,
      .task = "energy",
      .scratch_dir = NWCHEMC_TEST_SCRATCH_DIR,
      .permanent_dir = NWCHEMC_TEST_PERMANENT_DIR,
      .input_text = text,
  };
  size_t size = 0;
  unsigned char *message = make_params_message(&params, &size);
  const NWChemCResult result =
      nwchemc_energy(3, kWaterAng, kWater, message, size);
  free(message);
  return result;
}

static double energy_with(const char *scf_type, const char *text) {
  const NWChemCResult result = run_with(scf_type, text);
  if (!result.ok)
    fail_msg("nwchemc_energy failed: %s", result.message);
  return result.energy_h;
}

static void test_scf_type_names_the_functional(void **state) {
  (void)state;
  const struct {
    const char *scf_type;
    const char *text;
  } functionals[] = {
      {"pbe0", "dft\n  xc pbe0\nend"},
      {"b3lyp", "dft\n  xc b3lyp\nend"},
      {"BLYP", "dft\n  xc becke88 lyp\nend"},
      {"bp86", "dft\n  xc becke88 perdew86\nend"},
      {"pbe", "dft\n  xc pbe96\nend"},
      {"HFexch 0.5 slater 0.5 vwn_5",
       "dft\n  xc HFexch 0.5 slater 0.5 vwn_5\nend"},
      {"xpbe96 cpbe96", "dft\n  xc xpbe96 cpbe96\nend"},
      {"xpbe96,cpbe96", "dft\n  xc xpbe96 cpbe96\nend"},
  };
  const double local_density = energy_with("rhf", NULL);
  for (size_t i = 0; i < sizeof(functionals) / sizeof(functionals[0]); ++i) {
    const double named = energy_with(functionals[i].scf_type, NULL);
    const double block = energy_with("rhf", functionals[i].text);
    print_message("%s: %.9f, xc line: %.9f, local density: %.9f\n",
                  functionals[i].scf_type, named, block, local_density);
    assert_true(fabs(named - block) < 1.0e-6);
    assert_true(fabs(named - local_density) > 1.0e-2);
  }
}

static void test_words_for_orbitals_keep_the_functional(void **state) {
  (void)state;
  static const char *const words[] = {"", "rhf", "UHF", "rks", "uks"};
  const double expected = energy_with("rhf", "dft\n  xc b3lyp\nend");
  for (size_t i = 0; i < sizeof(words) / sizeof(words[0]); ++i)
    assert_true(fabs(energy_with(words[i], "dft\n  xc b3lyp\nend") - expected) <
                1.0e-6);
}

// NWChem would end the process at a name that it does not know.
static void test_an_unknown_functional_is_refused(void **state) {
  (void)state;
  const char *const names[] = {"nosuchfunctional", "pbe96 nosuchfunctional",
                               "0.5"};
  for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
    const NWChemCResult result = run_with(names[i], NULL);
    assert_false(result.ok);
    assert_non_null(strstr(result.message, "NWChem has no functional named"));
  }
  const NWChemCResult result =
      run_with("HFexch 0.25 slater 0.75 xpbe96 nonlocal 0.75 cpbe96 1.00 pw91lda 1.00",
               NULL);
  assert_false(result.ok);
  assert_non_null(strstr(result.message, "more than 63 characters"));
}

int main(void) {
  const struct CMUnitTest tests[] = {
      cmocka_unit_test(test_scf_type_names_the_functional),
      cmocka_unit_test(test_an_unknown_functional_is_refused),
      cmocka_unit_test(test_words_for_orbitals_keep_the_functional),
      cmocka_unit_test(test_an_unknown_functional_is_refused),
  };
  return cmocka_run_group_tests(tests, setup_nwchem_dirs, teardown_nwchem);
}
