---
title: "C++17: names through the bases of a concrete specialization; class template defaults added by a later declaration"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: names reached through a concrete specialization's bases

Reported by pxx2's census of gcc 15.2's host sources (mem-stats.h:283,
dumpfile.h:214, vec.h:263) and by pxx. Test:
`test/cpp17/gcc_dependent_bases.cpp` in the `--cxx17` row.

- `struct lh : nofree<loc> { static int hash(value_type l); }`, with
  `value_type` declared in `ptr_hash<T>`, the base of `nofree<T>`, was
  "expected `)`". When a base is a concrete specialization that is not
  instantiated yet, `CpLookupBases` searches the primary template as a
  stand-in. It skipped that primary's own bases because they are
  dependent, but under a concrete specialization they are not. It now
  searches a stand-in primary's dependent bases too (`CpViaSpec`). When a
  dependent typedef is found that way, `CpParseTypeName` defers it to the
  instance as `CtTyDependent(spec, name)` (`CpFoundViaSpec`), and sema
  resolves it as it already does `Vec<int>::iterator`. With a direct
  `ptr_hash<loc>` base, `value_type` used to resolve to the primary's
  `T*`; it now resolves to `loc*`.

  Instantiating the base during parsing, which was tried first, broke
  libstdc++. `__bool_constant<...>` became "expected a type" in
  stl_uninitialized.h, hashtable_policy.h and stl_tree.h. Don't
  instantiate from a name lookup.
- `std::underlying_type<E>::type` was "expected `)`" in a cast. `type` is
  declared in the base `__underlying_type_impl<_Tp>`. `CpParseTypeName`
  now looks the name up through the stand-in's bases, and then in the
  instance. A template-id with arguments that are not dependent, whose
  pattern has bases, gets its instance scope in `CpParseQualifier`.
- `desc<int>::lh::hash(&x)`, a class nested in a class template named
  through the instance, was "`hash` was not declared". Sema looked `hash`
  up in `desc<int>` itself. `CxsInstanceScope` now maps the pattern's
  nested class to the instance's.
- `template <typename, typename, typename> struct vec;` followed by a
  definition that gives defaults: `vec<int>` ignored the defaults and never
  reached the partial specialization (pxx2: "auto_vec has no member
  safe_push"). The definition took the out-of-line-member branch, which
  kept the forward declaration's parameters. It now goes to the
  redeclaration merge. That merge carries type defaults as well as value
  defaults (`CpCarryTParamDefault`), in both directions, and adopts the
  defining declaration's parameters.

pxx's 0c41f94869 had already fixed the `std::make_signed<unsigned>::type`
cast that pxx2 reported alongside these.
