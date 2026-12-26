---
slug: bug-cxx17-predefs-are-neither-strict-nor-gnu-mode
track: C
prio: 30
type: bug
status: backlog
created: 2026-12-26
owner: unassigned
summary: "pxx's C++ predefines have neither __STRICT_ANSI__ (g++ -std=c++17) nor __GLIBCXX_TYPE_INT_N_0 (g++ -std=gnu++17): __int128 falls between libstdc++'s two branches"
---

# The C++ predefines are neither strict nor GNU mode

tools/cxx/gxx15-cxx17-predefs.h took the `__cpp_ / __GXX / __GNUG__ /
__STDCPP` lines of `g++ -std=c++17 -dM -E`. Two mode macros fell outside
that filter:

| macro | g++ -std=c++17 | g++ -std=gnu++17 | pxx |
|---|---|---|---|
| `__STRICT_ANSI__` | 1 | - | - |
| `__GLIBCXX_TYPE_INT_N_0` / `__GLIBCXX_BITSIZE_INT_N_0` | - | __int128 / 128 | - |

libstdc++ chooses on them, e.g. ext/numeric_traits.h:117 (INT_N_0) and
:129 (`__STRICT_ANSI__ && __SIZEOF_INT128__`) define
`__numeric_traits_integer<__int128>`. pxx takes neither branch, so
`__gnu_cxx::__numeric_traits_integer<__int128>::__digits` is -1 (g++ 127,
both modes) and its static_assert warns "invalid specialization"
(numeric_traits.h:66; the last static_assert false alarm in the cpp17
census besides wide_literals, row locale_facets). is_integral<__int128>
and make_unsigned<__int128> follow the same split.

Which to pick is a mode question: the oracle row uses g++ -std=c++17
(strict), llvm builds with -std=c++17 (CMAKE_CXX_EXTENSIONS OFF), cmake
itself with its default gnu++17. A proper fix reads -std=c++NN vs
-std=gnu++NN and predefines __STRICT_ANSI__ or the INT_N macros to match;
the easy one (always strict, like the row's oracle) changes every C++
compile, so it needs a row and the llvm canaries. Found by claude-cxx,
2026-12-26.
