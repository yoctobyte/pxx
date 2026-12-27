---
slug: bug-cxx17-llvm-sizeof-largestsdnode-has-no-size-in-three-codegen-units
track: C
prio: 40
type: bug
status: backlog
created: 2026-12-27
owner: unassigned
summary: "MachineLICM, MachineScheduler, WindowScheduler: SelectionDAG.h:275 sizeof(LargestSDNode) (AlignedCharArrayUnion<...>) not a constant; the other ~316 CodeGen units are fine"
---

# sizeof(LargestSDNode) has no size in three llvm CodeGen units

llvm census 2026-12-27: lib/CodeGen/MachineLICM.cpp, MachineScheduler.cpp,
WindowScheduler.cpp stop at SelectionDAG.h:275, "the value of argument 3 of
template `RecyclingAllocator` is not a constant pxx can evaluate: the size of
an incomplete or unsized type" (`RecyclingAllocator<BumpPtrAllocator,
SDNode, sizeof(LargestSDNode), alignof(MostAlignedSDNode)>`).

Found with debug prints:
- the sizeof operand is the template-id AlignedCharArrayUnion<AtomicSDNode,
  TargetIndexSDNode, BlockAddressSDNode, GlobalAddressSDNode,
  PseudoProbeSDNode> (tk 15); CxeSizeAlign's ctkSpecial arm instantiates
  it (a cdkClass instance), but that instance has no size (CtDIVal <= 0 after
  the layout hook; not an open class).
- no other class fails CxeSizeAlign in the unit, so the five SDNode
  classes size fine: the union's own layout fails, i.e. its
  `static constexpr std::size_t Align = std::max({alignof(T),
  alignof(Ts)...}); alignas(Align) char buffer[std::max({sizeof(T),
  sizeof(Ts)...})];` does not fold there.
- a model with that exact AlignedCharArrayUnion and a RecyclingAllocator
  member using sizeof of it compiles and matches g++ (40 8 40), so it is
  context: what those three units include or instantiate first.

Next: print CxbErr / CxeWhy for the union's layout in MachineLICM (the
layout hook result), then reduce MachineLICM with cvise on seven.
