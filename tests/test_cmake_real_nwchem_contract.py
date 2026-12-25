#!/usr/bin/env python3
import re
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
CMAKE = ROOT / "CMakeLists.txt"


CMOCKA_FIXTURES = [
    ("nwchem_direct_dft_params_bin", "NWCHEMC_DIRECT_DFT_PARAMS_BIN"),
    ("nwchem_config_options_params_bin", "NWCHEMC_CONFIG_OPTIONS_PARAMS_BIN"),
    ("nwchem_pspspin_params_bin", "NWCHEMC_PSPSPIN_PARAMS_BIN"),
    ("nwchem_pspspin_many_params_bin", "NWCHEMC_PSPSPIN_MANY_PARAMS_BIN"),
    ("nwchem_nwpw_spin_mode_params_bin", "NWCHEMC_NWPW_SPIN_MODE_PARAMS_BIN"),
    (
        "nwchem_nwpw_allow_translation_params_bin",
        "NWCHEMC_NWPW_ALLOW_TRANSLATION_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_cutoff_alias_params_bin",
        "NWCHEMC_NWPW_CUTOFF_ALIAS_PARAMS_BIN",
    ),
    ("nwchem_nwpw_mc_steps_params_bin", "NWCHEMC_NWPW_MC_STEPS_PARAMS_BIN"),
    (
        "nwchem_nwpw_bo_steps_default_params_bin",
        "NWCHEMC_NWPW_BO_STEPS_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_bo_time_step_default_params_bin",
        "NWCHEMC_NWPW_BO_TIME_STEP_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_bo_fake_mass_default_params_bin",
        "NWCHEMC_NWPW_BO_FAKE_MASS_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_scaling_default_params_bin",
        "NWCHEMC_NWPW_SCALING_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_np_dimensions_default_params_bin",
        "NWCHEMC_NWPW_NP_DIMENSIONS_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_tolerances_default_params_bin",
        "NWCHEMC_NWPW_TOLERANCES_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_mc_steps_default_params_bin",
        "NWCHEMC_NWPW_MC_STEPS_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_brillouin_tetrahedron_params_bin",
        "NWCHEMC_BRILLOUIN_TETRAHEDRON_PARAMS_BIN",
    ),
    (
        "nwchem_brillouin_dos_grid_params_bin",
        "NWCHEMC_BRILLOUIN_DOS_GRID_PARAMS_BIN",
    ),
    ("nwchem_nwpw_et_params_bin", "NWCHEMC_NWPW_ET_PARAMS_BIN"),
    (
        "nwchem_nwpw_temperature_params_bin",
        "NWCHEMC_NWPW_TEMPERATURE_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_dos_default_params_bin",
        "NWCHEMC_NWPW_DOS_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_mapping_alias_params_bin",
        "NWCHEMC_NWPW_MAPPING_ALIAS_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_mapping_default_params_bin",
        "NWCHEMC_NWPW_MAPPING_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_virtual_alias_params_bin",
        "NWCHEMC_NWPW_VIRTUAL_ALIAS_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_one_electron_guess_defaults_params_bin",
        "NWCHEMC_NWPW_ONE_ELECTRON_GUESS_DEFAULTS_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_fractional_orbitals_default_params_bin",
        "NWCHEMC_NWPW_FRACTIONAL_ORBITALS_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_smear_orbitals_default_params_bin",
        "NWCHEMC_NWPW_SMEAR_ORBITALS_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_virtual_orbitals_default_params_bin",
        "NWCHEMC_NWPW_VIRTUAL_ORBITALS_DEFAULT_PARAMS_BIN",
    ),
    ("force_input_step_a_bin", "NWCHEMC_FORCE_INPUT_STEP_A_BIN"),
    ("force_input_step_b_bin", "NWCHEMC_FORCE_INPUT_STEP_B_BIN"),
    ("force_input_step_ev_bin", "NWCHEMC_FORCE_INPUT_STEP_EV_BIN"),
    (
        "force_input_step_changed_species_bin",
        "NWCHEMC_FORCE_INPUT_STEP_CHANGED_SPECIES_BIN",
    ),
    ("force_input_step_state_bin", "NWCHEMC_FORCE_INPUT_STEP_STATE_BIN"),
    ("nwchem_tce_methods_params_bin", "NWCHEMC_TCE_METHODS_PARAMS_BIN"),
    ("nwchem_compact_cells_params_bin", "NWCHEMC_COMPACT_CELLS_PARAMS_BIN"),
    (
        "nwchem_nwpw_translate_vector_default_params_bin",
        "NWCHEMC_NWPW_TRANSLATE_VECTOR_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_brillouin_monkhorst_default_params_bin",
        "NWCHEMC_BRILLOUIN_MONKHORST_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_brillouin_dos_grid_default_params_bin",
        "NWCHEMC_BRILLOUIN_DOS_GRID_DEFAULT_PARAMS_BIN",
    ),
]

CAPNP_PARSER_FIXTURES = [
    ("nwchem_parser_params_bin", "NWCHEMC_PARSER_PARAMS_BIN"),
    ("nwchem_pspspin_params_bin", "NWCHEMC_PSPSPIN_PARAMS_BIN"),
    ("nwchem_nwpw_spin_mode_params_bin", "NWCHEMC_NWPW_SPIN_MODE_PARAMS_BIN"),
    (
        "nwchem_nwpw_allow_translation_params_bin",
        "NWCHEMC_NWPW_ALLOW_TRANSLATION_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_cutoff_alias_params_bin",
        "NWCHEMC_NWPW_CUTOFF_ALIAS_PARAMS_BIN",
    ),
    ("nwchem_nwpw_mc_steps_params_bin", "NWCHEMC_NWPW_MC_STEPS_PARAMS_BIN"),
    (
        "nwchem_nwpw_bo_steps_default_params_bin",
        "NWCHEMC_NWPW_BO_STEPS_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_bo_time_step_default_params_bin",
        "NWCHEMC_NWPW_BO_TIME_STEP_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_bo_fake_mass_default_params_bin",
        "NWCHEMC_NWPW_BO_FAKE_MASS_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_scaling_default_params_bin",
        "NWCHEMC_NWPW_SCALING_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_np_dimensions_default_params_bin",
        "NWCHEMC_NWPW_NP_DIMENSIONS_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_tolerances_default_params_bin",
        "NWCHEMC_NWPW_TOLERANCES_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_mc_steps_default_params_bin",
        "NWCHEMC_NWPW_MC_STEPS_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_brillouin_tetrahedron_params_bin",
        "NWCHEMC_BRILLOUIN_TETRAHEDRON_PARAMS_BIN",
    ),
    (
        "nwchem_brillouin_dos_grid_params_bin",
        "NWCHEMC_BRILLOUIN_DOS_GRID_PARAMS_BIN",
    ),
    ("nwchem_nwpw_et_params_bin", "NWCHEMC_NWPW_ET_PARAMS_BIN"),
    (
        "nwchem_nwpw_temperature_params_bin",
        "NWCHEMC_NWPW_TEMPERATURE_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_dos_default_params_bin",
        "NWCHEMC_NWPW_DOS_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_mapping_alias_params_bin",
        "NWCHEMC_NWPW_MAPPING_ALIAS_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_mapping_default_params_bin",
        "NWCHEMC_NWPW_MAPPING_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_virtual_alias_params_bin",
        "NWCHEMC_NWPW_VIRTUAL_ALIAS_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_one_electron_guess_defaults_params_bin",
        "NWCHEMC_NWPW_ONE_ELECTRON_GUESS_DEFAULTS_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_fractional_orbitals_default_params_bin",
        "NWCHEMC_NWPW_FRACTIONAL_ORBITALS_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_smear_orbitals_default_params_bin",
        "NWCHEMC_NWPW_SMEAR_ORBITALS_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_virtual_orbitals_default_params_bin",
        "NWCHEMC_NWPW_VIRTUAL_ORBITALS_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_translate_vector_default_params_bin",
        "NWCHEMC_NWPW_TRANSLATE_VECTOR_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_nwpw_cell_expand_default_params_bin",
        "NWCHEMC_NWPW_CELL_EXPAND_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_brillouin_monkhorst_default_params_bin",
        "NWCHEMC_BRILLOUIN_MONKHORST_DEFAULT_PARAMS_BIN",
    ),
    (
        "nwchem_brillouin_dos_grid_default_params_bin",
        "NWCHEMC_BRILLOUIN_DOS_GRID_DEFAULT_PARAMS_BIN",
    ),
    ("nwchem_compact_cells_params_bin", "NWCHEMC_COMPACT_CELLS_PARAMS_BIN"),
]


class CMakeRealNWChemContractTest(unittest.TestCase):
    maxDiff = None

    def setUp(self):
        self.text = CMAKE.read_text(encoding="utf-8")

    def _block(self, start_pattern):
        match = re.search(start_pattern, self.text, re.S)
        self.assertIsNotNone(match, start_pattern)
        start = match.start()
        tail = self.text[start:]
        end = re.search(r"\n  \)", tail)
        self.assertIsNotNone(end, start_pattern)
        return tail[: end.end()]

    def assert_contains_all(self, haystack, needles):
        missing = [needle for needle in needles if needle not in haystack]
        self.assertEqual(missing, [])

    def test_embed_config_cmocka_receives_fixture_dir_and_dependencies(self):
        dependencies = self._block(r"add_dependencies\(\s*test_embed_config_cmocka\b")
        command = self._block(r"add_test\(\s*NAME\s+embed-config-cmocka\b")

        self.assert_contains_all(
            dependencies, [target for target, _variable in CMOCKA_FIXTURES]
        )
        # The harness takes one fixture-directory argument and resolves
        # filenames itself; fixture generation is tracked via dependencies.
        self.assertIn("${CMAKE_CURRENT_BINARY_DIR}", command)

    def test_capnp_parser_receives_all_parser_fixture_arguments(self):
        dependencies = self._block(r"add_dependencies\(\s*test_capnp_parser\b")
        command = self._block(r"add_test\(\s*NAME\s+capnp-parser\b")

        self.assert_contains_all(
            dependencies, [target for target, _variable in CAPNP_PARSER_FIXTURES]
        )
        self.assert_contains_all(
            command, [variable for _target, variable in CAPNP_PARSER_FIXTURES]
        )

    def test_generates_rgpot_potential_config_and_cell_fixtures(self):
        self.assert_contains_all(
            self.text,
            [
                "potential_config_structured.capnp.txt.in",
                "potential_config_pseudopotential.capnp.txt.in",
                "PotentialConfig",
                "force_input_h2_box_ang.capnp.txt",
                "force_input_h2_box_bohr.capnp.txt",
            ],
        )

    def test_registers_mesons_real_nwchem_rgpot_and_rtdb_probes(self):
        self.assert_contains_all(
            self.text,
            [
                "nwchem-changed-molecule",
                "tests/test_nwchem_changed_molecule.c",
                "nwchem-config-parity",
                "tests/test_nwchem_config_parity.c",
                "nwchem-start-vectors",
                "tests/test_nwchem_start_vectors.c",
                "nwchem-multiplicity",
                "tests/test_nwchem_multiplicity.c",
                "nwchem-spin-state",
                "tests/test_nwchem_spin_state.c",
                "nwchem-rgpot-smoke",
                "tests/test_nwchem_rgpot_smoke.c",
                "nwchem-derivatives",
                "tests/test_nwchem_derivatives.c",
                "nwchem-functional",
                "tests/test_nwchem_functional.c",
                "force_input_h2_ev.capnp.txt",
                "force_input_h2_bohr_ev.capnp.txt",
                "nwchem-hessian",
                "tests/test_nwchem_hessian.c",
                "potential_config_hessian.capnp.txt.in",
                "nwchem-potential-config-pseudopotential",
                "tests/test_nwchem_potential_config_pseudopotential.c",
                "tests/nwchem_configured_pseudopotential_rtdb_probe.F",
                "nwchem-forceinput-cell-rtdb",
                "tests/test_nwchem_forceinput_cell_rtdb.c",
                "tests/nwchem_forceinput_cell_rtdb_probe.F",
                "tests/nwchem_rtdb_probe_get_int.F",
                "tests/nwchem_rtdb_probe_get_dbl_array.F",
                "force_input_step_state.capnp.txt",
                "nwchem-pseudopotential-rtdb",
                "tests/test_nwchem_pseudopotential_rtdb.c",
                "tests/nwchem_pseudopotential_rtdb_probe.F",
                "nwchem-nwpw-rtdb",
                "nwchem-configured-nwpw-rtdb",
                "tests/test_nwchem_nwpw_rtdb.c",
                "tests/nwchem_nwpw_rtdb_probe.F",
                "potential_config_nwpw_controls.capnp.txt.in",
                "nwchem-stress",
                "tests/test_nwchem_stress.c",
                "potential_config_pspw_stress.capnp.txt.in",
                "force_input_si_box_ang.capnp.txt",
                "force_input_si_box_bohr_ev.capnp.txt",
                "nwchem-pspw-pseudopotential-forces",
                "tests/test_nwchem_pspw_pseudopotential_forces.c",
                "nwchem_params_pspw_pseudopotential_forces.capnp.txt.in",
                "potential_config_pspw_pseudopotential_forces.capnp.txt.in",
            ],
        )

    def test_cmake_hessian_real_target_receives_all_fixture_arguments(self):
        dependencies = re.search(
            r"add_dependencies\(\s*nwchem-hessian(?P<body>.*?)\n    \)",
            self.text,
            re.S,
        )
        self.assertIsNotNone(dependencies)
        self.assert_contains_all(
            dependencies.group("body"),
            [
                "nwchem_params_hessian_bin",
                "potential_config_hessian_bin",
                "force_input_h2_eq_bin",
                "force_input_h2_bohr_ev_bin",
            ],
        )

        command = re.search(
            r"nwchemc_add_real_nwchem_test\(\s*nwchem-hessian\s+nwchem-hessian"
            r"(?P<body>.*?)\n    \)",
            self.text,
            re.S,
        )
        self.assertIsNotNone(command)
        self.assert_contains_all(
            command.group("body"),
            [
                "nwchem_params_hessian_BIN",
                "potential_config_hessian_BIN",
                "NWCHEMC_FORCE_INPUT_H2_EQ_BIN",
                "NWCHEMC_FORCE_INPUT_H2_BOHR_EV_BIN",
            ],
        )

    def test_cmake_pspw_pseudopotential_forces_receives_unit_fixture(self):
        dependencies = re.search(
            r"add_dependencies\(\s*nwchem-pspw-pseudopotential-forces"
            r"(?P<body>.*?)\n    \)",
            self.text,
            re.S,
        )
        self.assertIsNotNone(dependencies)
        self.assert_contains_all(
            dependencies.group("body"),
            [
                "nwchem_params_pspw_pseudopotential_forces_bin",
                "potential_config_pspw_pseudopotential_forces_bin",
                "force_input_si_box_ang_bin",
                "force_input_si_box_bohr_ev_bin",
            ],
        )

        command = re.search(
            r"nwchemc_add_real_nwchem_test\(\s*"
            r"nwchem-pspw-pseudopotential-forces\s+"
            r"nwchem-pspw-pseudopotential-forces(?P<body>.*?)\n    \)",
            self.text,
            re.S,
        )
        self.assertIsNotNone(command)
        self.assert_contains_all(
            command.group("body"),
            [
                "nwchem_params_pspw_pseudopotential_forces_BIN",
                "potential_config_pspw_pseudopotential_forces_BIN",
                "NWCHEMC_FORCE_INPUT_SI_BOX_ANG_BIN",
                "NWCHEMC_FORCE_INPUT_SI_BOX_BOHR_EV_BIN",
            ],
        )

    def test_static_install_export_includes_internal_link_closure(self):
        install_match = re.search(
            r"install\(\s*TARGETS\s+(?P<targets>.*?)\s+EXPORT\s+nwchemcTargets",
            self.text,
            re.S,
        )
        self.assertIsNotNone(install_match)
        self.assert_contains_all(
            install_match.group("targets"),
            [
                "nwchemc",
                "nwchemc_legacy",
                "nwchemc_params",
                "capnp_c_runtime",
            ],
        )

    def test_whole_archive_items_name_their_targets_for_the_export(self):
        # install(EXPORT) puts the namespace on $<TARGET_NAME:...> only. A bare
        # target name inside LINK_LIBRARY is exported as it is, and a consumer
        # of the installed package then links -lnwchemc_legacy.
        items = re.findall(
            r"\$<LINK_LIBRARY:WHOLE_ARCHIVE,([^\s\"]+)>", self.text
        )
        self.assertTrue(items)
        for item in items:
            self.assertRegex(item, r"^\$<TARGET_NAME:\w+>$")


if __name__ == "__main__":
    raise SystemExit(unittest.main())
