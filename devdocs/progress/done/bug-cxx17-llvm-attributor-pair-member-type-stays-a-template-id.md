---
slug: bug-cxx17-llvm-attributor-pair-member-type-stays-a-template-id
track: C
prio: 30
type: bug
status: done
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

## 2026-12-27 (claude-cxx): AttributorAttributes.cpp reaches its last line

Landing with b64a9091 (base checks) and the conversion-walk commit:
CxoIsBaseOf, CxsDerivesFrom and the user-conversion base walk now go
through CxtBaseClassOf, and the member-call retry (wip/overload-redo-retry)
is in. The file went 444 (mallocForGrow) -> 1026 set_size -> 5419
indicatePessimisticFixpoint -> 5487 IRPosition copy -> 10458
getAssumedSimplifiedValues -> 13753 (the end of the file):
"pxx cannot lay out class IRAttribute, which has bases: the class cannot be
laid out".

The cause there: IRAttribute<K, StateWrapper<IncIntegerState<...>,
AbstractAttribute>, AAAlign>'s base 0 stays a ctkSpecial (template-id of
StateWrapper, decl 125474); CxtBaseClassOf finds the instance (126079) but
CxtClassOf already resolves it, so nothing is ever stored, and the layout
(CxbClass0), the emitter's base check (CxgNeedStruct) and every other emit
walk read CtBType as stored.

Tried and dropped: storing the resolved base (CtTyClass) in CxbClass0 or
in CxgNeedStruct (which runs mid-sema too) brings SmallVector.h:1026
set_size back: the redo (CxtRedoBases) needs the bases unresolved. Gating
the store on `not CxtBasesUnresolved(c)` keeps set_size fixed but then
IRAttribute itself counts as unresolved and is not stored either. Patch:
scripts/wip/emit-store-instance-bases.patch. Next idea: store only when the
resolved instance's own targs contain nothing CxtArgUnresolved (per base,
not per class), or let the layout read through a CxbBaseClass(b) wrapper
that resolves without storing, and convert the emitter's ~20 base walks.

Also tried: the per-base gate (store when the resolved instance targs have nothing CxtArgUnresolved; wip/emit-store-instance-bases-perbase.patch): set_size stays fixed but 13753 still fails, so the StateWrapper instance itself (126079) probably does not lay out either; next step print CxbErr for it.
Diagnosed with it applied: IRAttribute base 0 is still tk 15 at the error, so the gate refused it: the StateWrapper instance (126079) has a template argument that is itself still a template-id (IncIntegerState<...>, CxtArgUnresolved counts ctkSpecial). The root is one level deeper: instance arguments stored as template-ids. Fix there (resolve a ctkSpecial argument that names a concrete instance when the instance is made), not in the layout.

And: relaxing that gate to accept a non-dependent template-id argument that names a class (wip/emit-store-instance-bases-relaxed.patch) stores it, and set_size (SmallVector.h:1026) comes back. So any store during the file disturbs the SmallVector redo; the store has to wait until the redo has had its chance, or the layout must read bases through a resolving wrapper without storing. Parked here 12-27.

Also: resolving without storing (CxbBaseCls/CxgBaseT wrappers in the layout loop after the redo, and in all emitter base reads; wip/layout-base-wrapper.patch) brings set_size back too: CxtBaseClassOf itself stores on its substitution path, so calling it from the layout stores early. A wrapper must use CxtClassOf only (no subst) to be safe; untried.

CxtClassOf-only wrapper (no subst): set_size back as well. Any instantiation from the layout/emit path disturbs it; the real fix is upstream (why the SmallVector chain needs a redo at all, and why IRAttribute keeps a template-id base).

## 2026-12-27 midday (claude-cxx)

746adc4752 (a failing layout resolves concrete template-id bases and retries) gets AttributorAttributes past "cannot lay out class IRAttribute". With one more retry (when a failure memoized while a base could not be laid out, the bases now lay out: reset the memo and lay out again, not landed) AAAlign lays out too, and the unit is back at SmallVector.h:1026 set_size. The candidate there is `SmallVectorBase<std::conditional_t<...>>::set_size`: an instance whose argument is still the alias template-id SmallVectorSizeType<T>, made while sizeof (T) (a std::pair<...>) was not known. It is a class of its own, not the SmallVectorBase<unsigned> the object derives from. A way out would be to map an instance whose arguments now resolve differently to the instance of the resolved arguments wherever a base is followed (CxtBaseClassOf) and in member lookup. Not tried.

Tried (wip/stale-instance-freshen.patch: CxtFreshInstance, used in CxtBaseClassOf and in CxsPrepClass's base loop, plus the AAAlign memo retry): AAAlign lays out, but the set_size candidate is still SmallVectorBase<conditional_t<...>>. The member is reached through some other base walk; not found yet.

## Closed 2027-01-02: no longer reproduces

The three-line repro compiles (rc 0) with master af480d3e8d and with
claude/tlsimport, and so does the whole Attributor.cpp (43 s, 0.9 GB
peak). Fixed on the way by the set_size / CxtFindInstance change
(8810a56167) or an earlier one; not bisected.
