# OSS reconstruction — module inventory (2026-12-22)

Device module set: 363 unique names (vendor_dlkm 267 + vendor_boot ramdisk 301,
deduplicated). Every one is covered today:

- 317+ built from source (kernel 284 in-tree modules + the reconstructions below
  + audio 34 + camera 1 + wlan platform 6 + BT 3 + video 1 + xiaomi-hw 13 +
  touch 2 + wlan 1)
- stock-only blobs: msm_drm, msm_kgsl, td4376_spi, lct_tp, and the full-variant
  mi_memory (the AGNi small variant is source-built)

## Classification

| status | modules |
|---|---|
| source-built this session (26) | btpower, bt_fm_slim, radio-i2c-rtc6226-qca, icnss2, cnss_nl, cnss_prealloc, cnss_utils, wlan_firmware_service, cnss_plat_ipc_qmi_svc, msm_video, xiaomi_tp, nt36672s_spi, hardwareinfo, bootinfo, swinfo, gsim, millet_core, millet_hs, millet_pkg, millet_sig, millet_binder, millet_oem_cgroup, binder_gki, mi_thermal_interface, mi_memory, qca_cld3_wlan |
| previously source-built | kernel (284), audio (34), camera (1), securemsm (8), graphics (1, donor), mmrm (2), dataipa (5), datarmnet (3), touch-panel drivers, fingerprint drivers, etc. |
| stock-only (5) | msm_drm, msm_kgsl, td4376_spi, lct_tp, mi_memory-full |
| blocked | msm_drm (msm/mi_disp never published), msm_kgsl (donor crashes SF), td4376_spi/lct_tp (no public source) |

## Confidence

- HIGH: BT 3, wlan platform 6, msm_video (same-SoC vendor source, caps match),
  hardwareinfo, bootinfo, swinfo, gsim, millet_oem_cgroup
- MEDIUM: xiaomi_tp (17/39 by name + mievent matches), millet family (core
  ported, extra modules from dada), binder_gki (ported), mi_thermal_interface
  (53/98), mi_memory (small variant), nt36672s_spi (newer gen, correct
  compatible), qca_cld3_wlan (0 CRC mismatches, adrastea profile)
- BLOCKED: msm_drm, msm_kgsl, td4376_spi, lct_tp
