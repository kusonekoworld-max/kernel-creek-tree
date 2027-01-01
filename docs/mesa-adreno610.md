# Mesa on creek (Adreno 610 / SM6225): what this kernel does and does not provide

State: 2027-01-01. Nothing in this document has been hardware-tested: no creek device was
attached to the machine this was written on (`adb devices` empty, no fastboot device), so every
line below is either read from the repository, from Mesa/upstream sources, or from public
reports. No kernel code was changed.

## 1. Short answer

| Mesa component | KGSL (`msm_kgsl.ko`, what creek boots today) | DRM/MSM (mainline `msm` driver) |
|---|---|---|
| Turnip (Vulkan) | works: Mesa has a KGSL backend (`-Dfreedreno-kmds=msm,kgsl`) for Vulkan 1.4 on Adreno 6xx | not on this tree: the in-tree `msm` predates A610 support |
| Freedreno (GL/GLES) | **not supported**: Mesa's Gallium freedreno has no KGSL winsys | requires backporting the full A610 driver |
| Zink (GL over Vulkan) | works via Turnip on KGSL | works via Turnip on `msm` |
| EGL / GBM | EGL through KGSL works; GBM-on-MSM winsys does not exist (use the display composer path, not GBM) | EGL/GBM through the DRM winsys |
| Freedreno Gallium, GBM | blocked | blocked unless A610 is backported |

So "Freedreno for OpenGL/ES" as a Mesa Gallium driver is **not achievable on stock firmware**:
the Gallium driver only speaks DRM (`msm`), and the phone's GPU firmware package
(`a610_zap.mbn`, `a610_sqe.fw`, `a610_gmuc.fw`) is written for KGSL's loader, not the
mainline `msm`/zap-shader loader. The only path to Freedreno Gallium is a full mainline
MSM DRM port (GPU + a working DPU/KMS), which is a different kernel, not a patch to this one.

## 2. Repository inspection (creek-oss, 5.15.227-Moi-de-Croix)

- `src/kgsl-clo`: CodeLinaro `eae721e42a32` + Xiaomi changes. Defines `a610_zap.mdt`,
  `a610` core in `adreno-gpulist.h` (no GMU; GMU-wrapper style). `msm_kgsl.ko` builds and is
  part of the 363-module set that boots the phone (README "Status").
- `src/kernel/drivers/gpu/drm/msm`: upstream 5.15 level. `adreno/` has a2xx..a6xx with GMU,
  but **no A610 entry and no GMU-wrapper support** (those landed in Linux 6.4/6.5:
  "GMU-less A6xx support (A610, A619_holi)", "drm/msm/a6xx: Add A610 speedbin support",
  `drm-msm-next-2023-08-20`). So the in-tree `msm` cannot probe the A610 at all.
- `src/display-drivers/msm`: Qualcomm's downstream `msm_drm` with Xiaomi `mi_disp`, SDE and
  DPU1. This is a display driver: it registers a DRM device, it does not expose `/dev/dri/cardN`
  with the mainline `msm` ioctl set, and it does not bind the GPU (KGSL owns `kgsl-3d0@5900000`).
- Config (`config/creek-5.15.227.config`): `CONFIG_DRM=y`, `CONFIG_DRM_KMS_HELPER=y`,
  `CONFIG_DRM_TTM=y`, `CONFIG_DMA_SHARED_BUFFER=y`, `CONFIG_SYNC_FILE=y`, `CONFIG_ARM_SMMU=m`,
  `CONFIG_QCOM_SCM=m`, `CONFIG_QCOM_MDT_LOADER=m`, `CONFIG_IOMMU_IO_PGTABLE_LPAE=y`.
  `CONFIG_DRM_MSM` is not set (and could not be: no A610). `CONFIG_QCOM_LLCC`,
  `CONFIG_QCOM_COMMAND_DB`, `CONFIG_QCOM_OCMEM` are not set, which a mainline `msm` probe
  on this SoC would need.
- Devicetree: `msm_gpu: qcom,kgsl-3d0@5900000` is an empty node in `khaje.dtsi` /
  `bengal.dtsi`; the real GPU node (reg, interrupts, `kgsl-smmu-v2`, `qcom,gmu`) lives in
  Xiaomi's stock `dtbo`/`vendor_boot`, which this repo does not build. A DRM `adreno` node
  would need to be added in a new dtbo, which means a new `vendor_boot`/`dtbo` image.

## 3. Why KGSL is the right base for this device

- The stock GPU firmware blobs (`a610_zap.mbn`, `a610_sqe.fw`, `a610_gmuc.fw`) are loaded by
  KGSL's own loader with Qualcomm's SCM/zap flow. The mainline `msm` driver loads
  `a610_zap.mbn` through `qcom_mdt_loader` and needs the `zap-shader` / `zap-shader-fw`
  secure memory layout from a mainline device tree, plus DPU, GDSC and regulator votes for
  GPU CX/GX. On a device where everything else (display, touch, camera) is KGSL-based
  downstream, replacing KGSL would break the stock display stack.
- Everything Mesa needs at the UAPI level for Turnip on KGSL is already in the stock
  interface: `/dev/kgsl-3d0` with `KGSL_IOCTL_GPU_COMMAND`, `DRAWCTXT_CREATE`,
  `GPUOBJ_ALLOC`, `GPUOBJ_MAP`, `TIMESTAMP`, `SYNCSOURCE_CREATE/SIGNAL`, `DMA_BUF_GET_INFO`,
  `SUBMIT_QUEUES` and the `uapi/linux/kgsl.h` header. These are ABI-frozen by Qualcomm; Mesa's
  `kgsl` winsys is written against exactly them.
- DMA-BUF: KGSL imports `dma_buf` objects (ion/dma-buf heaps) and maps them through its own
  `kgsl-smmu-v2` page tables; `CONFIG_DMA_SHARED_BUFFER` and `CONFIG_SYNC_FILE` are on.
  No kernel change is needed for Turnip's dma-buf path.
- IOMMU: KGSL uses its own SMMU context banks (`qcom,kgsl-smmu-v2` in the stock dtbo),
  not `arm-smmu`. That is self-contained in `msm_kgsl.ko`.
- Synchronization: KGSL syncsource + `sync_file` fence import/export is implemented in
  `src/kgsl-clo/kgsl_sync.c`; Turnip uses it for `VK_KHR_external_semaphore(_fd)`.

Conclusion: **the kernel side of Turnip (Vulkan), EGL and Zink on this device is already
present in the booting `msm_kgsl.ko`. No kernel modification is required for them.** What is
missing for "OpenGL/ES via Freedreno" is not a kernel interface but a Mesa Gallium winsys,
which Mesa does not have for KGSL.

## 4. What would actually have to change to get Freedreno Gallium

Not done here, listed for a decision:

1. Backport Linux 6.4/6.5 `drm/msm/adreno` A610 support (GMU-wrapper, a610 speedbin, hwcg
   table, zap/sqe firmware names) into `src/kernel/drivers/gpu/drm/msm` on 5.15. This is
   ~2-3k lines of driver code that depends on 6.x `drm_sched`, `drm_gem_shmem`, `iosys_map`,
   `adreno_gpu_state` changes, so it is a backport, not a cherry-pick.
2. Add a DRM `adreno` node (reg `0x5900000`, GMU wrapper irq, `qcom,gmu`-less variant,
   `iommus` = kgsl-smmu context bank, `qcom,gpucc`, `vddcx`/`vddgx` supplies) to a new
   `dtbo`/`vendor_boot`. That is a new boot image, a new AVB/OTA path, and a conflict with
   the stock `kgsl-3d0` node (KGSL and `msm` cannot both own the GPU).
3. Make `msm_drm` (Xiaomi display) and mainline `msm` coexist: they both claim the
   `qcom,mdss_mdp`/SDE region. On every Adreno-6xx mainline phone this required replacing
   the display driver with mainline DPU. creek's panel (`creek-sde-display` dtbo) is a
   Xiaomi panel with `mi_disp` features (DC dimming, flat mode, HBM) that mainline DPU does
   not implement.
4. Firmware: mainline `msm` loads `a610_zap.mbn`/`a610_sqe.fw`/`a610_gmuc.fw` via
   `qcom_mdt_loader` from `/vendor/firmware` with the `zap-shader` region; the stock blobs
   are signed for KGSL's SCM flow. This needs the stock firmware extracted and the SCM
   passthrough (`qcom_scm_pas_*`) available to the GPU node, and has to be validated per
   firmware version (the phone's vendor partition may not ship the mainline-named files).

Realistically: a 6.18-based mainline `msm` port on this SoC (the repo's `origin/6.18-WIP`
branch is a step in that direction for clock/interconnect, not for DRM) is the path to
Freedreno Gallium; it is a different project from "make KGSL support Mesa".

## 5. Verification status

| item | status |
|---|---|
| repo inspected, trees and configs read | done (this file) |
| KGSL A610 support in `src/kgsl-clo` | source read: `adreno-gpulist.h` a610 entry, `msm_kgsl.ko` in the booting 363-module set (README) |
| in-tree `msm` lacks A610 | source read: no `a610` in `adreno/`, upstream A610 landed 6.4/6.5 |
| Turnip-on-KGSL userspace requirements | from Mesa `meson.options` (`freedreno-kmds` = `msm`, `kgsl`) and public builds (`-Dfreedreno-kmds=kgsl`, `-Dplatforms=android -Dandroid-stub=true`) |
| build of any change | not done (no change made) |
| boot test | not done (no device attached) |
| OpenGL / GLES / Vulkan on device | not done |

## 6. What was changed (2027-01-01)

Userspace only, in the ROM tree `synk/` (not in `kernel-creek-tree`):

- `synk/device/xiaomi/creek/device.mk`: `vulkan.freedreno` added to `PRODUCT_PACKAGES`, plus a
  build-time selector `TARGET_VULKAN_DRIVER` (`adreno` default, `freedreno` opt-in) that sets
  `ro.hardware.vulkan`. The stock Qualcomm `vulkan.adreno.so` stays the default.
- `synk/device/xiaomi/creek/configs/properties/vendor.prop`: `ro.hardware.vulkan=adreno`
  moved out of the file into `device.mk` so the selector is the single source.
- `synk/device/xiaomi/creek/sepolicy/vendor/file_contexts`: `vulkan.freedreno.so` labelled
  `same_process_hal_file` (the loader dlopens it from `/vendor/lib64/hw`).

Build-tested:

- `m vulkan.freedreno` (lunch `lineage_creek-cp4a-user`, arm64) succeeds; the library is
  installed to `out/target/product/creek/vendor/lib64/hw/vulkan.freedreno.so`, 14.7 MB,
  built with `-DTU_HAS_KGSL`, links `/dev/kgsl-3d0`, exports `HMI` and `vk_icdGetInstanceProcAddr`.
- The generated vendor build.prop carries `ro.hardware.vulkan=freedreno` when
  `TARGET_VULKAN_DRIVER=freedreno` is exported, and `adreno` otherwise.

### 6b. Mesa freedreno GL/ES + Turnip build (2027-01-01, second session)

A real Mesa 27.0.0-devel userspace stack for Adreno 610 over KGSL was built from
`lfdevs/mesa-for-android-container` `dev/adreno-main` — the only public Mesa that adds a
freedreno Gallium **KGSL winsys** (`src/freedreno/drm/kgsl/*`, wired via
`-Dfreedreno-kmds=kgsl`). The repo also has `GPUId(610)` in `freedreno_devices.py`.

Cross build: NDK aarch64 (android-35), `-Dgallium-drivers=freedreno,zink
-Dvulkan-drivers=freedreno -Dfreedreno-kmds=kgsl -Dplatforms=android -Dandroid-stub=true
-Degl=enabled -Dgles2=enabled -Dgles1=enabled -Dglx=disabled -Dgbm=disabled
-Dlibunwind=disabled -Dllvm=disabled`. Issues hit and fixed: glslang >= 12.2 (built
host glslang 16.2 from AOSP `external/glslang`), `-Wno-c++11-narrowing` for the newer
NDK clang, `-DFD_BO_NO_HARDPIN=1` for the freedreno a6xx code, static aarch64 `libdrm.a`
built from AOSP `external/libdrm` for the link, `patchelf --set-rpath '$ORIGIN'` so
`libgallium_dri.so` resolves next to the EGL/GLES shims.

Outcome (in `synk/device/xiaomi/creek/gg/`, committed to `android_device_xiaomi_creek`
`17.0` as `0bf8869`):

- `vendor/lib64/egl/libEGL_freedreno.so`, `libGLESv1_CM_freedreno.so`,
  `libGLESv2_freedreno.so`, `libgallium_dri.so` (18 MB, references `/dev/kgsl-3d0`,
  `FD_FORCE_KGSL`, contains both `freedreno` and `zink` drivers).
- `vendor/lib64/hw/vulkan.freedreno.so` (Turnip, exports `HMI`, 10.5 MB).
- `vendor/etc/vulkan/icd.d/freedreno_icd.aarch64.json`.
- New switch `TARGET_GFX_DRIVER=freedreno` in `device.mk` sets both
  `ro.hardware.egl=freedreno` and `ro.hardware.vulkan=freedreno` and copies the libs;
  the default stays the stock Adreno blob set (`ro.hardware.egl=adreno`,
  `ro.hardware.vulkan=adreno`). SELinux file_contexts added for all five libs.

So GL/GLES now targets freedreno (with zink as a fallback Gallium driver) instead of
Zink-on-Turnip only. This is **compile-verified, not boot- or GPU-verified**: no phone
was attached, so nothing has run on hardware yet.

## 7. Practical route to a working Mesa stack today

Userspace only, no kernel change:

```bash
meson setup build --cross-file android-aarch64.ini \
  -Dfreedreno-kmds=msm,kgsl -Dvulkan-drivers=freedreno \
  -Dgallium-drivers=zink -Dplatforms=android -Dandroid-stub=true \
  -Degl=enabled -Dgles2=enabled -Dgles1=disabled -Dbuildtype=release
ninja -C build
```

- Turnip (`libvulkan_freedreno.so`, ICD `freedreno_icd.aarch64.json`) on `/dev/kgsl-3d0`:
  Vulkan 1.4 on Adreno 610, `VK_KHR_external_semaphore_fd`/`dma_buf` through KGSL.
- GL/GLES through Zink on Turnip (env `MESA_LOADER_DRIVER_OVERRIDE=zink` or the app choosing
  zink); this is the supported GL path on KGSL.
- EGL via `libEGL_mesa.so` with the zink GLES2 driver; GBM is not available on KGSL
  (the Android HWC/SurfaceFlinger path is what allocates buffers, not GBM).

This matches the public state of Turnip-on-KGSL for Adreno 6xx: Vulkan works, Freedreno
Gallium does not exist for KGSL, and GL/ES is Zink.
