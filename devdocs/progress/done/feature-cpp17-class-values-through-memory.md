---
title: "C++17 frontend: class values through memory (sret, NRVO, invisible reference, temporaries)"
status: done
owner: claude-dupwt
track: C
area: c
---

## What (2026-12-09, claude-dupwt, workstream A)

The Itanium ABI passes and returns a class with a non-trivial copy
constructor or destructor through memory. The `--cxx17` emitter now does
the same, so these calls can cross into g++-built code (libstdc++):

- Return: the caller passes `T *cxret` first, ahead of `this`.
  - `return T(...)` and `return f()` construct straight into it.
  - When every return names the same local (NRVO), that local is `*cxret`:
    no copy and no destruction.
- Arguments: a by-value class argument is a caller-owned temporary, passed by
  address. The caller destroys it at the end of the full expression.
- Temporaries: a materialised class temporary is destroyed at the end of its
  full expression. That covers expression statements, declarations and return
  values, and `a + b + c` chains.

## Fixed on the way

- `double d = m;`: an implicit class-to-scalar conversion in an
  initializer skipped the conversion function (C error "a cast to a scalar
  type needs a scalar operand").
- `return i == 0 ? x : y;` for an `int &` return: the address of an lvalue
  conditional was written as `&(c ? a : b)`, which C rejects (IR_UNSUPPORTED
  kind 67). It is now `c ? &a : &b`, and likewise for a comma.
- `(int)(a == b)`: the parentheses node (a comma with no left side) was
  emitted as `(, e)`. Sema now folds a parenthesised expression into its
  contents.

## Test

The Makefile row "the C++17 frontend end to end" adds cpp_copy_ctor,
cpp_conversion_operators and cpp_operators, all equal to g++. That is 7
of the 11 old C++ rows.

## Not yet

- The temporaries of a `?:` arm, a `&&`/`||` right side, or a condition or
  loop header are not destroyed. Only one arm made them, and a correct fix
  needs a flag. They leak, but are never destroyed twice.
