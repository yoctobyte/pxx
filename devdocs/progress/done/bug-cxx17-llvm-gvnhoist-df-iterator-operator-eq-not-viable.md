---
slug: bug-cxx17-llvm-gvnhoist-df-iterator-operator-eq-not-viable
track: C
prio: 40
type: bug
status: done
created: 2026-12-25
owner: unassigned
summary: "llvm GVNHoist.cpp: no viable operator== inside df_iterator::operator== (DepthFirstIterator.h:170)"
---

# GVNHoist.cpp: df_iterator's VisitStack == x.VisitStack has no viable operator==

After the po_iterator fix (a base naming a member of an uninstantiated
instance), lib/Transforms/Scalar/GVNHoist.cpp (and probably NewGVN.cpp,
MemorySSA.cpp, MachineRegionInfo.cpp from the same old cluster) fails at
llvm/ADT/DepthFirstIterator.h:170, `return VisitStack == x.VisitStack;`
(SmallVector<std::pair<NodeRef, std::optional<ChildItTy>>, 8>).

Each depth_first use of GVNHoist alone compiles: over
PostDominatorTree::getNode (nullptr), over &F.getEntryBlock () (const
BasicBlock *), idf_begin/idf_end over BasicBlock *, and depth_first of a
DominatorTree * or DomTreeNode *. So it depends on what the unit
instantiated before.

Reduced (prefix bisection, then the include list): with the llvm flags,

    #include "llvm/Analysis/IteratedDominanceFrontier.h"
    #include "llvm/IR/CFG.h"
    #include "llvm/IR/Function.h"
    #include "llvm/ADT/DepthFirstIterator.h"
    using namespace llvm;
    int g(Function &F) { int n = 0; for (const BasicBlock *BB : depth_first(&F.getEntryBlock())) n += BB != nullptr; return n; }

fails at DepthFirstIterator.h:170, and passes without the first include.
That header (with GenericIteratedDominanceFrontier.h) specializes
ChildrenGetterTy<BasicBlock, IsPostDom> and uses
df_iterator/GraphTraits on BasicBlock first; GVNHoist.cpp's first failing
prefix ends with GVNHoist::run (line 542).

Found by claude-cxx, 2026-12-25.

## Traced (claude-cxx, 2026-12-25)

In the failing `*this == x` inside df_iterator::operator!=, `*this` is the
instance and x has the unresolved injected type df_iterator<BasicBlock *,
df_iterator_default_set<...>, false, GraphTraits<BasicBlock *>>, whose
SetType argument is df_iterator_default_set<typename BasicBlock
*::UnknownGraphTypeError>: GraphTraits<BasicBlock *>::NodeRef taken from
the PRIMARY GraphTraits (llvm/ADT/GraphTraits.h, `using NodeRef = typename
GraphType::UnknownGraphTypeError`), not CFG.h's specialization. So some use
made through IteratedDominanceFrontier.h (IDFCalculatorBase<BasicBlock,
IsPostDom>, ChildrenGetterTy, GraphDiff<BasicBlock *, ...>) reaches
GraphTraits<BasicBlock *> before CFG.h declares the specialization, and
that result is kept. A hand model of that order (a partial specialization
over an incomplete BB, a class template over CalcBase<BB, P>, the
specialization after) passes; next: cut IteratedDominanceFrontier.h and
CFGDiff.h down on copies.

## Header reduction (2026-12-25 night)

hdrred.py on shadow copies (scratchpad gvred/: GIDF.red.h, IDF.red.h,
a.cpp, run.sh) keeps the failure with 7 chunks each:
GenericIteratedDominanceFrontier.h down to the primary
`template <class NodeTy, bool IsPostDom> struct ChildrenGetterTy { using
NodeRef = typename GraphTraits<NodeTy *>::NodeRef; ... range get (const
NodeRef &N); };` and IDFCalculatorBase (its ChildrenGetterTy member and
members); IteratedDominanceFrontier.h down to IDFCalculator<IsPostDom>
and the out-of-class `ChildrenGetterTy<BasicBlock,
IsPostDom>::get (const NodeRef &N)` definition. The partial
specialization ChildrenGetterTy<BasicBlock, IsPostDom> was dropped by the
reducer and the failure stayed, which points at the out-of-class member
definition (or IDFCalculator's `typename IDFCalculatorBase::ChildrenGetterTy`)
making the PRIMARY's members for <BasicBlock, IsPostDom>: its NodeRef asks
GraphTraits<BasicBlock *> before CFG.h's specialization, and that
instance (NodeRef = BasicBlock *::UnknownGraphTypeError) is memoized for
the later df_iterator. A hand model with the partial specialization in
place (gt2.cpp shape) passes, so check which of the two names reaches the
primary in the real header with the specialization present: a debug print
in CxtInstantiateClass for GraphTraits with a BasicBlock * argument.

Debug trace (dbgwt2, print in CxtInstantiateClass for GraphTraits /
ChildrenGetterTy over BasicBlock): with the original headers,
ChildrenGetterTy<BasicBlock> is instantiated at IteratedDominanceFrontier.h:66
(the out-of-class get's return type `typename ChildrenGetterTy<BasicBlock,
IsPostDom>::ChildrenTy`), and while it is cloned (cloning 1)
GraphTraits<BasicBlock *> is instantiated five times, before CFG.h. The
same trace appears for a hand model with the real names (trie/gt4.cpp)
and the model passes, so the early instance alone is not the bug: what
differs is that in llvm the early GraphTraits<BasicBlock *> instance (the
primary, NodeRef = UnknownGraphTypeError) is kept and found again by
df_iterator's injected type after CFG.h's explicit specialization. Next:
print, at the df_iterator failure, which GraphTraits<BasicBlock *> decl
the SetType argument came from, and whether the CFG.h specialization
replaced the memo entry (CxtExplicitSpecOfType) for the instance key.

Fixed in 9ed9309b4b (claude-cxx, 2026-12-26): an instance memo entry made before a class specialization was chained chooses again on its next hit (CtClassSpecEpoch / CxtSpecEpoch), and an explicit specialization takes the entry. GVNHoist.cpp compiles. No standalone test: the hand models pass without the fix too.
