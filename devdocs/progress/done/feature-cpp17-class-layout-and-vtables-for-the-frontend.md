---
slug: feature-cpp17-class-layout-and-vtables-for-the-frontend
track: C
prio: 10
type: feature
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B, at A's request for sema/emit: cxx_abi_bridge.inc lays out the frontend's classes and unions (CxbLayout writes sizes, alignments, member, bit-field and base offsets into the AST) and gives their vtables (CxbVtable) and virtual slots (CxbVirtSlot) through cxx_abi.inc's engine. Row abi_bridge_layout: 122 values equal g++'s. Also: sizeof of an enum read the wrong field."
status: done
---

# Class layout and vtables for the frontend (cxx_abi_bridge.inc)

Parent: `feature-cpp17-a-typed-cpp17-frontend-on-libstdcxx`. Workstream A (sema, emit-C) asked for it for milestone 1.

## API

- **`CxbLayout(cls)`** writes:
  - `CtDIVal[cls]` = sizeof and `CtDAlign[cls]` = alignof;
  - `CtDIVal[field]` = byte offset;
  - `CtBOffset[base entry]` = offset. For a virtual base, this is its offset in the complete object.

  A bit-field (its width expression in `CtDTarget`) gets its bit offset instead, and `CxbBitWidth(field)` gives the width. Unions are laid out here, since the ABI engine has none: every member at 0. A reference member occupies a pointer.
- **Queries:** `CxbDSize`, `CxbHasVptr` (at offset 0 whenever the class is dynamic), `CxbVBaseOffset`, and `CxbVBaseSlot` (the vptr slot holding a virtual base's offset).
- **`CxbVtable(cls)`:** the vtable group as strings, one per 8-byte entry, in `CxbVt[0..CxbVtN-1]`. Each address point has an entry index and a subobject (offset, class decl).
- **`CxbVirtSlot(fn, variant)`:** the slot from the address point in its class's primary vtable. A destructor takes `'1'` or `'0'`.

## What it reads from the AST

- **Bases and members:** base entries; data members (`cdkField`, and a non-static `cdkVar` in a class); member functions with `cdfVirtual`/`cdfPure`/`cdfDeleted`/`cdfDtor`.
- **POD flag:** sema's `cdfPodLayout`, which decides tail-padding reuse.
- **Implicit virtuals:**
  - A function overriding a base's virtual one (same name, parameters and qualifiers) is virtual without the keyword.
  - A class with no user-declared destructor whose base has a virtual one gets the implicit destructor's slots.
- **Covariance:** a returned pointer or reference to a class is passed on, so covariant overriders get their new slot and thunks.

## Also fixed

`CxeSizeAlign` (constant evaluation) read an enum's underlying type from `CtDType`, but the parser keeps it in `CtDTarget`, so `enum class : short` was sized as 4. It now uses `CxtEnumUnderlying`, which also widens an unscoped enum whose values need 64 bits. Row `cxx_constexpr` gained `sizeof_es 2` and `sizeof_el 8`.

## Test

Row `abi_bridge_layout` declares 23 classes, unions and enums as the parser leaves them. It prints sizeof/alignof, member and bit-field offsets, base offsets (a virtual one included), 11 vtables and 9 slots.

The cases cover:
- tail padding reused after a non-POD base;
- empty-base optimisation;
- a union member;
- a reference member;
- an implicit override and an implicit virtual destructor;
- a pure function;
- a thunk in a secondary vtable;
- a covariant overrider that needs a new slot.

All 122 lines equal what `abi_bridge_layout_oracle.cpp` prints from g++. That oracle reads its own vtables through `nm -S` and `dladdr`, as `abi_vtt` does, and its slots from member pointers. Built with both fpc and pxx.

## Not yet

- VTTs and construction vtables through the bridge (the engine has them: `CxaVTT`, `CxaCtorVtable`).
- `[[no_unique_address]]`, `#pragma pack` and `alignas`.
- Arrays of empty classes as members (passed as non-class).
