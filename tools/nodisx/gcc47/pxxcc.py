#!/usr/bin/env python3
"""pxxcc.py [cc|cxx] GCC-ARGS...: the host compilers of gcc 4.7.4 (../gcc47) and
gcc 15 (../gcc15), with pxx doing every compile. Without cc or cxx: cc.

Each build.sh passes this as CC, CXX, CC_FOR_BUILD and CXX_FOR_BUILD to make,
after the top-level configure ran with gcc. A command that compiles one .c
or .cc/.cpp to a .o is translated and run by pxx; anything else (links,
preprocessing, gmp's assembly, and conftest files: the sub-directories
configure at make time, and their answers must be gcc's) goes to gcc/g++
unchanged (CC_REAL, CXX_REAL).

A pxx failure fails the build, and is logged. With PXXGCC_FALLBACK=1 the
file is then compiled by gcc instead, so one run lists every failure; such a
build is NOT a pxx-built gcc and build.sh never calls it a PASS.

Only -I/-D/-U/-include and -fno-exceptions/-fno-rtti have a meaning here.
Env: PXX, PXX_HOME, PXXGCC_PREDEF (gcc's C predefines, each #undef'd first),
PXXGCC_GLIBC=1 (C against glibc's headers, not pxx's own C library: gcc 15's
programs pass a FILE from libiberty's C to C++, which has glibc's),
PXXGCC_STD (a C -std= for pxx, e.g. gnu89), CC_REAL, CXX_REAL, PXXGCC_LOG (a directory: ok.txt, fail.txt),
PXXGCC_MEM_GB (address space per compile, default 10), PXXGCC_TIMEOUT (s),
PXXGCC_TRACE (print each pxx command), PXXGCC_LINK=pxx (links by pxx --link),
PXXGCC_PROBES=pxx (configure's compiles, links and -E by pxx too),
PXXGCC_NOHOST=1 (crtl's headers only, no /usr/include),
PXXGCC_CMDLOG=1 (with PXXGCC_LOG: cmds.txt gets `cc|link <TAB> cwd <TAB> argv`
for every pxx compile and link that is not a configure probe, the lines an
on-site recipe replays),
PXXGCC_OPT (pxx's own level, e.g. -O2; the build's -O flags are dropped).
"""
import os
import re
import resource
import shlex
import subprocess
import sys
import time

argv = sys.argv[1:]
lang = argv.pop(0) if argv[:1] in (['cc'], ['cxx']) else 'cc'
real = shlex.split(os.environ.get('CXX_REAL', 'g++') if lang == 'cxx' else os.environ.get('CC_REAL', 'gcc'))


def to_gcc():
    os.execvp(real[0], real + argv)


# PXXGCC_PROBES=pxx: configure's own compiles, links and -E go to pxx too,
# the on-site form (the target has no gcc to answer them). A probe that
# fails is an answer, not a build failure: nothing is logged in fail.txt
# and there is no gcc fallback. C only.
probes = os.environ.get('PXXGCC_PROBES') == 'pxx' and lang == 'cc'
# PXXGCC_NOHOST=1: crtl's headers only, never the host's /usr/include (the
# target has none); a header crtl lacks is then missing, as it is on site
nohost = ['--no-host-include'] if os.environ.get('PXXGCC_NOHOST') == '1' and lang == 'cc' else []


def preprocess_by_pxx():
    """`cc -E src` through `pxx --dump-pp`, which also prints the crtl
    sources pxx pulls in, spliced in where their header is included: the
    stretches whose line markers name lib/crtl/src are left out, so the
    output is the translation unit gcc -E would give."""
    flags, srcs, out, k = [], [], None, 0
    while k < len(argv):
        a = argv[k]
        k += 1
        if a in ('-I', '-D', '-U', '-include', '-isystem', '-iquote', '-o'):
            v = argv[k]
            k += 1
            if a == '-o':
                out = v
            elif a in ('-isystem', '-iquote'):
                flags.append('-I' + v)
            elif a == '-include':
                flags += ['-include', v]
            else:
                flags.append(a + v)
        elif a.startswith(('-I', '-D', '-U')):
            flags.append(a)
        elif not a.startswith('-'):
            srcs.append(a)
    if len(srcs) != 1:
        to_gcc()
    tmp = '%s.pxxpp.%d' % (os.path.basename(srcs[0]), os.getpid())
    cmd = [os.environ['PXX'], '--dump-pp'] + nohost + ['-include', os.environ['PXXGCC_PREDEF']] + flags + [srcs[0], tmp]
    p = subprocess.run(cmd, capture_output=True, text=True, errors='replace')
    if os.path.exists(tmp):
        os.unlink(tmp)
    if p.returncode != 0:
        sys.stderr.write(p.stderr or p.stdout[-2000:])
        sys.exit(p.returncode)
    keep, lines = True, []
    for ln in p.stdout.splitlines(True):
        if ln.startswith('# ') and '"' in ln:
            keep = '/lib/crtl/src/' not in ln
        if keep:
            lines.append(ln)
    text = ''.join(lines)
    if out and out != '-':
        with open(out, 'w') as f:
            f.write(text)
    else:
        sys.stdout.write(text)
    sys.exit(0)


def log(name, text):
    d = os.environ.get('PXXGCC_LOG')
    if d:
        with open(os.path.join(d, name), 'a') as f:
            f.write(text + '\n')


def link_by_pxx():
    """PXXGCC_LINK=pxx: a link of objects and archives goes to `pxx --link`,
    the on-site form (the target has no ld). -lNAME is libNAME.a on the -L
    path; the C library's own names are dropped, because crtl is compiled
    into every pxx object. ld's flags have no meaning there (archives are
    searched as one group). A source on the link line is compiled with -c
    through this wrapper first. A conftest or -shared link still goes to
    gcc; links.txt in PXXGCC_LOG records which way each went."""
    ins, dirs, libs, out, i = [], [], [], 'a.out', 0
    while i < len(argv):
        a = argv[i]
        i += 1
        if a == '-o':
            out = argv[i]
            i += 1
        elif a == '-L':
            dirs.append(argv[i])
            i += 1
        elif a.startswith('-L'):
            dirs.append(a[2:])
        elif a.startswith('-l'):
            libs.append(a[2:])
        elif a in ('-Xlinker', '-T', '-u', '-e', '-I', '-D', '-U', '-include', '-isystem', '-iquote',
                   '-MF', '-MT', '-MQ', '-x'):
            i += 1
        elif a.startswith('-'):
            pass
        else:
            ins.append(a)
    srcs = [x for x in ins if not x.endswith(('.o', '.a'))]
    if (os.path.basename(out).startswith('conftest') and not probes) or '-shared' in argv:
        log('links.txt', 'gcc\t' + os.getcwd() + '\t' + out)
        return False
    # `cc -o prog a.c b.o` (gmp's gen-* programs): each source compiled by
    # this wrapper with -c first, with the command's -I/-D/-U/-include
    flags, k = [], 0
    while k < len(argv):
        a = argv[k]
        if a in ('-I', '-D', '-U', '-include', '-isystem', '-iquote'):
            flags += [a, argv[k + 1]]
            k += 2
            continue
        if a.startswith(('-I', '-D', '-U', '-std=')):
            flags.append(a)
        k += 1
    for src in srcs:
        if not src.endswith(('.c', '.cc', '.cpp', '.cxx')):
            log('links.txt', 'gcc\t' + os.getcwd() + '\t' + out)
            return False
        obj = out + '.' + os.path.basename(src) + '.pxx.o'
        r = subprocess.run([sys.executable, os.path.abspath(__file__), lang, '-c'] + flags + [src, '-o', obj])
        if r.returncode != 0:
            log('links.txt', 'FAIL\t' + os.getcwd() + '\t' + out)
            sys.exit(r.returncode)
        ins[ins.index(src)] = obj
    for name in libs:
        hit = [os.path.join(d, 'lib%s.a' % name) for d in dirs if os.path.exists(os.path.join(d, 'lib%s.a' % name))]
        if hit:
            ins.append(hit[0])
        elif name not in ('c', 'm', 'pthread', 'dl', 'rt', 'gcc', 'gcc_s', 'gcc_eh'):
            sys.stderr.write('pxxcc.py: -l%s: no lib%s.a on the -L path\n' % (name, name))
            sys.exit(1)
    cmd = [os.environ['PXX'], '--link', '-o', out] + ins
    if os.environ.get('PXXGCC_TRACE'):
        sys.stderr.write('pxxcc.py: ' + ' '.join(cmd) + '\n')
    # the linker's chatter (`ok:`, section counts) would land in configure's
    # logs and in a probe's stderr check: shown only when the link fails
    p = subprocess.run(cmd, capture_output=True, text=True, errors='replace')
    if p.returncode != 0:
        sys.stderr.write(p.stdout + p.stderr)
    log('links.txt', ('pxx' if p.returncode == 0 else 'FAIL') + '\t' + os.getcwd() + '\t' + out)
    if p.returncode == 0 and os.environ.get('PXXGCC_CMDLOG') == '1' \
            and os.path.basename(out) not in ('a.out', 'conftest', 'conftest.exe'):
        log('cmds.txt', 'link\t' + os.getcwd() + '\t' + shlex.join(cmd))
    sys.exit(p.returncode)


if probes and '-E' in argv:
    preprocess_by_pxx()
if '-c' not in argv and '-E' not in argv and '-M' not in argv and '-MM' not in argv \
        and os.environ.get('PXXGCC_LINK') == 'pxx' and ('-o' in argv or probes):
    link_by_pxx()
if '-c' not in argv or '-E' in argv or '-M' in argv or '-MM' in argv:
    to_gcc()
srcs, args, dep, target, out, i = [], [], None, None, None, 0
while i < len(argv):
    a = argv[i]
    i += 1
    if a in ('-I', '-isystem', '-iquote', '-D', '-U', '-include', '-imacros', '-o', '-MF', '-MT', '-MQ', '-x'):
        v = argv[i]
        i += 1
        if a in ('-I', '-isystem', '-iquote'):
            args.append('-I' + v)
        elif a in ('-D', '-U'):
            args.append(a + v)
        elif a in ('-include', '-imacros'):
            args += ['-include', v]
        elif a == '-MF':
            dep = v
        elif a in ('-MT', '-MQ'):
            target = v
        elif a == '-o':
            out = v
    elif a.startswith(('-I', '-D', '-U')) or a in ('-fno-exceptions', '-fno-rtti'):
        args.append(a)
    elif not a.startswith('-'):
        srcs.append(a)
probe = os.path.basename(srcs[0]).startswith('conftest') if len(srcs) == 1 else False
if len(srcs) != 1 or (probe and not probes):
    to_gcc()
src = srcs[0]
cxx = src.endswith(('.cc', '.cpp', '.cxx')) or (lang == 'cxx' and src.endswith('.c'))
if not cxx and not src.endswith('.c'):
    to_gcc()
out = out or os.path.splitext(os.path.basename(src))[0] + '.o'
if not out.endswith('.o'):
    to_gcc()

cmd = [os.environ['PXX'], '-DPXX_NO_VECTORS=1'] + os.environ.get('PXXGCC_OPT', '').split()
if cxx:
    home = os.environ['PXX_HOME']
    cmd += ['--cxx17', '-c'] + args + [
        '-nostdinc', '-D__cplusplus=201703L', '-D__GNUG__=15', '-D__x86_64__=1', '-D__linux__=1',
        '-I/usr/include/c++/15', '-I/usr/include/x86_64-linux-gnu/c++/15',
        '-I/usr/lib/gcc/x86_64-linux-gnu/15/include', '-I/usr/include/x86_64-linux-gnu', '-I/usr/include',
        '-include', os.path.join(home, 'tools/cxx/gxx15-cxx17-predefs.h')]
else:
    args = [a for a in args if a not in ('-fno-exceptions', '-fno-rtti')]
    cmd += ['--emit-obj', '--threadsafe'] + nohost
    # the C dialect the host build means, e.g. gnu89 for gcc 4.7.4: its
    # predefines say __GNUC_GNU_INLINE__, and gmp.h's `extern __inline__`
    # must then give no external definition (pxx's -std=gnu89 does that)
    if os.environ.get('PXXGCC_STD'):
        cmd += ['-std=' + os.environ['PXXGCC_STD']]
    if os.environ.get('PXXGCC_GLIBC') == '1':
        # pxx's own predefines, no __GNUC__ 15: glibc would then use _Float32
        # and friends, which pxx's C does not have
        cmd += args + ['-nostdinc', '-D__x86_64__=1', '-D__linux__=1', '-D__USER_LABEL_PREFIX__=',
                       '-I/usr/lib/gcc/x86_64-linux-gnu/15/include', '-I/usr/include/x86_64-linux-gnu', '-I/usr/include']
    else:
        cmd += ['-include', os.environ['PXXGCC_PREDEF']] + args
cmd += [src, out]
if os.environ.get('PXXGCC_TRACE'):
    sys.stderr.write('pxxcc.py: ' + ' '.join(cmd) + '\n')


def cap():
    m = int(os.environ.get('PXXGCC_MEM_GB', '10')) << 30
    resource.setrlimit(resource.RLIMIT_AS, (m, m))


if os.path.exists(out):
    os.unlink(out)       # a stale object must not pass for this compile's
t0 = time.time()
try:
    p = subprocess.run(cmd, capture_output=True, text=True, errors='replace', preexec_fn=cap,
                       timeout=int(os.environ.get('PXXGCC_TIMEOUT', '3600')))
    rc, text = p.returncode, p.stdout + p.stderr
except subprocess.TimeoutExpired:
    rc, text = 124, 'error: timeout'
took = '%.0f' % (time.time() - t0)
where = os.path.relpath(os.path.abspath(src), os.environ.get('PXXGCC_TOP', '/'))
if probe and (rc != 0 or not os.path.exists(out)):
    # a probe's failure is configure's answer: its errors as a compiler's
    sys.stderr.write(text[-4000:])
    sys.exit(rc if 0 < rc < 126 else 1)
if rc != 0 or not os.path.exists(out):
    m = re.search(r'^.*(?:rror|out of memory).*$', text, re.M)
    log('fail.txt', '\t'.join([where, 'rc %d' % rc, took + 's', (m.group(0) if m else text[-200:]).replace('\n', ' ')[:400],
                               os.getcwd(), shlex.join(cmd)]))
    sys.stderr.write('pxxcc.py: pxx failed on %s (rc %d)\n%s\n' % (src, rc, text[-2000:]))
    if os.environ.get('PXXGCC_FALLBACK') == '1':
        to_gcc()
    sys.exit(rc if 0 < rc < 126 else 1)
if not probe:
    log('ok.txt', where + '\t' + took + 's')
    if os.environ.get('PXXGCC_CMDLOG') == '1':
        log('cmds.txt', 'cc\t' + os.getcwd() + '\t' + shlex.join(cmd))
# pxx writes no dependencies: record the source alone (build.sh builds clean)
if dep:
    with open(dep, 'w') as f:
        f.write('%s: %s\n' % (target or out, src))
