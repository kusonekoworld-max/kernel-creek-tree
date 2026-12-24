#!/usr/bin/env python3
"""gate.py -- the project's pass/fail gate: source-built module == stock prebuilt.

  gate.py selftest STOCKDIR [--limit N]        every stock module must PASS against itself and FAIL after each mutation
  gate.py run STOCKDIR BUILTDIR [--symvers F]... [--out PREFIX] [--only a,b]

Verdicts:  PASS      every strict check of compare_ko_v2 passes
           COSMETIC  only build stamps differ (WAIVED below); listed, never silent
           FAIL      anything else, plus NOT-BUILT, AMBIGUOUS (two different builds of one name), ERROR, TIMEOUT
`run` first runs mutation controls on a stock sample and refuses to give verdicts if one is missed.
Exit 0 only when every stock module is PASS/COSMETIC.
The match/missing columns are triage help only and never influence the verdict."""
import sys, os, re, json, struct, random, collections, multiprocessing as mp, signal
HERE = os.path.dirname(os.path.realpath(__file__)); sys.path.insert(0, HERE)
import compare_ko_v2 as C

WAIVED = {"bug-lines"}                       # line numbers inside WARN/BUG entries
HASH = re.compile(r"\.[0-9a-f]{32}(?=$|\.cfi_jt$)")
MUTS = ("insn", "import-crc", "export-crc", "string", "data", "reloc", "drop-param")
LIMIT = 300

def only_scm(a, b):
    f = lambda e: sorted(x for x in e.modinfo() if x.startswith(("intree=", "built_with=", "staging=")))
    return f(a) == f(b)

def mutate(path, kind):
    """return mutated bytes, or None if the module has nothing of that kind"""
    e = C.Elf(path); d = bytearray(e.d); rnd = random.Random(path + kind)
    if kind == "insn":
        c = []
        for si, fl in e.fsyms.items():
            if e.kind[si] != "code": continue
            ro = set(e.reloff.get(si, []))
            for s in fl:
                for o in range(s.val, s.val + s.size - 3, 4):
                    w, = struct.unpack_from("<I", d, e.secs[si].off + o)
                    if o not in ro and w & 0x7f800000 == 0x52800000: c.append(e.secs[si].off + o)
        if not c: return None
        o = rnd.choice(c); struct.pack_into("<I", d, o, struct.unpack_from("<I", d, o)[0] ^ 0x20)
    elif kind == "import-crc":
        i = e.secidx.get("__versions"); 
        if not i: return None
        d[e.secs[i[0]].off + 64 * rnd.randrange(e.secs[i[0]].size // 64)] ^= 1
    elif kind == "export-crc":
        i = (e.secidx.get("__kcrctab") or []) + (e.secidx.get("__kcrctab_gpl") or []); i = [x for x in i if e.secs[x].size]
        if not i: return None
        si = i[0]; rl = e.rel.get(si)
        if rl:                                 # CRC held in an ABS symbol: change the relocation addend
            for s in e.secs:
                if s.type == 4 and s.info == si: struct.pack_into("<q", d, s.off + 16, struct.unpack_from("<q", d, s.off + 16)[0] ^ 1)
        else: d[e.secs[si].off] ^= 1
    elif kind == "string":
        # flip the first letter of a string that code really references (ADRP/ADD or data pointer)
        c = []
        for si, lst in e.rel.items():
            if e.kind[si] not in ("code", "data"): continue
            for off, t, sy, add in lst:
                y = e.syms[sy]
                if t not in (257, 275) or not 0 < y.shndx < len(e.secs) or not e.secs[y.shndx].name.startswith(".rodata"): continue
                q = y.val + add; sec = e.secs[y.shndx]
                if 0 <= q < sec.size and e.tgt(sy, add).startswith("str:") and re.match(rb"[A-Za-z]{4}", bytes(d[sec.off + q:sec.off + q + 4])): c.append(sec.off + q)
        if not c: return None
        d[rnd.choice(c)] ^= 0x20
    elif kind == "data":
        c = []
        for si, ol in e.osyms.items():
            if e.kind[si] != "data": continue
            ro = e.rel.get(si, [])
            cov = {o + k for o, t, _, _ in ro for k in range(C.FIELD.get(t, 8))}
            c += [e.secs[si].off + s.val for s in ol if s.val not in cov and not s.name.startswith(("__UNIQUE_ID", "_note", "."))]
        if not c: return None
        d[rnd.choice(c)] ^= 1
    elif kind == "reloc":                      # retarget one call to another undefined symbol
        c = []; und = [k for k, s in enumerate(e.syms) if s.shndx == 0 and s.name]
        for s in e.secs:
            if s.type == 4 and e.kind[s.info] == "code":
                for o in range(s.off, s.off + s.size, 24):
                    inf, = struct.unpack_from("<Q", d, o + 8)
                    if inf & 0xffffffff in (282, 283) and inf >> 32 in und: c.append((o + 8, inf))
        if not c or len(und) < 2: return None
        o, inf = rnd.choice(c); n = rnd.choice([u for u in und if u != inf >> 32]); struct.pack_into("<Q", d, o, n << 32 | inf & 0xffffffff)
    elif kind == "drop-param":
        i = e.secidx.get(".modinfo"); 
        if not i: return None
        o, s = e.secs[i[0]].off, e.secs[i[0]].size
        p = bytes(d[o:o + s]).find(b"license=")
        if p < 0: return None
        d[o + p + 8] ^= 0x20
    return bytes(d)

def verdict(stock, built):
    a, b, res, info = C.run(stock, built)
    fails = [n for n, ok, *_ in res if not ok]
    hard = [n for n in fails if n not in WAIVED and not (n == "buildmeta" and only_scm(a, b))]
    return a, b, res, ("PASS" if not fails else "COSMETIC" if not hard else "FAIL"), fails

def triage(a, b):
    n = lambda e: {HASH.sub("", C.norm(k)): v for k, v in e.functions().items() if not k.endswith(".cfi_jt") and k != "__cfi_check"}
    fa, fb = n(a), n(b)
    h = lambda r: [(o, t, HASH.sub("", x) if isinstance(x, str) else x) for o, t, x in r]
    same = sum(1 for k in fa if k in fb and fa[k][0] == fb[k][0])
    miss = sorted(set(fa) - set(fb)); extra = sorted(set(fb) - set(fa))
    va, vb = a.versions(), b.versions()
    st = lambda e: {s for i, x in enumerate(e.secs) if e.kind[i] in ("str", "data") for s in re.findall(rb"[\x20-\x7e]{8,}", e.sdata(i))}
    return dict(stock_fns=len(fa), same=same, missing=miss, extra=extra, imp_only_stock=sorted(set(va) - set(vb)), imp_only_built=sorted(set(vb) - set(va)),
                imp_crc=sorted(k for k in va if k in vb and va[k] != vb[k]), exp_missing=sorted(set(a.exports()) - set(b.exports())),
                str_missing=[s.decode() for s in sorted(st(a) - st(b))])

def loadability(b, kv):
    """imports whose CRC the provider does not have, and imports nobody provides (symtab too: an undefined symbol has no __versions entry)"""
    v = b.versions(); need = set(v) | {y.name for y in b.syms if y.shndx == 0 and y.name and y.bind != 2}
    return sorted(k for k, c in v.items() if k in kv and c not in kv[k]), sorted(need - set(kv) - {"module_layout"})

def undef(path):
    """rename one strong undefined symbol in .strtab, leaving __versions alone: only the symtab half of loadability can see it"""
    e = C.Elf(path); d = bytearray(e.d); st = next(s for s in e.secs if s.name == ".strtab")
    c = [y.name for y in e.syms if y.shndx == 0 and y.name and y.bind != 2]
    if not c: return None
    n = random.Random(path).choice(sorted(c)).encode(); p = bytes(d[st.off:st.off + st.size]).find(b"\0" + n + b"\0")
    d[st.off + p + 1] = ord("Q"); return bytes(d)

class TO(Exception): pass
def _alarm(*_): raise TO()

def w_self(job):
    p, kv = job
    signal.signal(signal.SIGALRM, _alarm); signal.alarm(LIMIT); out = []
    try:
        out.append(("identity", verdict(p, p)[3] == "PASS")); out.append(("load-ok", loadability(C.Elf(p), kv) == ([], [])))
        for k, m, w in (("load-undef", undef(p), 1), ("load-crc", mutate(p, "import-crc"), 0)):
            if m is None: continue
            t = "/dev/shm/gate_%d.ko" % os.getpid()
            try:
                open(t, "wb").write(m); out.append((k, bool(loadability(C.Elf(t), kv)[w])))
            finally: os.path.exists(t) and os.unlink(t)
        for k in MUTS:
            m = mutate(p, k)
            if m is None: continue
            t = "/dev/shm/gate_%d.ko" % os.getpid()
            try:
                open(t, "wb").write(m); out.append((k, verdict(p, t)[3] == "FAIL"))
            finally: os.path.exists(t) and os.unlink(t)
        return p, out, ""
    except TO: return p, out, "TIMEOUT"
    except Exception as x: return p, out, repr(x)
    finally: signal.alarm(0)

def w_run(job):
    name, st, bl, kv = job
    if not bl: return dict(module=name, verdict="NOT-BUILT", fails=[])
    if len(bl) > 1: return dict(module=name, verdict="AMBIGUOUS", fails=[], built=bl)
    signal.signal(signal.SIGALRM, _alarm); signal.alarm(LIMIT)
    try:
        a, b, res, v, f = verdict(st, bl[0]); r = dict(module=name, verdict=v, fails=f, built=bl[0], detail={n: s for n, ok, s, _ in res if not ok}, **triage(a, b))
        if kv is not None:                     # loadability: each import must exist in the built kernel or another module, same CRC
            bad, un = loadability(b, kv)
            r["load_crc"], r["load_unresolved"] = bad, un
            if bad or un: r["verdict"] = "FAIL"; r["fails"] = f + ["loadability"]
        return r
    except TO: return dict(module=name, verdict="TIMEOUT", fails=[])
    except Exception as x: return dict(module=name, verdict="ERROR", fails=[], detail={"error": repr(x)})
    finally: signal.alarm(0)

def scan(d):
    m = collections.defaultdict(list)
    for r, _, fs in os.walk(d, followlinks=False):
        for f in fs:
            if f.endswith(".ko"):
                p = os.path.join(r, f); k = f[:-3]
                if not any(open(p, "rb").read() == open(q, "rb").read() for q in m[k]): m[k].append(p)
    return m

def opt(k, d=None, many=False):
    v = [sys.argv[i + 1] for i, x in enumerate(sys.argv) if x == k]
    return v if many else (v[0] if v else d)

KINDS = ("identity", "load-ok", "load-undef", "load-crc") + MUTS

def selftest(paths, jobs, allp=None):
    tally = collections.Counter(); bad = []; kv = collections.defaultdict(set)
    for p in allp or paths:                    # what the stock set itself imports = what is loadable there
        e = C.Elf(p); [kv[k].add(c) for k, c in e.versions().items()]
        for y in e.syms:
            if y.shndx == 0 and y.name and y.bind != 2: kv[y.name]
    kv = dict(kv)
    with mp.Pool(jobs, maxtasksperchild=8) as P:
        for p, out, err in P.imap_unordered(w_self, [(p, kv) for p in sorted(paths, key=os.path.getsize, reverse=True)]):
            for k, ok in out: tally[k, ok] += 1; ok or bad.append((k, p))
            if err: bad.append((err, p))
    for k in KINDS: print("  %-11s ok %d  missed %d" % (k, tally[k, True], tally[k, False]))
    for k, p in bad: print("  BAD", k, os.path.basename(p))
    return not bad and all(tally[k, True] for k in KINDS)

def main():
    mode, sd = sys.argv[1:3]; jobs = int(opt("-j", 8)); st = scan(sd)
    amb = [k for k, v in st.items() if len(v) > 1]
    if amb or not st: sys.exit("stock set unusable: %d modules, ambiguous %s" % (len(st), amb))
    paths = [v[0] for v in st.values()]
    if mode == "selftest":
        n = int(opt("--limit", 0)); paths = sorted(paths, key=os.path.getsize)[:n] if n else paths
        print("selftest on %d stock modules" % len(paths)); ok = selftest(paths, jobs); print("SELFTEST", "OK" if ok else "FAILED"); sys.exit(0 if ok else 2)
    print("controls:"); 
    if not selftest(random.Random(1).sample([p for p in paths if 20000 < os.path.getsize(p) < 400000], 16), jobs): sys.exit("GATE UNUSABLE: a control was missed")
    bt = scan(sys.argv[3]); only = opt("--only"); names = sorted(st) if not only else only.split(",")
    if set(names) - set(st): sys.exit("not a stock module: %s" % sorted(set(names) - set(st)))
    alt = {k.replace("-", "_"): k for k in bt}; kv = None
    if opt("--symvers"):
        kv = collections.defaultdict(set)
        for f in opt("--symvers", many=True):
            for l in open(f):
                q = l.split("\t"); kv[q[1]].add(int(q[0], 16))
        for v in bt.values():
            for p in v:
                for k, x in C.Elf(p).exports().items(): kv[k].add(x[1])
        kv = dict(kv)
    todo = [(n, st[n][0], bt.get(n) or bt.get(alt.get(n.replace("-", "_"), ""), []), kv) for n in names]
    todo.sort(key=lambda t: -os.path.getsize(t[1]))
    with mp.Pool(jobs, maxtasksperchild=4) as P: rows = list(P.imap_unordered(w_run, todo))
    rows.sort(key=lambda r: r["module"]); c = collections.Counter(r["verdict"] for r in rows)
    pre = opt("--out")
    if pre:
        json.dump(rows, open(pre + ".json", "w"), indent=1)
        with open(pre + ".tsv", "w") as o:
            o.write("module\tverdict\tstock_fns\tsame\tmissing\textra\timp-\timp+\tcrc\texp-\tstr-\tfailing\n")
            for r in rows: o.write("\t".join(map(str, [r["module"], r["verdict"]] + ([r["stock_fns"], r["same"]] + [len(r[k]) for k in ("missing", "extra", "imp_only_stock", "imp_only_built", "imp_crc", "exp_missing", "str_missing")] if "same" in r else ["-"] * 9) + [",".join(r["fails"])])) + "\n")
    print("modules %d  %s" % (len(rows), dict(c))); ok = set(c) <= {"PASS", "COSMETIC"}
    print("GATE", "PASS" if ok else "FAIL"); sys.exit(0 if ok else 1)
if __name__ == "__main__": main()
