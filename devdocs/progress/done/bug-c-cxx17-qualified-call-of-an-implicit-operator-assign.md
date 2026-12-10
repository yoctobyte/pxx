---
title: "C++17: `X::operator=(v)` and `x.operator=(v)` do not find an implicitly declared assignment"
status: done
owner: claude-dupwt
area: cxx-frontend
---

# Naming an implicit operator= explicitly is "not declared"

```cpp
template <int N> struct fws { long v; fws () = default; template <typename T> fws (const T &x) : v (x) { } };
template <typename S> struct gwi : S {
  template <typename T> gwi &operator = (const T &x) { S::operator = (x); return *this; }
};
struct mv { int a; mv (int x) : a (x) { } };
int main () { gwi <fws <7> > w; w = 5; mv m (1); m.operator= (9); }
```

g++ accepts both: `S::operator = (x)` and `m.operator= (9)` name the
implicitly declared copy assignment (x converted by the converting
constructor). pxx: "`operator=` was not declared" for the first, "`mv` has
no member `operator=`" for the second.

Name lookup (CpLookupIn / member access) never sees the implicit special
members, which only CxrImplicit (cxx_traits) declares, in a side scope. The
operator-syntax path does see them now (CxsOperatorCands adds CxrImplicit
4/5 for `=`; a win goes to CxsAssign's member-wise copy). This is how gcc's
cfgloop.cc `storage::operator = (x)` in wide-int.h:1002 now compiles: that
spelling reaches CxsTryOperator.

The explicit-call spellings need the same: look the name up, and when only
the implicit one exists, rewrite the call into an assignment
(`*this_as_S = x`) rather than a call to a function nobody defines.

## Fixed

CxsCall's rewrite of `Base::operator= (x)` into an assignment to the base
subobject now also takes its qualifier from a type (`CtNType2`, a
substituted template parameter such as `storage`), not only from a scope.
`x.operator= (v)` and `p->operator= (v)` on a class that declares no
operator= become `x = v` / `*p = v`. stor-layout.cc and
tree-loop-distribution.cc move past wide-int.h:1002; tree-loop-distribution.cc
now compiles.

Test: `test/cpp17/template_param_qualified_implicit_operator_assign.cpp` in
the `--cxx17` row.
