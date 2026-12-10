---
title: "C++17: a header's T a[] = {...} had no bound at its first use"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: unsized array from a header, bound unknown at first use

gcc's c/c-lang.cc and c/c-decl.cc failed with "no viable function for a
call to `array_slice`" at `struct lang_hooks lang_hooks =
LANG_HOOKS_INITIALIZER;`. The initializer has `{ c_objc_attribute_table }`,
an `array_slice<const scoped_attribute_specs *const>` built from
`static const scoped_attribute_specs *const c_objc_attribute_table[] = {...}`,
declared in c-objc-common.h, through `template <size_t N> array_slice (T (&)[N])`.

Sema fills in an unsized array's bound from its initializer in CxsInit. A
header's variable is analysed only when a use is drained from the worklist,
so at the use itself its type was still `T[]` and N could not be deduced.
The same array in the main file worked, because main-file variables are
roots and are analysed first.

Fix: CxsName completes the bound from the initializer (braced list: element
count; string literal: length + 1) when it reads a variable's type, using
the same rule as CxsInit.

Test: `test/cpp17/header_unsized_array_bound.cpp` (+ `.h`), `--cxx17` row.
