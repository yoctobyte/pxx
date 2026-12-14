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
