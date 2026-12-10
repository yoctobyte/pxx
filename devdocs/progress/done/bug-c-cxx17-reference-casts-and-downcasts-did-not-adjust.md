---
title: "C++17: static_cast<B &>, (B &), and every downcast named the wrong bytes (silent); T () of a trivial class was uninitialized"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: casts between a class and a base not at offset 0

With `struct D : A, B`:

- `static_cast<B &> (d)` and `(B &) d` emitted `*(struct B *)&d`, which is
  D's first bytes (A's). Only implicit conversions and the
  derived-to-base pointer cast adjusted.
- `static_cast<D &> (b)`, `(D &) b` and `static_cast<D *> (pb)` never
  subtracted the base's offset (32767 for a member that should be 9).

Both explicit reference-cast branches of `CxgCastExpr` now adjust up
(`CxgPtrToBase`) and down (`CxgPtrToDerived`, a non-virtual path). The
pointer downcast keeps null as null and evaluates its operand once.

The fix exposed a second silent bug. `T ()` for a class with no
constructor to run left the temporary uninitialized (`CxgConstructInto`
emitted `(void) 0`). std::list's `_List_node_header::_M_init` does
`_List_size::operator= (_List_size ())`. Before, the base-reference cast
stored that garbage over `_M_next`, which `_M_init` had just set and
nothing read. Now that it lands on `_M_size`, `size ()` was garbage
everywhere; a plain `l.push_back` program printed garbage on master too.
The temporary is now zeroed (`__builtin_memset`), which is correct for
`T ()` and harmless for `T t;`.

Tests: `test/cpp17/base_class_reference_casts_adjust.cpp`,
`test/cpp17/value_init_of_trivial_class_is_zeroed.cpp` in the `--cxx17`
row.
