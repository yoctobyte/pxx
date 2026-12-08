---
slug: feature-cpp17-vtables-vtts-and-construction-vtables-with-virtual-bases
track: C
prio: 20
type: feature
blocked-by: []
created: 2026-12-08
owner: pxx
summary: "C++17 workstream B: cxx_abi.inc builds the vtable groups, VTTs and construction vtables of classes with virtual bases, as g++ does: vcall and vbase offsets, virtual thunks, lost primaries and indirect primary bases. Row abi_vtt matches g++ on all 230 entries of 33 tables (18 vtables, 10 VTTs, 5 construction vtables)."
status: done
---

# Vtables, VTTs and construction vtables with virtual bases

Parent: `feature-cpp17-a-typed-cpp17-frontend-on-libstdcxx` (workstream B).
libstdc++'s iostreams need these: `basic_ios` is a virtual base of
`basic_istream` and `basic_ostream`, and `basic_iostream` derives from both.

## What cxx_abi.inc does now

- **Layout, indirect primary bases (ABI 2.4):**
  - A virtual base that is the virtual primary base of another base shares that base's address. It is not allocated separately.
  - A class picks as its own virtual primary the first nearly empty virtual base that is not an indirect primary, or the first one if all are.
- **The subobject graph:**
  - Each vtable group is built over the base subobjects of the root, and each virtual base is one shared node.
  - Final overriders are found over that graph, so a sibling can override a function of a shared virtual base (VB2::k for VD's VV).
- **Offsets (2.5.2):**
  - vbase offsets for every virtual base, in inheritance-graph order;
  - vcall offsets in the vtables of virtual bases and of classes with a virtual primary base;
  - the primary base's offsets come nearest the address point.
- **Entries:**
  - A slot that only a lost primary declares is written as 0. A lost primary is a virtual primary base that sits elsewhere in this layout.
  - When the overrider reaches the slot's class through a virtual base, the entry is a virtual thunk `_ZTv<nv>_n<vcall>_`, for example `_ZTvn16_n32_N1N1qEv`. Otherwise it is a non-virtual thunk.
- **Group order (2.5.2):** the primary vtable, then the secondary vtables of the non-virtual bases, then the virtual bases' vtables, except primary ones.
- **Construction vtables (2.6.4), `CxaCtorVtable(d, r, off)` and `CxaMangleCtorVtable`:**
  - The function entries are r's own complete-object entries, as gcc copies them.
  - The offsets and offset-to-top come from d's layout.
  - The root gets no vcall offsets of its own.
  - Bases that need no construction vtable are left out.
- **The VTT (2.6.2), `CxaVTT(c)`:**
  - the primary vtable pointer;
  - the sub-VTTs of the non-virtual bases;
  - the secondary virtual pointers;
  - the VTTs of the virtual bases.

  Each entry is written as `symbol+bytes`. `CxaTTCCls`/`CxaTTCOff` list the construction vtables it uses.

## Test

Row `abi_vtt` covers a diamond, a virtual primary, indirect primaries (`X`/`Y`/`Z`/`W`/`U`), a virtual destructor through a virtual base, and a thunk with both adjustments (`N : virtual M`, `M : P, Q2`).

- `test/cpp17/abi_vtt_oracle.cpp`, run as `nm -S abi_vtt_gxx | abi_vtt_gxx`, reads its own symbol table. That reaches the construction vtables, which are local symbols.
- It prints every vtable, VTT and construction vtable entry by entry.
- `test/cpp17/abi_vtt.pas` prints the same from cxx_abi.inc. The two are compared after a stable sort on the symbol.

The 17 classes of row `abi_layout` keep the same vtables under the new builder.

## Not yet

- covariant return thunks (`_ZTc`);
- the RTTI objects of classes with virtual bases (`__vmi_class_type_info`); the gcc target is -fno-rtti;
- the frontend side: emitting these symbols, and passing the VTT to constructors of classes with virtual bases.
