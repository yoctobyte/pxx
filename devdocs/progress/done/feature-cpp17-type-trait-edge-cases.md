---
slug: feature-cpp17-type-trait-edge-cases
track: C
prio: 10
type: feature
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: __add_pointer / __add_lvalue_reference / __add_rvalue_reference follow [defns.referenceable] (void and cv- or ref-qualified function types stay); __remove_cv, __remove_cvref, __is_const and __is_volatile see an array's cv on its element; names g++ 15 has no builtin for are dropped. Row cxx_type_traits: 39 values equal g++'s."
status: done
---

# Type-trait builtins: edge cases (cxx_template.inc, cxx_traits.inc)

This follows `feature-cpp17-type-trait-builtins`, and is needed before `__has_builtin` answers yes for these names.

## Referenceable types: `__add_pointer` and `__add_*_reference`

These follow [defns.referenceable], with the new `CxtReferenceable`:
- `void` and function types with cv or a ref-qualifier (`void() const`, `void() &`) stay as they are;
- `__add_pointer` of `void` is `void*`, and of a reference, a pointer to the referred type.

## Cv on arrays

The model keeps an array's cv on its element type. So:
- `__remove_cv` and `__remove_cvref` rebuild the array from an unqualified element (`CxtNoCv`);
- `__is_const` and `__is_volatile` look at the innermost element (`CxrElemCv`).

## Names that are not gcc builtins

g++ 15's `__has_builtin` answers 0 for `__add_const`, `__add_volatile`, `__add_cv`, `__remove_const`, `__remove_volatile` and `__is_convertible_to`. They are removed, so pxx evaluates only what gcc has.

## Test

Row `cxx_type_traits` has:
- 36 `__is_same(trait(operand), expected)` cases over every type trait;
- three array cv cases.

All 39 equal what `test/cpp17/cxx_type_traits_oracle.cpp` prints with g++'s own builtins, built with both fpc and pxx.
