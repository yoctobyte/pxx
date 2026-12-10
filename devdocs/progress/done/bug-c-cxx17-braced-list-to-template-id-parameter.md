---
title: "C++17: a braced list or scalar converted to a closed template-id parameter type (pair of pair push, poly_uint64 from unsigned)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: conversions to a template-id parameter type

gcc tree-vect-slp.cc pushes `{{p.first, vi}, vl}` onto
`auto_vec<std::pair<std::pair<unsigned, unsigned>, poly_uint64>>`. Inside
the pair instance, `T1`/`T2` are the template-ids as written
(`pair<unsigned, unsigned>`, `poly_int<1, unsigned long>`), not classes.
That caused three failures:

1. Deduction for a constructor template's `const T1 &` against a braced
   list failed on the non-dependent template-id. Per [temp.deduct.call]/1,
   a list against a P with nothing to deduce is a non-deduced context
   (`CxtDeduceArg`).
2. The list conversion (`CxoListIcs` in `CxoRow`) and the sema
   initialization (`CxsConvertArg`) used the template-id. The list was
   typed `P<...>` and emitted as `int`. Both now take the existing
   instance (`CxoExistingTarget`).
3. `unsigned` to `poly_uint64` and other non-class sources: the
   template-id target mapping in `CxoIcs`/`CxsConvert` (first added for
   class sources, for emit-rtl) now applies to any source. It is still
   lookup-only, and only the target is mapped. Mapping the source too was
   what made `pair<pair<..>, ..>` loop.

This also covers pxx2's unlanded wip-tipv: a function template taking a
template-id by value (`g1 (sl<U> u, P)`, gcc rtl-ssa
`restrict_movement_for_uses`). Its test values are folded into this test.
fwprop and late-combine have moved on to other errors.

tree-vect-slp.cc compiles.

Test: `test/cpp17/braced_list_to_template_id_parameter.cpp` in the
`--cxx17` row.
