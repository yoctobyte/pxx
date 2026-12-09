---
slug: bug-cpp17-generic-lambda-mangling
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: a generic lambda's closure mangled as UlvE_ and its operator() instances had no return type (pxx2). The closure's signature now comes from the member template's pattern (UlT_E_), auto return types mangle as Da (decltype(auto) Dc), and an operator template's encoding carries its return type (only constructors, destructors and conversion operators omit it; CxaEncodesReturn). gl(3) gives _ZNK2glMUlT_E_clIiEEDaS_ as g++. Row cxx_template covers it."
status: done
---

# Generic lambda mangling

pxx2's sample, with frank-user's parser making `[k](auto y) { ... }`'s operator() a member function template with an invented parameter:

- the closure mangled as `UlvE_` (g++ `UlT_E_`): `CxbDeclName` took the closure's signature from `operator()`, now a `cdkTemplate` with no function type;
- the int instance had no symbol, and the double one gave `_ZZ4mainvENKUlvE_clIdEET_` (g++ `...clIdEEDaS_`): the `auto` return type had no mangling, and `CxaMangleFunc` left out the return type of every raw-named function, operator templates included.

## Fix

- The closure's signature is the member template's pattern's type, its invented parameters being `T_`, `T0_`, ...
- `CxbType` mangles `ctkAuto` as `Da`, or `Dc` for decltype(auto).
- `CxaEncodesReturn` (cxx_abi) decides whether a template specialization's encoding carries its return type. It does, except for a constructor or destructor (raw `C1`.., `D0`..) or a conversion operator. It is used by all three encodings (function, local, entity).

## Test

Row `cxx_template`: `auto gl = [](auto y) { return y * 2; }; gl(3); gl(1.5);` gives `_ZNK2glMUlT_E_clIiEEDaS_` and `_ZNK2glMUlT_E_clIdEEDaS_`, which g++ emits (alongside its `S0_` ABI aliases). abi_mangle and abi_bridge are unchanged.
