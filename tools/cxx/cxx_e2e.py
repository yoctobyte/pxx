#!/usr/bin/env python3
"""End-to-end C++17 census: small programs over libstdc++ 15 (tools/cxx/e2e/),
each compiled by pxx --cxx17, run, and compared with g++'s build.

    python3 -I tools/cxx/cxx_e2e.py [OUT.tsv] [name ...]

Writes probe / status / first error, status being same, diff (runs, output
differs), error (does not compile), crash (the compiler died), timeout, or
no-gxx. At most 3 at a time, under nice. A summary groups the failing
probes by their first error: fix the most common one first.
"""
import os, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from collections import Counter

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
PXX = os.environ.get('PXX', os.path.join(REPO, 'compiler', 'pascal26'))
PROBES = os.path.join(REPO, 'tools', 'cxx', 'e2e')
ARGS = ['--cxx17', '-nostdinc', '-D__cplusplus=201703L', '-D__GNUG__=15',
        '-D__x86_64__=1', '-D__linux__=1',
        '-I/usr/include/c++/15', '-I/usr/include/x86_64-linux-gnu/c++/15',
        '-I/usr/lib/gcc/x86_64-linux-gnu/15/include',
        '-I/usr/include/x86_64-linux-gnu', '-I/usr/include',
        '-include', os.path.join(REPO, 'tools', 'cxx', 'gxx15-cxx17-predefs.h')]
TMP = os.environ.get('TESTTMP', tempfile.gettempdir())


def run(cmd, timeout):
    return subprocess.run(['nice', '-n', '15'] + cmd, capture_output=True, text=True,
                          errors='replace', timeout=timeout)


def output(exe):
    try:
        r = subprocess.run([exe], capture_output=True, text=True, errors='replace', timeout=30)
        return r.stdout + r.stderr + 'rc=%d' % r.returncode
    except subprocess.TimeoutExpired:
        return 'TIMEOUT'


def first_error(text):
    for line in text.splitlines():
        if 'error' in line:
            m = re.sub(r'^pascal26:\d+: ', '', line.strip())
            return m[:220]
    return text.strip().splitlines()[-1][:220] if text.strip() else ''


def probe(name):
    src = os.path.join(PROBES, name + '.cpp')
    exe = os.path.join(TMP, 'e2e_' + name)
    gxx = exe + '.gxx'
    try:
        g = run(['g++', '-std=c++17', '-w', '-o', gxx, src], 300)
    except subprocess.TimeoutExpired:
        return name, 'no-gxx', 'g++ timed out'
    if g.returncode != 0:
        return name, 'no-gxx', first_error(g.stderr)
    try:
        p = run([PXX] + ARGS + [src, exe], 600)
    except subprocess.TimeoutExpired:
        return name, 'timeout', ''
    if p.returncode < 0 or p.returncode > 128:
        return name, 'crash', 'signal %d' % (p.returncode if p.returncode > 128 else -p.returncode)
    if p.returncode != 0:
        return name, 'error', first_error(p.stdout + p.stderr)
    if output(exe) == output(gxx):
        return name, 'same', ''
    return name, 'diff', ''


def main():
    out = sys.argv[1] if len(sys.argv) > 1 and sys.argv[1].endswith('.tsv') else None
    names = [a for a in sys.argv[1:] if not a.endswith('.tsv')]
    if not names:
        names = sorted(f[:-4] for f in os.listdir(PROBES) if f.endswith('.cpp'))
    with ThreadPoolExecutor(max_workers=3) as ex:
        rows = list(ex.map(probe, names))
    lines = ['probe\tstatus\tfirst error']
    for n, st, err in rows:
        lines.append('%s\t%s\t%s' % (n, st, err))
        print('%-16s %-8s %s' % (n, st, err))
    if out:
        open(out, 'w').write('\n'.join(lines) + '\n')
    c = Counter(st for _, st, _ in rows)
    print('\n' + ', '.join('%s %d' % (k, v) for k, v in sorted(c.items())))
    errs = Counter(re.sub(r'`[^`]*`', '`X`', re.sub(r'^.*?C\+\+: ', '', e))
                   for _, st, e in rows if st == 'error')
    for e, k in errs.most_common():
        print('%3d  %s' % (k, e))


if __name__ == '__main__':
    main()
