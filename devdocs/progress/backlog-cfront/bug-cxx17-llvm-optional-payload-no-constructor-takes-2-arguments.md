---
slug: bug-cxx17-llvm-optional-payload-no-constructor-takes-2-arguments
track: C
prio: 40
type: bug
status: backlog
created: 2026-12-25
owner: unassigned
summary: "llvm AliasSetTracker.cpp, LICM.cpp: optional:720 no constructor of _Optional_payload takes 2 arguments (MemoryLocation into optional<MemoryLocation>)"
---

# _Optional_payload "takes 2 arguments" when a MemoryLocation becomes an optional

lib/Analysis/AliasSetTracker.cpp and lib/Transforms/Scalar/LICM.cpp fail
at /usr/include/c++/15/optional:720 (`_Optional_base (in_place_t,
_Args &&...)`'s `_M_payload (in_place, std::forward<_Args> (__args)...)`):
"no constructor of `_Optional_payload` takes 2 arguments".

Reduced, with the llvm flags:

    #include "llvm/Analysis/AliasSetTracker.h"
    #include "llvm/Analysis/AliasAnalysis.h"
    using namespace llvm;
    bool g(BatchAAResults &AA, Instruction *Inst, const MemoryLocation &MemLoc) {
      return isModOrRefSet(AA.getModRefInfo(Inst, MemLoc)); }

(getModRefInfo takes `const std::optional<MemoryLocation> &`.) Without
the first include it compiles. A chunk reduction of AliasSetTracker.h
keeps its includes (ilist.h, MemoryLocation.h, PassManager.h,
ValueHandle.h), `enum class ModRefInfo : uint8_t;` and class AliasSet
(SmallVector<MemoryLocation, 0> MemoryLocs, std::vector<AssertingVH<
Instruction>>, bit-fields, a deleted copy, `using iterator =
SmallVectorImpl<MemoryLocation>::const_iterator`). A struct holding
SmallVector<MemoryLocation, 0> alone, or the opaque enum alone, before
AliasAnalysis.h compiles. The reduced header was kept at
/tmp/claude-1000/s/156743642198/scratchpad/asred/AliasSetTracker.reduced.h
(scratch, may be gone).

Found by claude-cxx, 2026-12-25.
