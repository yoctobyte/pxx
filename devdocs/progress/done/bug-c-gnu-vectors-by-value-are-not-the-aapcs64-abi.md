---
slug: bug-c-gnu-vectors-by-value-are-not-the-aapcs64-abi
track: C
prio: 20
type: bug
status: done
created: 2026-12-30
summary: "aarch64: a GNU vector (or a struct of them) passed or returned by value between a pxx and a clang or gcc object arrives wrong; pxx objects agree with each other."
---

# aarch64: GNU vectors by value are not passed as AAPCS64 says

`v4sf f(int, v4sf, int)` between a pxx object and a clang one loses the upper lanes, and 8-byte
vectors and structs of vectors arrive in the wrong registers. AAPCS64 passes a 16-byte vector
in q registers, an 8-byte one in d registers, and up to four equal vectors in a struct as a
homogeneous aggregate. `_Complex float` and `_Complex double` are right, alone and in structs.

Measured by linking pxx and clang objects with ld.lld and running them under qemu.

Fixed 2027-01-01. A vector of 8 or 16 bytes counts as one member of a homogeneous aggregate, in a
d or a q register, never together with a real double or long double. Results come back in q0..q3,
which also covers a struct of long doubles (it went through x8). va_arg aligns a 16-aligned
aggregate's stack slot and register pair.

arm32: a 16-byte vector is 8-aligned (AAPCS32), and vectors of 8 and 16 bytes return in r0..r3.
Clang without NEON spreads a char vector over one register per element; that is not the ABI and
is not followed.

Tests: test/c_objects_vector_values through tools/c_objects_cross.sh (aarch64, arm32, riscv32 mixed
with clang); random signatures of vectors and structs of them against clang.
