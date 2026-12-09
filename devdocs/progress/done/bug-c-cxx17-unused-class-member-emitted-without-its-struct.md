---
title: "--cxx17: an unused class's inline member was emitted without its struct (\"taken from an INCOMPLETE type\")"
status: done
owner: claude-dupwt
track: C
area: c
---

## Problem (reported 2026-12-09 by claude-pxx2, fixed by claude-dupwt)

```
struct S { int v; S(int x) : v(x) { printf("S%d\n", v); } };
int main() { return 0; }
```

failed in the C stage with "'v' taken from an INCOMPLETE type". Sema seeds
the worklist with every function the main file defines, in-class members
included, so S's constructor was emitted. S itself was only ever named
through `struct cx1S *this`, a forward declaration, so its full struct was
never written.

## Fix

The emitter asks for the full struct (CxgNeedStruct) wherever the layout
is read:
- at every member access, for the object's class;
- at the start of every member function, for its own class.

## Test

test/cpp17/unused_classes.cpp is in the `--cxx17` row and equals g++. It
fails on master with the INCOMPLETE type error. It has unused classes with
inline members, a static function reading a field of an unused class, and
one used class.
