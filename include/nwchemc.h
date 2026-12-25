#pragma once

#include <stddef.h>

/**
 * @brief Numeric ABI generation of this header.
 *
 * Matches the shared-library soversion and `nwchemc_abi_version()`; bumps
 * only on an incompatible ABI change.
 */
#define NWCHEMC_ABI_VERSION 1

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

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file nwchemc.h
 * @brief Stable C ABI for configuring and evaluating embedded NWChem.
 *
 * The parameter buffer accepted by this API is an unpacked flat Cap'n Proto
 * message whose root type is `NWChemParams` from `schema/Potentials.capnp`.
 *
 * `NWChemParams.enginePath` may name the library that holds this API, directly
 * or through a link. A configuration that names another file is refused.
 */

/**
 * @brief Result returned by `nwchemc_energy_gradient()`.
 */
typedef struct NWChemCResult {
  /** Non-zero when the calculation succeeds. */
  int ok;
  /** Total energy in Hartree. */
  double energy_h;
  /** Null-terminated status or error message. */
  char message[512];
} NWChemCResult;

/** Opaque handle for repeated evaluations with one Cap'n Proto parameter set. */
typedef struct NWChemCSession NWChemCSession;

/**
 * @brief Apply NWChem method parameters from a Cap'n Proto message.
 *
 * @param params_capnp Pointer to an unpacked flat `NWChemParams` message.
 * @param params_capnp_size_bytes Size of `params_capnp` in bytes.
 * @return 0 on success, -1 on parse or configuration failure.
 */
NWCHEMC_API int nwchemc_set_params(const void *params_capnp,
                       size_t params_capnp_size_bytes);

/**
 * @brief Apply NWChem method parameters from a `PotentialConfig` message.
 *
 * @param config_capnp Pointer to an unpacked flat `PotentialConfig` message.
 *        The `nwchem` union arm carries the embedded `NWChemParams` payload.
 * @param config_capnp_size_bytes Size of `config_capnp` in bytes.
 * @return 0 on success, -1 on parse or configuration failure.
 */
NWCHEMC_API int nwchemc_configure(const void *config_capnp,
                      size_t config_capnp_size_bytes);

/**
 * @brief Compute energy and nuclear gradient for an atomic configuration.
 *
 * @param n_atoms Number of atoms.
 * @param positions_ang Flat Cartesian coordinate array in Angstrom, length
 *        `n_atoms * 3`.
 * @param atomic_numbers Atomic number array, length `n_atoms`.
 * @param params_capnp Pointer to an unpacked flat `NWChemParams` message.
 * @param params_capnp_size_bytes Size of `params_capnp` in bytes.
 * @param grad_h_bohr Output nuclear gradient array in Hartree/Bohr, length
 *        `n_atoms * 3`.
 * @return Calculation result and status message.
 */
NWCHEMC_API NWChemCResult nwchemc_energy_gradient(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *params_capnp, size_t params_capnp_size_bytes,
    double *grad_h_bohr);

/**
 * @brief Compute total energy only (no gradient/forces allocation).
 *
 * Same configuration carrier as gradient/hessian entry points. Prefer this
 * when callers only need the scalar energy for sampling or acceptance tests.
 */
NWCHEMC_API NWChemCResult nwchemc_energy(int n_atoms, const double *positions_ang,
                             const int *atomic_numbers,
                             const void *params_capnp,
                             size_t params_capnp_size_bytes);

/**
 * @brief Compute energy and nuclear forces for an atomic configuration.
 *
 * Forces are the negative of the Cartesian nuclear gradient (Hartree/Bohr).
 * Output buffer layout matches `nwchemc_energy_gradient()`: length
 * `n_atoms * 3`.
 */
NWCHEMC_API NWChemCResult nwchemc_energy_forces(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *params_capnp, size_t params_capnp_size_bytes,
    double *forces_h_bohr);

/**
 * @brief Compute a Cartesian nuclear Hessian for an atomic configuration.
 *
 * Where NWChem has no analytic Hessian, and next to point charges and with
 * constraint springs, the Hessian comes from central differences of gradients
 * and nothing in the result says so. `nwchemc_analytic_hessian()` refuses
 * those cases.
 *
 * @param n_atoms Number of atoms.
 * @param positions_ang Flat Cartesian coordinate array in Angstrom, length
 *        `n_atoms * 3`.
 * @param atomic_numbers Atomic number array, length `n_atoms`.
 * @param params_capnp Pointer to an unpacked flat `NWChemParams` message.
 * @param params_capnp_size_bytes Size of `params_capnp` in bytes.
 * @param hessian_h_bohr2 Output dense row-major Hessian in Hartree/Bohr^2,
 *        length `(n_atoms * 3) * (n_atoms * 3)`.
 * @return Calculation result and status message. The energy belongs to
 *         `positions_ang`, also when NWChem takes differences of gradients.
 */
NWCHEMC_API NWChemCResult nwchemc_hessian(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *params_capnp, size_t params_capnp_size_bytes,
    double *hessian_h_bohr2);

/**
 * @brief Compute an analytic Cartesian Hessian, or say why there is none.
 *
 * The arguments, the units and the layout are those of `nwchemc_hessian()`.
 * This function never returns differences of gradients. It fails, with
 * `ok == 0` and a `message` that starts with `no analytic Hessian:` and gives
 * the reason, before any calculation starts for:
 * - each theory other than `scf` and `dft`, such as MP2 and coupled cluster
 * - restricted open-shell Hartree-Fock and DFT
 * - meta-GGA and range-separated functionals, and functionals with a term for
 *   which NWChem has none or wrong ones, such as FT97, OP, OPTX and CVPBE09,
 *   or PERDEW91 (also in B3PW91), VWN_3 and SSB-D with an open shell
 * - fractional occupations (smearing), the self-interaction correction,
 *   constrained DFT, LB94 and CS00 potentials, and frozen density embedding
 * - a charge density fit, relativistic all-electron methods and COSMO
 * - point charges, an electric field, and constraint springs
 * - an input that asks for a numerical Hessian
 */
NWCHEMC_API NWChemCResult nwchemc_analytic_hessian(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *params_capnp, size_t params_capnp_size_bytes,
    double *hessian_h_bohr2);

/**
 * @brief Compute total electric dipole for an atomic configuration.
 *
 * @param n_atoms Number of atoms.
 * @param positions_ang Flat Cartesian coordinate array in Angstrom, length
 *        `n_atoms * 3`.
 * @param atomic_numbers Atomic number array, length `n_atoms`.
 * @param params_capnp Pointer to an unpacked flat `NWChemParams` message.
 * @param params_capnp_size_bytes Size of `params_capnp` in bytes.
 * @param dipole_au Output total dipole vector in atomic units, length 3.
 * @return Calculation result and status message. `energy_h` carries the
 *         associated total energy in Hartree when available.
 */
NWCHEMC_API NWChemCResult nwchemc_dipole(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *params_capnp, size_t params_capnp_size_bytes,
    double *dipole_au);

/**
 * @brief Compute the NWChem polarizability response vector.
 *
 * @param polarizability_au Output `aoresponse:alpha` vector in atomic units,
 *        length 12: frequency, xx, xy, xz, yy, yz, zz, eigenvalues 1-3,
 *        isotropic, anisotropic.
 */
NWCHEMC_API NWChemCResult nwchemc_polarizability(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *params_capnp, size_t params_capnp_size_bytes,
    double *polarizability_au);

/**
 * @brief Compute total traceless electric quadrupole for an atomic configuration.
 *
 * @param n_atoms Number of atoms.
 * @param positions_ang Flat Cartesian coordinate array in Angstrom, length
 *        `n_atoms * 3`.
 * @param atomic_numbers Atomic number array, length `n_atoms`.
 * @param params_capnp Pointer to an unpacked flat `NWChemParams` message.
 * @param params_capnp_size_bytes Size of `params_capnp` in bytes.
 * @param quadrupole_au Output quadrupole tensor components in atomic units,
 *        length 6, ordered `xx, xy, xz, yy, yz, zz`.
 * @return Calculation result and status message. `energy_h` carries the
 *         associated total energy in Hartree when available.
 */
NWCHEMC_API NWChemCResult nwchemc_quadrupole(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *params_capnp, size_t params_capnp_size_bytes,
    double *quadrupole_au);

/**
 * @brief Compute a periodic stress tensor for an atomic configuration.
 *
 * @param n_atoms Number of atoms.
 * @param positions_ang Flat Cartesian coordinate array in Angstrom, length
 *        `n_atoms * 3`.
 * @param atomic_numbers Atomic number array, length `n_atoms`.
 * @param params_capnp Pointer to an unpacked flat `NWChemParams` message.
 * @param params_capnp_size_bytes Size of `params_capnp` in bytes.
 * @param stress_au Output row-major 3x3 stress tensor in NWChem atomic stress
 *        units, length 9.
 * @return Calculation result and status message. `energy_h` carries the
 *         associated total energy in Hartree when available.
 */
NWCHEMC_API NWChemCResult nwchemc_stress(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *params_capnp, size_t params_capnp_size_bytes,
    double *stress_au);

/**
 * @brief Optimize an atomic configuration and return final coordinates.
 *
 * @param n_atoms Number of atoms.
 * @param positions_ang Flat Cartesian coordinate array in Angstrom, length
 *        `n_atoms * 3`.
 * @param atomic_numbers Atomic number array, length `n_atoms`.
 * @param params_capnp Pointer to an unpacked flat `NWChemParams` message.
 * @param params_capnp_size_bytes Size of `params_capnp` in bytes.
 * @param optimized_positions_ang Output optimized Cartesian coordinates in
 *        Angstrom, length `n_atoms * 3`.
 * @return Calculation result and status message. `energy_h` carries the final
 *         optimized energy in Hartree when available.
 */
NWCHEMC_API NWChemCResult nwchemc_optimize(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *params_capnp, size_t params_capnp_size_bytes,
    double *optimized_positions_ang);

/**
 * @brief Compute harmonic vibrational frequencies for an atomic configuration.
 *
 * The frequency buffer has length `n_atoms * 3` and is returned in cm^-1.
 * When `intensities_au` is non-NULL, it must also have length `n_atoms * 3`
 * and receives the atomic-unit IR intensity values stored by NWChem under
 * `vib:intensities`; entries are zero when NWChem does not store intensities.
 */
NWCHEMC_API NWChemCResult nwchemc_frequencies(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *params_capnp, size_t params_capnp_size_bytes,
    double *frequencies_cm1, double *intensities_au);

/**
 * @brief Compute energy and nuclear gradient from a `PotentialConfig`.
 */
NWCHEMC_API NWChemCResult nwchemc_energy_gradient_from_config(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *config_capnp, size_t config_capnp_size_bytes,
    double *grad_h_bohr);

/**
 * @brief Compute total energy from a `PotentialConfig`.
 */
NWCHEMC_API NWChemCResult nwchemc_energy_from_config(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *config_capnp, size_t config_capnp_size_bytes);

/**
 * @brief Compute energy and nuclear forces from a `PotentialConfig`.
 */
NWCHEMC_API NWChemCResult nwchemc_energy_forces_from_config(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *config_capnp, size_t config_capnp_size_bytes,
    double *forces_h_bohr);

/**
 * @brief Compute a Cartesian nuclear Hessian from a `PotentialConfig`.
 */
NWCHEMC_API NWChemCResult nwchemc_hessian_from_config(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *config_capnp, size_t config_capnp_size_bytes,
    double *hessian_h_bohr2);

/**
 * @brief Compute total electric dipole from a `PotentialConfig`.
 */
NWCHEMC_API NWChemCResult nwchemc_dipole_from_config(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *config_capnp, size_t config_capnp_size_bytes,
    double *dipole_au);

/** @brief Compute the NWChem polarizability response from a `PotentialConfig`. */
NWCHEMC_API NWChemCResult nwchemc_polarizability_from_config(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *config_capnp, size_t config_capnp_size_bytes,
    double *polarizability_au);

/**
 * @brief Compute total traceless electric quadrupole from a `PotentialConfig`.
 */
NWCHEMC_API NWChemCResult nwchemc_quadrupole_from_config(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *config_capnp, size_t config_capnp_size_bytes,
    double *quadrupole_au);

/**
 * @brief Compute stress tensor from a `PotentialConfig`.
 */
NWCHEMC_API NWChemCResult nwchemc_stress_from_config(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *config_capnp, size_t config_capnp_size_bytes,
    double *stress_au);

/**
 * @brief Optimize an atomic configuration from a `PotentialConfig`.
 */
NWCHEMC_API NWChemCResult nwchemc_optimize_from_config(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *config_capnp, size_t config_capnp_size_bytes,
    double *optimized_positions_ang);

/**
 * @brief Compute harmonic vibrational frequencies from a `PotentialConfig`.
 */
NWCHEMC_API NWChemCResult nwchemc_frequencies_from_config(
    int n_atoms, const double *positions_ang, const int *atomic_numbers,
    const void *config_capnp, size_t config_capnp_size_bytes,
    double *frequencies_cm1, double *intensities_au);

/**
 * @brief Create a persistent evaluation session from a Cap'n Proto message.
 *
 * The session owns a copy of the serialized message so callers may pass a
 * buffer produced by pycapnp, capnp-c, or mmap-backed storage and release it
 * after this call returns.
 */
NWCHEMC_API NWChemCSession *nwchemc_session_create(const void *params_capnp,
                                       size_t params_capnp_size_bytes);

/**
 * @brief Create a persistent evaluation session from a `PotentialConfig`.
 *
 * The `nwchem` union arm supplies the same `NWChemParams` payload accepted by
 * `nwchemc_session_create()`.
 */
NWCHEMC_API NWChemCSession *
nwchemc_session_create_from_config(const void *config_capnp,
                                   size_t config_capnp_size_bytes);

/**
 * @brief Replace the Cap'n Proto parameter message for an existing session.
 *
 * Replacement is accepted only before the session has accepted a topology from
 * an evaluation call. After that point, create a separate session for a new
 * configuration.
 */
NWCHEMC_API int nwchemc_session_set_params(NWChemCSession *session,
                               const void *params_capnp,
                               size_t params_capnp_size_bytes);

/**
 * @brief Configure an existing session from a `PotentialConfig` message.
 *
 * Configuration is accepted only before the session has accepted a topology
 * from an evaluation call.
 */
NWCHEMC_API int nwchemc_session_configure(NWChemCSession *session,
                              const void *config_capnp,
                              size_t config_capnp_size_bytes);

/**
 * @brief Clear the accepted atom-count/species topology for a session.
 *
 * The installed `NWChemParams` remain in place. Evaluation with a new atom
 * count or ordered species list establishes the replacement topology.
 */
NWCHEMC_API int nwchemc_session_reset_topology(NWChemCSession *session);

/**
 * @brief Release a persistent evaluation session.
 */
NWCHEMC_API void nwchemc_session_destroy(NWChemCSession *session);

/**
 * @brief Compute energy and gradient using a persistent session.
 */
NWCHEMC_API NWChemCResult
nwchemc_session_energy_gradient(NWChemCSession *session, int n_atoms,
                                const double *positions_ang,
                                const int *atomic_numbers,
                                double *grad_h_bohr);

/**
 * @brief Compute energy using a persistent session.
 */
NWCHEMC_API NWChemCResult nwchemc_session_energy(NWChemCSession *session, int n_atoms,
                                     const double *positions_ang,
                                     const int *atomic_numbers);

/**
 * @brief Compute energy and forces using a persistent session.
 */
NWCHEMC_API NWChemCResult nwchemc_session_energy_forces(NWChemCSession *session,
                                            int n_atoms,
                                            const double *positions_ang,
                                            const int *atomic_numbers,
                                            double *forces_h_bohr);

/**
 * @brief Compute total electric dipole using a persistent session.
 */
NWCHEMC_API NWChemCResult nwchemc_session_dipole(NWChemCSession *session, int n_atoms,
                                     const double *positions_ang,
                                     const int *atomic_numbers,
                                     double *dipole_au);

/**
 * @brief Compute the NWChem polarizability response using a persistent session.
 */
NWCHEMC_API NWChemCResult nwchemc_session_polarizability(
    NWChemCSession *session, int n_atoms, const double *positions_ang,
    const int *atomic_numbers, double *polarizability_au);

/**
 * @brief Compute total traceless electric quadrupole using a persistent session.
 */
NWCHEMC_API NWChemCResult nwchemc_session_quadrupole(NWChemCSession *session, int n_atoms,
                                         const double *positions_ang,
                                         const int *atomic_numbers,
                                         double *quadrupole_au);

/**
 * @brief Optimize an atomic configuration using a persistent session.
 */
NWCHEMC_API NWChemCResult nwchemc_session_optimize(NWChemCSession *session, int n_atoms,
                                       const double *positions_ang,
                                       const int *atomic_numbers,
                                       double *optimized_positions_ang);

/**
 * @brief Compute harmonic vibrational frequencies using a persistent session.
 */
NWCHEMC_API NWChemCResult nwchemc_session_frequencies(
    NWChemCSession *session, int n_atoms, const double *positions_ang,
    const int *atomic_numbers, double *frequencies_cm1,
    double *intensities_au);

/**
 * @brief Compute energy and forces for one Cap'n Proto `ForceInput` step.
 *
 * This is the session-oriented potential loop entry point. The session keeps
 * the persistent `NWChemParams` method state while every call supplies a
 * `ForceInput` message containing positions, atomic numbers, and optional
 * 3x3 cell vectors. Returned energy and forces use NWChem native units:
 * Hartree and Hartree/Bohr.
 *
 * @param session Persistent session created from `NWChemParams`.
 * @param force_input_capnp Pointer to an unpacked flat `ForceInput` message.
 * @param force_input_capnp_size_bytes Size of `force_input_capnp` in bytes.
 * @param forces_h_bohr Output force array in Hartree/Bohr.
 * @param forces_len Number of doubles available in `forces_h_bohr`.
 */
NWCHEMC_API NWChemCResult nwchemc_session_calculate_forces(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, double *forces_h_bohr,
    size_t forces_len);

/**
 * @brief Compute energy and nuclear gradient for one Cap'n Proto `ForceInput`.
 *
 * Returned energy and gradient use NWChem native units: Hartree and
 * Hartree/Bohr.
 *
 * @param session Persistent session created from `NWChemParams`.
 * @param force_input_capnp Pointer to an unpacked flat `ForceInput` message.
 * @param force_input_capnp_size_bytes Size of `force_input_capnp` in bytes.
 * @param gradient_h_bohr Output gradient array in Hartree/Bohr.
 * @param gradient_len Number of doubles available in `gradient_h_bohr`.
 */
NWCHEMC_API NWChemCResult nwchemc_session_calculate_gradient(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, double *gradient_h_bohr,
    size_t gradient_len);

/**
 * @brief Compute energy for one Cap'n Proto `ForceInput` step.
 *
 * This is the session-oriented energy-only potential loop entry point. The
 * returned scalar energy is in Hartree.
 */
NWCHEMC_API NWChemCResult nwchemc_session_calculate_energy(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes);

/**
 * @brief Compute one `ForceInput` step and write a raw force buffer.
 *
 * This is the one-shot Cap'n Proto force entry point for callers that do not
 * keep a persistent session. The force buffer is returned in Hartree/Bohr.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_forces(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *forces_h_bohr, size_t forces_len);

/**
 * @brief Compute one `ForceInput` step and write a raw gradient buffer.
 *
 * This is the one-shot Cap'n Proto gradient entry point for callers that do
 * not keep a persistent session. The gradient buffer is returned in
 * Hartree/Bohr.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_gradient(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *gradient_h_bohr, size_t gradient_len);

/**
 * @brief One-shot `PotentialConfig + ForceInput -> raw forces`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_forces_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *forces_h_bohr, size_t forces_len);

/**
 * @brief One-shot `PotentialConfig + ForceInput -> raw gradient`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_gradient_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *gradient_h_bohr, size_t gradient_len);

/**
 * @brief Compute one `ForceInput` step and return scalar energy.
 *
 * This is the one-shot Cap'n Proto energy entry point for callers that do not
 * keep a persistent session. The returned scalar energy is in Hartree.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_energy(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes);

/**
 * @brief One-shot `PotentialConfig + ForceInput -> scalar energy`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_energy_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes);

/**
 * @brief Return the byte count needed for an energy-only `PotentialResult`.
 *
 * This parses the serialized `ForceInput` geometry and returns the size of the
 * unpacked flat `PotentialResult` message with only its `energy` field
 * populated. The function does not initialize or evaluate NWChem.
 */
NWCHEMC_API size_t nwchemc_energy_result_size_for_force_input(
    const void *force_input_capnp, size_t force_input_capnp_size_bytes);

/**
 * @brief Compute energy for one `ForceInput` step and write `PotentialResult`.
 *
 * The returned `NWChemCResult.energy_h` remains in Hartree. The output message
 * writes `PotentialResult.energy` in `ForceInput.energyUnit` and leaves
 * `PotentialResult.forces` empty.
 *
 * When `potential_result_capnp_capacity_bytes` is too small, the function
 * returns `ok == 0`, writes the required byte count to
 * `potential_result_capnp_size_bytes`, and does not evaluate NWChem.
 */
NWCHEMC_API NWChemCResult nwchemc_session_calculate_energy_result(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief One-shot `NWChemParams + ForceInput -> PotentialResult.energy`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_energy_result(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief One-shot `PotentialConfig + ForceInput -> PotentialResult.energy`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_energy_result_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief Return the byte count needed for a forces `PotentialResult`.
 *
 * This parses the serialized `ForceInput` geometry and returns the size of the
 * unpacked flat `PotentialResult` message with `energy` and `forces`
 * populated. The function does not initialize or evaluate NWChem.
 */
NWCHEMC_API size_t nwchemc_forces_result_size_for_force_input(
    const void *force_input_capnp, size_t force_input_capnp_size_bytes);

/**
 * @brief Return the byte count needed for a gradient `PotentialResult`.
 *
 * This parses the serialized `ForceInput` geometry and returns the size of the
 * unpacked flat `PotentialResult` message with `energy` and `gradient`
 * populated. The function does not initialize or evaluate NWChem.
 */
NWCHEMC_API size_t nwchemc_gradient_result_size_for_force_input(
    const void *force_input_capnp, size_t force_input_capnp_size_bytes);

/**
 * @brief Compute forces for one `ForceInput` step and write `PotentialResult`.
 *
 * This method-named entry point mirrors `Potential.calculateForces`. It writes
 * `PotentialResult.energy` and `PotentialResult.forces` using the
 * `ForceInput` result units.
 */
NWCHEMC_API NWChemCResult nwchemc_session_calculate_forces_result(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief Compute gradient for one `ForceInput` step and write `PotentialResult`.
 *
 * This method-named entry point mirrors `Potential.calculateGradient`. It
 * writes `PotentialResult.energy` and `PotentialResult.gradient` using the
 * `ForceInput` result units.
 */
NWCHEMC_API NWChemCResult nwchemc_session_calculate_gradient_result(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief One-shot `NWChemParams + ForceInput -> PotentialResult.forces`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_forces_result(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief One-shot `NWChemParams + ForceInput -> PotentialResult.gradient`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_gradient_result(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief One-shot `PotentialConfig + ForceInput -> PotentialResult.forces`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_forces_result_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief One-shot `PotentialConfig + ForceInput -> PotentialResult.gradient`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_gradient_result_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief Compute forces for one `ForceInput` step and write `PotentialResult`.
 *
 * This is the Cap'n Proto result-carrier entry point for RPC-style callers.
 * The session keeps persistent `NWChemParams` method state, each call supplies
 * a serialized `ForceInput`, and the caller provides a byte buffer that is
 * filled with an unpacked flat `PotentialResult` message. The output message
 * converts energy and forces to `ForceInput.energyUnit` and
 * `ForceInput.energyUnit / ForceInput.lengthUnit`.
 *
 * When `potential_result_capnp_capacity_bytes` is too small, the function
 * returns `ok == 0`, writes the required byte count to
 * `potential_result_capnp_size_bytes`, and does not evaluate NWChem.
 */
NWCHEMC_API NWChemCResult nwchemc_session_calculate_result(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief Compute one `ForceInput` step and write `PotentialResult`.
 *
 * This is the one-shot Cap'n Proto entry point for callers that do not keep a
 * persistent session. Multi-step callers should create one session and call
 * `nwchemc_session_calculate_result()` for each step so the `NWChemParams`
 * method state is applied once and reused across the loop.
 *
 * When `potential_result_capnp_capacity_bytes` is too small, the function
 * returns `ok == 0`, writes the required byte count to
 * `potential_result_capnp_size_bytes`, and does not initialize or evaluate
 * NWChem.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_result(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief Compute one `PotentialConfig + ForceInput` step and write
 * `PotentialResult`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_result_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief Compute one `ForceInput` step and write a dense Hessian buffer.
 *
 * This is the one-shot Cap'n Proto Hessian entry point for callers that do not
 * keep a persistent session. The dense row-major Hessian is returned in
 * Hartree/Bohr^2.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_hessian(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *hessian_h_bohr2, size_t hessian_len);

/**
 * @brief One-shot `PotentialConfig + ForceInput -> raw Hessian`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_hessian_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *hessian_h_bohr2, size_t hessian_len);

/**
 * @brief Return the byte count needed for a Hessian `PotentialResult`.
 *
 * This parses the serialized `ForceInput` geometry and returns the size of the
 * unpacked flat `PotentialResult` message with its `hessian` field populated.
 * The function does not initialize or evaluate NWChem.
 */
NWCHEMC_API size_t nwchemc_hessian_result_size_for_force_input(
    const void *force_input_capnp, size_t force_input_capnp_size_bytes);

/**
 * @brief Compute one `ForceInput` Hessian and write `PotentialResult.hessian`.
 *
 * The Hessian values are converted from Hartree/Bohr^2 to
 * `ForceInput.energyUnit / ForceInput.lengthUnit^2`.
 */
NWCHEMC_API NWChemCResult nwchemc_session_calculate_hessian_result(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief One-shot `NWChemParams + ForceInput -> PotentialResult.hessian`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_hessian_result(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief One-shot `PotentialConfig + ForceInput -> PotentialResult.hessian`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_hessian_result_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief Compute one `ForceInput` step and write a total dipole vector.
 *
 * This is the one-shot Cap'n Proto dipole entry point for callers that do not
 * keep a persistent session. The three-vector is returned in atomic units.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_dipole(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *dipole_au, size_t dipole_len);

/** @brief One-shot `PotentialConfig + ForceInput -> raw dipole`. */
NWCHEMC_API NWChemCResult nwchemc_calculate_dipole_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *dipole_au, size_t dipole_len);

/** @brief Return the byte count needed for a dipole `PotentialResult`. */
NWCHEMC_API size_t nwchemc_dipole_result_size_for_force_input(
    const void *force_input_capnp, size_t force_input_capnp_size_bytes);

/** @brief Compute one `ForceInput` dipole and write `PotentialResult.dipole`. */
NWCHEMC_API NWChemCResult nwchemc_session_calculate_dipole_result(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/** @brief One-shot `NWChemParams + ForceInput -> PotentialResult.dipole`. */
NWCHEMC_API NWChemCResult nwchemc_calculate_dipole_result(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/** @brief One-shot `PotentialConfig + ForceInput -> PotentialResult.dipole`. */
NWCHEMC_API NWChemCResult nwchemc_calculate_dipole_result_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief Compute one `ForceInput` step and write NWChem `aoresponse:alpha`.
 *
 * The 12 values are returned in atomic units: frequency, xx, xy, xz, yy, yz,
 * zz, eigenvalues 1-3, isotropic, anisotropic.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_polarizability(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *polarizability_au, size_t polarizability_len);

/** @brief One-shot `PotentialConfig + ForceInput -> raw polarizability`. */
NWCHEMC_API NWChemCResult nwchemc_calculate_polarizability_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *polarizability_au, size_t polarizability_len);

/** @brief Return the byte count needed for a polarizability `PotentialResult`. */
NWCHEMC_API size_t nwchemc_polarizability_result_size_for_force_input(
    const void *force_input_capnp, size_t force_input_capnp_size_bytes);

/**
 * @brief Compute one `ForceInput` polarizability and write
 * `PotentialResult.polarizability`.
 */
NWCHEMC_API NWChemCResult nwchemc_session_calculate_polarizability_result(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief One-shot `NWChemParams + ForceInput -> PotentialResult.polarizability`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_polarizability_result(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief One-shot `PotentialConfig + ForceInput -> PotentialResult.polarizability`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_polarizability_result_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief Compute one `ForceInput` step and write a quadrupole tensor.
 *
 * This is the one-shot Cap'n Proto quadrupole entry point for callers that do
 * not keep a persistent session. The six tensor components are returned in
 * atomic units as `xx, xy, xz, yy, yz, zz`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_quadrupole(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *quadrupole_au, size_t quadrupole_len);

/** @brief One-shot `PotentialConfig + ForceInput -> raw quadrupole`. */
NWCHEMC_API NWChemCResult nwchemc_calculate_quadrupole_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *quadrupole_au, size_t quadrupole_len);

/** @brief Return the byte count needed for a quadrupole `PotentialResult`. */
NWCHEMC_API size_t nwchemc_quadrupole_result_size_for_force_input(
    const void *force_input_capnp, size_t force_input_capnp_size_bytes);

/**
 * @brief Compute one `ForceInput` quadrupole and write
 * `PotentialResult.quadrupole`.
 */
NWCHEMC_API NWChemCResult nwchemc_session_calculate_quadrupole_result(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/** @brief One-shot `NWChemParams + ForceInput -> PotentialResult.quadrupole`. */
NWCHEMC_API NWChemCResult nwchemc_calculate_quadrupole_result(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief One-shot `PotentialConfig + ForceInput -> PotentialResult.quadrupole`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_quadrupole_result_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief Compute one `ForceInput` step and write a stress tensor.
 *
 * This is the one-shot Cap'n Proto stress entry point for callers that do not
 * keep a persistent session. The nine tensor components are returned in
 * NWChem atomic stress units in row-major 3x3 order.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_stress(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *stress_au, size_t stress_len);

/** @brief One-shot `PotentialConfig + ForceInput -> raw stress`. */
NWCHEMC_API NWChemCResult nwchemc_calculate_stress_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *stress_au, size_t stress_len);

/** @brief Return the byte count needed for a stress `PotentialResult`. */
NWCHEMC_API size_t nwchemc_stress_result_size_for_force_input(
    const void *force_input_capnp, size_t force_input_capnp_size_bytes);

/**
 * @brief Compute one `ForceInput` stress and write `PotentialResult.stress`.
 *
 * Stress values are converted from NWChem atomic stress units to
 * `ForceInput.energyUnit / ForceInput.lengthUnit^3`.
 */
NWCHEMC_API NWChemCResult nwchemc_session_calculate_stress_result(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/** @brief One-shot `NWChemParams + ForceInput -> PotentialResult.stress`. */
NWCHEMC_API NWChemCResult nwchemc_calculate_stress_result(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/** @brief One-shot `PotentialConfig + ForceInput -> PotentialResult.stress`. */
NWCHEMC_API NWChemCResult nwchemc_calculate_stress_result_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief Optimize one `ForceInput` step and write final coordinates.
 *
 * This is the one-shot Cap'n Proto optimization entry point for callers that
 * do not keep a persistent session. The output coordinates are returned in
 * Angstrom with length `n_atoms * 3`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_optimize(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *optimized_positions_ang, size_t optimized_positions_len);

/** @brief One-shot `PotentialConfig + ForceInput -> raw optimized positions`. */
NWCHEMC_API NWChemCResult nwchemc_calculate_optimize_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *optimized_positions_ang, size_t optimized_positions_len);

/** @brief Return the byte count needed for an optimization `PotentialResult`. */
NWCHEMC_API size_t nwchemc_optimize_result_size_for_force_input(
    const void *force_input_capnp, size_t force_input_capnp_size_bytes);

/**
 * @brief Optimize one `ForceInput` step and write
 * `PotentialResult.optimizedPos`.
 *
 * Final coordinates are converted from Angstrom to `ForceInput.lengthUnit`;
 * `PotentialResult.energy` uses `ForceInput.energyUnit`.
 */
NWCHEMC_API NWChemCResult nwchemc_session_calculate_optimize_result(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief One-shot `NWChemParams + ForceInput -> PotentialResult.optimizedPos`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_optimize_result(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief One-shot `PotentialConfig + ForceInput -> PotentialResult.optimizedPos`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_optimize_result_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief Compute one `ForceInput` step and write vibrational frequencies.
 *
 * This is the one-shot Cap'n Proto frequency entry point for callers that do
 * not keep a persistent session. The frequency output length is `n_atoms * 3`;
 * the intensity output is optional and uses the same length.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_frequencies(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *frequencies_cm1, size_t frequencies_len, double *intensities_au,
    size_t intensities_len);

/**
 * @brief Compute one `ForceInput` step and write detailed vibrational outputs.
 *
 * Frequencies and projected frequencies are in cm^-1. Intensities and
 * projected intensities are in atomic units. `normal_modes` stores the dense
 * Cartesian normal-mode matrix with `(n_atoms * 3) * (n_atoms * 3)` entries.
 * `thermochemistry` stores zero-point energy, thermal energy, thermal enthalpy,
 * entropy, and constant-volume heat capacity in NWChem native units.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_frequencies_detail(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *frequencies_cm1, size_t frequencies_len, double *intensities_au,
    size_t intensities_len, double *normal_modes, size_t normal_modes_len,
    double *projected_frequencies_cm1, size_t projected_frequencies_len,
    double *projected_intensities_au, size_t projected_intensities_len,
    double *thermochemistry, size_t thermochemistry_len);

/**
 * @brief One-shot `PotentialConfig + ForceInput -> raw harmonic frequencies`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_frequencies_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *frequencies_cm1, size_t frequencies_len, double *intensities_au,
    size_t intensities_len);

/**
 * @brief One-shot `PotentialConfig + ForceInput -> raw detailed frequencies`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_frequencies_detail_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    double *frequencies_cm1, size_t frequencies_len, double *intensities_au,
    size_t intensities_len, double *normal_modes, size_t normal_modes_len,
    double *projected_frequencies_cm1, size_t projected_frequencies_len,
    double *projected_intensities_au, size_t projected_intensities_len,
    double *thermochemistry, size_t thermochemistry_len);

/** @brief Return the byte count needed for a frequencies `PotentialResult`. */
NWCHEMC_API size_t nwchemc_frequencies_result_size_for_force_input(
    const void *force_input_capnp, size_t force_input_capnp_size_bytes);

/**
 * @brief Compute harmonic frequencies and write `PotentialResult` lists.
 *
 * `PotentialResult.frequencies` is in cm^-1 and
 * `PotentialResult.intensities` is in atomic units.
 */
NWCHEMC_API NWChemCResult nwchemc_session_calculate_frequencies_result(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief One-shot `NWChemParams + ForceInput -> PotentialResult.frequencies`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_frequencies_result(
    const void *params_capnp, size_t params_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief One-shot `PotentialConfig + ForceInput -> PotentialResult.frequencies`.
 */
NWCHEMC_API NWChemCResult nwchemc_calculate_frequencies_result_from_config(
    const void *config_capnp, size_t config_capnp_size_bytes,
    const void *force_input_capnp, size_t force_input_capnp_size_bytes,
    void *potential_result_capnp,
    size_t potential_result_capnp_capacity_bytes,
    size_t *potential_result_capnp_size_bytes);

/**
 * @brief Return the byte count needed for a `PotentialResult` step output.
 *
 * This parses the serialized `ForceInput` geometry and returns the size of the
 * unpacked flat `PotentialResult` message that
 * `nwchemc_session_calculate_result()` writes for the same step. The function
 * does not initialize or evaluate NWChem. It returns 0 when the `ForceInput`
 * message is invalid or too large for the C ABI.
 */
NWCHEMC_API size_t nwchemc_potential_result_size_for_force_input(
    const void *force_input_capnp, size_t force_input_capnp_size_bytes);

/**
 * @brief Write a Cap'n Proto `Capabilities` message describing this backend.
 *
 * Loaders negotiate against the message before dispatch: backend name and
 * version, ABI generation, availability, the calculate operations the ABI
 * serves, the `CommonMethodSpec` fields the overlay lowers, and the
 * `PotentialConfig` arms accepted. A stub build reports the same operation
 * surface with `available = false`.
 *
 * Returns 0 on success. On a too-small buffer (including the pure size query
 * `capabilities_capnp == NULL`, `capabilities_capnp_capacity_bytes == 0`)
 * returns -1 with `*capabilities_capnp_size_bytes` set to the required size.
 */
NWCHEMC_API int nwchemc_capabilities_result(void *capabilities_capnp,
                                size_t capabilities_capnp_capacity_bytes,
                                size_t *capabilities_capnp_size_bytes);

/**
 * @brief Compute a Cartesian Hessian for one Cap'n Proto `ForceInput` step.
 *
 * The session keeps persistent `NWChemParams` method state while the step
 * message supplies positions, atomic numbers, and optional 3x3 cell vectors.
 * The dense row-major Hessian is returned in Hartree/Bohr^2.
 *
 * @param session Persistent session created from `NWChemParams`.
 * @param force_input_capnp Pointer to an unpacked flat `ForceInput` message.
 * @param force_input_capnp_size_bytes Size of `force_input_capnp` in bytes.
 * @param hessian_h_bohr2 Output Hessian buffer in Hartree/Bohr^2.
 * @param hessian_len Number of doubles available in `hessian_h_bohr2`.
 */
NWCHEMC_API NWChemCResult nwchemc_session_calculate_hessian(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, double *hessian_h_bohr2,
    size_t hessian_len);

/**
 * @brief Compute dipole for one Cap'n Proto `ForceInput` step.
 *
 * The session keeps persistent `NWChemParams` method state while the step
 * message supplies positions, atomic numbers, and optional 3x3 cell vectors.
 * The dipole vector is returned in atomic units.
 *
 * @param session Persistent session created from `NWChemParams`.
 * @param force_input_capnp Pointer to an unpacked flat `ForceInput` message.
 * @param force_input_capnp_size_bytes Size of `force_input_capnp` in bytes.
 * @param dipole_au Output total dipole vector in atomic units.
 * @param dipole_len Number of doubles available in `dipole_au`.
 */
NWCHEMC_API NWChemCResult nwchemc_session_calculate_dipole(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, double *dipole_au, size_t dipole_len);

/**
 * @brief Compute polarizability for one Cap'n Proto `ForceInput` step.
 *
 * The output stores NWChem `aoresponse:alpha` in atomic units.
 */
NWCHEMC_API NWChemCResult nwchemc_session_calculate_polarizability(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, double *polarizability_au,
    size_t polarizability_len);

/**
 * @brief Compute quadrupole for one Cap'n Proto `ForceInput` step.
 *
 * The session keeps persistent `NWChemParams` method state while the step
 * message supplies positions, atomic numbers, and optional 3x3 cell vectors.
 * The quadrupole tensor is returned in atomic units as
 * `xx, xy, xz, yy, yz, zz`.
 *
 * @param session Persistent session created from `NWChemParams`.
 * @param force_input_capnp Pointer to an unpacked flat `ForceInput` message.
 * @param force_input_capnp_size_bytes Size of `force_input_capnp` in bytes.
 * @param quadrupole_au Output quadrupole tensor components in atomic units.
 * @param quadrupole_len Number of doubles available in `quadrupole_au`.
 */
NWCHEMC_API NWChemCResult nwchemc_session_calculate_quadrupole(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, double *quadrupole_au,
    size_t quadrupole_len);

/**
 * @brief Compute stress for one Cap'n Proto `ForceInput` step.
 *
 * The session keeps persistent `NWChemParams` method state while the step
 * message supplies positions, atomic numbers, and optional 3x3 cell vectors.
 * The stress tensor is returned in NWChem atomic stress units in row-major
 * 3x3 order.
 *
 * @param session Persistent session created from `NWChemParams`.
 * @param force_input_capnp Pointer to an unpacked flat `ForceInput` message.
 * @param force_input_capnp_size_bytes Size of `force_input_capnp` in bytes.
 * @param stress_au Output stress tensor in NWChem atomic stress units.
 * @param stress_len Number of doubles available in `stress_au`.
 */
NWCHEMC_API NWChemCResult nwchemc_session_calculate_stress(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, double *stress_au,
    size_t stress_len);

/**
 * @brief Optimize one Cap'n Proto `ForceInput` step.
 *
 * The session keeps persistent `NWChemParams` method state while the step
 * message supplies positions, atomic numbers, and optional 3x3 cell vectors.
 * The output coordinates are returned in Angstrom.
 *
 * @param session Persistent session created from `NWChemParams`.
 * @param force_input_capnp Pointer to an unpacked flat `ForceInput` message.
 * @param force_input_capnp_size_bytes Size of `force_input_capnp` in bytes.
 * @param optimized_positions_ang Output optimized coordinates in Angstrom.
 * @param optimized_positions_len Number of doubles available in
 *        `optimized_positions_ang`.
 */
NWCHEMC_API NWChemCResult nwchemc_session_calculate_optimize(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, double *optimized_positions_ang,
    size_t optimized_positions_len);

/**
 * @brief Compute harmonic frequencies for one Cap'n Proto `ForceInput` step.
 *
 * The session keeps persistent `NWChemParams` method state while the step
 * message supplies positions, atomic numbers, and optional 3x3 cell vectors.
 * The frequency output is returned in cm^-1 with length `n_atoms * 3`.
 * Atomic-unit intensity output is optional and uses the same length.
 */
NWCHEMC_API NWChemCResult nwchemc_session_calculate_frequencies(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, double *frequencies_cm1,
    size_t frequencies_len, double *intensities_au, size_t intensities_len);

/**
 * @brief Compute detailed vibrational outputs for one `ForceInput` step.
 *
 * Buffer lengths match `nwchemc_calculate_frequencies_detail()`.
 */
NWCHEMC_API NWChemCResult nwchemc_session_calculate_frequencies_detail(
    NWChemCSession *session, const void *force_input_capnp,
    size_t force_input_capnp_size_bytes, double *frequencies_cm1,
    size_t frequencies_len, double *intensities_au, size_t intensities_len,
    double *normal_modes, size_t normal_modes_len,
    double *projected_frequencies_cm1, size_t projected_frequencies_len,
    double *projected_intensities_au, size_t projected_intensities_len,
    double *thermochemistry, size_t thermochemistry_len);

/**
 * @brief Compute stress using a persistent session.
 */
NWCHEMC_API NWChemCResult nwchemc_session_stress(NWChemCSession *session, int n_atoms,
                                     const double *positions_ang,
                                     const int *atomic_numbers,
                                     double *stress_au);

/**
 * @brief Compute Hessian using a persistent session.
 */
NWCHEMC_API NWChemCResult nwchemc_session_hessian(NWChemCSession *session, int n_atoms,
                                      const double *positions_ang,
                                      const int *atomic_numbers,
                                      double *hessian_h_bohr2);

/**
 * @brief Return the compiled library version string.
 */
NWCHEMC_API const char *nwchemc_version(void);

/**
 * @brief Return the numeric ABI generation of the compiled library.
 *
 * Compare against the `NWCHEMC_ABI_VERSION` the consumer compiled with.
 */
NWCHEMC_API int nwchemc_abi_version(void);

/**
 * @brief Diagnostic message for the most recent configuration on this thread.
 *
 * Covers `nwchemc_set_params()`, `nwchemc_configure()`, and the session
 * setup entry points, which report failure as a bare -1 or a null session. A
 * calculation that cannot apply its configuration puts the same text into its
 * result message. Returns an empty string when the last configuration
 * succeeded.
 */
NWCHEMC_API const char *nwchemc_last_error(void);

/**
 * @brief Return 1 when the embedded NWChem runtime is available.
 */
NWCHEMC_API int nwchemc_available(void);

/**
 * @brief Finalize an owned embedded NWChem runtime.
 */
NWCHEMC_API void nwchemc_finalize(void);

#ifdef __cplusplus
}
#endif
