# C++: a class template's default argument from a SFINAE trait, named inside a function template

llvm lib/IR/PassManager.cpp (explicit `template class PassManager<Module>;`,
or any `AM.getResult<PassInstrumentationAnalysis> (M)`) stops with
"PassManagerInternal.h:176: `check` was not declared".

`AnalysisResultModel<IRUnitT, PassT, ResultT, InvalidatorT, bool
HasInvalidateHandler = ResultHasInvalidateMethod<IRUnitT, ResultT>::Value>`
is named in `AnalysisManager::getResult<PassT>` (an alias inside a member
template). The trait's enum `Value = sizeof (check<ResultT> (rank<2> ()))
== ...` then fails to find its own static member templates `check`.

Repro (g++ prints `1 1 0 1`): the trait as llvm has it, plus

    template <typename IRUnitT, typename ResultT, bool Has = HasInv<IRUnitT, ResultT>::Value>
    struct Model { int has() { return Has; } };
    template <typename R> int viaf() { Model<IR, R> m; return m.has(); }
    int main() { std::printf("%d ", viaf<A>()); ... }

The full file is in the session's scratchpad trie/ck8.cpp; copy below.
What works: `Model<IR, A>` outside a template; `HasInv<IR, typename
PassT::Result>::Value` in a member or function template; a function
template's own `bool H = HasInv<IR, R>::Value` default. Only a CLASS
template's default, named with a dependent argument inside a function
template, fails.

Tried: folding the value default in CxtCompleteArgs as a probe when the
arguments are dependent. No change, so the failing evaluation is somewhere
else (perhaps the instance of HasInv made for the dependent Model<IR, R>
of the pattern, its enum evaluated with `check` looked up from the
function's scope).

Earlier (1549fffa8b): the same trait chose wrongly because an ambiguous
member through two bases was not a substitution failure; that part is
fixed (test a_member_found_in_two_bases_is_ambiguous_in_a_substitution).

    #include <cstdio>
    #include <type_traits>
    #include <utility>
    template <int N> struct rank : rank<N - 1> {};
    template <> struct rank<0> {};
    struct PA {}; struct IR {}; struct Inv {};
    template <typename IRUnitT, typename ResultT> class HasInv {
      using EnabledType = char;
      struct DisabledType { char a, b; };
      template <typename T> struct Nonce { using Type = EnabledType; };
      template <typename T>
      static typename Nonce<decltype(std::declval<T>().invalidate(
          std::declval<IRUnitT &>(), std::declval<PA>()))>::Type check(rank<2>);
      template <typename T, typename U> static DisabledType NonceFunction(T U::*);
      struct CheckerBase { int invalidate; };
      template <typename T> struct Checker : CheckerBase, std::remove_cv_t<T> {};
      template <typename T>
      static decltype(NonceFunction(&Checker<T>::invalidate)) check(rank<1>);
      template <typename T>
      static EnabledType check(rank<0>);
    public:
      enum { Value = sizeof(check<ResultT>(rank<2>())) == sizeof(EnabledType) };
    };
    struct A { bool invalidate(IR &, const PA &) { return true; } };
    struct B { int x; };
    struct C { bool invalidate(IR &, const PA &, Inv &) { return true; } };
    template <typename IRUnitT, typename ResultT, bool Has = HasInv<IRUnitT, ResultT>::Value>
    struct Model { int has() { return Has; } };
    template <typename R> int viaf() { Model<IR, R> m; return m.has(); }
    int main() { std::printf("%d ", viaf<A>()); std::printf("%d %d %d\n", (int)HasInv<IR, A>::Value, (int)HasInv<IR, B>::Value, (int)HasInv<IR, C>::Value); }
