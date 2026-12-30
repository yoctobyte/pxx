---
prio: 80
type: bug
status: done
---
# C: `ops->log(1, s)` with a struct in the `...` passed the struct's address

A direct variadic call classified the record; a call through a function pointer
did not, on x86-64, i386 and riscv32, so va_arg read garbage, pxx to pxx too.
On riscv32 the indirect path now also aligns 64-bit arguments of the tail as
the direct one does. Test:
test/c_structs_in_the_tail_of_an_indirect_variadic_call.c.
