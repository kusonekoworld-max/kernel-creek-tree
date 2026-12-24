#!/usr/bin/env python3
"""check-imports.py SYMVERS MODULEDIR [STOCKDIR...] -- can every module load? Checks each import of the modules in MODULEDIR and the STOCKDIRs
against the kernel and the in-tree modules (all lines of SYMVERS) and the exports of all of them: symbol present, and same CRC. Refuses to pass if its own two controls are not caught.
A module name found in MODULEDIR replaces the same name in a STOCKDIR."""
import sys,os,collections
sys.path.insert(0,os.path.dirname(os.path.realpath(__file__))); import gate as G, compare_ko_v2 as C
sv,dirs=sys.argv[1],sys.argv[2:]; mods={}
for d in reversed(dirs):
    for w,_,fs in os.walk(d):
        for f in fs:
            if f.endswith('.ko'): mods[f[:-3]]=os.path.join(w,f)
if not mods: sys.exit('no modules in '+' '.join(dirs))
E={k:C.Elf(p) for k,p in mods.items()}; kv=collections.defaultdict(set); own=collections.defaultdict(list)
for l in open(sv):
    q=l.split('\t')
    if len(q)>2 and (q[2]=='vmlinux' or os.path.basename(q[2]) not in mods): kv[q[1]].add(int(q[0],16))   # kernel + in-tree modules that are not among the checked files (those count with their real exports)
if len(kv)<1000: sys.exit('%s: only %d exports'%(sv,len(kv)))
nk=len([l for l in open(sv) if len(l.split('\t'))>2 and l.split('\t')[2]=='vmlinux'])
for k,e in E.items():
    for s,v in e.exports().items(): kv[s].add(v[1]); own[s].append(k)
def check(t): return [(m,s,'wrong CRC') for m,e in E.items() for s in G.loadability(e,t)[0]]+[(m,s,'missing') for m,e in E.items() for s in G.loadability(e,t)[1]]
sym=next(s for e in E.values() for s in sorted(e.versions()) if s in own and s!='module_layout'); t=dict(kv)
c1=dict(t); c1[sym]={x^1 for x in t[sym]}; c2={k:v for k,v in t.items() if k!=sym}
if not(any(b[1:]==(sym,'wrong CRC') for b in check(c1)) and any(b[1:]==(sym,'missing') for b in check(c2))): sys.exit('CONTROL MISSED on %s: this check is blind'%sym)
dup={s:o for s,o in own.items() if len(o)>1}; bad=check(t); print('modules %d, kernel exports %d, module exports %d, controls caught (%s)'%(len(E),nk,len(own),sym))
for b in bad[:40]: print('  BAD %s: %s %s'%b)
for s,o in list(dup.items())[:10]: print('  BAD %s exported by %s'%(s,o))
print('IMPORTS','OK' if not bad and not dup else 'BROKEN (%d)'%(len(bad)+len(dup))); sys.exit(0 if not bad and not dup else 9)
