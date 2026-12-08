---
slug: feature-cpp17-covariant-return-thunks
track: C
prio: 20
type: feature
blocked-by: []
created: 2026-12-08
owner: pxx
summary: "C++17 workstream B: cxx_abi.inc emits covariant return thunks (_ZTc<this><return>) and gives an override whose return type needs adjusting a vtable slot of its own, as g++ does. Row abi_vtt grows to 280 entries, all equal to g++."
status: done
---

# Covariant return thunks (cxx_abi.inc)

Parent: `feature-cpp17-a-typed-cpp17-frontend-on-libstdcxx` (workstream B).

- **Return class:** `CxaVirtReturns(v, r)` records that virtual function v returns a pointer or reference to class r.
- **Return adjustment:** `CxaRetAdj(d, b)` converts a `d*` to a `b*` by one of two forms:
  - a fixed offset (`h<n>_`);
  - for a base inside a virtual base, the vbase offset read from d's vtable and then a fixed offset (`v<n>_n<slot>_`).
- **New slot:** an override of a primary-chain slot whose return needs adjusting gets an extra slot of its own, internally `key@class`. Its base slot holds the covariant thunk. The comparison is against the nearest overridden declaration, so `CE : CB` with the same return type adds none.
- **Entries:** each entry's return adjustment runs from the overrider's return class to that of the declaration the slot was made for. With one, the entry is `_ZTc<this adjustment><return adjustment><encoding>`, e.g. `_ZTchn16_h16_N2CC3getEv`.

## Test

Row `abi_vtt` gains R1/R2/RD/RV and CA/CB/C0/CC/CE: direct covariance, covariance through a virtual base, a this-adjusting covariant thunk in a secondary vtable, and a further override. There are 280 entries in all, equal to g++'s.

## Not yet

Covariance through a virtual base that also needs a fixed offset into it is computed but not under test.
