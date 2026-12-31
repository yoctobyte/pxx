# clang ASTReaderStmt.cpp: TrailingObjects' inherited getTrailingObjectsImpl overload not found

Found 2026-12-28 by the clang census (census5f/5g), at fa425715dd.

    clang/lib/Serialization/ASTReaderStmt.cpp
    no viable function for getTrailingObjectsImpl
    arguments (object llvm::TrailingObjects<clang::ConstantExpr, clang::APValue, unsigned long>;
               clang::ConstantExpr*, TrailingObjectsBase::OverloadToken<unsigned long>)
    candidates: only TrailingObjects' own (BaseTy *, OverloadToken<BaseTy>) pair
    in T* TrailingObjects<...>::getTrailingObjects() [T = unsigned long]
    used by unsigned long & clang::ConstantExpr::Int64Result()
    used by ASTStmtReader::VisitConstantExpr

The overload for OverloadToken<uint64_t> lives two levels down the
`TrailingObjectsImpl<Align, BaseTy, Top, PrevTy, NextTy, MoreTys...>` chain
and reaches the top through `using ParentType::getTrailingObjectsImpl;` at
each level (llvm/Support/TrailingObjects.h:133, :229). pxx's candidate set
had none of the inherited ones.

## Did NOT reproduce

- a hand-written model of the chain (two trailing types, using-declarations
  at each level, a friend Impl): pxx = 2.5 77 8
- the real llvm/Support/TrailingObjects.h with
  `class CE final : private TrailingObjects<CE, AP, uint64_t>`, both
  getTrailingObjects<AP> and <uint64_t>, totalSizeToAlloc (u1.py with
  SRC=, the unit's flags): compiles

So it depends on clang's ConstantExpr context (Expr.h: `class ConstantExpr
final : public FullExpr, private llvm::TrailingObjects<ConstantExpr,
APValue, uint64_t>`), perhaps the TrailingObjects instance being made while
APValue or ConstantExpr was incomplete and its using-declarations never
re-resolved. Next: model with a base class (FullExpr) and APValue declared
only at the point TrailingObjects<...> is first named.

## Fixed 2026-12-31

Cause: TrailingObjects<..., APValue, ...>'s Align argument,
AlignmentCalcHelper's alignof (APValue), did not fold while parsing:
APValue's `Data` is an AlignedCharArrayUnion whose bound is std::max over
sizeofs, and before sema the evaluator ran std::max's body unanalysed
(`__l.begin ()` unresolved). The constexpr analyse hook is now installed
before parsing. ASTReaderStmt.cpp and ExprConstant.cpp compile. See
bug-cxx17-llvm-sizeof-largestsdnode-has-no-size-in-three-codegen-units.
