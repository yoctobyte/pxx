---
title: "C++17: goto emitted `goto L-1`; an extern array of unknown bound had no symbol"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: goto, and `extern struct prime_ent const prime_tab[]`

Two C-stage failures in gcc's hash-table code (ctfc.cc), both reached
once the frontend got through it:

- **goto:** the parser never bound a label to a decl, and the emitter
  wrote `goto L<decl>` with decl -1. Every goto failed, template or not.
  Labels are function-scoped in C as in C++, so the emitter now writes
  them by name (`cxl_<name>`), which also holds in a template body's
  clone. A GNU computed goto emits `goto *(e)`.
- **Extern array of unknown bound:** `CxbType` raised "array of unknown
  bound", so `CxgSym` fell back to `cxd<n>_` for the uses while the
  declaration was emitted by name. It is now mangled as Itanium's
  `A_<elem>`, matching g++ (`f(int (&)[])` is `_Z1fRA_i`). A dependent
  bound still errors.

Test: `test/cpp17/goto_and_extern_array_of_unknown_bound.cpp` in the
`--cxx17` row. ctfc.cc now compiles completely.
