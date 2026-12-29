#!/usr/bin/env python3
"""Replay a kernel build's C compile commands through pxx and count.

Usage: census.py BUILD_DIR PXX OUT_DIR [-j N] [--only LIST] [--keep]

BUILD_DIR is a finished gcc build (O=... of Linux, with the .*.o.cmd files
kbuild writes). For every C source there, pxx compiles it to an object with
the command's -I/-D/-U/-include/-isystem/-nostdinc and the kernel's own code
model flags (none for a host program: no -nostdinc); the rest of gcc's
flags are left out. OUT_DIR gets one .log per
file, the objects (with --keep), and summary.txt: the count of files that
compiled and the first error line of each that did not, grouped.

goal-compile-linux-tinyconfig
"""
import os, re, shlex, subprocess, sys, collections
from concurrent.futures import ThreadPoolExecutor

PXX_FLAGS = ['--emit-obj', '-O2', '-ffreestanding', '-mcmodel=kernel',
             '-mno-red-zone', '-mgeneral-regs-only']
# a host program (scripts/kconfig, scripts/basic): built against the host
# libc, so none of the kernel's code model flags
HOST_FLAGS = ['--emit-obj', '-O2']


# a position-independent executable (arch/x86/boot/compressed: -fPIE,
# -mcmodel=small, linked -pie with no run-time relocation allowed)
PIE_FLAGS = ['--emit-obj', '-O2', '-ffreestanding', '-fPIE',
             '-mno-red-zone', '-mgeneral-regs-only']


def flags_for(cmd):
    toks = shlex.split(cmd)
    if '-nostdinc' not in toks:
        return HOST_FLAGS
    # -fPIC too: arch/x86/boot/startup (run at its physical address before
    # the kernel's mapping) and the vDSO; kernel-model code there kept
    # absolute R_X86_64_32S references
    if '-fPIE' in toks or '-fpie' in toks or '-fPIC' in toks or '-fpic' in toks:
        return PIE_FLAGS
    return PXX_FLAGS


def commands(build):
    for root, _dirs, files in os.walk(build):
        for f in files:
            if not (f.startswith('.') and f.endswith('.o.cmd')):
                continue
            path = os.path.join(root, f)
            src = cmd = None
            with open(path, errors='replace') as fh:
                for line in fh:
                    if line.startswith('savedcmd_'):
                        cmd = line.split(':=', 1)[1].strip()
                    elif line.startswith('source_'):
                        src = line.split(':=', 1)[1].strip()
                    if src and cmd:
                        break
            if src and cmd and src.endswith('.c'):
                yield os.path.relpath(path, build), src, cmd


def pxx_args(cmd):
    toks = shlex.split(cmd)
    out = []
    i = 0
    while i < len(toks):
        t = toks[i]
        if t in ('-I', '-D', '-U'):
            out.append(t + toks[i + 1])        # pxx wants -Idir
            i += 2
            continue
        if t in ('-include', '-isystem'):
            out += [t, toks[i + 1]]
            i += 2
            continue
        # -fcf-protection: endbr64 at every entry (CONFIG_X86_KERNEL_IBT);
        # -funsigned-char: Linux 6.2+ builds every char unsigned
        if t == '-nostdinc' or re.match(r'-[IDU].', t) or t.startswith('-fcf-protection') or \
                t in ('-funsigned-char', '-fsigned-char'):
            out.append(t)
        i += 1
    return out


def main():
    a = sys.argv[1:]
    jobs = 4
    only = None
    keep = False
    if '-j' in a:
        k = a.index('-j'); jobs = int(a[k + 1]); del a[k:k + 2]
    if '--only' in a:
        k = a.index('--only'); only = set(open(a[k + 1]).read().split()); del a[k:k + 2]
    if '--keep' in a:
        a.remove('--keep'); keep = True
    build, pxx, out = a
    build = os.path.abspath(build); pxx = os.path.abspath(pxx); out = os.path.abspath(out)
    os.makedirs(out, exist_ok=True)
    work = sorted(commands(build), key=lambda w: w[1])
    if only is not None:
        work = [w for w in work if os.path.basename(w[1]) in only or w[1] in only]

    def run(w):
        rel, src, cmd = w
        name = rel.replace('/', '__').replace('.o.cmd', '')
        obj = os.path.join(out, name + '.o')
        log = os.path.join(out, name + '.log')
        # a failed compile must not leave the last run's object behind: a
        # boot from OUT_DIR would take that stale object for this one
        if os.path.exists(obj):
            os.unlink(obj)
        argv = ['timeout', '-k', '5', '300', pxx] + flags_for(cmd) + pxx_args(cmd) + [src, obj]
        p = subprocess.run(argv, cwd=build, stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, errors='replace')
        with open(log, 'w') as fh:
            fh.write(' '.join(shlex.quote(x) for x in argv) + '\n' + p.stdout)
        ok = p.returncode == 0 and os.path.exists(obj)
        first = ''
        if not ok:
            for line in p.stdout.splitlines():
                if re.search(r'error|Error|fatal|Fatal', line):
                    first = line.strip()
                    break
            if not first:
                first = 'rc=%d %s' % (p.returncode, (p.stdout.strip().splitlines() or [''])[-1][:160])
        if ok and not keep:
            os.unlink(obj)
        return src, ok, first

    with ThreadPoolExecutor(jobs) as ex:
        res = list(ex.map(run, work))
    good = [r for r in res if r[1]]
    bad = [r for r in res if not r[1]]
    groups = collections.Counter()
    for _src, _ok, first in bad:
        key = re.sub(r'^.*?(error|Error|fatal|Fatal)', r'\1', first)
        key = re.sub(r'\d+', 'N', key)[:120]
        groups[key] += 1
    with open(os.path.join(out, 'summary.txt'), 'w') as fh:
        fh.write('compiled %d of %d\n\n' % (len(good), len(res)))
        for k, n in groups.most_common():
            fh.write('%4d  %s\n' % (n, k))
        fh.write('\n')
        for src, _ok, first in sorted(bad):
            fh.write('%s: %s\n' % (os.path.relpath(src, build) if src.startswith(build) else src, first))
        fh.write('\nok:\n')
        for src, _ok, _f in sorted(good):
            fh.write(src + '\n')
    print('compiled %d of %d' % (len(good), len(res)))


if __name__ == '__main__':
    main()
