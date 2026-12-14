#!/usr/bin/env python3
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
SOURCE = REPO_ROOT / "tools" / "gst_harness.c"


@unittest.skipUnless(shutil.which("gcc"), "gcc not installed")
class TestGstHarness(unittest.TestCase):
    def test_compiles_cleanly(self):
        with tempfile.TemporaryDirectory() as tmp:
            obj = Path(tmp) / "gst_harness.o"
            result = subprocess.run(
                ["gcc", "-O2", "-Wall", "-Wextra", "-Werror", "-c", str(SOURCE), "-o", str(obj)],
                capture_output=True, text=True,
            )
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_source_marks_runtime_probes(self):
        text = SOURCE.read_text(encoding="utf-8")
        for token in ("rect-clip", "rect-clip-trigger", "rect-geometry", "HARNESS_RECT_CLIP"):
            self.assertIn(token, text)


if __name__ == "__main__":
    unittest.main()
