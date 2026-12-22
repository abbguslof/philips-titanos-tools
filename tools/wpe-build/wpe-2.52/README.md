# WPE WebKit 2.52.6 for the TPN256E

`buildroot-2023.02.11-wpe-2.52.6.patch` turns a clean Buildroot 2023.02.11 into
one that builds WPE WebKit 2.52.6 (libsoup 3, libwpe 1.16.3, WPEBackend-fdo
1.16.1). The WebKit patches it adds are inside it, under `package/wpewebkit/`.
Not 2.54: that version compiles out the JavaScript JIT on 32-bit ARM.

```sh
tools/wpe-build/wpe-2.52/build.sh ~/wpe-2.52 [/path/to/opencdm-shim]
```

The script clones Buildroot, applies the patch, sets the flags its host tools
need with a recent GCC and CMake, and builds with 16 jobs (`JOBS=`). The
result is `~/wpe-2.52/out/target`. The second argument is the OpenCDM shim
(PR #33, `tools/opencdm-shim`) and turns on Widevine; without it the engine is
built without encrypted media. `WPE_PATCH_DIR` may name a folder with further
WebKit patches of your own.

| WebKit patch | Why |
|---|---|
| 0005 | close the OpenCDM (Widevine) session when its owner goes away |
| 0006 | FFmpeg decoder threads and direct rendering |
| 0007 | use the hole-punch sink named in the environment |
| 0008 | media, buffer and process settings for this TV |
| 0010 | no seamless looping with a hole-punch sink |
| 0011 | do not lose the end of buffering during a state change (video stalled) |
| 0012 | pause for buffering only if the buffer stays low for 500 ms |
| 0013 | WebKit's own 2.52 branch up to `03b8919f00ff` (2026-12-16): 113 changes after 2.52.6 |
| 0014-0042 | security fixes from newer versions, see below |
| 0043-0047 | five more memory-safety fixes from newer versions, without a CVE |

## Security fixes

Checked on 2026-12-22 against the WPE advisories WSA-2026-0006, 0007 and 0008.
Each of 0013-0047 names the upstream change in its header; some were adapted to
2.52. 0035 is our own: it turns off WebAssembly tail calls, because the upstream
fix (CVE-2026-113903) covers only 64-bit.

**Still missing:**

- CVE-2026-64753 (cache partition) and a hardening change for shared workers:
  too large to move safely.
- Listed problems whose fix we could not identify, as the bug reports are
  private: CVE-2026-64778, 64779, 64781, 64782, 65351, 112599, 112626, 112684,
  112693, 113897, 113904 and 132500.
- The 211 Skia and ANGLE CVEs in WSA-2026-0006 were not checked one by one.
- 24 later memory-safety fixes without a CVE that would need adapting to 2.52.

The runtime goes to `/mtd_rwarea/apdat/titan-shell-252` on the TV; see
`docs/guides/custom-launcher.md`.
