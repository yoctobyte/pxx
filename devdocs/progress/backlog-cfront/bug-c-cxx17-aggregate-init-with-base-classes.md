---
title: "C++17: aggregate initialization of a class with base classes"
status: backlog
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: `struct D : B { int b; }; D d{{1}, 2};`

C++17 allows aggregates with public bases: the leading initializers
belong to the bases, in order. pxx says "too many initializers"
(`CxsInitListTo` walks only the class's own aggregate members).

This needs emitter work too. Under the Itanium layout (`CxgNeedStruct`),
a base is emitted as raw bytes at its offset, so `CxgInitElems`'
designated `.member =` form can't reach it. One option is to build the
object in a temporary, initializing each base subobject through
`CxgBaseAddr`.

Found while reducing the e2e list_deque case (it wasn't the blocker
there).
