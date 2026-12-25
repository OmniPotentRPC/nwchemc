project(
  'nwchemc',
  ['c', 'fortran'],
  version: files('version.txt'),
  default_options: ['warning_level=2', 'c_std=c11'],
)

cc = meson.get_compiler('c')
fc = meson.get_compiler('fortran')
python = find_program('python3')
pkgconfig = import('pkgconfig')
add_project_arguments(
  '-DNWCHEMC_VERSION_STRING="' + meson.project_version() + '"',
  language: 'c',
)
schema_wrap_version = run_command(
  python,
  [
    '-c',
    'import re, sys; text = open(sys.argv[1]).read(); directory = re.search(r"directory = rgconf-([0-9a-f]+)", text); revision = re.search(r"revision = ([0-9a-f]+)", text); sys.exit("rgconf-schema.wrap directory/revision mismatch") if not (directory and revision and directory.group(1) == revision.group(1)) else print("rgconf@" + directory.group(1))',
    meson.current_source_dir() / 'subprojects/rgconf-schema.wrap',
  ],
  check: true,
).stdout().strip()
add_project_arguments(
  '-DNWCHEMC_SCHEMA_VERSION="' + schema_wrap_version + '"',
  language: 'c',
)
math_dep = cc.find_library('m', required: false)
# dlopen and dladdr, which nwchemc.c asks for its own file. They are in the C
# library on macOS and in recent glibc.
dl_dep = cc.find_library('dl', required: false)
cmocka_dep = dependency('cmocka', required: get_option('with_tests'))

inc = include_directories('include', 'src')
nwchem_root = get_option('nwchem_root')
nwchem_target = get_option('nwchem_target')
has_nwchem = get_option('with_nwchem') and nwchem_root != ''
need_capnp_c = get_option('with_tests') or has_nwchem

common_c_args = []
if cc.get_id() != 'msvc'
  common_c_args += ['-Wall', '-Wextra', '-Wpedantic']
endif

nwchemc_params_sources = []
nwchemc_params_deps = []
nwchemc_params_includes = []
if has_nwchem
  nwchem_root_probe = run_command(
    python,
    [
      meson.current_source_dir() / 'tools/nwchem_root_probe.py',
      nwchem_root,
      '--target',
      nwchem_target,
    ],
    check: false,
  )
  if nwchem_root_probe.returncode() != 0
    message(nwchem_root_probe.stdout().strip())
    message(nwchem_root_probe.stderr().strip())
    error('NWChem embed root validation failed')
  endif
endif
nwchemc_apply_f_dep = []
if need_capnp_c
  capnp = find_program('capnp')
  # b_sanitize=none: sanitizer lanes cover first-party code; the vendored
  # c-capnproto runtime has known UB (left-shift negative, null memcpy).
  capnp_c_project = subproject('c-capnproto', default_options: ['b_sanitize=none'])
  capnp_c_dep = capnp_c_project.get_variable('capnp_c_dep')
  capnpc_c = capnp_c_project.get_variable('capnpc_c')
  # Canonical contract pinned via subprojects/rgconf-schema.wrap. The
  # vendored schema/Potentials.capnp and schema/common.capnp must stay
  # byte-identical (schema-sync-potential and schema-sync-common).
  rgconf_schema = subproject('rgconf-schema', required: get_option('schema_sync'))
  rgconf_schema_found = rgconf_schema.found()
  if rgconf_schema_found
    rgconf_potential_capnp = rgconf_schema.get_variable('potential_capnp_file')
    rgconf_common_capnp = rgconf_schema.get_variable('common_capnp_file')
  endif
  subdir('schema')
  nwchemc_params_sources = ['src/nwchemc_params.c', potentials_capnp_c_src]
  nwchemc_params_deps = [capnp_c_dep, potentials_capnp_c_dep]
  nwchemc_params_includes = [include_directories('schema')]
  # Needs a linked backend (nwchemc.c or nwchemc_stub.c) for the getters, so
  # it stays out of nwchemc_params_sources (whose consumers may link neither).
  nwchemc_capabilities_sources = ['src/nwchemc_capabilities.c']

  # Public capnp-fortran: decode NWChemParams in Fortran (migrate exploded setters).
  capnp_fortran_proj = subproject('capnp-fortran')
  capnp_fortran_dep = capnp_fortran_proj.get_variable('capnp_fortran_dep')
  capnpc_fortran = capnp_fortran_proj.get_variable('capnpc_fortran')
  potentials_capnp_f = custom_target(
    'potentials-capnp-f',
    input: [
      meson.current_source_dir() / 'schema' / 'Potentials.capnp',
      meson.current_source_dir() / 'schema' / 'common.capnp',
    ],
    output: ['potentials_capnp.f90', 'common_capnp.f90'],
    command: [
      python,
      meson.current_source_dir() / 'tools' / 'capnpc_fortran_compile.py',
      capnp,
      capnpc_fortran,
      meson.current_source_dir() / 'schema',
      '@OUTDIR@',
      '@INPUT@',
      '@OUTPUT0@',
      '@OUTPUT1@',
    ],
  )
  nwchemc_apply_f = static_library(
    'nwchemc_apply_f',
    [potentials_capnp_f, 'src/nwchemc_embed_apply_params.f90'],
    dependencies: capnp_fortran_dep,
    # The generated schema exceeds the 132-column free-form limit.
    fortran_args: ['-ffree-line-length-none'],
    gnu_symbol_visibility: 'hidden',
    install: false,
  )
  nwchemc_apply_f_dep = declare_dependency(
    link_with: nwchemc_apply_f,
    dependencies: capnp_fortran_dep,
  )
endif

nwchemc_features = static_library(
  'nwchemc_features',
  'src/nwchemc_features.c',
  include_directories: inc,
  c_args: common_c_args,
  gnu_symbol_visibility: 'hidden',
  install: false,
)

nwchemc_features_dep = declare_dependency(
  link_with: nwchemc_features,
  include_directories: inc,
)

nwchemc_stub = static_library(
  'nwchemc_stub',
  'src/nwchemc_stub.c',
  include_directories: inc,
  c_args: common_c_args,
  gnu_symbol_visibility: 'hidden',
  install: false,
)

nwchemc_stub_dep = declare_dependency(
  link_with: nwchemc_stub,
  include_directories: inc,
)

if has_nwchem
  nwchem_config_h = nwchem_root / 'src/config/nwchem_config.h'
  nwchem_module_libs_raw = run_command(
    python,
    [
      '-c',
      'import pathlib, re, sys; text = pathlib.Path(sys.argv[1]).read_text(); match = re.search(r"^NW_MODULE_LIBS\\s*=\\s*(.*)$", text, re.M); sys.exit(1) if not match else print(match.group(1))',
      nwchem_config_h,
    ],
    check: true,
  ).stdout().strip()
  nwchem_module_libs = nwchem_module_libs_raw.split()
  # NWPW/PSPW tasks need an NWChem tree that linked those modules (not smallqm).
  nwchem_has_nwpw = run_command(
    python,
    [
      '-c',
      'import pathlib,re,sys;t=pathlib.Path(sys.argv[1]).read_text();s=re.search(r"^NW_MODULE_SUBDIRS\\s*=\\s*(.*)$",t,re.M);e=re.search(r"^EXCLUDED_SUBDIRS\\s*=\\s*(.*)$",t,re.M);subs=(s.group(1) if s else "").lower().split();excl=(e.group(1) if e else "").lower().split();print("1" if ("nwpw" in subs and "nwpw" not in excl) else "0")',
      nwchem_config_h,
    ],
    check: true,
  ).stdout().strip() == '1'
  ga_config = find_program(nwchem_root / 'src/tools/install/bin/ga-config')
  ga_ldflags = run_command(ga_config, '--ldflags', check: true).stdout().strip().split()
  # Prefer NWChem libext ILP64 OpenBLAS; drop LP64 system -lopenblas from ga-config.
  ga_libs = []
  foreach _ga_lib : run_command(ga_config, '--libs', check: true).stdout().strip().split()
    if _ga_lib != '-lopenblas'
      ga_libs += [_ga_lib]
    endif
  endforeach
  ga_libs += ['-lnwc_openblas']
  mpi_libdirs = run_command(
    python,
    [
      '-c',
      'import pathlib; dirs = ["/usr/lib", "/usr/lib64", "/usr/local/lib"]; print(" ".join("-Wl,-rpath-link," + d for d in dirs if any(pathlib.Path(d).glob("libmpi.so*"))))',
    ],
    check: true,
  ).stdout().strip().split()
  nwchem_c_args = common_c_args + [
    '-DNWCHEMC_HAS_NWCHEM=1',
    '-DGFORTRAN=1',
    '-I' + nwchem_root + '/src/include',
    '-I' + nwchem_root + '/src/tools/install/include',
  ]
  # -fallow-argument-mismatch: NWChem F77 entry points use default integer=8
  # while the C-interop F90 layer keeps selected integer(c_int)/int() values as
  # kind 4; gfortran 14+ promotes that mismatch to an error.
  nwchem_f90_args = [
    '-DNWCHEMC_HAS_NWCHEM=1',
    '-fdefault-integer-8',
    '-ffast-math',
    '-std=legacy',
    '-fallow-argument-mismatch',
  ]
  nwchem_legacy_args = [
    '-DNWCHEMC_HAS_NWCHEM=1',
    '-I' + nwchem_root + '/src/basis',
    '-I' + nwchem_root + '/src/include',
    '-I' + nwchem_root + '/src/nwpw/nwpwlib/utilities',
    '-I' + nwchem_root + '/src/util',
    '-I' + nwchem_root + '/src/tools/install/include',
    '-fdefault-integer-8',
    '-ffast-math',
    '-std=legacy',
    '-fallow-argument-mismatch',
    '-DGFORTRAN',
    '-DLINUX64',
    '-DEXT_INT',
    '-DOPENBLAS',
    '-Wno-unused-parameter',
  ]
  nwchem_utility_libs_raw = run_command(
    python,
    [
      meson.current_source_dir() / 'tools/nwchem_link_utility_libs.py',
      nwchem_root,
      '--target',
      nwchem_target,
    ],
    check: true,
  ).stdout().strip()
  nwchem_utility_libs = nwchem_utility_libs_raw == '' ? [] : nwchem_utility_libs_raw.split()
  nwchemc_errquit = static_library(
    'nwchemc_errquit',
    [
      'src/nwchemc_errquit.F',
      'src/nwchemc_guard.F',
      'src/nwchemc_guard.c',
    ],
    include_directories: inc,
    c_args: common_c_args,
    fortran_args: nwchem_legacy_args,
    install: false,
  )
  nwchemc_legacy = static_library(
    'nwchemc_legacy',
    [
      'src/nwchem_embed_legacy.F',
      'src/nwchem_rtdb_put_dbl_array.F',
      'src/nwchem_rtdb_put_dbl.F',
      'src/nwchem_rtdb_put_int_array.F',
      'src/nwchem_rtdb_put_int.F',
      'src/nwchem_rtdb_put_log_array.F',
      nwchem_root + '/src/nwpw/nwpwlib/utilities/btdb.F',
    ],
    include_directories: inc,
    fortran_args: nwchem_legacy_args,
    gnu_symbol_visibility: 'hidden',
    install: false,
  )
  nwchem_link_args = [
    '-L' + nwchem_root + '/lib/' + nwchem_target,
    '-L' + nwchem_root + '/src/tools/install/lib',
    '-L' + nwchem_root + '/src/libext/lib',
  ] + ga_ldflags + mpi_libdirs + [
    '-Wl,--start-group',
    nwchem_root + '/src/stubs.o',
    '-lnwctask',
  ] + nwchem_module_libs + nwchem_utility_libs + [
    '-lcomex',
  ] + ga_libs + [
    '-Wl,--end-group',
    '-lgfortran',
    '-lpthread',
    '-lm',
  ]
  builds_shared_nwchemc = get_option('default_library') != 'static'
  if builds_shared_nwchemc and host_machine.system() == 'linux' and cc.get_argument_syntax() == 'gcc'
    nwchem_link_args += ['-Wl,-z,defs']
  endif
  if builds_shared_nwchemc and host_machine.system() == 'linux' and cc.get_argument_syntax() == 'gcc'
    message('Checking NWChem archives can link into libnwchemc.so')
    nwchem_link_probe = run_command(
      cc,
      [
        '-shared',
        '-fPIC',
        meson.current_source_dir() / 'tools/nwchem_link_probe.c',
        '-o',
        meson.current_build_dir() / 'nwchem-link-probe.so',
      ] + nwchem_link_args,
      check: false,
    )
    if nwchem_link_probe.returncode() != 0
      message(nwchem_link_probe.stderr().strip())
      error('NWChem archives and link dependencies cannot form libnwchemc.so for ' + nwchem_target)
    endif
  endif
  nwchemc_version_script = meson.current_source_dir() / 'src/libnwchemc.map'
  # The first of two global definitions is kept. One of the two linkers
  # has no wrap flag, so the engine defines errquit and is linked first.
  nwchem_duplicate_args = ['-Wl,--allow-multiple-definition']
  if host_machine.system() == 'darwin'
    nwchem_duplicate_args = ['-Wl,-multiply_defined,suppress']
  endif
  nwchemc_shared_link_args = nwchem_link_args + nwchem_duplicate_args
  nwchemc_shared_link_depends = []
  if builds_shared_nwchemc and host_machine.system() == 'linux' and cc.get_argument_syntax() == 'gcc'
    nwchemc_shared_link_args += ['-Wl,--version-script=' + nwchemc_version_script]
    nwchemc_shared_link_depends += files('src/libnwchemc.map')
  endif
  # Whole-archive legacy so embed ga_create_JKblocked overrides NWChem moints.
  nwchemc = library(
    'nwchemc',
    ['src/nwchemc.c', 'src/nwchem_embed_c_api.f90'] + nwchemc_params_sources +
    nwchemc_capabilities_sources,
    include_directories: [inc] + nwchemc_params_includes,
    dependencies: nwchemc_params_deps + [nwchemc_apply_f_dep, dl_dep],
    c_args: nwchem_c_args + ['-DNWCHEMC_ERRQUIT_GUARD=1'] + (builds_shared_nwchemc ? ['-DNWCHEMC_BUILDING_SHARED=1'] : []),
    fortran_args: nwchem_f90_args,
    gnu_symbol_visibility: 'hidden',
    link_whole: [nwchemc_errquit, nwchemc_legacy],
    link_args: nwchemc_shared_link_args,
    link_depends: nwchemc_shared_link_depends,
    soversion: meson.project_version().split('.')[0],
    install: true,
  )
  nwchemc_consumer_deps = []
  nwchemc_consumer_link_args = []
  if not builds_shared_nwchemc
    nwchemc_consumer_deps += nwchemc_params_deps + [dl_dep]
    # allow-multiple so embed ga_create_JKblocked wins over NWChem moints.
    nwchemc_consumer_link_args += nwchem_link_args + nwchem_duplicate_args
  endif
  nwchemc_dep = declare_dependency(
    link_with: nwchemc,
    dependencies: nwchemc_consumer_deps,
    link_args: nwchemc_consumer_link_args,
  )
  install_headers('include/nwchemc.h', 'include/nwchemc_features.h', subdir: 'nwchemc')
  pkgconfig.generate(
    name: 'nwchemc',
    filebase: 'nwchemc',
    libraries: nwchemc,
    subdirs: 'nwchemc',
    libraries_private: nwchemc_consumer_link_args,
    version: meson.project_version(),
    description: 'Stable C ABI for embedding NWChem',
  )
endif

if get_option('with_tests')
  probe_test_env = [
    'TMPDIR=' + meson.current_build_dir(),
    'NWCHEMC_TEST_SCRATCH_ROOT=' + meson.current_build_dir() / 'probe-tests',
  ]
  test(
    'feature-inventory-check',
    python,
    args: [meson.current_source_dir() / 'tools/check_feature_inventory.py'],
    suite: ['cmocka', 'inventory'],
  )
  test(
    'readme-abi-surface',
    python,
    args: [meson.current_source_dir() / 'tests/test_readme_abi_surface.py'],
    suite: ['inventory', 'docs'],
  )
  if host_machine.system() == 'linux' and cc.get_argument_syntax() == 'gcc'
    nwchemc_abi_probe = shared_library(
      'nwchemc_abi_probe',
      ['src/nwchemc_stub.c'] + nwchemc_params_sources + nwchemc_capabilities_sources,
      include_directories: [inc] + nwchemc_params_includes,
      dependencies: nwchemc_params_deps,
      c_args: common_c_args + ['-DNWCHEMC_BUILDING_SHARED=1'],
      gnu_symbol_visibility: 'hidden',
      link_args: [
        '-Wl,--version-script=' + (meson.current_source_dir() / 'src/libnwchemc.map'),
      ],
      link_depends: files('src/libnwchemc.map'),
      install: false,
    )
    test(
      'abi-symbol-visibility',
      python,
      args: [
        meson.current_source_dir() / 'tests/test_abi_symbol_visibility.py',
        nwchemc_abi_probe.full_path(),
      ],
      depends: nwchemc_abi_probe,
      suite: ['abi', 'packaging'],
    )
  endif
  test(
    'meson-install-contract',
    python,
    args: [meson.current_source_dir() / 'tests/test_meson_install_contract.py'],
    suite: ['inventory', 'packaging'],
  )
  test(
    'cmake-real-nwchem-contract',
    python,
    args: [meson.current_source_dir() / 'tests/test_cmake_real_nwchem_contract.py'],
    suite: ['inventory', 'packaging'],
  )
  test(
    'features-cmocka',
    executable(
      'test_features_cmocka',
      'tests/cmocka/test_features_cmocka.c',
      dependencies: [nwchemc_features_dep, cmocka_dep],
      include_directories: inc,
      c_args: common_c_args,
    ),
    suite: ['cmocka', 'inventory'],
  )
  # Encoded capnp test fixtures: [variable/target name, input, output, root type].
  nwchem_fixture_specs = [
    ['nwchem_parser_params_bin', 'tests/nwchem_params_parser.capnp.txt', 'nwchem_params_parser.bin', 'NWChemParams'],
    ['nwchem_direct_dft_params_bin', 'tests/nwchem_params_direct_dft.capnp.txt', 'nwchem_params_direct_dft.bin', 'NWChemParams'],
    ['nwchem_ccsd_energy_params_bin', 'tests/nwchem_params_ccsd_energy.capnp.txt', 'nwchem_params_ccsd_energy.bin', 'NWChemParams'],
    ['nwchem_compact_cells_params_bin', 'tests/nwchem_params_compact_cells.capnp.txt', 'nwchem_params_compact_cells.bin', 'NWChemParams'],
    ['nwchem_tce_methods_params_bin', 'tests/nwchem_params_tce_methods.capnp.txt', 'nwchem_params_tce_methods.bin', 'NWChemParams'],
    ['nwchem_pspspin_params_bin', 'tests/nwchem_params_pspspin.capnp.txt', 'nwchem_params_pspspin.bin', 'NWChemParams'],
    ['nwchem_pspspin_many_params_bin', 'tests/nwchem_params_pspspin_many.capnp.txt', 'nwchem_params_pspspin_many.bin', 'NWChemParams'],
    ['nwchem_nwpw_spin_mode_params_bin', 'tests/nwchem_params_nwpw_spin_mode.capnp.txt', 'nwchem_params_nwpw_spin_mode.bin', 'NWChemParams'],
    ['nwchem_nwpw_allow_translation_params_bin', 'tests/nwchem_params_nwpw_allow_translation.capnp.txt', 'nwchem_params_nwpw_allow_translation.bin', 'NWChemParams'],
    ['nwchem_nwpw_cutoff_alias_params_bin', 'tests/nwchem_params_nwpw_cutoff_alias.capnp.txt', 'nwchem_params_nwpw_cutoff_alias.bin', 'NWChemParams'],
    ['nwchem_nwpw_mc_steps_params_bin', 'tests/nwchem_params_nwpw_mc_steps.capnp.txt', 'nwchem_params_nwpw_mc_steps.bin', 'NWChemParams'],
    ['nwchem_nwpw_bo_steps_default_params_bin', 'tests/nwchem_params_nwpw_bo_steps_default.capnp.txt', 'nwchem_params_nwpw_bo_steps_default.bin', 'NWChemParams'],
    ['nwchem_nwpw_bo_time_step_default_params_bin', 'tests/nwchem_params_nwpw_bo_time_step_default.capnp.txt', 'nwchem_params_nwpw_bo_time_step_default.bin', 'NWChemParams'],
    ['nwchem_nwpw_bo_fake_mass_default_params_bin', 'tests/nwchem_params_nwpw_bo_fake_mass_default.capnp.txt', 'nwchem_params_nwpw_bo_fake_mass_default.bin', 'NWChemParams'],
    ['nwchem_nwpw_scaling_default_params_bin', 'tests/nwchem_params_nwpw_scaling_default.capnp.txt', 'nwchem_params_nwpw_scaling_default.bin', 'NWChemParams'],
    ['nwchem_nwpw_np_dimensions_default_params_bin', 'tests/nwchem_params_nwpw_np_dimensions_default.capnp.txt', 'nwchem_params_nwpw_np_dimensions_default.bin', 'NWChemParams'],
    ['nwchem_nwpw_tolerances_default_params_bin', 'tests/nwchem_params_nwpw_tolerances_default.capnp.txt', 'nwchem_params_nwpw_tolerances_default.bin', 'NWChemParams'],
    ['nwchem_nwpw_mc_steps_default_params_bin', 'tests/nwchem_params_nwpw_mc_steps_default.capnp.txt', 'nwchem_params_nwpw_mc_steps_default.bin', 'NWChemParams'],
    ['nwchem_brillouin_tetrahedron_params_bin', 'tests/nwchem_params_brillouin_tetrahedron.capnp.txt', 'nwchem_params_brillouin_tetrahedron.bin', 'NWChemParams'],
    ['nwchem_brillouin_dos_grid_params_bin', 'tests/nwchem_params_brillouin_dos_grid.capnp.txt', 'nwchem_params_brillouin_dos_grid.bin', 'NWChemParams'],
    ['nwchem_nwpw_et_params_bin', 'tests/nwchem_params_nwpw_et.capnp.txt', 'nwchem_params_nwpw_et.bin', 'NWChemParams'],
    ['nwchem_nwpw_temperature_params_bin', 'tests/nwchem_params_nwpw_temperature.capnp.txt', 'nwchem_params_nwpw_temperature.bin', 'NWChemParams'],
    ['nwchem_basis_options_params_bin', 'tests/nwchem_params_basis_options.capnp.txt', 'nwchem_params_basis_options.bin', 'NWChemParams'],
    ['nwchem_nwpw_dos_default_params_bin', 'tests/nwchem_params_nwpw_dos_default.capnp.txt', 'nwchem_params_nwpw_dos_default.bin', 'NWChemParams'],
    ['nwchem_nwpw_mapping_alias_params_bin', 'tests/nwchem_params_nwpw_mapping_alias.capnp.txt', 'nwchem_params_nwpw_mapping_alias.bin', 'NWChemParams'],
    ['nwchem_nwpw_mapping_default_params_bin', 'tests/nwchem_params_nwpw_mapping_default.capnp.txt', 'nwchem_params_nwpw_mapping_default.bin', 'NWChemParams'],
    ['nwchem_nwpw_virtual_alias_params_bin', 'tests/nwchem_params_nwpw_virtual_alias.capnp.txt', 'nwchem_params_nwpw_virtual_alias.bin', 'NWChemParams'],
    ['nwchem_nwpw_one_electron_guess_defaults_params_bin', 'tests/nwchem_params_nwpw_one_electron_guess_defaults.capnp.txt', 'nwchem_params_nwpw_one_electron_guess_defaults.bin', 'NWChemParams'],
    ['nwchem_nwpw_fractional_orbitals_default_params_bin', 'tests/nwchem_params_nwpw_fractional_orbitals_default.capnp.txt', 'nwchem_params_nwpw_fractional_orbitals_default.bin', 'NWChemParams'],
    ['nwchem_nwpw_smear_orbitals_default_params_bin', 'tests/nwchem_params_nwpw_smear_orbitals_default.capnp.txt', 'nwchem_params_nwpw_smear_orbitals_default.bin', 'NWChemParams'],
    ['nwchem_nwpw_virtual_orbitals_default_params_bin', 'tests/nwchem_params_nwpw_virtual_orbitals_default.capnp.txt', 'nwchem_params_nwpw_virtual_orbitals_default.bin', 'NWChemParams'],
    ['nwchem_nwpw_translate_vector_default_params_bin', 'tests/nwchem_params_nwpw_translate_vector_default.capnp.txt', 'nwchem_params_nwpw_translate_vector_default.bin', 'NWChemParams'],
    ['nwchem_nwpw_cell_expand_default_params_bin', 'tests/nwchem_params_nwpw_cell_expand_default.capnp.txt', 'nwchem_params_nwpw_cell_expand_default.bin', 'NWChemParams'],
    ['nwchem_brillouin_monkhorst_default_params_bin', 'tests/nwchem_params_brillouin_monkhorst_default.capnp.txt', 'nwchem_params_brillouin_monkhorst_default.bin', 'NWChemParams'],
    ['nwchem_brillouin_dos_grid_default_params_bin', 'tests/nwchem_params_brillouin_dos_grid_default.capnp.txt', 'nwchem_params_brillouin_dos_grid_default.bin', 'NWChemParams'],
    ['force_input_step_a_bin', 'tests/force_input_step_a.capnp.txt', 'force_input_step_a.bin', 'ForceInput'],
    ['force_input_step_b_bin', 'tests/force_input_step_b.capnp.txt', 'force_input_step_b.bin', 'ForceInput'],
    ['force_input_step_ev_bin', 'tests/force_input_step_ev.capnp.txt', 'force_input_step_ev.bin', 'ForceInput'],
    ['force_input_step_changed_species_bin', 'tests/force_input_step_changed_species.capnp.txt', 'force_input_step_changed_species.bin', 'ForceInput'],
    ['force_input_step_state_bin', 'tests/force_input_step_state.capnp.txt', 'force_input_step_state.bin', 'ForceInput'],
    ['force_input_h2_eq_bin', 'tests/force_input_h2_eq.capnp.txt', 'force_input_h2_eq.bin', 'ForceInput'],
    ['force_input_h2_ev_bin', 'tests/force_input_h2_ev.capnp.txt', 'force_input_h2_ev.bin', 'ForceInput'],
    ['force_input_h2_bohr_ev_bin', 'tests/force_input_h2_bohr_ev.capnp.txt', 'force_input_h2_bohr_ev.bin', 'ForceInput'],
    ['force_input_h2_stretched_bin', 'tests/force_input_h2_stretched.capnp.txt', 'force_input_h2_stretched.bin', 'ForceInput'],
    ['force_input_h2_invalid_state_bin', 'tests/force_input_h2_invalid_state.capnp.txt', 'force_input_h2_invalid_state.bin', 'ForceInput'],
    ['force_input_h2_box_ang_bin', 'tests/force_input_h2_box_ang.capnp.txt', 'force_input_h2_box_ang.bin', 'ForceInput'],
    ['force_input_h2_box_bohr_bin', 'tests/force_input_h2_box_bohr.capnp.txt', 'force_input_h2_box_bohr.bin', 'ForceInput'],
    ['force_input_si_box_ang_bin', 'tests/force_input_si_box_ang.capnp.txt', 'force_input_si_box_ang.bin', 'ForceInput'],
    ['force_input_si_box_bohr_ev_bin', 'tests/force_input_si_box_bohr_ev.capnp.txt', 'force_input_si_box_bohr_ev.bin', 'ForceInput'],
    ['nwchem_config_options_params_bin', 'tests/nwchem_params_config_options.capnp.txt', 'nwchem_params_config_options.bin', 'NWChemParams'],
    ['nwchem_params_h2_scf_bin', 'tests/nwchem_params_h2_scf.capnp.txt', 'nwchem_params_h2_scf.bin', 'NWChemParams'],
    ['nwchem_params_h2_ccsd_bin', 'tests/nwchem_params_h2_ccsd.capnp.txt', 'nwchem_params_h2_ccsd.bin', 'NWChemParams'],
    ['nwchem_params_h2_mp2_bin', 'tests/nwchem_params_h2_mp2.capnp.txt', 'nwchem_params_h2_mp2.bin', 'NWChemParams'],
    ['nwchem_params_h2_tce_bin', 'tests/nwchem_params_h2_tce.capnp.txt', 'nwchem_params_h2_tce.bin', 'NWChemParams'],
    ['nwchem_params_h2_dft_bin', 'tests/nwchem_params_h2_dft.capnp.txt', 'nwchem_params_h2_dft.bin', 'NWChemParams'],
    ['nwchem_params_h2_rimp2_bin', 'tests/nwchem_params_h2_rimp2.capnp.txt', 'nwchem_params_h2_rimp2.bin', 'NWChemParams'],
    ['nwchem_params_h2_tce_ccsdt_bin', 'tests/nwchem_params_h2_tce_ccsdt.capnp.txt', 'nwchem_params_h2_tce_ccsdt.bin', 'NWChemParams'],
    ['nwchem_params_h2_tddft_bin', 'tests/nwchem_params_h2_tddft.capnp.txt', 'nwchem_params_h2_tddft.bin', 'NWChemParams'],
    ['nwchem_params_h2_mcscf_bin', 'tests/nwchem_params_h2_mcscf.capnp.txt', 'nwchem_params_h2_mcscf.bin', 'NWChemParams'],
    ['nwchem_params_h2_sodft_bin', 'tests/nwchem_params_h2_sodft.capnp.txt', 'nwchem_params_h2_sodft.bin', 'NWChemParams'],
    ['nwchem_params_h2_tce_mrcc_bin', 'tests/nwchem_params_h2_tce_mrcc.capnp.txt', 'nwchem_params_h2_tce_mrcc.bin', 'NWChemParams'],
    ['nwchem_params_h2_direct_mp2_bin', 'tests/nwchem_params_h2_direct_mp2.capnp.txt', 'nwchem_params_h2_direct_mp2.bin', 'NWChemParams'],
    ['nwchem_params_h2_selci_bin', 'tests/nwchem_params_h2_selci.capnp.txt', 'nwchem_params_h2_selci.bin', 'NWChemParams'],
    ['potential_config_common_overlay_bin', 'tests/potential_config_common_overlay.capnp.txt', 'potential_config_common_overlay.bin', 'PotentialConfig'],
    ['potential_config_common_planewave_bin', 'tests/potential_config_common_planewave.capnp.txt', 'potential_config_common_planewave.bin', 'PotentialConfig'],
    ['potential_config_common_reject_bin', 'tests/potential_config_common_reject.capnp.txt', 'potential_config_common_reject.bin', 'PotentialConfig'],
    ['nwchem_params_new_stanzas_bin', 'tests/nwchem_params_new_stanzas.capnp.txt', 'nwchem_params_new_stanzas.bin', 'NWChemParams'],
    ['nwchem_params_all_text_modules_bin', 'tests/nwchem_params_all_text_modules.capnp.txt', 'nwchem_params_all_text_modules.bin', 'NWChemParams'],
  ]
  foreach fixture_spec : nwchem_fixture_specs
    set_variable(
      fixture_spec[0],
      custom_target(
        fixture_spec[0],
        input: fixture_spec[1],
        output: fixture_spec[2],
        command: [
          python,
          meson.current_source_dir() / 'tests/encode_capnp.py',
          capnp,
          meson.current_source_dir() / 'schema/Potentials.capnp',
          fixture_spec[3],
          '@INPUT@',
          '@OUTPUT@',
        ],
      ),
    )
  endforeach

  test(
    'feature-driver',
    executable(
      'nwchemc_feature_driver',
      ['tools/nwchemc_feature_driver.c'] +
      (get_option('with_debug_backtrace') ? ['tools/nwchemc_debug.c'] : []) +
      nwchemc_params_sources + nwchemc_capabilities_sources,
      dependencies: [nwchemc_features_dep, nwchemc_stub_dep] + nwchemc_params_deps,
      include_directories: [inc, include_directories('tools')] + nwchemc_params_includes,
      c_args: common_c_args +
      (get_option('with_debug_backtrace') ? ['-DNWCHEMC_WITH_DEBUG_BACKTRACE=1'] : []),
    ),
    args: ['all', nwchem_parser_params_bin],
    suite: ['cmocka', 'inventory', 'drivers'],
  )
  test(
    'nwchem-root-probe',
    python,
    args: [meson.current_source_dir() / 'tests/test_nwchem_root_probe.py'],
    env: probe_test_env,
  )
  test(
    'nwchem-link-utility-libs',
    python,
    args: [
      meson.current_source_dir() / 'tests/test_nwchem_link_utility_libs.py',
    ],
    env: probe_test_env,
  )
  test(
    'nwchem-cli-command',
    python,
    args: [
      meson.current_source_dir() / 'tests/test_compare_nwchem_cli_command.py',
    ],
    env: probe_test_env,
  )
  test(
    'schema-module-coverage',
    python,
    args: [
      meson.current_source_dir() / 'tests/test_schema_module_coverage.py',
    ],
  )
  cmake_prog = find_program('cmake', required: false)
  meson_prog = find_program('meson', required: false)
  pkg_config_prog = find_program('pkg-config', required: false)
  if cmake_prog.found() and meson_prog.found()
    test(
      'nwchem-build-root-probe',
      python,
      args: [
        meson.current_source_dir() / 'tests/test_build_embed_root_probe.py',
      ],
      env: probe_test_env + [
        'CMAKE=' + cmake_prog.full_path(),
        'MESON=' + meson_prog.full_path(),
      ],
      timeout: 120,
    )
  endif
  test(
    'stub-abi',
    executable(
      'test_stub_abi',
      'tests/test_stub_abi.c',
      dependencies: [nwchemc_stub_dep, cmocka_dep],
      include_directories: inc,
      c_args: common_c_args,
    ),
  )
  test(
    'capabilities-cmocka',
    executable(
      'test_capabilities_cmocka',
      ['tests/cmocka/test_capabilities_cmocka.c'] + nwchemc_params_sources +
      nwchemc_capabilities_sources,
      dependencies: [nwchemc_stub_dep, cmocka_dep] + nwchemc_params_deps,
      include_directories: [inc] + nwchemc_params_includes,
      c_args: common_c_args,
    ),
    suite: ['cmocka', 'abi'],
  )
  test(
    'capnp-parser',
    executable(
      'test_capnp_parser',
      ['tests/test_capnp_parser.c'] + nwchemc_params_sources,
      include_directories: [inc] + nwchemc_params_includes,
      dependencies: nwchemc_params_deps + [cmocka_dep],
      c_args: common_c_args,
    ),
    args: [
      nwchem_parser_params_bin,
      nwchem_pspspin_params_bin,
      nwchem_nwpw_spin_mode_params_bin,
      nwchem_nwpw_allow_translation_params_bin,
      nwchem_nwpw_cutoff_alias_params_bin,
      nwchem_nwpw_mc_steps_params_bin,
      nwchem_nwpw_bo_steps_default_params_bin,
      nwchem_nwpw_bo_time_step_default_params_bin,
      nwchem_nwpw_bo_fake_mass_default_params_bin,
      nwchem_nwpw_scaling_default_params_bin,
      nwchem_nwpw_np_dimensions_default_params_bin,
      nwchem_nwpw_tolerances_default_params_bin,
      nwchem_nwpw_mc_steps_default_params_bin,
      nwchem_brillouin_tetrahedron_params_bin,
      nwchem_brillouin_dos_grid_params_bin,
      nwchem_nwpw_et_params_bin,
      nwchem_nwpw_temperature_params_bin,
      nwchem_nwpw_dos_default_params_bin,
      nwchem_nwpw_mapping_alias_params_bin,
      nwchem_nwpw_mapping_default_params_bin,
      nwchem_nwpw_virtual_alias_params_bin,
      nwchem_nwpw_one_electron_guess_defaults_params_bin,
      nwchem_nwpw_fractional_orbitals_default_params_bin,
      nwchem_nwpw_smear_orbitals_default_params_bin,
      nwchem_nwpw_virtual_orbitals_default_params_bin,
      nwchem_nwpw_translate_vector_default_params_bin,
      nwchem_nwpw_cell_expand_default_params_bin,
      nwchem_brillouin_monkhorst_default_params_bin,
      nwchem_brillouin_dos_grid_default_params_bin,
      nwchem_compact_cells_params_bin,
    ],
  )
  test(
    'embed-config-cmocka',
    executable(
      'test_embed_config_cmocka',
      ['tests/cmocka/test_embed_config_cmocka.c', 'src/nwchemc.c'] + nwchemc_params_sources,
      include_directories: [inc] + nwchemc_params_includes,
      dependencies: nwchemc_params_deps + [cmocka_dep, nwchemc_apply_f_dep, dl_dep],
      c_args: common_c_args + ['-DNWCHEMC_HAS_NWCHEM=1'],
      link_language: 'fortran',
    ),
    args: [meson.current_build_dir()],
    depends: [
      nwchem_direct_dft_params_bin,
      nwchem_params_new_stanzas_bin,
      nwchem_config_options_params_bin,
      nwchem_pspspin_params_bin,
      nwchem_pspspin_many_params_bin,
      nwchem_nwpw_spin_mode_params_bin,
      nwchem_nwpw_allow_translation_params_bin,
      nwchem_nwpw_cutoff_alias_params_bin,
      nwchem_nwpw_mc_steps_params_bin,
      nwchem_nwpw_bo_steps_default_params_bin,
      nwchem_nwpw_bo_time_step_default_params_bin,
      nwchem_nwpw_bo_fake_mass_default_params_bin,
      nwchem_nwpw_scaling_default_params_bin,
      nwchem_nwpw_np_dimensions_default_params_bin,
      nwchem_nwpw_tolerances_default_params_bin,
      nwchem_nwpw_mc_steps_default_params_bin,
      nwchem_brillouin_tetrahedron_params_bin,
      nwchem_brillouin_dos_grid_params_bin,
      nwchem_nwpw_et_params_bin,
      nwchem_nwpw_temperature_params_bin,
      nwchem_nwpw_dos_default_params_bin,
      nwchem_nwpw_mapping_alias_params_bin,
      nwchem_nwpw_mapping_default_params_bin,
      nwchem_nwpw_virtual_alias_params_bin,
      nwchem_nwpw_one_electron_guess_defaults_params_bin,
      nwchem_nwpw_fractional_orbitals_default_params_bin,
      nwchem_nwpw_smear_orbitals_default_params_bin,
      nwchem_nwpw_virtual_orbitals_default_params_bin,
      force_input_step_a_bin,
      force_input_step_b_bin,
      force_input_step_ev_bin,
      force_input_step_changed_species_bin,
      force_input_step_state_bin,
      nwchem_tce_methods_params_bin,
      nwchem_compact_cells_params_bin,
      nwchem_nwpw_translate_vector_default_params_bin,
      nwchem_brillouin_monkhorst_default_params_bin,
      nwchem_brillouin_dos_grid_default_params_bin,
      nwchem_ccsd_energy_params_bin,
      potential_config_common_overlay_bin,
      potential_config_common_planewave_bin,
      potential_config_common_reject_bin,
    ],
    suite: ['cmocka', 'parser'],
  )

  calculator_result_writers_exe = executable(
    'test_calculator_result_writers',
    [
      'tests/test_calculator_result_writers.c',
      'tests/fake_nwchem_embed.c',
      'src/nwchemc.c',
    ] + nwchemc_params_sources,
    include_directories: [inc] + nwchemc_params_includes,
    dependencies: nwchemc_params_deps + [cmocka_dep, nwchemc_apply_f_dep, dl_dep],
    c_args: common_c_args + ['-DNWCHEMC_HAS_NWCHEM=1'],
    link_language: 'fortran',
  )
  test(
    'calculator-result-writers',
    calculator_result_writers_exe,
    args: [nwchem_direct_dft_params_bin, force_input_step_a_bin],
    suite: ['cmocka', 'parser', 'coverage'],
  )

  if host_machine.system() != 'windows'
    # nwchemc as a host opens it, over the stand-in embed layer.
    fake_nwchem_engine = shared_library(
      'fake_nwchem_engine',
      ['tests/fake_nwchem_embed.c', 'src/nwchemc.c'] + nwchemc_params_sources,
      include_directories: [inc] + nwchemc_params_includes,
      dependencies: nwchemc_params_deps + [nwchemc_apply_f_dep, dl_dep],
      c_args: common_c_args + [
        '-DNWCHEMC_HAS_NWCHEM=1',
        '-DNWCHEMC_BUILDING_SHARED=1',
      ],
      gnu_symbol_visibility: 'hidden',
      link_language: 'fortran',
      install: false,
    )
    test(
      'engine-path',
      executable(
        'test_engine_path',
        ['tests/test_engine_path.c'] + nwchemc_params_sources,
        include_directories: [inc] + nwchemc_params_includes,
        dependencies: nwchemc_params_deps + [cmocka_dep, dl_dep],
        c_args: common_c_args,
      ),
      args: [fake_nwchem_engine.full_path(), meson.current_build_dir()],
      depends: fake_nwchem_engine,
      suite: ['cmocka', 'abi', 'coverage'],
    )
  endif

  test(
    'params-render-cmocka',
    executable(
      'test_params_render_cmocka',
      ['tests/cmocka/test_params_render_cmocka.c'] + nwchemc_params_sources,
      include_directories: [inc] + nwchemc_params_includes,
      dependencies: nwchemc_params_deps + [cmocka_dep],
      c_args: common_c_args,
    ),
    args: [
      nwchem_config_options_params_bin,
      nwchem_direct_dft_params_bin,
      nwchem_basis_options_params_bin,
      nwchem_params_new_stanzas_bin,
      nwchem_params_all_text_modules_bin,
    ],
    suite: ['cmocka', 'parser', 'coverage'],
  )
  if has_nwchem
    test_scratch_dir = meson.current_build_dir() / 'nwchem-test-scratch'
    test_permanent_dir = meson.current_build_dir() / 'nwchem-test-permanent'
    nwchem_test_mpi_ranks = get_option('nwchem_test_mpi_ranks')
    nwchem_test_mpi_env = []
    if nwchem_test_mpi_ranks > 1
      nwchem_test_mpirun = find_program('mpirun', required: true)
      nwchem_test_mpi_env += ['OMPI_MCA_prte_create_session_dirs=true']
    endif
    if builds_shared_nwchemc and host_machine.system() != 'windows'
      nwchemc_shared = get_option('default_library') == 'both' ? nwchemc.get_shared_lib() : nwchemc
      nwchem_dlclose_test = executable(
        'test_nwchem_dlclose',
        'tests/test_nwchem_dlclose.c',
        dependencies: dl_dep,
        c_args: common_c_args,
      )
      test(
        'nwchem-dlclose',
        nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_dlclose_test,
        args: nwchem_test_mpi_ranks > 1
          ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_dlclose_test, nwchemc_shared.full_path()]
          : [nwchemc_shared.full_path()],
        depends: nwchemc_shared,
        suite: ['nwchem', 'abi'],
        workdir: meson.current_build_dir(),
        env: nwchem_test_mpi_env,
        is_parallel: false,
        timeout: 120,
      )
    endif
    params_conf = configuration_data()
    params_conf.set('NWCHEM_ROOT', nwchem_root)
    params_conf.set('NWCHEMC_TEST_SCRATCH', test_scratch_dir)
    params_conf.set('NWCHEMC_TEST_PERMANENT', test_permanent_dir)
    nwchem_params_text = configure_file(
      input: 'tests/nwchem_params.capnp.txt.in',
      output: 'nwchem_params.capnp.txt',
      configuration: params_conf,
    )
    nwchem_params_bin = custom_target(
      'nwchem_params_bin',
      input: nwchem_params_text,
      output: 'nwchem_params.bin',
      command: [
        python,
        meson.current_source_dir() / 'tests/encode_capnp.py',
        capnp,
        meson.current_source_dir() / 'schema/Potentials.capnp',
        'NWChemParams',
        '@INPUT@',
        '@OUTPUT@',
      ],
    )


    # Extra SP / multi-reference TCE and classic CCSD(T) params (H2 STO-3G).
    nwchem_params_h2_extra = {}
    foreach _extra : [
      'ccsd_t',
      'tce_ccd',
      'tce_cisd',
      'tce_mbpt2',
      'tce_ccsdt_iter',
      'tce_cc2',
      'tce_cr_ccsdt',
      'tce_lccsd',
      'tce_mbpt4',
      'tce_lambda',
      'tce_lccd',
      'tce_mbpt3',
      'tce_cisdt',
      'tce_ccsdt_bt',
    ]
      nwchem_params_h2_extra += {
        _extra: custom_target(
          'nwchem_params_h2_' + _extra + '_bin',
          input: 'tests/nwchem_params_h2_' + _extra + '.capnp.txt',
          output: 'nwchem_params_h2_' + _extra + '.bin',
          command: [
            python,
            meson.current_source_dir() / 'tests/encode_capnp.py',
            capnp,
            meson.current_source_dir() / 'schema/Potentials.capnp',
            'NWChemParams',
            '@INPUT@',
            '@OUTPUT@',
          ],
        ),
      }
    endforeach
    nwchem_params_h2_ccsd_t_bin = nwchem_params_h2_extra['ccsd_t']
    nwchem_params_h2_tce_ccd_bin = nwchem_params_h2_extra['tce_ccd']
    nwchem_params_h2_tce_cisd_bin = nwchem_params_h2_extra['tce_cisd']
    nwchem_params_h2_tce_mbpt2_bin = nwchem_params_h2_extra['tce_mbpt2']
    nwchem_params_h2_tce_ccsdt_iter_bin = nwchem_params_h2_extra['tce_ccsdt_iter']
    nwchem_params_h2_tce_cc2_bin = nwchem_params_h2_extra['tce_cc2']
    nwchem_params_h2_tce_cr_ccsdt_bin = nwchem_params_h2_extra['tce_cr_ccsdt']
    nwchem_params_h2_tce_lccsd_bin = nwchem_params_h2_extra['tce_lccsd']
    nwchem_params_h2_tce_mbpt4_bin = nwchem_params_h2_extra['tce_mbpt4']
    nwchem_params_h2_tce_lambda_bin = nwchem_params_h2_extra['tce_lambda']
    nwchem_params_h2_tce_lccd_bin = nwchem_params_h2_extra['tce_lccd']
    nwchem_params_h2_tce_mbpt3_bin = nwchem_params_h2_extra['tce_mbpt3']
    nwchem_params_h2_tce_cisdt_bin = nwchem_params_h2_extra['tce_cisdt']
    nwchem_params_h2_tce_ccsdt_bt_bin = nwchem_params_h2_extra['tce_ccsdt_bt']

    nwchem_input_blocks_params_text = configure_file(
      input: 'tests/nwchem_params_input_blocks.capnp.txt.in',
      output: 'nwchem_params_input_blocks.capnp.txt',
      configuration: params_conf,
    )
    nwchem_input_blocks_params_bin = custom_target(
      'nwchem_input_blocks_params_bin',
      input: nwchem_input_blocks_params_text,
      output: 'nwchem_params_input_blocks.bin',
      command: [
        python,
        meson.current_source_dir() / 'tests/encode_capnp.py',
        capnp,
        meson.current_source_dir() / 'schema/Potentials.capnp',
        'NWChemParams',
        '@INPUT@',
        '@OUTPUT@',
      ],
    )
    nwchem_structured_params_text = configure_file(
      input: 'tests/nwchem_params_structured.capnp.txt.in',
      output: 'nwchem_params_structured.capnp.txt',
      configuration: params_conf,
    )
    nwchem_structured_params_bin = custom_target(
      'nwchem_structured_params_bin',
      input: nwchem_structured_params_text,
      output: 'nwchem_params_structured.bin',
      command: [
        python,
        meson.current_source_dir() / 'tests/encode_capnp.py',
        capnp,
        meson.current_source_dir() / 'schema/Potentials.capnp',
        'NWChemParams',
        '@INPUT@',
        '@OUTPUT@',
      ],
    )
    potential_config_structured_text = configure_file(
      input: 'tests/potential_config_structured.capnp.txt.in',
      output: 'potential_config_structured.capnp.txt',
      configuration: params_conf,
    )
    potential_config_structured_bin = custom_target(
      'potential_config_structured_bin',
      input: potential_config_structured_text,
      output: 'potential_config_structured.bin',
      command: [
        python,
        meson.current_source_dir() / 'tests/encode_capnp.py',
        capnp,
        meson.current_source_dir() / 'schema/Potentials.capnp',
        'PotentialConfig',
        '@INPUT@',
        '@OUTPUT@',
      ],
    )
    potential_config_pseudopotential_text = configure_file(
      input: 'tests/potential_config_pseudopotential.capnp.txt.in',
      output: 'potential_config_pseudopotential.capnp.txt',
      configuration: params_conf,
    )
    potential_config_pseudopotential_bin = custom_target(
      'potential_config_pseudopotential_bin',
      input: potential_config_pseudopotential_text,
      output: 'potential_config_pseudopotential.bin',
      command: [
        python,
        meson.current_source_dir() / 'tests/encode_capnp.py',
        capnp,
        meson.current_source_dir() / 'schema/Potentials.capnp',
        'PotentialConfig',
        '@INPUT@',
        '@OUTPUT@',
      ],
    )
    potential_config_pseudopotential_reset_text = configure_file(
      input: 'tests/potential_config_pseudopotential_reset.capnp.txt.in',
      output: 'potential_config_pseudopotential_reset.capnp.txt',
      configuration: params_conf,
    )
    potential_config_pseudopotential_reset_bin = custom_target(
      'potential_config_pseudopotential_reset_bin',
      input: potential_config_pseudopotential_reset_text,
      output: 'potential_config_pseudopotential_reset.bin',
      command: [
        python,
        meson.current_source_dir() / 'tests/encode_capnp.py',
        capnp,
        meson.current_source_dir() / 'schema/Potentials.capnp',
        'PotentialConfig',
        '@INPUT@',
        '@OUTPUT@',
      ],
    )
    nwchem_pseudopotential_params_text = configure_file(
      input: 'tests/nwchem_params_pseudopotential.capnp.txt.in',
      output: 'nwchem_params_pseudopotential.capnp.txt',
      configuration: params_conf,
    )
    nwchem_pseudopotential_params_bin = custom_target(
      'nwchem_pseudopotential_params_bin',
      input: nwchem_pseudopotential_params_text,
      output: 'nwchem_params_pseudopotential.bin',
      command: [
        python,
        meson.current_source_dir() / 'tests/encode_capnp.py',
        capnp,
        meson.current_source_dir() / 'schema/Potentials.capnp',
        'NWChemParams',
        '@INPUT@',
        '@OUTPUT@',
      ],
    )
    nwchem_pseudopotential_reset_params_text = configure_file(
      input: 'tests/nwchem_params_pseudopotential_reset.capnp.txt.in',
      output: 'nwchem_params_pseudopotential_reset.capnp.txt',
      configuration: params_conf,
    )
    nwchem_pseudopotential_reset_params_bin = custom_target(
      'nwchem_pseudopotential_reset_params_bin',
      input: nwchem_pseudopotential_reset_params_text,
      output: 'nwchem_params_pseudopotential_reset.bin',
      command: [
        python,
        meson.current_source_dir() / 'tests/encode_capnp.py',
        capnp,
        meson.current_source_dir() / 'schema/Potentials.capnp',
        'NWChemParams',
        '@INPUT@',
        '@OUTPUT@',
      ],
    )
    potential_config_pspw_stress_text = configure_file(
      input: 'tests/potential_config_pspw_stress.capnp.txt.in',
      output: 'potential_config_pspw_stress.capnp.txt',
      configuration: params_conf,
    )
    potential_config_pspw_stress_bin = custom_target(
      'potential_config_pspw_stress_bin',
      input: potential_config_pspw_stress_text,
      output: 'potential_config_pspw_stress.bin',
      command: [
        python,
        meson.current_source_dir() / 'tests/encode_capnp.py',
        capnp,
        meson.current_source_dir() / 'schema/Potentials.capnp',
        'PotentialConfig',
        '@INPUT@',
        '@OUTPUT@',
      ],
    )
    potential_config_pspw_pseudopotential_forces_text = configure_file(
      input: 'tests/potential_config_pspw_pseudopotential_forces.capnp.txt.in',
      output: 'potential_config_pspw_pseudopotential_forces.capnp.txt',
      configuration: params_conf,
    )
    potential_config_pspw_pseudopotential_forces_bin = custom_target(
      'potential_config_pspw_pseudopotential_forces_bin',
      input: potential_config_pspw_pseudopotential_forces_text,
      output: 'potential_config_pspw_pseudopotential_forces.bin',
      command: [
        python,
        meson.current_source_dir() / 'tests/encode_capnp.py',
        capnp,
        meson.current_source_dir() / 'schema/Potentials.capnp',
        'PotentialConfig',
        '@INPUT@',
        '@OUTPUT@',
      ],
    )
    nwchem_pspw_pseudopotential_forces_params_text = configure_file(
      input: 'tests/nwchem_params_pspw_pseudopotential_forces.capnp.txt.in',
      output: 'nwchem_params_pspw_pseudopotential_forces.capnp.txt',
      configuration: params_conf,
    )
    nwchem_pspw_pseudopotential_forces_params_bin = custom_target(
      'nwchem_pspw_pseudopotential_forces_params_bin',
      input: nwchem_pspw_pseudopotential_forces_params_text,
      output: 'nwchem_params_pspw_pseudopotential_forces.bin',
      command: [
        python,
        meson.current_source_dir() / 'tests/encode_capnp.py',
        capnp,
        meson.current_source_dir() / 'schema/Potentials.capnp',
        'NWChemParams',
        '@INPUT@',
        '@OUTPUT@',
      ],
    )
    potential_config_nwpw_controls_text = configure_file(
      input: 'tests/potential_config_nwpw_controls.capnp.txt.in',
      output: 'potential_config_nwpw_controls.capnp.txt',
      configuration: params_conf,
    )
    potential_config_nwpw_controls_bin = custom_target(
      'potential_config_nwpw_controls_bin',
      input: potential_config_nwpw_controls_text,
      output: 'potential_config_nwpw_controls.bin',
      command: [
        python,
        meson.current_source_dir() / 'tests/encode_capnp.py',
        capnp,
        meson.current_source_dir() / 'schema/Potentials.capnp',
        'PotentialConfig',
        '@INPUT@',
        '@OUTPUT@',
      ],
    )
    nwchem_hessian_params_text = configure_file(
      input: 'tests/nwchem_params_hessian.capnp.txt.in',
      output: 'nwchem_params_hessian.capnp.txt',
      configuration: params_conf,
    )
    nwchem_hessian_params_bin = custom_target(
      'nwchem_hessian_params_bin',
      input: nwchem_hessian_params_text,
      output: 'nwchem_params_hessian.bin',
      command: [
        python,
        meson.current_source_dir() / 'tests/encode_capnp.py',
        capnp,
        meson.current_source_dir() / 'schema/Potentials.capnp',
        'NWChemParams',
        '@INPUT@',
        '@OUTPUT@',
      ],
    )
    potential_config_hessian_text = configure_file(
      input: 'tests/potential_config_hessian.capnp.txt.in',
      output: 'potential_config_hessian.capnp.txt',
      configuration: params_conf,
    )
    potential_config_hessian_bin = custom_target(
      'potential_config_hessian_bin',
      input: potential_config_hessian_text,
      output: 'potential_config_hessian.bin',
      command: [
        python,
        meson.current_source_dir() / 'tests/encode_capnp.py',
        capnp,
        meson.current_source_dir() / 'schema/Potentials.capnp',
        'PotentialConfig',
        '@INPUT@',
        '@OUTPUT@',
      ],
    )
    nwchem_errquit_scf_good_text = configure_file(
      input: 'tests/nwchem_params_errquit_scf_good.capnp.txt.in',
      output: 'nwchem_params_errquit_scf_good.capnp.txt',
      configuration: params_conf,
    )
    nwchem_errquit_scf_good_bin = custom_target(
      'nwchem_errquit_scf_good_bin',
      input: nwchem_errquit_scf_good_text,
      output: 'nwchem_params_errquit_scf_good.bin',
      command: [
        python,
        meson.current_source_dir() / 'tests/encode_capnp.py',
        capnp,
        meson.current_source_dir() / 'schema/Potentials.capnp',
        'NWChemParams',
        '@INPUT@',
        '@OUTPUT@',
      ],
    )
    nwchem_errquit_scf_short_text = configure_file(
      input: 'tests/nwchem_params_errquit_scf_short.capnp.txt.in',
      output: 'nwchem_params_errquit_scf_short.capnp.txt',
      configuration: params_conf,
    )
    nwchem_errquit_scf_short_bin = custom_target(
      'nwchem_errquit_scf_short_bin',
      input: nwchem_errquit_scf_short_text,
      output: 'nwchem_params_errquit_scf_short.bin',
      command: [
        python,
        meson.current_source_dir() / 'tests/encode_capnp.py',
        capnp,
        meson.current_source_dir() / 'schema/Potentials.capnp',
        'NWChemParams',
        '@INPUT@',
        '@OUTPUT@',
      ],
    )
    nwchem_errquit_dft_good_text = configure_file(
      input: 'tests/nwchem_params_errquit_dft_good.capnp.txt.in',
      output: 'nwchem_params_errquit_dft_good.capnp.txt',
      configuration: params_conf,
    )
    nwchem_errquit_dft_good_bin = custom_target(
      'nwchem_errquit_dft_good_bin',
      input: nwchem_errquit_dft_good_text,
      output: 'nwchem_params_errquit_dft_good.bin',
      command: [
        python,
        meson.current_source_dir() / 'tests/encode_capnp.py',
        capnp,
        meson.current_source_dir() / 'schema/Potentials.capnp',
        'NWChemParams',
        '@INPUT@',
        '@OUTPUT@',
      ],
    )
    nwchem_errquit_dft_short_text = configure_file(
      input: 'tests/nwchem_params_errquit_dft_short.capnp.txt.in',
      output: 'nwchem_params_errquit_dft_short.capnp.txt',
      configuration: params_conf,
    )
    nwchem_errquit_dft_short_bin = custom_target(
      'nwchem_errquit_dft_short_bin',
      input: nwchem_errquit_dft_short_text,
      output: 'nwchem_params_errquit_dft_short.bin',
      command: [
        python,
        meson.current_source_dir() / 'tests/encode_capnp.py',
        capnp,
        meson.current_source_dir() / 'schema/Potentials.capnp',
        'NWChemParams',
        '@INPUT@',
        '@OUTPUT@',
      ],
    )
    nwchem_errquit_test = executable(
      'test_nwchem_errquit',
      ['tests/test_nwchem_errquit.c', 'tests/nwchemc_call_errquit.f90'],
      include_directories: inc,
      dependencies: [cmocka_dep, nwchemc_dep],
      c_args: common_c_args + [
        '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
        '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
      ],
      fortran_args: nwchem_legacy_args,
    )
    test(
      'nwchem-errquit',
      nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_errquit_test,
      args: nwchem_test_mpi_ranks > 1
        ? [
          '-np', nwchem_test_mpi_ranks.to_string(), nwchem_errquit_test,
          nwchem_errquit_scf_good_bin, nwchem_errquit_scf_short_bin,
          nwchem_errquit_dft_good_bin, nwchem_errquit_dft_short_bin,
        ]
        : [
          nwchem_errquit_scf_good_bin, nwchem_errquit_scf_short_bin,
          nwchem_errquit_dft_good_bin, nwchem_errquit_dft_short_bin,
        ],
      env: nwchem_test_mpi_env,
      is_parallel: false,
      timeout: 900,
      suite: ['errquit'],
    )
    nwchem_energy_gradient_test = executable(
      'test_nwchem_energy_gradient',
      'tests/test_nwchem_energy_gradient.c',
      include_directories: inc,
      dependencies: [cmocka_dep, nwchemc_dep],
      c_args: common_c_args + [
        '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
        '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
      ],
    )
    test(
      'nwchem-energy-gradient',
      nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_energy_gradient_test,
      args: nwchem_test_mpi_ranks > 1
        ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_energy_gradient_test, nwchem_params_bin]
        : [nwchem_params_bin],
      env: nwchem_test_mpi_env,
      is_parallel: false,
    )
    nwchem_energy_gradient_input_blocks_test = executable(
      'test_nwchem_energy_gradient_input_blocks',
      'tests/test_nwchem_energy_gradient.c',
      include_directories: inc,
      dependencies: [cmocka_dep, nwchemc_dep],
      c_args: common_c_args + [
        '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
        '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
      ],
    )
    test(
      'nwchem-energy-gradient-input-blocks',
      nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_energy_gradient_input_blocks_test,
      args: nwchem_test_mpi_ranks > 1
        ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_energy_gradient_input_blocks_test, nwchem_input_blocks_params_bin]
        : [nwchem_input_blocks_params_bin],
      env: nwchem_test_mpi_env,
      is_parallel: false,
    )
    nwchem_energy_gradient_structured_test = executable(
      'test_nwchem_energy_gradient_structured',
      'tests/test_nwchem_energy_gradient.c',
      include_directories: inc,
      dependencies: [cmocka_dep, nwchemc_dep],
      c_args: common_c_args + [
        '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
        '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
      ],
    )
    test(
      'nwchem-energy-gradient-structured',
      nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_energy_gradient_structured_test,
      args: nwchem_test_mpi_ranks > 1
        ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_energy_gradient_structured_test, nwchem_structured_params_bin]
        : [nwchem_structured_params_bin],
      env: nwchem_test_mpi_env,
      is_parallel: false,
    )
    nwchem_config_parity_test = executable(
      'test_nwchem_config_parity',
      'tests/test_nwchem_config_parity.c',
      include_directories: inc,
      dependencies: [math_dep, cmocka_dep, nwchemc_dep],
      c_args: common_c_args + [
        '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
        '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
      ],
    )
    test(
      'nwchem-config-parity',
      nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_config_parity_test,
      args: nwchem_test_mpi_ranks > 1
        ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_config_parity_test, nwchem_input_blocks_params_bin, potential_config_structured_bin, force_input_h2_eq_bin]
        : [nwchem_input_blocks_params_bin, potential_config_structured_bin, force_input_h2_eq_bin],
      env: nwchem_test_mpi_env,
      is_parallel: false,
    )
    nwchem_iteration_limit_params_text = configure_file(
      input: 'tests/nwchem_params_iteration_limit.capnp.txt.in',
      output: 'nwchem_params_iteration_limit.capnp.txt',
      configuration: params_conf,
    )
    nwchem_iteration_limit_params_bin = custom_target(
      'nwchem_iteration_limit_params_bin',
      input: nwchem_iteration_limit_params_text,
      output: 'nwchem_params_iteration_limit.bin',
      command: [
        python,
        meson.current_source_dir() / 'tests/encode_capnp.py',
        capnp,
        meson.current_source_dir() / 'schema/Potentials.capnp',
        'NWChemParams',
        '@INPUT@',
        '@OUTPUT@',
      ],
    )
    nwchem_start_vectors_test = executable(
      'test_nwchem_start_vectors',
      'tests/test_nwchem_start_vectors.c',
      include_directories: inc,
      dependencies: [math_dep, cmocka_dep, nwchemc_dep],
      c_args: common_c_args + [
        '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
        '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
      ],
    )
    test(
      'nwchem-start-vectors',
      nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_start_vectors_test,
      args: nwchem_test_mpi_ranks > 1
        ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_start_vectors_test, nwchem_input_blocks_params_bin, potential_config_structured_bin, nwchem_structured_params_bin, nwchem_iteration_limit_params_bin]
        : [nwchem_input_blocks_params_bin, potential_config_structured_bin, nwchem_structured_params_bin, nwchem_iteration_limit_params_bin],
      env: nwchem_test_mpi_env,
      is_parallel: false,
    )
    nwchem_rgpot_smoke_test = executable(
      'test_nwchem_rgpot_smoke',
      'tests/test_nwchem_rgpot_smoke.c',
      include_directories: [inc] + nwchemc_params_includes,
      dependencies: [math_dep, cmocka_dep, nwchemc_dep] + nwchemc_params_deps,
      c_args: common_c_args + [
        '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
        '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
      ],
    )
    test(
      'nwchem-rgpot-smoke',
      nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_rgpot_smoke_test,
      args: nwchem_test_mpi_ranks > 1
        ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_rgpot_smoke_test, potential_config_structured_bin, force_input_h2_eq_bin, force_input_h2_ev_bin, force_input_h2_bohr_ev_bin]
        : [potential_config_structured_bin, force_input_h2_eq_bin, force_input_h2_ev_bin, force_input_h2_bohr_ev_bin],
      env: nwchem_test_mpi_env,
      is_parallel: false,
      timeout: 600,
    )
    nwchem_potential_config_pseudopotential_test = executable(
      'test_nwchem_potential_config_pseudopotential',
      [
        'tests/test_nwchem_potential_config_pseudopotential.c',
        'tests/nwchem_configured_pseudopotential_rtdb_probe.F',
        'tests/nwchem_rtdb_probe_get_log.F',
        'tests/nwchem_rtdb_probe_get_int.F',
        'tests/nwchem_rtdb_probe_get_dbl_array.F',
        'tests/nwchem_rtdb_probe_get_int_array.F',
      ],
      include_directories: inc,
      dependencies: [cmocka_dep, nwchemc_dep],
      c_args: common_c_args + [
        '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
        '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
      ],
      fortran_args: nwchem_legacy_args,
    )
    test(
      'nwchem-potential-config-pseudopotential',
      nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_potential_config_pseudopotential_test,
      args: nwchem_test_mpi_ranks > 1
        ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_potential_config_pseudopotential_test, potential_config_pseudopotential_bin, potential_config_pseudopotential_reset_bin, force_input_h2_eq_bin]
        : [potential_config_pseudopotential_bin, potential_config_pseudopotential_reset_bin, force_input_h2_eq_bin],
      env: nwchem_test_mpi_env,
      is_parallel: false,
    )
    nwchem_forceinput_cell_rtdb_test = executable(
      'test_nwchem_forceinput_cell_rtdb',
      [
        'tests/test_nwchem_forceinput_cell_rtdb.c',
        'tests/nwchem_forceinput_cell_rtdb_probe.F',
        'tests/nwchem_rtdb_probe_get_int.F',
        'tests/nwchem_rtdb_probe_get_dbl_array.F',
      ],
      include_directories: [inc] + nwchemc_params_includes,
      dependencies: [cmocka_dep, nwchemc_dep] + nwchemc_params_deps,
      c_args: common_c_args + [
        '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
        '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
      ],
      fortran_args: nwchem_legacy_args,
    )
    test(
      'nwchem-forceinput-cell-rtdb',
      nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_forceinput_cell_rtdb_test,
      args: nwchem_test_mpi_ranks > 1
        ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_forceinput_cell_rtdb_test, force_input_h2_box_ang_bin, force_input_h2_box_bohr_bin, force_input_step_state_bin]
        : [force_input_h2_box_ang_bin, force_input_h2_box_bohr_bin, force_input_step_state_bin],
      env: nwchem_test_mpi_env,
      is_parallel: false,
    )
    if nwchem_has_nwpw
      nwchem_stress_test = executable(
        'test_nwchem_stress',
        'tests/test_nwchem_stress.c',
        include_directories: [inc] + nwchemc_params_includes,
        dependencies: [math_dep, cmocka_dep, nwchemc_dep] + nwchemc_params_deps,
        c_args: common_c_args + [
          '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
          '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
        ],
      )
      test(
        'nwchem-stress',
        nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_stress_test,
        args: nwchem_test_mpi_ranks > 1
          ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_stress_test, potential_config_pspw_stress_bin, force_input_si_box_ang_bin, force_input_si_box_bohr_ev_bin]
          : [potential_config_pspw_stress_bin, force_input_si_box_ang_bin, force_input_si_box_bohr_ev_bin],
        env: nwchem_test_mpi_env,
        is_parallel: false,
      )
      nwchem_pspw_pseudopotential_forces_test = executable(
        'test_nwchem_pspw_pseudopotential_forces',
        'tests/test_nwchem_pspw_pseudopotential_forces.c',
        include_directories: [inc] + nwchemc_params_includes,
        dependencies: [math_dep, cmocka_dep, nwchemc_dep] + nwchemc_params_deps,
        c_args: common_c_args + [
          '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
          '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
        ],
      )
      test(
        'nwchem-pspw-pseudopotential-forces',
        nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_pspw_pseudopotential_forces_test,
        args: nwchem_test_mpi_ranks > 1
          ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_pspw_pseudopotential_forces_test, nwchem_pspw_pseudopotential_forces_params_bin, potential_config_pspw_pseudopotential_forces_bin, force_input_si_box_ang_bin, force_input_si_box_bohr_ev_bin]
          : [nwchem_pspw_pseudopotential_forces_params_bin, potential_config_pspw_pseudopotential_forces_bin, force_input_si_box_ang_bin, force_input_si_box_bohr_ev_bin],
        env: nwchem_test_mpi_env,
        is_parallel: false,
      )
    endif
    nwchem_energy_forces_test = executable(
      'test_nwchem_energy_forces',
      'tests/test_nwchem_energy_forces.c',
      include_directories: inc,
      dependencies: [math_dep, cmocka_dep, nwchemc_dep],
      c_args: common_c_args + [
        '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
        '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
      ],
    )
    foreach forces_case : [
      ['scf', nwchem_params_h2_scf_bin, '-lddscf'],
      ['dft', nwchem_params_h2_dft_bin, '-lnwdft'],
      ['mp2', nwchem_params_h2_mp2_bin, '-lmp2'],
      ['rimp2', nwchem_params_h2_rimp2_bin, '-lrimp2'],
      ['ccsd', nwchem_params_h2_ccsd_bin, '-lccsd'],
      ['tce', nwchem_params_h2_tce_bin, '-ltce'],
      ['tddft', nwchem_params_h2_tddft_bin, '-lnwdft'],
      ['mcscf', nwchem_params_h2_mcscf_bin, '-lmcscf'],
      ['sodft', nwchem_params_h2_sodft_bin, '-lnwdft'],
      ['direct-mp2', nwchem_params_h2_direct_mp2_bin, '-lmp2'],
      ['selci', nwchem_params_h2_selci_bin, '-lselci'],
      ['tce-mrcc', nwchem_params_h2_tce_mrcc_bin, '-ltce'],
      ['tce-cisd', nwchem_params_h2_tce_cisd_bin, '-ltce'],
      ['tce-ccd', nwchem_params_h2_tce_ccd_bin, '-ltce'],
      ['tce-mbpt2', nwchem_params_h2_tce_mbpt2_bin, '-ltce'],
    ]
      if nwchem_module_libs.contains(forces_case[2])
        test(
          'nwchem-energy-forces-' + forces_case[0],
          nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_energy_forces_test,
          args: nwchem_test_mpi_ranks > 1
            ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_energy_forces_test, forces_case[0], forces_case[1]]
            : [forces_case[0], forces_case[1]],
          env: nwchem_test_mpi_env,
          is_parallel: false,
          timeout: 600,
        )
      endif
    endforeach
    # Backward-compatible alias for prior SCF-only target name.
    if nwchem_module_libs.contains('-lddscf')
      test(
        'nwchem-energy-forces',
        nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_energy_forces_test,
        args: nwchem_test_mpi_ranks > 1
          ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_energy_forces_test, 'scf', nwchem_params_h2_scf_bin]
          : ['scf', nwchem_params_h2_scf_bin],
        env: nwchem_test_mpi_env,
        is_parallel: false,
      )
    endif

    nwchem_optimize_freq_test = executable(
      'test_nwchem_optimize_freq',
      'tests/test_nwchem_optimize_freq.c',
      include_directories: inc,
      dependencies: [math_dep, cmocka_dep, nwchemc_dep],
      c_args: common_c_args + [
        '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
        '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
      ],
    )
    foreach optfreq_case : [
      ['optimize', nwchem_params_h2_scf_bin],
      ['frequencies', nwchem_params_h2_scf_bin],
    ]
      test(
        'nwchem-' + optfreq_case[0] + '-scf',
        nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_optimize_freq_test,
        args: nwchem_test_mpi_ranks > 1
          ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_optimize_freq_test, optfreq_case[0], optfreq_case[1]]
          : [optfreq_case[0], optfreq_case[1]],
        env: nwchem_test_mpi_env,
        is_parallel: false,
        timeout: 600,
      )
    endforeach

    nwchem_primary_props_test = executable(
      'test_nwchem_primary_props',
      'tests/test_nwchem_primary_props.c',
      include_directories: inc,
      dependencies: [math_dep, cmocka_dep, nwchemc_dep],
      c_args: common_c_args + [
        '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
        '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
      ],
    )
    foreach props_case : [
      ['dipole', 'scf', nwchem_params_h2_scf_bin],
      ['polarizability', 'scf', nwchem_params_h2_scf_bin],
      ['quadrupole', 'scf', nwchem_params_h2_scf_bin],
      ['hessian', 'scf', nwchem_params_h2_scf_bin],
      ['dipole', 'dft', nwchem_params_h2_dft_bin],
    ]
      test(
        'nwchem-' + props_case[0] + '-' + props_case[1],
        nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_primary_props_test,
        args: nwchem_test_mpi_ranks > 1
          ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_primary_props_test, props_case[0], props_case[2]]
          : [props_case[0], props_case[2]],
        env: nwchem_test_mpi_env,
        is_parallel: false,
        timeout: 600,
      )
    endforeach

    nwchem_postscf_energy_test = executable(
      'test_nwchem_postscf_energy',
      'tests/test_nwchem_postscf_energy.c',
      include_directories: inc,
      dependencies: [math_dep, cmocka_dep, nwchemc_dep],
      c_args: common_c_args + [
        '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
        '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
      ],
    )
    foreach postscf : [
      ['ccsd', nwchem_params_h2_ccsd_bin, '-lccsd'],
      ['mp2', nwchem_params_h2_mp2_bin, '-lmp2'],
      ['tce', nwchem_params_h2_tce_bin, '-ltce'],
      ['dft', nwchem_params_h2_dft_bin, '-lnwdft'],
      ['rimp2', nwchem_params_h2_rimp2_bin, '-lrimp2'],
      ['tce-ccsdt', nwchem_params_h2_tce_ccsdt_bin, '-ltce'],
      ['tce-mrcc', nwchem_params_h2_tce_mrcc_bin, '-ltce'],
      ['tddft', nwchem_params_h2_tddft_bin, '-lnwdft'],
      ['mcscf', nwchem_params_h2_mcscf_bin, '-lmcscf'],
      ['sodft', nwchem_params_h2_sodft_bin, '-lnwdft'],
      ['direct-mp2', nwchem_params_h2_direct_mp2_bin, '-lmp2'],
      ['selci', nwchem_params_h2_selci_bin, '-lselci'],
      ['ccsd-t', nwchem_params_h2_ccsd_t_bin, '-lccsd'],
      ['tce-ccd', nwchem_params_h2_tce_ccd_bin, '-ltce'],
      ['tce-cisd', nwchem_params_h2_tce_cisd_bin, '-ltce'],
      ['tce-mbpt2', nwchem_params_h2_tce_mbpt2_bin, '-ltce'],
      ['tce-ccsdt-iter', nwchem_params_h2_tce_ccsdt_iter_bin, '-ltce'],
      ['tce-cc2', nwchem_params_h2_tce_cc2_bin, '-ltce'],
      ['tce-cr-ccsdt', nwchem_params_h2_tce_cr_ccsdt_bin, '-ltce'],
      ['tce-lccsd', nwchem_params_h2_tce_lccsd_bin, '-ltce'],
      ['tce-mbpt4', nwchem_params_h2_tce_mbpt4_bin, '-ltce'],
      ['tce-lambda', nwchem_params_h2_tce_lambda_bin, '-ltce'],
      ['tce-lccd', nwchem_params_h2_tce_lccd_bin, '-ltce'],
      ['tce-mbpt3', nwchem_params_h2_tce_mbpt3_bin, '-ltce'],
      ['tce-cisdt', nwchem_params_h2_tce_cisdt_bin, '-ltce'],
      ['tce-ccsdt-bt', nwchem_params_h2_tce_ccsdt_bt_bin, '-ltce'],
    ]
      if nwchem_module_libs.contains(postscf[2])
        test(
          'nwchem-postscf-energy-' + postscf[0],
          nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_postscf_energy_test,
          args: nwchem_test_mpi_ranks > 1
            ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_postscf_energy_test, postscf[0], postscf[1]]
            : [postscf[0], postscf[1]],
          env: nwchem_test_mpi_env,
          is_parallel: false,
          timeout: 600,
        )
      endif
    endforeach
    nwchem_multiplicity_test = executable(
      'test_nwchem_multiplicity',
      'tests/test_nwchem_multiplicity.c',
      include_directories: [inc] + nwchemc_params_includes,
      dependencies: [math_dep, cmocka_dep, nwchemc_dep] + nwchemc_params_deps,
      c_args: common_c_args + [
        '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
        '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
      ],
    )
    test(
      'nwchem-multiplicity',
      nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_multiplicity_test,
      args: nwchem_test_mpi_ranks > 1
        ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_multiplicity_test]
        : [],
      env: nwchem_test_mpi_env,
      is_parallel: false,
      timeout: 600,
    )
    nwchem_spin_state_test = executable(
      'test_nwchem_spin_state',
      'tests/test_nwchem_spin_state.c',
      include_directories: [inc] + nwchemc_params_includes,
      dependencies: [math_dep, cmocka_dep, nwchemc_dep] + nwchemc_params_deps,
      c_args: common_c_args + [
        '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
        '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
      ],
    )
    test(
      'nwchem-spin-state',
      nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_spin_state_test,
      args: nwchem_test_mpi_ranks > 1
        ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_spin_state_test]
        : [],
      env: nwchem_test_mpi_env,
      is_parallel: false,
      timeout: 600,
    )
    nwchem_session_result_test = executable(
      'test_nwchem_session_result',
      'tests/test_nwchem_session_result.c',
      include_directories: [inc] + nwchemc_params_includes,
      dependencies: [math_dep, cmocka_dep, nwchemc_dep] + nwchemc_params_deps,
      c_args: common_c_args + [
        '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
        '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
      ],
    )
    test(
      'nwchem-session-result',
      nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_session_result_test,
      args: nwchem_test_mpi_ranks > 1
        ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_session_result_test, nwchem_params_bin, force_input_h2_eq_bin, force_input_h2_stretched_bin, force_input_h2_invalid_state_bin]
        : [nwchem_params_bin, force_input_h2_eq_bin, force_input_h2_stretched_bin, force_input_h2_invalid_state_bin],
      env: nwchem_test_mpi_env,
      is_parallel: false,
      timeout: 600,
    )
    nwchem_changed_molecule_test = executable(
      'test_nwchem_changed_molecule',
      'tests/test_nwchem_changed_molecule.c',
      include_directories: [inc] + nwchemc_params_includes,
      dependencies: [math_dep, cmocka_dep, nwchemc_dep] + nwchemc_params_deps,
      c_args: common_c_args + [
        '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
        '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
      ],
    )
    test(
      'nwchem-changed-molecule',
      nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_changed_molecule_test,
      args: nwchem_test_mpi_ranks > 1
        ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_changed_molecule_test]
        : [],
      env: nwchem_test_mpi_env,
      is_parallel: false,
      timeout: 600,
    )
    nwchem_hessian_test = executable(
      'test_nwchem_hessian',
      'tests/test_nwchem_hessian.c',
      include_directories: [inc] + nwchemc_params_includes,
      dependencies: [math_dep, cmocka_dep, nwchemc_dep] + nwchemc_params_deps,
      c_args: common_c_args + [
        '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
        '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
      ],
    )
    test(
      'nwchem-hessian',
      nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_hessian_test,
      args: nwchem_test_mpi_ranks > 1
        ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_hessian_test, nwchem_hessian_params_bin, potential_config_hessian_bin, force_input_h2_eq_bin, force_input_h2_bohr_ev_bin]
        : [nwchem_hessian_params_bin, potential_config_hessian_bin, force_input_h2_eq_bin, force_input_h2_bohr_ev_bin],
      env: nwchem_test_mpi_env,
      is_parallel: false,
      timeout: 120,
    )
    nwchem_derivatives_test = executable(
      'test_nwchem_derivatives',
      'tests/test_nwchem_derivatives.c',
      include_directories: [inc] + nwchemc_params_includes,
      dependencies: [math_dep, cmocka_dep, nwchemc_dep] + nwchemc_params_deps,
      c_args: common_c_args + [
        '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
        '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
      ],
    )
    test(
      'nwchem-derivatives',
      nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_derivatives_test,
      args: nwchem_test_mpi_ranks > 1
        ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_derivatives_test]
        : [],
      env: nwchem_test_mpi_env,
      is_parallel: false,
      timeout: 600,
    )
    nwchem_functional_test = executable(
      'test_nwchem_functional',
      'tests/test_nwchem_functional.c',
      include_directories: [inc] + nwchemc_params_includes,
      dependencies: [math_dep, cmocka_dep, nwchemc_dep] + nwchemc_params_deps,
      c_args: common_c_args + [
        '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
        '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
      ],
    )
    test(
      'nwchem-functional',
      nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_functional_test,
      args: nwchem_test_mpi_ranks > 1
        ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_functional_test]
        : [],
      env: nwchem_test_mpi_env,
      is_parallel: false,
      timeout: 600,
    )
    nwchem_pseudopotential_rtdb_test = executable(
      'test_nwchem_pseudopotential_rtdb',
      [
        'tests/test_nwchem_pseudopotential_rtdb.c',
        'tests/nwchem_pseudopotential_rtdb_probe.F',
        'tests/nwchem_rtdb_probe_get_log.F',
        'tests/nwchem_rtdb_probe_get_int.F',
        'tests/nwchem_rtdb_probe_get_dbl_array.F',
        'tests/nwchem_rtdb_probe_get_int_array.F',
      ],
      include_directories: inc,
      dependencies: [cmocka_dep],
      link_with: [nwchemc_errquit, nwchemc_legacy],
      link_args: nwchem_link_args + nwchem_duplicate_args,
      c_args: common_c_args,
      fortran_args: nwchem_legacy_args,
    )
    test(
      'nwchem-pseudopotential-rtdb',
      nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_pseudopotential_rtdb_test,
      args: nwchem_test_mpi_ranks > 1
        ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_pseudopotential_rtdb_test]
        : [],
      env: nwchem_test_mpi_env,
      is_parallel: false,
    )
    nwchem_pseudopotential_text_rtdb_test = executable(
      'test_nwchem_pseudopotential_text_rtdb',
      [
        'tests/test_nwchem_pseudopotential_text_rtdb.c',
        'tests/nwchem_pseudopotential_text_rtdb_probe.F',
        'tests/nwchem_rtdb_probe_get_log.F',
        'tests/nwchem_rtdb_probe_get_int.F',
        'tests/nwchem_rtdb_probe_get_dbl_array.F',
        'tests/nwchem_rtdb_probe_get_int_array.F',
      ] + nwchemc_params_sources,
      include_directories: [inc] + nwchemc_params_includes,
      dependencies: [cmocka_dep] + nwchemc_params_deps,
      link_with: [nwchemc_errquit, nwchemc_legacy],
      link_args: nwchem_link_args + nwchem_duplicate_args,
      c_args: common_c_args,
      fortran_args: nwchem_legacy_args,
    )
    if nwchem_has_nwpw
      test(
        'nwchem-pseudopotential-text-rtdb',
        nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_pseudopotential_text_rtdb_test,
        args: nwchem_test_mpi_ranks > 1
          ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_pseudopotential_text_rtdb_test, 'enabled', nwchem_pseudopotential_params_bin]
          : ['enabled', nwchem_pseudopotential_params_bin],
        env: nwchem_test_mpi_env,
        is_parallel: false,
      )
      test(
        'nwchem-pseudopotential-text-reset-rtdb',
        nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_pseudopotential_text_rtdb_test,
        args: nwchem_test_mpi_ranks > 1
          ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_pseudopotential_text_rtdb_test, 'reset', nwchem_pseudopotential_reset_params_bin]
          : ['reset', nwchem_pseudopotential_reset_params_bin],
        env: nwchem_test_mpi_env,
        is_parallel: false,
      )
    endif
    nwchem_nwpw_rtdb_test = executable(
      'test_nwchem_nwpw_rtdb',
      [
        'tests/test_nwchem_nwpw_rtdb.c',
        'tests/nwchem_nwpw_rtdb_probe.F',
        'tests/nwchem_rtdb_probe_get_log.F',
        'tests/nwchem_rtdb_probe_get_int.F',
        'tests/nwchem_rtdb_probe_get_dbl_array.F',
        'tests/nwchem_rtdb_probe_get_int_array.F',
      ],
      include_directories: inc,
      dependencies: [cmocka_dep, nwchemc_dep],
      c_args: common_c_args + [
        '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
        '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
      ],
      fortran_args: nwchem_legacy_args,
    )
    if nwchem_has_nwpw
      test(
        'nwchem-nwpw-rtdb',
        nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_nwpw_rtdb_test,
        args: nwchem_test_mpi_ranks > 1
          ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_nwpw_rtdb_test, 'direct']
          : ['direct'],
        env: nwchem_test_mpi_env,
        is_parallel: false,
      )
      test(
        'nwchem-configured-nwpw-rtdb',
        nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_nwpw_rtdb_test,
        args: nwchem_test_mpi_ranks > 1
          ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_nwpw_rtdb_test, 'configured', potential_config_nwpw_controls_bin]
          : ['configured', potential_config_nwpw_controls_bin],
        env: nwchem_test_mpi_env,
        is_parallel: false,
      )
      test(
        'nwchem-brillouin-dos-zones-rtdb',
        nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_nwpw_rtdb_test,
        args: nwchem_test_mpi_ranks > 1
          ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_nwpw_rtdb_test, 'brillouin-dos-zones', nwchem_brillouin_dos_grid_params_bin]
          : ['brillouin-dos-zones', nwchem_brillouin_dos_grid_params_bin],
        env: nwchem_test_mpi_env,
        is_parallel: false,
      )
    endif
    nwchem_geometry_basis_rtdb_test = executable(
      'test_nwchem_geometry_basis_rtdb',
      [
        'tests/test_nwchem_geometry_basis_rtdb.c',
        'tests/nwchem_geometry_basis_rtdb_probe.F',
      ],
      include_directories: inc,
      dependencies: [cmocka_dep],
      link_with: [nwchemc_errquit, nwchemc_legacy],
      # Embed provides ga_create_JKblocked; allow multiple vs NWChem moints.
      link_args: nwchem_link_args + nwchem_duplicate_args,
      c_args: common_c_args,
      fortran_args: nwchem_legacy_args,
    )
    test(
      'nwchem-geometry-basis-rtdb',
      nwchem_test_mpi_ranks > 1 ? nwchem_test_mpirun : nwchem_geometry_basis_rtdb_test,
      args: nwchem_test_mpi_ranks > 1
        ? ['-np', nwchem_test_mpi_ranks.to_string(), nwchem_geometry_basis_rtdb_test]
        : [],
      env: nwchem_test_mpi_env,
      is_parallel: false,
    )
    if cmake_prog.found()
      installed_consumer_args = [
        meson.current_source_dir() / 'tests/test_installed_cmake_consumer.py',
        '--source-dir',
        meson.current_source_dir(),
        '--build-root',
        meson.current_build_dir() / 'installed-cmake-consumer',
        '--install-prefix',
        meson.current_build_dir() / 'installed-cmake-consumer-prefix',
        '--cmake',
        cmake_prog.full_path(),
        '--cc',
        cc.cmd_array().length() > 1 ? cc.cmd_array()[1] : cc.cmd_array()[0],
        '--nwchem-root',
        nwchem_root,
        '--nwchem-target',
        nwchem_target,
        '--mpi-ranks',
        nwchem_test_mpi_ranks.to_string(),
        '--parallel',
        '4',
      ]
      if nwchem_test_mpi_ranks > 1
        installed_consumer_args += ['--mpirun', nwchem_test_mpirun.full_path()]
      endif
      test(
        'nwchem-installed-cmake-consumer',
        python,
        args: installed_consumer_args,
        env: nwchem_test_mpi_env,
        is_parallel: false,
        timeout: 240,
      )
    endif
    if meson_prog.found() and pkg_config_prog.found()
      installed_pkgconfig_args = [
        meson.current_source_dir() / 'tests/test_installed_pkgconfig_consumer.py',
        '--source-dir',
        meson.current_source_dir(),
        '--build-root',
        meson.current_build_dir() / 'installed-pkgconfig-consumer',
        '--install-prefix',
        meson.current_build_dir() / 'installed-pkgconfig-consumer-prefix',
        '--meson',
        meson_prog.full_path(),
        # Prefer real compiler over sccache launcher so consumer builds work
        # when the launcher binary is missing or misconfigured.
        '--cc',
        cc.cmd_array().length() > 1 ? cc.cmd_array()[1] : cc.cmd_array()[0],
        '--pkg-config',
        pkg_config_prog.full_path(),
        '--nwchem-root',
        nwchem_root,
        '--nwchem-target',
        nwchem_target,
        '--mpi-ranks',
        nwchem_test_mpi_ranks.to_string(),
        '--parallel',
        '4',
      ]
      if nwchem_test_mpi_ranks > 1
        installed_pkgconfig_args += ['--mpirun', nwchem_test_mpirun.full_path()]
      endif
      test(
        'nwchem-installed-pkgconfig-consumer',
        python,
        args: installed_pkgconfig_args,
        env: nwchem_test_mpi_env,
        is_parallel: false,
        timeout: 240,
      )
    endif
    mpirun = find_program('mpirun', required: false)
    if mpirun.found() and nwchem_test_mpi_ranks == 1
      nwchem_mpi_test = executable(
        'test_nwchem_energy_gradient_mpi',
        'tests/test_nwchem_energy_gradient.c',
        include_directories: inc,
        dependencies: [cmocka_dep, nwchemc_dep],
        c_args: common_c_args + [
          '-DNWCHEMC_TEST_SCRATCH_DIR="' + test_scratch_dir + '"',
          '-DNWCHEMC_TEST_PERMANENT_DIR="' + test_permanent_dir + '"',
        ],
      )
      test(
        'nwchem-energy-gradient-mpi',
        mpirun,
        args: ['-np', '2', nwchem_mpi_test, nwchem_params_bin],
        protocol: 'exitcode',
        suite: 'mpi',
        depends: nwchem_params_bin,
        workdir: meson.current_build_dir(),
        env: ['OMPI_MCA_prte_create_session_dirs=true'],
        is_parallel: false,
      )
    endif
    # Strong-scaling timer (dlopen libnwchemc); build whenever MPI C headers exist.
    mpi_c_dep = dependency('mpi', language: 'c', required: false)
    if not mpi_c_dep.found()
      mpi_c_dep = cc.find_library('mpi', required: false)
    endif
    if mpi_c_dep.found()
      nwchemc_mpi_force_timer = executable(
        'nwchemc_mpi_force_timer',
        'tools/nwchemc_mpi_force_timer.c',
        dependencies: [
          mpi_c_dep,
          dl_dep,
          math_dep,
        ],
        install: false,
      )
    endif
  endif
endif
