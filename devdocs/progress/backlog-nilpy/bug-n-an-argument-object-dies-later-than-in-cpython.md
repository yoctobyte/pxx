---
slug: bug-n-an-argument-object-dies-later-than-in-cpython
title: "An object passed straight as an argument lives until the function returns, not until the call does"
track: N
type: bug
prio: 25
status: backlog
owner:
created: 2026-12-23
found-by: pxx nilpy
tags: [nilpy, memory]
blocked-by:
summary: f(C()) keeps the C in a hidden temp until its slot is reused or the scope ends; generators alone are released when the statement ends (PyHoldGenValue).
---

`f(C())` keeps the C in the call's temporaries until the same call runs again or
the function returns; a program's own top level never lets go. Nobody sees it
until `__del__` exists, except as memory: a big list passed to a function at
module level stays.

Generators do show it (their `finally` runs), so their value is bound to a temp
of the statement (compiler/pyparser.inc PyHoldGenValue; the box an untyped
parameter needs goes with it, SymHeldBox). Left over there:

- `print(first(g()))` closes g after the print, CPython before it;
- the second operand of `first(g()) + first(g())` closes at the end of the def;
- a call through a variable, `f = first; f(g())`: at the end of the scope;
- `z = keep(g()); z = None` with `def keep(it): return it`: not at all, the
  call's result temp holds it.

Doing the same for every fresh object is the fix, and changes when everything
dies: it needs the whole nilpy suite under PXX_HEAP_DEBUG.
