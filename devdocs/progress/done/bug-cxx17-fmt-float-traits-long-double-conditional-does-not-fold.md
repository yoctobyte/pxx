---
title: "C++17: fmt's float_traits<long double>::sig_type, conditional<num_bits <= 64> does not fold"
status: done
area: cxx17-frontend
created: 2026-12-23
---

fmt (seven: testing/corpora/fmt, header-only) stops every program, even
`fmt::format ("{}", 1)`:

    include/fmt/format.h:633: C++: the value of argument 1 of template
    `conditional` is not a constant pxx can evaluate: an unresolved name:
    value (at `<=`)

Flags: the C++17 row's (--cxx17 -nostdinc ... -include
tools/cxx/gxx15-cxx17-predefs.h), plus -DFMT_HEADER_ONLY=1 -Iinclude.
Programs: /data/tmp/fmt-try/fa.cpp (one line), f1.cpp (a dozen format
specs; g++ output in f1.g).

## What is known (debug build, PXXDBG prints in CxtInstantiateClass0 and CxeName)

- float_traits (format.h:606, namespace fmt::v12::zmij::detail) is
  instantiated only for float, double and long double.
- Right after float_traits<long double>, two std::conditional instances are
  made with an UNFOLDED first argument (instance keys
  `class:2:n135455,1:13,1:17` and `class:2:n135452,1:11,1:13`): the
  nested `conditional<num_bits <= 32, uint32_t, conditional<num_bits <= 64,
  uint64_t, uint128_t>::type>` of sig_type (format.h:631).
- CxsCheckUnfolded reports them at the end. The failing name is the
  `value` of `is_float128<...>` (format.h:609, `is_float128<Float>::value`),
  where is_float128 is an alias template (format.h:358, `std::is_same<T,
  float128>`) brought into zmij::detail by `using
  fmt::detail::is_float128;` (format.h:604). The qualifier's type stays
  the alias `fmt::v12::detail::is_float128<...>`, not expanded.

## Not reproduced in isolation

Each passes with pxx and matches g++ (sources in /data/tmp/fmt-try):
r4 (the exact preprocessed float_traits with its helpers), r7 (long
double), r9 (fmt's namespaces with inline v12 and the using-declaration),
r10 (a concrete float_traits<double> inside a function template body),
r11 (float128 = __float128), r12 (all of these together). So it depends
on more of fmt: what instantiates float_traits<long double> (probably
a function template body: format.h:1111, 1231, 1336, 2968, 4414) and
in what state.

## Also found

- tools/cxx/gxx15-cxx17-predefs.h has no `__STRICT_ANSI__`, which g++
  -std=c++17 defines. So fmt (format.h:172) takes FMT_USE_FLOAT128 = 1
  under pxx and 0 under g++: pxx compiles fmt's __float128 path, g++ does
  not. Lockstep says add it (and check what else keys on it in
  libstdc++: <bits/c++config.h> _GLIBCXX_USE_FLOAT128, numeric_limits
  of __int128).

With -D__STRICT_ANSI__=1 (FMT_USE_FLOAT128 0, as g++) the same error, so
the __float128 path is not the trigger.

Next step: delta-reduce fa.cpp over a copy of include/ (one header at a
time), or print, in the debug build, the instantiation stack when
float_traits<long double> is made.

## Fixed 2026-12-23

Cause: fmt::detail has a function template num_bits<T>() and float_traits a
static member num_bits. Sema bound the unqualified `num_bits` of
float_traits's `conditional<num_bits <= 32, ...>` to the namespace
template (CtNDecl, kind cdkTemplate), so CxeName never asked the class
context. Reduced: /data/tmp/fmt-try/r15.cpp (the function needs only to
exist). CxeName now takes the class context's member variable or
enumerator of that name over a function or template binding. fmt's
f1.cpp (a dozen format specs) matches g++. The __STRICT_ANSI__ question
is with the owner.
