# clang ASTContext.cpp: DenseMap<FoldingSetNodeID, ...> uses the primary DenseMapInfo

Status: open (C++ lane). Found by the clang census (census 5), 2026-12-27.

## Symptom

`clang/lib/AST/ASTContext.cpp` fails:

    llvm/ADT/DenseMap.h:661: C++: `isEqual` was not declared (at `isEqual`)
    note: in ... DenseMapBase<...>::doFind ... used by ASTContext::getAutoTypeInternal

ASTContext.cpp defines, at line 116 and outside namespace llvm,
`template <> struct llvm::DenseMapInfo<llvm::FoldingSetNodeID> { ... isEqual ... }`.
`ASTContext.h` declares `mutable llvm::DenseMap<llvm::FoldingSetNodeID, AutoType *> AutoTypes;`
long before that. `AutoTypes.find (ID)` then resolves `KeyInfoT::isEqual` in
the (empty) primary `DenseMapInfo<T, Enable = void>`: the instance seems
made from the primary before the explicit specialization is declared, and
kept.

## What is known

- A small model of exactly that shape (primary defined empty, a class
  holding the map before the qualified explicit specialization, uses
  after it) compiles and runs right; so do sizeof / a class template
  deriving from U with `const Ctx &` parameters before the specialization.
- Include bisection of the unit's first 135 lines plus the use: the one
  header that makes it fail is `clang/AST/DeclOpenMP.h` (not its includes
  OpenMPClause.h or Expr.h alone). Something in DeclOpenMP.h's own content
  (OMPDeclarativeDirective<U>, `new (C, DC, size (...)) T (...)` with a
  `const ASTContext &C`) instantiates DenseMapInfo<FoldingSetNodeID> early.
- Repro (compile with the ASTContext.cpp flags, e.g.
  `SRC=densemapinfo-red5.cpp u1.py BIN clang/lib/AST/ASTContext.cpp`):
  ~/.claude/projects/-home-neo-pxx/scripts/densemapinfo-red5.cpp (50 lines).

## Next step

Reduce DeclOpenMP.h itself (a scratch copy) to the declaration that
triggers it. Likely fix: an explicit specialization declared after an
implicit instance of the same arguments that nobody needed complete
should replace it (g++ never instantiates DenseMapInfo there).
