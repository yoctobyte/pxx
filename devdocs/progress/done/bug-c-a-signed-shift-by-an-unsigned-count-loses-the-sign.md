---
prio: 70
type: bug
status: done
---
# C: a signed 64-bit value shifted by an unsigned 64-bit count loses its sign

On i386, arm32 and riscv32 `(long long)x >> n` with `n` an `unsigned long long`
shifted in zeros: the back ends asked for the combined signedness of both
operands, but the count's type has no part in a shift (C 6.5.7). `tkShr` is
always the arithmetic shift (an unsigned value uses `tkShrLogical`), so they
ask no more. x86-64, aarch64 and xtensa were right.

Found with random C programs. Test: test/c_a_signed_shift_by_an_unsigned_long_long_count.c.
