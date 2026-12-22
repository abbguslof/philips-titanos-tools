# 69 — Panfrost option research for Mali-G52 on TPN256E

Date: 2026-12-21
Target: Philips 50PUS7810/12, chassis TPN256E, Novatek NT72690, firmware
`V056.010.035.001`, kernel `6.1.124-gd063554eebf5-ab6` (aarch64, Android/Clang
17 build), userspace 32-bit armhf glibc 2.36.

Status: **INFERRED** (offline feasibility research; no TV changes made).

## 1. Verdict

- The GPU is a supported Panfrost target: Mali-G52 1 core r1p0, Bifrost arch
  7.4.0 (`gpuinfo`: `Mali-G52 1 cores r1p0 0x07040002`). Linux 6.1 Panfrost
  knows G52 (`GPU_MODEL(g52, 0x7002)`; `panfrost_model_cmp()` masks
  `0x7402` to `0x7002`), and Mesa 22.3.4 Panfrost has
  `MODEL(0x7402, "G52 r1", ...)` plus a `panfrost-g52` CI target. Upstream
  references include Collabora's G52 ES 3.1 conformance, the Mesa Panfrost
  documentation, and `cog#610` (a `libmali` user running WPE on Panfrost).
- Display is not fb0-only. The TV kernel has DRM/KMS and fbdev emulation. The
  vendor `ndp_drm` module registers DRM `card0` and `card1`, and stock Weston
  runs the DRM backend on `card0`. Panfrost is a render-only DRM driver with
  no KMS support, so it cannot replace the display driver.
- The main work is kernel-side. The TV kernel 6.1.124 has no Panfrost built
  in or loaded and lacks several generic helpers Panfrost selects on 6.1:
  `DRM_SCHED`, `DRM_GEM_SHMEM_HELPER`, `IOMMU_IO_PGTABLE_LPAE`, and
  `DEVFREQ_GOV_SIMPLE_ONDEMAND`. A custom `panfrost.ko` built against a
  matching 6.1.124 tree is plausible. Unsigned modules load on this TV, and an
  earlier `memdumper.ko` built with Clang 23 loaded with an empty `__versions`
  table. The local tree sets `CONFIG_LOCALVERSION="-gd063554eebf5-ab6"`.
- The main architectural blocker is one GPU owner. Panfrost and the stock Mali
  kbase driver cannot both own `ffe00000.gpu`. Taking the GPU for Panfrost
  requires stopping every `/dev/mali0` user (Titan UI, TPV browser, Weston's
  `libmali` GL renderer, and native streaming apps) and unbinding or removing
  `mali_kbase`. For a full WPE shell replacement, Panfrost is a long-term
  option. With stock streaming apps, it needs dynamic GPU-driver switching or
  a move to Mesa, and stock Weston needs a software or custom presenter.
- Recommended order: finish the Mesa swrast/SHM test, run live read-only DT
  and DRM checks, build a Panfrost kernel module and test standalone Mesa EGL
  rendering, then decide whether to replace kbase for the full UI stack.

## 2. Hardware and software facts

- CPU: Cortex-A53 (boot log CPU part `0x410fd034`), four cores, 1.4 GB RAM.
- GPU from live sysfs (`/sys/class/misc/mali0/device/gpuinfo`):
  `Mali-G52 1 cores r1p0 0x07040002`.
- Boot dmesg:
  - `clk_gpu_driver_register` / `clk_gpu_probe` / `clk_mali clk_mali: register
    clk_hw to clkdev ... use clk_get_sys("nvt-clk-gpu")`. The GPU clock
    provider is in the `ndp_preinit` module, not built in.
  - `mali ffe00000.gpu: Kernel DDK version r47p0-01eac0`;
    `GPU identified as 0x2 arch 7.4.0 r1p0 status 0`; probed as `mali0`.
  - `/proc/iomem`: `ffe00000-ffe03fff : ffe00000.gpu`.
- Live GPU sysfs: OF node `/gpu`, compatible `arm,mali-midgard`, modalias
  `of:NgpuT(null)Carm,mali-midgard`, driver `mali`.
- Vendor 5.4 DTS (`nvtca53-72690-peripherals.dtsi`, from the vendor
  open-source kernel package `nvt-linux-5.4.tgz`):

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

  The 5.4 source has no `resets`, `power-domains`, `mali-supply`, or `iommu`
  property. Check the live 6.1 DT under `/proc/device-tree/gpu/`. If it still
  uses `arm,mali-midgard` and uppercase IRQ names, unpatched Panfrost 6.1 will
  not bind or parse its interrupts correctly (see section 4).
- Stock Mali kbase (`firmware/ex/root/board/modules/mali.ko`, module name
  `mali_kbase`) imports generic clock, OPP, and PM-runtime APIs
  (`clk_prepare`, `clk_enable`, `clk_get_rate`, `dev_pm_opp_*`,
  `__pm_runtime_*`) plus framework APIs, with no vendor power hooks. Its
  runtime-PM path uses clocks and OPPs, which helps Panfrost use the same
  `clk_mali` clock. The live kbase refcount is 9.

## 3. Existing display stack

- TV 6.1 kernel kallsyms contains DRM core and helpers: `drm_dev_register`,
  `drm_mode_config_init`, `drm_kms_helper_*`, `drm_fb_helper_*`,
  `drm_fbdev_generic_setup`, `drm_gem_dma_*`, `drm_simple_display_pipe_init`,
  `drm_bridge_*`, `drm_panel_*`, and `dma_buf_*`.
- The vendored `ndp_drm` module registers display DRM devices:
  `[drm] Initialized ndp 1.0.0 ... for ndp-drm.0 on minor 0` and `ndp-drm.1 on
  minor 1`. Kernel threads `card0-crtc0` and `card0-crtc1` exist.
  `/dev/dri/card0` is in TV scripts.
- Stock Weston runs `weston --drm-device=card0 --backend=drm-backend.so
  --modules=nvt_shell.so ...`. `libweston-9/drm-backend.so` and
  `gl-renderer.so` need `libmali.so`; TV `libmali.so` exports GBM, EGL, and
  GLES (`gbm_*` symbols) and uses `/dev/mali0`. Stock Weston is a DRM/KMS plus
  GL compositor on the Mali blob on `card0`. `fb0` and `fb1` exist through
  fbdev emulation (`/dev/fb0` is used by Vewd), but display is not fbdev-only.
- Panfrost's DRM driver has `DRIVER_RENDER | DRIVER_GEM | DRIVER_SYNCOBJ`
  (`panfrost_drv.c:536`) and no `DRIVER_MODESET`. It produces a render node such
  as `/dev/dri/renderD128`, not a KMS card. It renders into GEM/shmem objects
  and exports dma-bufs; presenting to `ndp_drm` requires a compositor, Weston,
  or a custom page-flip/fbdev copy path.

## 4. Panfrost 6.1 requirements against the TV kernel

Linux 6.1 `drivers/gpu/drm/panfrost/Kconfig` selects `DRM_SCHED`,
`IOMMU_SUPPORT`, `IOMMU_IO_PGTABLE_LPAE`, `DRM_GEM_SHMEM_HELPER`,
`PM_DEVFREQ`, `DEVFREQ_GOV_SIMPLE_ONDEMAND`, and `WANT_DEV_COREDUMP`.

Evidence from TV kallsyms (built-in plus loaded modules; a missing symbol means
not built in and not loaded):

| Option/symbol | TV evidence | Status |
| :--- | :--- | :--- |
| DRM core, KMS helper, fbdev emulation | `drm_dev_register`, `drm_kms_helper_*`, `drm_fbdev_generic_setup` | present (`=y`) |
| `DRM_GEM_DMA_HELPER` | `drm_gem_dma_*` | present (`=y`) |
| `DRM_SIMPLE_KMS_HELPER` | `drm_simple_display_pipe_init` | present |
| `DRM_GEM_SHMEM_HELPER` | 0 `drm_gem_shmem_*` symbols; no helper `.ko` shipped | missing |
| `DRM_SCHED` | 0 `drm_sched_*` / `drm_gpu_scheduler` symbols | missing |
| `DRM_PANFROST` | 0 `panfrost` symbols; no `panfrost.ko` | missing |
| `IOMMU_SUPPORT` / `IOMMU_IO_PGTABLE(_LPAE)` | 0 `iommu_*` / `alloc_io_pgtable_ops` / `io_pgtable` symbols (`parse_iommus` is only the OF property parser); 5.4 defconfig had `# CONFIG_IOMMU_SUPPORT is not set` | missing |
| `PM_DEVFREQ` / OPP | `devfreq_add_device`, `devm_devfreq_add_device`, `devfreq_recommended_opp`, `dev_pm_opp_*` present | present |
| `DEVFREQ_GOV_SIMPLE_ONDEMAND` | 0 `devfreq_simple_ondemand` symbols; 5.4 defconfig left it off | missing |
| `RESET_CONTROLLER` | 0 `reset_control_*` symbols; 5.4 defconfig left it off | missing (optional stubs work) |
| `REGULATOR` | no `regulator_*` framework symbols (except unrelated inline and MMC uses); 5.4 defconfig `=y` | likely off or optional stubs |
| Module signing | kallsyms inference: `MODULE_SIG=n`; unsigned modules accepted; `memdumper.ko` loaded | unsigned works |
| `MODVERSIONS` | vermagic includes `modversions`; `memdumper.ko` had an empty `__versions` table and loaded (`check_version` warns once per symbol) | workable |
| `clk_mali` | registered by the `ndp_preinit` module (`clk_gpu_*`) | available once stock `ndp_preinit` loads |

Notes:

- Panfrost 6.1 `dt_match` has `arm,mali-bifrost` and specific t6xx/t7xx/t8xx
  compatibles, but not generic `arm,mali-midgard`. It requests interrupts by
  name (`"job"`, `"mmu"`, `"gpu"`); `of_property_match_string()` is
  case-sensitive, and the 5.4 DT uses `"JOB"`, `"MMU"`, `"GPU"`. Check the live
  6.1 DT. Both need a small driver patch in a custom module. Binding through
  `/sys/bus/platform/devices/ffe00000.gpu/driver_override` still leaves the
  IRQ-name casing unless the 6.1 DT is lowercase.
- Panfrost calls `clk_prepare_enable(clk)` (inline of `clk_prepare` and
  `clk_enable`, both exported in TV kallsyms) and uses OPP/devfreq when
  present. With the TV's one-OPP 620 MHz table and no `simple_ondemand`
  governor, either bundle the governor module or patch
  `panfrost_devfreq_init()` to skip devfreq. The clock path matches kbase.
- Panfrost GEM uses `drm_gem_shmem_helper` (shmem pages, `dma_map_sgtable`)
  and its own GPU MMU through `io-pgtable` `ARM_MALI_LPAE`, not the system
  IOMMU framework. DMA helpers (`dma_map_sgtable`, `dma_map_page_attrs`,
  `dma_unmap_page_attrs`, `of_dma_is_coherent`) and `shmem_read_mapping_page_gfp`
  exist in the TV kernel. Panfrost handles non-coherent devices with
  `pfdev->coherent` from `device_get_dma_attr` and `map_wc = !coherent`.
- The TV config has no `DRM_SCHED`, `DRM_GEM_SHMEM`, or `IOMMU_IO_PGTABLE`,
  so the direct path is one self-contained `panfrost.ko` bundle: panfrost
  objects, `drm_gem_shmem_helper.o`, DRM scheduler objects,
  `io-pgtable.o`/`io-pgtable-arm.o`, and optionally
  `governor_simpleondemand.o` or no devfreq. Build it from a matching 6.1.124
  tree. `memdumper.ko` was built with Clang 23.1.5. A local `.config` that
  differs from the TV config can shift struct ABI, and no `Module.symvers` or
  `ikconfig` is available. Infer options from TV kallsyms, keep ABI-affecting
  options aligned, and test with a benign probe before relying on it.

## 5. One-GPU conflict and impact on stock apps

- `mali_kbase` owns the platform device `ffe00000.gpu` and `/dev/mali0`. The
  stock Titan UI (`browser.out`/`omi_worker`), Weston's GL renderer, and native
  streaming apps use `libmali.so` through kbase. The live kbase refcount is 9.
- To bind Panfrost, stop every kbase GPU client or unbind
  `/sys/bus/platform/drivers/mali/unbind`, then unbind `mali` and bind
  Panfrost through `driver_override` or a patched match. Stock UI, Weston, and
  streaming apps lose `/dev/mali0` until `mali` is rebound; they fail or hang
  when they try to render.
- Options:
  1. Transient experiment: stop `titan-render` and the stock browser if
     possible. Stock Weston and UI may survive if idle. Run headless with
     `mali` unbound and reboot to restore; do not leave the TV without a UI.
  2. Full WPE shell takeover: WPE renders through Mesa Panfrost; Weston runs
     pixman (software) or a custom presenter writes to `ndp_drm`. This also
     replaces GPU use by the old Titan browser.
  3. Hybrid: keep `mali.ko` and `panfrost.ko` loaded and unbind/rebind the GPU
     device per foreground app (Panfrost for WPE, kbase for native streaming).
     This requires restarting client apps and testing kbase unbind behavior.
  4. Move every GPU user to Mesa Panfrost. Native apps carry their own libmali
     consumers (Cobalt/Netflix), so swapping them to Mesa armhf is nontrivial.
     Stock Weston's GBM uses libmali and `card0` `ndp_drm`; Mesa Panfrost GBM
     cannot drive `card0` directly without a custom bridge.
- Native streaming apps use the GPU through libmali. Unbinding kbase affects
  them too.

## 6. Mesa and Buildroot

- Buildroot 2023.02.11 ships Mesa 22.3.4 with
  `BR2_PACKAGE_MESA3D_GALLIUM_DRIVER_PANFROST`. The WPE build config enables
  only swrast. Enabling Panfrost adds `gallium/panfrost` to Mesa and rebuilds
  `libEGL`, `libGLESv2`, `libgbm`, and the DRI driver.
- Mesa 22.3.4 source confirms G52 r1 support in
  `src/panfrost/lib/pan_props.c: MODEL(0x7402, "G52 r1", ...)`. Panfrost G52
  GL and Vulkan CI configs exist. Bifrost needs no LLVM, and the Buildroot
  option does not select it.
- Test standalone first: EGL surfaceless or pbuffer with
  `MESA_LOADER_DRIVER_OVERRIDE=panfrost` and `LIBGL_ALWAYS_SOFTWARE=0`, then
  `glClear` and `glReadPixels`. This needs no Weston or KMS. Then try the WPE
  WebProcess with Mesa Panfrost through the WPEBackend-fdo EGL path.

## 7. Staged plan

1. **Mesa swrast test (no kernel change).** Use the current runtime's Mesa
   22.3.4 swrast (`_mesa_unused/libEGL.so.1`, `usr/lib/dri/swrast_dri.so`) in
   SHM mode. Frames from WPE prove the WebKit/WPEBackend render loop
   independent of Mali and provide a software fallback. Note 70 records this
   test passing on both the SHM+Mesa swrast and EGL+Mali paths.
2. **Read-only TV checks.**
   - `/proc/device-tree/gpu/*` (compatible, interrupt-names, clocks,
     clock-names, power-domains, resets, mali-supply, operating-points-v2,
     dma-coherent).
   - `ls -l /dev/dri /dev/dri/by-path /dev/mali0 /dev/fb0 /dev/fb1`;
     `cat /sys/class/drm/version`;
     `/sys/class/drm/card*/device/uevent`;
     `/sys/class/drm/renderD*/device/uevent`.
   - `cat /sys/class/misc/mali0/device/gpuinfo`, its `uevent`,
     `/sys/bus/platform/devices/ffe00000.gpu/{driver_override,uevent}`, and
     `ls /sys/bus/platform/drivers/mali`.
   - Confirm `/proc/kallsyms` still lacks `drm_sched_*`, `drm_gem_shmem_*`,
     `alloc_io_pgtable_ops`, and `panfrost`, and has `clk_prepare` and
     `clk_enable`.
   - Check `/proc/modules` for the `mali_kbase` refcount and whether
     `ndp_preinit` and the clock provider loaded (they load at boot).
3. **Panfrost kernel proof.** Build a `panfrost.ko` bundle from a matching
   6.1.124 tree with Clang 23 or lld. Patch for `arm,mali-midgard` and IRQ
   names if needed. Skip devfreq/regulators or bundle helpers. Test in a
   controlled window with Mali clients stopped and reboot as rollback. Verify
   the `mali-g52 id 0x7002` probe and `/dev/dri/renderD*`; run the standalone
   Mesa Panfrost EGL render test.
4. **Only if worthwhile.** Integrate Mesa Panfrost into WPE, design the
   presentation path (software Weston or custom DRM page flip), and choose
   the native-app strategy (hybrid driver switch or moving apps to Mesa). Keep
   a rollback path and a working TV UI before removing `mali.ko` permanently.

## 8. Common objections

- **One driver per GPU; stock Weston and TV UI lose the GPU; only the browser
  can use Panfrost:** true for the current kbase/libmali stack. Panfrost
  requires unbinding kbase and stopping its users. Dynamic driver switching is
  the only hybrid without rewriting the userspace GPU stack.
- **The kernel needs 5.10+, unsigned modules, or special options:** the TV runs
  6.1.124; signing is not enforced (`memdumper.ko` loaded); the config lacks
  Panfrost's helper selects, so use a custom module bundle or replace the
  kernel.
- **The DT needs an entry:** the live DT already has `/gpu` with registers,
  interrupts, clocks, and OPP. Only the compatible string
  (`arm,mali-midgard`) and possibly IRQ-name case need a driver patch or
  `driver_override`. Testing needs no bootloader or DTB write.
- **Display is fb0-only and Mesa needs KMS:** false. `ndp_drm` provides DRM/KMS
  `card0` and `card1`, and stock Weston uses the DRM backend. Panfrost is
  render-only, so display can stay with `ndp_drm` and Weston. Stock Weston's
  GL renderer uses libmali/kbase and loses the GPU when kbase is unbound, so
  the presentation path still needs a solution.

## 9. Status update

The Mesa swrast upper-stack test passed on 2026-12-21: WPE delivered first
frames on both SHM+Mesa swrast and EGL+Mali paths (note 70). The Mesa software
render path is proven through WPE/WebKit. Remaining Panfrost work is kernel
Panfrost, Mesa Panfrost, and presentation or native-app GPU sharing, not the
WPE rendering stack.
