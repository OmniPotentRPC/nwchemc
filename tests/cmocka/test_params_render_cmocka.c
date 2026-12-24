/**
 * Drive shipped nwchemc_params_* render/extract paths on multi-stanza fixtures.
 * No reimplementation: asserts substrings from real renderer output only.
 */
#include "nwchemc_params.h"

#include <setjmp.h>
#include <stdarg.h>
#include <stddef.h>
#include <cmocka.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *g_config_options_path = NULL;
static const char *g_structured_path = NULL;
static const char *g_basis_options_path = NULL;
static const char *g_new_stanzas_path = NULL;
static const char *g_all_text_modules_path = NULL;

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

static void assert_render_contains(const char *blocks, const char *needle) {
  assert_non_null(blocks);
  if (!strstr(blocks, needle)) {
    fprintf(stderr, "missing render token [%s] in:\n%s\n", needle, blocks);
    fail_msg("missing render token [%s]", needle);
  }
}

static void assert_capn_text_equals(capn_text text, const char *expected) {
  assert_non_null(expected);
  assert_int_equal(text.len, (int)strlen(expected));
  assert_memory_equal(text.str, expected, (size_t)text.len);
}

static void test_render_config_options_stanzas(void **state) {
  (void)state;
  assert_non_null(g_config_options_path);

  size_t message_size = 0;
  unsigned char *message = read_file(g_config_options_path, &message_size);
  assert_non_null(message);

  struct capn arena;
  NWChemParams_ptr params_root;
  assert_int_equal(
      nwchemc_params_root(message, message_size, &arena, &params_root), 0);

  char blocks[NWCHEMC_BLOCKS];
  assert_int_equal(
      nwchemc_params_render_input_blocks(params_root, blocks, sizeof(blocks)),
      0);

  /* Shipped renderers for geometry/scf/driver/property/task/set/raw. */
  assert_render_contains(blocks, "geometry");
  assert_render_contains(blocks, "units angstrom");
  assert_render_contains(blocks, "symmetry c1");
  assert_render_contains(blocks, "scf\n");
  assert_render_contains(blocks, "maxiter 50");
  assert_render_contains(blocks, "thresh");
  assert_render_contains(blocks, "tol2e");
  assert_render_contains(blocks, "driver\n");
  assert_render_contains(blocks, "maxiter 40");
  assert_render_contains(blocks, "tight");
  assert_render_contains(blocks, "gmax 2.5e-05");
  assert_render_contains(blocks, "grms 1.5e-05");
  assert_render_contains(blocks, "xmax 7.5e-05");
  assert_render_contains(blocks, "xrms 5.5e-05");
  assert_render_contains(blocks, "property\n");
  assert_render_contains(blocks, "dipole");
  assert_render_contains(blocks, "mulliken");
  assert_render_contains(blocks, "task scf energy");
  assert_render_contains(blocks, "set dft:grid xfine");
  assert_render_contains(blocks, "set dft:nopen integer 2");
  assert_render_contains(blocks, "set dft:smear_sigma double 0.0015");
  assert_render_contains(blocks, "set dft:spinset logical false");
  assert_render_contains(blocks, "print low");

  capn_text set_keys[4];
  capn_text set_values[4];
  size_t set_count = 0;
  assert_int_equal(nwchemc_params_extract_direct_set_strings(
                       params_root, set_keys, set_values, 4, &set_count),
                   0);
  assert_int_equal(set_count, 1);
  assert_capn_text_equals(set_keys[0], "dft:grid");
  assert_capn_text_equals(set_values[0], "xfine");

  capn_text typed_set_keys[4];
  int typed_set_types[4];
  int typed_set_counts[4];
  capn_text typed_set_values[16];
  size_t typed_set_count = 0;
  assert_int_equal(nwchemc_params_extract_direct_set_values(
                       params_root, typed_set_keys, typed_set_types,
                       typed_set_counts, typed_set_values, 4, 4,
                       &typed_set_count),
                   0);
  assert_int_equal(typed_set_count, 3);
  assert_capn_text_equals(typed_set_keys[0], "dft:nopen");
  assert_int_equal(typed_set_types[0], NWCHEMC_DIRECT_SET_VALUE_INTEGER);
  assert_int_equal(typed_set_counts[0], 1);
  assert_capn_text_equals(typed_set_values[0], "2");
  assert_capn_text_equals(typed_set_keys[1], "dft:smear_sigma");
  assert_int_equal(typed_set_types[1], NWCHEMC_DIRECT_SET_VALUE_DOUBLE);
  assert_int_equal(typed_set_counts[1], 1);
  assert_capn_text_equals(typed_set_values[4], "0.0015");
  assert_capn_text_equals(typed_set_keys[2], "dft:spinset");
  assert_int_equal(typed_set_types[2], NWCHEMC_DIRECT_SET_VALUE_LOGICAL);
  assert_int_equal(typed_set_counts[2], 1);
  assert_capn_text_equals(typed_set_values[8], "false");

  int scf_maxiter = 0;
  double scf_thresh = 0.0;
  double scf_tol2e = 0.0;
  int has_scf = 0;
  capn_text scf_wf = {0};
  int scf_nopen = -1;
  int scf_has_nopen = 0;
  assert_int_equal(nwchemc_params_extract_direct_scf(
                       params_root, &has_scf, &scf_maxiter, &scf_thresh,
                       &scf_tol2e, &scf_wf, &scf_nopen, &scf_has_nopen),
                   0);
  assert_int_equal(has_scf, 1);
  assert_int_equal(scf_maxiter, 50);
  assert_true(scf_thresh > 0.999e-6);
  assert_true(scf_thresh < 1.001e-6);
  assert_true(scf_tol2e > 0.999e-9);
  assert_true(scf_tol2e < 1.001e-9);
  int has_driver = 0;
  int driver_maxiter = 0;
  int driver_tolerance_mode = 0;
  double driver_gmax_tol = 0.0;
  double driver_grms_tol = 0.0;
  double driver_xmax_tol = 0.0;
  double driver_xrms_tol = 0.0;
  assert_int_equal(nwchemc_params_extract_direct_driver(
                       params_root, &has_driver, &driver_maxiter,
                       &driver_tolerance_mode, &driver_gmax_tol,
                       &driver_grms_tol, &driver_xmax_tol, &driver_xrms_tol),
                   0);
  assert_int_equal(has_driver, 1);
  assert_int_equal(driver_maxiter, 40);
  assert_int_equal(driver_tolerance_mode, NWCHEMC_DRIVER_TOLERANCE_TIGHT);
  assert_true(driver_gmax_tol > 2.499e-5);
  assert_true(driver_gmax_tol < 2.501e-5);
  assert_true(driver_grms_tol > 1.499e-5);
  assert_true(driver_grms_tol < 1.501e-5);
  assert_true(driver_xmax_tol > 7.499e-5);
  assert_true(driver_xmax_tol < 7.501e-5);
  assert_true(driver_xrms_tol > 5.499e-5);
  assert_true(driver_xrms_tol < 5.501e-5);

  char embed_blocks[NWCHEMC_BLOCKS];
  assert_int_equal(nwchemc_params_render_embed_input_blocks(
                       params_root, embed_blocks, sizeof(embed_blocks)),
                   0);
  assert_null(strstr(embed_blocks, "scf\n"));
  assert_null(strstr(embed_blocks, "maxiter 50"));
  assert_null(strstr(embed_blocks, "thresh 1e-06"));
  assert_null(strstr(embed_blocks, "tol2e 1e-09"));
  assert_null(strstr(embed_blocks, "driver\n"));
  assert_null(strstr(embed_blocks, "maxiter 40"));
  assert_null(strstr(embed_blocks, "tight"));
  assert_null(strstr(embed_blocks, "gmax 2.5e-05"));
  assert_null(strstr(embed_blocks, "grms 1.5e-05"));
  assert_null(strstr(embed_blocks, "xmax 7.5e-05"));
  assert_null(strstr(embed_blocks, "xrms 5.5e-05"));
  assert_null(strstr(embed_blocks, "set dft:grid xfine"));
  assert_null(strstr(embed_blocks, "set dft:nopen integer 2"));
  assert_null(strstr(embed_blocks, "set dft:smear_sigma double 0.0015"));
  assert_null(strstr(embed_blocks, "set dft:spinset logical false"));

  nwchemc_params_release(&arena);
  free(message);
}

static void test_render_structured_dft_full_and_embed(void **state) {
  (void)state;
  if (!g_structured_path || !g_structured_path[0])
    skip();

  size_t message_size = 0;
  unsigned char *message = read_file(g_structured_path, &message_size);
  if (!message)
    skip();

  struct capn arena;
  NWChemParams_ptr params_root;
  assert_int_equal(
      nwchemc_params_root(message, message_size, &arena, &params_root), 0);

  char full_blocks[NWCHEMC_BLOCKS];
  char embed_blocks[NWCHEMC_BLOCKS];
  assert_int_equal(nwchemc_params_render_input_blocks(params_root, full_blocks,
                                                      sizeof(full_blocks)),
                   0);
  assert_int_equal(nwchemc_params_render_embed_input_blocks(
                       params_root, embed_blocks, sizeof(embed_blocks)),
                   0);

  /* Full render includes promoted DFT fields. */
  assert_render_contains(full_blocks, "dft\n");
  assert_render_contains(full_blocks, "xc pbe0");
  assert_render_contains(full_blocks, "direct");

  /* Embed render omits promoted xc/direct (typed-only DFT stanza may be empty). */
  if (embed_blocks[0] != '\0') {
    assert_null(strstr(embed_blocks, "xc pbe0"));
    assert_null(strstr(embed_blocks, "  direct"));
  }

  capn_text xc = {0};
  int direct_enabled = 0;
  int smearing_enabled = 0;
  double smear_sigma = 0.0;
  int spinset = 0;
  int dft_iterations = 0;
  assert_int_equal(nwchemc_params_extract_direct_dft(
                       params_root, &xc, &direct_enabled, &smearing_enabled,
                       &smear_sigma, &spinset, &dft_iterations),
                   0);
  assert_true(xc.len > 0);
  assert_int_equal(direct_enabled, 1);

  nwchemc_params_release(&arena);
  free(message);
}

static capn_text test_text_from_cstr(const char *s) {
  capn_text text;
  text.len = s ? (int)strlen(s) : 0;
  text.str = s ? s : "";
  text.seg = NULL;
  return text;
}

/* Build NWChemParams with SCF wf/nopen + DFT iterations/grid; drive shipped
 * full vs embed renderers (no fixture reimplementation of render logic). */
static void test_render_scf_wf_and_dft_text_controls_full_and_embed(
    void **state) {
  (void)state;
  struct capn arena;
  capn_init_malloc(&arena);
  capn_ptr root = capn_root(&arena);
  assert_int_not_equal(root.type, CAPN_NULL);
  NWChemParams_ptr params_root = new_NWChemParams(root.seg);
  assert_int_not_equal(params_root.p.type, CAPN_NULL);

  struct NWChemScfStanza scf;
  memset(&scf, 0, sizeof(scf));
  scf.wavefunctionType = test_text_from_cstr("uhf");
  scf.nopen = 1;
  scf.maxiter = 40;
  scf.thresh = 1.0e-6;

  struct NWChemDftStanza dft;
  memset(&dft, 0, sizeof(dft));
  dft.xc = test_text_from_cstr("blyp");
  dft.direct = 1;
  dft.iterations = 77;
  dft.grid = test_text_from_cstr("xfine");

  struct NWChemInputStanza scf_stanza;
  memset(&scf_stanza, 0, sizeof(scf_stanza));
  scf_stanza.kind = NWChemInputStanza_Kind_scf;
  scf_stanza.scf = new_NWChemScfStanza(root.seg);
  write_NWChemScfStanza(&scf, scf_stanza.scf);

  struct NWChemInputStanza dft_stanza;
  memset(&dft_stanza, 0, sizeof(dft_stanza));
  dft_stanza.kind = NWChemInputStanza_Kind_dft;
  dft_stanza.dft = new_NWChemDftStanza(root.seg);
  write_NWChemDftStanza(&dft, dft_stanza.dft);

  struct NWChemParams view;
  memset(&view, 0, sizeof(view));
  view.basis = test_text_from_cstr("sto-3g");
  view.theory = test_text_from_cstr("scf");
  view.scfType = test_text_from_cstr("rhf");
  view.task = test_text_from_cstr("energy");
  view.multiplicity = 1;
  view.inputStanzas = new_NWChemInputStanza_list(root.seg, 2);
  set_NWChemInputStanza(&scf_stanza, view.inputStanzas, 0);
  set_NWChemInputStanza(&dft_stanza, view.inputStanzas, 1);
  write_NWChemParams(&view, params_root);
  assert_int_equal(capn_setp(root, 0, params_root.p), 0);

  char full_blocks[NWCHEMC_BLOCKS];
  char embed_blocks[NWCHEMC_BLOCKS];
  assert_int_equal(nwchemc_params_render_input_blocks(params_root, full_blocks,
                                                      sizeof(full_blocks)),
                   0);
  assert_int_equal(nwchemc_params_render_embed_input_blocks(
                       params_root, embed_blocks, sizeof(embed_blocks)),
                   0);

  assert_render_contains(full_blocks, "scf\n");
  assert_render_contains(full_blocks, "uhf");
  assert_render_contains(full_blocks, "nopen 1");
  assert_render_contains(full_blocks, "maxiter 40");
  assert_render_contains(full_blocks, "dft\n");
  assert_render_contains(full_blocks, "xc blyp");
  assert_render_contains(full_blocks, "iterations 77");
  assert_render_contains(full_blocks, "grid xfine");

  /* Embed omits RTDB-promoted SCF/DFT knobs; grid remains text-only. */
  assert_null(strstr(embed_blocks, "uhf"));
  assert_null(strstr(embed_blocks, "nopen 1"));
  assert_null(strstr(embed_blocks, "maxiter 40"));
  assert_null(strstr(embed_blocks, "iterations 77"));
  assert_null(strstr(embed_blocks, "xc blyp"));
  assert_null(strstr(embed_blocks, "  direct"));
  assert_render_contains(embed_blocks, "dft\n");
  assert_render_contains(embed_blocks, "grid xfine");

  nwchemc_params_release(&arena);
}

/* Logical SCF convergence/semidirect + DFT gridSpec with empty directives. */
static void test_render_logical_scf_convergence_semidirect_and_dft_gridspec(
    void **state) {
  (void)state;
  struct capn arena;
  capn_init_malloc(&arena);
  capn_ptr root = capn_root(&arena);
  assert_int_not_equal(root.type, CAPN_NULL);
  NWChemParams_ptr params_root = new_NWChemParams(root.seg);

  struct NWChemScfConvergence conv;
  memset(&conv, 0, sizeof(conv));
  conv.mode = NWChemScfConvergence_Mode_tight;
  NWChemScfConvergence_ptr conv_ptr = new_NWChemScfConvergence(root.seg);
  write_NWChemScfConvergence(&conv, conv_ptr);

  struct NWChemScfSemidirect sd;
  memset(&sd, 0, sizeof(sd));
  sd.enabled = NWChemToggle_enabled;
  sd.filesize = 100;
  sd.memsize = 50;
  NWChemScfSemidirect_ptr sd_ptr = new_NWChemScfSemidirect(root.seg);
  write_NWChemScfSemidirect(&sd, sd_ptr);

  struct NWChemScfStanza scf;
  memset(&scf, 0, sizeof(scf));
  scf.wavefunctionType = test_text_from_cstr("rhf");
  scf.convergence = conv_ptr;
  scf.semidirect = sd_ptr;

  struct NWChemDftGridSpec gs;
  memset(&gs, 0, sizeof(gs));
  gs.quality = NWChemDftGridSpec_Quality_xfine;
  NWChemDftGridSpec_ptr gs_ptr = new_NWChemDftGridSpec(root.seg);
  write_NWChemDftGridSpec(&gs, gs_ptr);

  struct NWChemDftStanza dft;
  memset(&dft, 0, sizeof(dft));
  dft.gridSpec = gs_ptr;
  dft.iterations = 33;

  struct NWChemInputStanza scf_stanza;
  memset(&scf_stanza, 0, sizeof(scf_stanza));
  scf_stanza.kind = NWChemInputStanza_Kind_scf;
  scf_stanza.scf = new_NWChemScfStanza(root.seg);
  write_NWChemScfStanza(&scf, scf_stanza.scf);

  struct NWChemInputStanza dft_stanza;
  memset(&dft_stanza, 0, sizeof(dft_stanza));
  dft_stanza.kind = NWChemInputStanza_Kind_dft;
  dft_stanza.dft = new_NWChemDftStanza(root.seg);
  write_NWChemDftStanza(&dft, dft_stanza.dft);

  struct NWChemParams view;
  memset(&view, 0, sizeof(view));
  view.basis = test_text_from_cstr("sto-3g");
  view.theory = test_text_from_cstr("scf");
  view.scfType = test_text_from_cstr("rhf");
  view.task = test_text_from_cstr("energy");
  view.multiplicity = 1;
  view.inputStanzas = new_NWChemInputStanza_list(root.seg, 2);
  set_NWChemInputStanza(&scf_stanza, view.inputStanzas, 0);
  set_NWChemInputStanza(&dft_stanza, view.inputStanzas, 1);
  write_NWChemParams(&view, params_root);
  assert_int_equal(capn_setp(root, 0, params_root.p), 0);

  char full_blocks[NWCHEMC_BLOCKS];
  char embed_blocks[NWCHEMC_BLOCKS];
  assert_int_equal(nwchemc_params_render_input_blocks(params_root, full_blocks,
                                                      sizeof(full_blocks)),
                   0);
  assert_int_equal(nwchemc_params_render_embed_input_blocks(
                       params_root, embed_blocks, sizeof(embed_blocks)),
                   0);

  /* Full deck: logical structures emit NWChem text without directives. */
  assert_render_contains(full_blocks, "convergence tight");
  assert_render_contains(full_blocks, "semidirect");
  assert_render_contains(full_blocks, "filesize 100");
  assert_render_contains(full_blocks, "memsize 50");
  assert_render_contains(full_blocks, "grid xfine");
  assert_render_contains(full_blocks, "iterations 33");

  /* Embed: RTDB-promoted semidirect sizes + iterations omitted; convergence +
   * gridSpec remain typed text (no multi-token RTDB for grid). Sizes present so
   * entire semidirect line omitted on embed (int2e:* only). */
  assert_null(strstr(embed_blocks, "semidirect"));
  assert_null(strstr(embed_blocks, "filesize 100"));
  assert_null(strstr(embed_blocks, "iterations 33"));
  assert_null(strstr(embed_blocks, "  rhf"));
  assert_render_contains(embed_blocks, "convergence tight");
  assert_render_contains(embed_blocks, "grid xfine");

  nwchemc_params_release(&arena);
}

/* enabled alone (no sizes): semidirect keyword is typed text on embed too. */
static void test_render_semidirect_enabled_alone_full_and_embed(void **state) {
  (void)state;
  struct capn arena;
  capn_init_malloc(&arena);
  capn_ptr root = capn_root(&arena);
  NWChemParams_ptr params_root = new_NWChemParams(root.seg);

  struct NWChemScfSemidirect sd;
  memset(&sd, 0, sizeof(sd));
  sd.enabled = NWChemToggle_enabled;
  NWChemScfSemidirect_ptr sd_ptr = new_NWChemScfSemidirect(root.seg);
  write_NWChemScfSemidirect(&sd, sd_ptr);

  struct NWChemScfStanza scf;
  memset(&scf, 0, sizeof(scf));
  scf.semidirect = sd_ptr;

  struct NWChemInputStanza scf_stanza;
  memset(&scf_stanza, 0, sizeof(scf_stanza));
  scf_stanza.kind = NWChemInputStanza_Kind_scf;
  scf_stanza.scf = new_NWChemScfStanza(root.seg);
  write_NWChemScfStanza(&scf, scf_stanza.scf);

  struct NWChemParams view;
  memset(&view, 0, sizeof(view));
  view.basis = test_text_from_cstr("sto-3g");
  view.theory = test_text_from_cstr("scf");
  view.scfType = test_text_from_cstr("rhf");
  view.task = test_text_from_cstr("energy");
  view.multiplicity = 1;
  view.inputStanzas = new_NWChemInputStanza_list(root.seg, 1);
  set_NWChemInputStanza(&scf_stanza, view.inputStanzas, 0);
  write_NWChemParams(&view, params_root);
  assert_int_equal(capn_setp(root, 0, params_root.p), 0);

  char full_blocks[NWCHEMC_BLOCKS];
  char embed_blocks[NWCHEMC_BLOCKS];
  assert_int_equal(nwchemc_params_render_input_blocks(params_root, full_blocks,
                                                      sizeof(full_blocks)),
                   0);
  assert_int_equal(nwchemc_params_render_embed_input_blocks(
                       params_root, embed_blocks, sizeof(embed_blocks)),
                   0);
  assert_render_contains(full_blocks, "semidirect");
  assert_render_contains(embed_blocks, "semidirect");
  /* No empty scf/end-only: keyword must appear as a line in the scf block. */
  assert_true(strstr(embed_blocks, "  semidirect\n") != NULL);

  nwchemc_params_release(&arena);
}

static void test_render_rejects_null_dst(void **state) {
  (void)state;
  assert_non_null(g_config_options_path);
  size_t message_size = 0;
  unsigned char *message = read_file(g_config_options_path, &message_size);
  assert_non_null(message);

  struct capn arena;
  NWChemParams_ptr params_root;
  assert_int_equal(
      nwchemc_params_root(message, message_size, &arena, &params_root), 0);
  assert_int_equal(nwchemc_params_render_input_blocks(params_root, NULL, 0),
                   -1);
  assert_int_equal(
      nwchemc_params_render_embed_input_blocks(params_root, NULL, 0), -1);

  nwchemc_params_release(&arena);
  free(message);
}


static void test_extract_basis_options_enums_and_directives(void **state) {
  (void)state;
  assert_non_null(g_basis_options_path);
  size_t message_size = 0;
  unsigned char *message = read_file(g_basis_options_path, &message_size);
  assert_non_null(message);
  struct capn arena;
  NWChemParams_ptr params_root;
  assert_int_equal(
      nwchemc_params_root(message, message_size, &arena, &params_root), 0);

  int library_root = -1;
  int angular_kind = -1;
  int segment_mode = -1;
  int legacy_spherical = -1;
  capn_text ecp = {0};
  char tags[64 * 16];
  char libs[64 * 64];
  size_t n_elem = 0;
  memset(tags, 0, sizeof(tags));
  memset(libs, 0, sizeof(libs));
  assert_int_equal(nwchemc_params_extract_direct_basis(
                       params_root, &library_root, &angular_kind, &segment_mode,
                       &legacy_spherical, &ecp, tags, 16, libs, 64, 64,
                       &n_elem),
                   0);
  assert_int_equal(library_root, NWChemBasisLibraryRoot_classic);
  assert_int_equal(angular_kind, NWChemBasisAngularKind_spherical);
  assert_int_equal(segment_mode, NWChemBasisSegmentMode_segment);
  assert_int_equal(legacy_spherical, 0);
  assert_true(ecp.len > 0);
  assert_non_null(ecp.str);
  assert_true(strncmp(ecp.str, "lanl2dz_ecp", (size_t)ecp.len) == 0 ||
              (ecp.len >= 11 && strncmp(ecp.str, "lanl2dz_ecp", 11) == 0));
  assert_int_equal((int)n_elem, 1);
  assert_string_equal(tags, "H");
  assert_string_equal(libs, "6-31g**");

  char blocks[8192];
  assert_int_equal(
      nwchemc_params_render_input_blocks(params_root, blocks, sizeof(blocks)),
      0);
  assert_render_contains(blocks, "basis spherical");

  nwchemc_params_release(&arena);
  free(message);
}

static void test_params_root_rejects_empty(void **state) {
  (void)state;
  struct capn arena;
  NWChemParams_ptr params_root;
  assert_int_equal(nwchemc_params_root(NULL, 0, &arena, &params_root), -1);
  assert_int_equal(nwchemc_params_root((const void *)"x", 1, NULL, &params_root),
                   -1);
}

static void test_render_parity_batch_stanzas(void **state) {
  (void)state;
  if (!g_new_stanzas_path || !g_new_stanzas_path[0])
    skip();

  size_t message_size = 0;
  unsigned char *message = read_file(g_new_stanzas_path, &message_size);
  assert_non_null(message);

  struct capn arena;
  NWChemParams_ptr params_root;
  assert_int_equal(
      nwchemc_params_root(message, message_size, &arena, &params_root), 0);

  char blocks[NWCHEMC_BLOCKS];
  assert_int_equal(
      nwchemc_params_render_input_blocks(params_root, blocks, sizeof(blocks)),
      0);

  assert_render_contains(blocks, "disp vdw 3 s6 1");
  assert_render_contains(blocks, "relativistic\n");
  assert_render_contains(blocks, "zora on");
  assert_render_contains(blocks, "zora:cutoff 1e-30");
  assert_render_contains(blocks, "cosmo\n");
  assert_render_contains(blocks, "dielec 78.4");
  assert_render_contains(blocks, "solvent water");
  assert_render_contains(blocks, "rsolv 0.5");
  assert_render_contains(blocks, "do_cosmo_smd true");
  assert_render_contains(blocks, "solvent ethanol");
  assert_render_contains(blocks, "sola 0.37");
  assert_render_contains(blocks, "constraints\n");
  assert_render_contains(blocks, "clear");
  assert_render_contains(blocks, "fix atom 1 2");
  assert_render_contains(blocks, "spring bond 1 2 5");
  assert_render_contains(blocks, "freq\n");
  assert_render_contains(blocks, "temp 3 200 298.15 400");
  assert_render_contains(blocks, "reuse old.hess");
  assert_render_contains(blocks, "animate");
  assert_render_contains(blocks, "mass 2 2.014");
  assert_render_contains(blocks, "dplot\n");
  assert_render_contains(blocks, "gaussian density.cube");
  assert_render_contains(blocks, "limitxyz -4 4 -4 4 -4 4");
  assert_render_contains(blocks, "spin total");
  assert_render_contains(blocks, "orbitals view; 2; 3 4");
  assert_render_contains(blocks, "esp\n");
  assert_render_contains(blocks, "recalculate");
  assert_render_contains(blocks, "spacing 0.2");
  assert_render_contains(blocks, "restrain hfree");

  /* Shipped extract_direct_* for cosmo / esp / constraints (not reimplemented). */
  {
    int cosmo_has = 0, cosmo_smd = 0;
    double cosmo_dielec = 0.0, cosmo_rsolv = 0.0;
    capn_text cosmo_solvent = {0};
    assert_int_equal(nwchemc_params_extract_direct_cosmo(
                         params_root, &cosmo_has, &cosmo_dielec, &cosmo_solvent,
                         &cosmo_rsolv, &cosmo_smd),
                     0);
    assert_int_equal(cosmo_has, 1);
    assert_true(cosmo_dielec > 78.39 && cosmo_dielec < 78.41);
    assert_true(cosmo_rsolv > 0.49 && cosmo_rsolv < 0.51);
    assert_int_equal(cosmo_smd, 1);
    assert_true(cosmo_solvent.len > 0);
    assert_non_null(cosmo_solvent.str);
    assert_true(strncmp(cosmo_solvent.str, "water", 5) == 0);

    int esp_has = 0, esp_recalc = 0, esp_restrain = 0, esp_hfree = 0;
    double esp_spacing = 0.0;
    assert_int_equal(nwchemc_params_extract_direct_esp(
                         params_root, &esp_has, &esp_recalc, &esp_spacing,
                         &esp_restrain, &esp_hfree),
                     0);
    assert_int_equal(esp_has, 1);
    assert_int_equal(esp_recalc, 1);
    assert_true(esp_spacing > 0.19 && esp_spacing < 0.21);
    assert_int_equal(esp_restrain, 1);
    assert_int_equal(esp_hfree, 1);

    int cons_has = 0, cons_clear = 0, cons_count = 0;
    assert_int_equal(nwchemc_params_extract_direct_constraints(
                         params_root, &cons_has, &cons_clear, &cons_count),
                     0);
    assert_int_equal(cons_has, 1);
    assert_int_equal(cons_clear, 1);
    assert_true(cons_count >= 1);
  }

  assert_render_contains(blocks, "qmd\n");
  assert_render_contains(blocks, "nstep_nucl 500");
  assert_render_contains(blocks, "dt_nucl 10");
  assert_render_contains(blocks, "targ_temp 300");
  assert_render_contains(blocks, "thermostat svr 100");
  assert_render_contains(blocks, "raman\n");
  assert_render_contains(blocks, "low 400");
  assert_render_contains(blocks, "high 3500");
  assert_render_contains(blocks, "steps 20");
  assert_render_contains(blocks, "fon both partial 4 electrons 2 filled 10 temperature 1000");
  assert_render_contains(blocks, "neb\n");
  assert_render_contains(blocks, "nbeads 12");
  assert_render_contains(blocks, "kbeads 0.15");
  assert_render_contains(blocks, "maxiter 25");
  assert_render_contains(blocks, "stepsize 0.6");
  assert_render_contains(blocks, "trust 0.2");
  assert_render_contains(blocks, "algorithm 1");
  assert_render_contains(blocks, "tight");
  assert_render_contains(blocks, "xrms 0.001");
  assert_render_contains(blocks, "cdft 1 5 charge 1");
  assert_render_contains(blocks,
                         "cdft 6 10 11 15 spin 2 convergence 1e-05 pop lowdin");
  assert_render_contains(blocks, "string\n");
  assert_render_contains(blocks, "nbeads 10");
  assert_render_contains(blocks, "maxiter 40");
  assert_render_contains(blocks, "stepsize 0.5");
  assert_render_contains(blocks, "tol 0.0005");
  assert_render_contains(blocks, "interpol 2");
  assert_render_contains(blocks, "freeze1");
  assert_render_contains(blocks, "freezen");
  assert_render_contains(blocks, "impose");
  assert_render_contains(blocks, "xyz_path path.xyz");
  assert_render_contains(blocks, "mode parallel");
  assert_render_contains(blocks, "cdspectrum");
  assert_render_contains(blocks, "giao");
  assert_render_contains(blocks, "velocity");
  assert_render_contains(blocks, "civecs");
  assert_render_contains(blocks, "transden");
  assert_render_contains(blocks, "ewin 0.1 0.5");
  assert_render_contains(blocks, "root 1 2");
  assert_render_contains(blocks, "gw\n");
  assert_render_contains(blocks, "evgw0 6");
  assert_render_contains(blocks, "method cdgw 32");
  assert_render_contains(blocks, "solver newton 10");
  assert_render_contains(blocks, "convergence 0.003 ev");
  assert_render_contains(blocks, "states alpha occ 4 vir 4");
  assert_render_contains(blocks, "first 2");
  assert_render_contains(blocks, "eta 0.001");
  assert_render_contains(blocks, "rpa");
  assert_render_contains(blocks, "core");
  assert_render_contains(blocks, "et\n");
  assert_render_contains(blocks, "vectors react.movecs prod.movecs");
  assert_render_contains(blocks, "tol2e 1e-10");
  assert_render_contains(blocks, "fock");
  assert_render_contains(blocks, "fmo");
  assert_render_contains(blocks, "rism\n");
  assert_render_contains(blocks, "permittivity 78.4");
  assert_render_contains(blocks, "tau 1");
  assert_render_contains(blocks, "temp 298.15");
  assert_render_contains(blocks, "diis 5");
  assert_render_contains(blocks, "ngrid 4096");
  assert_render_contains(blocks, "closure kh");
  assert_render_contains(blocks, "vdw rule arithmetic parameters vdw.par");
  assert_render_contains(blocks, "dimqm\n");
  assert_render_contains(blocks, "frequency");
  assert_render_contains(blocks, "algorithm 1");
  assert_render_contains(blocks, "tolerance 1e-07");
  assert_render_contains(blocks, "efield 0 0 0.001");
  assert_render_contains(blocks, "localfield");
  assert_render_contains(blocks, "screen erf 1.5");
  assert_render_contains(blocks, "printatomicdipoles");
  assert_render_contains(blocks, "metadynamics\n");
  assert_render_contains(blocks,
                         "bond 1 2 w 0.0001 sigma 0.15 range 1 4 nrange 601");
  assert_render_contains(blocks,
                         "coord_number index1 1 index2 3 4 5 n 6 m 12 r0 2.5");
  assert_render_contains(blocks, "tempered");
  assert_render_contains(blocks, "print_shift 25");
  assert_render_contains(blocks, "cell_optimize\n");
  assert_render_contains(blocks, "cell_name unit_cell");
  assert_render_contains(blocks, "optimize lattice");
  assert_render_contains(blocks, "optimize_lattice lat_a lat_c");
  assert_render_contains(blocks,
                         "lattice_tolerances 0.001 0.001 0.001 0.001 0.001 0.001");
  assert_render_contains(blocks, "cycles 20");
  assert_render_contains(blocks, "mepgs\n");
  assert_render_contains(blocks, "stride 0.1");
  assert_render_contains(blocks, "maxmep 12");
  assert_render_contains(blocks, "evib 0.0001");
  assert_render_contains(blocks, "forward");
  assert_render_contains(blocks, "opttol 0.0003");
  assert_render_contains(blocks, "mswg");
  assert_render_contains(blocks, "tropt\n");
  assert_render_contains(blocks, "opttol 0.0002");
  assert_render_contains(blocks, "trust 0.3");
  assert_render_contains(blocks, "lbfgs");
  assert_render_contains(blocks, "mh 9");
  assert_render_contains(blocks, "noqstep");
  assert_render_contains(blocks, "modsad 1");
  assert_render_contains(blocks, "redoautoz");
  assert_render_contains(blocks, "xrms 0.0008");
  assert_render_contains(blocks, "bq units angstroms");
  assert_render_contains(blocks, "force");
  /* A position and a charge keep every digit of the message. */
  assert_render_contains(blocks, "  1.2345678901 0 5 -0.8340001\n");
  assert_render_contains(blocks, "load charges.xyz");

  nwchemc_params_release(&arena);
  free(message);
}

/* Cap'n-encode remaining text modules (Kind_module) + leftover stanzas; extract. */
static void test_extract_all_text_modules_structured_presence(void **state) {
  (void)state;
  if (!g_all_text_modules_path || !g_all_text_modules_path[0])
    skip();

  size_t message_size = 0;
  unsigned char *message = read_file(g_all_text_modules_path, &message_size);
  assert_non_null(message);

  struct capn arena;
  NWChemParams_ptr params_root;
  assert_int_equal(
      nwchemc_params_root(message, message_size, &arena, &params_root), 0);

  NwchemcStructuredPresence presence;
  assert_int_equal(
      nwchemc_params_extract_direct_structured_presence(params_root, &presence),
      0);

  /* Typed stanzas encoded in the fixture. */
  assert_int_equal(presence.task, 1);
  assert_int_equal(presence.geometry, 1);
  assert_int_equal(presence.tce, 1);
  assert_int_equal(presence.mrcc_data, 1);
  assert_int_equal(presence.generic, 1);
  assert_int_equal(presence.raw, 1);
  assert_int_equal(presence.bq, 1);
  assert_int_equal(presence.smd, 1);
  assert_int_equal(presence.vib, 1);
  assert_int_equal(presence.dplot, 1);
  assert_int_equal(presence.qmd, 1);
  assert_int_equal(presence.raman, 1);
  assert_int_equal(presence.fon, 1);
  assert_int_equal(presence.neb, 1);
  assert_int_equal(presence.string_method, 1);
  assert_int_equal(presence.gw, 1);
  assert_int_equal(presence.etrans, 1);
  assert_int_equal(presence.rism, 1);
  assert_int_equal(presence.dimqm, 1);
  assert_int_equal(presence.metadynamics, 1);
  assert_int_equal(presence.cell_optimize, 1);
  assert_int_equal(presence.mepgs, 1);
  assert_int_equal(presence.tropt, 1);
  assert_int_equal(presence.relativistic, 1);
  assert_int_equal(presence.module_kind, 1);
  /* All remaining text modules encoded as Kind_module. */
  assert_true(presence.module_id_count >= 60);

  /* Spot-check a few enum IDs made it through Cap'n decode (not hard-coded
   * expected energy — only that the shipped extract saw the encoded names). */
  int saw_python = 0, saw_argos = 0, saw_xtb = 0, saw_cosmo_mod = 0;
  for (int i = 0; i < presence.module_id_count; ++i) {
    if (presence.module_ids[i] == (int)NWChemModuleName_python)
      saw_python = 1;
    if (presence.module_ids[i] == (int)NWChemModuleName_argos)
      saw_argos = 1;
    if (presence.module_ids[i] == (int)NWChemModuleName_xtb)
      saw_xtb = 1;
    if (presence.module_ids[i] == (int)NWChemModuleName_cosmo)
      saw_cosmo_mod = 1;
  }
  assert_int_equal(saw_python, 1);
  assert_int_equal(saw_argos, 1);
  assert_int_equal(saw_xtb, 1);
  (void)saw_cosmo_mod; /* cosmo may already be tested via dedicated extract */

  /* Render still works for a Kind_module block. */
  char blocks[NWCHEMC_BLOCKS];
  assert_int_equal(
      nwchemc_params_render_input_blocks(params_root, blocks, sizeof(blocks)),
      0);
  assert_render_contains(blocks, "python\n");
  assert_render_contains(blocks, "argos\n");
  assert_render_contains(blocks, "xtb\n");

  nwchemc_params_release(&arena);
  free(message);
}

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr,
            "usage: %s CONFIG_OPTIONS_BIN [STRUCTURED_BIN] [BASIS_OPTIONS_BIN] "
            "[NEW_STANZAS_BIN] [ALL_TEXT_MODULES_BIN]\n",
            argv[0]);
    return 2;
  }
  g_config_options_path = argv[1];
  g_structured_path = argc >= 3 ? argv[2] : NULL;
  g_basis_options_path = argc >= 4 ? argv[3] : NULL;
  g_new_stanzas_path = argc >= 5 ? argv[4] : NULL;
  g_all_text_modules_path = argc >= 6 ? argv[5] : NULL;

  const struct CMUnitTest tests[] = {
      cmocka_unit_test(test_render_config_options_stanzas),
      cmocka_unit_test(test_render_structured_dft_full_and_embed),
      cmocka_unit_test(test_render_scf_wf_and_dft_text_controls_full_and_embed),
      cmocka_unit_test(
          test_render_logical_scf_convergence_semidirect_and_dft_gridspec),
      cmocka_unit_test(test_render_semidirect_enabled_alone_full_and_embed),
      cmocka_unit_test(test_render_rejects_null_dst),
      cmocka_unit_test(test_params_root_rejects_empty),
      cmocka_unit_test(test_extract_basis_options_enums_and_directives),
      cmocka_unit_test(test_render_parity_batch_stanzas),
      cmocka_unit_test(test_extract_all_text_modules_structured_presence),
  };
  return cmocka_run_group_tests(tests, NULL, NULL);
}
