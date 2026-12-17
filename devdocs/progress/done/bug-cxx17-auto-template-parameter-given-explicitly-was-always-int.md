---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a `template <auto A>` function template given A explicitly took int for A whatever the argument (decltype, mangling LDa, arithmetic), and two arguments of one value but different types shared an instance
---

# An explicit argument for `template <auto A>` was always int

llvm MathExtras:

    template <auto Align, typename V, typename T = common_uint<decltype(Align), V>>
    constexpr T alignTo(V Value);

`alignTo<static_cast<uint8_t>(128)>(static_cast<uint8_t>(200))` must
wrap to 0 in uint8_t. pxx computed 256, and unittests/Support
MathExtras.AlignTo failed.

Three faults, all in compiler/cxx_template.inc:
- CxtDeduceFunc folded the explicit argument, which drops its
  expression. CxtDedResult then gave the argument the parameter's type,
  which is the `auto` placeholder (mangled LDa128E, every reader took it
  as int). The type is now deduced from the argument as written
  (CxtAutoArgType) and kept in the value parameter's otherwise unused
  CxtDedType slot. CxtDedResult reads it: Lh128E, as g++ mangles it.
- CxtAutoArgType read an unanalysed argument (a cast) as int. It now asks
  the decltype hook for the expression's type.
- CxtArgsKey keyed a value argument by its value only, so `isu8<1>` and
  `isu8<(uint8_t) 1>` were one instance. A non-int type is now part of
  the key.

Not covered: a class template's `static constexpr auto v = A` still
takes int.

Test: test/cpp17/auto_template_parameter_takes_the_type_of_its_explicit_argument.
The published compiler fails on it. With MathExtrasTest.cpp rebuilt,
MathExtras passes 27/27.
