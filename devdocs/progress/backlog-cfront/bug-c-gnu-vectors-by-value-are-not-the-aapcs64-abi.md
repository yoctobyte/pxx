---
slug: bug-c-gnu-vectors-by-value-are-not-the-aapcs64-abi
track: C
prio: 20
type: bug
status: backlog
created: 2026-12-30
summary: "aarch64: a GNU vector (or a struct of them) passed or returned by value between a pxx and a clang or gcc object arrives wrong; pxx objects agree with each other."
---

# aarch64: GNU vectors by value are not passed as AAPCS64 says

`v4sf f(int, v4sf, int)` between a pxx object and a clang one loses the upper lanes, and 8-byte
vectors and structs of vectors arrive in the wrong registers. AAPCS64 passes a 16-byte vector
in q registers, an 8-byte one in d registers, and up to four equal vectors in a struct as a
homogeneous aggregate. `_Complex float` and `_Complex double` are right, alone and in structs.

Measured by linking pxx and clang objects with ld.lld and running them under qemu.
