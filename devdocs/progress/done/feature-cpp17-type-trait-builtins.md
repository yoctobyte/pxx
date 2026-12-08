---
slug: feature-cpp17-type-trait-builtins
track: C
prio: 10
type: feature
blocked-by: []
created: 2026-12-08
owner: pxx
summary: "C++17 workstream B: gcc's type-trait builtins as libstdc++ 15 uses them unguarded. compiler/cxx_traits.inc evaluates the value traits (__is_class ... __is_pod, __is_base_of, __is_convertible) for CxeEval's cnkTypeTrait; cxx_template.inc evaluates the type traits (__underlying_type, __remove_cv, __decay ...) for ctkTrait in CxtSubstType. Row cxx_traits: 777 values over 31 types equal g++'s."
status: done
---

# Type-trait builtins (cxx_traits.inc, cxx_template.inc)

Parent: `feature-cpp17-a-typed-cpp17-frontend-on-libstdcxx` (workstream B).

## Which builtins

libstdc++ 15 guards some trait builtins with `_GLIBCXX_USE_BUILTIN_TRAIT(x)`, which follows `__has_builtin`. pxx claims none of them, so for those the library falls back to its own templates. Partial specialization (`feature-cpp17-class-template-partial-specialization`) handles that fallback. The rest are used unguarded, and those are evaluated here.

## Value traits: `CxrValueTrait(name, types, var v)`

`CxeEval` calls it for a `cnkTypeTrait` node, whose operands are `cnkTypeExpr` types (substituted first).

- **Categories:**
  - `__is_enum`, `__is_scoped_enum`, `__is_union`, `__is_class`;
  - `__is_reference`, `__is_pointer`, `__is_array`, `__is_bounded_array`, `__is_unbounded_array`;
  - `__is_function`, `__is_member_pointer`, `__is_member_function_pointer`, `__is_member_object_pointer`;
  - `__is_object`, `__is_const`, `__is_volatile`.
- **Class properties**, from the parser's flags and bases:
  - `__is_empty`, `__is_polymorphic` (declares or inherits a virtual function, an override counting even without `virtual`);
  - `__is_abstract` (pure virtual functions with no final overrider);
  - `__is_final`, `__has_virtual_destructor`.
- **C++17 aggregate** (`__is_aggregate`): no user-provided or explicit constructors, no non-public data members, no virtual functions, no virtual or non-public bases.
- **Triviality:**
  - `__is_trivially_copyable`: no user-provided copy/move/destructor, at least one live copy or move operation counting the implicitly declared ones, and trivially copyable bases and members;
  - `__is_trivial`: additionally a trivial default constructor (none user-provided or suppressed, no default member initializers);
  - `__is_pod`.
- **`__is_standard_layout`:** one access for all data, no virtual members or bases, standard-layout bases and members, at most one class with data in the hierarchy.
- **Relations:**
  - `__is_same`;
  - `__is_base_of` (class types; a class is its own base);
  - `__is_convertible`: an implicit conversion sequence from `declval<From>()` (an xvalue, or an lvalue for `U&`), through cxx_overload.inc's `CxoIcs`.

## Type traits: `CxtTypeTrait(name, types)`

- **The builtins:**
  - `__underlying_type`: the fixed type; for an unscoped enum without one, `unsigned int` or `int` by the enumerator range, as g++ chooses;
  - `__remove_cv`/`__remove_const`/`__remove_volatile`;
  - `__remove_reference`, `__remove_cvref`, `__remove_pointer`, `__remove_extent`, `__remove_all_extents`;
  - `__add_pointer`, `__add_lvalue_reference`, `__add_rvalue_reference`, `__add_const`/`__add_volatile`/`__add_cv`;
  - `__decay`.
- **Where it runs:** `CxtSubstType` substitutes a `ctkTrait`'s operands and, once none is dependent, replaces it with the result. This happens even without a template context, so sema can resolve a trait written on concrete types.

Include order: `cxx_template`, `cxx_overload`, `cxx_traits`, `cxx_constexpr`.

## Test

Row `cxx_traits` declares the 31 types of `test/cpp17/cxx_traits_oracle.cpp` as the parser leaves them (an unscoped enum's enumerators in the enclosing scope, with a using-entry in the enum's). It prints 775 `trait type value` lines. The binary traits go through `CxeEval` on a `cnkTypeTrait` node.

- **Comparison:** the output must equal what the oracle prints with g++'s own builtins, and the two `__underlying_type` results must equal the oracle's `ut<...>` symbols. 777 lines, all equal.
- **Rows unchanged:** `cxx_constexpr` now includes cxx_overload and cxx_traits; it and the other C++ rows are unchanged.

## Not yet

- `__is_constructible`, `__is_assignable` and their `trivially_`/`nothrow_` forms: these need constructor and assignment overload resolution on class types;
- `__is_invocable`, `__is_nothrow_convertible`, `__has_unique_object_representations`, `__is_layout_compatible`, `__is_pointer_interconvertible_base_of`, `__reference_*_from_temporary`;
- `__type_pack_element`, `__make_signed`/`__make_unsigned`, `__common_type` (all guarded, so not needed while pxx claims none);
- `__is_const` of an array of const, since cv sits on the element type in the model.
