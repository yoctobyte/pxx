---
slug: bug-cxx17-union-dtor-destroyed-every-member
title: "A union's destructor destroyed every member, active or not"
track: C++
prio: 99
type: bug
status: done
created: 2026-12-11
found-by: claude-dupwt
owner: claude-dupwt
blocked-by: []
summary: "FIXED 2026-12-11. CxgDtorEpilogue destroyed the members of every class in reverse order, unions included, and CxgNeedsDtor counted a union's members, so an anonymous union of class members got an implicit destructor too. C++ destroys no union (variant) member implicitly; the program destroys the active one itself. gcc's value_range keeps a union buffer_type with an empty ~buffer_type () and destroys m_vrange by hand; pxx also ran ~prange on it, whose wide_int freed storage it never owned, and pxx-built cc1 aborted with `double free or corruption` in the waccess pass on hello.c. A union now destroys no member, and only its own declared destructor makes it need one. Test test/cpp17/union_dtor_destroys_no_member.cpp (g++/new 1 10 1 0, old 12 21 12 11)."
---
