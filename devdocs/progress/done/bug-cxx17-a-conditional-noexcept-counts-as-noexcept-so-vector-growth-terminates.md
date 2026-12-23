---
title: "C++17: a conditional noexcept (expr) counts as noexcept, so vector growth of a type with a throwing copy terminates"
status: done
area: cxx17-frontend
created: 2026-12-23
found-by: nlohmann json unit-ordered_map, "the container is unchanged if growing it throws"
---

## Symptom

    struct K { explicit K (int) noexcept; K (const K &);   // may throw, no move
               K &operator= (const K &) = delete; };
    std::vector<K> v; v.reserve (2); v.push_back (K (0)); v.push_back (K (1));
    v.push_back (K (9));   // the copy of an existing element throws

g++: the exception reaches the caller and v is unchanged. pxx:
`terminate called after throwing an instance of 'std::runtime_error'`.
Repro: /data/tmp/fmt-try/om3.cpp (K, pair<K, V>, pair<const K, V>).

## Cause

The parser skips the expression of `noexcept (expr)` (CpParseFuncTail:
CpSkipGroup), sets ctfNoexceptExpr, and CxsFnNoexcept counts that flag as
noexcept. Only `noexcept (N)` with N a value template parameter keeps a
node (CpLastNxNode), which substitution folds (CxtSubstType0's ctkFunc
case, through CxtArrayBound).

So `noexcept (call)` of any function template with a dependent condition
is 1 (/data/tmp/fmt-try/nx.cpp: g++ `0 1 | 0 1 | 0 1 | 0 1 | 0`, pxx all
1 except a plain `noexcept (false)`). libstdc++'s
`allocator_traits<allocator<T>>::construct` is
`noexcept (is_nothrow_constructible<_Up, _Args...>::value)`, so
`noexcept (std::__relocate_a (...))` is 1 and vector's `_S_use_relocate ()`
holds for K. Growth then relocates inside `_S_relocate`, which is
noexcept (a guard frame, pxx_cxx_noexcept_enter): K's throwing copy
terminates.

The same flaw affects every `noexcept (noexcept (...))`/trait spec in
libstdc++ (pair, tuple, swap, optional, variant ...) wherever a program
branches on it: move_if_noexcept, is_nothrow_* of such calls, and
`if constexpr` choices like this one. Only programs whose exception
actually crosses such a choice see a difference.

## Tried (2026-12-23, reverted)

1. Parse the condition into a node when inside a template (CpTDepth > 0):
   `CpNext; CpLastNxNode := CpParseAssignExpr; expect ')'`, and save and
   restore CxtSubstFailed/CxtWhy around the fold (a noexcept-specifier is
   no immediate context of deduction, [temp.deduct]/8).
   - Fails in class scope: the noexcept-specifier is a complete-class
     context. alloc_traits.h:457 `noexcept(_S_nothrow_destroy<_Tp>())`
     names a member template declared later, `<` parsed as less-than,
     and CpError is fatal (no tentative parse).
   - Even where it parsed, the folded trait value was 0 for a nothrow type
     too (`noexcept (f1 (n))` 0 where g++ says 1): the fold of
     `std::is_nothrow_copy_constructible<T>::value` through CxtArrayBound
     does not give the instance's value. Not diagnosed.

## What a fix needs

- Defer the parse of a member's noexcept condition to the end of the
  class (as member bodies are: CpDefer*, CpParseFuncBody loop at the end
  of CpParseClassBody), in the function's prototype scope, then give the
  declaration a function type with the node (CtTyFuncNx).
- Fold per instance with the class complete: find why the trait folds to
  0 (CxtFoldArg of a static data member of a class template instance).
- Leave an unfolded condition as today (noexcept) to stay safe; never let
  it become a substitution failure.

## Fixed 2026-12-23

- The condition's tokens, parameter scope and template depth are kept on the
  declaration (CtDNxTok ...). It is parsed when first asked for
  (CpNoexceptCond), so with every class complete, cloned for the instance
  (CxtNoexceptCond0) and evaluated once (CxsNxHolds). One that cannot be
  evaluated still counts as noexcept.
- The trait that folded to 0: CxrChosenOk tested cdfNoexcept, which only a test
  harness sets. So is_nothrow_copy_constructible and all its relatives were
  false for every member a program declares. It asks the function's type now.
- `noexcept (e)` in a template argument was analysed on the template's own
  node, and the first instance's answer stayed for all; now on a copy with the
  arguments in (CxiOperandIsolated).
- An implicit copy or move can throw when a member's can; a call through a
  pointer to a noexcept function cannot; std::pair's private base no longer
  makes its copy a throwing one.

Row cpp17/noexcept_conditions. The published compiler fails it.

Not done: a function whose condition holds has no terminate guard (an exception
leaving it reaches the caller), and `noexcept (false)` on a destructor is not
looked at in a noexcept operand.
