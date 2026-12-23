---
track: N
prio: 35
type: bug
blocked-by: []
summary: "`f = A.m` is 'cannot call non-static method on class type directly'; CPython gives a function taking self."
status: done
---

# `A.m` as a value

`map(A.m, xs)`, `sorted(xs, key=A.m)`, `{'k': A.m}`. `str.lower` already works
(PyUnboundStrMethodValue).

## Fixed

`PySubMethodValues` (compiler/pysub.inc) writes `lambda self, a: A.m(self, a)`
for it, and a def for `NAME = A.m` in a class body. Still refused, loudly: a
method with `*args`/`**kw` (`A.m(self, *a)` does not compile) and one whose
default is more than one token. Test: test_nilpy_a_method_read_off_its_class.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
