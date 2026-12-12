---
title: "C++17: aggregate initialization of a class with base classes"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-12. CxsInitListTo gives each base an element first (braced, by brace elision, or value-initialized when the list leaves it out; CxsAggLeaves now counts the bases' leaves). The emitter builds such a list in place (CxgListBases/CxgListInto): zero the object, init each base at its offset through its own list or constructor, then each member; it is never a C constant, so a global takes dynamic initialization. Test test/cpp17/aggregate_init_with_base_classes.cpp (g++ and new agree on 29 values; old: too many initializers)."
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

## Fixed 2026-12-12

Took the temporary route the ticket suggested, building the list in place
at the object's address (CxgInitInto). A compound-literal context gets a
temporary, and so does a nested list inside an outer C initializer.
