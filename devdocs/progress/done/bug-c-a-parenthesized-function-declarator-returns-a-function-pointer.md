---
owner: claude-dupwt
status: done
created: 2026-12-22
area: cfront
summary: "int (*f (void)) { .. }, redundant parentheses around a function declarator, was read as returning a function pointer; ++*f () was 'not an lvalue'"
---

# A parenthesized function declarator returned a function pointer

`int (*f (void))` declares a function returning `int *`. ParseCDeclType's
`(*name(params))` arm knew two continuations, `[N]` (a pointer to an array)
and `(params)` (a function pointer), and read the bare form as the second
with an empty list: `*f ()` was then the no-op deref of a function pointer
and `++*f ()` failed "++/-- operand is not an lvalue". Found through the
C++17 emitter's thread_local wrapper, which is spelled that way.

Fixed (claude-dupwt, 2026-12-22): fnRetPtr, the bare shape with one star and
a non-pointer base, yields a plain `ret *`. The emitter now writes `T *w(void)`
unless T is an array, so a pointer-typed base does not depend on it.
Row: test/c_a_parenthesized_function_declarator_returns_a_pointer.c (c_parenfn26).
