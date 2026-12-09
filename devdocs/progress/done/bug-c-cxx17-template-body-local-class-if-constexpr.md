---
title: "C++17: local classes in instantiated bodies, if constexpr's dead branch, constexpr calls into uninstantiated members"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: template bodies (vector's _Guard_elts, basic_string's _Guard)

Found on the libstdc++ e2e census (the vector and string chains).

- **A class declared inside a template's body** kept the pattern's types
  when the body was instantiated (`no viable function for a call to G`).
  `CxtSubstType0` now maps a class or enum declared inside the body being
  instantiated to its clone (`CxiLocalClass`). `CxiInBody` is raised
  before the parameter scope is cloned, so parameters of the local type
  map too.
- **`if constexpr`**: sema analysed the branch not taken, which may be
  ill-formed for these arguments. Once the condition folds, that branch
  is dropped.
- **A constexpr call to a member not instantiated yet**, such as
  `Sz<T>::get()` in a constant expression: `CxeCall` instantiates it
  before folding.
- **`std::string` crashed the compiler**, a heap corruption found with
  `{$R+}` on the C++ units:
  - `CxoResolve` was not reentrant. Deducing a candidate can instantiate
    a body whose analysis resolves another call, and that resized the
    shared candidate table. It now saves and restores the table around
    each resolution.
  - `CxbPatternOf` stopped one template short for a member template of a
    class template instance, so the mangler took a template's (absent)
    type. It now follows templates to the function.
  - A dead, always-false term in `CxgIsLocalLinkage` read
    `CtDTok[CtDBody[d]]` out of bounds; it was removed.

Test: `test/cpp17/template_body_local_class_and_if_constexpr.cpp` in
the `--cxx17` row. The e2e `string` case now gets through the frontend.
