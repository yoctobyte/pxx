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
