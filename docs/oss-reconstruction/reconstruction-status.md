> **Historical record (2026-12-22).** This documents the stage when 26 modules were
> reconstructed from stock binaries. Since 2026-12-24 all 363 modules build from
> public source (see `README.md`); this file is kept as project history.

# OSS Module Reconstruction — creek 5.15.227

Status: 2026-12-22, session `a007ee991` on `creek-oss`.

## What changed

26 modules that were shipped as stock blobs (`prebuilts/` + stock vendor_dlkm
entries) now build from source against our 5.15.227-Moi-de-Croix kernel. Every
one carries `module_layout 0x0222dd63` and passes the CRC gate (0 mismatches
against our kernel `out/Module.symvers` and the wlan platform symvers).

| module | source tree | evidence |
|---|---|---|
| btpower | sm6225-modules bt-kernel | 21/27 stock fns by name; rest = kCFI hash-suffixed copies + module boilerplate; has bt_aop_send_msg + perisec_cnss_bt_hw_disable_check |
| bt_fm_slim | sm6225-modules bt-kernel | 31/53 by name, only boilerplate gaps |
| radio-i2c-rtc6226-qca | sm6225-modules bt-kernel | 51/69 by name, only boilerplate gaps |
| icnss2 | sm6225-modules wlan/platform | full vendor source, built clean |
| cnss_nl | sm6225-modules wlan/platform | full vendor source |
| cnss_prealloc | sm6225-modules wlan/platform | full vendor source |
| cnss_utils | sm6225-modules wlan/platform | full vendor source |
| wlan_firmware_service | sm6225-modules wlan/platform | full vendor source |
| cnss_plat_ipc_qmi_svc | sm6225-modules wlan/platform | full vendor source |
| msm_video | sm6225-modules video-driver | pure QC source; khaje caps match the stock binary (MAX_RT_MBPF 16320, MAX_MBPS 489600); the previous donor had oplus patches with raised caps that broke screen recording |
| xiaomi_tp | marble xiaomi_touch.c + dada mievent block | 5.15 char-dev variant; 17/39 stock fns by name + 5 cdev_tevent imports match |
| nt36672s_spi | sm6225 nt36xxx SPI | compatible string `novatek,NVT-ts-spi` matches; built single-TU |
| hardwareinfo | dada ported | 4/4 real functions match (stock extras are kCFI copies) |
| bootinfo | MiCode breeze-u-oss + dada header | conflict markers stripped; builds with the dada bootinfo.h |
| swinfo | MiCode dada-v-oss swinfo_func.c | public source; IKCFG payload extracted from the stock binary and emitted as .byte strings |
| gsim | dada ported | builds clean |
| millet_core/hs/pkg/sig/binder | dada ported | TASK_FROZEN ported to 5.15 frozen(); millet_binder links against millet_core + binder_gki + miev exports |
| millet_oem_cgroup | dada reconstructed | EQUIVALENT per dada's own comparison |
| binder_gki | dada ported | uses our 5.15 kernel binder headers; binder_preset callback ported to the 2-arg 5.15 signature |
| mi_thermal_interface | marble 5.15 version | 53/98 stock fns by name + kCFI copies; 7 fns of the newer revision not present (mi_thermal_notifier API, power_debug, temp_aware) |
| mi_memory | AGNi 5.15 variant | 8/45 fns — the smaller variant; the full erhu variant is blocked on the ufs_stats BSP patch |
| qca_cld3_wlan (name=wlan) | sm6225 qcacld-3.0 | adrastea profile; 402 imports, 0 mismatches |

## How to rebuild

```bash
# BT (needs wlan platform Module.symvers)
make -C src/kernel O=out M=$PWD/src/bt-kernel \
  CONFIG_MSM_BT_POWER=m CONFIG_BTFM_SLIM=m CONFIG_I2C_RTC6226_QCA=m \
  BT_ROOT=$PWD/src/bt-kernel \
  KBUILD_EXTRA_SYMBOLS=$PWD/src/wlan-platform/Module.symvers

# wlan platform (needs the broken-symlink fix: src/wlan-platform ->
#   /absolute/path/to/wlan-src/platform; and the net/cnss_utils.h shim
#   src/wlan-inc/net -> wlan-platform/inc)
make -C src/kernel O=out M=$PWD/src/wlan-platform \
  WLAN_PLATFORM_ROOT=$PWD/src/wlan-platform \
  CONFIG_CNSS_OUT_OF_TREE=y CONFIG_CNSS2=m CONFIG_CNSS2_QMI=y \
  CONFIG_ICNSS2=m CONFIG_ICNSS2_QMI=y CONFIG_CNSS_UTILS=m \
  CONFIG_CNSS_QMI_SVC=m CONFIG_CNSS_PLAT_IPC_QMI_SVC=m \
  CONFIG_CNSS_GENL=m CONFIG_CNSS_PREALLOC=m CONFIG_WCNSS_MEM_PRE_ALLOC=m

# video (needs msm-mmrm symvers)
make -C src/kernel O=out M=$PWD/src/video-driver-vendor \
  VIDEO_ROOT=$PWD/src/video-driver-vendor \
  CONFIG_MSM_VIDC_KHAJE=y CONFIG_ARCH_KHAJE=y \
  KBUILD_EXTRA_SYMBOLS=$PWD/src/mmrm-driver/driver/Module.symvers

# qcacld (170MB tree, not in git; see manifest)
make -C src/kernel O=out M=$PWD/src/wlan-vendor/qcacld-3.0 ... (see 267.sh)
```

## Key traps found this session

1. kbuild **filters command-line `CONFIG_*` variables whose symbol is not in
   the kernel Kconfig**. The wlan defconfig logic (CONFIG_ROME_IF etc.) never
   saw CONFIG_ICNSS2=m. Workaround: non-CONFIG override names wired into the
   Kbuild (`WLAN_ROME_IF`, `WLAN_HIF_SNOC`).
2. Command-line `ccflags-y=...` **replaces** the Kbuild `ccflags-y += INCS`
   for every object, silently removing all include paths. Use `KCFLAGS` or
   patch the Kbuild.
3. `KBUILD_EXTRA_SYMBOLS` with `:` separators breaks modpost's make syntax;
   use spaces.
4. Multi-object modules whose shared state is not `EXPORT_SYMBOL`'d fail
   modpost under LTO (each .o is a separate LTO unit). Fix: single-TU build
   (nt36xxx_spi.c includes all the variant files).
5. `swinfo`'s IKCFG payload must be emitted as **asm string literals**
   (`.byte` lines inside `asm()` are C tokens, not asm).
6. The dada (6.6) sources need porting: TASK_FROZEN → frozen(),
   container_of_const → container_of, 6.6 binder headers → 5.15 kernel
   binder headers, base.h from the kernel tree.
7. Stock modules import `cnss_utils_update_device_type` **unversioned**
   (no CRC recorded), so they load regardless of the provider's CRC.

## Still stock-only

- `msm_drm` — the Xiaomi display layer (`msm/mi_disp` + their DRM patch) was
  never published; the published tree cannot build it in any configuration
  (documented in the display-RE report).
- `msm_kgsl` — the donor build crashes surfaceflinger in
  `libGLESv2_adreno.so` at EGL init (23 tombstones, null deref).
- `td4376_spi` (Omnivision TCM) + `lct_tp` — no public source found; the
  ums9230 td4160 tree is the same driver family but a different panel
  generation (122/239 fns by name).
- `mi_memory` (full variant) — blocked on the ufs_stats/get_ufs_data BSP
  patch in our `ufs-qcom`; the AGNi small variant builds and gates.

## Device safety

All device access this session was read-only (`/proc/modules`, `/proc/kallsyms`,
`dmesg`, `/proc/device-tree` reads, `modinfo` on stock binaries). No flashing,
no sysfs writes, no module loads, no reboots.

## Phase 2 (2026-12-22): stock-only remainder

Built from source on top of the phase-1 tree (33 modules total now build from
source, up from 26). Every module carries vermagic
`5.15.227-Moi-de-Croix`, `module_layout 0x0222dd63`, 0 CRC mismatches against
`out/Module.symvers` unless noted.

| Module | Source | Status | Notes |
|---|---|---|---|
| mi_memory (full) | erhu-w-oss + new kernel-tree UFS BSP patch | BUILD VERIFIED | 33 fns, 52 imports 0 mismatches; needs `get_ufs_data` + `ufs_stats` (patched into ufshcd.c/h, ufs-qcom.h) |
| msm_kgsl (vendor variant) | qcacld vendor tree (graphics-kernel-vendor) | BUILD VERIFIED, RUNTIME UNTESTED | 481 imports 0 mismatches, 2260 fns vs stock 3400; donor crashed surfaceflinger, so this variant is gated and NOT loaded |
| td4376_spi | ums9230 (td4160) touchscreen tree + QCOM glue port | BUILD VERIFIED, RUNTIME UNTESTED | 253 fns, 170 imports 0 mismatches; stock 377 fns; UNISOC glue (send_prox_rawdata stub, panel_event_notifier port, set_lcd_reset_gpio_keep_high no-ops) |
| lct_tp | same ums9230 tree | BUILD VERIFIED, RUNTIME UNTESTED | 35 imports 0 mismatches; stock 24 fns |
| msm_drm | recon layer (36 fns) + published sde/dsi trees | BUILD VERIFIED, PARTIAL | 4587 fns vs stock 6945 (3426 common, 49.3%); 633 imports 0 mismatches; 70 `mi_*` fns; the 36-fn recon layer + [BIN?]/[STUB] bodies mean behavioral equivalence is NOT proven |

### msm_drm specifics
- The 16-object published mi_disp Kbuild list was replaced with the 2 recon
  objects (`mi_disp_layer.o` + `mi_disp_layer_head.o`); the recon layer is the
  source of truth and 292.sh re-copies it over the tree on every build.
- Signature fixes that made it link: `mi_dsi_panel_write_cmd_type(panel, u32)`
  (doze path) vs `mi_dsi_panel_write_cmd_set(panel, struct dsi_panel_cmd_set *)`
  (ESD path); `mi_dsi_panel_parse_sub_timing(void *mi_timing, void *utils)`;
  `mi_dsi_panel_parse_cmd_sets_update(struct dsi_panel *, void *)`;
  `mi_dsi_display_esd_irq_ctrl` returns int; `mi_dsi_display_ramdump_support(void)`;
  `mi_sde_connector_state_get_mi_mode_info(connector_state, struct mi_mode_info *)`;
  `mi_disp_feature_event_notify_by_type(disp_id, event_type, len, payload)`;
  `mi_disp_feature_attach_display(display, disp_id, intf)`.
- `esd_check_enabled` does not exist in the 5.15 `drm_panel_esd_config`
  (Xiaomi BSP addition) — the layer records the enable decision without writing
  it into the core struct. This is a [STUB], not a reconstruction.
- `mi_dsi_display_get_cmdline_panel_info` duplicates dsi_display.c's real
  implementation; the layer copy was removed (dsi_display.c owns it).
- Panel-state/feature macros (PANEL_POWERON_COST, PANEL_STATE_DOZE_HIGH/LOW,
  STATE_NONE, PANEL_STATE_OFF, PANEL_ESD, FEATURE_OFF, DISP_FEATURE_HBM,
  DISP_FEATURE_FLAT_MODE) added to mi_dsi_panel.h; `feature_val` widened to
  `u32 feature_val[4]` because the callers index it by DISP_FEATURE_*.

### Prebuilts
The 4 remaining blobs (msm_drm, msm_kgsl, td4376_spi, lct_tp) can now be
pruned further: msm_drm builds (PARTIAL), msm_kgsl has a gated vendor variant,
td4376_spi/lct_tp build. They stay as prebuilts until runtime-verified.
