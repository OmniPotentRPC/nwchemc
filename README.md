# `nwchemc`

Stable C ABI for embedding NWChem from language-neutral Cap'n Proto
`PotentialConfig`, `NWChemParams`, `ForceInput`, and `PotentialResult`
messages.

`nwchemc` builds `libnwchemc.so` from a C ABI layer, modern Fortran
`iso_c_binding` / `iso_fortran_env` bridge code, and the legacy NWChem embed
entry points required for run-time database (RTDB), geometry, basis, energy,
gradient, Hessian, dipole, polarizability, quadrupole, stress, optimization,
and frequency calls.

## Documentation & integration status

- **rgpot integration guide & release checklist:** [`docs/orgmode/reference/rgpot-integration.org`](docs/orgmode/reference/rgpot-integration.org)
- **rgpot release status & RTDB stanza ledger:** [`docs/orgmode/reference/rgpot-release-status.org`](docs/orgmode/reference/rgpot-release-status.org)
- **Quickstart & reference docs:** [`docs/orgmode/index.org`](docs/orgmode/index.org)

## Integration contract for `rgpot`

The short form is `PotentialConfig.nwchem + ForceInput -> PotentialResult`.
rgpot should allocate the result buffer from the serialized `ForceInput`, then
call a session or one-shot result-carrier entry point:

```c
NWChemCSession *session =
    nwchemc_session_create_from_config(config_capnp, config_capnp_size);
size_t result_capacity =
    nwchemc_potential_result_size_for_force_input(force_input_capnp,
                                                  force_input_capnp_size);
NWChemCResult status =
    nwchemc_session_calculate_result(session, force_input_capnp,
                                     force_input_capnp_size, result_capnp,
                                     result_capacity, &result_size);
```

One-shot callers can use `nwchemc_calculate_result_from_config()` with the same
serialized messages. Method-specific calls such as
`nwchemc_calculate_forces_result_from_config()` and
`nwchemc_calculate_gradient_result_from_config()` are available when rgpot wants
a narrower result carrier; frequency carriers include
`PotentialResult.normalModes`, projected vibrational fields, and frequency
thermochemistry scalar fields. See `docs/orgmode/reference/rgpot-integration.org` for the
merge and pull-request release checklist, supported operation matrix,
real-NWChem probes, and the NWChem Plane-Wave (NWPW) stress probe.

## Build

### Stub and parser build

This path compiles only the C ABI stub, Cap'n Proto parser, feature inventory,
and cmocka tests, leaving NWChem unlinked.

```bash
meson setup build -Dwith_tests=true
meson compile -C build
meson test -C build --print-errorlogs
```

The pixi environment installs cmocka, Cap'n Proto, Meson, and the developer
lint and test commands:

```bash
pixi run test-stub
pixi run test-cmocka
pixi run inventory-check
pixi run inventory-gen
pixi run test-integration-matrix
pixi run debug-backtrace-smoke
pixi run fortran-lint
pixi run lychee
pixi run prek
```

`tools/nwchemc_debug.c` installs optional `SIGSEGV` / `SIGABRT` / `SIGFPE`
handlers and prints `backtrace(3)` frames. Meson option
`-Dwith_debug_backtrace=true` is enabled by default for
`nwchemc_feature_driver`. Use `NWCHEMC_DEBUG=1` to enable handlers in tools, or
run `./build/nwchemc_feature_driver crash-test` for the deliberate abort smoke
test.

### Real NWChem embed build

`-Dnwchem_root` must point at an NWChem source/build tree, not at a packaged
runtime prefix. The tree must contain:

- `src/config/nwchem_config.h`
- `src/tools/install/bin/ga-config`
- `src/stubs.o`
- source include directories under `src/`
- archives under `lib/$NWCHEM_TARGET`

Build `src/stubs.o` through NWChem if the object is missing:

```bash
export NWCHEM_TOP=/path/to/nwchem
export NWCHEM_TARGET=LINUX64
make -C "$NWCHEM_TOP/src" stubs.o
```

Many NWChem builds provide static archives without position-independent code (PIC). In that case, build `nwchemc` as a static library and link the real
tests as executables:

```bash
meson setup build-nwchem \
  -Dwith_nwchem=true \
  -Dnwchem_root="$NWCHEM_TOP" \
  -Dnwchem_target="$NWCHEM_TARGET" \
  -Dwith_tests=true \
  -Ddefault_library=static
meson compile -C build-nwchem
meson test -C build-nwchem --print-errorlogs
```

If the NWChem build requires a Message Passing Interface (MPI) launch even for
small in-process tests, set the real-test rank count at configure time. The
`OMPI_MCA_*` variables are Open MPI transport controls and are only needed on
hosts that require them:

```bash
meson setup build-nwchem \
  -Dwith_nwchem=true \
  -Dnwchem_root="$NWCHEM_TOP" \
  -Dnwchem_target="$NWCHEM_TARGET" \
  -Dwith_tests=true \
  -Ddefault_library=static \
  -Dnwchem_test_mpi_ranks=2
env OMPI_MCA_pml=ob1 OMPI_MCA_btl=self,tcp \
  meson test -C build-nwchem --print-errorlogs --num-processes 2
```

#### Installed package smoke

Real NWChem builds install a package surface for consumers instead of requiring
them to include this repository as a subproject. CMake consumers use the
exported target:

```cmake
find_package(nwchemc CONFIG REQUIRED)

add_executable(consumer main.c)
target_link_libraries(consumer PRIVATE nwchemc::nwchemc)
```

Pkg-config consumers use the installed `.pc` file:

```bash
export PKG_CONFIG_PATH="$prefix/lib64/pkgconfig:$prefix/lib/pkgconfig:${PKG_CONFIG_PATH:-}"
pkg-config --cflags --libs nwchemc
pkg-config --static --libs nwchemc
```

The real-NWChem Meson suite registers `nwchem-installed-cmake-consumer` when
CMake is available and `nwchem-installed-pkgconfig-consumer` when Meson and
pkg-config are available. Each test builds and installs `nwchemc` into a
scratch prefix. It then compiles a separate consumer via
`find_package(nwchemc CONFIG REQUIRED)` or `pkg-config --cflags --libs nwchemc`
and runs that consumer with the configured MPI rank count.

The build reads `NW_MODULE_LIBS` from `nwchem_config.h`, GA linker flags from
`ga-config`, and optional support archives from the NWChem library directory.
`libperfm` is always requested; `libpeigs` and `libpeigs_comm` are added only
when the corresponding archive exists.

Shared `libnwchemc.so` builds are still supported when the selected NWChem
archives are PIC-compatible:

```bash
meson setup build-nwchem-shared \
  -Dwith_nwchem=true \
  -Dnwchem_root="$NWCHEM_TOP" \
  -Dnwchem_target="$NWCHEM_TARGET" \
  -Dwith_tests=true
```

If the shared link probe reports `relocation R_X86_64_PC32 ... can not be used
when making a shared object`, use the static build above or rebuild the NWChem
archives with PIC flags for the target:

```bash
export NWCHEM_TOP=/path/to/nwchem
export MPI_LOC=/path/to/openmpi   # if FORCE_MPI_ENV is required
./tools/rebuild_nwchem_pic.sh     # EXTRA_FOPTIONS=-fPIC + GA CFLAGS_FORGA=-fPIC
meson setup build-nwchem-shared \
  -Dwith_nwchem=true \
  -Dnwchem_root="$NWCHEM_TOP" \
  -Dnwchem_target="$NWCHEM_TARGET" \
  -Ddefault_library=shared
meson compile -C build-nwchem-shared
```

### CLI and embed comparison

The CLI matrix uses `.nw` files under `tests/integration/nw/` and tolerances in
`tests/integration/task_matrix.json`.

CLI-only comparison:

```bash
pixi run -e nwchem-runtime test-nwchem-compare
```

CLI-vs-embed comparison with direct executables:

```bash
python3 tools/compare_nwchem_cli.py \
  --out-dir build/nwchem-compare-embed \
  --embed-build build-nwchem \
  --require-cli \
  --require-embed
```

CLI-vs-embed comparison when both the CLI and embed runs need an MPI launcher:

```bash
python3 tools/compare_nwchem_cli.py \
  --out-dir build/nwchem-compare-embed \
  --embed-build build-nwchem \
  --require-cli \
  --require-embed \
  --nwchem-command "mpirun -np 2 $NWCHEM_TOP/bin/$NWCHEM_TARGET/nwchem" \
  --embed-command "mpirun -np 2"
```

The comparison report is written as `nwchem_compare_report.txt` and
`nwchem_compare_report.json` in the selected output directory. The embed leg
writes `NWCHEMC_COMPARE_JSON` through real C ABI probes (`test_nwchem_energy_forces`,
`test_nwchem_postscf_energy`, `test_nwchem_optimize_freq`,
`test_nwchem_primary_props`) so the report captures embedded primary observables
(energy, gradient/forces, optimize positions, frequency magnitudes, dipole,
quadrupole, and Hessian via the CLI `.hess` file), directly from the linked
library.

`tests/integration/task_matrix.json` declares `embed_compare` rows, Meson probe
names, and tolerances. Polarizability is embed-proven with a non-trivial
magnitude check (`nwchemc_polarizability`) and stays separate from energy-only
CLI logs. Authoritative embed-vs-CLI runs use a real NWChem embed build and CLI
on the same host; running the CLI alone verifies only the standalone
executable. Conda-forge `nwchem` is a runtime executable prefix rather than a
`-Dnwchem_root` embed tree. Stress requires an NWChem tree linked with NWPW and
Pseudopotential Plane-Wave (PSPW) modules.

Integration/CI: `.github/workflows/ci.yml` runs the stub, cmocka, and debug
smoke path plus optional CLI comparison. Default CI runs without an NWChem
embed build tree.

Commit hooks live in `prek.toml` (install with `prek install`), and
`.lychee.toml` sets link-check scope. Coverage tracks in-tree C under the stub,
parser, and cmocka suites; real embed coverage needs an NWChem build tree.

## Feature inventory and C driver

Every `NWChemModuleName`, input stanza kind, top-level `NWChemParams` field, and
public `nwchemc_*` ABI entrypoint is interned in
`schema/inventory/nwchem_features.json` with C accessors in
`include/nwchemc_features.h` / `src/nwchemc_features.c`. Regenerate with
`pixi run inventory-gen`; cross-check with `pixi run inventory-check`.

`tools/nwchemc_feature_driver.c` exercises interned classes through public
entry points (inventory/validate/stub-abi/params/all). Meson registers it under
the `cmocka` / `inventory` / `drivers` suites. Params mode needs a flat
`NWChemParams` fixture (`NWCHEMC_PARSER_FIXTURE` or argv[2]).

Beyond energy and forces, these entry points expose higher-order properties
from the same `NWChemParams` message. `nwchemc_hessian()` fills a dense
row-major Cartesian Hessian in Hartree/Bohr^2. NWChem uses central differences of gradients when an analytic Hessian is
unavailable, without marking the result. `nwchemc_analytic_hessian()` returns
the same matrix from the analytic code only. It fails before any calculation
and returns the reason for methods without one, such as second-order
Moller-Plesset perturbation theory (MP2), Restricted Open-Shell Hartree-Fock (ROHF),
or meta-generalized gradient approximation (meta-GGA) functionals.
`nwchemc_dipole()` fills a three-element total dipole vector in atomic units and
returns the associated total energy in `NWChemCResult.energy_h`.
`nwchemc_polarizability()` fills the 12-element NWChem `aoresponse:alpha`
vector in atomic units and returns the associated total energy in
`NWChemCResult.energy_h`.
`nwchemc_stress()` fills a row-major 3-by-3 stress tensor in NWChem atomic
stress units and returns the associated total energy in
`NWChemCResult.energy_h` when available.

## Vendored `capnp-c` runtime

The build vendors the MIT-licensed `capnp-c` runtime and compiler plugin. Meson
builds `capnpc-c`, generates C bindings for `schema/Potentials.capnp`, and
compiles those generated readers into `nwchemc`. The public ABI remains the
checked-in C header and serialized Cap'n Proto bytes.
