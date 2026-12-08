---
slug: feature-cpp17-itanium-name-mangler
track: C
prio: 10
type: feature
blocked-by: []
created: 2026-12-08
owner: pxx
summary: "C++17 workstream B, part 1: compiler/cxx_abi.inc mangles names exactly as g++ does (Itanium C++ ABI), so objects from the new C++17 frontend can link against libstdc++.so.6. It is self-contained and not yet called by any frontend. 54 symbols are checked against nm of a g++ object."
status: done
---

# The Itanium C++ name mangler (cxx_abi.inc)

Parent: `feature-cpp17-a-typed-cpp17-frontend-on-libstdcxx` (workstream B).

## What it does

`compiler/cxx_abi.inc` has its own small entity model, so it could be written
before the trunk's AST exists:

- **Names:** namespace, class, function, variable, special unqualified names
  (`C1`, `D0`, `pl`, ...), conversion operators, and function bodies (for local
  entities). Each name has a parent, optional template arguments and ABI tags.
- **Types:** builtins, named, pointer, the two references, function, array,
  pointer to member, template parameter, pack expansion, plus cv bits.

The frontend translates its resolved entities into these tables and calls one
of:

- `CxaMangleFunc`
- `CxaMangleVar`
- `CxaMangleGuard`
- `CxaMangleSpecial` (`TV`/`TI`/`TS`/`TT`)
- `CxaMangleThunk`

It covers:

- **Substitutions:** S_/Sn_, with keys that are the substitution-free mangling, added in post-order.
- **std abbreviations:** St, Sa, Sb, Ss, Si, So, Sd.
- **Nested names:** nested names with cv and ref qualifiers.
- **Templates:**
  - template arguments: types, integer literals, packs J..E, template templates;
  - template parameters T_ and Tn_;
  - the return type written for function template specializations.
- **Local names:** Z..E with discriminators, and guard variables.
- **Internal linkage:** names in the anonymous namespace get `L`.
- **Thunks:** this-adjusting thunks.
- **ABI tags:**
  - B<tag> is written on a tagged name;
  - a namespace's tags are inherited by its members but never written (that is how `std::__cxx11` works);
  - a function or namespace-scope variable gets the tags its return type or variable type mentions and its parameters don't, recursing into template arguments. Examples: `_Z2f1B5cxx11v`, `_Z2fvB5cxx11v`.

## Test

Row `abi_mangle` in `test-core`, next to the cpp_* rows:

- `test/cpp17/abi_mangle.pas` builds 54 entities and prints their symbols.
- The sorted output is diffed against `test/cpp17/abi_mangle.expected`.
- When g++ is present, the row checks that every expected symbol is one g++ itself emits for `test/cpp17/abi_mangle_oracle.cpp`.
- That check includes library instantiations: `std::vector<int>` C1, `basic_string` C2, `char_traits<char>::assign`, and `std::__uninitialized_copy_a`, which uses T_..T2_ and S9_.

## Not yet

- Lambdas and unnamed types (`Ul..E_`, `Ut_`).
- `decltype` and expressions in signatures (`Dt`, `DT`, `X..E`).
- Template parameters of enclosing templates at depth > 1 (`TL`).
- Function parameter references (`fp_`).
- Covariant return thunks (`Tc`).
- `noexcept` function types (`Do`).

All of these get rows as the frontend first needs them. Class, vtable and
type_info layout are part 2.
