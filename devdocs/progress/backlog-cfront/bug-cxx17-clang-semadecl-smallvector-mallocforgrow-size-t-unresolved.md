# clang SemaDecl.cpp: SmallVectorBase<Size_T>::mallocForGrow not viable, Size_T left a conditional_t

Found 2026-12-28 by the clang census (census5g), still there at 853068e1cf.

    no viable function for mallocForGrow
    arguments (object llvm::SmallVectorTemplateBase<std::pair<clang::IdentifierInfo*, llvm::SetVector<...>>, 0>;
               void*, unsigned long, unsigned long, unsigned long)
    candidate void* llvm::SmallVectorBase<Size_T>::mallocForGrow(void*, size_t, size_t, size_t&)
              [with Size_T = std::conditional_t<...>]
    in T* SmallVectorTemplateBase<T, false>::mallocForGrow(size_t, size_t&)
    used by SmallVectorTemplateBase<T, false>::grow(size_t)

The element is MapVector's vector of Sema::WeakUndeclaredIdentifiers
(`MapVector<IdentifierInfo *, SetVector<WeakInfo, SmallVector<WeakInfo, 1>,
SmallDenseSet<WeakInfo, 2, WeakInfo::DenseMapInfoByAliasOnly>>>`). The base
SmallVectorBase<SmallVectorSizeType<T>> keeps Size_T an unresolved
`conditional_t<sizeof(T) < 4 && sizeof(void *) >= 8, uint64_t, uint32_t>`,
so the last parameter, `size_t &NewCapacity`, does not take the lvalue.

## Did NOT reproduce

- the real llvm MapVector/SetVector + clang/Sema/Weak.h, m[a].insert(WeakInfo())
- the real clang/Sema/Sema.h, `S.WeakUndeclaredIdentifiers[Name].insert(W)`
  (as ActOnPragmaWeakID)

Both compile with the unit's flags (u1.py SRC=). So the instance is first
made somewhere earlier in SemaDecl.cpp, likely while sizeof(pair<...>) could
not yet be evaluated (SetVector or WeakInfo incomplete), and the folded
base is never redone. Next: DUMPC/trace which use first instantiates
SmallVectorTemplateBase<pair<IdentifierInfo*, SetVector<WeakInfo...>>>.
