---
prio: 65
type: bug
status: done
---

# C: a store to a _Bool bit-field kept the low bit

Found and fixed 2026-12-30; the fault is as old as bit-fields, also in the pin.

`struct { _Bool e : 1; } s; s.e = 2;` stored 0, and `s.e += 1` on a 1 gave 0:
a bit-field below 32 bits is typed int for arithmetic, so the assignment did
not see a _Bool and stored the low bit instead of `value != 0` (C11 6.3.1.2).
Initializers were right. A _Bool bit-field keeps its type now, as a _Bool
member does.

Test: test/c_a_store_to_a_bool_bitfield_is_0_or_1.c, as gcc on x86-64, i386,
arm32, aarch64 and riscv32.
