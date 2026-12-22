# prebuilts/ — proprietary modules, not source

Empty since 2026-12-22: every module that was previously a stock binary
(msm_drm, msm_kgsl, td4376_spi, lct_tp) now builds from source in `src/`.
None of the source builds is runtime-verified yet (the device is read-only
for this project), so `prebuilts/MANIFEST.tsv` records that state instead of
shipping binaries. If a ROM build needs a guaranteed-bootable msm_drm or
msm_kgsl, use the stock 5.15.167 blobs from the firmware dump until the
source builds are flashed and verified.
