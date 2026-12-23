/* NWChemParams.enginePath as a host sees it that opens nwchemc by path.
 *
 * The library under test is src/nwchemc.c over tests/fake_nwchem_embed.c, so
 * the answers of the loader are real and no NWChem is needed. */
#define _GNU_SOURCE
#define _DARWIN_C_SOURCE

#include "nwchemc.h"

#include <dlfcn.h>
#include <limits.h>
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <setjmp.h>
#include <cmocka.h>

#include "engine_path_params.h"

static const char *g_library = NULL;
static const char *g_scratch = NULL;
static void *g_handle = NULL;

static int (*g_set_params)(const void *, size_t) = NULL;
static const char *(*g_last_error)(void) = NULL;
static NWChemCResult (*g_energy_gradient)(int, const double *, const int *,
                                          const void *, size_t,
                                          double *) = NULL;
static NWChemCSession *(*g_session_create)(const void *, size_t) = NULL;
static void (*g_session_destroy)(NWChemCSession *) = NULL;

/* A function pointer from dlsym without a cast between the pointer kinds. */
static void load_symbol(void *target, size_t size, const char *name) {
  void *symbol = dlsym(g_handle, name);
  assert_non_null(symbol);
  assert_int_equal(size, sizeof(symbol));
  memcpy(target, &symbol, sizeof(symbol));
}

static int open_library(void **state) {
  (void)state;
  g_handle = dlopen(g_library, RTLD_NOW | RTLD_LOCAL);
  if (!g_handle) {
    fprintf(stderr, "dlopen failed: %s\n", dlerror());
    return -1;
  }
  load_symbol(&g_set_params, sizeof(g_set_params), "nwchemc_set_params");
  load_symbol(&g_last_error, sizeof(g_last_error), "nwchemc_last_error");
  load_symbol(&g_energy_gradient, sizeof(g_energy_gradient),
              "nwchemc_energy_gradient");
  load_symbol(&g_session_create, sizeof(g_session_create),
              "nwchemc_session_create");
  load_symbol(&g_session_destroy, sizeof(g_session_destroy),
              "nwchemc_session_destroy");
  return 0;
}

static int close_library(void **state) {
  (void)state;
  return dlclose(g_handle);
}

static NWChemCResult evaluate(const void *params, size_t params_size,
                              double grad[6]) {
  const double positions_ang[6] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.74};
  const int atomic_numbers[2] = {1, 1};
  for (int i = 0; i < 6; ++i)
    grad[i] = NAN;
  return g_energy_gradient(2, positions_ang, atomic_numbers, params,
                           params_size, grad);
}

static void assert_accepted(const char *engine_path) {
  size_t size = 0;
  unsigned char *params = make_params_with_engine_path(engine_path, &size);
  if (g_set_params(params, size) != 0)
    fail_msg("%s was refused: %s", engine_path, g_last_error());
  assert_string_equal(g_last_error(), "");

  double grad[6];
  NWChemCResult r = evaluate(params, size, grad);
  if (!r.ok)
    fail_msg("%s was refused: %s", engine_path, r.message);
  for (int i = 0; i < 6; ++i)
    assert_true(isfinite(grad[i]));

  NWChemCSession *session = g_session_create(params, size);
  assert_non_null(session);
  g_session_destroy(session);
  free(params);
}

/* A refusal names the path in the message and the library that answers. */
static void assert_refused(const char *engine_path) {
  size_t size = 0;
  unsigned char *params = make_params_with_engine_path(engine_path, &size);
  (void)dlerror();
  assert_int_equal(g_set_params(params, size), -1);
  /* The host may ask dlerror about its own calls next. */
  assert_null(dlerror());
  assert_non_null(strstr(g_last_error(), engine_path));
  assert_non_null(strstr(g_last_error(), g_library));

  double grad[6];
  NWChemCResult r = evaluate(params, size, grad);
  assert_int_equal(r.ok, 0);
  assert_non_null(strstr(r.message, engine_path));
  assert_non_null(strstr(r.message, g_library));
  for (int i = 0; i < 6; ++i)
    assert_true(isnan(grad[i]));

  assert_null(g_session_create(params, size));
  assert_non_null(strstr(g_last_error(), engine_path));
  free(params);
}

static void scratch_path(char out[PATH_MAX], const char *name) {
  int n = snprintf(out, PATH_MAX, "%s/%s", g_scratch, name);
  assert_true(n > 0 && n < PATH_MAX);
  (void)unlink(out);
}

static void test_no_path_is_no_request(void **state) {
  (void)state;
  assert_accepted("");
}

static void test_names_of_the_loaded_library_are_accepted(void **state) {
  (void)state;
  assert_accepted(g_library);

  const char *slash = strrchr(g_library, '/');
  assert_non_null(slash);
  char other_spelling[PATH_MAX];
  int n = snprintf(other_spelling, sizeof(other_spelling), "%.*s/./%s",
                   (int)(slash - g_library), g_library, slash + 1);
  assert_true(n > 0 && n < PATH_MAX);
  assert_accepted(other_spelling);

  char link_path[PATH_MAX];
  scratch_path(link_path, "engine-link.so");
  assert_int_equal(symlink(g_library, link_path), 0);
  assert_accepted(link_path);
  assert_int_equal(unlink(link_path), 0);
}

static void test_other_paths_are_refused(void **state) {
  (void)state;
  char missing[PATH_MAX];
  scratch_path(missing, "no-such-engine.so");
  assert_refused(missing);

  /* A second build of the engine is a second engine, even with equal bytes. */
  char copy_path[PATH_MAX];
  scratch_path(copy_path, "engine-copy.so");
  FILE *in = fopen(g_library, "rb");
  assert_non_null(in);
  FILE *out = fopen(copy_path, "wb");
  assert_non_null(out);
  char chunk[65536];
  size_t got;
  while ((got = fread(chunk, 1, sizeof(chunk), in)) > 0)
    assert_int_equal(fwrite(chunk, 1, got, out), got);
  assert_int_equal(fclose(in), 0);
  assert_int_equal(fclose(out), 0);
  assert_refused(copy_path);
  assert_int_equal(unlink(copy_path), 0);

  /* A library that is loaded and is not the engine. */
  Dl_info info;
  void *symbol = dlsym(RTLD_DEFAULT, "fopen");
  assert_non_null(symbol);
  assert_int_not_equal(dladdr(symbol, &info), 0);
  assert_refused(info.dli_fname);
}

static void test_a_refusal_leaves_the_library_usable(void **state) {
  (void)state;
  assert_refused("/opt/other/libnwchem_engine.so");
  assert_accepted(g_library);
}

int main(int argc, char **argv) {
  if (argc != 3) {
    fprintf(stderr, "usage: %s LIBRARY SCRATCH_DIR\n", argv[0]);
    return 2;
  }
  g_library = argv[1];
  g_scratch = argv[2];
  const struct CMUnitTest tests[] = {
      cmocka_unit_test(test_no_path_is_no_request),
      cmocka_unit_test(test_names_of_the_loaded_library_are_accepted),
      cmocka_unit_test(test_other_paths_are_refused),
      cmocka_unit_test(test_a_refusal_leaves_the_library_usable),
  };
  return cmocka_run_group_tests(tests, open_library, close_library);
}
