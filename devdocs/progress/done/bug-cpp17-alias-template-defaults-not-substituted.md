---
slug: bug-cpp17-alias-template-defaults-not-substituted
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: an alias template specialization with fewer arguments than parameters was substituted without its defaults, so SFINAE in a defaulted alias parameter never fired. libstdc++ 15's rvalue-stream operator<< (return type __rvalue_stream_insertion_t, whose defaults carry _Require<...>) then tied with the member operator<<(int) on `std::cout << 5` (frank-user). CxtSubstType's alias branch now completes the arguments left to right, and a failing default (CxtCompleteArgs stops at the first) is a substitution failure. Row cxx_sfinae covers it."
status: done
---

# Alias template defaults were not substituted

libstdc++ 15 `<ostream>`:

    template<typename _Os, typename _Tp,
             typename = _Require<__not_<is_lvalue_reference<_Os>>, __derived_from_ios_base<_Os>>,
             typename = decltype(std::declval<_Os&>() << std::declval<const _Tp&>())>
      using __rvalue_stream_insertion_t = _Os&&;
    template<typename _Ostream, typename _Tp>
      __rvalue_stream_insertion_t<_Ostream, _Tp> operator<<(_Ostream&& __os, const _Tp& __x);

For an lvalue `std::cout`, the first default fails, so the template must drop out. The alias branch of `CxtSubstType` substituted only the written arguments. The return type became `basic_ostream&`, and `std::cout << 5` tied with the member `operator<<(int)`.

## Fix

- `CxtSubstType`, alias branch: when fewer arguments than parameters are given, `CxtCompleteArgs` fills the defaults under the alias's enclosing context. If that sets `CxtSubstFailed`, the substitution stops there and the flag stays set for the deduction around it.
- `CxtCompleteArgs` stops at the first default whose substitution fails. The later defaults, such as the `decltype(... << ...)` one that would recurse into overload resolution, are not tried.

## Test

Row `cxx_sfinae`: `template <class U, class = typename U::type> using rq = int;`, with `template <class T> rq<T> q(T)` against `template <class T> enable_if_t<is_int<T>::value, int> q(T)`. g++ prints `q(1) 2` and `q(HT()) 1`. The previous code calls `q(1)` ambiguous.
