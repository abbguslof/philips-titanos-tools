#!/usr/bin/env python3
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
STAGE_SHIM = REPO_ROOT / "tools" / "wpe-build" / "stage-opencdm-shim.sh"
MAKE_APPS = REPO_ROOT / "tools" / "titan-shell" / "launcher" / "make-apps.py"


class TestStageOpenCdmShim(unittest.TestCase):
    def test_stages_libocdm_and_headers(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            shim = root / "shim"
            shim.mkdir()
            (shim / "open_cdm.h").write_text("/* header */\n", encoding="utf-8")
            (shim / "open_cdm_adapter.h").write_text("/* adapter */\n", encoding="utf-8")
            (shim / "thunder.pc.in").write_text(
                "prefix=@PREFIX@\nName: thunder\n", encoding="utf-8"
            )
            (shim / "libocdm.so.0.1.0").write_bytes(b"fake library")

            buildroot = root / "buildroot"
            sysroot = buildroot / "output" / "host" / "arm-buildroot-linux-gnueabihf" / "sysroot"
            target = buildroot / "output" / "target"
            sysroot.mkdir(parents=True)
            target.mkdir(parents=True)

            result = subprocess.run(
                ["bash", str(STAGE_SHIM), str(shim), str(buildroot)],
                capture_output=True,
                text=True,
            )
            self.assertEqual(result.returncode, 0, result.stderr + result.stdout)

            for dest in (sysroot, target):
                self.assertEqual(
                    (dest / "usr" / "include" / "open_cdm.h").read_text(encoding="utf-8"),
                    "/* header */\n",
                )
                self.assertEqual(
                    (dest / "usr" / "include" / "open_cdm_adapter.h").read_text(encoding="utf-8"),
                    "/* adapter */\n",
                )
                self.assertEqual(
                    (dest / "usr" / "lib" / "libocdm.so.0.1.0").read_bytes(),
                    b"fake library",
                )
                self.assertEqual(
                    (dest / "usr" / "lib" / "libocdm.so.0").resolve(),
                    (dest / "usr" / "lib" / "libocdm.so.0.1.0").resolve(),
                )
                self.assertEqual(
                    (dest / "usr" / "lib" / "libocdm.so").resolve(),
                    (dest / "usr" / "lib" / "libocdm.so.0.1.0").resolve(),
                )
                self.assertFalse((dest / "usr" / "lib" / "libThunder.so.0").exists())
                self.assertEqual(
                    (dest / "usr" / "lib" / "pkgconfig" / "thunder.pc").read_text(encoding="utf-8"),
                    "prefix=/usr\nName: thunder\n",
                )

    def test_rejects_old_libthunder_artifact(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            shim = root / "shim"
            shim.mkdir()
            (shim / "open_cdm.h").write_text("", encoding="utf-8")
            (shim / "open_cdm_adapter.h").write_text("", encoding="utf-8")
            (shim / "libThunder.so.1.0.0").write_bytes(b"old")
            (root / "buildroot" / "output" / "host").mkdir(parents=True)
            result = subprocess.run(
                ["bash", str(STAGE_SHIM), str(shim), str(root / "buildroot")],
                capture_output=True,
                text=True,
            )
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("libocdm.so.0.1.0", result.stderr)


class TestLauncherAppsGenerator(unittest.TestCase):
    def test_filters_sorts_and_maps_catalogue(self):
        catalogue = {
            "fetched": "2026-12-22T12:00:00Z",
            "apps": [
                {"code": "zeta", "name": "  Zeta   Game ", "url": "https://example.com/zeta", "resolution": "720p"},
                {"code": "netflix", "name": "Netflix", "url": "https://example.com/netflix", "resolution": "1080p"},
                {"code": "alpha", "name": "alpha", "url": "http://example.com/alpha", "resolution": "1080p"},
                {"code": "alpha", "name": "Alpha duplicate", "url": "https://example.com/alpha2", "resolution": "1080p"},
                {"code": "biz_talk_today_tv", "name": "Gone", "url": "https://example.com/gone", "resolution": "1080p"},
                {"code": "soon", "name": "Soon", "url": "https://coming-soon.example.com/", "resolution": "1080p"},
                {"code": "bad", "name": "Bad scheme", "url": "ftp://example.com/bad", "resolution": "1080p"},
                {"code": "prime_video", "name": "Prime Video", "url": "https://example.com/prime", "resolution": "1080p"},
            ],
        }
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "catalogue.json"
            path.write_text(json.dumps(catalogue), encoding="utf-8")
            result = subprocess.run(
                [sys.executable, str(MAKE_APPS), str(path)],
                capture_output=True,
                text=True,
            )
        self.assertEqual(result.returncode, 0, result.stderr)
        lines = result.stdout.splitlines()
        self.assertIn("catalogue of 2026-12-22", lines[0])
        payload = result.stdout[result.stdout.index("["):result.stdout.rindex(";")].strip()
        apps = json.loads(payload)
        self.assertEqual([a["code"] for a in apps], ["alpha", "netflix", "prime_video", "zeta"])
        by_code = {a["code"]: a for a in apps}
        self.assertEqual(by_code["netflix"], {"code": "netflix", "name": "Netflix", "app": "netflix"})
        self.assertEqual(by_code["prime_video"]["app"], "primevideo")
        self.assertEqual(by_code["alpha"]["url"], "http://example.com/alpha")
        self.assertEqual(by_code["alpha"]["res"], "1080p")
        self.assertEqual(by_code["zeta"]["name"], "Zeta Game")
        self.assertEqual(by_code["zeta"]["res"], "720p")


if __name__ == "__main__":
    unittest.main()
