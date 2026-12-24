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
