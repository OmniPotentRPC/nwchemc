#pragma once
/**
 * @file nwchemc_features.h
 * @brief Machine-readable intern table for NWChemParams, schema, and ABI features.
 *
 * Kept in sync with schema/inventory/nwchem_features.json and schema/Potentials.capnp.
 * Regenerate via tools/gen_feature_inventory.py when schema changes.
 */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef NWCHEMC_API
#  if defined(_WIN32) || defined(__CYGWIN__)
#    ifdef NWCHEMC_BUILDING_SHARED
#      define NWCHEMC_API __declspec(dllexport)
#    else
#      define NWCHEMC_API
#    endif
#  elif defined(__GNUC__) || defined(__clang__)
#    define NWCHEMC_API __attribute__((visibility("default")))
#  else
#    define NWCHEMC_API
#  endif
#endif

typedef enum NWChemCFeatureClass {
  NWCHEMC_FEATURE_MODULE = 0,
  NWCHEMC_FEATURE_STANZA = 1,
  NWCHEMC_FEATURE_PARAMS_FIELD = 2,
  NWCHEMC_FEATURE_ABI = 3,
  NWCHEMC_FEATURE_SCHEMA_FIELD = 4,
  NWCHEMC_FEATURE_SCHEMA_METHOD = 5,
} NWChemCFeatureClass;

typedef struct NWChemCFeatureEntry {
  const char *feature_id;
  const char *schema_path;
  const char *nwchem_text_or_role;
  NWChemCFeatureClass klass;
  int enum_or_field_id;
  int stub_applicable;
  int embed_applicable;
} NWChemCFeatureEntry;

NWCHEMC_API size_t nwchemc_feature_count(void);
NWCHEMC_API const NWChemCFeatureEntry *nwchemc_feature_table(void);
NWCHEMC_API const NWChemCFeatureEntry *
nwchemc_feature_find(const char *feature_id);
NWCHEMC_API size_t nwchemc_feature_count_class(NWChemCFeatureClass klass);
NWCHEMC_API const char *nwchemc_module_nwchem_name(int module_enum_id);
NWCHEMC_API size_t nwchemc_module_feature_count(void);

#ifdef __cplusplus
}
#endif
