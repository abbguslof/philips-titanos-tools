#!/usr/bin/env python3
import sys
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parent.parent / "tools"
sys.path.insert(0, str(TOOLS))
import deep_probe  # noqa: E402


class TestDeepProbe(unittest.TestCase):
    def test_redaction(self):
        text = (
            "addr 198.51.100.23 and 127.0.0.1 and 192.0.2.10\n"
            "mac aa:bb:cc:dd:ee:ff and 02:00:00:00:00:00\n"
            "ipv6 fe80::1 and ::1\n"
            "token=abc123 serial: XYZ ssid=HomeNet\n"
        )
        redacted = deep_probe.redact(text)
        self.assertIn("<IP>", redacted)
        self.assertIn("127.0.0.1", redacted)
        self.assertIn("192.0.2.10", redacted)
        self.assertIn("<MAC>", redacted)
        self.assertIn("02:00:00:00:00:00", redacted)
        self.assertIn("<IPV6>", redacted)
        self.assertIn("::1", redacted)
        self.assertIn("token=<REDACTED>", redacted)
        self.assertIn("serial: <REDACTED>", redacted)
        self.assertIn("ssid=<REDACTED>", redacted)
        self.assertNotIn("198.51.100.23", redacted)
        self.assertNotIn("aa:bb:cc:dd:ee:ff", redacted)
        self.assertNotIn("abc123", redacted)

    def test_commands_are_read_only(self):
        forbidden = (
            " of=", ">>", " > ", "insmod", "rmmod", "mount ", "umount",
            "reboot", "rm -", "mv ", "cp ", "chmod", "tee ", "dd ",
            "mkfs", "wipefs", "sfdisk", "ioctl",
        )
        for name, command, _timeout in deep_probe.COMMANDS + deep_probe.LARGE_HASHES:
            for token in forbidden:
                self.assertNotIn(token, command, f"{name}: {token!r} in {command!r}")

    def test_command_names_are_unique(self):
        names = [item[0] for item in deep_probe.COMMANDS + deep_probe.LARGE_HASHES]
        self.assertEqual(len(names), len(set(names)))

    def test_readiness_summary_swdl_unit(self):
        outputs = {
            "firmware-version": "#model:TPN256E_V056,rev:001,ChipID:690,SWType:secure\n2026-11-27 12:07:30\n",
            "uname": "Linux tv 6.1.124-gd063554eebf5-ab6 #4 SMP PREEMPT aarch64 GNU/Linux\n",
            "hooks": "/mtd_apexe/board/run_custom_impl.sh:133:if [ -x /swdl/telnet/telnetd ]; then\n",
            "modules-disabled": "0\n",
            "carrier-module": (
                "-rw-r--r-- 1 root root 24576 ndp_logo.ko\n"
                + "a" * 64 + "  /mtd_apexe/board/modules/ndp_logo.ko\n"
                "vermagic=6.1.124-gd063554eebf5-ab6 SMP preempt mod_unload aarch64\n"
            ),
            "kernel-config": "CONFIG_CFI_CLANG=y\n# CONFIG_MODULE_SIG is not set\nCONFIG_MODVERSIONS=y\n",
            "selinux": "Enforcing\n1\n33\n" + "b" * 64 + "  /sys/fs/selinux/policy\n",
            "updater-library": "c" * 64 + "  /mtd_apexe/board/lib/libfwup.so.4.0\n",
            "persistence-state": (
                "-rwxr-xr-x 1 root root 224 Dec 29 18:30 /swdl/telnet/telnetd\n"
                "-rw-r--r-- 1 root root 53 Dec 29 18:31 /mtd_rwarea/apdat/root_boot.ready\n"
            ),
            "free-space": (
                "Filesystem 1K-blocks Used Available Use% Mounted on\n"
                "/dev/mmcblk0p27 1843200 102400 1740800 6% /mtd_rwarea\n"
            ),
        }
        rows = dict(deep_probe.summarize(outputs))
        self.assertEqual(rows["Firmware"], "TPN256E_V056 rev 001, ChipID 690")
        self.assertEqual(rows["Build date"], "2026-11-27 12:07:30")
        self.assertEqual(rows["Kernel"], "6.1.124-gd063554eebf5-ab6")
        self.assertEqual(rows["Persistence hook"], "/swdl/telnet/telnetd")
        self.assertEqual(rows["modules_disabled"], "0")
        self.assertIn("6.1.124-gd063554eebf5-ab6", rows["Carrier candidate"])
        self.assertEqual(
            rows["Kernel config"],
            "CFI_CLANG=y, MODULE_SIG=n, MODULE_SIG_FORCE=?, MODVERSIONS=y",
        )
        self.assertEqual(rows["SELinux"], "Enforcing, policy bbbbbbbbbbbb")
        self.assertEqual(rows["Updater library"], "libfwup.so.4.0 cccccccccccc")
        self.assertEqual(
            rows["Persistence state"],
            "hook installed (/swdl/telnet/telnetd); last ready marker Dec 29 18:31",
        )
        self.assertEqual(rows["Free space"], "/mtd_rwarea 1700 MiB")

    def test_readiness_summary_customer_env_and_missing_data(self):
        rows = dict(deep_probe.summarize({
            "hooks": (
                "/mtd_apexe/board/run.sh:461:. /mtd_apdat/customer_env.sh\n"
                "/mtd_apexe/board/run_custom_impl.sh:133:/swdl/telnet/telnetd\n"
            ),
            "kernel-config": "no /proc/config.gz\n",
            "persistence-state": "-rw-r--r-- 1 root root 0 Dec 1 10:00 /mtd_rwarea/apdat/root_boot.ready.failed\n",
        }))
        self.assertEqual(rows["Persistence hook"], "customer_env.sh, /swdl/telnet/telnetd")
        self.assertEqual(rows["Kernel config"], "not exposed")
        self.assertEqual(
            rows["Persistence state"],
            "hook not installed (/mtd_apdat/customer_env.sh, /swdl/telnet/telnetd missing); "
            "last failed marker Dec 1 10:00",
        )
        self.assertEqual(rows["Carrier candidate"], "ndp_logo.ko not found")
        self.assertEqual(rows["Firmware"], "unknown")
        self.assertEqual(rows["Updater library"], "not found")
        self.assertEqual(rows["Root device"], "unknown")
        self.assertEqual(rows["Boot flag (p9 DBFG 0x10)"], "not read")

    def test_readiness_summary_after_an_update(self):
        # Output shapes from a TPN256E 032 build after an OTA update removed
        # the customer_env.sh persistence: FWVR header, no trailing newline
        # from policyvers, and stale markers from the last rooted boot.
        rows = dict(deep_probe.summarize({
            "firmware-version": (
                "FWVR\n model:TPN256E_V056,rev:001,ChipID:690,SWType:secure,"
                "upgrade_xboot:yes,PKG_KWORD:PH_2K25_ALL_EU_NT72690build-date:\n"
                "2026-10-20 15:55:14\n"
            ),
            "hooks": (
                "/mtd_apexe/board/run_custom_impl.sh:133:  if [ -x /swdl/telnet/telnetd ]; then\n"
                "/mtd_apexe/board/run_custom_impl.sh:134:    /swdl/telnet/telnetd\n"
            ),
            "selinux": "Enforcing\n133" + "d" * 64 + "  /sys/fs/selinux/policy\n",
            "cmdline": "console=ttynull,115200 rootfstype=squashfs quiet root=/dev/mmcblk0p19 ro\n",
            "boot-flag": (
                "00000000  44 42 46 47 00 00 00 00  00 00 00 00 00 00 00 00  |DBFG............|\n"
                "00000010  01 00 00 00 00 00 00 00  00 00 00 00 00 00 00 00  |................|\n"
                "00000020\n"
            ),
            "persistence-state": (
                "-rwxrwxrwx. 1 root root 25334 Dec 16 19:01 /mtd_rwarea/apdat/root_boot.log\n"
                "-rwxrwxrwx. 1 root root    53 Dec 16 19:01 /mtd_rwarea/apdat/root_boot.ready\n"
                "-rwxrwxrwx. 1 root root  6783 Dec 14 23:38 /mtd_apdat/customer_env.sh\n"
            ),
        }))
        self.assertEqual(rows["Firmware"], "TPN256E_V056 rev 001, ChipID 690")
        self.assertEqual(rows["Build date"], "2026-10-20 15:55:14")
        self.assertEqual(rows["Root device"], "/dev/mmcblk0p19")
        self.assertEqual(rows["Boot flag (p9 DBFG 0x10)"], "1 (slot 0)")
        self.assertEqual(rows["SELinux"], "Enforcing, policy dddddddddddd")
        self.assertEqual(
            rows["Persistence state"],
            "hook not installed (/swdl/telnet/telnetd missing); last ready marker Dec 16 19:01",
        )

    def test_firmware_model_after_control_bytes_in_the_report_path(self):
        # main() cleans the text before summarize(); letters in the header
        # must not join the key.
        raw = "FWVR\x00\x00A\x00model:TPN256E_V056,rev:001,ChipID:690\n"
        text = deep_probe.CONTROL.sub(" ", raw)
        rows = dict(deep_probe.summarize({"firmware-version": text}))
        self.assertEqual(rows["Firmware"], "TPN256E_V056 rev 001, ChipID 690")

    def test_firmware_model_after_binary_header(self):
        raw = b"FWVR\n\x00\x00\x00 \x00\x00\x00model:TPN256E_V056,rev:001,ChipID:690,SWType:secure\n"
        rows = dict(deep_probe.summarize({"firmware-version": raw.decode("utf-8", "replace")}))
        self.assertEqual(rows["Firmware"], "TPN256E_V056 rev 001, ChipID 690")

    def test_unreachable_host_stops_after_one_attempt(self):
        import io
        import tempfile
        from contextlib import redirect_stderr

        calls = []

        def runner(host, port, user, command, timeout):
            calls.append(command)
            return 255, b"", "ssh: connect to host 198.51.100.7 port 2222: Connection timed out\n"

        original = deep_probe.run_ssh
        deep_probe.run_ssh = runner
        try:
            with tempfile.TemporaryDirectory() as tmp, redirect_stderr(io.StringIO()) as err:
                rc = deep_probe.main(["--host", "198.51.100.7", "--out", tmp])
        finally:
            deep_probe.run_ssh = original
        self.assertEqual(rc, 2)
        self.assertEqual(calls, ["true"])
        self.assertIn("cannot reach SSH on port 2222", err.getvalue())
        self.assertNotIn("198.51.100.7", err.getvalue())

    def test_slug_is_safe(self):
        self.assertEqual(deep_probe.slug("a/b c"), "a-b-c")
        self.assertEqual(deep_probe.slug(""), "output")


if __name__ == "__main__":
    unittest.main()
