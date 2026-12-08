#!/usr/bin/env python3
"""For each C++17 libstdc++ 15 header, the FIRST error pxx's typed C++17
frontend reports on a translation unit that only includes it.

    python3 -I tools/cxx/cxx_first_error.py [OUT.tsv]

Runs `pascal26` with the trunk's C++ command line (ARGS below) on `#include <H>` for every header in the census, at most 3
at a time, and writes header / status / first error / where. The header
list is the census's own (libstdcxx15-census.tsv); status is ok, error,
timeout or crash. A summary groups the headers by their first error, which
is the order to fix things in: one parse error often stops many headers.
"""
import os, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from collections import Counter

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
PXX = os.environ.get('PXX', os.path.join(REPO, 'compiler', 'pascal26'))
CENSUS = os.path.join(REPO, 'tools', 'cxx', 'libstdcxx15-census.tsv')
# The trunk's C++ mode: glibc's headers, NOT crtl's -- libstdc++ is
# configured against glibc (__locale_t and friends), so -nostdinc and gcc's
# own include path. With crtl's headers the C wrappers (<cstdio>, ...)
# stopped in crtl's sources instead of in anything of the header's.
ARGS = ['--cxx17-ast', '-nostdinc', '-D__cplusplus=201703L', '-D__GNUG__=15',
        '-D__x86_64__=1', '-D__linux__=1',
        '-I/usr/include/c++/15', '-I/usr/include/x86_64-linux-gnu/c++/15',
        '-I/usr/lib/gcc/x86_64-linux-gnu/15/include',
        '-I/usr/include/x86_64-linux-gnu', '-I/usr/include',
        # g++ 15's predefined __cpp_* feature macros, as the trunk's --cxx17
        # driver will predefine them; without them the headers take their
        # pre-C++17 branches
        '-include', os.path.join(REPO, 'tools', 'cxx', 'gxx15-cxx17-predefs.h')]


def headers():
    hs = set()
    for line in open(CENSUS):
        f = line.rstrip('\n').split('\t')
        if f[0] == 'kind' or len(f) < 6:
            continue
        hs.update(f[5].split())
    return sorted(hs)


def run(h, tmp):
    src = os.path.join(tmp, re.sub(r'\W', '_', h) + '.cpp')
    with open(src, 'w') as fh:
        fh.write('#include <%s>\nint main() { return 0; }\n' % h)
    try:
        p = subprocess.run(['nice', '-n', '15', PXX] + ARGS + [src, src + '.out'],
                           capture_output=True, text=True, timeout=120)
    except subprocess.TimeoutExpired:
        return h, 'timeout', '', ''
    text = p.stdout + p.stderr
    m = re.search(r'error: (\S+?):(\d+): (.*)', text)
    if m:
        where = '%s:%s' % (m.group(1).replace('/usr/include/c++/15/', '')
                           .replace('/usr/include/x86_64-linux-gnu/c++/15/', ''), m.group(2))
        return h, 'error', m.group(3).strip(), where
    m = re.search(r'error: (.*)', text)
    if m:
        return h, 'error', m.group(1).strip(), ''
    if p.returncode != 0:
        return h, 'crash', 'exit %d' % p.returncode, ''
    return h, 'ok', '', ''


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(REPO, 'tools', 'cxx', 'cxx17-first-error.tsv')
    with tempfile.TemporaryDirectory(dir=os.environ.get('TESTTMP')) as tmp:
        with ThreadPoolExecutor(3) as ex:
            rows = list(ex.map(lambda h: run(h, tmp), headers()))
    with open(out, 'w') as fh:
        fh.write('header\tstatus\tfirst_error\twhere\n')
        for r in rows:
            fh.write('\t'.join(r) + '\n')
    st = Counter(r[1] for r in rows)
    print('headers %d: %s' % (len(rows), ', '.join('%s %d' % kv for kv in sorted(st.items()))))
    groups = Counter((r[2], r[3]) for r in rows if r[1] == 'error')
    for (msg, where), n in groups.most_common():
        print('%3d  %-45s %s' % (n, where, msg))


if __name__ == '__main__':
    main()
