# WPE WebKit 2.52.6 for the TPN256E

`buildroot-2023.02.11-wpe-2.52.6.patch` turns a clean Buildroot 2023.02.11 into
one that builds WPE WebKit 2.52.6 (libsoup 3, libwpe 1.16.3, WPEBackend-fdo
1.16.1). The WebKit patches it adds are inside it, under `package/wpewebkit/`.
Not 2.54: that version compiles out the JavaScript JIT on 32-bit ARM.
2.52.6 has known security holes that 2.54.4 fixes; see "Security" in
`docs/guides/custom-launcher.md`.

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
| 0009 | build the web extension API only for the 2022 GLib API |
| 0010 | no seamless looping with a hole-punch sink |
| 0011 | do not lose the end of buffering during a state change (video stalled) |
| 0012 | pause for buffering only if the buffer stays low for 500 ms |

The runtime goes to `/mtd_rwarea/apdat/titan-shell-252` on the TV; see
`docs/guides/custom-launcher.md`.
