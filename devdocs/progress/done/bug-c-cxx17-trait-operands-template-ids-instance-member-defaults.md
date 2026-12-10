---
title: "C++17: trait operands as template-ids, class source to a template-id target, defaults naming a class template's parameter"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: std::pair of a template-id; `num_elements = N`

1. `__is_constructible (pi<WR>, pi<W> &)` was 0 (g++: 1). The operand
   arrived as the template-id as written (ctkSpecial), so `CxrClass` found
   no class and the scalar path answered. `CxrConstructible` and
   `CxrAssignable` now resolve such operands (`CxrResolveOperand`), and the
   candidate list also takes constructor templates of a class template
   instance (`CxrIsCtorTemplate`). So pair's constrained constructors work
   for a template-id member type, and `std::pair<std::pair<..>, ..>` no
   longer stalls. That closes the backlog ticket
   bug-c-cxx17-template-id-class-argument-param-types-and-pair-of-pair:
   gcc tree-ssa-loop-im compiles.
2. `pair (const T1 &, const T2 &)` with T2 = `wide_int_ref` as a typedef
   wrote it, given a `wide_int` (gcc emit-rtl's
   `const_poly_int_hasher::compare_type typed_value (mode, newc)`): the
   target stayed a template-id, so no converting constructor was found.
   When the source is a class, `CxoIcs` and `CxsConvert` now take a closed
   template-id target as its existing instance (`CxoExistingTarget`). The
   instance is only looked up, never instantiated, which keeps clear of the
   `__or_` cycle the earlier, broader attempt hit.
3. A member of a class template instance shares its pattern's parameter
   scope until the body is instantiated, so a default argument naming the
   class's parameter (`num_elements = N`, gcc
   `trailing_wide_ints<N>::extra_size`) was "`N` is not a value".
   `CxsDefaults` now instantiates the member first.

gcc emit-rtl.cc and tree-ssa-loop-im.cc compile.

Test: `test/cpp17/trait_operands_and_instance_member_defaults.cpp` in the
`--cxx17` row.
