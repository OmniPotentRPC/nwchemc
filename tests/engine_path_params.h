/* NWChemParams messages that name an engine library. Include cmocka.h first. */
#ifndef NWCHEMC_TESTS_ENGINE_PATH_PARAMS_H
#define NWCHEMC_TESTS_ENGINE_PATH_PARAMS_H

#include "params_messages.h"

/* A flat message for a minimal SCF gradient. The caller frees it. */
static unsigned char *make_params_with_engine_path(const char *engine_path,
                                                   size_t *params_size) {
  const struct test_params params = {.basis = "sto-3g",
                                     .theory = "scf",
                                     .scf_type = "rhf",
                                     .task = "gradient",
                                     .engine_path = engine_path};
  return make_params_message(&params, params_size);
}

#endif /* NWCHEMC_TESTS_ENGINE_PATH_PARAMS_H */
