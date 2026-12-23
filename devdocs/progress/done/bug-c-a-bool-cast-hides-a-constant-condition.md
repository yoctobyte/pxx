---
prio: 80
type: bug
status: done
track: A
---

# C/C++: `(_Bool) 0 ? f () : 1` kept the call to f at -O2

Regression of 33678c5bd0, found by the gcc 15 rebuild of c26bedd0e0:
build/gencondmd did not link, 17097 undefined references. Its table is
`__builtin_constant_p (c) ? (int) (c) : -1` and only links when the dead arms
go. C++ conditions reach the C side behind a _Bool cast.

That commit gave `(_Bool) e` its type with a cast node around the comparison,
and the node hid the constant from the branch folding. It now lowers as the
comparison itself (ir.inc, AN_PTR_CAST).

Test: c_bool_cast_constant_condition (nm finds no `nope`).
