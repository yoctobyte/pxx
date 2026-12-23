# bug: `json::Value = nullptr` is ambiguous; a skipped `||` operand in a defaulted template parameter is not substituted

Two gaps met while bringing up llvm's lib/Support/JSON.cpp.

## 1. llvm::json::Value assigned nullptr (JSON.cpp:424, next blocker)

    #include "llvm/Support/JSON.h"
    void f (llvm::json::Value &Out) { Out = nullptr; }

g++ accepts it: `Value (std::nullptr_t)` is an exact match, and
`Value (const char *)` needs a pointer conversion. pxx reports `ambiguous
for operator=`, on master too. Value also has constrained constructor
templates (bool, the integer kinds, floating point, `const T &` through
toJSON). Most likely one of them stays viable when SFINAE should remove
it, or one ranks as well as the nullptr_t constructor. Reduce with
llvmc-raw.sh on the two lines above.

## 2. `||` in a defaulted template parameter with an explicit argument

    template <typename C, std::enable_if_t<std::is_void<void>::value ||
              std::is_convertible<decltype (std::declval<C> () (std::declval<OS &> ())), void>::value> * = nullptr>
    int t2 (int) { return 1; }
    template <typename C> int t2 (...) { return 0; }
    // t2<const char (&)[2]> (0): g++ 0, pxx 1

The function-parameter form (`template <class C> f (C &&,
enable_if_t<... || ...> * = nullptr)`) is fixed. It substitutes the
skipped operand under the template's arguments (CxeSkippedSubstOk in
cxx_constexpr.inc). When the template argument is given explicitly and
the condition is in a defaulted template parameter, a debug run showed
CxtCtxN = 0 and CxeCtxArgsKnown false during that evaluation. The
skipped operand is then not checked, and the template stays viable.

## Findings for part 2 (claude-dupwt, 2026-12-22, not fixed, edits reverted)

- In CxtDedFinish0's value-parameter arm the type `enable_if_t<A || B> *`
  is substituted only `if CxtDependent(pl)`. With no context pushed, the
  arm `not ((CxtCtxN = 0) and CxtLiteralNode(CtANode[CxtFoldArg(a)]))` in
  CxtDependent folds `true || B` and calls it not dependent, so nothing is
  substituted. Judged under CxtPushCtx(params, Result), or substituting
  any template-id under a pointer, the || is then evaluated with
  CxtCtxN = 1 and CxeCtxArgsKnown true, and CxeSkippedSubstOk fails.
- But a failed CxeSkippedSubstOk is no proof: it says "an unresolved name:
  value" for C = const char (&)[2] (ill-formed) and for C = Fn with
  `void operator() (OS &)` (well-formed, g++ 1) alike. Turning it into a
  failure (CxtSizeofIllFormed) made t2<Fn> 0 (a regression).
- Neither CxeEval of the operand nor CxtSubstType (CtTyDecltype (operand))
  under the context set CxtSubstFailed for the ill-formed case. The
  missing piece: a substitution of `is_convertible<decltype (declval<C> ()
  (declval<OS &> ())), void>::value` that fails when the call is
  ill-formed. Probably the decltype of a call on an array reference is not
  diagnosed as a substitution failure in CxtSubstType's decltype arm.
- Test file (expected from g++, "0 1 1 0 0 0"): t2<const char (&)[2]> (0),
  t2<Fn> (0), t3<int>, t3<long>, t4 ("a") (function-parameter form, right
  today), t5 ("a") (deduced form, with `t5 (C &&, ...)` as fallback).

## Part 1 is fixed (checked 2026-12-22, claude-dupwt)

`#include "llvm/Support/JSON.h"` + `void f (llvm::json::Value &Out) { Out =
nullptr; }` compiles with no error on master 2482a4c1e4 (published
latest). Only part 2 is open.

## Part 2 fixed 2026-12-23 (claude-pxx)

Three pieces (cxx_template.inc): CxtDependent no longer calls a value
argument with a || or && not dependent when its folded value hides a
dependent qualifier type (CxtNodeHasLogical, CxtNodeQualTypes);
CxtSubstArgs substitutes every dependent qualifier type of such an
expression under the context, a failure being SFINAE; and CxtDedFinish0
substitutes a value parameter's type with the enclosing bindings and
CxtDefaultArgs, as it does a type parameter's default, so the decltype in
it types. Without the last one the decltype stayed untyped for the
well-formed Fn too. Test cpp17/a_skipped_or_operand_in_a_defaulted_value_parameter_is_still_substituted: g++ "0 1 0 1".
