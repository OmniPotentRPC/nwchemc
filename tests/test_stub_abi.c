#include "nwchemc.h"

#include <setjmp.h>
#include <stdarg.h>
#include <stddef.h>
#include <string.h>

#include <cmocka.h>

#if defined(__GNUC__) || defined(__clang__)
#define NWCHEMC_TEST_WEAK __attribute__((weak))
#else
#define NWCHEMC_TEST_WEAK
#endif

extern NWChemCResult nwchemc_dipole(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *params_capnp, size_t params_capnp_size_bytes,
    double *dipole_au) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_polarizability(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *params_capnp, size_t params_capnp_size_bytes,
    double *polarizability_au) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_quadrupole(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *params_capnp, size_t params_capnp_size_bytes,
    double *quadrupole_au) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_optimize(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *params_capnp, size_t params_capnp_size_bytes,
    double *optimized_positions_ang) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_frequencies(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *params_capnp, size_t params_capnp_size_bytes,
    double *frequencies_cm1, double *intensities_au) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_stress(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *params_capnp, size_t params_capnp_size_bytes,
    double *stress_au) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_energy_gradient_from_config(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *config_capnp, size_t config_capnp_size_bytes,
    double *grad_h_bohr) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_energy_from_config(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *config_capnp, size_t config_capnp_size_bytes)
    NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_energy_forces_from_config(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *config_capnp, size_t config_capnp_size_bytes,
    double *forces_h_bohr) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_hessian_from_config(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *config_capnp, size_t config_capnp_size_bytes,
    double *hessian_h_bohr2) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_dipole_from_config(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *config_capnp, size_t config_capnp_size_bytes,
    double *dipole_au) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_polarizability_from_config(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *config_capnp, size_t config_capnp_size_bytes,
    double *polarizability_au) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_quadrupole_from_config(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *config_capnp, size_t config_capnp_size_bytes,
    double *quadrupole_au) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_stress_from_config(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *config_capnp, size_t config_capnp_size_bytes,
    double *stress_au) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_optimize_from_config(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *config_capnp, size_t config_capnp_size_bytes,
    double *optimized_positions_ang) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_frequencies_from_config(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *config_capnp, size_t config_capnp_size_bytes,
    double *frequencies_cm1, double *intensities_au) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_dipole(
    NWChemCSession *session, int n_atoms, const double *positions_ang,
    const int *atomic_numbers, double *dipole_au) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_polarizability(
    NWChemCSession *session, int n_atoms, const double *positions_ang,
    const int *atomic_numbers, double *polarizability_au) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_quadrupole(
    NWChemCSession *session, int n_atoms, const double *positions_ang,
    const int *atomic_numbers, double *quadrupole_au) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_optimize(
    NWChemCSession *session, int n_atoms, const double *positions_ang,
    const int *atomic_numbers, double *optimized_positions_ang)
    NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_frequencies(
    NWChemCSession *session, int n_atoms, const double *positions_ang,
    const int *atomic_numbers, double *frequencies_cm1,
    double *intensities_au) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_stress(
    NWChemCSession *session, int n_atoms, const double *positions_ang,
    const int *atomic_numbers, double *stress_au) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_calculate_dipole(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, double *dipole_au,
    size_t dipole_len) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_calculate_polarizability(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, double *polarizability_au,
    size_t polarizability_len) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_calculate_quadrupole(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, double *quadrupole_au,
    size_t quadrupole_len) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_calculate_optimize(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, double *optimized_positions_ang,
    size_t optimized_positions_len) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_calculate_frequencies(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, double *frequencies_cm1,
    size_t frequencies_len, double *intensities_au, size_t intensities_len)
    NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_calculate_frequencies_detail(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, double *frequencies_cm1,
    size_t frequencies_len, double *intensities_au, size_t intensities_len,
    double *normal_modes, size_t normal_modes_len,
    double *projected_frequencies_cm1, size_t projected_frequencies_len,
    double *projected_intensities_au, size_t projected_intensities_len,
    double *thermochemistry, size_t thermochemistry_len) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_calculate_stress(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, double *stress_au,
    size_t stress_len) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_calculate_energy(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_calculate_gradient(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, double *gradient_h_bohr,
    size_t gradient_len) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_forces(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *forces_h_bohr, size_t forces_len) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_gradient(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *gradient_h_bohr, size_t gradient_len) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_forces_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *forces_h_bohr, size_t forces_len) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_gradient_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *gradient_h_bohr, size_t gradient_len) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_energy(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp,
    size_t force_input_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_energy_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp,
    size_t force_input_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern size_t nwchemc_energy_result_size_for_force_input(
    const void *force_input_capnp,
    size_t force_input_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_calculate_energy_result(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_energy_result(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern size_t nwchemc_forces_result_size_for_force_input(
    const void *force_input_capnp,
    size_t force_input_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern size_t nwchemc_gradient_result_size_for_force_input(
    const void *force_input_capnp,
    size_t force_input_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_calculate_forces_result(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_calculate_gradient_result(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_forces_result(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_gradient_result(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_hessian(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *hessian_h_bohr2, size_t hessian_len) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_hessian_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *hessian_h_bohr2, size_t hessian_len) NWCHEMC_TEST_WEAK;
extern size_t nwchemc_hessian_result_size_for_force_input(
    const void *force_input_capnp,
    size_t force_input_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_calculate_hessian_result(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_hessian_result(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_dipole(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *dipole_au, size_t dipole_len) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_dipole_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *dipole_au, size_t dipole_len) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_polarizability(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *polarizability_au, size_t polarizability_len) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_polarizability_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *polarizability_au, size_t polarizability_len) NWCHEMC_TEST_WEAK;
extern size_t nwchemc_dipole_result_size_for_force_input(
    const void *force_input_capnp,
    size_t force_input_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_calculate_dipole_result(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_dipole_result(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern size_t nwchemc_polarizability_result_size_for_force_input(
    const void *force_input_capnp,
    size_t force_input_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_calculate_polarizability_result(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_polarizability_result(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_quadrupole(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *quadrupole_au, size_t quadrupole_len) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_quadrupole_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *quadrupole_au, size_t quadrupole_len) NWCHEMC_TEST_WEAK;
extern size_t nwchemc_quadrupole_result_size_for_force_input(
    const void *force_input_capnp,
    size_t force_input_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_calculate_quadrupole_result(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_quadrupole_result(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_optimize(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *optimized_positions_ang, size_t optimized_positions_len)
    NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_optimize_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *optimized_positions_ang, size_t optimized_positions_len)
    NWCHEMC_TEST_WEAK;
extern size_t nwchemc_optimize_result_size_for_force_input(
    const void *force_input_capnp,
    size_t force_input_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_calculate_optimize_result(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_optimize_result(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_frequencies(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *frequencies_cm1, size_t frequencies_len, double *intensities_au,
    size_t intensities_len) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_frequencies_detail(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *frequencies_cm1, size_t frequencies_len, double *intensities_au,
    size_t intensities_len, double *normal_modes, size_t normal_modes_len,
    double *projected_frequencies_cm1, size_t projected_frequencies_len,
    double *projected_intensities_au, size_t projected_intensities_len,
    double *thermochemistry, size_t thermochemistry_len) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_frequencies_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *frequencies_cm1, size_t frequencies_len, double *intensities_au,
    size_t intensities_len) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_frequencies_detail_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *frequencies_cm1, size_t frequencies_len, double *intensities_au,
    size_t intensities_len, double *normal_modes, size_t normal_modes_len,
    double *projected_frequencies_cm1, size_t projected_frequencies_len,
    double *projected_intensities_au, size_t projected_intensities_len,
    double *thermochemistry, size_t thermochemistry_len) NWCHEMC_TEST_WEAK;
extern size_t nwchemc_frequencies_result_size_for_force_input(
    const void *force_input_capnp,
    size_t force_input_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_calculate_frequencies_result(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_frequencies_result(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_stress(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *stress_au, size_t stress_len) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_stress_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *stress_au, size_t stress_len) NWCHEMC_TEST_WEAK;
extern size_t nwchemc_stress_result_size_for_force_input(
    const void *force_input_capnp,
    size_t force_input_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_session_calculate_stress_result(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_stress_result(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern int nwchemc_configure(const void *config_capnp,
                             size_t config_capnp_size_bytes)
    NWCHEMC_TEST_WEAK;
extern NWChemCSession *nwchemc_session_create_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes)
    NWCHEMC_TEST_WEAK;
extern int nwchemc_session_configure(NWChemCSession *session,
                                     const void *config_capnp,
                                     size_t config_capnp_size_bytes)
    NWCHEMC_TEST_WEAK;
extern int nwchemc_session_reset_topology(NWChemCSession *session)
    NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_energy_result_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_forces_result_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_gradient_result_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_result_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_hessian_result_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_dipole_result_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_polarizability_result_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_quadrupole_result_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_stress_result_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_optimize_result_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;
extern NWChemCResult nwchemc_calculate_frequencies_result_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes) NWCHEMC_TEST_WEAK;

static void test_stub_reports_unavailable(void **state) {
  (void)state;
  assert_int_equal(nwchemc_available(), 0);
  const char *version = nwchemc_version();
  assert_non_null(version);
  assert_non_null(strstr(version, "stub"));
  assert_int_not_equal(nwchemc_set_params(NULL, 0), 0);
  assert_non_null(nwchemc_last_error());
  assert_non_null(strstr(nwchemc_last_error(), "stub"));
  assert_true(nwchemc_configure != NULL);
  assert_int_not_equal(nwchemc_configure(NULL, 0), 0);
  NWChemCResult energy_result = nwchemc_energy(0, NULL, NULL, NULL, 0);
  assert_int_equal(energy_result.ok, 0);
  NWChemCResult result =
      nwchemc_energy_gradient(0, NULL, NULL, NULL, 0, NULL);
  assert_int_equal(result.ok, 0);
  NWChemCResult forces_result =
      nwchemc_energy_forces(0, NULL, NULL, NULL, 0, NULL);
  assert_int_equal(forces_result.ok, 0);
  NWChemCResult hessian_result =
      nwchemc_hessian(0, NULL, NULL, NULL, 0, NULL);
  assert_int_equal(hessian_result.ok, 0);
  NWChemCResult analytic_hessian_result =
      nwchemc_analytic_hessian(0, NULL, NULL, NULL, 0, NULL);
  assert_int_equal(analytic_hessian_result.ok, 0);
  assert_true(nwchemc_dipole != NULL);
  double dipole_au[3] = {0.0, 0.0, 0.0};
  NWChemCResult dipole_result =
      nwchemc_dipole(0, NULL, NULL, NULL, 0, dipole_au);
  assert_int_equal(dipole_result.ok, 0);
  assert_true(nwchemc_polarizability != NULL);
  double polarizability_au[12] = {0.0};
  NWChemCResult polarizability_result =
      nwchemc_polarizability(0, NULL, NULL, NULL, 0, polarizability_au);
  assert_int_equal(polarizability_result.ok, 0);
  assert_true(nwchemc_quadrupole != NULL);
  double quadrupole_au[6] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
  NWChemCResult quadrupole_result =
      nwchemc_quadrupole(0, NULL, NULL, NULL, 0, quadrupole_au);
  assert_int_equal(quadrupole_result.ok, 0);
  assert_true(nwchemc_optimize != NULL);
  double optimized_positions_ang[6] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
  NWChemCResult optimize_result =
      nwchemc_optimize(0, NULL, NULL, NULL, 0, optimized_positions_ang);
  assert_int_equal(optimize_result.ok, 0);
  assert_true(nwchemc_frequencies != NULL);
  double frequencies_cm1[6] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
  double intensities_au[6] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
  NWChemCResult frequency_result = nwchemc_frequencies(
      0, NULL, NULL, NULL, 0, frequencies_cm1, intensities_au);
  assert_int_equal(frequency_result.ok, 0);
  assert_true(nwchemc_stress != NULL);
  double stress_au[9] = {0.0, 0.0, 0.0, 0.0, 0.0,
                         0.0, 0.0, 0.0, 0.0};
  NWChemCResult stress_result =
      nwchemc_stress(0, NULL, NULL, NULL, 0, stress_au);
  assert_int_equal(stress_result.ok, 0);
  assert_true(nwchemc_energy_from_config != NULL);
  NWChemCResult config_coord_energy =
      nwchemc_energy_from_config(0, NULL, NULL, NULL, 0);
  assert_int_equal(config_coord_energy.ok, 0);
  assert_true(nwchemc_energy_gradient_from_config != NULL);
  NWChemCResult config_coord_gradient =
      nwchemc_energy_gradient_from_config(0, NULL, NULL, NULL, 0, NULL);
  assert_int_equal(config_coord_gradient.ok, 0);
  assert_true(nwchemc_energy_forces_from_config != NULL);
  NWChemCResult config_coord_forces =
      nwchemc_energy_forces_from_config(0, NULL, NULL, NULL, 0, NULL);
  assert_int_equal(config_coord_forces.ok, 0);
  assert_true(nwchemc_hessian_from_config != NULL);
  NWChemCResult config_coord_hessian =
      nwchemc_hessian_from_config(0, NULL, NULL, NULL, 0, NULL);
  assert_int_equal(config_coord_hessian.ok, 0);
  assert_true(nwchemc_dipole_from_config != NULL);
  NWChemCResult config_coord_dipole =
      nwchemc_dipole_from_config(0, NULL, NULL, NULL, 0, dipole_au);
  assert_int_equal(config_coord_dipole.ok, 0);
  assert_true(nwchemc_polarizability_from_config != NULL);
  NWChemCResult config_coord_polarizability =
      nwchemc_polarizability_from_config(0, NULL, NULL, NULL, 0,
                                         polarizability_au);
  assert_int_equal(config_coord_polarizability.ok, 0);
  assert_true(nwchemc_quadrupole_from_config != NULL);
  NWChemCResult config_coord_quadrupole =
      nwchemc_quadrupole_from_config(0, NULL, NULL, NULL, 0, quadrupole_au);
  assert_int_equal(config_coord_quadrupole.ok, 0);
  assert_true(nwchemc_stress_from_config != NULL);
  NWChemCResult config_coord_stress =
      nwchemc_stress_from_config(0, NULL, NULL, NULL, 0, stress_au);
  assert_int_equal(config_coord_stress.ok, 0);
  assert_true(nwchemc_optimize_from_config != NULL);
  NWChemCResult config_coord_optimize = nwchemc_optimize_from_config(
      0, NULL, NULL, NULL, 0, optimized_positions_ang);
  assert_int_equal(config_coord_optimize.ok, 0);
  assert_true(nwchemc_frequencies_from_config != NULL);
  NWChemCResult config_coord_frequency = nwchemc_frequencies_from_config(
      0, NULL, NULL, NULL, 0, frequencies_cm1, intensities_au);
  assert_int_equal(config_coord_frequency.ok, 0);
  assert_null(nwchemc_session_create(NULL, 0));
  assert_int_not_equal(nwchemc_session_set_params(NULL, NULL, 0), 0);
  assert_true(nwchemc_session_create_from_config != NULL);
  assert_null(nwchemc_session_create_from_config(NULL, 0));
  assert_true(nwchemc_session_configure != NULL);
  assert_int_not_equal(nwchemc_session_configure(NULL, NULL, 0), 0);
  assert_true(nwchemc_session_reset_topology != NULL);
  assert_int_not_equal(nwchemc_session_reset_topology(NULL), 0);
  nwchemc_session_destroy(NULL);
  NWChemCResult session_energy =
      nwchemc_session_energy(NULL, 0, NULL, NULL);
  assert_int_equal(session_energy.ok, 0);
  NWChemCResult session_gradient =
      nwchemc_session_energy_gradient(NULL, 0, NULL, NULL, NULL);
  assert_int_equal(session_gradient.ok, 0);
  NWChemCResult session_forces =
      nwchemc_session_energy_forces(NULL, 0, NULL, NULL, NULL);
  assert_int_equal(session_forces.ok, 0);
  assert_true(nwchemc_session_dipole != NULL);
  NWChemCResult session_dipole =
      nwchemc_session_dipole(NULL, 0, NULL, NULL, dipole_au);
  assert_int_equal(session_dipole.ok, 0);
  assert_true(nwchemc_session_polarizability != NULL);
  NWChemCResult session_polarizability =
      nwchemc_session_polarizability(NULL, 0, NULL, NULL, polarizability_au);
  assert_int_equal(session_polarizability.ok, 0);
  assert_true(nwchemc_session_quadrupole != NULL);
  NWChemCResult session_quadrupole =
      nwchemc_session_quadrupole(NULL, 0, NULL, NULL, quadrupole_au);
  assert_int_equal(session_quadrupole.ok, 0);
  assert_true(nwchemc_session_optimize != NULL);
  NWChemCResult session_optimize =
      nwchemc_session_optimize(NULL, 0, NULL, NULL, optimized_positions_ang);
  assert_int_equal(session_optimize.ok, 0);
  assert_true(nwchemc_session_frequencies != NULL);
  NWChemCResult session_frequency = nwchemc_session_frequencies(
      NULL, 0, NULL, NULL, frequencies_cm1, intensities_au);
  assert_int_equal(session_frequency.ok, 0);
  assert_true(nwchemc_session_stress != NULL);
  NWChemCResult session_stress =
      nwchemc_session_stress(NULL, 0, NULL, NULL, stress_au);
  assert_int_equal(session_stress.ok, 0);
  double forces_h_bohr[1] = {0.0};
  double gradient_h_bohr[1] = {0.0};
  NWChemCResult session_step =
      nwchemc_session_calculate_forces(NULL, NULL, 0, NULL, 0);
  assert_int_equal(session_step.ok, 0);
  assert_true(nwchemc_session_calculate_gradient != NULL);
  NWChemCResult session_step_gradient =
      nwchemc_session_calculate_gradient(NULL, NULL, 0, gradient_h_bohr, 1);
  assert_int_equal(session_step_gradient.ok, 0);
  assert_true(nwchemc_session_calculate_energy != NULL);
  NWChemCResult session_step_energy =
      nwchemc_session_calculate_energy(NULL, NULL, 0);
  assert_int_equal(session_step_energy.ok, 0);
  assert_true(nwchemc_calculate_energy != NULL);
  NWChemCResult one_shot_energy =
      nwchemc_calculate_energy(NULL, 0, NULL, 0);
  assert_int_equal(one_shot_energy.ok, 0);
  assert_true(nwchemc_calculate_energy_from_config != NULL);
  NWChemCResult config_energy =
      nwchemc_calculate_energy_from_config(NULL, 0, NULL, 0);
  assert_int_equal(config_energy.ok, 0);
  assert_true(nwchemc_calculate_forces != NULL);
  NWChemCResult one_shot_forces =
      nwchemc_calculate_forces(NULL, 0, NULL, 0, forces_h_bohr, 1);
  assert_int_equal(one_shot_forces.ok, 0);
  assert_true(nwchemc_calculate_gradient != NULL);
  NWChemCResult one_shot_gradient =
      nwchemc_calculate_gradient(NULL, 0, NULL, 0, gradient_h_bohr, 1);
  assert_int_equal(one_shot_gradient.ok, 0);
  assert_true(nwchemc_calculate_forces_from_config != NULL);
  NWChemCResult config_forces =
      nwchemc_calculate_forces_from_config(NULL, 0, NULL, 0, forces_h_bohr, 1);
  assert_int_equal(config_forces.ok, 0);
  assert_true(nwchemc_calculate_gradient_from_config != NULL);
  NWChemCResult config_gradient =
      nwchemc_calculate_gradient_from_config(NULL, 0, NULL, 0,
                                             gradient_h_bohr, 1);
  assert_int_equal(config_gradient.ok, 0);
  NWChemCResult session_result =
      nwchemc_session_calculate_result(NULL, NULL, 0, NULL, 0, NULL);
  assert_int_equal(session_result.ok, 0);
  NWChemCResult capnp_result =
      nwchemc_calculate_result(NULL, 0, NULL, 0, NULL, 0, NULL);
  assert_int_equal(capnp_result.ok, 0);
  assert_int_equal(nwchemc_potential_result_size_for_force_input(NULL, 0), 0);
  unsigned char result_bytes[1] = {0};
  size_t result_size = 0;
  assert_true(nwchemc_energy_result_size_for_force_input != NULL);
  assert_int_equal(nwchemc_energy_result_size_for_force_input(NULL, 0), 0);
  assert_true(nwchemc_session_calculate_energy_result != NULL);
  NWChemCResult session_energy_result =
      nwchemc_session_calculate_energy_result(NULL, NULL, 0, result_bytes,
                                              sizeof(result_bytes),
                                              &result_size);
  assert_int_equal(session_energy_result.ok, 0);
  assert_true(nwchemc_calculate_energy_result != NULL);
  NWChemCResult one_shot_energy_result = nwchemc_calculate_energy_result(
      NULL, 0, NULL, 0, result_bytes, sizeof(result_bytes), &result_size);
  assert_int_equal(one_shot_energy_result.ok, 0);
  assert_true(nwchemc_calculate_energy_result_from_config != NULL);
  NWChemCResult config_energy_result =
      nwchemc_calculate_energy_result_from_config(
          NULL, 0, NULL, 0, result_bytes, sizeof(result_bytes), &result_size);
  assert_int_equal(config_energy_result.ok, 0);
  assert_true(nwchemc_forces_result_size_for_force_input != NULL);
  assert_int_equal(nwchemc_forces_result_size_for_force_input(NULL, 0), 0);
  assert_true(nwchemc_gradient_result_size_for_force_input != NULL);
  assert_int_equal(nwchemc_gradient_result_size_for_force_input(NULL, 0), 0);
  assert_true(nwchemc_session_calculate_forces_result != NULL);
  NWChemCResult session_forces_result =
      nwchemc_session_calculate_forces_result(NULL, NULL, 0, result_bytes,
                                              sizeof(result_bytes),
                                              &result_size);
  assert_int_equal(session_forces_result.ok, 0);
  assert_true(nwchemc_session_calculate_gradient_result != NULL);
  NWChemCResult session_gradient_result =
      nwchemc_session_calculate_gradient_result(NULL, NULL, 0, result_bytes,
                                                sizeof(result_bytes),
                                                &result_size);
  assert_int_equal(session_gradient_result.ok, 0);
  assert_true(nwchemc_calculate_forces_result != NULL);
  NWChemCResult one_shot_forces_result = nwchemc_calculate_forces_result(
      NULL, 0, NULL, 0, result_bytes, sizeof(result_bytes), &result_size);
  assert_int_equal(one_shot_forces_result.ok, 0);
  assert_true(nwchemc_calculate_gradient_result != NULL);
  NWChemCResult one_shot_gradient_result =
      nwchemc_calculate_gradient_result(NULL, 0, NULL, 0, result_bytes,
                                        sizeof(result_bytes), &result_size);
  assert_int_equal(one_shot_gradient_result.ok, 0);
  assert_true(nwchemc_calculate_forces_result_from_config != NULL);
  NWChemCResult config_forces_result =
      nwchemc_calculate_forces_result_from_config(
          NULL, 0, NULL, 0, result_bytes, sizeof(result_bytes), &result_size);
  assert_int_equal(config_forces_result.ok, 0);
  assert_true(nwchemc_calculate_gradient_result_from_config != NULL);
  NWChemCResult config_gradient_result =
      nwchemc_calculate_gradient_result_from_config(
          NULL, 0, NULL, 0, result_bytes, sizeof(result_bytes), &result_size);
  assert_int_equal(config_gradient_result.ok, 0);
  assert_true(nwchemc_calculate_result_from_config != NULL);
  NWChemCResult config_result = nwchemc_calculate_result_from_config(
      NULL, 0, NULL, 0, result_bytes, sizeof(result_bytes), &result_size);
  assert_int_equal(config_result.ok, 0);
  NWChemCResult session_step_hessian =
      nwchemc_session_calculate_hessian(NULL, NULL, 0, NULL, 0);
  assert_int_equal(session_step_hessian.ok, 0);
  assert_true(nwchemc_calculate_hessian != NULL);
  double hessian_h_bohr2[1] = {0.0};
  NWChemCResult one_shot_hessian =
      nwchemc_calculate_hessian(NULL, 0, NULL, 0, hessian_h_bohr2, 1);
  assert_int_equal(one_shot_hessian.ok, 0);
  assert_true(nwchemc_calculate_hessian_from_config != NULL);
  NWChemCResult config_hessian = nwchemc_calculate_hessian_from_config(
      NULL, 0, NULL, 0, hessian_h_bohr2, 1);
  assert_int_equal(config_hessian.ok, 0);
  assert_true(nwchemc_hessian_result_size_for_force_input != NULL);
  assert_int_equal(nwchemc_hessian_result_size_for_force_input(NULL, 0), 0);
  assert_true(nwchemc_session_calculate_hessian_result != NULL);
  NWChemCResult session_hessian_result =
      nwchemc_session_calculate_hessian_result(NULL, NULL, 0, result_bytes,
                                               sizeof(result_bytes),
                                               &result_size);
  assert_int_equal(session_hessian_result.ok, 0);
  assert_true(nwchemc_calculate_hessian_result != NULL);
  NWChemCResult one_shot_hessian_result = nwchemc_calculate_hessian_result(
      NULL, 0, NULL, 0, result_bytes, sizeof(result_bytes), &result_size);
  assert_int_equal(one_shot_hessian_result.ok, 0);
  assert_true(nwchemc_calculate_hessian_result_from_config != NULL);
  NWChemCResult config_hessian_result =
      nwchemc_calculate_hessian_result_from_config(
          NULL, 0, NULL, 0, result_bytes, sizeof(result_bytes), &result_size);
  assert_int_equal(config_hessian_result.ok, 0);
  assert_true(nwchemc_session_calculate_dipole != NULL);
  NWChemCResult session_step_dipole =
      nwchemc_session_calculate_dipole(NULL, NULL, 0, dipole_au, 3);
  assert_int_equal(session_step_dipole.ok, 0);
  assert_true(nwchemc_session_calculate_polarizability != NULL);
  NWChemCResult session_step_polarizability =
      nwchemc_session_calculate_polarizability(NULL, NULL, 0,
                                               polarizability_au, 12);
  assert_int_equal(session_step_polarizability.ok, 0);
  assert_true(nwchemc_dipole_result_size_for_force_input != NULL);
  assert_int_equal(nwchemc_dipole_result_size_for_force_input(NULL, 0), 0);
  assert_true(nwchemc_session_calculate_dipole_result != NULL);
  NWChemCResult session_dipole_result =
      nwchemc_session_calculate_dipole_result(NULL, NULL, 0, result_bytes,
                                              sizeof(result_bytes),
                                              &result_size);
  assert_int_equal(session_dipole_result.ok, 0);
  assert_true(nwchemc_calculate_dipole_result != NULL);
  NWChemCResult one_shot_dipole_result = nwchemc_calculate_dipole_result(
      NULL, 0, NULL, 0, result_bytes, sizeof(result_bytes), &result_size);
  assert_int_equal(one_shot_dipole_result.ok, 0);
  assert_true(nwchemc_calculate_dipole_result_from_config != NULL);
  NWChemCResult config_dipole_result =
      nwchemc_calculate_dipole_result_from_config(
          NULL, 0, NULL, 0, result_bytes, sizeof(result_bytes), &result_size);
  assert_int_equal(config_dipole_result.ok, 0);
  assert_true(nwchemc_polarizability_result_size_for_force_input != NULL);
  assert_int_equal(nwchemc_polarizability_result_size_for_force_input(NULL, 0),
                   0);
  assert_true(nwchemc_session_calculate_polarizability_result != NULL);
  NWChemCResult session_polarizability_result =
      nwchemc_session_calculate_polarizability_result(
          NULL, NULL, 0, result_bytes, sizeof(result_bytes), &result_size);
  assert_int_equal(session_polarizability_result.ok, 0);
  assert_true(nwchemc_calculate_polarizability_result != NULL);
  NWChemCResult one_shot_polarizability_result =
      nwchemc_calculate_polarizability_result(
          NULL, 0, NULL, 0, result_bytes, sizeof(result_bytes), &result_size);
  assert_int_equal(one_shot_polarizability_result.ok, 0);
  assert_true(nwchemc_calculate_polarizability_result_from_config != NULL);
  NWChemCResult config_polarizability_result =
      nwchemc_calculate_polarizability_result_from_config(
          NULL, 0, NULL, 0, result_bytes, sizeof(result_bytes), &result_size);
  assert_int_equal(config_polarizability_result.ok, 0);
  assert_true(nwchemc_session_calculate_quadrupole != NULL);
  NWChemCResult session_step_quadrupole =
      nwchemc_session_calculate_quadrupole(NULL, NULL, 0, quadrupole_au, 6);
  assert_int_equal(session_step_quadrupole.ok, 0);
  assert_true(nwchemc_quadrupole_result_size_for_force_input != NULL);
  assert_int_equal(nwchemc_quadrupole_result_size_for_force_input(NULL, 0), 0);
  assert_true(nwchemc_session_calculate_quadrupole_result != NULL);
  NWChemCResult session_quadrupole_result =
      nwchemc_session_calculate_quadrupole_result(NULL, NULL, 0, result_bytes,
                                                  sizeof(result_bytes),
                                                  &result_size);
  assert_int_equal(session_quadrupole_result.ok, 0);
  assert_true(nwchemc_calculate_quadrupole_result != NULL);
  NWChemCResult one_shot_quadrupole_result =
      nwchemc_calculate_quadrupole_result(NULL, 0, NULL, 0, result_bytes,
                                          sizeof(result_bytes), &result_size);
  assert_int_equal(one_shot_quadrupole_result.ok, 0);
  assert_true(nwchemc_calculate_quadrupole_result_from_config != NULL);
  NWChemCResult config_quadrupole_result =
      nwchemc_calculate_quadrupole_result_from_config(
          NULL, 0, NULL, 0, result_bytes, sizeof(result_bytes), &result_size);
  assert_int_equal(config_quadrupole_result.ok, 0);
  assert_true(nwchemc_session_calculate_optimize != NULL);
  NWChemCResult session_step_optimize = nwchemc_session_calculate_optimize(
      NULL, NULL, 0, optimized_positions_ang, 6);
  assert_int_equal(session_step_optimize.ok, 0);
  assert_true(nwchemc_optimize_result_size_for_force_input != NULL);
  assert_int_equal(nwchemc_optimize_result_size_for_force_input(NULL, 0), 0);
  assert_true(nwchemc_session_calculate_optimize_result != NULL);
  NWChemCResult session_optimize_result =
      nwchemc_session_calculate_optimize_result(NULL, NULL, 0, result_bytes,
                                                sizeof(result_bytes),
                                                &result_size);
  assert_int_equal(session_optimize_result.ok, 0);
  assert_true(nwchemc_calculate_optimize_result != NULL);
  NWChemCResult one_shot_optimize_result =
      nwchemc_calculate_optimize_result(NULL, 0, NULL, 0, result_bytes,
                                        sizeof(result_bytes), &result_size);
  assert_int_equal(one_shot_optimize_result.ok, 0);
  assert_true(nwchemc_calculate_optimize_result_from_config != NULL);
  NWChemCResult config_optimize_result =
      nwchemc_calculate_optimize_result_from_config(
          NULL, 0, NULL, 0, result_bytes, sizeof(result_bytes), &result_size);
  assert_int_equal(config_optimize_result.ok, 0);
  assert_true(nwchemc_session_calculate_frequencies != NULL);
  NWChemCResult session_step_frequency =
      nwchemc_session_calculate_frequencies(NULL, NULL, 0, frequencies_cm1, 6,
                                            intensities_au, 6);
  assert_int_equal(session_step_frequency.ok, 0);
  double normal_modes[36] = {0.0};
  double projected_frequencies_cm1[6] = {0.0};
  double projected_intensities_au[6] = {0.0};
  double thermochemistry[5] = {0.0};
  assert_true(nwchemc_session_calculate_frequencies_detail != NULL);
  NWChemCResult session_step_frequency_detail =
      nwchemc_session_calculate_frequencies_detail(
          NULL, NULL, 0, frequencies_cm1, 6, intensities_au, 6, normal_modes,
          36, projected_frequencies_cm1, 6, projected_intensities_au, 6,
          thermochemistry, 5);
  assert_int_equal(session_step_frequency_detail.ok, 0);
  assert_true(nwchemc_session_calculate_stress != NULL);
  NWChemCResult session_step_stress =
      nwchemc_session_calculate_stress(NULL, NULL, 0, stress_au, 9);
  assert_int_equal(session_step_stress.ok, 0);
  assert_true(nwchemc_frequencies_result_size_for_force_input != NULL);
  assert_int_equal(nwchemc_frequencies_result_size_for_force_input(NULL, 0),
                   0);
  assert_true(nwchemc_session_calculate_frequencies_result != NULL);
  NWChemCResult session_frequencies_result =
      nwchemc_session_calculate_frequencies_result(NULL, NULL, 0, result_bytes,
                                                   sizeof(result_bytes),
                                                   &result_size);
  assert_int_equal(session_frequencies_result.ok, 0);
  assert_true(nwchemc_calculate_frequencies_result != NULL);
  NWChemCResult one_shot_frequencies_result =
      nwchemc_calculate_frequencies_result(NULL, 0, NULL, 0, result_bytes,
                                           sizeof(result_bytes), &result_size);
  assert_int_equal(one_shot_frequencies_result.ok, 0);
  assert_true(nwchemc_calculate_frequencies_result_from_config != NULL);
  NWChemCResult config_frequencies_result =
      nwchemc_calculate_frequencies_result_from_config(
          NULL, 0, NULL, 0, result_bytes, sizeof(result_bytes), &result_size);
  assert_int_equal(config_frequencies_result.ok, 0);
  assert_true(nwchemc_stress_result_size_for_force_input != NULL);
  assert_int_equal(nwchemc_stress_result_size_for_force_input(NULL, 0), 0);
  assert_true(nwchemc_session_calculate_stress_result != NULL);
  NWChemCResult session_stress_result =
      nwchemc_session_calculate_stress_result(NULL, NULL, 0, result_bytes,
                                              sizeof(result_bytes),
                                              &result_size);
  assert_int_equal(session_stress_result.ok, 0);
  assert_true(nwchemc_calculate_stress_result != NULL);
  NWChemCResult one_shot_stress_result = nwchemc_calculate_stress_result(
      NULL, 0, NULL, 0, result_bytes, sizeof(result_bytes), &result_size);
  assert_int_equal(one_shot_stress_result.ok, 0);
  assert_true(nwchemc_calculate_stress_result_from_config != NULL);
  NWChemCResult config_stress_result =
      nwchemc_calculate_stress_result_from_config(
          NULL, 0, NULL, 0, result_bytes, sizeof(result_bytes), &result_size);
  assert_int_equal(config_stress_result.ok, 0);
  assert_true(nwchemc_calculate_dipole != NULL);
  NWChemCResult one_shot_dipole =
      nwchemc_calculate_dipole(NULL, 0, NULL, 0, dipole_au, 3);
  assert_int_equal(one_shot_dipole.ok, 0);
  assert_true(nwchemc_calculate_dipole_from_config != NULL);
  NWChemCResult config_dipole =
      nwchemc_calculate_dipole_from_config(NULL, 0, NULL, 0, dipole_au, 3);
  assert_int_equal(config_dipole.ok, 0);
  assert_true(nwchemc_calculate_polarizability != NULL);
  NWChemCResult one_shot_polarizability = nwchemc_calculate_polarizability(
      NULL, 0, NULL, 0, polarizability_au, 12);
  assert_int_equal(one_shot_polarizability.ok, 0);
  assert_true(nwchemc_calculate_polarizability_from_config != NULL);
  NWChemCResult config_polarizability =
      nwchemc_calculate_polarizability_from_config(
          NULL, 0, NULL, 0, polarizability_au, 12);
  assert_int_equal(config_polarizability.ok, 0);
  assert_true(nwchemc_calculate_quadrupole != NULL);
  NWChemCResult one_shot_quadrupole =
      nwchemc_calculate_quadrupole(NULL, 0, NULL, 0, quadrupole_au, 6);
  assert_int_equal(one_shot_quadrupole.ok, 0);
  assert_true(nwchemc_calculate_quadrupole_from_config != NULL);
  NWChemCResult config_quadrupole = nwchemc_calculate_quadrupole_from_config(
      NULL, 0, NULL, 0, quadrupole_au, 6);
  assert_int_equal(config_quadrupole.ok, 0);
  assert_true(nwchemc_calculate_optimize != NULL);
  NWChemCResult one_shot_optimize =
      nwchemc_calculate_optimize(NULL, 0, NULL, 0, optimized_positions_ang, 6);
  assert_int_equal(one_shot_optimize.ok, 0);
  assert_true(nwchemc_calculate_optimize_from_config != NULL);
  NWChemCResult config_optimize = nwchemc_calculate_optimize_from_config(
      NULL, 0, NULL, 0, optimized_positions_ang, 6);
  assert_int_equal(config_optimize.ok, 0);
  assert_true(nwchemc_calculate_frequencies != NULL);
  NWChemCResult one_shot_frequency = nwchemc_calculate_frequencies(
      NULL, 0, NULL, 0, frequencies_cm1, 6, intensities_au, 6);
  assert_int_equal(one_shot_frequency.ok, 0);
  assert_true(nwchemc_calculate_frequencies_detail != NULL);
  NWChemCResult one_shot_frequency_detail =
      nwchemc_calculate_frequencies_detail(
          NULL, 0, NULL, 0, frequencies_cm1, 6, intensities_au, 6,
          normal_modes, 36, projected_frequencies_cm1, 6,
          projected_intensities_au, 6, thermochemistry, 5);
  assert_int_equal(one_shot_frequency_detail.ok, 0);
  assert_true(nwchemc_calculate_frequencies_from_config != NULL);
  NWChemCResult config_frequency = nwchemc_calculate_frequencies_from_config(
      NULL, 0, NULL, 0, frequencies_cm1, 6, intensities_au, 6);
  assert_int_equal(config_frequency.ok, 0);
  assert_true(nwchemc_calculate_frequencies_detail_from_config != NULL);
  NWChemCResult config_frequency_detail =
      nwchemc_calculate_frequencies_detail_from_config(
          NULL, 0, NULL, 0, frequencies_cm1, 6, intensities_au, 6,
          normal_modes, 36, projected_frequencies_cm1, 6,
          projected_intensities_au, 6, thermochemistry, 5);
  assert_int_equal(config_frequency_detail.ok, 0);
  assert_true(nwchemc_calculate_stress != NULL);
  NWChemCResult one_shot_stress =
      nwchemc_calculate_stress(NULL, 0, NULL, 0, stress_au, 9);
  assert_int_equal(one_shot_stress.ok, 0);
  assert_true(nwchemc_calculate_stress_from_config != NULL);
  NWChemCResult config_stress =
      nwchemc_calculate_stress_from_config(NULL, 0, NULL, 0, stress_au, 9);
  assert_int_equal(config_stress.ok, 0);
  NWChemCResult session_hessian =
      nwchemc_session_hessian(NULL, 0, NULL, NULL, NULL);
  assert_int_equal(session_hessian.ok, 0);
  nwchemc_finalize();
}

int main(void) {
  const struct CMUnitTest tests[] = {
      cmocka_unit_test(test_stub_reports_unavailable),
  };
  return cmocka_run_group_tests(tests, NULL, NULL);
}
