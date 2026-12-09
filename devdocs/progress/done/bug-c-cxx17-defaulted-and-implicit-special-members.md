---
title: "C++17: = default special members never emitted; implicit move and assignment wrong"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: defaulted and implicit special members

Reported by pxx (std::vector's `vector() = default;` linked to an undefined
`_ZN3vecC1Ev`). Test: `test/cpp17/special_members.cpp` in the `--cxx17` row
(compared with g++).

## = default (link failure)

A defaulted special member had no body, and nothing emitted one. Any use was
an undefined symbol, even in a plain class.

- A defaulted default constructor or destructor gets an empty body
  (`CxsSynthDefaulted`). Its prologue and epilogue then do what an implicit
  one does (bases, members, default member initializers).
- A defaulted copy or move constructor, or copy or move assignment, becomes
  a C function that calls the implicit member-by-member one
  (`CxgDefaultedSpecial`, routed through `CxgNeedProto`).

## Implicit special members (wrong code)

- The implicit move constructor was the copy constructor: a member's move
  constructor never ran, and the source kept its resources (a container
  moved this way would free twice). A construct node from an rvalue is
  marked, and `cximpl_move_X` moves each base and member with its own move
  constructor.
- The implicit copy and move assignments were a C struct copy, so
  members' own `operator=` never ran. When the class or any base or member
  has a user `operator=`, `cximpl_assign_X` / `cximpl_massign_X` now assign
  member by member and return `this`.

`operator=` taking the class by value (copy-and-swap) is not used by the
memberwise assignment yet; such a member falls back to a byte copy.
