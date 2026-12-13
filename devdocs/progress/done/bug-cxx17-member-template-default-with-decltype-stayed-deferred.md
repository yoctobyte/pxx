---
title: "C++17: a member template's decltype default stayed deferred, so its enable_if never failed"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. CxtDedFinish0 substitutes a type-parameter default under the deduced arguments (CxtDefaultArgs) only for namespace-scope templates. A member template's default stayed deferred, because some name the enclosing class's members (__is_invocable_impl's decltype(_S_conv<_Tp>(_S_get()))). A decltype in it then never resolved and SFINAE never removed the candidate: llvm ArrayRef's converting constructor `template <typename C, typename = enable_if_t<conjunction_v<is_convertible<decltype(std::declval<const C &>().data()) *, const T *const *>, ...>>>` accepted a SmallVector<StringRef> for ArrayRef<const char *> too, and Program.cpp's commandLineFitsWithinSystemLimits call was ambiguous. A member template's default is now substituted like a namespace-scope one when no decltype in it names an enclosing class member (CxtMemberDefaultIsOwn; an unqualified name in a value argument keeps it deferred). Still open: a decltype only in the qualifier of a value argument (`enable_if_t<std::is_same<decltype(...), int>::value>` in a member template) is not walked and stays deferred. Test test/cpp17/member_template_default_with_decltype_is_substituted.cpp."
---
