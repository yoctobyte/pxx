---
slug: feature-cpp17-itanium-class-layout-and-vtables
track: C
prio: 10
type: feature
blocked-by: []
created: 2026-12-08
owner: pxx
summary: "C++17 workstream B, part 2: compiler/cxx_abi.inc lays out classes and builds vtable groups exactly as g++ does for non-virtual inheritance. A class with a virtual base is refused (CxaCErr) rather than laid out wrongly. Checked line for line against a g++-built oracle program."
status: done
---

# Itanium class layout and vtables (cxx_abi.inc, part 2)

Parent: `feature-cpp17-a-typed-cpp17-frontend-on-libstdcxx` (workstream B).
gcc itself builds with -fno-exceptions -fno-rtti, so plain layout and
vtables came before virtual bases and type_info.

## API

- **Build the class record**, in declaration order:
  - `CxaClsNew(name, podForLayout)`
  - `CxaClsBase(c, base, isVirtual)`
  - `CxaClsField(c, size, align, fieldCls, bitWidth)`
  - `CxaClsVirt(c, fn, params, cvq, refq, flags)`, where flags are pure, dtor, deleted, variadic.
- **Lay it out:** `CxaLayout(c)` sets:
  - `CxaCSize`, `CxaCAlign`, `CxaCDSize`, `CxaCPrimary`;
  - `CxaBOff` for each base;
  - `CxaFOff` for each field, in bits.
- **Build the vtable group:** `CxaVtable(c)` fills `CxaVt[0..CxaVtN-1]`:
  - one 8-byte entry each: a symbol, a number, or `__cxa_pure_virtual` / `__cxa_deleted_virtual`;
  - address points in `CxaVtAddr`;
  - the type_info entry is `_ZTI<class>`, or 0 when `CxaRTTI` is False.

## Rules implemented (Itanium ABI 2.4 and 2.5)

- **Primary base:** the first non-virtual dynamic base. A dynamic class with no primary base gets a vptr at 0.
- **Non-primary bases:** placed in declaration order.
  - An empty base goes at 0, then at dsize, then moves up until it doesn't share an address with another subobject of the same type.
  - A non-POD base's tail padding is reused; a POD-for-layout base's is not.
- **Fields:** an empty member of class type follows the same no-clash rule (struct F : E { E e; } has sizeof 2).
- **Bit-fields:** System V rules. A field doesn't straddle its declared unit; unnamed :0 aligns to its type but doesn't raise the class's alignment.
- **Primary vtable:**
  - the primary base's slots, then each new virtual function in declaration order;
  - this includes overriders of functions in a non-primary base;
  - a destructor fills two entries, D1 then D0.
- **Secondary vtables:** depth-first, left to right. Primary bases share.
- **Final overrider:** the most derived declarer along the path. When its subobject is at a different offset, the entry is a _ZThn thunk.
- **The frontend's job:** declare a class's implicit virtual destructor when a base has a virtual one.

## Test

Row `abi_layout` in `test-core`:

- `test/cpp17/abi_layout.pas` prints sizes, offsets and vtable entries for 17 classes.
- The output is diffed against `test/cpp17/abi_layout.expected`.
- When g++ is present, the expected file is also diffed against what `test/cpp17/abi_layout_oracle.cpp` prints once g++ builds it with -fno-rtti -rdynamic. That program names each vtable entry with dladdr.

The cases cover:

- POD and non-POD tail padding;
- empty-base clashes and bit-fields;
- multiple inheritance with thunks;
- pure virtual functions;
- a const-qualified overrider;
- a three-level hierarchy;
- a non-primary base that has its own primary base.

## Not yet

- **Virtual bases:**
  - vbase offsets and vcall offsets;
  - VTT and construction vtables;
  - nearly-empty primary virtual bases.
  - `<iostream>` needs these (basic_ios is a virtual base).
- **Covariant-return thunks.**
- **type_info objects:** layout and the __class_type_info family.
- **Rarer layout cases:** `[[no_unique_address]]`, `#pragma pack`, and over-aligned members.
