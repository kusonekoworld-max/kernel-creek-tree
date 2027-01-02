#!/bin/bash
# FirstKernel 6.18 for sapphire/sapphiren: full build + AnyKernel3 zip.
#
#   WS_ROOT          kernel_platform/ (default: two levels above this script)
#   VARIANT          kowsu (default) | ksunext | sukisu | ksu | bakasu | noksu
#   STAGE            all (default) | gki | modules   (split for GitHub runners)
#   LTO_MODE         thin (default) | full | none
#   LOCALVERSION     default: the tree's (-FirstKernel)
#   SUKISU_REF KSUNEXT_REF KSU_REF BAKASU_REF   branch/tag/commit (default: pinned below)
#   KOWSU_REF        KowSU (KOWX712/KernelSU) branch/tag/commit (default: pinned below)
#   CLANG_BIN KBUILD_TOOLS_BIN MAKE43_BIN   toolchain (see .github/actions)
set -euo pipefail
WS_ROOT="${WS_ROOT:-$(cd "$(dirname "$0")/../.." && pwd)}"
CI_ROOT="$WS_ROOT/ci"; SAPP="$CI_ROOT/sapphire"
export WS_ROOT CI_ROOT
export VARIANT="${VARIANT:-kowsu}" STAGE="${STAGE:-all}" LTO_MODE="${LTO_MODE:-thin}"
export BUILD_JOBS="${BUILD_JOBS:-$(nproc)}"
export PATH="$CLANG_BIN:$KBUILD_TOOLS_BIN:$MAKE43_BIN:$PATH"
[ -n "${LOCALVERSION:-}" ] && export LOCALVERSION
COMMON=$WS_ROOT/common SOC=$WS_ROOT/soc OUT=$WS_ROOT/out-gki V=$WS_ROOT/vendor
J=$BUILD_JOBS

# ---- KernelSU source: KowSU, SukiSU-Ultra, or the tree's BakaSU stub for noksu
# This tree exports security_*_with_policy() (added for BakaSU's SELinux hiding); KowSU and SukiSU
# keep static copies with the same names, so give their copies names of their own.
rename_policy_helpers(){
  [ -f "$1" ] || return 0	# BakaSU: another layout, made for these exports
  grep -q "security_context_to_sid_with_policy" "$COMMON/security/selinux/include/security.h" || return 0
  sed -i -E 's/\b(security_(context_to_sid|sid_to_context|compute_av_user)_with_policy)\b/ksu_\1/g' "$1"
}
if [ "$VARIANT" = kowsu ]; then
  # Pinned: the commit manager 3.3.2-47 (32814) is built from.
  KOWSU_REF="${KOWSU_REF:-3bc5c7c93bf6280c4af1d112291b6569ef272ed5}"
  KS=$WS_ROOT/KowSU
  if [ ! -d "$KS/kernel" ]; then
    git init -q "$KS"
    git -C "$KS" remote add origin https://github.com/KOWX712/KernelSU.git
    # full history of that commit: the driver's version number is its commit count
    git -C "$KS" fetch -q origin "$KOWSU_REF"
    git -C "$KS" checkout -q FETCH_HEAD
  fi
  echo "KowSU $(git -C "$KS" log -1 --format=%h), version $((30000 + $(git -C "$KS" rev-list --count HEAD)))"
  rename_policy_helpers "$KS/kernel/feature/selinux_hide.c"
  export BAKASU="$KS"
fi
# Pinned to the newest source whose KERNEL_SU_UAPI_VERSION equals that of the published manager app
# (KernelSU-Next v3.4.2: 5, SukiSU v3.0.0: 6, KernelSU v3.3.2 and BakaSU v1.0.0: 7). With another
# number the app asks for a kernel or app update and stays limited, so move these with the apps.
# The full history is needed, the drivers derive their version number from it.
clone_ksu(){ # directory url ref
  if [ ! -d "$1/kernel" ]; then
    git clone -q "$2" "$1"
    git -C "$1" checkout -q "$3"
  fi
  echo "$VARIANT: $(git -C "$1" describe --tags --always) ($(git -C "$1" log -1 --format=%h))"
  rename_policy_helpers "$1/kernel/feature/selinux_hide.c"
  export BAKASU="$1"
}
case "$VARIANT" in
  sukisu)  clone_ksu "$WS_ROOT/SukiSU-Ultra" https://github.com/SukiSU-Ultra/SukiSU-Ultra.git "${SUKISU_REF:-7e519ec26}" ;;
  ksunext) clone_ksu "$WS_ROOT/KernelSU-Next" https://github.com/KernelSU-Next/KernelSU-Next.git "${KSUNEXT_REF:-v3.4.2}" ;;
  ksu)     clone_ksu "$WS_ROOT/KernelSU" https://github.com/tiann/KernelSU.git "${KSU_REF:-a3958a6a5}" ;;
  # with SUSFS; the tree's own copy (BakaSU/, 2026-12-04) is only the stub of noksu
  bakasu)  clone_ksu "$WS_ROOT/BakaSU-src" https://github.com/Baka-SU/BakaSU.git "${BAKASU_REF:-177b0144}" ;;
esac

# ---- GKI + soc + techpacks (the port's pipeline); its tapas zip is skipped
SKIP_TAPAS_PACKAGE=1 bash "$CI_ROOT/scripts/build_all_ci.sh"
[ "$STAGE" = gki ] && exit 0

PAYLOAD=$WS_ROOT/payload_mods LOGDIR=$WS_ROOT/logs TP=$WS_ROOT/qcom-modules/vendor/qcom/opensource
ASSETS=$CI_ROOT/assets
TP_UFLAGS=$(grep '^TP_UFLAGS=' "$CI_ROOT/scripts/build_all_ci.sh" | cut -d'"' -f2)
eval "$(grep '^MMINC=' "$CI_ROOT/scripts/build_all_ci.sh")"
EI=""; for i in $MMINC; do EI="$EI -I$i"; done
K="make -C $COMMON O=$OUT ARCH=arm64 LLVM=1 LLVM_IAS=1 -j$J KBUILD_BUILD_USER=root KBUILD_BUILD_HOST=sanketrohilla"
syms_except(){ local s r="$SOC/Module.symvers"; for s in "$LOGDIR"/*.symvers; do [ "$(basename "$s")" = "$1" ] || r="$r $s"; done; echo "$r"; }
step(){ echo "=== sapphire: $* ==="; }

step "sapphire-extra (charger, PD, touch, NFC, vibrator, SPI)"
X=$V/sapphire-extra
$K M=$X SOC=$SOC SX=$X KBUILD_EXTRA_SYMBOLS="$SOC/Module.symvers" \
  KCFLAGS="-Werror=incompatible-function-pointer-types" modules

step "sapphire-auth (battery auth)"
A=$V/sapphire-auth
$K M=$A SOC=$SOC SX=$A KBUILD_EXTRA_SYMBOLS="$SOC/Module.symvers $X/Module.symvers" \
  KCFLAGS="-Werror=incompatible-function-pointer-types -I$X/include -I$SOC/include -I$SOC/include/uapi -Wno-missing-prototypes -Wno-missing-declarations -Wno-unused-function -Wno-unused-variable -Wno-unused-but-set-variable -Wno-error -Wno-format -Wno-strict-prototypes -Wno-format-insufficient-args" \
  modules

step "sapphire-camera"
C=$V/sapphire-camera
$K M=$C modules KERNEL_SRC=$COMMON KERNEL_ROOT=$COMMON CONFIG_ARCH_KHAJE=y \
  KBUILD_EXTRA_SYMBOLS="$(syms_except camera.symvers)" \
  NOSTDINC_FLAGS="-nostdinc -I$SOC/include -I$SOC/include/uapi -I$TP/securemsm-kernel/include -I$TP/securemsm-kernel/include/linux" \
  KCFLAGS="-Wno-error -include $ASSETS/tp-autoconf.h $TP_UFLAGS -DCONFIG_ARCH_KHAJE=1 -DCONFIG_ARCH_BENGAL=1" \
  CAMERA_KERNEL_ROOT=$C MODNAME=camera CONFIG_ARCH_BENGAL=y

step "sapphire-audio"
AU=$V/sapphire-audio
$K M=$AU modules KERNEL_SRC=$COMMON KERNEL_ROOT=$COMMON CONFIG_ARCH_KHAJE=y \
  KBUILD_EXTRA_SYMBOLS="$(syms_except audio.symvers)" \
  NOSTDINC_FLAGS="-nostdinc -I$SOC/include -I$SOC/include/uapi $EI" \
  KCFLAGS="-Wno-error -include $ASSETS/tp-autoconf.h $TP_UFLAGS -DCONFIG_ARCH_KHAJE=1" \
  AUDIO_ROOT=$AU MODNAME=audio_dlkm

step "sapphire-ipa (mobile data)"
I=$V/sapphire-ipa
$K M=$I IPA_ROOT=$I modules KERNEL_SRC=$COMMON KERNEL_ROOT=$COMMON CONFIG_ARCH_KHAJE=y \
  KBUILD_EXTRA_SYMBOLS="$(syms_except audio.symvers)" \
  NOSTDINC_FLAGS="-nostdinc -I$I/include -I$I/include/uapi -I$SOC/include -I$SOC/include/uapi $EI" \
  KCFLAGS="-Wno-error -include $ASSETS/tp-autoconf.h $TP_UFLAGS -DCONFIG_ARCH_KHAJE=1"

# sapphire modules win over the tapas ones of the same name
cp -f $X/*.ko $A/*.ko $C/camera.ko "$PAYLOAD/"
find $AU $I -name '*.ko' -exec cp -f {} "$PAYLOAD/" \;
rm -f "$PAYLOAD/msm_poweroff.ko"
for k in "$PAYLOAD"/*.ko; do
  vm=$(modinfo -F vermagic "$k" 2>/dev/null || true)
  [ "${vm%% *}" = "$(cat $OUT/include/config/kernel.release)" ] || { echo "FAIL vermagic $k: $vm" >&2; exit 1; }
done

step "stage 1 (vendor_boot) + vendor_dlkm"
W=$WS_ROOT/out-sapphire; rm -rf "$W"; mkdir -p "$W"
AS=$W/assets; cp -a "$ASSETS" "$AS"
for l in "$AS/stage1_modules.load" "$AS/stage1_modules.load.recovery"; do
  grep -vxE "onewire_gpio.ko|batt-ds28e16.ko" "$l" > "$l.t"; mv "$l.t" "$l"
done
rm -rf "$AS/vendor_dlkm_etc"; cp -a "$SAPP/vendor_dlkm_etc" "$AS/vendor_dlkm_etc"
grep -h "^blocklist" "$SAPP/device_vendor_dlkm.blocklist" >> "$AS/modules.blocklist" || true
for m in $(cat "$SAPP/vendor_dlkm.blocklist"); do echo "blocklist $m" >> "$AS/modules.blocklist"; done
COMMONARGS=(--kout "$OUT" --soc "$SOC" --payload "$PAYLOAD" --tpmods "$WS_ROOT/tpmods"
  --qcom-mods "$WS_ROOT/qcom-modules" --vendor-dir "$V" --assets "$AS"
  --strip "$(command -v llvm-strip)" --check-modules "$CI_ROOT/scripts/check_modules.py")
python3 "$CI_ROOT/scripts/build_stage1_ci.py" "${COMMONARGS[@]}" --out-tar "$W/stage1_modules.tar.gz"
python3 "$CI_ROOT/scripts/build_vendor_dlkm_ci.py" "${COMMONARGS[@]}" \
  --mkfs-erofs "$(command -v mkfs.erofs)" --fsck-erofs "$(command -v fsck.erofs)" \
  --out-img "$W/vendor_dlkm.img"

step "AnyKernel3 zip"
KREL=$(cat "$OUT/include/config/kernel.release")
case "$VARIANT" in kowsu) VL="KowSU" ;; sukisu) VL="SukiSU-Ultra" ;; ksunext) VL="KernelSU-Next" ;; ksu) VL="KernelSU" ;; bakasu) VL="BakaSU" ;; *) VL="NoKSU" ;; esac
AK=$W/ak3; cp -a "$CI_ROOT/ak3_template" "$AK"; rm -rf "$AK/boot-files" "$AK/banner"
cp -f "$SAPP/anykernel.sh" "$AK/anykernel.sh"
sed -i "s|^kernel\.string=.*|kernel.string=${KREL} (${VL}) for sapphire|" "$AK/anykernel.sh"
cp -f "$OUT/arch/arm64/boot/Image" "$W/stage1_modules.tar.gz" "$W/vendor_dlkm.img" "$AK/"
printf '%s\n' "========================================" "  ${KREL}" "  ${VL} - Redmi Note 13 4G (sapphire/sapphiren)" "========================================" > "$AK/banner"
OUTD=$WS_ROOT/out-release; mkdir -p "$OUTD"
ZIP="FirstKernel-${KREL%%-*}-${VL}-sapphire-$(date -u +%Y%m%d).zip"
rm -f "$OUTD/$ZIP"; (cd "$AK" && zip -qr9 "$OUTD/$ZIP" . -x '*.git*')
(cd "$OUTD" && sha256sum "$ZIP" | tee -a SHA256SUMS)
echo "=== DONE: $OUTD/$ZIP ==="
