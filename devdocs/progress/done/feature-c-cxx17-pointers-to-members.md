---
title: "C++17: pointers to members (data and function, .* and ->*, calls)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: pointers to members

Sema and emit had no pointers to members. gcc needs them in:

- rtl-ssa: iterator-utils `list_iterator::operator++`,
  `(m_contents->*Next) ()`, with Next a template argument `&use_info::next_use`;
- gimple-ssa-warn-restrict: `(this->*detect_overlap) ()`.

Now supported:

- Parser: `T (C::*pm) ...` in a block is a declaration (CpStmtIsDecl took
  it for a functional cast).
- Sema:
  - `&C::m` for a non-static member is a pointer to member typed by the
    member's own class; `&(C::m)` is still an ordinary address.
  - `.*` and `->*` give the member's type (an lvalue for data; the
    function type for a member function, as a call's callee).
  - `==`/`!=` work between member pointers or with a null constant;
    conversion to bool also works.
  - A member function as a template argument substitutes as `&C::f`.
- Emit (C):
  - A data member pointer is a `long` offset, with -1 as null.
  - A member function pointer is `struct cxmfp { long p; long a; }` in
    the ARM C++ ABI layout: p is the function, or its vtable offset when
    the low bit of a is set; a is twice the this-adjustment. The Itanium
    "odd p means virtual" flag does not work here, because pxx does not
    align functions. The first version used it and crashed whenever a
    function landed at an odd address.
  - A call through one picks the function, or loads the vtable entry,
    and passes the object converted to the member pointer's class.

Not yet: `&C::f` of an overloaded member function (an explicit error);
converting `B::*` to `D::*`; a member pointer in a constant initializer
(the function value goes through `cxmfp_make`).

rtl-ssa/accesses.cc, rtl-ssa/blocks.cc and gimple-ssa-warn-restrict.cc
compile.

Test: `test/cpp17/pointers_to_members.cpp` in the `--cxx17` row.
