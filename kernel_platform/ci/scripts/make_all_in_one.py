#!/usr/bin/env python3
"""Join the zips of several roots into one that asks which to install (volume keys).

usage: make_all_in_one.py OUT_DIR ZIP [ZIP...]

The first zip gives the shared modules. A root whose modules expect other symbol versions than the
shared ones (CONFIG_MODVERSIONS would refuse them) gets its own modules next to its Image.
Needs fsck.erofs.
"""
import hashlib, re, struct, subprocess, sys, tarfile, tempfile, zipfile
from pathlib import Path

MODS = ("stage1_modules.tar.gz", "vendor_dlkm.img")
NAME = re.compile(r"(FirstKernel-[\d.]+)-(.+)-sapphire-(\d+)\.zip$")


def info(data):
    """(vermagic, {imported symbol: crc}) of an arm64 .ko"""
    shoff = struct.unpack_from("<Q", data, 40)[0]
    size, num, stridx = struct.unpack_from("<HHH", data, 58)
    secs = [struct.unpack_from("<IIQQQQIIQQ", data, shoff + i * size) for i in range(num)]
    names = secs[stridx][4]
    crcs, magic = {}, None
    for s in secs:
        name = data[names + s[0]:data.index(b"\0", names + s[0])]
        body = data[s[4]:s[4] + s[5]]
        if name == b"__versions":
            for o in range(0, len(body), 64):
                crcs[body[o + 8:o + 64].split(b"\0")[0]] = struct.unpack_from("<Q", body, o)[0]
        elif name == b".modinfo":
            magic = next((f for f in body.split(b"\0") if f.startswith(b"vermagic=")), None)
    if not magic or not crcs:
        sys.exit("module without vermagic or symbol versions")
    return magic, crcs


def modules(d):
    tarfile.open(d / MODS[0]).extractall(d / "s1", filter="data")
    subprocess.run(["fsck.erofs", f"--extract={d / 'vd'}", str(d / MODS[1])], check=True, stdout=subprocess.DEVNULL)
    out = {str(k.relative_to(d)): info(k.read_bytes()) for k in d.rglob("*.ko")}
    if not any(k.startswith("s1") for k in out) or not any(k.startswith("vd") for k in out):
        sys.exit(f"no modules in {d}")
    return out


def main(outdir, zips):
    with tempfile.TemporaryDirectory() as tmp:
        roots, base, basemods, prefix = [], None, None, None
        for z in zips:
            m = NAME.search(z.name) or sys.exit(f"unexpected name: {z.name}")
            if prefix and m[1] != prefix:
                sys.exit(f"{z.name}: not {prefix}")
            prefix, label, date = m[1], m[2], m[3]
            d = Path(tmp) / label
            zipfile.ZipFile(z).extractall(d)
            mods = modules(d)
            if base is None:
                base, basemods = d, mods
            diff = sorted(k for k in mods.keys() | basemods.keys() if mods.get(k) != basemods.get(k))
            print(f"{label}: {len(mods)} modules, {len(diff)} not interchangeable {diff[:5]}")
            roots.append((label, d, bool(diff)))
        out = outdir / f"{prefix}-ALL-sapphire-{date}.zip"
        with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as o:
            for f in sorted(zipfile.ZipFile(zips[0]).namelist()):
                if f.endswith("/") or f in ("Image", "banner"):
                    continue
                if f == "anykernel.sh":
                    text = (base / f).read_text()
                    text, n = re.subn(r"(?m)^(kernel\.string=\S+) \(.*?\)", r"\1 (all roots)", text)
                    if n != 1 or "pick_kernel" not in text:
                        sys.exit("anykernel.sh cannot choose a kernel")
                    o.writestr(f, text)
                else:
                    o.write(base / f, f)
            o.writestr("banner", "\n".join(["=" * 40, f"  {prefix}", "  Redmi Note 13 4G (sapphire/sapphiren)",
                                              "  " + ", ".join(r[0] for r in roots), "=" * 40, ""]))
            for label, d, own in roots:
                for f in ("Image",) + (MODS if own else ()):
                    o.write(d / f, f"kernels/{label}/{f}")
    h = hashlib.sha256(out.read_bytes()).hexdigest()
    with open(outdir / "SHA256SUMS", "a", newline="\n") as s:
        s.write(f"{h}  {out.name}\n")
    print(f"{out} {out.stat().st_size / 1e6:.0f} MB")


if __name__ == "__main__":
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    main(Path(sys.argv[1]), [Path(a) for a in sys.argv[2:]])
