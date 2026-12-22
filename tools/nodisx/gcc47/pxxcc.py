#!/usr/bin/env python3
"""pxxcc.py GCC-ARGS...: gcc 4.7.4's host compiler, with pxx doing every C compile.

build.sh passes this as CC and CC_FOR_BUILD to make, after configure has run
with gcc. A command that compiles one .c to a .o is translated and run by
pxx; anything else (links, preprocessing, gmp's .s/.asm files, and every
conftest.c: libiberty, gmp, mpfr, mpc and libcpp configure at make time
through CC, and their answers must be gcc's, like the top-level
configure's) goes to gcc unchanged (CC_REAL). A pxx
failure fails the build: no object falls back to gcc.

The translation: -I/-D/-U/-include pass; everything else (-O, -W, -g, -f*,
-m*, -std=) has no pxx meaning here. pxx gets --threadsafe (the objects link
with glibc and its pthreads) and gcc's own predefines (PXXGCC_PREDEF, from
`gcc -std=gnu89 -dM -E`, each define #undef'd first), because gcc's and
gmp's sources pick code paths by __GNUC__ and friends.
Env: PXX (the pxx compiler), PXXGCC_PREDEF, CC_REAL (default gcc),
PXXGCC_TRACE (print each pxx command).
"""
import os
import shlex
import subprocess
import sys

argv = sys.argv[1:]
gcc = shlex.split(os.environ.get('CC_REAL', 'gcc'))


def to_gcc():
    os.execvp(gcc[0], gcc + argv)


if '-c' not in argv or '-E' in argv or '-M' in argv or '-MM' in argv:
    to_gcc()
srcs = [a for a in argv if not a.startswith('-') and a.endswith('.c')]
if len(srcs) != 1 or any(a.endswith(('.s', '.S', '.asm')) for a in argv if not a.startswith('-')):
    to_gcc()
src = srcs[0]
# a configure probe (the sub-directories configure at make time, through
# CC): its answers come from gcc, like the top-level configure's
if os.path.basename(src).startswith('conftest'):
    to_gcc()
if '-o' in argv:
    out = argv[argv.index('-o') + 1]
else:
    out = os.path.splitext(os.path.basename(src))[0] + '.o'
if not out.endswith('.o'):
    to_gcc()

args, deps, i = [], [], 0
while i < len(argv):
    a = argv[i]
    if a in ('-I', '-isystem', '-iquote', '-D', '-U', '-include', '-imacros', '-o', '-MF', '-MT', '-MQ', '-x'):
        v = argv[i + 1]
        i += 2
        if a in ('-I', '-isystem', '-iquote'):
            args.append('-I' + v)
        elif a in ('-D', '-U'):
            args.append(a + v)
        elif a in ('-include', '-imacros'):
            args += ['-include', v]
        elif a == '-MF':
            deps = [v]
        continue
    if a.startswith(('-I', '-D', '-U')):
        args.append(a)
    i += 1
cmd = [os.environ['PXX'], '--emit-obj', '--threadsafe', '-include', os.environ['PXXGCC_PREDEF']] + args + [src, out]
if os.environ.get('PXXGCC_TRACE'):
    sys.stderr.write('pxxcc.py: ' + ' '.join(cmd) + '\n')
p = subprocess.run(cmd, capture_output=True, text=True)
if p.returncode != 0 or not os.path.exists(out):
    sys.stderr.write(p.stdout + p.stderr)
    sys.stderr.write('pxxcc.py: pxx failed on %s (rc %d): %s\n' % (src, p.returncode, ' '.join(cmd)))
    sys.exit(p.returncode or 1)
# make's dependency tracking (-MD/-MMD -MF x.Po): pxx writes none, so record
# the object's source alone; build.sh builds a clean tree, where that holds
for d in deps:
    with open(d, 'w') as f:
        f.write('%s: %s\n' % (out, src))
