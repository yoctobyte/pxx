# bug: "`N` was not declared" at SmallVector.h:1112 again (Evaluator.cpp, GlobalOpt.cpp)

llvm lib/Transforms/Utils/Evaluator.cpp and lib/Transforms/IPO/GlobalOpt.cpp
(both include llvm/Transforms/Utils/Evaluator.h) fail with
`SmallVector.h:1112: C++: \`N\` was not declared (at \`N\`)`, in
SmallVectorStorage's `alignas(T) char InlineElts[N * sizeof(T)];`.

CxeArgClosed (cxx_constexpr.inc) fixed one path to this message for
unittests/Support/Path.cpp; this is another one. Evaluator.h has
`struct MutableAggregate { Type *Ty; SmallVector<MutableValue> Elements; }`
with MutableValue holding a PointerUnion<Constant *, MutableAggregate *>
(the default inline count through CalculateSmallVectorDefaultInlinedElements,
sizeof (SmallVector<T, 0>)). A small model of that shape (incomplete Agg,
default N from sizeof (SV<T, 0>)) compiles and runs right, so the trigger
is something more. Needs a reduction of Evaluator.cpp (g++ -E, then cut).

Found by claude-cxx, 2026-12-24 night, in the llvm Analysis closure run.

## Reduced (claude-cxx, 2026-12-25)

With the llvm flags of Evaluator.cpp, this file alone fails the same way:

    #include "llvm/Transforms/Utils/Evaluator.h"
    int g(llvm::Evaluator *e) { return e ? 1 : 0; }

while `int g() { return 0; }` after the same include compiles. So naming
the class Evaluator (a pointer parameter is enough) triggers it,
presumably sema preparing Evaluator and its nested MutableValue /
MutableAggregate (SmallVector<MutableValue> Elements, default inline
count) and its members (SmallVector<Function *, 4> CallStack,
SmallVector<std::unique_ptr<GlobalVariable>, 32> AllocaTmps, DenseMap
MutatedMemory, SmallPtrSet...). A model with those shapes (nested
private Agg/Val, SV<Val> with the default from sizeof (SV<T, 0>), SV<T *,
4>, the outer class named through a pointer) compiles. Next: cut
Evaluator.h's member list down on a copy (in the scratchpad, -I before
llvm's include dir) until it passes.

## Reduced further (claude-cxx, 2026-12-25)

This header, in place of llvm/Transforms/Utils/Evaluator.h (a copy under
an -I before llvm's), with `int g(llvm::Evaluator *e) { return e ? 1 : 0; }`,
still fails:

    #include "llvm/ADT/DenseMap.h"
    #include "llvm/ADT/PointerUnion.h"
    #include "llvm/ADT/SmallVector.h"
    namespace llvm {
    class Constant; class GlobalVariable; class Type;
    class Evaluator {
      struct MutableAggregate;
      class MutableValue {
        PointerUnion<Constant *, MutableAggregate *> Val;
      public:
        MutableValue(Constant *C) { Val = C; }
        MutableValue(const MutableValue &) = delete;
        MutableValue(MutableValue &&Other) { Val = Other.Val; Other.Val = nullptr; }
        ~MutableValue() {}
      };
      struct MutableAggregate {
        Type *Ty;
        SmallVector<MutableValue> Elements;
      };
      DenseMap<GlobalVariable *, MutableValue> MutatedMemory;
    };
    }

It passes with a plain `MutableAggregate *` for the PointerUnion, with an
unrelated PointerUnion<Constant *, int *>, or without the MutatedMemory
member (a SmallVector<MutableValue, 2> in its place still fails; deleting
the copy constructor does not matter). So: PointerUnion<..., MutableAggregate *>
named while MutableAggregate is incomplete, whose traits take its alignof
(PointerLikeTypeTraits<T *>::NumLowBitsAvailable), and MutableAggregate
holding SmallVector<MutableValue> with the default inline count (sizeof
of SmallVector<MutableValue, 0>, MutableValue still being defined). A
hand model of lazy alignof traits (PIP with a static_assert in a member)
passes; llvm's PointerIntPair / PointerUnionUIntTraits shape is next.

Also passing in place of the PointerUnion member: PointerIntPair<void *, 1,
int, pointer_union_detail::PointerUnionUIntTraits<Constant *,
MutableAggregate *>>; a static constexpr NumLowBitsAvailable of
PointerLikeTypeTraits<MutableAggregate *>; PointerIntPair<MutableAggregate *,
1>. So it is PointerUnion's own class (PointerUnionMembers, CRTP over
PointerUnion<PTs...>), not the traits. Repro files:
/tmp/claude-1000/s/156743642198/scratchpad/svred (run2.sh, min1.h; scratch).
