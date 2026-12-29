#!/usr/bin/env python3
"""kcc.py GCC-ARGS...: the CC of an all-pxx Linux build (allpxx.sh).

kbuild runs CC for four things, and each that makes a part of the image is
done by pxx here:
  -c x.c   compiled by pxx (the flags of census.py; -m16, the real-mode
           setup, by pxx --target=i386 -m16)
  -c x.S   preprocessed and assembled by pxx (its gas front end)
  -E x.lds.S -o x.lds
           a linker script, preprocessed by pxx (--dump-pp on a .S)
  -S x.c -o x.s
           asm-offsets.c and bounds.c: kbuild reads their DEFINE() strings
           back from the assembly as a header. pxx compiles the file with
           its own kbuild.h first (each string 0-ended, starting \\001),
           reads the strings from the object and writes them as gcc's
           .ascii lines.
Anything else goes to gcc unchanged and is logged as a probe: Kconfig's and
kbuild's compiler tests (cc-option, try-run: their output is /dev/null or a
.tmp_ file), --version and -print-file-name. A -c, -S or -E with an output
in the tree that is none of the above stops the build: it would be gcc
making a part of the image.

Each call is a line in $KCC_LOG: `pxx-c|pxx-S|pxx-as|pxx-lds|probe <TAB>
cwd <TAB> output <TAB> argv`. kbuild's dependency file (-Wp,-MMD,F or -MD
-MF F) gets `output: source`; fixdep needs it to exist.
The kernel's tools/ (objtool) are host programs: gcc's, logged as host.
Env: PXX, PXX_HOME, KCC_LOG, KCC_GCC (default gcc), KCC_TIMEOUT (s, 600),
the log has each pxx run's peak memory (no address-space cap: pxx
reserves its heap arena up front).
goal-linux-compiled-entirely-by-pxx
"""
import os, re, sys, subprocess, shlex

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import census  # noqa: E402

argv = sys.argv[1:]
GCC = os.environ.get('KCC_GCC', 'gcc')
PXX = os.environ['PXX']
HERE = os.path.dirname(os.path.abspath(__file__))

# `--version` alone is the kernel's CC_VERSION_TEXT (Makefile: its first
# line), printed in the boot banner as the compiler. It is pxx that compiles
# the image, so pxx answers. Kconfig tells gcc from clang by `-E` of the
# compiler macros (cc-version.sh, still answered by gcc) and by "clang" in
# this text, which it does not contain.
if argv == ['--version'] and os.environ.get('KCC_VERSION'):
    print(os.environ['KCC_VERSION'])
    sys.exit(0)


def log(kind, out, note=''):
    p = os.environ.get('KCC_LOG')
    if p:
        with open(p, 'a') as f:
            f.write('%s\t%s\t%s\t%s\t%s\n' % (kind, os.getcwd(), out, shlex.join(argv), note))


def to_gcc(out, kind='probe'):
    log(kind, out)
    os.execvp(GCC, [GCC] + argv)


def die(msg):
    log('REFUSED', out or '-')
    sys.stderr.write('kcc.py: ' + msg + '\n')
    sys.exit(1)


out = None
dep = None
srcs = []
i = 0
while i < len(argv):
    a = argv[i]
    i += 1
    if a in ('-o', '-MF', '-MT', '-MQ', '-x', '-I', '-D', '-U', '-include', '-isystem', '-imacros', '-iquote'):
        v = argv[i] if i < len(argv) else ''
        i += 1
        if a == '-o':
            out = v
        elif a == '-MF':
            dep = v
        elif a == '-x' and v not in ('c', 'assembler-with-cpp'):
            srcs.append('-x' + v)
        continue
    if a.startswith('-Wp,-MMD,') or a.startswith('-Wp,-MD,'):
        dep = a.split(',', 2)[2]
    elif a == '-' or not a.startswith('-'):
        srcs.append(a)

mode = '-c' if '-c' in argv else '-S' if '-S' in argv else '-E' if '-E' in argv else None
probe = (mode is None or out in (None, '/dev/null', '-') or out.startswith('/tmp/')
         or '.tmp_' in out or len(srcs) != 1 or srcs[0] in ('-', '/dev/null')
         or srcs[0].startswith('-x'))
if probe:
    to_gcc(out)
# the kernel's tools/ (objtool, its libsubcmd) are host programs that
# kbuild builds with CC too: gcc's
if '/tools/' in os.getcwd() + '/' or out.startswith('tools/') or '/tools/' in out:
    to_gcc(out, 'host')
src = srcs[0]


def depfile():
    if dep:
        with open(dep, 'w') as f:
            f.write('%s: %s\n' % (out, src))


def run(cmd, kind):
    import resource
    cmd = ['timeout', '-k', '5', os.environ.get('KCC_TIMEOUT', '600')] + cmd
    p = subprocess.run(cmd, capture_output=True, text=True, errors='replace')
    rss = resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss // 1024
    if p.returncode != 0 or (kind != 'pxx-lds' and not os.path.exists(out)):
        log('FAIL', out)
        sys.stderr.write('kcc.py: %s failed: %s\n%s' % (kind, shlex.join(cmd), (p.stdout + p.stderr)[-3000:]))
        sys.exit(1)
    log(kind, out, '%dMB' % rss)
    return p.stdout


line = shlex.join(argv)
fl = census.pxx_args(line)
i386 = '-m16' in argv or '-m32' in argv
if mode == '-c' and src.endswith('.c'):
    if '-m32' in argv:
        die('a 32-bit C object (%s): not in this configuration, and not done' % src)
    if '-m16' in argv:
        cmd = [PXX, '--target=i386', '--emit-obj', '-O2', '-ffreestanding', '-mregparm=3', '--dce',
               '--no-nil-check', '--no-div-check', '-mpreferred-stack-boundary=2', '-fno-pic', '-m16']
    else:
        cmd = [PXX] + census.flags_for(line)
    run(cmd + fl + [src, out], 'pxx-c')
    depfile()
elif mode == '-c' and src.endswith(('.S', '.s')):
    cmd = [PXX, '--emit-obj'] + (['--target=i386'] if i386 else [])
    run(cmd + fl + [src, out], 'pxx-as')
    depfile()
elif mode == '-E' and src.endswith('.S') and out.endswith(('.lds', '.ld')):
    text = run([PXX, '--dump-pp'] + fl + [src, '/dev/null'], 'pxx-lds')
    with open(out, 'w') as f:
        for ln in text.splitlines(True):
            if not ln.startswith('#'):
                f.write(ln)
    depfile()
elif mode == '-S' and src.endswith('.c') and out.endswith('.s'):
    obj = out + '.pxx.o'
    o2 = out
    out = obj
    run([PXX] + census.flags_for(line) + ['-include', os.path.join(HERE, 'kbuild-records.h')] + fl + [src, obj], 'pxx-S')
    out = o2
    b = open(obj, 'rb').read()
    recs = re.findall(rb'\x01(->[^\x00]*)\x00', b)
    if not recs:
        die('%s: no DEFINE() records in its object' % src)
    with open(out, 'w') as f:
        for r in recs:
            f.write('\t.ascii "%s"\n' % r.decode('latin-1'))
    os.unlink(obj)
    depfile()
else:
    die('%s of %s into %s: gcc would make it, and kcc.py does not know it' % (mode, src, out))
