---
slug: bug-c-va-arg-of-an-int128-reads-one-eightbyte
track: C
prio: 60
type: bug
status: done
created: 2026-12-30
summary: "va_arg of __int128 on x86-64 took one 8-byte slot; the value and every argument after it were wrong."
---

# va_arg(ap, __int128) read one eightbyte on x86-64

`va_arg(ap, __int128)` (signed or not) went through the one-slot integer reader. The caller
passes two eightbytes: both in registers, or both on the stack at a multiple of 16. So the
high half was missing and every later argument shifted. It now uses the reader for
two-eightbyte aggregates, with the 16-byte stack alignment.

Found by a random matrix of signatures against gcc. Test: `test/c_va_arg_of_int128.c`.
On aarch64 an `__int128` in the variadic tail is still refused by name.
