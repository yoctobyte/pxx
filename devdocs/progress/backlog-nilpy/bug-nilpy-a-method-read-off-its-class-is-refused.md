---
track: N
prio: 35
type: bug
blocked-by: []
summary: "`f = A.m` is 'cannot call non-static method on class type directly'; CPython gives a function taking self."
---

# `A.m` as a value

`map(A.m, xs)`, `sorted(xs, key=A.m)`, `{'k': A.m}`. `str.lower` already works
(PyUnboundStrMethodValue).
