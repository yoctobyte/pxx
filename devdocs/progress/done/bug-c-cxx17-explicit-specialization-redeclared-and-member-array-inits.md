---
title: "C++17: explicit specialization redeclared after its definition; member arrays from braced lists"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: explicit specialization redeclared; member array init

Test: `test/cpp17/spec_redecl_member_arrays.cpp` in the `--cxx17` row
(compared with g++).

- **`template<> struct tr<char>;` after the definition** made a second,
  empty specialization that hid the first. `<string_view>` includes
  `<bits/char_traits.h>`, then `<iosfwd>`, whose `<bits/stringfwd.h>`
  declares `char_traits<char>` again. So `char_traits<char>::length` was
  "not declared" at string_view:145 (census probe string_view). The class
  head now finds a defined specialization with the same arguments
  (CpMatchSpec) and names it.
- **`Big() : v{1, 2, 3, 4} {}`** with `int v[4]` (reported by pxx2) and a
  default member initializer `int w[3] = {7, 8}` were emitted as
  `this->v = ((int [4]){...})`, an array assignment that left v garbage.
  They are now a `__builtin_memcpy` from the compound literal, which also
  zero-fills the elements the list leaves out.
- **Unary `&` of a class operand** failed with "no viable function for
  `operator&`" when only binary `operator&`s were in scope (the ios flag
  enums beside `this->init(&_M_stringbuf)` in <sstream>). Unary `&`
  and `,` now fall back to their built-in meaning ([over.match.oper]).
- `tools/cxx/gxx15-cxx17-predefs.h` gains g++'s `__FLT_*`/`__DBL_*`/`__LDBL_*`
  limit macros. `<ext/numeric_traits.h>` reads `__FLT_DIG__` (census probe
  iostream).

Census after this: string_view SAME (16 errors, 4 same). iostream next
stops at basic_string's `_M_local_buf` (the anonymous union in a class
template clone, pxx's CxtCloneMembers).
