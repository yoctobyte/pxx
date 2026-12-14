---
title: "C++17: virtual base offset slot was 0 for a class whose primary base is virtual"
status: done
owner: claude-dupwt
created: 2026-12-12
area: cxx17-frontend
summary: "Already in the frozen compiler (latest-00d3cb3a55). CxaVBaseSlot returned 0 when the class's primary base was virtual (a virtual base holding only its vptr), so a base constructor read the first virtual function's address as a virtual base offset. `struct F { virtual ~F(); }; struct C : virtual F {}; struct B : virtual F {}; struct X : C, B {}; X x;` crashed. CxaVBaseSlot now reads the slot off CxaOfAll, the order the vtable is built in (vcall offsets of the virtual primary base included), as CxaRetAdj already did."
---

# Cause

The vtables pxx builds were right: they match g++'s `[vbase -8, vcall 0,
offset-to-top 0, typeinfo]` for B-in-X. CxaVBaseSlot kept its own ordering
of the vbase offsets, and stopped with 0 for the case with a virtual
primary base, where the vcall offsets sit among them. B's base constructor
then wrote F's vptr at `this + *(long *)(vptr + 0)`.

# Test

test/cpp17/virtual_base_offset_with_a_virtual_primary_base.cpp has
three virtual-base diamonds, overriders, calls through each base, and
new/delete through a virtual base. g++ prints
`1006 154 1164 1009 159 / 13 154 171 16 / 159 16 105 8 / 104`. The frozen
compiler's binary crashes.
