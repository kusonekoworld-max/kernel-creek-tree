# `creek-oss`: the branch with the sources in it

`main` is the reproducible manifest (pins + delta + scripts). This branch vendors the trees, so
you can read and build the whole device kernel without fetching anything:

```
src/
  kernel                  Linux 5.15.227 + the Xiaomi BSP delta (the project's tree)
  device-tree             Xiaomi's creek devicetree
  build                   Xiaomi's kernel_build
  camera-kernel           QC camera kernel (camera.ko builds)
  audio-kernel            QC audio kernel (34 modules build)
  data-kernel             QC data kernel
  display-drivers         msm_drm, with Xiaomi's mi_disp from other public MiCode branches
  dt-display, dt-camera   proprietary devicetrees
  securemsm-kernel        TEE/crypto: all 8 modules build
  graphics-kernel         msm_kgsl.ko builds (GPU)
  dataipa, datarmnet      IPA / rmnet sources
  mmrm-driver, video-clo, kgsl-clo, bt-kernel, touch, xiaomi-hw
```

Not vendored, pinned in `manifest/components.tsv` instead: **wlan** (1.6 GB, of which 1.4 GB is
Qualcomm's fw-api headers). Clone it from the fork at the pinned SHA when you need it.

Build: `scripts/build.sh` for the kernel, then `scripts/build-modules.sh` for the external modules (it holds every variable they need).
Wi-Fi: put MiCode `vendor_qcom_opensource_wlan` @ `8643417d5940684890bcbafb8804d6cdc2d8744b` in `src/wlan-src`; it builds unmodified.

## No prebuilt modules

`prebuilts/` is empty: every one of the device's 363 modules builds from source. **What "match" means:** same code, data, imports, export checksums and symbol names as the stock file when built with the vendor's settings
(5.15.167, ThinLTO, clang r450784e), checked by `scripts/gate.py`. It is not a boot test: **no module of this set has run on a phone yet.**

Two differ from stock on purpose (`msm_kgsl`, `ufs_qcom`), see `README.md`. The flashable package is described in `docs/anykernel3.md`.

The only configuration that has booted is the older one of 2026-12-18 (225 own + 42 stock modules, stock `msm_kgsl`).
