---
prio: 80
type: bug
status: done
---
# x86-64 C ABI: a `float` past the eighth SSE argument was pushed as a double

psABI: a float on the stack is the low 4 bytes of its slot. pxx pushed the
double and its own callee narrowed it, so pxx to pxx was right and every call
to or from gcc code (or a system library) with more than eight floating
arguments got garbage. Direct and indirect calls and the callee's prologue
changed together: such objects do not mix with ones built before.

Found by random signatures compiled half by gcc and half by pxx (5,400
signatures now agree in every mix). Test:
test/c_x86_64_stack_floats_and_packed_structs.c, which checks it through
ABI-equivalent function types.
