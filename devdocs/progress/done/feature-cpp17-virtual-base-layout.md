---
slug: feature-cpp17-virtual-base-layout
track: C
prio: 20
type: feature
blocked-by: []
created: 2026-12-08
owner: pxx
summary: "C++17 workstream B: cxx_abi.inc lays out classes with virtual bases as g++ does (non-virtual size and alignment, virtual bases in inheritance-graph order after the non-virtual part, a nearly empty virtual base as primary, empty virtual bases at offset 0) and names the vtable slot holding each vbase offset. Their vtables (vcall offsets, virtual thunks, VTT, construction vtables) are still refused."
status: done
---

# Virtual-base layout (cxx_abi.inc)

Parent: `feature-cpp17-a-typed-cpp17-frontend-on-libstdcxx` (workstream B).
gcc itself builds without virtual bases, but libstdc++'s iostreams
(`basic_ios` under `basic_istream`/`basic_ostream`) use them.

- **Non-virtual size:** `CxaCNVSize`/`CxaCNVAlign` record the size and alignment of a class's non-virtual part. A base subobject occupies only that part.
- **Virtual-base placement:** the virtual bases are collected in inheritance-graph order (depth first, left to right, first occurrence). They are placed after the non-virtual part, each by its non-virtual size; empty ones go at the first offset without a clash. The results are in `CxaCVBases`/`CxaCVBOffs`, read through `CxaVBaseOffset(c, v)`.
- **Primary base:** with no non-virtual dynamic base, the first nearly empty virtual base becomes the primary, at offset 0.
- **Offset slots:** `CxaVBaseSlot(c, v)` gives the vtable slot (-3, -4, ...) that holds v's offset. The primary base's vbase offsets come first.
- **Vtables:** `CxaVtable` refuses a class with virtual bases (`CxaCErr`). vcall offsets, virtual thunks, the VTT and construction vtables are the next step.

## Test

Row `abi_layout`. Five classes are added beside the 17 already there:

- diamond `VD : VA, VB2` over `virtual VV`;
- an empty virtual base;
- a nearly empty virtual primary;
- a mix of a non-virtual dynamic base and a virtual POD base.

Their sizes, offsets and vbase-offset slots equal what the g++ oracle reads back from objects and vtables.

The oracle now prints a D2 destructor name as D1. Without virtual bases the two are one function, and dladdr returned either name depending on symbol order.
