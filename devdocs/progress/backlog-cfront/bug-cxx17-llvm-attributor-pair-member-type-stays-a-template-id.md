---
slug: bug-cxx17-llvm-attributor-pair-member-type-stays-a-template-id
track: C
prio: 30
type: bug
status: backlog
created: 2026-12-25
owner: unassigned
summary: "sizeof (PotentialLLVMValuesState): SmallVectorTemplateCommon<std::pair<AA::ValueAndContext, AA::ValueScope>> cannot be laid out, its T a template-id never resolved"
---

# Attributor: a pair element type stays a template-id

    #include "llvm/Transforms/IPO/Attributor.h"
    using namespace llvm;
    unsigned long f() { return sizeof(PotentialLLVMValuesState); }

with the llvm flags (scratchpad pored/runen.sh style: llvm include dirs
plus the generated llgen/include): "pxx cannot lay out class
SmallVectorTemplateCommon, which has bases: a base cannot be laid out".
Attributor.cpp fails the same way at its end (line 4167).

Traced with a debug build (CxgNeedStruct, cxx_emit.inc): the failing
instance is SmallVectorTemplateCommon<T, void> with T of kind ctkSpecial
(15), std::pair with arguments llvm::AA::ValueAndContext (a class) and
llvm::AA::ValueScope (an enum : uint8_t). It is a template-id that was
never resolved to the pair instance, so SmallVectorSizeType<T>
(sizeof (T)) and the base fail. PotentialLLVMValuesState =
PotentialValuesState<std::pair<AA::ValueAndContext, AA::ValueScope>>,
whose SetTy = SmallSetVector<MemberTy, 8>.

A model of that shape (alias, member alias SV<M, 8>, a sizeof-dependent
base) works, so the trigger is elsewhere in SetVector / SmallSetVector /
DenseSet<pair>. A g++ -E flattening is no help: pxx then parses libstdc++
as user code and stops early (__ops::_Iter_less_iter). Next step:
hdrred.py on a shadow copy of Attributor.h, or a debug print where
SmallVectorTemplateCommon is instantiated with a ctkSpecial argument.

Found by claude-cxx, 2026-12-25.
