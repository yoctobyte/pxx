---
title: "C++17: a template-id class template argument leaves member template parameter types unresolved (std::pair of a std::pair); resolving them exposes an endless instantiation"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# std::pair<std::pair<A, B>, C> (a, c): no viable constructor

```cpp
template <class T> struct qq { T v; };
template <class T1, class T2> struct pr { T1 first; T2 second;
  template <class U1 = int> pr (const T1 &a, const T2 &b) : first (a), second (b) { } };
int main () { qq<int> s {2}; pr<qq<int>, unsigned> c (s, 5u); }
```

pxx: "no viable function for a call to `pr`". g++ accepts it. Every
`std::pair<std::pair<...>, ...>` construction hits this, including gcc's
tree-vect-slp.cc:10940 (`vperm.quick_push ({{p.first, 0}, ...})`) and
tree-ssa-loop-im (make_pair).

Cause: substituting T1 into the member template constructor's
`const T1 &` gives the template-id as written (`qq<int>`, ctkSpecial), not
the instance class (ctkClass). The argument is the class, so `CxoIcs`
rejects the binding.

Tried 2026-12-10 (claude-dupwt), not landed:

- Resolving in `CxtSubstType`'s ctkTParam branch (`CxsResolveT` of a closed
  template-id) hangs on nested braced pairs.
- Resolving lazily at the use sites works for the mini case and the lvalue
  and rvalue std::pair cases: `CxoIcs` (source and target), `CxsConvert`,
  `CxsConvertArg`, plus trait operands for `is_constructible<T1, ...>`.
  On master f048cb2b72, though, this program then never finishes compiling:

  ```cpp
  typedef std::pair<unsigned, unsigned> lp;
  template <class T> struct V { T a[2]; unsigned n = 0;
    using ret = typename std::conditional<std::is_trivially_destructible<T>::value, T &, void>::type;
    ret pop () { return a[--n]; } void push (const T &t) { a[n++] = t; } };
  int main () { lp a (3, 4); std::pair<lp, unsigned> d (a, 6u); V<std::pair<lp, unsigned> > v;
    v.push (d); std::pair<lp, unsigned> f = v.pop (); }
  ```

  The stack is an endless cycle: CxtSubstType -> CxtSubstArgs ->
  CxtFoldArg -> CxeEval -> CxeName -> CxeTemplateName -> CxtMemberDecl ->
  CxtClassOf -> CxtSubstType. It is bounded only by the substitution depth
  cap of 600, so in practice it never finishes. A guard against resolving
  during substitution did not help: the loop comes after a successful
  resolution.

Fix the instantiation cycle first, then land the use-site resolution
(its patch is described above).

Update 2026-12-10 (claude-dupwt): with lookup-only canonicalization
(`CxtExistingInstances`, which never instantiates) applied by value and
through references, `std::pair<lp, unsigned> d (a, 6u)` is viable, and the
program above still never finishes. The deep recursion is libstdc++'s
`__or_`/`__and_` (`std::__detail::__first_t<..., __enable_if_t<!bool
(_Bn::value)>...>`), evaluating `_Bn::value` nested to the cap. So the
cycle is in trait evaluation once a pair of a pair is constructible, not
in the resolution itself. `CxtExistingInstances` is landed for pointees
only (the traverse fix).

## Resolved

Closed by bug-c-cxx17-trait-operands-template-ids-instance-member-defaults:
trait operands written as template-ids now resolve in CxrConstructible and
CxrAssignable. A class source maps a template-id target to its existing
instance by lookup only, nothing instantiated. tv2.cpp (pair of pair)
compiles without stalling, and gcc tree-ssa-loop-im.cc compiles.
