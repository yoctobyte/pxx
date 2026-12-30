---
slug: bug-c-xtensa-va-start-misses-the-padding-of-a-named-64-bit-argument
track: C
prio: 65
type: bug
status: done
created: 2026-12-30
summary: "ESP32 / xtensa: in f(int a, long long b, ...) the first va_arg read the padding word before b was counted."
---

# xtensa: the variadic list started at a padding word

Xtensa starts a 64-bit argument at an even word, so `int f(int a, long long b, ...)` leaves
word 1 empty. `va_start` counted the named words without that padding, and the first
`va_arg` returned `b`'s upper half (or a named word), with the rest shifted by one. arm32 had
the same rule already; xtensa now shares it.

Test: `test/c_variadics_after_a_named_64_bit_argument.c`, on every target.
