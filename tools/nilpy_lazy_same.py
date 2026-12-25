#!/usr/bin/env python3
"""lazycmp.py COMPILER FILE...: is a runtime body compiled on demand the body
that PXXDBG=n.eager compiles? Compares the IR of every routine by name; symbol,
routine and data numbers differ and are left out."""
import re, subprocess, sys, os, tempfile
def dump(cc, f, flag):
    out = tempfile.mktemp()
    env = dict(os.environ, PXXDBG="a.ir:*" + flag)
    p = subprocess.Popen(["timeout", "120", cc, "-Futest/nilpy_units", f, out], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    procs, cur, name = {}, [], None
    for raw in p.stdout:
        l = raw.decode("latin-1").rstrip("\n")
        if l.startswith("PXXDBG a.ir "):
            name = l[12:]
            cur = []
            procs.setdefault(re.sub(r"\$\d+|\d{3,}", "$", name), []).append(cur)
        elif re.match(r"\d+: ", l) and name:
            k = l.split(" ", 2)[1]
            m = re.search(r"\[(.*)\]$", l)
            t = re.sub(r"\$\d+|_\d+$", "", m.group(1)) if m else ""
            t = re.sub(r"\d{3,}", "", t)
            t = re.sub(r"^sym=(__\w*)?$", "sym=", t)
            b = re.search(r"b=(\S+) c=(\S+) ival=(\S+) tk=(\S+)", l)
            if k in ("call_ind", "var_binop", "set_lit", "set_binop"): cur.append((k, b.group(1), b.group(4)))
            elif k in ("const_str", "const_data", "proc_addr", "classref", "load_vmt", "virtual_call", "zero_sym", "lea", "load_sym", "store_sym", "const_set", "const_float"):
                cur.append((k, b.group(4) if b else "", t))
            else:
                cur.append((k, b.groups() if b else "", t))
    p.wait()
    if os.path.exists(out): os.unlink(out)
    return procs, p.returncode
bad = 0
for f in sys.argv[2:]:
    a, ra = dump(sys.argv[1], f, "")
    e, re_ = dump(sys.argv[1], f, ",n.eager")
    if ra or re_:
        print("rc", ra, re_, f); bad += ra != re_; continue
    names = []
    for n in a:
        if n not in e: continue
        left = [repr(q) for q in e[n]]
        miss = None
        for q in a[n]:
            if repr(q) in left: left.remove(repr(q))
            else: miss = q
        if miss is not None:
            x = miss
            y = max(e[n], key=lambda q: sum(1 for u, v in zip(q, x) if u == v))
            i = 0
            while i < min(len(x), len(y)) and x[i] == y[i]: i += 1
            names.append("%s@%d %s | %s" % (n, i, x[i:i+1], y[i:i+1]))
    if names:
        bad += 1
        print("DIFF", f, len(names)); [print("   ", n) for n in names[:12]]
    else: print("same", f, len(a), len(e))
sys.exit(bad > 0)
