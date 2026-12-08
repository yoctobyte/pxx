---
slug: feature-cpp17-vtts-and-construction-vtables-for-the-frontend
track: C
prio: 10
type: feature
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: cxx_abi_bridge.inc gives the frontend VTTs (CxbVTT, with sub-VTT start indices and the entries holding the class's own vptrs) and construction vtable groups (CxbCtorVtable), so emit can write constructors of classes with virtual bases. cxx_abi.inc records the indices. Row abi_bridge_vtt."
status: done
---

# VTTs and construction vtables for the frontend (cxx_abi_bridge.inc)

This follows `feature-cpp17-class-layout-and-vtables-for-the-frontend`. Constructors and destructors of classes with virtual bases need it (ABI 2.6).

## API

- **`CxbVTT(cls)`:** the VTT entries `CxbTT[i]`, as `symbol+bytes`. It also gives:
  - `CxbTTSub*`: where each base's sub-VTT starts. A constructor passes `&vtt[idx]` to that base's base-object constructor.
  - `CxbTTPtr*`: which entries hold cls's own vptrs, per subobject. A base-object constructor stores them from the VTT it receives.
  - `CxbTTC*`: the construction vtable groups the VTT uses.

  A sub-VTT has the layout of the class's VTT without the virtual-base part. So the indices hold in the class's complete VTT, and in its sub-VTT inside any derived class's.
- **`CxbCtorVtable(cls, base, off)`:** a construction vtable group in `CxbVt`/`CxbVtAddr*`.
- **Symbols:** `CxbCtorVtableSymbol` and `CxbVTTSymbol`.

`cxx_abi.inc`'s `CxaVTT` records the two index lists (`CxaTTSub*`, `CxaTTPtr*`) as it builds the VTT.

## Test

Row `abi_bridge_vtt` declares `abi_vtt_oracle.cpp`'s classes `VD` (a diamond over a virtual base), `U` (nested virtual bases) and `DD` (a virtual destructor through a virtual base), as the parser leaves them.

- **Entries:** it prints their vtables, VTTs and construction vtables. Every such line must be one in `abi_vtt.expected`, which the `abi_vtt` row checks against g++. All 89 are, and no line of those classes is missing.
- **Indices:** the sub-VTT and vptr indices are printed with the entry they name. They agree with the entries, and with the ABI's order: primary, then non-virtual sub-VTTs, then secondary vptrs, then virtual VTTs.
- **Builds:** fpc and pxx.

## Not yet

g++ itself has no oracle for which VTT index a constructor passes. A codegen row will check that, once emit-C writes constructors: a pxx-built class with virtual bases constructed and called against g++-built code.
