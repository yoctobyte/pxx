---
slug: feature-cpp17-sfinae-in-template-argument-deduction
track: C
prio: 10
type: feature
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: SFINAE. Deduction now substitutes the deduced arguments into the function type and drops a candidate whose substitution fails (typename enable_if<false>::type, T::type of a non-class or a class without it, a failing default template argument). Supporting pieces: dependent member types (typename Q::name, Q::template name<...>) resolved after substitution, through bases; alias templates; non-type template arguments written as expressions (is_int<T>::value, !x, N) folded under the context through a CxeEval hook; static members of class template instances evaluated from the pattern's initializer. Row cxx_sfinae equals g++'s overload choice."
status: done
---

# SFINAE in template argument deduction

Owner-requested C++17 frontend, workstream B (templates).

## What changed

- `CxtDeduce` resets `CxtSubstFailed` at the start, then substitutes the deduced arguments into the pattern's function type. A failure there or in a default template argument makes the template not viable, with `CxtWhy` = "substitution failure: ...". Members of a class instantiated along the way are not the immediate context, so `CxtInstantiateClass` restores the flag.
- `CxtSubstType` resolves `ctkDependent` (`typename Q::name`, also with template arguments) once Q is known, through `CxtMemberType`. The member is looked up in the class and its bases (`CxtMemberDecl`; a base still a template-id is instantiated by `CxtClassOf`). A typedef, class, enum, member class template or member alias template gives the type; anything else is a substitution failure.
- Alias templates (`CtDPattern` of the template is a `cdkTypedef`) are replaced by their substituted pattern in `CxtSubstType`, and deduce through it in `CxtDeduceType`.
- Non-type template arguments that are expressions are folded by `CxtFoldArg`: literals directly, the rest through `CxtArgEval`. `cxx_constexpr.inc`'s `CxeInstallHooks` sets that hook to `CxeEval`. The folded argument carries a literal node. `CxtDependent` (CtIsDependent plus unfolded value arguments) decides what `CxtSubstType` and `CxtDeduceType` must visit. So `enable_if<is_int<T>::value, int>` folds under the context, and `Arr<N>` deduces N by name (`CxtSlotNamed`).
- `CxeEval`: a name sema left unresolved is looked up under the template context (`CxeTemplateName`): a non-type parameter by name, or `Q::member` with Q dependent and substituted. A static data member of a class template instance has no initializer of its own; it is evaluated from its pattern's, under the instance's arguments.
- `CxiNode` cloned a name's qualifier as a node; it is a scope (`CxiScope`).
- Row `cxx_template` counted 20 symbols equal to g++'s. The `const T*` fix (b7303e676f) made it 21, but the count had not been updated; it is now.

## Frontend

Sema has to call `CxeInstallHooks` once before compiling (workstream A). Without it, only literal value arguments fold.

## Test

Row `cxx_sfinae` (`test/cpp17/cxx_sfinae.pas`, oracle `cxx_sfinae_oracle.cpp`) has nine overload choices: enable_if on `is_int<T>::value`, `is_ptr<T>::value` (partial specialization) and `!is_int<T>::value`; `T::type` for `int` and for a class; an alias template parameter; a default template argument `class = typename T::type`. The output equals what the g++-built oracle prints. Built with fpc and pxx; the other template rows are unchanged.
