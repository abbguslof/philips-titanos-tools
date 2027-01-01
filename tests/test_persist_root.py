#!/usr/bin/env python3
import subprocess
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
INSTALLER = REPO_ROOT / "payloads" / "persist_root.sh"


def embedded_script(marker_name: str) -> str:
    text = INSTALLER.read_text(encoding="utf-8")
    marker = f"<<'{marker_name}'"
    start = text.index("\n", text.index(marker)) + 1
    end = text.index(f"\n{marker_name}\n", start)
    return text[start:end] + "\n"


def embedded_root_boot() -> str:
    return embedded_script("ROOTBOOT")


def embedded_swdl_hook() -> str:
    return embedded_script("SWDLHOOK")


def merge_function() -> str:
    text = INSTALLER.read_text(encoding="utf-8")
    start = text.index("# BEGIN merge_local_blocks")
    end = text.index("# END merge_local_blocks")
    return text[start:end]


OPT_BLOCK = (REPO_ROOT / "payloads" / "root_boot.opt-block.sh").read_text(encoding="utf-8")


class TestMergeLocalBlocks(unittest.TestCase):
    """Run the installer's merge function with the host sh and awk."""

    def setUp(self):
        import tempfile
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.dir = Path(self.tmp.name)
        self.template = embedded_root_boot()
        (self.dir / "new.sh").write_text(self.template, encoding="utf-8")

    def run_merge(self, old_text):
        old = self.dir / "old.sh"
        old.write_text(old_text, encoding="utf-8")
        script = merge_function() + '\nmerge_local_blocks "$1" "$2" "$3"\n'
        return subprocess.run(
            ["sh", "-c", script, "sh", str(old), str(self.dir / "new.sh"), str(self.dir / "out.sh")],
            text=True, capture_output=True,
        )

    def merge(self, old_text):
        old = self.dir / "old.sh"
        if old_text is None:
            old.unlink(missing_ok=True)
        else:
            old.write_text(old_text, encoding="utf-8")
        script = merge_function() + '\nmerge_local_blocks "$1" "$2" "$3"\n'
        result = subprocess.run(
            ["sh", "-c", script, "sh", str(old), str(self.dir / "new.sh"), str(self.dir / "out.sh")],
            text=True, capture_output=True,
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        merged = (self.dir / "out.sh").read_text(encoding="utf-8")
        check = subprocess.run(["sh", "-n"], input=merged, text=True, capture_output=True)
        self.assertEqual(check.returncode, 0, check.stderr)
        return int(result.stdout.strip()), merged

    def legacy_with_opt_block(self):
        # A script from before the markers existed, with the opt block
        # inserted after the firewall delay as doc 23 describes.
        lines = self.template.splitlines(keepends=True)
        begin = next(i for i, l in enumerate(lines) if l.startswith("# --- local blocks: begin"))
        end = next(i for i, l in enumerate(lines) if l.startswith("# --- local blocks: end"))
        legacy = lines[:begin] + [OPT_BLOCK] + lines[end + 1:]
        return "".join(legacy)

    def test_fresh_install_keeps_the_template(self):
        kept, merged = self.merge(None)
        self.assertEqual(kept, 0)
        self.assertEqual(merged, self.template)

    def test_legacy_opt_block_is_carried_forward(self):
        kept, merged = self.merge(self.legacy_with_opt_block())
        self.assertGreater(kept, 10)
        self.assertEqual(merged.count("dropbearmulti\" dropbear"), 1)
        begin = merged.index("# --- local blocks: begin ---")
        end = merged.index("# --- local blocks: end ---")
        self.assertLess(begin, merged.index("--- /mtd_rwarea/apdat/opt: tools + ssh ---"), )
        self.assertLess(merged.index("--- /mtd_rwarea/apdat/opt: tools + ssh ---"), end)
        self.assertLess(end, merged.index('[ -f "$BASE/busybox" ] || die'))

    def test_reinstall_is_idempotent(self):
        _kept, first = self.merge(self.legacy_with_opt_block())
        kept, second = self.merge(first)
        self.assertGreater(kept, 10)
        self.assertEqual(first, second)
        self.assertEqual(second.count("persist_root.sh keeps the lines"), 1)

    def test_begin_marker_without_end_is_refused(self):
        _kept, first = self.merge(self.legacy_with_opt_block())
        broken = first.replace("# --- local blocks: end ---\n", "")
        result = self.run_merge(broken)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("without an end marker", result.stderr)

    def test_legacy_script_without_busybox_check_is_refused(self):
        legacy = self.legacy_with_opt_block().replace('[ -f "$BASE/busybox" ] || die', 'test -f "$BASE/busybox" || die')
        result = self.run_merge(legacy)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("no busybox check", result.stderr)

    def test_installer_keeps_the_old_script_when_the_merge_fails(self):
        installer = INSTALLER.read_text(encoding="utf-8")
        self.assertIn("could not merge local blocks; the existing root_boot.sh is unchanged", installer)

    def test_unmarked_stock_script_adds_nothing(self):
        lines = self.template.splitlines(keepends=True)
        begin = next(i for i, l in enumerate(lines) if l.startswith("# --- local blocks: begin"))
        end = next(i for i, l in enumerate(lines) if l.startswith("# --- local blocks: end"))
        stock = "".join(lines[:begin] + lines[end + 1:])
        kept, merged = self.merge(stock)
        self.assertEqual(kept, 0)
        self.assertEqual(merged, self.template)


class TestPersistRoot(unittest.TestCase):
    def setUp(self):
        self.installer = INSTALLER.read_text(encoding="utf-8")
        self.root_boot = embedded_root_boot()

    def test_installer_targets_customer_env_hook(self):
        self.assertIn("/mtd_rwarea/apdat", self.installer)
        self.assertIn("customer_env.sh", self.installer)
        self.assertIn("root_boot.sh", self.installer)
        self.assertIn("/tmp/busybox", self.installer)
        self.assertIn(
            "printf '\\n[ -f /mtd_rwarea/apdat/root_boot.sh ] && "
            "/bin/sh /mtd_rwarea/apdat/root_boot.sh &\\n'",
            self.installer,
        )

    def test_installer_detects_the_swdl_fallback(self):
        self.assertIn("/mtd_apexe/board/run.sh", self.installer)
        self.assertIn("/mtd_apexe/board/run_custom_impl.sh", self.installer)
        self.assertIn("/swdl/telnet/telnetd", self.installer)
        self.assertIn("HOOK=customer_env", self.installer)
        self.assertIn("HOOK=swdl", self.installer)
        self.assertIn("no known boot hook found", self.installer)
        self.assertIn("rm -f /swdl/telnet/telnetd", self.installer)

    def test_root_boot_script_syntax(self):
        result = subprocess.run(
            ["sh", "-n"], input=self.root_boot, text=True, capture_output=True
        )
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_swdl_wrapper_syntax(self):
        result = subprocess.run(
            ["sh", "-n"], input=embedded_swdl_hook(), text=True, capture_output=True
        )
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_swdl_wrapper_backgrounds_root_boot(self):
        hook = embedded_swdl_hook()
        self.assertIn("/mtd_rwarea/apdat/root_boot.sh", hook)
        self.assertRegex(hook, r"root_boot\.sh &\s*$")

    def test_root_boot_is_network_only_and_delayed(self):
        self.assertIn("/tmp/persist/busybox", self.root_boot)
        self.assertNotIn("/media/sda1", self.root_boot)
        self.assertIn("/tmp/ntkdriver_completed", self.root_boot)
        self.assertIn("sleep 5", self.root_boot)
        self.assertIn("iptables -w 5", self.root_boot)
        self.assertIn("telnetd -p", self.root_boot)
        self.assertIn("root_boot.ready", self.root_boot)
        self.assertNotRegex(self.root_boot, r"(?m)^\s*(/bin/|/usr/bin/)?pkill\b")
        self.assertNotIn("iptables -F", self.root_boot)

    def test_installer_backs_up_and_checks_the_merged_script(self):
        self.assertIn("root_boot.sh.prev", self.installer)
        self.assertIn('sh -n "$BASE/root_boot.sh.merged"', self.installer)
        self.assertIn("# --- local blocks: begin ---", self.root_boot)
        self.assertIn("# --- local blocks: end ---", self.root_boot)

    def test_root_boot_replaces_busybox_atomically(self):
        self.assertIn('$RUNTIME.new', self.root_boot)
        self.assertIn('/bin/mv -f "$RUNTIME.new" "$RUNTIME"', self.root_boot)
        self.assertNotIn('/bin/cp "$BASE/busybox" "$RUNTIME"', self.root_boot)


if __name__ == "__main__":
    unittest.main()
