#!/usr/bin/env python3
"""check.py DIR: did pxx make every part of the image? (allpxx.sh)

DIR has kcc.log, ld.log and as.log and the O= tree out/. Every input of
every nld link (its objects, the members of its thin archives, its -T
script) must be something pxx made: a kcc.py pxx-* output, or the output of
an earlier nld link (whose own inputs are checked the same way), or a
source file of the kernel tree (arch/x86/boot/setup.ld), or X.pi.o, GNU
objcopy's symbol-renamed copy of pxx's X.o. Prints the counts,
the GNU as/ld calls (host programs), the probes gcc answered, and every
input that fails; exits 1 if one does.
goal-linux-compiled-entirely-by-pxx
"""
import os, sys, subprocess, shlex, collections

A = sys.argv[1]
O = os.path.join(A, 'out')


def rows(name):
    p = os.path.join(A, name)
    return [l.rstrip('\n').split('\t') for l in open(p, errors='replace')] if os.path.exists(p) else []


def absp(cwd, p):
    return os.path.normpath(p if os.path.isabs(p) else os.path.join(cwd, p))


kinds = collections.Counter()
made = set()
bad = []
for r in rows('kcc.log'):
    kinds[r[0]] += 1
    if r[0].startswith('pxx-'):
        made.add(absp(r[1], r[2]))
    elif r[0] in ('FAIL', 'REFUSED'):
        bad.append('kcc %s: %s' % (r[0], r[2]))
print('kcc.py calls:', ', '.join('%s %d' % kv for kv in sorted(kinds.items())))

ARGOPT = {'-o', '-T', '-m', '-e', '-z', '-soname', '-h', '-Map', '--defsym', '-L', '--script', '-u',
          '--hash-style', '--build-id', '-Ttext', '--sort-section', '-plugin', '-plugin-opt', '-dynamic-linker'}
nld_out = set()
nld_calls = []
gnu_ld = []
for r in rows('ld.log'):
    if r[0] == 'nld':
        t = shlex.split(r[2])
        out = t[t.index('-o') + 1] if '-o' in t else 'a.out'
        nld_out.add(absp(r[1], out))
        nld_calls.append((r[1], t, out))
    else:
        gnu_ld.append(r)
print('nld links:', len(nld_calls))
for cwd, t, out in nld_calls:
    print('   ', os.path.relpath(absp(cwd, out), O))


def members(ar):
    p = subprocess.run(['ar', 't', ar], capture_output=True, text=True)
    for m in p.stdout.split():
        for base in (O, os.path.dirname(ar)):
            q = os.path.normpath(os.path.join(base, m))
            if os.path.exists(q):
                yield q
                break
        else:
            yield 'MISSING:' + m


checked = 0
renamed = set()
srcroot = None
for cwd, t, out in nld_calls:
    i = 0
    while i < len(t):
        a = t[i]
        i += 1
        if a in ARGOPT:
            v = t[i] if i < len(t) else ''
            i += 1
            if a in ('-T', '--script'):
                p = absp(cwd, v)
                if p not in made and not (p.endswith('setup.ld') and '/linux-' in p):
                    bad.append('script %s of %s' % (p, out))
                checked += 1
            continue
        if a.startswith('-'):
            continue
        p = absp(cwd, a)
        ins = list(members(p)) if p.endswith('.a') else [p]
        for q in ins:
            checked += 1
            # arch/x86/boot/startup's X.pi.o: GNU objcopy --prefix-symbols=__pi_
            # of pxx's X.o (symbol names only)
            if q.endswith('.pi.o') and q[:-5] + '.o' in made:
                renamed.add(os.path.relpath(q, O))
                continue
            if q not in made and q not in nld_out:
                bad.append('input %s of %s' % (q, os.path.relpath(absp(cwd, out), O)))
print('link inputs checked:', checked)
print('pxx objects renamed by GNU objcopy (--prefix-symbols=__pi_):', len(renamed))
for r in sorted(renamed):
    print('   ', r)

host_as = [r for r in rows('as.log')]
tree_as = [r for r in host_as if absp(r[1], r[2]).startswith(O + '/') and
           not os.path.relpath(absp(r[1], r[2]), O).startswith(('scripts/', 'tools/', 'arch/x86/tools/', 'usr/'))]
print('GNU as calls (gcc compiling host programs and probes):', len(host_as))
for r in sorted(set(os.path.relpath(absp(r[1], r[2]), O) for r in host_as if absp(r[1], r[2]).startswith(O + '/')))[:80]:
    print('   ', r)
print('GNU ld calls (host programs linked by gcc):', len(gnu_ld))
outs = []
for r in gnu_ld:
    t = r[2].split()
    if '-o' in t:
        outs.append(os.path.relpath(absp(r[1], t[t.index('-o') + 1]), O))
for o in sorted(set(outs)):
    print('   ', o)
for r in tree_as:
    if absp(r[1], r[2]) in nld_out or any(absp(r[1], r[2]) == x for x in made):
        bad.append('GNU as wrote %s' % r[2])
probes = [r for r in rows('kcc.log') if r[0] == 'probe']
print('probes answered by gcc (Kconfig and kbuild compiler tests):', len(probes))
if bad:
    print('NOT ALL PXX:', len(bad))
    for b in bad[:60]:
        print('   ', b)
    sys.exit(1)
print('every link input is pxx-made: compiled, assembled or linked by pxx')
