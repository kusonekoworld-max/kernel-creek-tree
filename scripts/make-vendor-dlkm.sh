#!/bin/bash
# make-vendor-dlkm.sh -- build vendor_dlkm.img (erofs) with exactly the names stock OS3.0.306 has (267), from our own modules.
#
#   ./make-vendor-dlkm.sh -k KERNEL_OUT -o IMAGE [-m MODULE_DIR]... [-s STOCK_DLKM] [-b STOCK_VENDOR_BOOT] [-r "a b c"]
#
#   -m  where our .ko files are (repeatable; default: KERNEL_OUT and ../src). Two different files with one name are an error.
#   -s  folder with the stock vendor_dlkm modules: needed for -r
#   -r  staged test: take only these modules from our build, everything else stays the stock file (needs -s)
#   -b  folder with the stock vendor_boot modules: checked together with ours, because the phone loads those first
#
# The load lists (modules.load/dep/softdep/alias/blocklist) are stock's, from config/vendor_dlkm-OS3.0.306. They stay valid because every
# staged module must have the same dependencies as stock's modules.dep says; this is checked. mkfs.erofs must know --file-contexts (MKFS=...).
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd); LISTS=$HERE/../config/vendor_dlkm-OS3.0.306; KO=; IMG=; STOCK=; VB=; ONLY=; MD=()
while getopts k:o:m:s:b:r: f; do case $f in k) KO=$OPTARG;; o) IMG=$OPTARG;; m) MD+=("$OPTARG");; s) STOCK=$OPTARG;; b) VB=$OPTARG;; r) ONLY=$OPTARG;; *) exit 2;; esac; done
[ -n "$KO" ] && [ -n "$IMG" ] || { sed -n 2,14p "$0"; exit 2; }
[ -z "$ONLY" ] || [ -n "$STOCK" ] || { echo "-r needs -s"; exit 2; }
[ ${#MD[@]} -gt 0 ] || MD=("$KO" "$HERE/../src"); MKFS=${MKFS:-mkfs.erofs}; STRIP=${STRIP:-${TC:-$HERE/../toolchains/clang-r450784e/bin}/llvm-strip}
[ -x "$STRIP" ] || { echo "no llvm-strip: $STRIP"; exit 1; }
"$MKFS" --help 2>&1 | grep -q -- --file-contexts || { echo "$MKFS has no --file-contexts (SELinux labels would be lost); use AOSP's: MKFS=..."; exit 1; }
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT; R=$W/root; mkdir -p "$R/etc" "$R/lib/modules"

echo "== 1. stage the stock name list"
python3 - "$LISTS" "$R/lib/modules" "$ONLY" "${STOCK:--}" "${MD[@]}" <<'PY'
import sys,os,shutil
L,D,only,stock,md=sys.argv[1],sys.argv[2],sys.argv[3].split(),sys.argv[4],sys.argv[5:]
names=[l.split(':')[0].split('/')[-1] for l in open(L+'/modules.dep') if l.strip()]; have={}
RENAME={'wlan.ko':'qca_cld3_wlan.ko'}; OLD=('/src/video-driver/','/src/video-driver-vendor/','/src/graphics-kernel/','/src/graphics-kernel-vendor/','/xiaomi-hw/gsim/')   # superseded copies in this repo
for d in md:
    seen=set(); top=os.path.realpath(d); src=os.path.isdir(top+'/kernel') and os.path.isdir(top+'/vendor')   # the src folder: skip the kernel tree and link farms
    for w,ds,fs in os.walk(top,followlinks=True):
        q=os.path.realpath(w)
        if q in seen: ds[:]=[]; continue
        seen.add(q)
        if w==top: ds[:]=[x for x in ds if x not in(('kernel','vendor','build') if src else ('source',))]   # OUT/source links back to the kernel tree
        for f in fs:
            p=os.path.join(w,f); n=RENAME.get(f,f)
            if not f.endswith('.ko') or any(o in p for o in OLD): continue
            if n in have and open(have[n],'rb').read()!=open(p,'rb').read(): sys.exit('two different %s: %s and %s'%(n,have[n],p))
            have[n]=p
st={f:os.path.join(w,f) for w,_,fs in os.walk(stock) for f in fs} if stock!='-' else {}
bad=[m for m in only if m+'.ko' not in names]
if bad: sys.exit('not a vendor_dlkm module: '+' '.join(bad))
take={m+'.ko' for m in only} if only else set(names); miss=[n for n in names if n not in (have if n in take else st)]
if miss: sys.exit('%d modules missing: %s'%(len(miss),' '.join(miss[:20])))
for n in names: shutil.copyfile(have[n] if n in take else st[n],D+'/'+n)
print('  %d modules: %d ours, %d stock'%(len(names),len(take),len(names)-len(take)))
PY
( cd "$R/lib/modules" && "$STRIP" --strip-debug ./*.ko )
cp "$LISTS"/modules.{load,dep,softdep,alias,blocklist} "$R/lib/modules/"; cp "$LISTS"/etc/* "$R/etc/"

echo "== 2. every import resolves (kernel + these modules${VB:+ + stock vendor_boot})"
python3 "$HERE/check-imports.py" "$KO/Module.symvers" "$R/lib/modules" ${VB:+"$VB"}

echo "== 3. dependencies equal stock's modules.dep, load list complete"
python3 - "$R/lib/modules" "$HERE" <<'PY'
import sys,os,re
D=sys.argv[1]; b=lambda p:os.path.basename(p)[:-3].replace('-','_'); dep={}
for l in open(D+'/modules.dep'):
    k,_,v=l.partition(':'); dep[b(k.strip())]={b(x) for x in v.split()}
direct={}
for f in os.listdir(D):
    if f.endswith('.ko'):
        m=re.search(rb'(?:^|\0)depends=([^\0]*)',open(D+'/'+f,'rb').read()); direct[b(f)]={x.replace('-','_') for x in m[1].decode().split(',') if x} if m else set()
def clo(m,s=None):
    s=set() if s is None else s
    for x in direct.get(m,()):
        if x in direct and x not in s: s.add(x); clo(x,s)
    return s
bad=[(m,sorted(clo(m)-dep.get(m,set()))) for m in direct if clo(m)-dep.get(m,set())]
load=[l.strip() for l in open(D+'/modules.load') if l.strip()]; gone=[x for x in load if not os.path.exists(D+'/'+x)]
print('  modules %d, load list %d entries, new dependencies %d %s, listed but absent %s'%(len(direct),len(load),len(bad),bad[:5],gone)); sys.exit(9 if bad or gone or not load else 0)
PY

echo "== 4. erofs image"
printf '%s\n' '/vendor_dlkm(/.*)?    u:object_r:vendor_file:s0' '/vendor_dlkm/etc(/.*)?    u:object_r:vendor_configs_file:s0' > "$W/file_contexts"
rm -f "$IMG"; "$MKFS" -zlz4hc,9 -C16384 -b4096 -E legacy-compress -T1230768000 --all-root --mount-point=/vendor_dlkm --file-contexts="$W/file_contexts" -U 00000000-0000-0000-0000-000000000000 "$IMG" "$R" >"$W/mkfs.log" 2>&1 || { tail -5 "$W/mkfs.log"; exit 1; }
fsck.erofs "$IMG" >/dev/null || { echo "FAIL: fsck.erofs"; exit 9; }
echo "  $IMG  $(stat -c%s "$IMG") bytes  sha256 $(sha256sum "$IMG" | cut -d' ' -f1)"
