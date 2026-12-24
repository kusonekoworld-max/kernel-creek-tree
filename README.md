# creek-oss — Linux 5.15.227 for POCO M7 4G / Redmi 15 4G

**Xiaomi `creek`** (POCO M7 4G / Redmi 15 4G, Snapdragon 685 / SM6225 "khaje") kernel and
module set, brought to **Linux 5.15.227** (ACK `android13-5.15-lts`).

**Every one of the device's 363 stock modules now builds from source and matches the stock
binary**, except two that differ on purpose (see below). Earlier builds booted to the home
screen on Evolution X 17.0 (2026-12-18), but that was the 225-own + 42-stock-module set; the
full 363-module set, `msm_kgsl` and `msm_drm` included, has not been boot-tested yet.

```
kernel name        5.15.227-Moi-de-Croix
Image              Full LTO + CFI (sha256 and size: config/artefacts.txt, release notes)
module_layout      0x0222dd63 (matches stock, so every stock module loads)
modules            363 device names, all built from source here
                   (staged test needed; see "Testing on the phone")
```

## Build it yourself

```bash
git clone -b creek-oss https://github.com/kusonekoworld-max/kernel-creek-tree creek-oss
cd creek-oss
mkdir -p toolchains/clang-r450784e   # Android clang 14.0.7, the compiler stock was built with
curl -sSfL "$(sed -n 's/^CLANG_URL=//p' manifest/toolchain.txt)" | tar -xz -C toolchains/clang-r450784e
git init -q src/wlan-src   # Wi-Fi source is pinned, not vendored (1.6 GB)
git -C src/wlan-src fetch --depth 1 https://github.com/MiCode/vendor_qcom_opensource_wlan 8643417d5940684890bcbafb8804d6cdc2d8744b
git -C src/wlan-src checkout -q FETCH_HEAD
./scripts/build.sh "$PWD/src/kernel" "$PWD/out"   # Image + in-tree modules, with hard gates (VARIANT=vanilla|ksunext, LTO=full|thin); the Full LTO link needs more than 14 GB of RAM
./scripts/build-modules.sh -o "$PWD/out"          # the external modules; stops with an error if one fails
MKFS=<mkfs.erofs with --file-contexts> ./scripts/make-vendor-dlkm.sh -k out -o out/vendor_dlkm.img   # 267 modules, stock load lists
./scripts/package.sh "$PWD/out" full "$PWD/out/vendor_dlkm.img"   # AnyKernel3 zip (or: ... image, Image only)
```

Or let GitHub do it: **Actions → build creek kernel → Run workflow**, pick

- **variant**: `vanilla` (no root) or `ksunext` (KernelSU-Next + SusFS), and
- **output**: `anykernel` (flashable zip with the 267-module erofs vendor_dlkm) or `image`
  (Image only, the ROM keeps its own modules).

No server needed — the build runs on GitHub's runners.

## What is in the repo

```
manifest/components.tsv   every component pinned: fork, branch, SHA, upstream fallback
manifest/toolchain.txt    clang-r450784e (Android clang 14.0.7, build 8508608) + URL
patches/kernel/           the BSP delta as a patch (8.2 MB gz, 6,564 files, byte-verified)
patches/kernel/10-bore…   BORE 7.0.0 (KABI-safe: ANDROID_KABI_USE on sched_entity)
config/                   the exact .config the artefact was built from + gates
scripts/                  fetch · patch · build · build-modules · gate · check-imports · verify · package · make-vendor-dlkm
src/                      the vendored sources (16 trees, see below)
.github/workflows/build.yml  the CI build (variant × output)
```

### src/ — the vendored trees

```
kernel            Linux 5.15.227 + Xiaomi BSP delta + BORE + gap-closure fixes
device-tree       Xiaomi's creek devicetree
build             Xiaomi kernel_build
camera-kernel     camera.ko
audio-kernel      34 modules
data-kernel       dt-display, dt-camera
display-drivers   msm_drm, with Xiaomi's msm/mi_disp from the public kunzite and zephyr branches
securemsm-kernel  TEE/crypto: qseecom, smcinvoke, tz_log, qce50, qcedev, qcrypto, qrng, hdcp
kgsl-clo          msm_kgsl (CodeLinaro eae721e42a32 + Xiaomi's changes); graphics-kernel* are older copies, unused
dataipa           IPA: ipam, ipanetm, ipa_clientsm, rndisipam, gsim
datarmnet(+ext)   rmnet_core, rmnet_ctl, rmnet_wlan
mmrm-driver       msm-mmrm, mmrm_test_module
video-clo         msm_video (CodeLinaro fb2e3be32595 + Xiaomi's changes); video-driver* are older copies, unused
nt36xxx-spi, td4376-spi, touchscreen, xiaomi-touch   touch
bt-kernel         btpower, bt_fm_slim, radio-i2c-rtc6226-qca
xiaomi-hw         bootinfo, hardwareinfo, swinfo
vendor/qcom/opensource/   symlinks the kernel tree's techpack links resolve through
wlan-platform     symlink to the pinned wlan platform tree (cnss2/icnss2/… — not vendored)
```

**wlan** itself (1.6 GB, 1.4 GB of it Qualcomm's fw-api headers) is pinned in
`manifest/components.tsv`, not vendored: clone it from the fork when you need to rebuild
`wlan.ko`.

## The modules: 363 of 363 from source

A normal boot loads 98 modules from the `vendor_boot` ramdisk and 267 from `vendor_dlkm`. All
363 have source here; 361 match the stock binary and two differ on purpose:

| module | difference |
|---|---|
| `msm_kgsl` | Qualcomm's fix `4b31b129` in two functions: stock returns with the hardware lock held and can write past its buffer |
| `ufs_qcom` | firmware list: stock gives one 128 GB chip the 256 GB image (`need_update_k`) |

**What "match" means:** same code, data, imports, export checksums and symbol names as the stock file when built with the vendor's settings
(5.15.167, ThinLTO, clang r450784e), checked by `scripts/gate.py`. It is not a boot test: **no module of this set has run on a phone yet.**

An earlier `msm_kgsl` built from another donor crashed `surfaceflinger`; the current source is a different one (CodeLinaro `eae721e42a32`),
and it is untested. `ufs_qcom` can write new firmware into the storage chip at boot, as stock does. Its five firmware images are vendor binaries, not source.
The flashable zip never writes `vendor_boot`, so the storage, `miev`, `bootinfo`, `swinfo`, `binder_prio` and `mi_thermal_interface` modules on the phone stay stock.

The 45 modules that match the stock binary only in the 5.15.167 lane are audited: the only differing inputs are upstream 5.15.227 files and
options new in that kernel, five harmless compile fixes, and the BORE lines (off in this lane). No fork logic is involved.

## Testing on the phone

Stock and our modules can be mixed freely (0 wrong or missing imports in every combination, on both the stock 5.15.194 kernel and ours).
Stock `boot`, `vendor_boot` and `vendor_dlkm` images and a full data backup must be at hand first. Staged `vendor_dlkm.img`:

```bash
S=<stock306>; export MKFS=<mkfs.erofs with --file-contexts>
./scripts/make-vendor-dlkm.sh -k out -m <our .ko dir> -s $S/vendor_dlkm/lib/modules -b $S/vendor_boot/rd/lib/modules \
  -r "millet_core millet_pkg" -o stage1.img
```

| stage | modules | where |
|---|---|---|
| 1 | `millet_*`, `millet_binder`, `binder_gki`, event reporting | `vendor_dlkm` |
| 2 | charging and thermal | `vendor_dlkm` |
| 3 | touch, `msm_drm`, `msm_kgsl` (alone: an older donor build crashed) | `vendor_dlkm` |
| 4 | `miev`, `bootinfo`, `swinfo`, `binder_prio`, `mi_thermal_interface` | only in `vendor_boot` |
| 5 | `ufs_qcom` + `ufshcd-crypto-qti` + `mi_memory`, last and alone | **only in `vendor_boot`** |

Before stage 5, check the storage chip name and firmware version against the list in `src/kernel/drivers/scsi/mi_ufs/ffu/`: if it is listed,
the driver may flash the chip at boot. Stages 4 and 5 need a new `vendor_boot` image that nothing here builds yet.

## The gates (why the numbers can be believed)

`build.sh` refuses to produce a kernel unless:

```
CONFIG_CC_IS_CLANG=y     CONFIG_LTO_CLANG_FULL=y     CONFIG_CFI_CLANG=y
module_layout == 0x0222dd63
```

`make-vendor-dlkm.sh` refuses an image with a missing module, a wrong or missing import (`check-imports.py`, which first proves
it can see both faults) or a dependency that stock's load lists do not have. The version before 2026-12-24 saw only 101 of the
2,719 export checksums and left out `modules.load`.

`gate.py` compares built modules with the stock files, after damaging stock modules on purpose to prove it notices.

The provenance path (`patch.sh`) applies the BSP delta to a pristine ACK 5.15.227 and
byte-compares the result with the published fork: **71,435 files, 0 differ**.

## The gap-closure: the last 65 sourceless modules source-built

The `gap-closure` work (merged from `riza220201/kernel-creek-gap-closure`) turns the last
sourceless modules into source builds, with the 5.15.227 API adaptations each needed. 27 were
done first; the closing 38 (`mi_disp` / `msm_drm`, `msm_kgsl`, `msm_video`, the `millet_*`
family, `xiaomi_tp`, `lct_tp`, `nt36672s_spi`, `td4376_spi`, `mi_memory`, `ufs_qcom`,
`ufshcd-crypto-qti`, `bt-kernel`, `xiaomi-hw`, `binder_gki`, the event reports and the rest)
follow the same method: find the exact public version, disassemble the stock module, adapt it,
then the gate.

| tree | modules | adaptations |
|---|---|---|
| `kernel/clk/qcom` | `dispcc-*`, `gpucc-*` (3+3) | BSP gdsc/common restored so the genksyms CRCs of `struct qcom_cc_desc` exports match stock (122/122) |
| `mmrm-driver` | `msm-mmrm`, `mmrm_test_module` | platform remove callback returns int (5.15 API) |
| `dataipa` | `ipam`, `ipa_clientsm`, `ipanetm`, `rndisipam`, `gsim` | trace `__assign_str` 2-arg, `class_create(THIS_MODULE,)`, `hrtimer_setup` split, int remove callbacks, KHAJE config split from SCUBA |
| `datarmnet`/`datarmnet-ext` | `rmnet_core`, `rmnet_ctl`, `rmnet_wlan` | `rtnl_link_ops` signature, 4-arg `skb_append_pagefrags`, `del_timer`, `atomic_long_inc`, 2-arg `__assign_str` |
| `securemsm-kernel` | `qseecom`, `smcinvoke`, `qrng`, `qce50`, `qcedev-mod`, `qcrypto-msm`, `tz_log`, `hdcp_qseecom` | `SSG_MODULE_ROOT` + the vendor symlink chain |
| `video-driver` | `msm_video` | `iosys_map`→`dma_buf_map`, V4L2 ctrl which-guards, `vb2_get_num_buffers`, `MODULE_IMPORT_NS(DMA_BUF)` |
| `wlan platform` | `cnss_nl`, `cnss_prealloc`, `cnss_utils`, `wlan_firmware_service`, `icnss2` | `CONFIG_ICNSS2_QMI=y` + `CONFIG_CNSS2_QMI=y` (QMI-less stubs collide with real prototypes) |

## BORE scheduler

BORE 7.0.0 (firelzrd) is applied by the build, from
`patches/kernel/10-bore-7.0.0-515-kabi.patch`: the burst state lives in `sched_entity`'s
GKI KABI-reserved slots via `ANDROID_KABI_USE`, so `module_layout` and every vendor CRC
stay stock. Runtime toggle: `kernel.sched_bore`.

## KernelSU-Next (optional variant)

`variant: ksunext` in the Actions workflow builds KernelSU-Next ("Wild" pershoot
`dev-susfs`, pinned at `54f1011f`, version 33553) with SusFS v2.4.0 (simonpunk
`gki-android13-5.15` @ `9da0b0e` + the 5.15.227 re-anchor `3b42fbea`). The manager pairing
rule applies: pin the kernel-side commit to the same commit the distributed manager is
built from.

## Flashing

AnyKernel3 zip, in OrangeFox (or any recovery that mounts real block devices), A/B aware:

- `image` output: swaps only the `Image`; every vendor module stays stock.
- `anykernel` output: swaps the `Image` **and** flashes the erofs `vendor_dlkm.img`
  (267 modules) via `flash_generic vendor_dlkm`.

creek's `boot.img` has no ramdisk (`RAMDISK_SZ=0`), so the install path is
`split_boot` → `flash_boot`, never `dump_boot`.

## Status

| | |
|---|---|
| boot | earlier set (225 own + 42 stock modules): Evolution X 17.0 → home screen (2026-12-18) |
| this set (363 modules, `msm_drm` + `msm_kgsl` from source) | not boot-tested |
| `Image` | Full LTO + CFI, sha256 and size in the release notes |
| module_layout | `0x0222dd63` (= stock) |
| device coverage | 363 of 363 module names build from source (not boot-tested) |
| module gate | 361 match the stock binary, 2 differ on purpose (`msm_kgsl`, `ufs_qcom`) |
| kernel name | `5.15.227-Moi-de-Croix` |

## Credits

- **riza220201** — the gap-closure work: the 27 modules now source-built, the kernel
  patches (BORE, ntsync, Reflex, ADIOS, BBRv3, creek_balance, kcompressd, le9uo, DS4
  clones), the KernelSU-Next + SusFS recipe, and the OrangeFox device tree this project
  flashes with. https://github.com/riza220201
- **MiCode / Xiaomi** — the `creek-v-oss` kernel drop and device trees (GPL-2.0)
- **Qualcomm** — the SM6225 kernel and techpack sources (GPL-2.0)
- **osm0sis** — AnyKernel3
- **HexaUnion** — the `redmi_creek_dump` firmware dump the stock modules come from

## Licence

The kernel and vendor trees keep their own licences (GPL-2.0; wlan is dual BSD/GPL). The
five storage firmware images in `src/kernel/drivers/scsi/mi_ufs/ffu/` were taken from the stock module: vendor binaries without a public licence.
