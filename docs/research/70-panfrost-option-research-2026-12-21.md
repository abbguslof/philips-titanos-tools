# Panfrost option research — TPN256E / NT72690 / Mali-G52 (2026-12-21)

Status: offline feasibility research; no TV changes made.
Device: Philips 50PUS7810/12 (TPN256E), NT72690, firmware V056.010.035.001,
kernel `6.1.124-gd063554eebf5-ab6` (aarch64, Android/Clang 17 build), userspace
32-bit armhf glibc 2.36.

## 1. Verdict (short)

- The GPU **is** a supported Panfrost target: Mali-G52 1 core r1p0, Bifrost arch 7.4.0
  (`gpuinfo`: `Mali-G52 1 cores r1p0 0x07040002`). Linux 6.1 Panfrost knows G52
  (`GPU_MODEL(g52, 0x7002)`; `panfrost_model_cmp()` masks `0x7402 -> 0x7002`), and
  Mesa 22.3.4 Panfrost has `MODEL(0x7402, "G52 r1", ...)` plus a panfrost-g52 CI target.
  Upstream references given in the brief: Collabora G52 ES 3.1 conformance, Mesa
  Panfrost docs, cog#610 (libmali user got WPE running on Panfrost).
- **Display is not fb0-only**: TV kernel already has DRM/KMS + fbdev emulation, and the
  vendor `ndp_drm` module registers DRM `card0` and `card1`; stock Weston runs the DRM
  backend on `card0`. Panfrost is a render-only DRM driver (no KMS), not a display driver.
- Main work is **kernel-side**: TV kernel 6.1.124 has no Panfrost built in/module and
  lacks several generic helpers Panfrost 6.1 selects (`DRM_SCHED`,
  `DRM_GEM_SHMEM_HELPER`, `IOMMU_IO_PGTABLE_LPAE`, `DEVFREQ_GOV_SIMPLE_ONDEMAND`).
  A custom `panfrost.ko` built against `kernel-build/kernel-common-6.1.124` is plausible:
  unsigned modules load on TV and `memdumper.ko` was already built with Clang 23 and
  loaded with an empty `__versions` table; local tree has
  `CONFIG_LOCALVERSION="-gd063554eebf5-ab6"`.
- Main architectural blocker: **one GPU owner**. Panfrost and the stock Mali kbase
  driver cannot both own `ffe00000.gpu`. Taking the GPU for Panfrost requires stopping
  all `/dev/mali0` users (Titan UI/TPV browser, Weston's libmali GL renderer, native
  streaming apps) and unbinding/removing `mali_kbase`. For a full WPE shell replacement,
  Panfrost is a long-term option; with stock streaming apps it means dynamic GPU-driver
  switching or moving them to Mesa, and stock Weston needs a software/custom presenter.
- Recommended order: (1) finish Mesa swrast/SHM test (already possible with current
  runtime), (2) live read-only DT/DRM checks, (3) Panfrost kernel module + standalone
  Mesa EGL render test, (4) only then consider replacing kbase for the full UI stack.

## 2. Hardware / software facts from our captures

- CPU: Cortex-A53 (boot log CPU part `0x410fd034`), 4 cores; 1.4 GB RAM.
- GPU (live sysfs `/sys/class/misc/mali0/device/gpuinfo`, `out/hw-dump/gpu.txt`):
  `Mali-G52 1 cores r1p0 0x07040002`.
- Boot dmesg (`out/tvfetch/tmp/messages.0`):
  - `clk_gpu_driver_register` / `clk_gpu_probe` / `clk_mali clk_mali: register clk_hw
    to clkdev ... use clk_get_sys("nvt-clk-gpu")` -> GPU clock provider is in the
    `ndp_preinit` module, not built-in.
  - `mali ffe00000.gpu: Kernel DDK version r47p0-01eac0`;
    `GPU identified as 0x2 arch 7.4.0 r1p0 status 0`; probed as `mali0`.
  - `/proc/iomem`: `ffe00000-ffe03fff : ffe00000.gpu`.
- Live GPU sysfs (`out/hw-dump/gpu.txt`): OF node `/gpu`, compatible
  `arm,mali-midgard`, modalias `of:NgpuT(null)Carm,mali-midgard`; driver `mali`.
- Vendor 5.4 DTS (same NT72690 family, `nvtca53-72690-peripherals.dtsi` extracted from
  `vendor-oss/90.820.10.1_open_source_candidate_output/kernel_release_package/source/nvt-linux-5.4.tgz`):
  ```dts
  gpu: gpu {
      compatible = "arm,mali-midgard";
      reg = <0x0 0xffe00000 0x0 0x4000>;
      interrupts = <0 0x20 4>, <0 0x21 4>, <0 0x22 4>;
      interrupt-names = "JOB", "MMU", "GPU";
      clocks = <&clk_mali>;
      clock-names = "clk_mali";
      core-mask = <0xf>;
      operating-points-v2 = <&gpu_opp_table>;
  };
  clk_mali: clk_mali { compatible = "nvt,clk_gpu"; };
  gpu_opp_table: opp_table0 { opp@620000000 { opp-hz = <620000000>; }; };
  ```
  No `resets`, no `power-domains`, no `mali-supply`, no `iommu` property in the 5.4
  source. **Check the live 6.1 DT** (`/proc/device-tree/gpu/*`); if it still uses
  `arm,mali-midgard` and uppercase IRQ names, unpatched Panfrost 6.1 will not bind/parse
  IRQs correctly (see §4).
- Stock Mali kbase (`firmware/ex/root/board/modules/mali.ko`, module name `mali_kbase`)
  imports only generic clock/OPP/PM-runtime APIs (`clk_prepare`, `clk_enable`,
  `clk_get_rate`, `dev_pm_opp_*`, `__pm_runtime_*`) plus framework APIs; no vendor
  power hooks. Its platform runtime-PM path is clock/OPP based, which is encouraging for
  Panfrost using the same `clk_mali` clock. kbase is loaded with usage refcount 9 on live.

## 3. Existing display stack

- TV 6.1 kernel kallsyms (`out/recon-2026-12-11/tv_dumps/035-raw/gdbserver/kallsyms-035.txt`)
  contains built-in DRM core and helpers: `drm_dev_register`, `drm_mode_config_init`,
  `drm_kms_helper_*`, `drm_fb_helper_*`, `drm_fbdev_generic_setup`, `drm_gem_dma_*`,
  `drm_simple_display_pipe_init`, `drm_bridge_*`, `drm_panel_*`, plus `dma_buf_*`.
- Vendored `ndp_drm` module registers display DRM devices:
  `[drm] Initialized ndp 1.0.0 ... for ndp-drm.0 on minor 0` and `ndp-drm.1 on minor 1`.
  Kernel threads `card0-crtc0`, `card0-crtc1` exist. `/dev/dri/card0` is in TV scripts.
- Stock Weston command line (captured live):
  `weston --drm-device=card0 --backend=drm-backend.so --modules=nvt_shell.so ...`.
  `libweston-9/drm-backend.so` and `gl-renderer.so` NEEDED `libmali.so`; TV `libmali.so`
  exports GBM + EGL + GLES (`gbm_*` symbols) and uses `/dev/mali0`. So stock Weston is
  a DRM/KMS + GL compositor using the Mali blob on card0; fb0/fb1 exist via fbdev
  emulation (/dev/fb0 used by Vewd), but display is not fbdev-only.
- Panfrost's DRM driver features are `DRIVER_RENDER | DRIVER_GEM | DRIVER_SYNCOBJ`
  (`panfrost_drv.c:536`), no `DRIVER_MODESET`: it produces a render node (e.g.
  `/dev/dri/renderD128`), not a KMS card. It can render into GEM/shmem objects and export
  dma-bufs; presenting to ndp_drm requires a compositor/Weston or a custom page-flip/
  fbdev copy path.

## 4. Panfrost 6.1 requirements vs TV kernel

Linux 6.1 `drivers/gpu/drm/panfrost/Kconfig` selects:
`DRM_SCHED`, `IOMMU_SUPPORT`, `IOMMU_IO_PGTABLE_LPAE`, `DRM_GEM_SHMEM_HELPER`,
`PM_DEVFREQ`, `DEVFREQ_GOV_SIMPLE_ONDEMAND`, `WANT_DEV_COREDUMP`.

Evidence from TV kallsyms (built-in + loaded modules; symbols absent => not built-in
and not loaded):

| Option/symbol | TV evidence | Status |
| :--- | :--- | :--- |
| DRM core / KMS helper / fbdev emulation | `drm_dev_register`, `drm_kms_helper_*`, `drm_fbdev_generic_setup` | present (=y) |
| `DRM_GEM_DMA_HELPER` | `drm_gem_dma_*` | present (=y) |
| `DRM_SIMPLE_KMS_HELPER` | `drm_simple_display_pipe_init` | present |
| `DRM_GEM_SHMEM_HELPER` | 0 `drm_gem_shmem_*` symbols; no helper .ko shipped | missing |
| `DRM_SCHED` | 0 `drm_sched_*` / `drm_gpu_scheduler` symbols | missing |
| `DRM_PANFROST` | 0 `panfrost` symbols; no panfrost.ko | missing |
| `IOMMU_SUPPORT` / `IOMMU_IO_PGTABLE(_LPAE)` | 0 `iommu_*` / `alloc_io_pgtable_ops` / `io_pgtable` symbols (`parse_iommus` is only OF property parser); 5.4 defconfig had `# CONFIG_IOMMU_SUPPORT is not set` | missing |
| `PM_DEVFREQ` / OPP | `devfreq_add_device`, `devm_devfreq_add_device`, `devfreq_recommended_opp`, `dev_pm_opp_*` present | present |
| `DEVFREQ_GOV_SIMPLE_ONDEMAND` | 0 `devfreq_simple_ondemand` symbols; 5.4 defconfig `# ... is not set` | missing |
| `RESET_CONTROLLER` | 0 `reset_control_*` symbols; 5.4 defconfig off | missing (optional stubs OK) |
| `REGULATOR` | no `regulator_*` framework symbols found (except unrelated inline/MMC); 5.4 defconfig y | likely off/optional stubs |
| Module signing | kallsyms inference: MODULE_SIG=n; unsigned modules accepted; `memdumper.ko` loaded | unsigned OK |
| `MODVERSIONS` | vermagic includes `modversions`; `memdumper.ko` had empty `__versions` and loaded (check_version warns once per symbol) | workable |
| `clk_mali` | registered by `ndp_preinit` module (`clk_gpu_*`) | available once stock `ndp_preinit` loaded |

Notes:
- `panfrost` 6.1 `dt_match` has `arm,mali-bifrost` and specific t6xx/t7xx/t8xx
  compatibles, but **not generic `arm,mali-midgard`**. It also requests IRQs by name
  `"job"`, `"mmu"`, `"gpu"`; `of_property_match_string()` is case-sensitive, while the
  5.4 DT uses uppercase `"JOB"`, `"MMU"`, `"GPU"`. Live 6.1 DT must be checked. Both are
  trivial driver patches if building our own module; alternatively bind via
  `/sys/bus/platform/devices/ffe00000.gpu/driver_override` + drivers bind, but IRQ name
  casing still needs a patch unless the 6.1 DT is lowercase.
- Panfrost calls `clk_prepare_enable(clk)` (inline of `clk_prepare`+`clk_enable`,
  both exported in TV kallsyms), uses OPP/devfreq if present. With TV one-OPP table
  (620 MHz) and missing `simple_ondemand` governor, either bundle the governor module or
  patch `panfrost_devfreq_init()` to continue/skip devfreq; the clock path matches what
  kbase does.
- Panfrost's GEM uses `drm_gem_shmem_helper` (shmem pages, `dma_map_sgtable`) and its
  own GPU MMU via `io-pgtable` `ARM_MALI_LPAE` (not the system IOMMU framework). DMA
  helpers (`dma_map_sgtable`, `dma_map_page_attrs`, `dma_unmap_page_attrs`,
  `of_dma_is_coherent`) and shmem symbols (`shmem_read_mapping_page_gfp`) exist in TV
  kernel. Non-coherent handling is built into Panfrost (`pfdev->coherent` from
  `device_get_dma_attr`; `map_wc = !coherent`).
- Because TV config has no `DRM_SCHED`/`DRM_GEM_SHMEM`/`IOMMU_IO_PGTABLE`, a single
  self-contained `panfrost.ko` bundle (panfrost objects + `drm_gem_shmem_helper.o` +
  `drm/scheduler` objects + `io-pgtable.o`/`io-pgtable-arm.o`, optionally
  `governor_simpleondemand.o` or devfreq skipped) built from
  `kernel-build/kernel-common-6.1.124` is the direct path. Precedent: `memdumper.ko`
  was built with Clang 23.1.5 against that tree using `CONFIG_LOCALVERSION` matching TV
  and loaded on TV despite empty `__versions`. Caveat: local `.config` (GKI-ish) differs
  from TV config in some struct-affecting options and no Module.symvers/ikconfig exists;
  use TV-config inference or at least keep struct-module/module ABI options aligned, and
  test with benign probe before relying on it.

## 5. One-GPU conflict / impact on stock apps

- `mali_kbase` owns the platform device `ffe00000.gpu` and `/dev/mali0`; stock Titan UI
  (`browser.out`/`omi_worker`), Weston (GL renderer), and native streaming apps use
  `libmali.so` -> kbase. On live TV kbase module refcount is 9.
- To bind Panfrost: stop/close all kbase GPU clients (or unbind via
  `/sys/bus/platform/drivers/mali/unbind`), then unbind mali and bind panfrost
  (`driver_override` or patched match). Stock UI/Weston/streaming apps lose `/dev/mali0`
  until mali is rebound; they will fail/hang if they try to render.
- Possible strategies:
  1. Transient Panfrost experiment: stop titan-render/stock browser? Stock Weston/UI
     may keep running only if idle; safest test headless with mali unbound and reboot to
     restore; do not leave TV without UI.
  2. Full WPE shell takeover: WPE + Mesa Panfrost render; Weston either runs pixman
     (software) or a custom presenter writes to ndp_drm; this also requires replacing
     GPU use of the old Titan browser anyway.
  3. Hybrid: keep `mali.ko` and `panfrost.ko` both loaded; unbind/rebind GPU platform
     device per foreground app (Panfrost for WPE, kbase for native streaming apps).
     Requires stopping/restarting client apps and testing kbase unbind robustness.
  4. Move all GPU users to Mesa Panfrost: native apps have their own libmali consumers
     (Cobalt/Netflix), swapping them to Mesa armhf is nontrivial; stock Weston's GBM
     is built on libmali and card0 ndp_drm; Mesa Panfrost GBM cannot directly drive
     ndp_drm card0 as its DRM device without a custom bridge.
- Streaming apps themselves are independent native/Cobalt stacks but do use GPU via
  libmali; they are not automatically safe when kbase is unbound.

## 6. Mesa / Buildroot side

- Buildroot 2023.02.11 ships Mesa 22.3.4 with `BR2_PACKAGE_MESA3D_GALLIUM_DRIVER_PANFROST`
  option. Current WPE build config has only swrast enabled; enabling Panfrost adds
  `gallium/panfrost` to Mesa and rebuilds libEGL/libGLESv2/libgbm + DRI driver.
- Mesa 22.3.4 local source confirms G52 r1 support:
  `src/panfrost/lib/pan_props.c: MODEL(0x7402, "G52 r1", ...)`; panfrost-g52 GL/VK CI
  configs exist. Bifrost doesn't need LLVM; Buildroot option doesn't select LLVM.
- Standalone test first: EGL surfaceless/pbuffer with `MESA_LOADER_DRIVER_OVERRIDE=panfrost`
  (and `LIBGL_ALWAYS_SOFTWARE=0`), glClear/glReadPixels; no Weston/KMS dependency.
  Then try WPE WebProcess with Mesa Panfrost under WPEBackend-fdo/EGL path.

## 7. Recommended staged plan

1. **Mesa swrast test (no kernel change)** — use current tarball Mesa 22.3.4 swrast
   (`_mesa_unused/libEGL.so.1`, `usr/lib/dri/swrast_dri.so`) in SHM mode (already
   started by peer in 07:47 session). If WPE gets frames this proves WebKit/WPEBackend
   /render loop independent of Mali and gives a software fallback.
2. **Read-only TV checks** (peer has exact commands; essential items):
   - `/proc/device-tree/gpu/*` (compatible, interrupt-names, clocks, clock-names,
     power-domains, resets, mali-supply, operating-points-v2, dma-coherent).
   - `ls -l /dev/dri /dev/dri/by-path /dev/mali0 /dev/fb0 /dev/fb1`;
     `cat /sys/class/drm/version`; `/sys/class/drm/card*/device/uevent`;
     `/sys/class/drm/renderD*/device/uevent`.
   - `cat /sys/class/misc/mali0/device/gpuinfo`, `.../uevent`,
     `/sys/bus/platform/devices/ffe00000.gpu/{driver_override,uevent}`,
     `ls /sys/bus/platform/drivers/mali`.
   - confirm `/proc/kallsyms` still lacks `drm_sched_*`, `drm_gem_shmem_*`,
     `alloc_io_pgtable_ops`, `panfrost`, and has `clk_prepare`/`clk_enable`.
   - check `/proc/modules` for mali_kbase refcount and whether ndp_preinit/clk provider
     is loaded (it is at boot).
3. **Panfrost kernel proof**: build `panfrost.ko` bundle from `kernel-build/…6.1.124`
   with Clang 23/lld; patch for `arm,mali-midgard` and IRQ names if needed; optionally
   skip devfreq/regulators or bundle helpers; test in a controlled window with mali
   clients stopped (reversible unbind/reboot). Verify `mali-g52 id 0x7002` probe and
   `/dev/dri/renderD*`; run Mesa Panfrost standalone EGL render test.
4. **Only if worthwhile**: integrate Mesa Panfrost into WPE; design presentation
   (software Weston/custom DRM pageflip) and decide native-app strategy (hybrid driver
   switch vs moving apps to Mesa). Do not remove `mali.ko` permanently before a rollback
   path and TV UI replacement are ready.

## 8. Evaluation of the brief's blockers

- "One driver per GPU; stock Weston/TV UI lose GPU; only browser using Panfrost not
  possible": **true** for the current kbase/libmali stack; Panfrost requires unbinding
  kbase and stopping its users. Dynamic driver switching is the only hybrid without
  rewriting userspace GPU stack.
- "Kernel needs 5.10+, unsigned modules/TV kernel options": TV kernel is **6.1.124**,
  easily new enough; signing is not enforced (`memdumper.ko` precedent), but config lacks
  Panfrost's helper selects, so a custom module bundle (or kernel replacement) is needed.
- "Device tree entry needed": live DT already has `/gpu` with reg/interrupts/clk/OPP;
  only compatible string (`arm,mali-midgard`) and possibly IRQ-name case need a driver
  patch or driver_override; no bootloader/DTB write required for test.
- "Display via /dev/fb0 only; Mesa needs KMS": **not true** — ndp_drm provides DRM/KMS
  card0/card1 and stock Weston runs DRM backend; Panfrost is render-only, so display
  can stay with ndp_drm/Weston, but stock Weston's GL renderer itself uses libmali/kbase
  and loses GPU if kbase is unbound, so presentation path still needs a solution.

## 9. Update 2026-12-21 ~10:18: Mesa swrast upper-stack test PASSED

Peers reported M3.3 solved: first frames on both SHM+Mesa swrast and EGL+Mali paths.
The Mesa software rendering path is therefore already proven through WPE/WebKit, so the
remaining Panfrost work is purely kernel Panfrost + Mesa Panfrost + presentation/native-app
GPU sharing, not the WPE rendering stack.
