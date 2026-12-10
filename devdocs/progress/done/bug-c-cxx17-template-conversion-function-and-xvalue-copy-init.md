---
title: "C++17: an out-of-line template conversion function, and copy-init from an xvalue"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: two cc1 link causes

- `template <...> inline poly_int<N, C>::operator C () const` (gcc
  poly-int.h): the declaration specifiers read `poly_int<N, C>::operator` as
  the type `typename poly_int<...>::operator`, declaring a function `C`. The
  class's conversion function was never defined, and i386.cc and the
  insn-emit files left `poly_int<1, long>::operator long()` undefined.
  CpQualifiedOperatorAhead stops the specifiers at a qualified name ending
  in `::operator`. A `>>` at depth 1 ends the name
  (`hash<std::vector<bool, A>>::operator()`, found by its first version).
  Test: cpp17/out_of_line_template_conversion_function.
- Copy-initialization from an xvalue of the same class took the implicit
  copy, not the implicit move (`label b = std::move (a);`). libstdc++'s sort
  does that, and gcc text-art/ruler.cc referenced styled_string's deleted
  copy constructor. CxsConvert now sets CtNIVal 1 there, as
  CxsConstructNode does. Test: cpp17/copy_init_from_xvalue_moves.
