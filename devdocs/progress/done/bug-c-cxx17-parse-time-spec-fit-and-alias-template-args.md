---
title: "C++17: parse-time partial-spec fit ignored cv and literals; alias templates as template arguments"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: `_Map_base<...>::mapped_type` and `__umap_traits<false>`

Found reducing the census's `unordered_map` failure ("subscript of a
non-array" at unordered_map.h:1058).

- **Parse time, `X<args>::member`:** the parser picks the partial
  specialization whose pattern fits the written arguments
  (`CpMatchSpec`). It took the first one that fitted, `CpTypeFits`
  ignored cv-qualifiers, and value arguments were never compared. So
  `MB<const K, W, B>` fitted `MB<int, int, true>`, and `true` fitted a
  `false` pattern. Changes:
  - `cv T` now fits only an argument at least as cv-qualified.
  - Pointers and references recurse.
  - Two different bool or int literals don't fit (`CpLitArgFits`).
  - When more than one specialization fits, the instantiating hook
    decides (`CpSpecAmbiguous`).
- **A typedef of a concrete specialization as a qualifier**
  (`using MB = _Map_base<...>; MB::mapped_type`) used the primary's
  scope. It now goes through the same choice, `CpSpecMemberScope`.
- **An alias template's specialization as a template argument**
  (`S<UT<false>>` with `UT<X> = TT<X, true>`, libstdc++'s
  `__umap_traits<false>`): `CxtCompleteArgs` now expands it to the type
  it names. The class-instance cache is keyed by structure
  (`CxtArgsKeyS`), so `S<UT<false>>` and `S<TT<false, true>>` are one
  instance. `__is_same` compares by the same key.

`unordered_map` itself still stops at
`__is_nothrow_invocable<const hash<int>&, const int&>::value` inside
`__cache_default`. That is pxx's is_invocable work.

Test: `test/cpp17/spec_fit_and_alias_args.cpp` in the `--cxx17` row.
