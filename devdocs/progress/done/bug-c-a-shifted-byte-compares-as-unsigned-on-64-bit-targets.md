---
prio: 70
type: bug
status: done
---

# C: `(byte << 24) < 0` was never true on x86-64 and aarch64

Fixed 2026-12-30. The 64-bit back ends wrap a narrow `<<` to 32 bits and then extended it by the
sign of the OPERAND. For an unsigned char or short that is unsigned, while C
promotes it to int first: `(p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]) < 0`
was 0 for a negative number. ShlWrapsSigned (symtab.inc) asks the result.

Found with a random program generator. Test: test/c_a_shifted_byte_keeps_the_sign_of_int.c.
