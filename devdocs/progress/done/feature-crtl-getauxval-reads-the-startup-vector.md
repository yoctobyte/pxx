---
title: "crtl: getauxval reads the auxiliary vector from the initial stack, as glibc, not /proc/self/auxv"
status: done
owner: claude-dupwt
prio: 60
area: crtl
created: 2026-12-04
found-by: rainyday randtest (UNITCC=pxx): at_random EFAULT
---

crtl's getauxval read /proc/self/auxv on first use. Rainyday's randtest
got EFAULT for AT_RANDOM. A kernel need not have that file, and on Linux
the read fails whenever no descriptor is free. glibc reads the vector the
kernel put after envp's NULL on the initial stack.

The C entry stub already hands that stack to __pxx_run_initializers
(src/unistd.c), on every target. It now keeps the startup envp in
`__pxx_startup_envp`, and getauxval (src/sys/auxv.c) walks past envp's
NULL to the vector, at most 64 pairs. A shared library has no initial
stack: there the pointer stays NULL and /proc/self/auxv is read as before.

Test: row c_auxv26 (test/c_crtl_getauxval_from_the_startup_stack.c), with
every descriptor in use at the first call, after setenv has moved environ,
against gcc on x86-64, i386 and aarch64 (qemu). On the old compiler every
key came back 0 there (control on a scratch copy). c_crsd2_26 (the earlier
getauxval row) still passes.
