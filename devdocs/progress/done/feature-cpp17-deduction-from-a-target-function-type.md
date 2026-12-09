---
slug: feature-cpp17-deduction-from-a-target-function-type
track: C
prio: 5
type: feature
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B, for std::cout << std::endl (milestone 3): CxtDeduceFromType deduces a function template's arguments from a target function type ([temp.deduct.funcaddr]), and an overload-set argument is viable, as an exact match, for a pointer/reference-to-function parameter when sema's [over.over] hook (CxoAddrOfHook, frank-user's CxsAddrOfOverload) finds a member of that type. Row cxx_template covers both."
status: done
---

# Deduction from a target function type

`std::cout << std::endl` passes the overload set `endl` to `basic_ostream::operator<<(__ostream_type& (*)(__ostream_type&))`. The split was agreed with frank-user:

- **B (this ticket):** `CxtDeduceFromType(tmpl, explicitTArgs, ftype)` deduces the pattern's function type against `ftype` and fills defaults (`CxtDedStart` and `CxtDedFinish`, split out of `CxtDeduce`). It requires the specialization's type to equal `ftype` exactly, and returns the arguments or -1.
  In `CxoRow`, an argument that is an overload set (a `cnkName` with `CtNList` and no type) is viable as an exact match for a parameter of pointer-to-function, reference-to-function or function type when `CxoAddrOfHook(n, target)` finds a function. The hook is nil until sema installs it, and while it is nil the argument is not viable.
- **A (frank-user):** `CxsAddrOfOverload` in cxx_sema picks the function per [over.over] and rewrites the converted node.

Not yet: a function template parameter deduced from an overload-set argument ([temp.deduct.call]/6).

## Test

Row `cxx_template`:
- `W<char> &(*p)(W<char> &) = el;` with `template<class T> W<T> &el(W<T> &)` gives `_Z2elIcER1WIT_ES3_`. A target `W<char>&(W<long>&)` is refused.
- `sh(el)` against `sh(W<char>&(*)(W<char>&))` and `sh(int)`, through a test hook, picks the first: `_Z2shPFR1WIcES1_E`.

Both symbols are as g++ emits them.
