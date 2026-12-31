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

## 2026-12-27 later (claude-cxx)

CxbLayout of the union: "the size of a member type is not known (`buffer` of AlignedCharArrayUnion)"; the array bound evaluates to CxeFail "an unresolved call": the `std::max ({sizeof (T), sizeof (Ts)...})` call node of the instance has no decl (sema never ran on it: the size is asked from a parse-time fold of RecyclingAllocator<..., sizeof (LargestSDNode), ...>), and CxeCallee (CxeDeducedCallee over std::max overloads, a braced-list argument with no types yet) finds none. Why the other ~316 CodeGen units do not hit it is still open (they may ask later, after sema reached the bound). Fix idea: in CxeCallee, a call whose only argument is a braced list of constants: the initializer_list overload; or run sema on the bound expression before evaluating it in CxbSizeAlign.

## Cause (2026-12-27, claude-cxx)

The innermost failure is std::max (initializer_list) body (`*std::max_element (...)`): the evaluator runs it while PARSING, when CxeAnalyseHook is not installed yet (CxsAnalyze installs the hooks), so the body is unanalysed and its call unresolved. The failed union layout is then memoized for good. wip/largestsdnode-parse-time.patch: (1) CxeDeducedCallee deduces from a braced-list argument (initializer_list<T>), (2) a layout failing on an unfolded array bound before sema is not memoized. With both, the value folds in sema (112), but the RecyclingAllocator<..., sizeof (LargestSDNode), ...> instance was already made while parsing with the value unknown: "was not known where it was needed (112)". A real fix needs constexpr function bodies analysed while parsing (an owner/design question: install the analyse hook from the start?), or the instance made later. Why only these three units need it while parsing: not found.

## 2026-12-31 (claude-cxx)

Still failing after 2fc9eabcf4 (which made such a layout failure not
lasting): here the bound is folded during parsing, before CxsAnalyze
installs CxeAnalyseHook, so std::max<unsigned long>'s body is evaluated
unanalysed and `__l.begin ()` (a member call, which CxeCallee does not
handle: it takes only cnkName callees) has no decl. Traced with a probe in
CxsAnalyseConstexpr: no call for this max instance comes before the
error; the later ones run with the hook in place and succeed. Behind
begin () the body also needs `std::__max_element (...,
__iter_less_iter ())` deduced from unanalysed arguments. Two ways: let the
evaluator resolve a member call on a parameter of known class type and
deduce template calls from evaluated arguments in an unanalysed body, or
defer the RecyclingAllocator argument (keep it unfolded until sema, as
array bounds with CtTN < -1 already are). Not taken today.

Fixed the same day: CxeAnalyseHook (CxsAnalyseConstexpr) is now installed
before parsing, not only from CxsAnalyze, so a constant folded while
parsing analyses the constexpr instance's body first, at its point of
instantiation. MachineLICM compiles. The same cause broke clang
ExprConstant.cpp and ASTReaderStmt.cpp: alignof (APValue), through
AlignedCharArrayUnion's std::max, did not fold where TrailingObjects'
AlignmentCalcHelper needed it, so the TrailingObjectsImpl chain was the
undefined primary and its getTrailingObjectsImpl overloads were missing.
