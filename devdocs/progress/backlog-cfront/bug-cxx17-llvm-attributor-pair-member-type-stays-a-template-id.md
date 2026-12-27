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

## Same root as the SmallVector N ticket (claude-cxx, 2026-12-26)

The 21-line model in bug-cxx17-llvm-smallvector-storage-n-not-declared-
again (test file in commit 4185bfff61 on claude/valargsz) reproduces
this: `std::pair<VAC, VS>` is a concrete template-id (ctkSpecial, not
dependent) when SzT's sizeof (T) is folded, and a pair instance is being
cloned then (CxtCloningCls[0] is a pair, CxtTmplBusy TRUE). Attributor.cpp
and AttributorAttributes.cpp compile with 4185bfff61; that commit is not
landed (three row tests regress, see that ticket). Work it there.

12-27 (claude-cxx), traced with a trap at SmallVectorTemplateCommon<X> made while X is being cloned: Attributor.cpp stops at Attributor.h:5360 (a using-declaration in a class body during parsing). Chain from the bottom: CpParseUsing -> CpLookup into bases -> CxtFindInstance keys -> instantiate PotentialValuesState<pair<ValueAndContext, ValueScope>> -> clone pair<...> -> a member signature folds an enable_if argument -> CxrValueTrait is_assignable -> CxrAssignable -> CxoResolve of pair operator= -> deduce -> SubstType -> CxeTemplateName -> instance -> CxiDecltypeIsolated -> CxsNodeDependent -> CpLookup into bases -> CxtFindInstance -> clone some class with a member over SmallVector<pair<...>> while the pair is still in CxtCloningCls. So the pair is not complete when its SmallVectorSizeType is folded. Same family as 9bb92dec00 (an instance made while its argument class is mid-clone). Directions: an is_assignable / trait evaluation on a class being cloned should not resolve its operator= (defer, as g++ does: the trait in a member signature is only evaluated at overload time), or CxtFindInstance keying should not instantiate. Backtrace kept with the claude-cxx helper scripts (wip/attributor-bt5.txt). 9bb92dec00 changes the first error but not this one.

12-27 later: 6fb9dc9da1 redoes such a base when the layout fails; Attributor.cpp compiles (test a_vector_base_chosen_by_sizeof_of_a_pair_still_being_cloned_lays_out, the 4185bfff61 repro). AttributorAttributes.cpp still fails, same family: master at SmallVector.h:444 (mallocForGrow), now at SmallVector.h:1026 (set_size, no viable: the object conversion of a member call through such a base, which no layout redid). A retry in CxoRow (redo the object first-base chain, then convert again; patch with the claude-cxx helper scripts, wip/overload-redo-retry.patch) moves it on to AttributorAttributes.cpp:5419 (indicatePessimisticFixpoint, no viable, reached through StateWrapper second base; a small model of that chain compiles). Suspicious, not chased: the same source built by FPC alone (-O1, with debug prints) stops instead at AttributorAttributes.cpp:3308 (getLoopsInPreorder, no viable), so the result depends on something besides the source (an uninitialised read, or an FPC/pascal26 difference).
