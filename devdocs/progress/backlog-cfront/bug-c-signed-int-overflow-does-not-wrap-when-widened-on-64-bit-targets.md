---
prio: 40
type: bug
track: C
---

# C: `long long r = a * b` of two ints keeps the 64-bit product on x86-64 and aarch64

Found 2026-12-30 with a random program generator. `return p * 0x7fffffff;` in
a function returning `long long`, `p` an int of 6, gives 12884901882; gcc
-fwrapv gives -6. The same for `+`, `-` and unary `-` of ints, at every -O.
Unsigned operands wrap correctly, and i386 and riscv32 wrap as well.

Signed overflow is undefined in C, so no valid program sees it. But Linux is
built with -fno-strict-overflow, that is -fwrapv, and relies on the wrap;
pxx has neither option (`-fwrapv` is an unknown option).

Direction: sign-extend an int result where it is widened, only when the node
is an int `+`, `-`, `*` or negation. Measure the size of the kernel and of
the compiler: every such widening costs a movsxd.
