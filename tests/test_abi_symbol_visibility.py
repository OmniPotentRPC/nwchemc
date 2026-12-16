#!/usr/bin/env python3
"""Verify ELF symbol visibility and version-script enforcement for libnwchemc."""
import re
import shutil
import subprocess
import sys
import unittest
from pathlib import Path

from test_readme_abi_surface import declared_abi_names


ROOT = Path(__file__).resolve().parents[1]
HEADER = ROOT / "include" / "nwchemc.h"
MESON = ROOT / "meson.build"
CMAKE = ROOT / "CMakeLists.txt"
VERSION_SCRIPT = ROOT / "src" / "libnwchemc.map"

RUNTIME_ALLOWED = {
    "_fini",
    "_init",
    "__bss_start",
    "_edata",
    "_end",
    "NWCHEMC_1",
}


class AbiSymbolVisibilityTest(unittest.TestCase):
    maxDiff = None

    def test_build_files_wire_visibility_and_version_script(self):
        meson_text = MESON.read_text(encoding="utf-8")
        self.assertIn("gnu_symbol_visibility: 'hidden'", meson_text)
        self.assertIn("src/libnwchemc.map", meson_text)
        self.assertIn("-Wl,--version-script=", meson_text)
        self.assertIn("if not builds_shared_nwchemc", meson_text)

        cmake_text = CMAKE.read_text(encoding="utf-8")
        self.assertIn("C_VISIBILITY_PRESET hidden", cmake_text)
        self.assertIn("Fortran_VISIBILITY_PRESET hidden", cmake_text)
        self.assertIn("src/libnwchemc.map", cmake_text)
        self.assertIn("LINKER:--version-script=", cmake_text)

    def test_shared_library_exports_only_public_abi(self):
        if len(sys.argv) < 2:
            self.skipTest("shared library path not supplied")
        so_path = Path(sys.argv[1])
        self.assertTrue(so_path.exists(), f"missing shared library: {so_path}")
        nm = shutil.which("nm")
        if not nm:
            self.skipTest("nm not available on PATH")

        proc = subprocess.run(
            [nm, "-D", "--defined-only", "-P", str(so_path)],
            capture_output=True,
            text=True,
            check=True,
        )
        exported = set()
        for line in proc.stdout.splitlines():
            parts = line.split()
            if len(parts) < 2:
                continue
            sym = parts[0].split("@", 1)[0]
            if sym in RUNTIME_ALLOWED:
                continue
            exported.add(sym)

        expected = set(declared_abi_names(HEADER.read_text(encoding="utf-8")))
        leaked = sorted(exported - expected)
        missing = sorted(expected - exported)
        self.assertEqual(leaked, [], f"unexpected exported symbols: {leaked}")
        self.assertEqual(missing, [], f"missing public ABI symbols: {missing}")


if __name__ == "__main__":
    # Preserve optional positional shared-library path for unittest.
    so_arg = sys.argv[1:]
    suite = unittest.defaultTestLoader.loadTestsFromTestCase(AbiSymbolVisibilityTest)
    sys.argv = [sys.argv[0]] + so_arg
    result = unittest.TextTestRunner(verbosity=2).run(suite)
    raise SystemExit(0 if result.wasSuccessful() else 1)
