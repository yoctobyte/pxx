---
title: "C++17: partial specializations vs written arguments; nested bool arguments; concrete member typedef qualifiers; decltype in member aliases"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: four bugs behind unordered_map's mapped_type

The census probe `unordered_map` stopped at `m[1] - 2`: "invalid operands
to `-` (typename std::_Hashtable<...>::mapped_type, int)". `mapped_type`
comes from the base `_Map_base`, a partial specialization selected by a
defaulted bool, `_Traits::__unique_keys::value`. Four separate bugs sat
on that path. Test: `test/cpp17/spec_match_written_args.cpp` in the
`--cxx17` row.

- **A bool argument nested in another argument list mangled as `L?0`.**
  `ht<int, tr<true>>` and `ht<int, tr<false>>` got the same symbol (C
  error "stray token EEE"). The parser leaves a value argument untyped,
  and sets its value only for int literals. `CxtCompleteArgs` normally
  fills both in, but never reaches a specialization written inside
  another's arguments. The mangling bridge (`CxbTmplArgList`) now gives
  such a literal its parameter's type (else the literal's own) and its
  value.
- **`traits<true>::uk::value`** (uk = `bc<U>`, an alias of a
  specialization) used the pattern's `ic::value` (C: "undeclared
  `_ZN2ic5valueE`"). `CpParseQualifier` took the typedef's own type,
  which is written in `traits`' parameters. When the qualifier before
  it is concrete (`CpConcreteQual`), the step is now `CtTyDependent(prev,
  name)` and sema resolves it through the instance. Parsing at top level
  also counted `bc<U>`'s value argument as not dependent, because
  `CpArgsDependent` only checks inside a template; the new
  `CpArgsMayDepend` doesn't depend on where the parser is.
- **Partial specialization matching against written arguments.**
  `mb<int, pr<const int, long>, ...>` did not match `mb<K, pr<const K,
  V>, ...>`. `CxtDeduceSpecial` accepted only an instantiated class as
  the argument; it now deduces a same-template specialization from its
  written arguments. `CxtMatchSpec` compared the substituted pattern
  with the arguments by type handle. A specialization written twice gets
  two handles, and the substituted one was already an instance.
  `CxtArgsKeyS` now keys a specialization by the class instance it
  names.
- **`using t = decltype(_S_test<int>(0))` in `struct D : other_impl`**
  was "`_S_test` was not declared". Sema resolved the decltype where the
  alias was used, not in the class where it was written.
  `CpDecltypeScopeOf` records the scope each decltype operand is written
  in; a class scope is used for lookup.

The template-instance form of the last item (`__result_of_impl`'s
alias, type_traits:2793) is pxx's: it's in their worktree, waiting to
land. After that, `std::unordered_map`'s `mapped_type` should resolve:
`_Map_base` and `_Hashtable` written out directly already give `long`.
