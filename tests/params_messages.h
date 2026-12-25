/* NWChemParams messages that a test builds itself. Include cmocka.h first. */
#ifndef NWCHEMC_TESTS_PARAMS_MESSAGES_H
#define NWCHEMC_TESTS_PARAMS_MESSAGES_H

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "Potentials.capnp.h"
#include <capn.h>

struct test_params {
  const char *basis;
  const char *theory;
  const char *scf_type;
  const char *task;
  /* A singlet when 0. */
  int multiplicity;
  const char *engine_path;
  const char *scratch_dir;
  const char *permanent_dir;
  /* Written as the only entry of inputBlocks. */
  const char *input_text;
  /* A bq stanza: x, y, z in Angstrom and the charge in units of the proton
   * charge. */
  int n_charges;
  double (*charges)[4];
  /* A dplot stanza with this title. */
  const char *dplot_title;
  /* An scf stanza with this wavefunctionType. */
  const char *wavefunction_type;
  /* A dft stanza with odft. */
  int odft;
};

static inline capn_text test_text_from_cstr(const char *s) {
  capn_text text;
  text.len = s ? (int)strlen(s) : 0;
  text.str = s ? s : "";
  text.seg = NULL;
  return text;
}

/* Writes the message flat and frees the arena. The caller frees the result. */
static inline unsigned char *flat_message(struct capn *arena, size_t *size) {
  size_t capacity = 4096u;
  unsigned char *buffer = NULL;
  int written = -1;
  for (int attempt = 0; attempt < 16 && written < 0; ++attempt) {
    unsigned char *grown = (unsigned char *)realloc(buffer, capacity);
    assert_non_null(grown);
    buffer = grown;
    written = capn_write_mem(arena, buffer, capacity, 0);
    capacity *= 2u;
  }
  assert_true(written > 0);
  *size = (size_t)written;

  capn_free(arena);
  return buffer;
}

/* A flat message. The caller frees it. */
static inline unsigned char *make_params_message(const struct test_params *p,
                                                 size_t *params_size) {
  struct capn arena;
  capn_init_malloc(&arena);
  capn_ptr root = capn_root(&arena);
  assert_int_not_equal(root.type, CAPN_NULL);
  NWChemParams_ptr params = new_NWChemParams(root.seg);
  assert_int_not_equal(params.p.type, CAPN_NULL);

  struct NWChemParams view;
  memset(&view, 0, sizeof(view));
  view.basis = test_text_from_cstr(p->basis);
  view.theory = test_text_from_cstr(p->theory);
  view.scfType = test_text_from_cstr(p->scf_type);
  view.multiplicity = p->multiplicity ? p->multiplicity : 1;
  view.enginePath = test_text_from_cstr(p->engine_path);
  view.scratchDir = test_text_from_cstr(p->scratch_dir);
  view.permanentDir = test_text_from_cstr(p->permanent_dir);
  view.task = test_text_from_cstr(p->task);
  if (p->input_text) {
    view.inputBlocks = capn_new_ptr_list(root.seg, 1);
    assert_int_equal(
        capn_set_text(view.inputBlocks, 0, test_text_from_cstr(p->input_text)),
        0);
  }
  const int n_stanzas = (p->n_charges > 0) + (p->dplot_title != NULL) +
                        (p->wavefunction_type != NULL) + (p->odft != 0);
  int next = 0;
  if (n_stanzas > 0)
    view.inputStanzas = new_NWChemInputStanza_list(root.seg, n_stanzas);
  if (p->n_charges > 0) {
    struct NWChemBqStanza bq;
    memset(&bq, 0, sizeof(bq));
    bq.units = test_text_from_cstr("angstroms");
    bq.charges = new_NWChemBqCharge_list(root.seg, p->n_charges);
    for (int i = 0; i < p->n_charges; ++i) {
      struct NWChemBqCharge q = {p->charges[i][0], p->charges[i][1],
                                 p->charges[i][2], p->charges[i][3]};
      set_NWChemBqCharge(&q, bq.charges, i);
    }
    struct NWChemInputStanza stanza;
    memset(&stanza, 0, sizeof(stanza));
    stanza.kind = NWChemInputStanza_Kind_bq;
    stanza.bq = new_NWChemBqStanza(root.seg);
    write_NWChemBqStanza(&bq, stanza.bq);
    set_NWChemInputStanza(&stanza, view.inputStanzas, next++);
  }
  if (p->dplot_title) {
    struct NWChemDplotStanza dplot;
    memset(&dplot, 0, sizeof(dplot));
    dplot.title = test_text_from_cstr(p->dplot_title);
    struct NWChemInputStanza stanza;
    memset(&stanza, 0, sizeof(stanza));
    stanza.kind = NWChemInputStanza_Kind_dplot;
    stanza.dplot = new_NWChemDplotStanza(root.seg);
    write_NWChemDplotStanza(&dplot, stanza.dplot);
    set_NWChemInputStanza(&stanza, view.inputStanzas, next++);
  }
  if (p->wavefunction_type) {
    struct NWChemScfStanza scf;
    memset(&scf, 0, sizeof(scf));
    scf.wavefunctionType = test_text_from_cstr(p->wavefunction_type);
    struct NWChemInputStanza stanza;
    memset(&stanza, 0, sizeof(stanza));
    stanza.kind = NWChemInputStanza_Kind_scf;
    stanza.scf = new_NWChemScfStanza(root.seg);
    write_NWChemScfStanza(&scf, stanza.scf);
    set_NWChemInputStanza(&stanza, view.inputStanzas, next++);
  }
  if (p->odft) {
    struct NWChemDftStanza dft;
    memset(&dft, 0, sizeof(dft));
    dft.odft = 1;
    struct NWChemInputStanza stanza;
    memset(&stanza, 0, sizeof(stanza));
    stanza.kind = NWChemInputStanza_Kind_dft;
    stanza.dft = new_NWChemDftStanza(root.seg);
    write_NWChemDftStanza(&dft, stanza.dft);
    set_NWChemInputStanza(&stanza, view.inputStanzas, next++);
  }
  write_NWChemParams(&view, params);
  assert_int_equal(capn_setp(root, 0, params.p), 0);

  return flat_message(&arena, params_size);
}

/* A flat ForceInput message in Angstrom. The caller frees it. */
static inline unsigned char *
make_force_input_message(int n_atoms, const double *positions_ang,
                         const int *atomic_numbers, int charge,
                         int multiplicity, size_t *size) {
  struct capn arena;
  capn_init_malloc(&arena);
  capn_ptr root = capn_root(&arena);
  assert_int_not_equal(root.type, CAPN_NULL);
  ForceInput_ptr input = new_ForceInput(root.seg);
  assert_int_not_equal(input.p.type, CAPN_NULL);

  struct ForceInput view;
  memset(&view, 0, sizeof(view));
  view.lengthUnit = test_text_from_cstr("angstrom");
  view.energyUnit = test_text_from_cstr("hartree");
  view.hasCharge = 1;
  view.charge = charge;
  view.hasMultiplicity = 1;
  view.multiplicity = multiplicity;
  view.pos = capn_new_list64(root.seg, 3 * n_atoms);
  for (int i = 0; i < 3 * n_atoms; ++i)
    assert_int_equal(
        capn_set64(view.pos, i, capn_from_f64(positions_ang[i])), 0);
  view.atmnrs = capn_new_list32(root.seg, n_atoms);
  for (int i = 0; i < n_atoms; ++i)
    assert_int_equal(
        capn_set32(view.atmnrs, i, (uint32_t)atomic_numbers[i]), 0);
  write_ForceInput(&view, input);
  assert_int_equal(capn_setp(root, 0, input.p), 0);
  return flat_message(&arena, size);
}

#endif /* NWCHEMC_TESTS_PARAMS_MESSAGES_H */
