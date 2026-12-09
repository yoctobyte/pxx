---
title: "C++17: tag lookup past parameters (regression); trailing return types see the parameters; (T(true, ...), n) initializers"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: four more gcc census shapes, one of them my regression

From pxx2's full compile of gcc 15.2 (on 4c1f20b540). Test:
`test/cpp17/gcc_parse_quirks2.cpp` in the `--cxx17` row.

- **6 files** (cfgloop.cc, cfgrtl.cc, gimple-loop-interchange.cc, ...):
  "`loop` has no member `num`". This regression came from 5150584c72.
  The elaborated lookup walked only the shadow chain of the first name
  found. In `copy_loop_info (class loop *loop, class loop *target)`, the
  second `class loop` finds the parameter `loop`, whose chain has no
  class. So the lookup declared a new, empty `class loop` in the
  namespace, which then hid the real one. `CpLookupTag` now looks scope
  by scope outward, skipping variables, parameters and functions, in
  both the class and the enum specifier.
- **4 files** (c-typeck.cc:9922, loop-invariant.cc:1141): `struct def
  *def; if (c) def = (struct def *)calloc(...); else def = NULL;` gave
  "expected a declarator" on the else line. Same root: the cast's
  `struct def` found the variable, declared a new `struct def` in the
  if's scope, and that struct hid the variable.
- **4 files** (lto-partition.cc:856): `ps p (ps::metadata (true, true),
  n);` was read as a function declaration. In the parameters-or-
  initializer check, a type followed by `( true`, `( false`, `( nullptr`
  or `( this` is now an expression, as `( literal` already was.
- **6 files** (splay-tree-utils.h:32): `-> decltype(node->m_children[index]) &`
  gave "`node` was not declared". Two changes:
  - The trailing return type is parsed in the parameter scope
    (`CpParseFuncTail`).
  - Sema resolves a decltype in the parameter scope it was written in
    (`CpDecltypeScopeOf`, now class and parameter scopes). In a class
    template, a parameter of dependent type makes the decltype dependent
    (`CxsNodeDependent`).

  The class-template form also needs the member signature's decltype
  substituted at instantiation. That is pxx's decltype batch, landing
  separately.

Found on the way: `acc::child(&a, 1)->v` with `nd *&child(...)`
crashed. The emitter printed `(*(*child(...))).v`, and pxx's C frontend
miscompiles a member of a double dereference of a call (backlog ticket
`backlog-cfront/bug-c-member-of-a-double-dereference-of-a-call-crashes.md`).
The emitter now prints `(*E).m` as `(E)->m`.
