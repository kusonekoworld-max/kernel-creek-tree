# AnyKernel3 zip and the vendor_dlkm erofs image

Final zip: `creek-5.15.227-erofs2-AnyKernel3-20261218.zip`
sha256 `700f550af5eaf1fa951e4aea53337829ee98a6f9230d85b8764df375424f15f7` (release asset).

Contents:
```
Image                   5.15.227, Full LTO + CFI, sha256 34ab1b197c2e…
vendor_dlkm.img         erofs, 267 modules, all ours, with stock's load lists
anykernel.sh            creek devicecheck, BLOCK=boot, A/B, do.modules=0
```

## Install path

creek's boot.img has no ramdisk, so the zip uses `split_boot` → `flash_boot` (never
`dump_boot`). After the boot flash it calls `flash_generic vendor_dlkm`; AK3 points that
at `vendor_dlkm.img` at the zip root and uses `httools` for AVB and `lptools` for the
logical partition.

## Why an erofs image and not loose .ko files

On the phone `/vendor_dlkm` is a read-only erofs logical partition (dm-6) and
`/vendor/lib/modules` is a symlink into it. A recovery push cannot write there, so the
modules ship as a partition image. The image is built with the ROM's own options from
`BoardConfig.mk`:

```
mkfs.erofs -zlz4hc,9 -C16384 -b4096 -E legacy-compress --all-root \
  --mount-point=/vendor_dlkm --file-contexts=file_contexts vendor_dlkm.img vdimg/
```

SELinux labels (read from the device): modules `u:object_r:vendor_file:s0`,
etc `u:object_r:vendor_configs_file:s0`.

## Which modules are ours vs stock

All 267 names in `vendor_dlkm` are built here. The `vendor_boot` ramdisk is not flashed: its 98 early modules stay stock, so every import across that
border must have stock's checksum. `make-vendor-dlkm.sh -b <stock vendor_boot modules>` checks it.
For a staged test, `-r "millet_core millet_pkg" -s <stock vendor_dlkm modules>` takes only the named modules from our build.

**What "match" means:** same code, data, imports, export checksums and symbol names as the stock file when built with the vendor's settings
(5.15.167, ThinLTO, clang r450784e), checked by `scripts/gate.py`. The full set has booted on the phone.

## Status

**BOOTS.** The 5.15.227-Moi-de-Croix kernel with the full 363-module source build (display,
touch and GPU from source) boots to the home screen.

- Recovery boot is clean (display, touch, camera probe).
- The older donor `msm_kgsl.ko` stalled at the MI logo (`surfaceflinger` SIGSEGV in
  `libGLESv2_adreno.so`); the current `msm_kgsl` source (CodeLinaro `eae721e42a32` +
  Xiaomi's changes) boots.
- Battery, thermal and SoC behaviour are unmeasured.
