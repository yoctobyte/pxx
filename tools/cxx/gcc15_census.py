#!/usr/bin/env python3
"""gcc 15.2 census: the FIRST error pxx's C++17 frontend reports on each of
gcc's own host C++ files -- the files a C-only `make all-gcc` compiles --
with gcc's own -I/-D flags, -fno-exceptions -fno-rtti, as gcc builds itself.
The headline milestone is pxx compiling gcc; this is the order to get there
in: one header bug usually stops hundreds of files.

    GCC15_BUILD=<build dir> python3 -I tools/cxx/gcc15_census.py OUT.tsv [file.cc ...]

file.cc is relative to gcc's source gcc/ directory (default: every host
object's source). Writes file / status / first error, status being ok,
error, crash or timeout, and prints the errors grouped by message and by
where they stop. 3 at a time, under nice; ~15 min for all 639 files.

Setup, once (no install; about 10 minutes with 3 jobs):

    mkdir -p $G && cd $G           # e.g. G=/data/tmp/gccsrc
    curl -LO https://ftp.gnu.org/gnu/gcc/gcc-15.2.0/gcc-15.2.0.tar.xz
    tar xf gcc-15.2.0.tar.xz
    (cd gcc-15.2.0 && ./contrib/download_prerequisites --no-isl --no-graphite)
    mkdir build && cd build
    ../gcc-15.2.0/configure --disable-bootstrap --enable-languages=c \\
        --disable-multilib --without-isl --disable-nls --disable-libsanitizer
    make -j3 all-gmp all-mpfr all-mpc all-libiberty all-libcpp all-libdecnumber \\
        all-libbacktrace all-build-libiberty all-build-libcpp all-build-fixincludes configure-gcc
    # then the generated headers ($(generated_files) is a variable, not a target):
    cd gcc && printf 'p:\\n\\t@echo $(generated_files)\\n' > /tmp/p.mk && \\
        make -j3 $(make -s -f Makefile -f /tmp/p.mk p)

GCC15_BUILD is that build directory (the one holding gcc/). The compile
flags and the object list are read from its gcc/Makefile with make -n.
"""
import os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from collections import Counter

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
PXX = os.environ.get('PXX', os.path.join(REPO, 'compiler', 'pascal26'))
SYS = ['-nostdinc', '-D__cplusplus=201703L', '-D__GNUG__=15',
       '-D__x86_64__=1', '-D__linux__=1',
       '-I/usr/include/c++/15', '-I/usr/include/x86_64-linux-gnu/c++/15',
       '-I/usr/lib/gcc/x86_64-linux-gnu/15/include',
       '-I/usr/include/x86_64-linux-gnu', '-I/usr/include',
       '-include', os.path.join(REPO, 'tools', 'cxx', 'gxx15-cxx17-predefs.h')]


def setup():
    top = os.environ.get('GCC15_BUILD')
    if not top or not os.path.isfile(os.path.join(top, 'gcc', 'Makefile')):
        sys.exit('set GCC15_BUILD to a configured gcc 15.2 build directory (see the docstring)')
    build = os.path.join(top, 'gcc')
    src = os.path.normpath(os.path.join(build, subprocess.run(
        ['make', '-s', '-f', 'Makefile', '-f', '-', 'p'], cwd=build, capture_output=True, text=True,
        input='p:\n\t@echo $(srcdir)\n').stdout.strip()))
    objs = subprocess.run(['make', '-s', '-f', 'Makefile', '-f', '-', 'p'], cwd=build, capture_output=True,
                          text=True, input='p:\n\t@echo $(ALL_HOST_OBJS)\n').stdout.split()
    # gcc's own flags: those of an ordinary host object
    n = subprocess.run(['make', '-n', '-W', os.path.join(src, 'bitmap.cc'), 'bitmap.o'], cwd=build,
                       capture_output=True, text=True).stdout.replace('\\\n', ' ')
    line = next(l for l in n.splitlines() if ' -c ' in l and 'bitmap.cc' in l)
    flags = [a for a in line.split() if a.startswith(('-I', '-D'))]
    # and each object's own, CFLAGS-<obj> (toplev.o's -DTARGET_NAME=\"...\");
    # echo under the shell, as make's recipe passes them, keeps the quotes
    # a string-valued -D needs
    rules = 'p:\n' + ''.join('\t@echo "%s|$(CFLAGS-%s)"\n' % (o, o) for o in objs)
    per = {}
    for l in subprocess.run(['make', '-s', '-f', 'Makefile', '-f', '-', 'p'], cwd=build, capture_output=True,
                            text=True, input=rules).stdout.splitlines():
        o, _, extra = l.partition('|')
        extra = [a for a in extra.split() if a.startswith(('-I', '-D'))]
        if extra:
            per[o] = extra
    return build, src, objs, flags, per


def main():
    out = sys.argv[1]
    build, src, objs, flags, per = setup()
    if sys.argv[2:]:
        files = [os.path.join(src, f) for f in sys.argv[2:]]
    else:
        files = []
        for o in objs:
            for d in (src, build):
                p = os.path.join(d, o[:-2] + '.cc')
                if os.path.exists(p):
                    files.append(p)
                    break
    tmp = os.path.join(os.environ.get('TESTTMP', '/tmp'), 'gcc15_census')
    os.makedirs(tmp, exist_ok=True)

    def run(f):
        name = os.path.relpath(f, src) if f.startswith(src) else os.path.relpath(f, build)
        obj = os.path.join(tmp, re.sub(r'\W', '_', name) + '.o')
        try:
            p = subprocess.run(['nice', '-n', '15', PXX, '--cxx17', '-c', '-fno-exceptions', '-fno-rtti'] +
                               flags + per.get(re.sub(r'\.cc$', '.o', name), []) + SYS + [f, obj], capture_output=True, text=True, timeout=300,
                               cwd=build, env=dict(os.environ, PXX_HOME=REPO))
        except subprocess.TimeoutExpired:
            return name, 'timeout', ''
        text = p.stdout + p.stderr
        if p.returncode < 0 or 'Segmentation' in text or 'Runtime error' in text:
            return name, 'crash', 'signal %d' % -p.returncode if p.returncode < 0 else 'runtime error'
        m = re.search(r'error: (.*)', text)
        if m:
            e = m.group(1).strip().replace('/usr/include/c++/15/', '').replace(src + '/', '')
            e = re.sub(r'(\.\./)+gcc-[\d.]+/gcc/', '', e)
            return name, 'error', e[:300]
        return name, 'ok' if p.returncode == 0 else 'fail', ''

    with ThreadPoolExecutor(3) as ex:
        res = list(ex.map(run, files))
    with open(out, 'w') as fh:
        fh.write('file\tstatus\tfirst error\n')
        for r in res:
            fh.write('\t'.join(r) + '\n')
    print(', '.join('%s %d' % kv for kv in sorted(Counter(r[1] for r in res).items())))
    errs = [r[2] for r in res if r[1] == 'error']
    for k, v in Counter(re.sub(r'^\S+:\d+: ', '', e) for e in errs).most_common(25):
        print('%4d  %s' % (v, k[:160]))
    print('-- where')
    for k, v in Counter(e.split(': C++')[0] for e in errs).most_common(15):
        print('%4d  %s' % (v, k[:160]))


main()
