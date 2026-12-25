/* A stand-in for the NWChem embed layer behind src/nwchemc.c. It accepts every
 * setting and answers each calculation with numbers that tell the values
 * apart. nwchemc_apply_f, which decodes NWChemParams in Fortran, is the real
 * one. */
#include <stddef.h>
#include <stdio.h>

static double g_last_energy_h = -1.0;
static int g_fail = 0;
static char g_fail_msg[512];

/* The next energy or gradient returns this text and a nonzero status.
 * A null or empty message clears that, so a later call succeeds again. */
void nwchemc_fake_set_error(const char *message) {
  if (!message || !message[0]) {
    g_fail = 0;
    g_fail_msg[0] = '\0';
    return;
  }
  g_fail = 1;
  snprintf(g_fail_msg, sizeof(g_fail_msg), "%s", message);
}

static int fail_if_requested(char *errmsg, int errmsg_len) {
  if (!g_fail)
    return 0;
  snprintf(errmsg, (size_t)errmsg_len, "%s", g_fail_msg);
  return -1;
}

void nwchemc_embed_init(void) {}
void nwchemc_embed_finalize(void) {}
int nwchemc_embed_available(void) { return 1; }
int nwchemc_embed_reset_rtdb(void) { return 0; }

int nwchemc_embed_set_config(const char *basis, int basis_len,
                             const char *theory, int theory_len,
                             const char *scf_type, int scf_len,
                             const int *charge, const int *mult,
                             const char *input_blocks, int input_blocks_len) {
  (void)basis; (void)basis_len; (void)theory; (void)theory_len;
  (void)scf_type; (void)scf_len; (void)charge; (void)mult;
  (void)input_blocks; (void)input_blocks_len;
  return 0;
}
int nwchemc_embed_set_dft_direct(const char *xc, int xc_len, int direct_enabled,
                                 int smearing_enabled,
                                 double smear_sigma_hartree,
                                 int smearing_spinset) {
  (void)xc; (void)xc_len; (void)direct_enabled; (void)smearing_enabled;
  (void)smear_sigma_hartree; (void)smearing_spinset;
  return 0;
}
int nwchemc_embed_set_basis_direct(int library_root, int angular_kind,
                                   int segment_mode, int legacy_spherical,
                                   const char *ecp_name, int ecp_len,
                                   int elem_n, const char *elem_tags,
                                   const char *elem_libs) {
  (void)library_root; (void)angular_kind; (void)segment_mode;
  (void)legacy_spherical; (void)ecp_name; (void)ecp_len;
  (void)elem_n; (void)elem_tags; (void)elem_libs;
  return 0;
}
/* set_scf_direct / apply_params provided by nwchemc_apply_f (capnp-fortran). */
int nwchemc_embed_set_driver_direct(int has_options, int maxiter,
                                    int tolerance_mode, double gmax_tol,
                                    double grms_tol, double xmax_tol,
                                    double xrms_tol) {
  (void)has_options; (void)maxiter; (void)tolerance_mode; (void)gmax_tol;
  (void)grms_tol; (void)xmax_tol; (void)xrms_tol;
  return 0;
}
int nwchemc_embed_set_nwpw_direct(int has_options, double energy_cutoff,
                                  double wavefunction_cutoff,
                                  double ewald_rcut, int ewald_ncut) {
  (void)has_options; (void)energy_cutoff; (void)wavefunction_cutoff;
  (void)ewald_rcut; (void)ewald_ncut;
  return 0;
}
int nwchemc_embed_set_brillouin_zone(int has_options, const char *zone_name,
                                     int zone_name_len, int monkhorst_pack_x,
                                     int monkhorst_pack_y, int monkhorst_pack_z,
                                     int max_kpoints_print,
                                     const double *kvectors,
                                     int kvector_count) {
  (void)has_options; (void)zone_name; (void)zone_name_len;
  (void)monkhorst_pack_x; (void)monkhorst_pack_y; (void)monkhorst_pack_z;
  (void)max_kpoints_print; (void)kvectors; (void)kvector_count;
  return 0;
}
int nwchemc_embed_set_brillouin_dos_zones(const char *zone_names,
                                          const int *zone_grids, int count) {
  (void)zone_names; (void)zone_grids; (void)count;
  return 0;
}
int nwchemc_embed_set_pseudopotentials(const char *elements,
                                       const int *library_types,
                                       const char *library_names, int count) {
  (void)elements; (void)library_types; (void)library_names; (void)count;
  return 0;
}
int nwchemc_embed_set_rtdb_strings(const char *keys, const char *values,
                                   int count) {
  (void)keys; (void)values; (void)count;
  return 0;
}
int nwchemc_embed_set_rtdb_values(const char *keys, const int *value_types,
                                  const int *value_counts, const char *values,
                                  int count) {
  (void)keys; (void)value_types; (void)value_counts; (void)values;
  (void)count;
  return 0;
}
int nwchemc_embed_last_energy(double *energy_h) {
  if (!energy_h)
    return -1;
  *energy_h = g_last_energy_h;
  return 0;
}
int nwchemc_embed_energy_only(const int *n_atoms, const double *positions_ang,
                              const int *atomic_numbers, const int *charge,
                              const int *multiplicity, double *energy_h,
                              char *errmsg, int errmsg_len) {
  (void)n_atoms; (void)positions_ang; (void)atomic_numbers; (void)charge;
  (void)multiplicity;
  if (fail_if_requested(errmsg, errmsg_len) != 0)
    return -1;
  g_last_energy_h = -1.0;
  *energy_h = g_last_energy_h;
  snprintf(errmsg, (size_t)errmsg_len, "ok");
  return 0;
}
int nwchemc_embed_energy_only_cell(const int *n_atoms,
                                   const double *positions_ang,
                                   const int *atomic_numbers,
                                   const double *cell_ang, const int *has_cell,
                                   const int *charge, const int *multiplicity,
                                   double *energy_h, char *errmsg,
                                   int errmsg_len) {
  (void)cell_ang; (void)has_cell;
  return nwchemc_embed_energy_only(n_atoms, positions_ang, atomic_numbers,
                                   charge, multiplicity, energy_h, errmsg,
                                   errmsg_len);
}
int nwchemc_embed_energy_grad(const int *n_atoms, const double *positions_ang,
                              const int *atomic_numbers, const int *charge,
                              const int *multiplicity, double *energy_h,
                              double *grad_h_bohr, char *errmsg,
                              int errmsg_len) {
  (void)positions_ang; (void)atomic_numbers; (void)charge; (void)multiplicity;
  if (fail_if_requested(errmsg, errmsg_len) != 0)
    return -1;
  int ndof = (*n_atoms) * 3;
  g_last_energy_h = -1.0;
  *energy_h = g_last_energy_h;
  for (int i = 0; i < ndof; ++i)
    grad_h_bohr[i] = (double)(i + 1);
  snprintf(errmsg, (size_t)errmsg_len, "ok");
  return 0;
}
int nwchemc_embed_energy_grad_cell(const int *n_atoms,
                                   const double *positions_ang,
                                   const int *atomic_numbers,
                                   const double *cell_ang, const int *has_cell,
                                   const int *charge, const int *multiplicity,
                                   double *energy_h, double *grad_h_bohr,
                                   char *errmsg, int errmsg_len) {
  (void)cell_ang; (void)has_cell;
  return nwchemc_embed_energy_grad(n_atoms, positions_ang, atomic_numbers,
                                   charge, multiplicity, energy_h, grad_h_bohr,
                                   errmsg, errmsg_len);
}
int nwchemc_embed_hessian(const int *n_atoms, const double *positions_ang,
                          const int *atomic_numbers, const int *charge,
                          const int *multiplicity, double *hessian_h_bohr2,
                          char *errmsg, int errmsg_len) {
  (void)positions_ang; (void)atomic_numbers; (void)charge; (void)multiplicity;
  int ndof = (*n_atoms) * 3;
  g_last_energy_h = -1.125;
  for (int i = 0; i < ndof * ndof; ++i)
    hessian_h_bohr2[i] = (double)(i + 1);
  snprintf(errmsg, (size_t)errmsg_len, "ok");
  return 0;
}
int nwchemc_embed_analytic_hessian(const int *n_atoms,
                                   const double *positions_ang,
                                   const int *atomic_numbers, const int *charge,
                                   const int *multiplicity,
                                   double *hessian_h_bohr2, char *errmsg,
                                   int errmsg_len) {
  return nwchemc_embed_hessian(n_atoms, positions_ang, atomic_numbers, charge,
                               multiplicity, hessian_h_bohr2, errmsg,
                               errmsg_len);
}
int nwchemc_embed_hessian_cell(const int *n_atoms, const double *positions_ang,
                               const int *atomic_numbers,
                               const double *cell_ang, const int *has_cell,
                               const int *charge, const int *multiplicity,
                               double *hessian_h_bohr2, char *errmsg,
                               int errmsg_len) {
  (void)cell_ang; (void)has_cell;
  return nwchemc_embed_hessian(n_atoms, positions_ang, atomic_numbers, charge,
                               multiplicity, hessian_h_bohr2, errmsg,
                               errmsg_len);
}
int nwchemc_embed_dipole(const int *n_atoms, const double *positions_ang,
                         const int *atomic_numbers, const int *charge,
                         const int *multiplicity, double *energy_h,
                         double *dipole_au, char *errmsg, int errmsg_len) {
  (void)n_atoms; (void)positions_ang; (void)atomic_numbers; (void)charge;
  (void)multiplicity;
  g_last_energy_h = -1.25;
  *energy_h = g_last_energy_h;
  dipole_au[0] = 0.1; dipole_au[1] = 0.2; dipole_au[2] = 0.3;
  snprintf(errmsg, (size_t)errmsg_len, "ok");
  return 0;
}
int nwchemc_embed_dipole_cell(const int *n_atoms, const double *positions_ang,
                              const int *atomic_numbers, const double *cell_ang,
                              const int *has_cell, const int *charge,
                              const int *multiplicity, double *energy_h,
                              double *dipole_au, char *errmsg, int errmsg_len) {
  (void)cell_ang; (void)has_cell;
  return nwchemc_embed_dipole(n_atoms, positions_ang, atomic_numbers, charge,
                              multiplicity, energy_h, dipole_au, errmsg,
                              errmsg_len);
}
int nwchemc_embed_polarizability(const int *n_atoms,
                                 const double *positions_ang,
                                 const int *atomic_numbers, const int *charge,
                                 const int *multiplicity, double *energy_h,
                                 double *polarizability_au, char *errmsg,
                                 int errmsg_len) {
  (void)n_atoms; (void)positions_ang; (void)atomic_numbers; (void)charge;
  (void)multiplicity;
  g_last_energy_h = -1.3;
  *energy_h = g_last_energy_h;
  for (int i = 0; i < 12; ++i)
    polarizability_au[i] = 0.01 * (double)(i + 1);
  snprintf(errmsg, (size_t)errmsg_len, "ok");
  return 0;
}
int nwchemc_embed_polarizability_cell(
    const int *n_atoms, const double *positions_ang, const int *atomic_numbers,
    const double *cell_ang, const int *has_cell, const int *charge,
    const int *multiplicity, double *energy_h, double *polarizability_au,
    char *errmsg, int errmsg_len) {
  (void)cell_ang; (void)has_cell;
  return nwchemc_embed_polarizability(n_atoms, positions_ang, atomic_numbers,
                                      charge, multiplicity, energy_h,
                                      polarizability_au, errmsg, errmsg_len);
}
int nwchemc_embed_quadrupole(const int *n_atoms, const double *positions_ang,
                             const int *atomic_numbers, const int *charge,
                             const int *multiplicity, double *energy_h,
                             double *quadrupole_au, char *errmsg,
                             int errmsg_len) {
  (void)n_atoms; (void)positions_ang; (void)atomic_numbers; (void)charge;
  (void)multiplicity;
  g_last_energy_h = -1.4;
  *energy_h = g_last_energy_h;
  for (int i = 0; i < 6; ++i)
    quadrupole_au[i] = 0.5 * (double)(i + 1);
  snprintf(errmsg, (size_t)errmsg_len, "ok");
  return 0;
}
int nwchemc_embed_quadrupole_cell(const int *n_atoms,
                                  const double *positions_ang,
                                  const int *atomic_numbers,
                                  const double *cell_ang, const int *has_cell,
                                  const int *charge, const int *multiplicity,
                                  double *energy_h, double *quadrupole_au,
                                  char *errmsg, int errmsg_len) {
  (void)cell_ang; (void)has_cell;
  return nwchemc_embed_quadrupole(n_atoms, positions_ang, atomic_numbers,
                                  charge, multiplicity, energy_h,
                                  quadrupole_au, errmsg, errmsg_len);
}
int nwchemc_embed_stress(const int *n_atoms, const double *positions_ang,
                         const int *atomic_numbers, const int *charge,
                         const int *multiplicity, double *energy_h,
                         double *stress_h_bohr3, char *errmsg, int errmsg_len) {
  (void)n_atoms; (void)positions_ang; (void)atomic_numbers; (void)charge;
  (void)multiplicity;
  g_last_energy_h = -1.5;
  *energy_h = g_last_energy_h;
  for (int i = 0; i < 9; ++i)
    stress_h_bohr3[i] = 0.001 * (double)(i + 1);
  snprintf(errmsg, (size_t)errmsg_len, "ok");
  return 0;
}
int nwchemc_embed_stress_cell(const int *n_atoms, const double *positions_ang,
                              const int *atomic_numbers, const double *cell_ang,
                              const int *has_cell, const int *charge,
                              const int *multiplicity, double *energy_h,
                              double *stress_h_bohr3, char *errmsg,
                              int errmsg_len) {
  (void)cell_ang; (void)has_cell;
  return nwchemc_embed_stress(n_atoms, positions_ang, atomic_numbers, charge,
                              multiplicity, energy_h, stress_h_bohr3, errmsg,
                              errmsg_len);
}
int nwchemc_embed_optimize(const int *n_atoms, const double *positions_ang,
                           const int *atomic_numbers, const int *charge,
                           const int *multiplicity, double *energy_h,
                           double *optimized_positions_ang, char *errmsg,
                           int errmsg_len) {
  (void)atomic_numbers; (void)charge; (void)multiplicity;
  int ndof = (*n_atoms) * 3;
  g_last_energy_h = -1.6;
  *energy_h = g_last_energy_h;
  for (int i = 0; i < ndof; ++i)
    optimized_positions_ang[i] = positions_ang[i] + 0.01;
  snprintf(errmsg, (size_t)errmsg_len, "ok");
  return 0;
}
int nwchemc_embed_optimize_cell(const int *n_atoms,
                                const double *positions_ang,
                                const int *atomic_numbers,
                                const double *cell_ang, const int *has_cell,
                                const int *charge, const int *multiplicity,
                                double *energy_h,
                                double *optimized_positions_ang, char *errmsg,
                                int errmsg_len) {
  (void)cell_ang; (void)has_cell;
  return nwchemc_embed_optimize(n_atoms, positions_ang, atomic_numbers, charge,
                                multiplicity, energy_h,
                                optimized_positions_ang, errmsg, errmsg_len);
}
int nwchemc_embed_frequencies(
    const int *n_atoms, const double *positions_ang,
    const int *atomic_numbers, const int *charge, const int *multiplicity,
    double *frequencies_cm1, double *intensities_au, char *errmsg,
    int errmsg_len) {
  (void)positions_ang; (void)atomic_numbers; (void)charge; (void)multiplicity;
  int ndof = (*n_atoms) * 3;
  g_last_energy_h = -1.7;
  for (int i = 0; i < ndof; ++i) {
    frequencies_cm1[i] = 100.0 * (double)(i + 1);
    intensities_au[i] = 0.1 * (double)(i + 1);
  }
  snprintf(errmsg, (size_t)errmsg_len, "ok");
  return 0;
}
int nwchemc_embed_frequencies_cell(
    const int *n_atoms, const double *positions_ang, const int *atomic_numbers,
    const double *cell_ang, const int *has_cell, const int *charge,
    const int *multiplicity, double *frequencies_cm1,
    double *intensities_au, char *errmsg, int errmsg_len) {
  (void)cell_ang; (void)has_cell;
  return nwchemc_embed_frequencies(n_atoms, positions_ang, atomic_numbers,
                                   charge, multiplicity, frequencies_cm1,
                                   intensities_au, errmsg, errmsg_len);
}
int nwchemc_embed_frequencies_modes(
    const int *n_atoms, const double *positions_ang, const int *atomic_numbers,
    const int *charge, const int *multiplicity, double *frequencies_cm1,
    double *intensities_au, double *normal_modes, char *errmsg,
    int errmsg_len) {
  int rc = nwchemc_embed_frequencies(n_atoms, positions_ang, atomic_numbers,
                                     charge, multiplicity, frequencies_cm1,
                                     intensities_au, errmsg, errmsg_len);
  int ndof = (*n_atoms) * 3;
  for (int i = 0; normal_modes && i < ndof * ndof; ++i)
    normal_modes[i] = 0.001 * (double)(i + 1);
  return rc;
}
int nwchemc_embed_frequencies_modes_cell(
    const int *n_atoms, const double *positions_ang, const int *atomic_numbers,
    const double *cell_ang, const int *has_cell, const int *charge,
    const int *multiplicity, double *frequencies_cm1,
    double *intensities_au, double *normal_modes, char *errmsg,
    int errmsg_len) {
  (void)cell_ang; (void)has_cell;
  return nwchemc_embed_frequencies_modes(n_atoms, positions_ang, atomic_numbers,
                                         charge, multiplicity, frequencies_cm1,
                                         intensities_au, normal_modes, errmsg,
                                         errmsg_len);
}
int nwchemc_embed_frequencies_detail_cell(
    const int *n_atoms, const double *positions_ang, const int *atomic_numbers,
    const double *cell_ang, const int *has_cell, const int *charge,
    const int *multiplicity, double *frequencies_cm1,
    double *intensities_au, double *normal_modes,
    double *projected_frequencies_cm1, double *projected_intensities_au,
    double *thermochemistry, char *errmsg, int errmsg_len) {
  int rc = nwchemc_embed_frequencies_modes_cell(
      n_atoms, positions_ang, atomic_numbers, cell_ang, has_cell, charge,
      multiplicity, frequencies_cm1, intensities_au, normal_modes, errmsg,
      errmsg_len);
  int ndof = (*n_atoms) * 3;
  if (thermochemistry) {
    for (int i = 0; i < 5; ++i)
      thermochemistry[i] = 0.001 * (double)(i + 1);
  }
  for (int i = 0; projected_frequencies_cm1 && i < ndof; ++i)
    projected_frequencies_cm1[i] = 90.0 + (double)i;
  for (int i = 0; projected_intensities_au && i < ndof; ++i)
    projected_intensities_au[i] = 0.02 * (double)(i + 1);
  return rc;
}
