#!/usr/bin/env python3
"""record.py WORK RECIPEDIR: turn a finished GCC47_PROBES=pxx build (build.sh
pxx WORK) into the gcc 4.7.4 recipe onsite.sh replays with pxx, sh and
toybox-level tools only.

HOST SIDE. Reads WORK/pxxlog/cmds.txt (PXXGCC_CMDLOG: every pxx compile and
link of the build), WORK/make.log (the new gcc's own libgcc compiles) and the
build and install trees. Every absolute WORK path becomes @W@, which onsite.sh
replaces by its own work directory: what configure baked in (the prefix, the
-B paths, --with-as/--with-ld, the crtl header directory) then names the
on-site tree consistently. Writes:

  units     cc TAB dir TAB argv      one pxx compile (argv without the pxx
                                     program); dir relative to WORK
  archives  ar TAB archive TAB obj.. an archive the links read, its members
                                     in order (objects relative to WORK)
  links     link TAB dir TAB argv    the links of the programs the install
                                     ships (no generators: their outputs are
                                     in gen.tar)
  libgcc    xgcc TAB dir TAB argv    the new gcc's compiles of libgcc and its
                                     crt objects, then `ar` lines as above
  install   dest TAB src             an installed file and the build file it
                                     is a copy of (relative to WORK)
  gen.tar   every generated .c/.h/.def/.inc/.opt-style text file under
            WORK/build (what gcc's generators and configure wrote), and the
            installed files no build file matches (install-extra/<dest>)

Exit 1 when something cannot be placed (an archive member or an installed
file with no source): the recipe would be incomplete."""
import hashlib
import io
import os
import re
import shlex
import subprocess
import sys
import tarfile

W, R = os.path.realpath(sys.argv[1]), sys.argv[2]
os.makedirs(R, exist_ok=True)
SHIP = {'xgcc', 'cpp', 'cc1', 'cc1plus', 'g++', 'collect2', 'gcov', 'gcov-dump', 'gcc-ar', 'gcc-nm', 'gcc-ranlib',
        'lto-wrapper', 'Tcollect2', 'Tlto-wrapper'}


def sub(s):
    return s.replace(W, '@W@')


def rel(p):
    return os.path.relpath(os.path.realpath(p), W)


bad = []
units, links, objs = [], [], {}
for line in open(os.path.join(W, 'pxxlog/cmds.txt')):
    kind, cwd, cmd = line.rstrip('\n').split('\t', 2)
    argv = shlex.split(cmd)[1:]
    if kind == 'cc':
        out = os.path.normpath(os.path.join(cwd, argv[-1]))
        objs.setdefault(os.path.basename(out), []).append(out)
        units.append('cc\t%s\t%s' % (rel(cwd), sub(shlex.join(argv))))
    elif kind == 'link':
        out = argv[argv.index('-o') + 1]
        if os.path.basename(out) in SHIP:
            links.append(('link', cwd, argv))

def digest(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        h.update(f.read())
    return h.hexdigest()


# archives: every .a a shipped link reads, members from `ar t`, each matched to
# the recorded object of that name in the archive's directory tree
arch_lines, seen = [], set()


def ar_members(a):
    """(name, bytes) of each member, in order: the common ar format with
    GNU's `//` long-name table; the symbol table `/` is skipped."""
    data = open(a, 'rb').read()
    assert data[:8] == b'!<arch>\n', a
    pos, longnames, out = 8, b'', []
    while pos + 60 <= len(data):
        hdr = data[pos:pos + 60]
        name = hdr[:16].decode().rstrip()
        size = int(hdr[48:58].decode().strip())
        body = data[pos + 60:pos + 60 + size]
        pos += 60 + size + (size & 1)
        if name in ('/', '/SYM64/'):
            continue
        if name == '//':
            longnames = body
            continue
        if name.startswith('/') and name[1:].isdigit():
            off = int(name[1:])
            name = longnames[off:longnames.index(b'/\n', off)].decode()
        out.append((name.rstrip('/'), body))
    return out


def archive(a, cands):
    """an archive's members in order, each the recorded object with the
    same bytes (names repeat: gmp's mpz/ mpq/ mpf/ all have sub.o)"""
    a = os.path.realpath(a)
    if a in seen:
        return
    seen.add(a)
    members = []
    idx = cands.get('', None)
    if idx is None:
        # content -> object, over every recorded object (libtool renames a
        # repeated member lt94-powm.o, so names are no key)
        idx = {}
        for lst in list(cands.values()):
            for o in lst:
                if os.path.exists(o):
                    idx.setdefault(digest(o), o)
        cands[''] = idx
    for n, body in ar_members(a):
        hit = [idx[hashlib.sha256(body).hexdigest()]] if hashlib.sha256(body).hexdigest() in idx else []
        if not hit:
            bad.append('archive %s: member %s matches no recorded object' % (rel(a), n))
            continue
        members.append(rel(hit[0]))
    arch_lines.append('ar\t%s\t%s' % (rel(a), ' '.join(members)))


for _, cwd, argv in links:
    for x in argv:
        if x.endswith('.a'):
            archive(os.path.join(cwd, x), objs)
link_lines = ['link\t%s\t%s' % (rel(cwd), sub(shlex.join(argv))) for _, cwd, argv in links]

# the TARGET libraries: every compile by the new gcc (xgcc) make printed
# under build/x86_64-unknown-linux-gnu -- libgcc's own lines, and with C++
# libstdc++-v3's and libsupc++'s through libtool (`libtool: compile:  xgcc
# ...`). A parallel make interleaves its "Entering directory" lines, so a
# compile's directory is the one that holds its -o output; where two do
# (c++98/ and c++11/ share object names), the one whose .deps file names
# the same source.
tgt = os.path.join(W, 'build/x86_64-unknown-linux-gnu')
lg = os.path.join(tgt, 'libgcc')
xg = os.path.join(W, 'build/./gcc/xgcc')
byname = {}
for root, dirs, files in os.walk(tgt):
    for f in files:
        byname.setdefault(f, []).append(root)
SRC = re.compile(r'.*\.(c|cc|cpp|S|s)$')
lgl, lgobjs = [], {}
# a recipe line that goes on (`... \`) is joined with the next first
joined, acc = [], ''
for line in open(os.path.join(W, 'make.log')):
    line = line.rstrip('\n')
    if line.endswith('\\'):
        acc += line[:-1] + ' '
        continue
    joined.append(acc + line)
    acc = ''
for line in joined:
    if line.startswith('libtool: compile:'):
        line = line[len('libtool: compile:'):].lstrip()
    if not line.startswith(xg + ' ') or ' -c ' not in line:
        continue
    argv = shlex.split(line)
    out = argv[argv.index('-o') + 1] if '-o' in argv else None
    if out is None:
        bad.append('target compile without -o: ' + line[:200])
        continue
    src = [x for x in argv[1:] if SRC.match(x) and argv[argv.index(x) - 1] != '-o']
    # the directory a relative -o names its output from: strip the output's
    # own directory part off each place a file of that name sits
    od = os.path.dirname(os.path.normpath(out))
    cands = []
    for root in ([] if os.path.isabs(out) else byname.get(os.path.basename(out), [])):
        d = os.path.normpath(os.path.join(root, os.path.relpath('.', od))) if od else root
        if os.path.isfile(os.path.join(d, out)) and all(os.path.exists(os.path.join(d, x)) for x in src):
            cands.append(d)
    cands = sorted(set(cands))
    if len(cands) > 1 and src:
        stem = os.path.splitext(os.path.basename(out))[0]
        def names(d):
            for dep in (os.path.join(d, '.deps', stem + '.Plo'), os.path.join(d, '.deps', stem + '.Po')):
                if os.path.isfile(dep):
                    return src[-1] in open(dep, errors='replace').read()
            return False
        cands = [d for d in cands if names(d)] or cands
    if not cands:
        cands = [lg] if os.path.isfile(os.path.join(lg, out)) else []
    if len(cands) != 1:
        bad.append('target compile: %d directories hold %s: %s' % (len(cands), out, line[:160]))
        continue
    d = cands[0]
    lgobjs.setdefault(os.path.basename(out), []).append(os.path.normpath(os.path.join(d, out)))
    lgl.append('xgcc\t%s\t%s' % (rel(d), sub(shlex.join(argv[1:]))))
lgarch = []
tarch = []
for root, dirs, files in os.walk(tgt):
    for f in sorted(files):
        p = os.path.join(root, f)
        if f.endswith('.a') and not os.path.islink(p):
            tarch.append(p)
for p in sorted(tarch):
    n0 = len(arch_lines)
    archive(p, lgobjs)
    lgarch += arch_lines[n0:]
    del arch_lines[n0:]

# the install: each file under prefix, by content, to a build file
# what the replay produces: compiled objects, archives, link outputs; an
# installed file maps to one of those (or to a generated file) by content
GEN = re.compile(r'.*\.(c|h|def|inc|opt|list|tab|ver|awk|gperf)$')
produced = set()
for lst in list(objs.values()) + list(lgobjs.values()):
    produced.update(os.path.realpath(o) for o in lst if o)
for _, cwd, argv in links:
    produced.add(os.path.realpath(os.path.join(cwd, argv[argv.index('-o') + 1])))
# and the archives the replay makes (libgcc's among them: build/gcc's
# libgcc.a is make's copy of the libgcc directory's)
for l in arch_lines + lgarch:
    produced.add(os.path.realpath(os.path.join(W, l.split('\t')[1])))
bysum = {}
for root, dirs, files in os.walk(os.path.join(W, 'build')):
    for f in files:
        p = os.path.join(root, f)
        if os.path.islink(p) or not os.path.isfile(p):
            continue
        if os.path.realpath(p) in produced or f.endswith('.a') or GEN.match(f):
            bysum.setdefault(digest(p), []).append(p)
inst, extra = [], []
pre = os.path.join(W, 'prefix')
for root, dirs, files in os.walk(pre):
    for f in files:
        p = os.path.join(root, f)
        if os.path.islink(p):
            continue
        cand = bysum.get(digest(p), [])
        # an archive the links did not read (the installed libiberty.a) is
        # recorded too
        pick = None
        for c in cand:
            if os.path.realpath(c) in produced or GEN.match(c):
                pick = c
                break
        if pick is None:
            for c in cand:
                if c.endswith('.a'):
                    archive(c, objs)
                    pick = c
                    break
        if pick:
            inst.append('%s\t%s' % (rel(p), rel(pick)))
        else:
            extra.append(p)

# generated text files under build, and the predefines pxx is given
gen = [os.path.join(W, 'predefh.h')]
for root, dirs, files in os.walk(os.path.join(W, 'build')):
    for f in files:
        p = os.path.join(root, f)
        if GEN.match(f) and os.path.isfile(p) and not os.path.islink(p):
            gen.append(p)

# the symlinks configure made in the build tree (gmp links its mpn sources
# and gmp-mparam.h there): `link TAB target`, an absolute target as @W@
syml = []
for root, dirs, files in os.walk(os.path.join(W, 'build')):
    for f in files + dirs:
        p = os.path.join(root, f)
        if os.path.islink(p):
            # the link's own path (rel() would follow it to its target)
            syml.append('%s\t%s' % (os.path.relpath(os.path.join(os.path.realpath(root), f), W),
                                     sub(os.readlink(p))))
with open(os.path.join(R, 'symlinks'), 'w') as f:
    f.write('\n'.join(syml) + '\n')
# each line's directory, and the one its -o writes into (cc1plus's objects
# go to cp/ under build/gcc, which no compile runs in)
unit_dirs = set()
for l in units + link_lines + lgl:
    d, args = l.split('\t')[1], shlex.split(l.split('\t', 2)[2])
    unit_dirs.add(d)
    # gcc's -o, or pxx's own `--emit-obj SRC OUT`, the output last
    o = args[args.index('-o') + 1] if '-o' in args else (args[-1] if args else '')
    if o:
        if not o.startswith('@W@') and not os.path.isabs(o):
            unit_dirs.add(os.path.normpath(os.path.join(d, os.path.dirname(o))))
unit_dirs = sorted(unit_dirs)
with open(os.path.join(R, 'dirs'), 'w') as f:
    f.write('\n'.join(unit_dirs) + '\n')

with tarfile.open(os.path.join(R, 'gen.tar'), 'w') as t:
    for p in gen:
        data = open(p, 'rb').read()
        try:
            txt = data.decode('utf-8')
            if W in txt:
                data = sub(txt).encode('utf-8')
        except UnicodeDecodeError:
            pass
        ti = tarfile.TarInfo(rel(p))
        ti.size, ti.mode = len(data), 0o644
        t.addfile(ti, io.BytesIO(data))
    for p in extra:
        data = open(p, 'rb').read()
        ti = tarfile.TarInfo('install-extra/' + rel(p))
        ti.size, ti.mode = len(data), os.stat(p).st_mode & 0o777
        t.addfile(ti, io.BytesIO(data))

for name, rows in (('units', units), ('archives', arch_lines), ('links', link_lines),
                   ('libgcc', lgl + lgarch), ('install', inst)):
    with open(os.path.join(R, name), 'w') as f:
        f.write('\n'.join(rows) + '\n')
for b in bad:
    sys.stderr.write('record: ' + b + '\n')
left = [l for l in open(os.path.join(R, 'units')).read().split('\n') if '/home/' in l or '/srv/' in l]
print('record: %d units, %d archives, %d links, %d libgcc lines, %d installed (%d extra), %d generated; %d problems, %d host paths left'
      % (len(units), len(arch_lines), len(link_lines), len(lgl) + len(lgarch), len(inst), len(extra), len(gen), len(bad), len(left)))
sys.exit(1 if bad else 0)
