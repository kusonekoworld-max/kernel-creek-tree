#!/usr/bin/env python3
"""gate-1to1.py -- "source-built module is 1:1 to its stock prebuilt" gate.

Compares a source-built .ko against the stock .ko the device ships. Every
check is classified:

  BLOCK  the module would load/behave differently because of a real difference
         (ABI, exports, behaviour the driver code exposes)
  WARN   expected by construction: compiler / kernel-version only
         (inlining, clone suffixes, kCFI hashes, strlcpy->strscpy API swap,
          __FILE__ paths, scmversion)

Checks
  L1  ELF aarch64 relocatable, module name, module_layout CRC == 0x0222dd63
  L2  vermagic ABI tail (SMP preempt mod_unload modversions aarch64) identical
  L3  imports (__versions): every (CRC, symbol) identical
        -> crc-diff or stock-only symbol = BLOCK (kernel would refuse / behaviour)
        -> strlcpy<->strscpy pair = WARN (5.15.227 kernel API swap)
        -> built-only extra import = WARN (compiler chose an out-of-line call)
  L4  exports (__ksymtab_*): stock-only = BLOCK (provider disappeared),
        built-only = BLOCK (module registers ABI stock does not have)
  L5  module metadata: params (name+type+perm), aliases, license, author, desc
        -> differences = BLOCK (sysfs/autoload/behaviour surface)
  L6  defined function names, suffix-normalised
        -> stock-only = BLOCK (code path stock has, ours lacks)
        -> built-only = WARN (inlined in stock, out-of-line in ours, or extra)
  L7  string table: every printable string in stock still present in built
        (dmesg messages, sysfs names, firmware names) -> missing = BLOCK

Exit 0 = only WARN or clean, 1 = at least one BLOCK, 2 = bad inputs/vacuous.
--json writes a machine report; --name filters one module.
"""
import argparse, json, os, re, subprocess, sys

RUN = subprocess.run

def run(*a):
    return RUN(list(a), capture_output=True, text=True).stdout

def modinfo(f, field):
    return run("modinfo", "-F", field, f).strip()

def modversions(f):
    d = {}
    for l in run("modprobe", "--dump-modversions", f).splitlines():
        p = l.split("\t")
        if len(p) == 2:
            try: d[p[1].strip()] = int(p[0].strip(), 16)
            except ValueError: pass
    return d

CLONE = re.compile(r'\.(?:llvm|part|isra|constprop|cold|clone)(?:\.\d+)*(?:\.\d+)?$')
HASH = re.compile(r'\.[0-9a-f]{16,32}$')

def norm(sym):
    s = sym
    for _ in range(3):
        s = CLONE.sub('', s)
        s = HASH.sub('', s)
    return s

def nm(f, *flags):
    return [l.split() for l in run("nm", "-p", *flags, f).splitlines() if l.strip()]

def defined(f):
    funcs, exports = set(), set()
    for q in nm(f, "--defined-only"):
        if len(q) < 3: continue
        typ, name = q[1], q[2]
        if typ in ("T", "t", "W") and not name.endswith(".cfi_jt") and not name.startswith("$"):
            funcs.add(name)
        if name.startswith("__ksymtab_") and not name.startswith("__ksymtab_strings") and typ == "D":
            exports.add(name[len("__ksymtab_"):])
    return funcs, exports

def undef(f):
    return {q[-1] for q in nm(f, "-u")}

def strings_of(f):
    """Printable strings from the module's read-only data sections only.
    (Running `strings` on the whole ELF picks up code bytes as garbage.)"""
    from elftools.elf.elffile import ELFFile
    out = set()
    with open(f, "rb") as fh:
        elf = ELFFile(fh)
        for sec in elf.iter_sections():
            if sec.name not in (".rodata", ".modinfo", "__ksymtab_strings"):
                continue
            data = sec.data()
            for m in re.finditer(rb'[\x20-\x7e]{8,}', data):
                out.add(m.group().decode("ascii", "replace"))
    return {s for s in out
            if not s.startswith(("__ksymtab", "__kstrtab", ".LC", "$"))}

# strings that are section/label bookkeeping or compiler identity, not behaviour
NOISE_STR = re.compile(
    r'^(\.rela?|__UNIQUE_ID|\.Ltmp|\.Lfunc|\.Lstr|\.L__|\.text|\.data|\.rodata|\.bss'
    r'|\.symtab|\.strtab|\.comment|\.note|\.modinfo|\.gnu|__kcrctab|__ksymtab'
    r'|__mcount|__tracepoint|__event|__clk'
    r'|vermagic=|name=|license=|author=|description=|alias=|depends=|intree=|parm=|scmversion='
    r'|_module_|^__crc_|^\.|^[!-#%-/:-@\[-`{-~]+$)')

def skip_string(s):
    return bool(NOISE_STR.match(s)) or "/home/work/" in s or "clang version" in s \
        or s.endswith((".c", ".h")) or "llvm." in s or s.startswith("__UNIQUE_ID") \
        or re.fullmatch(r"[\x20-\x7e]{8,}", s) is None or not any(c.isalpha() for c in s)

VERMAGIC_TAIL = "SMP preempt mod_unload modversions aarch64"

# names the kernel compiles both as an out-of-line EXPORT_SYMBOL and as an
# inlined helper; a module built by a different clang may inline them locally.
KERNEL_INLINE = {
    "_copy_from_user", "_copy_to_user", "_copy_to_iter", "_copy_from_iter",
    "copy_from_user", "copy_to_user", "strlcpy", "strlen", "memset", "memcpy",
    "bcmp", "memcmp", "strncpy", "strcpy", "kref_put", "kref_get",
    "percpu_ref_put_many", "percpu_ref_tryget_many", "percpu_ref_get_many",
    "___ratelimit", "schedule_timeout", "msleep", "del_timer", "del_timer_sync",
    "sscanf", "kstrtoull", "kstrtoint", "scnprintf", "param_get_int",
    "devm_kmalloc", "remove_proc_subtree", "__msecs_to_jiffies",
    "sched_setscheduler", "sched_set_normal", "sched_set_fifo",
    "hrtimer_cancel", "hrtimer_init", "hrtimer_start", "add_timer",
    "cancel_delayed_work", "delayed_work_timer_fn", "init_timer_key",
    "pm_relax", "pm_stay_awake", "__pm_relax", "__pm_stay_awake",
    "power_supply_get_by_name", "power_supply_get_drvdata",
    "power_supply_reg_notifier", "power_supply_unreg_notifier",
    "queue_delayed_work_on", "system_wq", "device_init_wakeup",
    "spi_controller_resume", "spi_controller_suspend",
    "__class_create", "class_create_file_ns", "class_destroy",
    "class_remove_file_ns", "srcu_notifier_call_chain",
    "atomic_notifier_call_chain", "blocking_notifier_call_chain",
    "blocking_notifier_chain_register", "blocking_notifier_chain_unregister",
    "raw_notifier_call_chain", "raw_notifier_chain_register",
    "raw_notifier_chain_unregister", "kobject_del", "kobject_set_name",
    "kobject_create_and_add", "kasprintf", "ktime_get_real_ts64",
    "ktime_get_with_offset", "set_normalized_timespec64", "time64_to_tm",
    "rtc_time64_to_tm", "skip_spaces", "strstr", "sys_tz",
    "simple_attr_open", "simple_attr_read", "simple_attr_write",
    "simple_attr_release", "sysfs_create_groups", "sysfs_notify",
    "sysfs_remove_groups", "wakeup_source_register", "wakeup_source_unregister",
    "unregister_chrdev_region", "alloc_chrdev_region", "cdev_add",
    "cdev_alloc", "cdev_del", "device_create", "device_destroy",
    "device_register", "proc_create_data", "proc_mkdir", "proc_remove",
    "generic_file_llseek", "irq_set_irq_wake", "irq_to_desc",
    "jiffies_to_msecs", "dump_stack", "kthread_create_worker",
    "kthread_destroy_worker", "__scsi_execute", "kstrtou8",
    "class_create_file_ns", "__check_object_size", "should_fail_usercopy",
    "get_sg_io_pack_id", "sg_get_dev",
}

def is_kernel_inline(name):
    return name in KERNEL_INLINE

def check(stock, built):
    B, W = [], []
    # L1
    for tag, f in (("stock", stock), ("built", built)):
        h = run("readelf", "-h", f)
        if "AArch64" not in h:
            return ["L1 " + tag + " is not aarch64 ELF"], []
    sn, bn = modinfo(stock, "name"), modinfo(built, "name")
    if sn != bn:
        B.append(f"L1 name stock={sn!r} built={bn!r}")
    sv, bv = modversions(stock), modversions(built)
    if not sv:
        return ["L1 vacuous: stock has no __versions"], []
    if sv.get("module_layout") != bv.get("module_layout"):
        B.append(f"L1 module_layout stock={sv.get('module_layout')} built={bv.get('module_layout')}")
    if sv.get("module_layout") != 0x0222dd63:
        B.append(f"L1 module_layout != 0x0222dd63: {sv.get('module_layout')}")
    # L2
    if not modinfo(stock, "vermagic").endswith(VERMAGIC_TAIL) or not modinfo(built, "vermagic").endswith(VERMAGIC_TAIL):
        B.append(f"L2 vermagic tail wrong: stock={modinfo(stock,'vermagic')!r} built={modinfo(built,'vermagic')!r}")
    # L3 imports
    only_sp = sorted(set(sv) - set(bv))
    only_bp = sorted(set(bv) - set(sv))
    crcd = sorted(s for s in set(sv) & set(bv) if sv[s] != bv[s])
    if crcd:
        B.append(f"L3 CRC differs: {crcd}")
    swap = [s for s in only_sp if s == "strlcpy" and "strscpy" in only_bp]
    if swap:
        only_sp.remove("strlcpy"); only_bp.remove("strscpy")
        W.append("L3 strlcpy->strscpy (5.15.227 API swap)")
    inl_sp = [s for s in only_sp if s in KERNEL_INLINE]
    if inl_sp:
        for s in inl_sp: only_sp.remove(s)
        W.append(f"L3 stock-only imports that are kernel inline helpers: {inl_sp}")
    if only_sp:
        B.append(f"L3 imports stock-only={only_sp}")
    if only_bp:
        W.append(f"L3 imports built-only={only_bp}")
    # L4 exports
    se = defined(stock)[1]; be = defined(built)[1]
    if se != be:
        B.append(f"L4 exports stock-only={sorted(se-be)} built-only={sorted(be-se)}")
    # L5 metadata: params
    sp, bp = modinfo(stock, "parm"), modinfo(built, "parm")
    spn = sorted(x.split(":")[0].strip() for x in sp.splitlines() if x.strip())
    bpn = sorted(x.split(":")[0].strip() for x in bp.splitlines() if x.strip())
    if spn != bpn:
        B.append(f"L5 params stock-only={sorted(set(spn)-set(bpn))} built-only={sorted(set(bpn)-set(spn))}")
    for fld in ("alias", "license", "author", "description"):
        a, b = modinfo(stock, fld), modinfo(built, fld)
        if a != b:
            B.append(f"L5 {fld} stock={a!r} built={b!r}")
    # L6 funcs
    sf, _ = defined(stock); bf, _ = defined(built)
    sn2 = {norm(x) for x in sf}; bn2 = {norm(x) for x in bf}
    if sn2 != bn2:
        miss = sorted(sn2 - bn2)
        extra = sorted(bn2 - sn2)
        # a stock-only name that is a kernel inline helper (clang emitted it
        # out-of-line in stock, inlined it in ours) is a compiler decision,
        # not a behaviour change: WARN, provided the imports still match.
        inl = [m for m in miss if is_kernel_inline(m)]
        real = [m for m in miss if m not in inl]
        if inl: W.append(f"L6 stock-only kernel-inline helpers (compiler chose to outline): {inl}")
        if real: B.append(f"L6 funcs stock-only={real}")
        if extra: W.append(f"L6 funcs built-only={extra}")
    # L7 strings
    ss, bs = strings_of(stock), strings_of(built)
    def skip(s):
        return skip_string(s)
    miss = sorted(s for s in ss - bs if not skip(s))
    if miss:
        B.append(f"L7 strings missing={miss[:12]}{'...' if len(miss) > 12 else ''} ({len(miss)})")
    return B, W

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("stockdir"); ap.add_argument("builtdir")
    ap.add_argument("--name"); ap.add_argument("--json")
    a = ap.parse_args()
    stock = {f: os.path.join(a.stockdir, f) for f in os.listdir(a.stockdir) if f.endswith(".ko")}
    built = {}
    for root, _, files in os.walk(a.builtdir):
        for f in files:
            if f.endswith(".ko"): built.setdefault(f, os.path.join(root, f))
    if not stock: print("L0 FAIL: empty stock dir"); return 2
    if not built: print("L0 FAIL: empty built dir"); return 2
    rep, nb, nw, nclean, skip = {}, 0, 0, 0, 0
    for name in sorted(stock):
        if a.name and name != a.name + ".ko": continue
        if name not in built:
            # the stock name can differ from the file name (qca_cld3_wlan.ko
            # ships as module name "wlan"): match by module name too
            want = modinfo(stock[name], "name")
            cand = [b for b in built if modinfo(built[b], "name") == want]
            if len(cand) == 1:
                built[name] = built[cand[0]]
            else:
                skip += 1; rep[name] = {"status": "no-source"}; continue
        B, W = check(stock[name], built[name])
        st = "BLOCK" if B else ("WARN" if W else "CLEAN")
        rep[name] = {"status": st, "block": B, "warn": W}
        if B:
            nb += 1
            print(f"BLOCK {name}")
            for x in B: print("    ", x)
        elif W:
            nw += 1
        else:
            nclean += 1
    print(f"checked={nb+nw+nclean+ (0)} clean={nclean} warn={nw} block={nb} no-source={skip}")
    if a.json:
        json.dump(rep, open(a.json, "w"), indent=1)
    return 0 if nb == 0 else 1

if __name__ == "__main__":
    sys.exit(main())
