/* NWChemParams messages that name an engine library. Include cmocka.h first. */
#ifndef NWCHEMC_TESTS_ENGINE_PATH_PARAMS_H
#define NWCHEMC_TESTS_ENGINE_PATH_PARAMS_H

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "schema/Potentials.capnp.h"
#include <capn.h>

static capn_text test_text_from_cstr(const char *s) {
  capn_text text;
  text.len = s ? (int)strlen(s) : 0;
  text.str = s ? s : "";
  text.seg = NULL;
  return text;
}

/* A flat message for a minimal SCF gradient. The caller frees it. */
static unsigned char *make_params_with_engine_path(const char *engine_path,
                                                   size_t *params_size) {
  struct capn arena;
  capn_init_malloc(&arena);
  capn_ptr root = capn_root(&arena);
  assert_int_not_equal(root.type, CAPN_NULL);
  NWChemParams_ptr params = new_NWChemParams(root.seg);
  assert_int_not_equal(params.p.type, CAPN_NULL);

  struct NWChemParams view;
  memset(&view, 0, sizeof(view));
  view.basis = test_text_from_cstr("sto-3g");
  view.theory = test_text_from_cstr("scf");
  view.scfType = test_text_from_cstr("rhf");
  view.multiplicity = 1;
  view.enginePath = test_text_from_cstr(engine_path);
  view.task = test_text_from_cstr("gradient");
  write_NWChemParams(&view, params);
  assert_int_equal(capn_setp(root, 0, params.p), 0);

  size_t capacity = 4096u;
  unsigned char *buffer = NULL;
  int written = -1;
  for (int attempt = 0; attempt < 6 && written < 0; ++attempt) {
    unsigned char *next = (unsigned char *)realloc(buffer, capacity);
    assert_non_null(next);
    buffer = next;
    written = capn_write_mem(&arena, buffer, capacity, 0);
    capacity *= 2u;
  }
  assert_true(written > 0);
  *params_size = (size_t)written;

  capn_free(&arena);
  return buffer;
}

#endif /* NWCHEMC_TESTS_ENGINE_PATH_PARAMS_H */
