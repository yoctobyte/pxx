#!/usr/bin/env python3
"""pxxcc.py GCC-ARGS...: GRUB's compiler, with pxx doing every compile.

build.sh points GRUB's make at this (TARGET_CC for the kernel and modules,
CC for the host tools) AFTER configure has run with gcc. A command that
compiles one .c or .S to a .o is translated and run by pxx; anything else
(preprocessing the symbol and command lists, the module and kernel links,
configure-time probes) goes to gcc unchanged. A pxx failure fails the
build: no object falls back to gcc.

A compile is a TARGET one (GRUB's kernel and modules: --freestanding
--private-runtime and gcc's freestanding predefines for -m32/-m64) when it has
-nostdinc and no -DGRUB_UTIL=1; else a HOST one (grub-mkimage and the other
tools: --threadsafe, gnulib uses pthreads, and the host predefines). It is
read off the arguments because grub-core's Makefile sets CC to TARGET_CC, so
the name make calls tells nothing.
Env: PXX (the pxx compiler), PXXGRUB_PREDEF (the directory build.sh wrote
predef32.h, predef64.h and predefh.h to), CC_REAL (default gcc).

Why each translation:
- gcc's predefines (predefNN.h: `gcc -std=gnu99 -mNN -ffreestanding -dM -E`,
  each line #undef'd first): GRUB's safemath.h asks for __GNUC__ >= 5.1, and
  the dialect is gnu99, where `bool` and `nullptr` are not keywords.
- -m32: --target=i386; -mregparm=N, -mrtd, -freg-struct-return pass through
  (every i386-pc call uses them, the hand-written .S too).
- -mcmodel=large passes through (x86_64-efi): imported variables are reached
  through 8-byte slots, the only form the module verifier takes across modules.
- -msse2 on x86-64 targets: video/readers/jpeg.c's IDCT uses float, which
  pxx's freestanding x86-64 code refuses without it.
- -DHAVE_INTEL_SYNTAX_PLATFORM_AS is dropped: configure asked gcc's gas;
  pxx's assembler reads AT&T only, so libgcrypt's sha256/sha512 take their
  generic C (plus SHA-NI) path and the Intel-syntax .S files preprocess empty.
- -W*, -O*, -g, -f* (but -fcommon) and the other -m* have no pxx meaning.
"""
import os
import subprocess
import sys

argv = sys.argv[1:]
mode = 'target' if '-nostdinc' in argv and '-DGRUB_UTIL=1' not in argv else 'host'
gcc = os.environ.get('CC_REAL', 'gcc')


def to_gcc():
    os.execvp(gcc, [gcc] + argv)


if '-c' not in argv or '-o' not in argv or '-E' in argv or '-M' in argv or '-MM' in argv:
    to_gcc()
out = argv[argv.index('-o') + 1]
srcs = [a for a in argv if not a.startswith('-') and (a.endswith('.c') or a.endswith('.S'))]
if not out.endswith('.o') or len(srcs) != 1:
    to_gcc()

pxx = os.environ['PXX']
pre = os.environ['PXXGRUB_PREDEF']
args, deps, i = [], [], 0
m32 = '-m32' in argv
while i < len(argv):
    a = argv[i]
    if a in ('-I', '-isystem', '-D', '-U', '-include', '-imacros', '-o', '-MF', '-MT', '-MQ', '-x'):
        v = argv[i + 1]
        i += 2
        if a in ('-I', '-isystem'):
            args.append('-I' + v)
        elif a in ('-D', '-U'):
            args.append(a + v)
        elif a in ('-include', '-imacros'):
            args += ['-include', v]
        elif a == '-MF':
            deps = [v]
        continue
    if a.startswith('-DHAVE_INTEL_SYNTAX_PLATFORM_AS'):
        pass
    elif a.startswith(('-I', '-D', '-U')):
        args.append(a)
    elif a in ('-nostdinc', '-fcommon', '-mrtd', '-freg-struct-return', '-mcmodel=large') or a.startswith('-mregparm='):
        args.append(a)
    i += 1
src = srcs[0]
if mode == 'target':
    if m32:
        lead = ['--target=i386', '--freestanding', '--private-runtime', '-include', os.path.join(pre, 'predef32.h')]
    else:
        lead = ['--freestanding', '--private-runtime', '-msse2', '-include', os.path.join(pre, 'predef64.h')]
else:
    lead = ['--threadsafe', '-include', os.path.join(pre, 'predefh.h')]
if src.endswith('.S'):
    # the assembler takes the target, the include paths and the defines
    lead = [x for x in lead if x == '--target=i386']
    args = [x for x in args if not x.startswith(('-mregparm=', '-mrtd', '-freg-struct-return', '-mcmodel='))]
cmd = [pxx, '--emit-obj'] + lead + args + [src, out]
if os.environ.get('PXXGRUB_TRACE'):
    sys.stderr.write('pxxcc.py: ' + ' '.join(cmd) + '\n')
p = subprocess.run(cmd, capture_output=True, text=True)
if p.returncode != 0 or not os.path.exists(out):
    sys.stderr.write(p.stdout + p.stderr)
    sys.stderr.write('pxxcc.py: pxx failed on %s (rc %d): %s\n' % (src, p.returncode, ' '.join(cmd)))
    sys.exit(p.returncode or 1)
# make's dependency tracking (-MD -MF x.Po): pxx writes none, so record the
# object's source alone; build.sh builds from a clean tree, where that holds
for d in deps:
    with open(d, 'w') as f:
        f.write('%s: %s\n' % (out, src))
