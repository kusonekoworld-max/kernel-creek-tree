#!/bin/bash
# build-modules.sh [-o OUT] [target...] -- build the external (techpack) modules against a finished kernel build.
#
# Prints one status line per target and exits non-zero if any target failed: a failed module is never packaged silently.
# The flags below are the vendor's; without them the result does not match the stock modules:
#   -D__ANDROID_COMMON_KERNEL__            set by Xiaomi's build.config.common for every module
#   KBUILD_MODPOST_WARN=1 on some targets  stock was linked without the other module's symbols (import without CRC)
# LTO mode follows OUT/.config (stock modules are ThinLTO: build the kernel with LTO=thin to compare them with stock).
# Wi-Fi needs src/wlan-src: MiCode vendor_qcom_opensource_wlan @ 8643417d5940684890bcbafb8804d6cdc2d8744b (not vendored: 1.6 GB).
#
# env: OUT, SRC, KSRC, TC (toolchain bin), J (jobs), WLAN_ALIAS (link folder for the Wi-Fi include paths), SKIP="wlan ..."
set -uo pipefail
HERE=$(cd "$(dirname "$0")" && pwd); [ "${1:-}" = -o ] && { OUT=$2; shift 2; }
S=$(cd "${SRC:-$HERE/../src}" && pwd); K=$(cd "${KSRC:-$S/kernel}" && pwd); O=$(cd "${OUT:-$HERE/out}" && pwd) || exit 1
TC=${TC:-$HERE/../toolchains/clang-r450784e/bin}; export PATH=$TC:$PATH:/usr/sbin; J=${J:-$(nproc)}; L=${LOGS:-$O/module-logs}; mkdir -p "$L"
[ -f "$O/Module.symvers" ] || { echo "no finished kernel build in $O"; exit 1; }
command -v clang >/dev/null && [ -x "$TC/clang" ] || { echo "toolchain missing: $TC/clang"; exit 1; }
# Style warnings that newer compilers add and the vendor's own -Werror turns into errors. They stay visible as warnings; the stock compiler does not know some of them.
NOERR=""; for w in strict-prototypes implicit-enum-enum-cast deprecated-non-prototype enum-compare-conditional unused-but-set-variable unused-but-set-parameter void-pointer-to-enum-cast default-const-init-var-unsafe default-const-init-field-unsafe; do
  echo 'int x;' | clang -Werror -W$w -x c -c -o /dev/null - 2>/dev/null && NOERR+=" -Wno-error=$w"; done
WANT=" $* "; SKIP=" ${SKIP:-} "; FAILED=(); DONE=" "
b(){ # name dir [make vars]
  local n=$1 d=$2; shift 2; [ "$WANT" != "  " ] && [[ $WANT != *" $n "* ]] && return; [[ $SKIP == *" $n "* ]] && { echo "SKIP  $n"; return; }; DONE+="$n "
  [ -d "$d" ] || { echo "FAIL  $n (no source: $d)"; FAILED+=("$n"); return; }
  find -H "$d" -name '*.ko' -delete            # our own outputs: a failed link must not leave an old module behind
  nice make -C "$K" O="$O" ARCH=arm64 LLVM=1 LLVM_IAS=1 CROSS_COMPILE=aarch64-linux-gnu- -j"$J" M="$d" KCFLAGS="-D__ANDROID_COMMON_KERNEL__$NOERR ${INC:-}" "$@" modules >"$L/$n.log" 2>&1
  local rc=$? ko; ko=$(find -H "$d" -name '*.ko' -printf '%f ')
  if [ $rc = 0 ] && [ -n "$ko" ]; then echo "ok    $n: $ko"; else echo "FAIL  $n rc=$rc (see $L/$n.log)"; grep -hE 'error:|ERROR:|undefined!|No rule' "$L/$n.log" | head -5; FAILED+=("$n"); fi; }
I=$S/dataipa/drivers/platform/msm; X=$S/xiaomi-hw
b mmrm $S/mmrm-driver MMRM_ROOT=$S/mmrm-driver CONFIG_MSM_MMRM=m
b securemsm $S/securemsm-kernel SSG_MODULE_ROOT=$S/securemsm-kernel CONFIG_CRYPTO_DEV_QCEDEV=m CONFIG_CRYPTO_DEV_QCRYPTO=m
b wlanplat $S/wlan-src/platform WLAN_PLATFORM_ROOT=$S/wlan-src/platform CONFIG_CNSS_OUT_OF_TREE=y CONFIG_ICNSS2=m CONFIG_ICNSS2_QMI=y CONFIG_CNSS2_QMI=y CONFIG_CNSS_QMI_SVC=m CONFIG_CNSS_PLAT_IPC_QMI_SVC=m CONFIG_CNSS_GENL=m CONFIG_WCNSS_MEM_PRE_ALLOC=m CONFIG_CNSS_UTILS=m
b dataipa $I
INC="-fmacro-prefix-map=$S/=../../vendor/qcom/opensource/" b rmnet_core $S/datarmnet/core KBUILD_EXTRA_SYMBOLS=$I/Module.symvers
b rmnet_wlan $S/datarmnet-ext/wlan CONFIG_RMNET_WLAN=m KBUILD_EXTRA_SYMBOLS=$S/datarmnet/core/Module.symvers
b video $S/video-clo VIDEO_ROOT=$S/video-clo KBUILD_EXTRA_SYMBOLS=$S/mmrm-driver/Module.symvers
b bt $S/bt-kernel BT_ROOT=$S/bt-kernel CONFIG_MSM_BT_POWER=m CONFIG_BTFM_SLIM=m CONFIG_I2C_RTC6226_QCA=m KBUILD_MODPOST_WARN=1
b audio $S/audio-kernel AUDIO_ROOT=$S/audio-kernel MODNAME=audio UAPI_OUT=$S/audio-kernel
b camera $S/camera-kernel CAMERA_KERNEL_ROOT=$S/camera-kernel KERNEL_ROOT=$K MODNAME=camera
INC="-fmacro-prefix-map=$S/kgsl-clo/=../../vendor/qcom/opensource/graphics-kernel/" b kgsl $S/kgsl-clo KGSL_PATH=$S/kgsl-clo KDIR=$K KERNEL_SRC=$K
b lct_tp $S/touchscreen/lct_tp
b xiaomi_tp $S/xiaomi-touch
b nt36672s $S/nt36xxx-spi KBUILD_MODPOST_WARN=1 KBUILD_EXTRA_SYMBOLS="$S/xiaomi-touch/Module.symvers $S/touchscreen/lct_tp/Module.symvers"
b td4376 $S/td4376-spi KBUILD_EXTRA_SYMBOLS="$S/touchscreen/lct_tp/Module.symvers $S/xiaomi-touch/Module.symvers"
b display $S/display-drivers/msm KBUILD_MODPOST_WARN=1 DISPLAY_ROOT=$S/display-drivers KERNEL_SRC=$K KBUILD_EXTRA_SYMBOLS="$S/mmrm-driver/Module.symvers $S/securemsm-kernel/Module.symvers"
# gsim comes from dataipa (the copy in xiaomi-hw is a different one)
for m in hardwareinfo bootinfo swinfo; do b $m $X/$m; done
if [ -d "$S/wlan-src/qcacld-3.0" ]; then # the vendor's __FILE__ strings use one prefix for headers and another for sources: hence the link folder
  A=${WLAN_ALIAS:-$O/wlan-alias}; mkdir -p "$A"; for d in qcacld-3.0 fw-api platform; do ln -sfn "$(realpath "$S/wlan-src/$d")" "$A/$d"; done; V=vendor/qcom/opensource/wlan
  INC="-fmacro-prefix-map=$S/wlan-src/=../../$V/ -fmacro-prefix-map=$A/=../../../../../../../../$V/" b wlan $S/wlan-src/qcacld-3.0 WLAN_ROOT=$A/qcacld-3.0/ WLAN_COMMON_ROOT=cmn WLAN_COMMON_INC=$A/qcacld-3.0/cmn WLAN_FW_API=$A/fw-api WLAN_PROFILE=default MODNAME=wlan DEVNAME=wlan WLAN_CTRL_NAME=wlan TARGET_BUILD_VARIANT=user BOARD_PLATFORM=bengal CONFIG_QCA_CLD_WLAN=m CONFIG_CNSS_OUT_OF_TREE=y CONFIG_ICNSS2=m CONFIG_ICNSS2_QMI=y CONFIG_CNSS_UTILS=m CONFIG_CNSS_GENL=m CONFIG_WCNSS_MEM_PRE_ALLOC=m KBUILD_EXTRA_SYMBOLS=$S/wlan-src/platform/Module.symvers
else b wlan $S/wlan-src/qcacld-3.0; fi
for t in $*; do [[ $DONE == *" $t "* || $SKIP == *" $t "* ]] || { echo "FAIL  unknown target $t"; FAILED+=("$t"); }; done
[ ${#FAILED[@]} = 0 ] && echo "all targets built" || { echo "${#FAILED[@]} target(s) FAILED: ${FAILED[*]}"; exit 9; }
