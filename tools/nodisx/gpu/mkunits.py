#!/usr/bin/env python3
"""mkunits.py CCLOG ROOTS : the compile list of an all-pxx drmhost, for
onsite.sh, on stdout. HOST SIDE (record.sh runs it).

CCLOG is a logged gcc build of ONE drmhost target in a clean Rainyday
drivers/gpu tree (record.sh says how), one `cd DIR && gcc ARG...` per
compile. ROOTS is TAG=DIR,... : every path a compile names must lie under
one of them, and is written @TAG@/rest. onsite.sh replaces each with where
it unpacked that part. A path under no root is an error, because it would
only exist on this host.

One line per object, in link order (the host side first, then the kernel
and driver objects in the order gcc built them), words separated by single
spaces:

    OBJ KIND DIR SRC ARG...

  OBJ   the object's name in the on-site obj/ directory
  KIND  k  a kernel or driver object: compiled --freestanding, with gcc's
           predefined macros (the rump harness's gcc-predef.h) and
           --redefine-syms=redefine.syms. That is the Makefile's objcopy on
           every driver archive and on kernel.a.
        p  linux_page.c: k, plus the Makefile's vmap/vunmap rename
        h  a host object (drmhost.c, hc.c, pci.c, istolen.c, vfiodev.c):
           --shared-runtime --threadsafe, crtl's headers
  DIR   the directory the compile runs in
  SRC   the source

The method is the one the GPU census used (pxxcc.py's translation of gcc's
arguments). Python is needed only here. The target needs no python, ar,
objcopy or ld: the archives are never made, and pxx --link takes the
objects.
"""
import os, shlex, sys

log = sys.argv[1]
roots = []
for item in sys.argv[2].split(","):
    tag, _, d = item.partition("=")
    roots.append((os.path.realpath(d), "@" + tag + "@"))
roots.sort(key=lambda r: -len(r[0]))   # the most specific root first


def sub(p):
    p = os.path.normpath(p)
    rp = os.path.realpath(p)
    for cand in (p, rp):
        for root, tag in roots:
            if cand == root:
                return tag
            if cand.startswith(root + "/"):
                return tag + cand[len(root):]
    sys.exit("mkunits: %s is under no root (%s)" % (p, sys.argv[2]))


def translate(cwd, argv):
    """gcc argv -> (src, pxx args, hosted), as the census's pxxcc.py."""
    args, sysdirs, afterdirs, src, i = [], [], [], None, 0
    hosted = "-ffreestanding" not in argv and "-nostdinc" not in argv
    a = argv[1:]
    ipath = [os.path.normpath(os.path.join(cwd, x[2:] if x != "-I" else a[k + 1]))
             for k, x in enumerate(a) if x.startswith("-I") and (x != "-I" or k + 1 < len(a))]
    while i < len(a):
        x = a[i]
        if x in ("-I", "-D", "-U", "-include", "-imacros", "-isystem", "-idirafter", "-o", "-MF", "-MT", "-x"):
            i += 1
            v = a[i]
            if x == "-I":
                args.append("-I" + sub(os.path.join(cwd, v)))
            elif x == "-isystem":
                # searched after every -I dir (pxx has no -isystem)
                sysdirs.append("-I" + sub(os.path.join(cwd, v)))
            elif x == "-idirafter":
                afterdirs += ["-idirafter", sub(os.path.join(cwd, v))]
            elif x in ("-D", "-U"):
                args.append(x + v)
            elif x in ("-include", "-imacros"):
                # gcc looks a relative -include up in the cwd, then the -I path
                p = os.path.normpath(os.path.join(cwd, v))
                if not os.path.isabs(v) and not os.path.exists(p):
                    for d in ipath:
                        if os.path.exists(os.path.join(d, v)):
                            p = os.path.join(d, v)
                            break
                args += ["-include", sub(p)]
        elif x.startswith("-I"):
            args.append("-I" + sub(os.path.join(cwd, x[2:])))
        elif x.startswith("-D") or x.startswith("-U"):
            args.append(x)
        elif x in ("-nostdinc", "-fcommon"):
            args.append(x)
        elif x.startswith("-"):
            pass  # -O2 -g -W* -f* -m* -std=* -c: no pxx equivalent
        elif x.endswith(".c") or x.endswith(".S"):
            src = os.path.normpath(os.path.join(cwd, x))
        i += 1
    return src, args + sysdirs + afterdirs, hosted


host, kern, seen, names = [], [], set(), set()
for line in open(log):
    line = line.strip()
    if not line.startswith("cd "):
        continue
    cdpart, _, cmd = line.partition(" && ")
    cwd = shlex.split(cdpart)[1]
    argv = shlex.split(cmd)
    if "-c" not in argv or "-E" in argv or "-M" in argv or "-MM" in argv:
        continue
    src, args, hosted = translate(cwd, argv)
    if src is None or (cwd, src) in seen:
        continue
    seen.add((cwd, src))
    base = os.path.basename(src)[:-2]
    obj, n = base + ".o", 1
    while obj in names:          # nouveau repeats member names
        n += 1
        obj = "%s.%d.o" % (base, n)
    names.add(obj)
    for w in args:
        if " " in w:
            sys.exit("mkunits: an argument holds a space, which a unit line cannot carry: %r" % w)
    kind = "h" if hosted else ("p" if base == "linux_page" else "k")
    row = " ".join([obj, kind, sub(cwd), sub(src)] + args)
    (host if hosted else kern).append((base, row))
# drmhost.c first, as the Makefile's link line has it
host.sort(key=lambda r: r[0] != "drmhost")
for _, row in host + kern:
    print(row)
