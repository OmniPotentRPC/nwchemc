/* Public calculator *_result matrix: session APIs over tests/fake_nwchem_embed.c. */
#include "nwchemc.h"
#include "nwchemc_params.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <setjmp.h>
#include <stdarg.h>
#include <cmocka.h>

#include "schema/Potentials.capnp.h"
#include <capn.h>

static const char *g_params_path = NULL;
static const char *g_force_step_path = NULL;

void nwchemc_fake_set_error(const char *message);

static unsigned char *read_file(const char *path, size_t *size) {
  FILE *fp = fopen(path, "rb");
  if (!fp)
    return NULL;
  if (fseek(fp, 0, SEEK_END) != 0) {
    fclose(fp);
    return NULL;
  }
  long n = ftell(fp);
  if (n <= 0) {
    fclose(fp);
    return NULL;
  }
  rewind(fp);
  unsigned char *buf = (unsigned char *)malloc((size_t)n);
  if (!buf) {
    fclose(fp);
    return NULL;
  }
  if (fread(buf, 1, (size_t)n, fp) != (size_t)n) {
    free(buf);
    fclose(fp);
    return NULL;
  }
  fclose(fp);
  *size = (size_t)n;
  return buf;
}

static struct PotentialResult decode_result(const unsigned char *bytes,
                                            size_t nbytes, struct capn *arena) {
  assert_int_equal(capn_init_mem(arena, bytes, (size_t)nbytes, 0), 0);
  PotentialResult_ptr root;
  root.p = capn_getp(capn_root(arena), 0, 1);
  assert_int_equal(root.p.type, CAPN_STRUCT);
  struct PotentialResult view;
  read_PotentialResult(&view, root);
  return view;
}

static int list64_len(capn_list64 list) {
  capn_resolve(&list.p);
  if (list.p.type != CAPN_LIST)
    return -1;
  return list.p.len;
}

/* A decoded view holds unresolved list pointers, and the accessors of the
 * runtime return zero for those. */
static double list64_at(capn_list64 list, int i) {
  capn_resolve(&list.p);
  return capn_to_f64(capn_get64(list, i));
}

static void assert_finite_list(capn_list64 list, int expected_len,
                               const char *field) {
  int len = list64_len(list);
  assert_int_equal(len, expected_len);
  for (int i = 0; i < expected_len; ++i) {
    double v = list64_at(list, i);
    if (!isfinite(v))
      fail_msg("%s[%d] not finite", field, i);
  }
}

static void test_public_calculator_matrix(void **state) {
  (void)state;
  assert_non_null(g_params_path);
  assert_non_null(g_force_step_path);
  size_t params_size = 0;
  size_t step_size = 0;
  unsigned char *params = read_file(g_params_path, &params_size);
  unsigned char *step = read_file(g_force_step_path, &step_size);
  assert_non_null(params);
  assert_non_null(step);

  NWChemCSession *session = nwchemc_session_create(params, params_size);
  assert_non_null(session);

  unsigned char buf[65536];
  size_t n = 0;
  const int natoms = 2;
  const int ndof = natoms * 3;

  /* energy (twice for consistency) */
  NWChemCResult e1 = nwchemc_session_calculate_energy_result(
      session, step, step_size, buf, sizeof(buf), &n);
  assert_int_equal(e1.ok, 1);
  assert_true(isfinite(e1.energy_h));
  {
    struct capn arena;
    struct PotentialResult pr = decode_result(buf, n, &arena);
    assert_true(isfinite(pr.energy));
    /* Energy-only payloads omit forces (list arm absent => list64_len -1). */
    int energy_forces_len = list64_len(pr.forces);
    assert_true(energy_forces_len <= 0);
    printf("calc_matrix energy ok energy_finite=1 forces_absent=1 "
           "forces_len=%d nbytes=%zu api=nwchemc_session_calculate_energy_result\n",
           energy_forces_len, n);
    double e_wire = pr.energy;
    capn_free(&arena);
    n = 0;
    NWChemCResult e2 = nwchemc_session_calculate_energy_result(
        session, step, step_size, buf, sizeof(buf), &n);
    assert_int_equal(e2.ok, 1);
    assert_true(fabs(e1.energy_h - e2.energy_h) < 1e-12);
    struct capn arena2;
    struct PotentialResult pr2 = decode_result(buf, n, &arena2);
    assert_true(fabs(e_wire - pr2.energy) < 1e-12);
    printf("calc_matrix energy_rerun ok delta=0 energy_finite=1\n");
    capn_free(&arena2);
  }

  /* forces (twice) */
  n = 0;
  NWChemCResult f1 = nwchemc_session_calculate_forces_result(
      session, step, step_size, buf, sizeof(buf), &n);
  assert_int_equal(f1.ok, 1);
  {
    struct capn arena;
    struct PotentialResult pr = decode_result(buf, n, &arena);
    assert_finite_list(pr.forces, ndof, "forces");
    printf("calc_matrix forces ok energy_finite=1 forces_len=%d nbytes=%zu "
           "api=nwchemc_session_calculate_forces_result\n",
           list64_len(pr.forces), n);
    double f0 = list64_at(pr.forces, 0);
    capn_free(&arena);
    n = 0;
    NWChemCResult f2 = nwchemc_session_calculate_forces_result(
        session, step, step_size, buf, sizeof(buf), &n);
    assert_int_equal(f2.ok, 1);
    assert_true(fabs(f1.energy_h - f2.energy_h) < 1e-12);
    struct capn arena2;
    struct PotentialResult pr2 = decode_result(buf, n, &arena2);
    assert_finite_list(pr2.forces, ndof, "forces");
    assert_true(fabs(f0 - list64_at(pr2.forces, 0)) < 1e-12);
    printf("calc_matrix forces_rerun ok delta=0 forces_len=%d\n",
           list64_len(pr2.forces));
    capn_free(&arena2);
  }

  /* gradient */
  n = 0;
  NWChemCResult g = nwchemc_session_calculate_gradient_result(
      session, step, step_size, buf, sizeof(buf), &n);
  assert_int_equal(g.ok, 1);
  {
    struct capn arena;
    struct PotentialResult pr = decode_result(buf, n, &arena);
    assert_true(isfinite(pr.energy));
    assert_finite_list(pr.gradient, ndof, "gradient");
    printf("calc_matrix gradient ok energy_finite=1 gradient_len=%d nbytes=%zu "
           "api=nwchemc_session_calculate_gradient_result\n",
           list64_len(pr.gradient), n);
    capn_free(&arena);
  }

  /* hessian square ndof^2 */
  n = 0;
  NWChemCResult h = nwchemc_session_calculate_hessian_result(
      session, step, step_size, buf, sizeof(buf), &n);
  assert_int_equal(h.ok, 1);
  {
    struct capn arena;
    struct PotentialResult pr = decode_result(buf, n, &arena);
    assert_true(isfinite(pr.energy));
    assert_finite_list(pr.hessian, ndof * ndof, "hessian");
    printf("calc_matrix hessian ok energy_finite=1 hessian_len=%d nbytes=%zu "
           "api=nwchemc_session_calculate_hessian_result\n",
           list64_len(pr.hessian), n);
    capn_free(&arena);
  }

  /* dipole 3 */
  n = 0;
  NWChemCResult d = nwchemc_session_calculate_dipole_result(
      session, step, step_size, buf, sizeof(buf), &n);
  assert_int_equal(d.ok, 1);
  {
    struct capn arena;
    struct PotentialResult pr = decode_result(buf, n, &arena);
    assert_true(isfinite(pr.energy));
    assert_finite_list(pr.dipole, 3, "dipole");
    printf("calc_matrix dipole ok energy_finite=1 dipole_len=%d nbytes=%zu "
           "api=nwchemc_session_calculate_dipole_result\n",
           list64_len(pr.dipole), n);
    capn_free(&arena);
  }

  /* polarizability non-empty */
  n = 0;
  NWChemCResult p = nwchemc_session_calculate_polarizability_result(
      session, step, step_size, buf, sizeof(buf), &n);
  assert_int_equal(p.ok, 1);
  {
    struct capn arena;
    struct PotentialResult pr = decode_result(buf, n, &arena);
    assert_true(isfinite(pr.energy));
    int plen = list64_len(pr.polarizability);
    assert_true(plen > 0);
    for (int i = 0; i < plen; ++i)
      assert_true(isfinite(list64_at(pr.polarizability, i)));
    printf("calc_matrix polarizability ok energy_finite=1 pol_len=%d nbytes=%zu "
           "api=nwchemc_session_calculate_polarizability_result\n",
           list64_len(pr.polarizability), n);
    capn_free(&arena);
  }

  /* quadrupole 6 */
  n = 0;
  NWChemCResult q = nwchemc_session_calculate_quadrupole_result(
      session, step, step_size, buf, sizeof(buf), &n);
  assert_int_equal(q.ok, 1);
  {
    struct capn arena;
    struct PotentialResult pr = decode_result(buf, n, &arena);
    assert_true(isfinite(pr.energy));
    assert_finite_list(pr.quadrupole, 6, "quadrupole");
    printf("calc_matrix quadrupole ok energy_finite=1 quad_len=%d nbytes=%zu "
           "api=nwchemc_session_calculate_quadrupole_result\n",
           list64_len(pr.quadrupole), n);
    capn_free(&arena);
  }

  /* stress 9 */
  n = 0;
  NWChemCResult s = nwchemc_session_calculate_stress_result(
      session, step, step_size, buf, sizeof(buf), &n);
  assert_int_equal(s.ok, 1);
  {
    struct capn arena;
    struct PotentialResult pr = decode_result(buf, n, &arena);
    assert_true(isfinite(pr.energy));
    assert_finite_list(pr.stress, 9, "stress");
    printf("calc_matrix stress ok energy_finite=1 stress_len=%d nbytes=%zu "
           "api=nwchemc_session_calculate_stress_result\n",
           list64_len(pr.stress), n);
    capn_free(&arena);
  }

  /* optimize natoms*3 */
  n = 0;
  NWChemCResult o = nwchemc_session_calculate_optimize_result(
      session, step, step_size, buf, sizeof(buf), &n);
  assert_int_equal(o.ok, 1);
  {
    struct capn arena;
    struct PotentialResult pr = decode_result(buf, n, &arena);
    assert_true(isfinite(pr.energy));
    assert_finite_list(pr.optimizedPos, ndof, "optimizedPos");
    printf("calc_matrix optimize ok energy_finite=1 optimized_len=%d nbytes=%zu "
           "api=nwchemc_session_calculate_optimize_result\n",
           list64_len(pr.optimizedPos), n);
    capn_free(&arena);
  }

  /* frequencies + intensities modes match */
  n = 0;
  NWChemCResult fr = nwchemc_session_calculate_frequencies_result(
      session, step, step_size, buf, sizeof(buf), &n);
  assert_int_equal(fr.ok, 1);
  {
    struct capn arena;
    struct PotentialResult pr = decode_result(buf, n, &arena);
    assert_true(isfinite(pr.energy));
    int flen = list64_len(pr.frequencies);
    int ilen = list64_len(pr.intensities);
    assert_true(flen > 0);
    assert_int_equal(flen, ilen);
    assert_int_equal(flen, ndof);
    for (int i = 0; i < flen; ++i) {
      assert_true(isfinite(list64_at(pr.frequencies, i)));
      assert_true(isfinite(list64_at(pr.intensities, i)));
    }
    printf("calc_matrix frequencies ok energy_finite=1 freq_len=%d "
           "inten_len=%d nbytes=%zu "
           "api=nwchemc_session_calculate_frequencies_result\n",
           list64_len(pr.frequencies), list64_len(pr.intensities), n);
    capn_free(&arena);
  }

  /* one-shot energy/forces for dual path */
  n = 0;
  NWChemCResult os = nwchemc_calculate_energy_result(
      params, params_size, step, step_size, buf, sizeof(buf), &n);
  assert_int_equal(os.ok, 1);
  {
    struct capn arena;
    struct PotentialResult pr = decode_result(buf, n, &arena);
    assert_true(isfinite(pr.energy));
    printf("calc_matrix oneshot_energy ok energy_finite=1 nbytes=%zu "
           "api=nwchemc_calculate_energy_result\n",
           n);
    capn_free(&arena);
  }
  n = 0;
  NWChemCResult osf = nwchemc_calculate_forces_result(
      params, params_size, step, step_size, buf, sizeof(buf), &n);
  assert_int_equal(osf.ok, 1);
  {
    struct capn arena;
    struct PotentialResult pr = decode_result(buf, n, &arena);
    assert_finite_list(pr.forces, ndof, "oneshot_forces");
    printf("calc_matrix oneshot_forces ok forces_len=%d nbytes=%zu "
           "api=nwchemc_calculate_forces_result\n",
           list64_len(pr.forces), n);
    capn_free(&arena);
  }

  nwchemc_session_destroy(session);
  free(step);
  free(params);
}

/* The values of one list in a decoded result. */
static void assert_values(const struct PotentialResult *view, size_t offset,
                          const double *values, size_t count) {
  capn_list64 list;
  memcpy(&list, (const char *)view + offset, sizeof(list));
  if (count == 0) {
    assert_true(list64_len(list) <= 0);
    return;
  }
  assert_int_equal(list64_len(list), (int)count);
  for (size_t i = 0; i < count; ++i)
    assert_true(list64_at(list, (int)i) == values[i]);
}

/* A caller allocates what the library reports, so the report is the size of
 * the message to the byte. The first segment of the C runtime takes a page,
 * which holds 470 Float64 next to the PotentialResult struct; the counts lie on
 * both sides of it, and 576 is the Hessian of eight atoms. */
static void test_reported_size_is_the_message_size(void **state) {
  (void)state;
  static const struct {
    size_t (*flat_size)(size_t);
    int (*write)(double, const double *, size_t, void *, size_t, size_t *);
    size_t offset;
  } results[] = {
      {nwchemc_potential_result_flat_size, nwchemc_potential_result_write,
       offsetof(struct PotentialResult, forces)},
      {nwchemc_gradient_result_flat_size,
       nwchemc_potential_result_write_gradient,
       offsetof(struct PotentialResult, gradient)},
      {nwchemc_hessian_result_flat_size, nwchemc_potential_result_write_hessian,
       offsetof(struct PotentialResult, hessian)},
      {nwchemc_optimize_result_flat_size,
       nwchemc_potential_result_write_optimized,
       offsetof(struct PotentialResult, optimizedPos)},
  };
  static const size_t counts[] = {0, 3, 9, 470, 471, 576, 3600};
  static double values[3600];
  for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
    values[i] = 0.25 * (double)i - 1.0;

  for (size_t r = 0; r < sizeof(results) / sizeof(results[0]); ++r) {
    for (size_t c = 0; c < sizeof(counts) / sizeof(counts[0]); ++c) {
      size_t size = results[r].flat_size(counts[c]);
      unsigned char *message = test_malloc(size);
      size_t written = 0;
      assert_int_equal(results[r].write(-1.5, values, counts[c], message, size,
                                        &written),
                       0);
      assert_int_equal(written, size);

      struct capn arena;
      struct PotentialResult view = decode_result(message, written, &arena);
      assert_true(view.energy == -1.5);
      assert_values(&view, results[r].offset, values, counts[c]);
      capn_free(&arena);

      written = 0;
      assert_int_equal(results[r].write(-1.5, values, counts[c], message,
                                        size - 1, &written),
                       -1);
      assert_int_equal(written, size);
      test_free(message);
    }
  }
}

static void test_reported_size_of_fixed_length_results(void **state) {
  (void)state;
  static const struct {
    size_t (*flat_size)(void);
    int (*write)(double, const double *, void *, size_t, size_t *);
    size_t offset;
    size_t count;
  } results[] = {
      {nwchemc_dipole_result_flat_size, nwchemc_potential_result_write_dipole,
       offsetof(struct PotentialResult, dipole), 3},
      {nwchemc_quadrupole_result_flat_size,
       nwchemc_potential_result_write_quadrupole,
       offsetof(struct PotentialResult, quadrupole), 6},
      {nwchemc_stress_result_flat_size, nwchemc_potential_result_write_stress,
       offsetof(struct PotentialResult, stress), 9},
      {nwchemc_polarizability_result_flat_size,
       nwchemc_potential_result_write_polarizability,
       offsetof(struct PotentialResult, polarizability), 12},
  };
  double values[12];
  for (size_t i = 0; i < 12; ++i)
    values[i] = 0.5 - 0.125 * (double)i;

  for (size_t r = 0; r < sizeof(results) / sizeof(results[0]); ++r) {
    size_t size = results[r].flat_size();
    unsigned char *message = test_malloc(size);
    size_t written = 0;
    assert_int_equal(results[r].write(2.0, values, message, size, &written), 0);
    assert_int_equal(written, size);

    struct capn arena;
    struct PotentialResult view = decode_result(message, written, &arena);
    assert_true(view.energy == 2.0);
    assert_values(&view, results[r].offset, values, results[r].count);
    capn_free(&arena);
    test_free(message);
  }
}

/* Eight atoms have 24 modes: four lists of 24 values and 576 mode components. */
static void test_reported_size_of_frequencies(void **state) {
  (void)state;
  enum { MODES = 24 };
  static double values[4][MODES];
  static double modes[MODES * MODES];
  for (size_t i = 0; i < 4u * MODES; ++i)
    values[i / MODES][i % MODES] = 10.0 * (double)i;
  for (size_t i = 0; i < MODES * MODES; ++i)
    modes[i] = 0.001 * (double)i;
  const double thermochemistry[5] = {0.1, 0.2, 0.3, 0.4, 0.5};

  size_t size = nwchemc_frequencies_result_flat_size(MODES);
  unsigned char *message = test_malloc(size);
  size_t written = 0;
  assert_int_equal(nwchemc_potential_result_write_frequencies(
                       -3.0, values[0], values[1], modes, thermochemistry,
                       values[2], values[3], MODES, message, size, &written),
                   0);
  assert_int_equal(written, size);

  struct capn arena;
  struct PotentialResult view = decode_result(message, written, &arena);
  assert_true(view.energy == -3.0);
  assert_true(view.zeroPointEnergy == 0.1 && view.heatCapacityCv == 0.5);
  assert_values(&view, offsetof(struct PotentialResult, frequencies), values[0],
                MODES);
  assert_values(&view, offsetof(struct PotentialResult, intensities), values[1],
                MODES);
  assert_values(&view, offsetof(struct PotentialResult, projectedFrequencies),
                values[2], MODES);
  assert_values(&view, offsetof(struct PotentialResult, projectedIntensities),
                values[3], MODES);
  assert_values(&view, offsetof(struct PotentialResult, normalModes), modes,
                MODES * MODES);
  capn_free(&arena);
  test_free(message);

  /* No message holds the mode matrix of this many modes. */
  assert_int_equal(nwchemc_frequencies_result_flat_size(100000), 0);
}

/* The schema's defaults are forces that are valid, one force evaluation, and
 * molecular-dynamics properties that were skipped. */
static void test_result_states_which_forces_it_holds(void **state) {
  (void)state;
  const double values[9] = {0.1, -0.2, 0.3, 0.4, -0.5, 0.6, 0.7, -0.8, 0.9};
  unsigned char forces[1024];
  unsigned char energy[1024];
  unsigned char stress[1024];
  size_t sizes[3] = {0, 0, 0};
  assert_int_equal(nwchemc_potential_result_write(
                       -1.0, values, 9, forces, sizeof(forces), &sizes[0]),
                   0);
  assert_int_equal(nwchemc_potential_result_write(
                       -1.0, NULL, 0, energy, sizeof(energy), &sizes[1]),
                   0);
  assert_int_equal(nwchemc_potential_result_write_stress(
                       -1.0, values, stress, sizeof(stress), &sizes[2]),
                   0);

  const unsigned char *const messages[3] = {forces, energy, stress};
  for (size_t r = 0; r < 3; ++r) {
    struct capn arena;
    struct PotentialResult view = decode_result(messages[r], sizes[r], &arena);
    assert_int_equal(view.forcesValid, r == 0);
    assert_int_equal(view.forceEvalCount, 1);
    assert_int_equal(view.embedMdPropsSkipped, 1);
    assert_int_equal(view.componentsValid, 0);
    capn_free(&arena);
  }
}

/* The stand-in reports a failure. The C result must carry that text and
 * ok of zero, which is the path a real errquit uses after it returns. */
static void test_embed_error_is_the_result_message(void **state) {
  (void)state;
  size_t n = 0;
  unsigned char *params = read_file(g_params_path, &n);
  assert_non_null(params);
  const double pos[3] = {0.0, 0.0, 0.0};
  const int z[1] = {1};
  double grad[3];
  nwchemc_fake_set_error("scf_gradient: scf energy failed");
  NWChemCResult result = nwchemc_energy_gradient(1, pos, z, params, n, grad);
  nwchemc_fake_set_error(NULL);
  free(params);
  assert_int_equal(result.ok, 0);
  assert_non_null(strstr(result.message, "scf_gradient: scf energy failed"));
}

int main(int argc, char **argv) {
  if (argc != 3) {
    fprintf(stderr, "usage: %s PARAMS_BIN FORCE_INPUT_BIN\n", argv[0]);
    return 2;
  }
  g_params_path = argv[1];
  g_force_step_path = argv[2];
  const struct CMUnitTest tests[] = {
      cmocka_unit_test(test_reported_size_is_the_message_size),
      cmocka_unit_test(test_reported_size_of_fixed_length_results),
      cmocka_unit_test(test_reported_size_of_frequencies),
      cmocka_unit_test(test_result_states_which_forces_it_holds),
      cmocka_unit_test(test_public_calculator_matrix),
      cmocka_unit_test(test_embed_error_is_the_result_message),
  };
  return cmocka_run_group_tests(tests, NULL, NULL);
}
