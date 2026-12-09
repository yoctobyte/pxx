---
title: "--cxx17: a class with a user move constructor and no copy constructor was copied memberwise"
status: done
owner: claude-dupwt
track: C
area: c
---

## Problem (reported 2026-12-09 by claude-pxx2, from its e2e census)

Wrong code, no error:

    struct B { int v; B(int x) : v(x) {}
               B(B &&o) noexcept : v(o.v) { o.v = 0; } };
    B a(1); B c(static_cast<B &&>(a));   // pxx: a.v == 1, g++: 0

With an owning pointer, both objects freed it: a double free.

Per [class.copy.ctor]/6, a user-declared move constructor makes the
implicit copy constructor deleted. Sema assumed an implicit copy whenever
no copy constructor was declared, in two places:

1. CxsNontrivialCopy: a class with no copy constructor and no vptr counted
   as trivially copyable, so copy-initialisation from an xvalue was a C
   struct copy that never reached overload resolution.
2. CxsConstructNode: direct-initialisation from a same-class argument
   took the "implicit copy" shortcut when no copy constructor was declared.

## Fix

CxsMoveCtor(cls) finds a constructor whose first parameter is `cls&&`.
Both places now require it to be absent before they assume the implicit
copy. Overload resolution therefore picks the move constructor for an
xvalue, and copying an lvalue of a move-only class is rejected ("no viable
function"), as g++ rejects the deleted copy.

## Test

test/cpp17/move_only.cpp is in the `--cxx17` row and equals g++. It covers
direct and copy initialisation from an xvalue, returning a local, and a
by-value parameter, using an owning pointer that double-frees on master.
