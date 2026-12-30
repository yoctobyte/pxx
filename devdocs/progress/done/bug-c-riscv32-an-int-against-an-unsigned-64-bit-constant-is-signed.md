---
prio: 70
type: bug
status: done
---

# C, riscv32: `a > 5ull` and `a / 5ull` of a negative int were signed

Fixed 2026-12-30. A 64-bit compare or division of values that fit 32 bits is done in 32 bits.
The shortcut took two sign-extended operands as a signed operation whatever
the types said, so `a >= (U)38` with a = -3 was 0, and `a / (U)38` was 0.
The compare is an unsigned 32-bit one now; the division stays 64-bit. Xtensa
had the division half. i386 and arm32 have no such shortcut.

Found with a random program generator. Test: test/c_an_int_against_a_64_bit_unsigned_constant.c.
