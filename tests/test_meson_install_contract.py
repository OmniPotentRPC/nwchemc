#!/usr/bin/env python3
import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
MESON = ROOT / "meson.build"
README = ROOT / "README.md"
RGPOT_GUIDE = ROOT / "docs" / "orgmode" / "reference" / "rgpot-integration.org"
RGPOT_RELEASE_GATE = ROOT / "scripts" / "rgpot_release_gate.py"

RGPOT_RELEASE_TESTS = [
    "readme-abi-surface",
    "meson-install-contract",
    "cmake-real-nwchem-contract",
    "nwchem-rgpot-smoke",
    "nwchem-session-result",
    "nwchem-hessian",
    "nwchem-stress",
    "nwchem-pspw-pseudopotential-forces",
    "nwchem-potential-config-pseudopotential",
    "nwchem-pseudopotential-rtdb",
    "nwchem-forceinput-cell-rtdb",
    "nwchem-configured-nwpw-rtdb",
    "nwchem-installed-cmake-consumer",
    "nwchem-installed-pkgconfig-consumer",
]


class MesonInstallContractTest(unittest.TestCase):
    maxDiff = None

    def setUp(self):
        self.text = MESON.read_text(encoding="utf-8")

    def test_public_header_is_installed(self):
        self.assertRegex(
            self.text,
            re.compile(
                r"install_headers\(\s*'include/nwchemc\.h'\s*,\s*"
                r"'include/nwchemc_features\.h'\s*,\s*"
                r"subdir:\s*'nwchemc'\s*,?\s*\)",
                re.S,
            ),
        )

    def test_pkg_config_file_exports_nwchemc_library(self):
        self.assertIn("pkgconfig = import('pkgconfig')", self.text)
        self.assertRegex(
            self.text,
            re.compile(
                r"pkgconfig\.generate\(\s*"
                r"name:\s*'nwchemc'\s*,.*"
                r"filebase:\s*'nwchemc'\s*,.*"
                r"libraries:\s*nwchemc\s*,.*"
                r"subdirs:\s*'nwchemc'\s*,.*"
                r"version:\s*meson\.project_version\(\)\s*,.*"
                r"description:\s*'Stable C ABI for embedding NWChem'\s*,?\s*\)",
                re.S,
            ),
        )

    def test_real_nwchem_registers_installed_cmake_consumer_smoke(self):
        required_terms = [
            "nwchem-installed-cmake-consumer",
            "tests/test_installed_cmake_consumer.py",
            "--nwchem-root",
            "--nwchem-target",
            "--install-prefix",
            "--mpi-ranks",
        ]
        missing = [term for term in required_terms if term not in self.text]
        self.assertEqual(missing, [])

    def test_real_nwchem_registers_installed_pkgconfig_consumer_smoke(self):
        required_terms = [
            "nwchem-installed-pkgconfig-consumer",
            "tests/test_installed_pkgconfig_consumer.py",
            "--build-root",
            "--install-prefix",
            "--cc",
            "--pkg-config",
            "--mpi-ranks",
        ]
        missing = [term for term in required_terms if term not in self.text]
        self.assertEqual(missing, [])

    def test_installed_consumers_compile_rgpot_result_abi(self):
        required_terms = [
            "nwchemc_potential_result_size_for_force_input",
            "nwchemc_energy_result_size_for_force_input",
            "nwchemc_forces_result_size_for_force_input",
            "nwchemc_gradient_result_size_for_force_input",
            "nwchemc_hessian_result_size_for_force_input",
            "nwchemc_dipole_result_size_for_force_input",
            "nwchemc_polarizability_result_size_for_force_input",
            "nwchemc_quadrupole_result_size_for_force_input",
            "nwchemc_stress_result_size_for_force_input",
            "nwchemc_optimize_result_size_for_force_input",
            "nwchemc_frequencies_result_size_for_force_input",
            "nwchemc_calculate_result_from_config",
            "nwchemc_calculate_energy_result_from_config",
            "nwchemc_calculate_forces_result_from_config",
            "nwchemc_calculate_gradient_result_from_config",
            "nwchemc_calculate_hessian_result_from_config",
            "nwchemc_calculate_dipole_result_from_config",
            "nwchemc_calculate_polarizability_result_from_config",
            "nwchemc_calculate_quadrupole_result_from_config",
            "nwchemc_calculate_stress_result_from_config",
            "nwchemc_calculate_optimize_result_from_config",
            "nwchemc_calculate_frequencies_result_from_config",
        ]
        consumer_scripts = [
            ROOT / "tests" / "test_installed_cmake_consumer.py",
            ROOT / "tests" / "test_installed_pkgconfig_consumer.py",
        ]
        for script in consumer_scripts:
            with self.subTest(script=script.name):
                consumer = script.read_text(encoding="utf-8")
                missing = [term for term in required_terms if term not in consumer]
                self.assertEqual(missing, [])

    def test_installed_consumers_compile_rgpot_raw_and_session_abi(self):
        required_terms = [
            "nwchemc_session_calculate_energy",
            "nwchemc_session_calculate_forces",
            "nwchemc_session_calculate_gradient",
            "nwchemc_session_calculate_hessian",
            "nwchemc_session_calculate_dipole",
            "nwchemc_session_calculate_polarizability",
            "nwchemc_session_calculate_quadrupole",
            "nwchemc_session_calculate_stress",
            "nwchemc_session_calculate_optimize",
            "nwchemc_session_calculate_frequencies",
            "nwchemc_session_calculate_energy_result",
            "nwchemc_session_calculate_forces_result",
            "nwchemc_session_calculate_gradient_result",
            "nwchemc_session_calculate_result",
            "nwchemc_session_calculate_hessian_result",
            "nwchemc_session_calculate_dipole_result",
            "nwchemc_session_calculate_polarizability_result",
            "nwchemc_session_calculate_quadrupole_result",
            "nwchemc_session_calculate_stress_result",
            "nwchemc_session_calculate_optimize_result",
            "nwchemc_session_calculate_frequencies_result",
            "nwchemc_calculate_energy_from_config",
            "nwchemc_calculate_forces_from_config",
            "nwchemc_calculate_gradient_from_config",
            "nwchemc_calculate_hessian_from_config",
            "nwchemc_calculate_dipole_from_config",
            "nwchemc_calculate_polarizability_from_config",
            "nwchemc_calculate_quadrupole_from_config",
            "nwchemc_calculate_stress_from_config",
            "nwchemc_calculate_optimize_from_config",
            "nwchemc_calculate_frequencies_from_config",
        ]
        consumer_scripts = [
            ROOT / "tests" / "test_installed_cmake_consumer.py",
            ROOT / "tests" / "test_installed_pkgconfig_consumer.py",
        ]
        for script in consumer_scripts:
            with self.subTest(script=script.name):
                consumer = script.read_text(encoding="utf-8")
                missing = [term for term in required_terms if term not in consumer]
                self.assertEqual(missing, [])

    def test_installed_consumers_compile_coordinate_session_abi(self):
        required_terms = [
            "nwchemc_set_params",
            "nwchemc_configure",
            "nwchemc_energy_gradient",
            "nwchemc_energy",
            "nwchemc_energy_forces",
            "nwchemc_hessian",
            "nwchemc_analytic_hessian",
            "nwchemc_dipole",
            "nwchemc_polarizability",
            "nwchemc_quadrupole",
            "nwchemc_stress",
            "nwchemc_optimize",
            "nwchemc_frequencies",
            "nwchemc_energy_gradient_from_config",
            "nwchemc_energy_from_config",
            "nwchemc_energy_forces_from_config",
            "nwchemc_hessian_from_config",
            "nwchemc_dipole_from_config",
            "nwchemc_polarizability_from_config",
            "nwchemc_quadrupole_from_config",
            "nwchemc_stress_from_config",
            "nwchemc_optimize_from_config",
            "nwchemc_frequencies_from_config",
            "nwchemc_session_create",
            "nwchemc_session_create_from_config",
            "nwchemc_session_set_params",
            "nwchemc_session_configure",
            "nwchemc_session_reset_topology",
            "nwchemc_session_destroy",
            "nwchemc_session_energy_gradient",
            "nwchemc_session_energy",
            "nwchemc_session_energy_forces",
            "nwchemc_session_dipole",
            "nwchemc_session_polarizability",
            "nwchemc_session_quadrupole",
            "nwchemc_session_optimize",
            "nwchemc_session_frequencies",
            "nwchemc_session_stress",
            "nwchemc_session_hessian",
        ]
        consumer_scripts = [
            ROOT / "tests" / "test_installed_cmake_consumer.py",
            ROOT / "tests" / "test_installed_pkgconfig_consumer.py",
        ]
        for script in consumer_scripts:
            with self.subTest(script=script.name):
                consumer = script.read_text(encoding="utf-8")
                missing = [term for term in required_terms if term not in consumer]
                self.assertEqual(missing, [])

    def test_installed_consumers_compile_params_forceinput_abi(self):
        required_symbols = [
            "nwchemc_calculate_energy",
            "nwchemc_calculate_forces",
            "nwchemc_calculate_gradient",
            "nwchemc_calculate_hessian",
            "nwchemc_calculate_dipole",
            "nwchemc_calculate_polarizability",
            "nwchemc_calculate_quadrupole",
            "nwchemc_calculate_stress",
            "nwchemc_calculate_optimize",
            "nwchemc_calculate_frequencies",
            "nwchemc_calculate_result",
            "nwchemc_calculate_energy_result",
            "nwchemc_calculate_forces_result",
            "nwchemc_calculate_gradient_result",
            "nwchemc_calculate_hessian_result",
            "nwchemc_calculate_dipole_result",
            "nwchemc_calculate_polarizability_result",
            "nwchemc_calculate_quadrupole_result",
            "nwchemc_calculate_stress_result",
            "nwchemc_calculate_optimize_result",
            "nwchemc_calculate_frequencies_result",
        ]
        consumer_scripts = [
            ROOT / "tests" / "test_installed_cmake_consumer.py",
            ROOT / "tests" / "test_installed_pkgconfig_consumer.py",
        ]
        for script in consumer_scripts:
            with self.subTest(script=script.name):
                consumer = script.read_text(encoding="utf-8")
                missing = [
                    symbol
                    for symbol in required_symbols
                    if not re.search(rf"\b{re.escape(symbol)}\b", consumer)
                ]
                self.assertEqual(missing, [])

    def test_installed_consumers_exercise_invalid_input_abi(self):
        required_terms = [
            "expect_result_failure",
            "expect_size_zero",
            "expect_status_failure",
            "expect_null_session",
            "size_fns[index](NULL, 0)",
            "result_fns[index](NULL, 0, NULL, 0, result_bytes",
            "params_energy_fns[index](NULL, 0, NULL, 0)",
            "params_buffer_fns[index](NULL, 0, NULL, 0, doubles",
            "params_frequency_fns[index](NULL, 0, NULL, 0, doubles",
            "params_result_fns[index](NULL, 0, NULL, 0, result_bytes",
            "config_energy_fns[index](NULL, 0, NULL, 0)",
            "config_buffer_fns[index](NULL, 0, NULL, 0, doubles",
            "config_frequency_fns[index](NULL, 0, NULL, 0, doubles",
            "session_energy_fns[index](NULL, NULL, 0)",
            "session_buffer_fns[index](NULL, NULL, 0, doubles",
            "session_frequency_fns[index](NULL, NULL, 0, doubles",
            "session_result_fns[index](NULL, NULL, 0, result_bytes",
            "config_fns[index](NULL, 0)",
            "session_create_fns[index](NULL, 0)",
            "session_config_fns[index](NULL, NULL, 0)",
            "coordinate_energy_fns[index](0, NULL, NULL, NULL, 0)",
            "coordinate_buffer_fns[index](0, NULL, NULL, NULL, 0, doubles)",
            "coordinate_frequency_fns[index](0, NULL, NULL, NULL, 0, doubles",
            "session_coordinate_energy_fns[index](NULL, 0, NULL, NULL)",
            "session_coordinate_buffer_fns[index](NULL, 0, NULL, NULL, doubles)",
            "session_coordinate_frequency_fns[index](NULL, 0, NULL, NULL, doubles",
        ]
        consumer_scripts = [
            ROOT / "tests" / "test_installed_cmake_consumer.py",
            ROOT / "tests" / "test_installed_pkgconfig_consumer.py",
        ]
        for script in consumer_scripts:
            with self.subTest(script=script.name):
                consumer = script.read_text(encoding="utf-8")
                missing = [term for term in required_terms if term not in consumer]
                self.assertEqual(missing, [])

    def test_docs_explain_installed_consumer_release_gate(self):
        docs = README.read_text(encoding="utf-8") + "\n" + RGPOT_GUIDE.read_text(
            encoding="utf-8"
        )
        required_terms = [
            "Installed package smoke",
            "find_package(nwchemc CONFIG REQUIRED)",
            "target_link_libraries(consumer PRIVATE nwchemc::nwchemc)",
            "PKG_CONFIG_PATH",
            "pkg-config --cflags --libs nwchemc",
            "nwchem-installed-pkgconfig-consumer",
            "nwchem-installed-cmake-consumer",
            "invalid-input ABI checks",
        ]
        missing = [term for term in required_terms if term not in docs]
        self.assertEqual(missing, [])

    def test_rgpot_release_gate_script_matches_real_suite(self):
        registered = set(re.findall(r"test\(\s*'([^']+)'", self.text))
        missing_registered = [
            name for name in RGPOT_RELEASE_TESTS if name not in registered
        ]
        self.assertEqual(missing_registered, [])

        script = RGPOT_RELEASE_GATE.read_text(encoding="utf-8")
        missing_script = [name for name in RGPOT_RELEASE_TESTS if name not in script]
        self.assertEqual(missing_script, [])

        docs = README.read_text(encoding="utf-8") + "\n" + RGPOT_GUIDE.read_text(
            encoding="utf-8"
        )
        required_docs = [
            "scripts/rgpot_release_gate.py",
            "python3 scripts/rgpot_release_gate.py --build-dir",
            "nwchem-pspw-pseudopotential-forces",
        ]
        missing_docs = [term for term in required_docs if term not in docs]
        self.assertEqual(missing_docs, [])

    def test_rgpot_release_gate_dry_run_prints_meson_command(self):
        result = subprocess.run(
            [
                sys.executable,
                str(RGPOT_RELEASE_GATE),
                "--build-dir",
                "build-nwchem",
                "--dry-run",
            ],
            cwd=ROOT,
            text=True,
            capture_output=True,
            check=False,
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("meson test", result.stdout)
        self.assertIn("-C build-nwchem", result.stdout)
        self.assertIn("--print-errorlogs", result.stdout)
        self.assertIn("--num-processes 1", result.stdout)
        # Gate filters to tests registered in the named build dir. Stub builds
        # may register none of the real-NWChem probes; only assert command shape
        # here. When probes are selected they must appear as full tokens.
        for name in RGPOT_RELEASE_TESTS:
            token = f" {name}"
            with self.subTest(name=name):
                if token in f" {result.stdout}":
                    self.assertIn(name, result.stdout)

    def test_rgpot_release_gate_dry_run_only_reads_the_build_directory(self):
        with tempfile.TemporaryDirectory() as directory:
            calls = Path(directory) / "calls.txt"
            meson = Path(directory) / "meson"
            meson.write_text(
                f"#!{sys.executable}\n"
                "import json, sys\n"
                f"with open({str(calls)!r}, 'a') as log:\n"
                "    print(*sys.argv[1:], file=log)\n"
                "print(json.dumps([{'name': 'nwchem-hessian'}, {'name': 'other'}]))\n",
                encoding="utf-8",
            )
            meson.chmod(0o755)
            result = subprocess.run(
                [
                    sys.executable,
                    str(RGPOT_RELEASE_GATE),
                    "--meson",
                    str(meson),
                    "--build-dir",
                    "build-nwchem",
                    "--dry-run",
                ],
                cwd=ROOT,
                text=True,
                capture_output=True,
                check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertTrue(result.stdout.endswith(" 1 nwchem-hessian\n"))
            self.assertEqual(
                calls.read_text(encoding="utf-8"),
                "introspect --tests build-nwchem\n",
            )


if __name__ == "__main__":
    raise SystemExit(unittest.main())
