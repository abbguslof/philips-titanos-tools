#!/usr/bin/env python3
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
SOURCE = REPO_ROOT / "tools" / "evp_hook.c"


@unittest.skipUnless(shutil.which("gcc"), "gcc not installed")
class TestEvpHook(unittest.TestCase):
    def test_compiles_cleanly(self):
        with tempfile.TemporaryDirectory() as tmp:
            lib = Path(tmp) / "evp_hook.so"
            result = subprocess.run(
                [
                    "gcc", "-shared", "-fPIC", "-O2",
                    "-Wall", "-Wextra", "-Werror",
                    "-o", str(lib), str(SOURCE), "-ldl", "-lpthread",
                ],
                capture_output=True, text=True,
            )
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_source_marks_trace_surface(self):
        text = SOURCE.read_text(encoding="utf-8")
        for token in ("EVP_DecryptInit_ex", "TEEC_InvokeCommand", "readlink"):
            self.assertIn(token, text)


if __name__ == "__main__":
    unittest.main()
