---
title: "C and C++: GNU vector types (vector_size)"
status: open
priority: 45
area: c-frontend
created: 2026-12-22
---

## Done 2026-12-23: C

`typedef int v4si __attribute__ ((vector_size (16)))` is a type of its own
(compiler/cvector.inc): a record of one array, N bytes, N-aligned. Supported:

- `+ - * / % & | ^ << >>`, unary `- ~ +`, `++ --`, compound assignment, a
  scalar operand on either side, comparisons (0 / -1 elements);
- subscripts, initializers, compound literals, members, arrays, pointers;
- casts between vectors of one size and to and from an integer of that size;
- `__builtin_shuffle`, `__builtin_shufflevector`, `__builtin_convertvector`;
- the size as an expression, `sizeof (T) * 4` with T a typedef included.

Operators are lowered element by element (a loop above 8 elements), no SIMD
instructions. Rows c_vecop26, c_vecprog26 (ChaCha20, a matrix product, a
byte search), c_vecerr26.

## Done 2026-12-23: C++

The type is the trait `_Vector<N>` of its element (cxx_ast.inc CtTyVec),
written to C as `__attribute__ ((__pxx_vector_size__ (N)))`. The operators
and builtins of the C list, plus: vectors of a template parameter type,
overloading and partial specialization, g++'s mangling (`Dv4_i`), typeid,
throw and catch, members, new, lambdas, `V {...}`, `V ()`, and gcc's
<emmintrin.h> (parsed, and its plain-operator intrinsics run). An implicit
conversion between vector types is an error as in g++, except between
integer vectors of one shape. Rows gnu_vector_types,
gnu_vector_types_in_templates_and_overloads, gnu_vector_emmintrin_header,
cxx_vecerr26.

Also fixed in C: a parameter with vector_size written in place (no typedef)
was a scalar inside the function body, because the parameter list is parsed
twice and the first pass took the mark off.

## Done 2026-12-23: the x86-64 calling convention

A vector of 8 or 16 bytes, or a struct holding just one, is passed and
returned in an SSE register, as gcc does: class SYSV_CLS_SSEUP in abi.inc,
the second eightbyte being the upper half of the same xmm register. Also in
varargs (the save area holds whole registers now) and through function
pointers. Before, a pxx object and a gcc object read each other's vectors
from the wrong registers, silently. crtl's __m128i, __m128, __m128d and
__m64 are vector types now, so they cross too. Also fixed: va_arg of a
16-aligned struct on the stack did not skip the caller's pad slot.
tools/c_vector_abi_mixed.sh links pxx and gcc objects in every combination.

## Done 2026-12-23: C++ conditions and dependent sizes

`m ? a : b`, `!a`, `a && b` and `a || b` of vectors go element by element, as
in g++ (cxx_sema.inc CxsVecCond, CxsVecAgainstZero; the C builtin
__pxx_vec_select). A vector_size may name a template parameter or a constant:
the trait `_Vec` keeps the expression until it folds, as an array bound does
(cxx_ast.inc CtTyVecDep). Rows cpp17/vector_conditions,
cpp17/vector_size_in_templates. On x86-64 the operators are SSE2 instructions
(feature-c-x86-simd-intrinsics-for-pixman). Not done: deducing N from a
`vector_size (N)` parameter; a bad size in a template is reported as an
undeclared `N`.

## Open

- C++: the constant evaluator does not compute vectors.

- aarch64 and the 32-bit targets still pass a vector as the record, not as
  a short vector in v0..v7.
- A 32-byte vector passed by value to a gcc object is not checked (gcc
  aligns its stack slot to 32).
- `__builtin_ia32_*`: libcpp/lex.cc's SSE line search (tools/nodisx/gcc15
  turns it off).
- `int x[3] __attribute__ ((vector_size (16)))`: an error, use a typedef.
- `_Alignof` of a 32-byte vector is 16 in gcc (without -mavx), 32 in pxx;
  the layout, `__alignof__` and offsets agree.
- C: vector_size in a system header is still ignored, as before.
- test/c_vector_size_use_refused.c and c_vector_size_declaration_refused.c
  asserted the old error; no row runs them any more, they can be deleted.
