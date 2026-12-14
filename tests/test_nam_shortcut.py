#!/usr/bin/env python3
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
SOURCE = REPO_ROOT / "tools" / "nam_shortcut.c"

FAKE_LIB = r'''
#include <stdint.h>
#include <stdio.h>
#include <string.h>

struct app_callbacks {
    int (*get_parameter)(unsigned int, void *);
    int (*set_parameter)(unsigned int, void *);
    int (*send_command)(unsigned int, void *, int);
};

struct process_control {
    char app[40];
    char argument[8192];
    uint32_t operation;
    uint32_t reserved[3];
};

static int state = FAKE_STATE_INIT;

const char *LIBNAM_GetVersion(void) { return "v-test"; }
int LIBNAM_APP_Register(const char *name, struct app_callbacks cb) {
    (void)cb;
    printf("FAKE_REGISTER %s\n", name);
    return 0;
}
void LIBNAM_APP_Unregister(void) { printf("FAKE_UNREGISTER\n"); }
int LIBNAM_APP_ProbeProcess(const char *name, void *out) {
    uint32_t *r = (uint32_t *)out;
    r[0] = strcmp(name, "generic") == 0 ? 991 : 0;
    r[1] = state;
    r[2] = 0;
    r[3] = 0;
    return 0;
}
int LIBNAM_APP_SendCommand(unsigned int cmd, void *data) {
    struct process_control *p = (struct process_control *)data;
    printf("FAKE_SEND cmd=0x%x op=%u app=%s arg=%s\n", cmd, p->operation, p->app, p->argument);
    fflush(stdout);
    if (FAKE_SEND_FAIL) return -1;
    if (p->operation == 2) state = 3;
    if (p->operation == 1) state = 1;
    return 0;
}
'''


@unittest.skipUnless(shutil.which("gcc"), "gcc not installed")
class TestNamShortcutProbe(unittest.TestCase):
    def build(self, tmp, **defines):
        tmp = Path(tmp)
        lib = tmp / "libnam.so"
        lib_src = tmp / "fake.c"
        lib_src.write_text(FAKE_LIB, encoding="utf-8")
        flags = [
            "-O2", "-Wall", "-Wextra", "-Werror",
            "-DFAKE_STATE_INIT=1", "-DFAKE_SEND_FAIL=0",
        ]
        if defines.get("state_init") is not None:
            flags[4] = f"-DFAKE_STATE_INIT={defines['state_init']}"
        if defines.get("send_fail"):
            flags[5] = "-DFAKE_SEND_FAIL=1"
        subprocess.run(
            ["gcc", *flags, "-fPIC", "-shared", "-o", str(lib), str(lib_src)],
            check=True, capture_output=True, text=True,
        )
        probe = tmp / "nam_shortcut"
        subprocess.run(
            [
                "gcc", "-O2", "-Wall", "-Wextra", "-Werror",
                f'-DNAM_LIB_PATH="{lib}"', "-o", str(probe), str(SOURCE), "-ldl",
            ],
            check=True, capture_output=True, text=True,
        )
        return probe

    def test_launch_sends_shortcut(self):
        with tempfile.TemporaryDirectory() as tmp:
            probe = self.build(tmp)
            result = subprocess.run(
                [str(probe), "launch"],
                input="http://127.0.0.1:8088/admin/\n",
                capture_output=True, text=True,
            )
            self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
            self.assertIn("FAKE_SEND cmd=0x106 op=2 app=generic arg=http://127.0.0.1:8088/admin/", result.stdout)
            self.assertIn("FAKE_UNREGISTER", result.stdout)

    def test_launch_closes_active_generic_first(self):
        with tempfile.TemporaryDirectory() as tmp:
            probe = self.build(tmp, state_init=3)
            result = subprocess.run(
                [str(probe), "launch"],
                input="https://example.com/\n",
                capture_output=True, text=True,
            )
            self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
            self.assertLess(result.stdout.index("op=1"), result.stdout.index("op=2"))

    def test_launch_failure_and_unregister(self):
        with tempfile.TemporaryDirectory() as tmp:
            probe = self.build(tmp, send_fail=True)
            result = subprocess.run(
                [str(probe), "launch"],
                input="http://127.0.0.1:8088/\n",
                capture_output=True, text=True,
            )
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("generic shortcut launch failed", result.stderr)
            self.assertIn("FAKE_UNREGISTER", result.stdout)

    def test_probe_and_invalid_input(self):
        with tempfile.TemporaryDirectory() as tmp:
            probe = self.build(tmp, state_init=2)
            result = subprocess.run([str(probe), "probe"], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("generic pid=991 state=2", result.stdout)
            self.assertNotIn("FAKE_SEND", result.stdout)
            bad = subprocess.run(
                [str(probe), "launch"], input="file:///etc/passwd\n", capture_output=True, text=True,
            )
            self.assertEqual(bad.returncode, 2)
            self.assertIn("invalid URL", bad.stderr)
            usage = subprocess.run([str(probe), "bogus"], capture_output=True, text=True)
            self.assertEqual(usage.returncode, 2)
            self.assertIn("usage: nam_shortcut launch < URL | probe", usage.stderr)


if __name__ == "__main__":
    unittest.main()
