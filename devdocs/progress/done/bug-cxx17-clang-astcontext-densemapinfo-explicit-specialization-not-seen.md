# clang ASTContext.cpp: DenseMap<FoldingSetNodeID, ...> uses the primary DenseMapInfo

Status: done (C++ lane), 2027-01-02. Found by the clang census (census 5), 2026-12-27.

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

## Fixed 2027-01-02

Cause, from a stack dump at the first DenseMapInfo<FoldingSetNodeID>
instance: it is made WHILE PARSING. In DeclOpenMP.h a type name inside a
class derived from a template specialization makes the parser look for an
injected class name in that base (CpInjectedBaseOf → CpSpecScopeHook), which
instantiates the base; folding its value argument evaluates an enumerator
that takes sizeof of a class, which prepares the class, completes a
DenseMap's default KeyInfoT and makes DenseMapInfo<FoldingSetNodeID> from
the empty primary. ASTContext.cpp's explicit specialization comes later.
CxtInstantiateClass0 already moves such an instance onto a later
specialization, but only when the instance is looked up again, and
ASTContext's DenseMap names it as a class: nobody did.

Fix: CxtRecheckSpecInstances at sema start (after the parse) runs that
same check (now CxtRecheckSpecEntry) over every memo entry made before the
last class specialization was chained. ASTContext.cpp compiles.

Test: test/cpp17/an_instance_made_while_parsing_takes_a_later_explicit_specialization.cpp
(the same shape with std-free classes; = g++, the old build gives the
same `isEqual` error).
