# C++17: SmallVector set_size has no viable function (Size_T an unfolded conditional_t), AttributorAttributes.cpp

Found 2027-01-01 after the AAMemoryLocation layout fix (base template-id
resolved at layout). llvm/lib/Transforms/IPO/AttributorAttributes.cpp:

    SmallVector.h:1026: no viable function for a call to `set_size`
    arguments (object llvm::SmallVectorImpl<std::pair<...>>; long unsigned int)
    candidate void llvm::SmallVectorBase<Size_T>::set_size(long unsigned int)
      [with Size_T = std::conditional_t<...>]
    in SmallVectorImpl<T>::operator=(const SmallVectorImpl&) [T = std::pair<...>]
    used by SmallVector<T, 8>::operator=, used by
      AAPotentialValuesImpl::giveUpOnIntraprocedural(Attributor&)

The base SmallVectorBase<SmallVectorSizeType<T>> kept Size_T as an
unfolded conditional_t (sizeof(T) not folded when the base was made), so
the member's object type and the candidate's class differ. Compare the
comment in cxx_abi_bridge.inc on AlignedCharArrayUnion / SmallVectorSizeType
staying unfolded. T here is a pair<ValueAndContext, AA::ValueScope>-like
pair (the Attributor SmallVectorTemplateCommon<pair<...>> case named in
CxbClass0's base-mend comment).

Repro: not reduced yet. u1.py BIN llvm/lib/Transforms/IPO/AttributorAttributes.cpp
(PXX_HOME = a tree with lib/crtl). Reduce with blockred.py, g++-gated.

## 2027-01-02: reduced to 33 lines with only SetVector.h; where it goes wrong

The block reducer took Attributor.h from 13,760 lines to about 90 lines of
code (plus 44 includes). Rewritten by hand, the repro needs only
llvm/ADT/SetVector.h. It is /data/tmp/pxx-sdred/setsize/g.cpp; t.sh there
runs it with the llvm flags, and g++ accepts it:

    struct ValueAndContext : std::pair<Value *, const Instruction *> {...};
    template <class S, class B, class... Ts> struct StateWrapper : B, S {};
    template <class M> struct PotentialValuesState : AbstractState {
      SmallSetVector<M, 8> Set; };
    using PotentialLLVMValuesState =
      PotentialValuesState<std::pair<AA::ValueAndContext, AA::ValueScope>>;
    struct AAPotentialValues
      : StateWrapper<PotentialLLVMValuesState, AbstractAttribute> {
      using Base = StateWrapper<PotentialLLVMValuesState, AbstractAttribute>;
    };
    void f(PotentialLLVMValuesState &a, const PotentialLLVMValuesState &b)
    { a = b; }   // pxx: no viable function for a call to `set_size`

What decides it:
- Without the member alias it compiles (c.cpp). It also compiles with the
  same alias at namespace scope (i2.cpp), and with
  PotentialLLVMValuesState as a DIRECT base and the alias in the body
  (i5.cpp). Any mention of the state type in the body of a class that
  derives from it THROUGH StateWrapper fails: an alias, a pointer member,
  `using B = PotentialLLVMValuesState`, `::llvm::StateWrapper<...>`.
- Not the enum, not LLVM_ABI, not the forward declarations.
- With the alias, sizeof(std::pair<AA::ValueAndContext, AA::ValueScope>)
  fails 7 times inside a SFINAE probe (CxtProbe=1, ctx depth 9-12),
  "the size of an incomplete or unsized type". At that moment the classes
  being instantiated (CxtCloningCls, outermost first) are: pair, pair,
  PotentialValuesState, [SmallVectorTemplateCommon]. So while pxx fills in
  std::pair's members it instantiates PotentialValuesState, which no member
  of std::pair can name. Most likely a lookup made while cloning pair's
  members falls back to the REQUESTING context (the open class
  AAPotentialValues, and through its bases PotentialValuesState) instead of
  pair's own scope chain. The pair, still incomplete inside that cycle, has
  no size, and SmallVectorSizeType<pair> (a conditional_t on sizeof)
  stays unfolded in SmallVectorTemplateCommon's base, where set_size lives.
- Tried: not memoizing a CxbClass layout failure inside a probe
  (CxtProbe > 0 next to CxbSawCloning). No change, so the kept state is
  the class instance's base, not the layout memo.

Next: find the scope that lookup falls back to while cloning pair's
members (CxtCtxScope / CxiBaseScope / the current class stack) with the
class open. The fix is probably to clone an instance's members with the
requesting context's class scopes hidden.
- Not a clash of the two `Base` names (ValueAndContext's and
  AAPotentialValues'): with ValueAndContext's renamed to VBase it fails
  the same (j1). The pointer-member variant has no `Base` at all and fails.

## 2027-01-02: FIXED

A stack dump at the moment PotentialValuesState was instantiated inside
std::pair's members showed the path: CxsNodeDependent -> CpLookup (from
the open class AAPotentialValues) -> CpLookupBases -> CxtFoundSpecScope ->
CxtFindInstance -> CxtArgsKeyS -> CxtTypeKeyS, whose ctkSpecial arm
instantiated StateWrapper's argument PotentialValuesState<...> only to key
it. CxtFindInstance is documented as "never instantiates"; now the keying
inside it doesn't either. A template-id argument with no instance yet is a
miss, and the find returns -1. That is sound because an instance keyed
with that argument made the argument's instance when it was keyed. It
counts as a miss only when the argument's template has a definition, so a
template whose instantiation fails keeps its old key.

AttributorAttributes.cpp compiles (rc 0), and so does the 33-line repro.
Test: test/cpp17/a_class_naming_its_wrapped_state_in_its_body_keeps_the_
vectors_size_type.cpp (std only; the old compiler fails it, and without the
member alias it passes). cxh 17/0, the four llvm canaries rc 0.

The ModuleMap ticket (bug-cxx17-clang-modulemap-variant-storage-bool-never-
folds) may share this family (early instantiation while keying). Check it
again with this fix.
