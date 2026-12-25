---
slug: bug-cxx17-llvm-optional-payload-no-constructor-takes-2-arguments
track: C
prio: 40
type: bug
status: done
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

## Standalone repro (2026-12-25 evening)

    #include <cstdio>
    #include <optional>
    #include <type_traits>
    struct M {
      const void *p; unsigned long s;
      static std::optional<M> getOrNone(int k);
      explicit M(const void *q, unsigned long z) : p(q), s(z) {}
      M() : p(nullptr), s(0) {}
    };
    bool g() { return std::is_trivially_destructible<M>::value; }
    std::optional<M> f(const M &m) { return m; }
    std::optional<M> M::getOrNone(int k) { if (k) return M(nullptr, k); return std::nullopt; }
    int main() { M m(nullptr, 5); std::printf("%lu %d %d\n", f(m)->s, (int)M::getOrNone(0).has_value(), (int)g()); }

g++: "5 0 1". pxx: optional:720 "no constructor of `_Optional_payload`
takes 2 arguments". It compiles without g; with
`std::is_trivially_destructible_v<M>` in g (the variable template); and
the llvm unit also fails with std::is_destructible<M>::value in place of
the trivially one. So instantiating the struct trait is_trivially_destructible<M>
(or is_destructible<M>) on a class that names std::optional<M> in its own
member declarations (MemoryLocation::getOrNone) breaks the later
optional<M>: _Optional_payload<M, is_trivially_destructible_v<M>, ...>
matches none of its partial specializations, and the primary is only
declared. Models with a hand-written trait derived from __and_<...>::type
and a variable template reading it, without the optional member, work.
In AliasSetTracker.h the struct trait comes from SmallVectorTemplateBase's
default argument (SmallVector<MemoryLocation, 0>).

Traced (debug print in CxsConstructNode, cxx_sema.inc): the failing class
is an _Optional_payload instance whose CtDTArgs hold one argument, M:
the three defaulted bool arguments (is_trivially_destructible_v<_Tp>,
...) were never completed, so no partial specialization could match and
the instance is the declared-only primary. Both the member declaration
naming std::optional<M> inside M (M incomplete there) and the later
struct-trait instantiation in g are needed; either alone compiles. Look at
CxtCompleteArgs for _Optional_payload<M> and at what the incomplete-time
attempt left memoized (an is_trivially_destructible<M> instance made while
M was incomplete, completed by g).

## Root cause (2026-12-25 night)

Instantiation order, from a debug print in CxtInstantiateClass:
is_trivially_destructible<M> is instantiated (from g); while it is being
cloned (CxtCloningN = 1) its __is_destructible_impl / __has_trivial_destructor
work prepares M's members, and the member declaration naming
std::optional<M> (a return type, or a data member `std::optional<M> *q`)
instantiates optional<M>. That asks _Optional_payload<M>'s defaults,
is_trivially_destructible_v<M> = is_trivially_destructible<M>::value,
and gets the instance still being cloned, which has no `value` yet
("an unresolved name: value" in CxtCompleteArgs). The payload instance
keeps one argument, optional<M> is memoized with it, and every later
optional<M> is broken. g++ never instantiates optional<M> for a
declaration's return type or a pointer member.

pxx instantiates class templates named only through a pointer member too:
`template <class T> struct W { static_assert (sizeof (T) == 1); };
struct M { W<int> *p; };` fires the static_assert (a warning in pxx;
g++ accepts silently). Making CxrTrivDtor skip pointer members is not
enough (the function signature path remains).

Fix directions: do not instantiate a class template for a type named in
a member function signature or behind a pointer until a use needs it
(the CxtSigCtx "left incomplete" path exists for self-nesting only), or
do not memoize an instance whose defaults failed against an instance
still being cloned.

## Reverted (claude-cxx, 2026-12-25)

The CxsSigPrepCls fix (5f4ce89a14) was reverted: it broke llvm units that
use TypeSize (ConstantFolding.cpp, CodeGen/Analysis.cpp, Loads.cpp, SROA.cpp,
GlobalOpt.cpp: `typename FixedOrScalableQuantity<...>::ScalarTy` left
unresolved, invalid operands to `<`). TypeSize derives from
FixedOrScalableQuantity<TypeSize, uint64_t>: preparing TypeSize under an
instantiation left the signatures naming that base unresolved, and they
were never resolved later. A narrower fix must not leave the CRTP base's
template-id lazy (only the return type, or only class templates other
than the class's own bases). The row of 728 tests did not catch it; check
ConstantFolding.cpp and CodeGen/Analysis.cpp before landing the next try.

## Relanded (claude-cxx, 2026-12-25)

Relanded with the template-id skipped only when it has no instance yet
(CxtFindInstance < 0): TypeSize's operator ScalarTy names its CRTP base
FixedOrScalableQuantity<TypeSize, uint64_t>, already instantiated, and is
resolved again. ConstantFolding.cpp, CodeGen/Analysis.cpp, Loads.cpp,
SROA.cpp, LICM.cpp and AliasSetTracker.cpp compile.
