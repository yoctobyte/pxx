---
slug: feature-cpp17-libstdcxx-15-header-census
track: C
prio: 10
type: feature
status: open
owner: pxx2
created: 2026-12-08
found-by: workstream C of feature-cpp17-a-typed-cpp17-frontend-on-libstdcxx
tags: [cxx, cfront, libstdcxx, census, builtins]
summary: "What the 80 C++17 standard headers of libstdc++ 15 need from the compiler, after preprocessing, with exceptions/RTTI on and off: 34 non-math __builtin_*, ~243 math __builtin_*, 45 type-trait intrinsics, 17 extension keywords, 31 attributes, inline namespaces and extern templates. Exceptions off removes try/catch/typeid but changes no builtin requirement except __builtin_abort. pxx's preprocessor handles all 80 headers; it lacked __has_builtin entirely (added with this census)."
---

# libstdc++ 15 header census for the C++17 frontend

Reproduce: `python3 tools/cxx/cxx_census.py OUT`, then
`python3 tools/cxx/cxx_intrinsics.py OUT` (writes OUT/census2.tsv; the copy
measured 2026-12-08 is tools/cxx/libstdcxx15-census.tsv) and
`python3 tools/cxx/cxx_lang.py "<headers>"`. Each header is
`#include <h>` alone, preprocessed by g++ -std=c++17 (the oracle: these are
the code paths we must match) and by pxx --dump-cpp given g++'s predefined
macros, in two modes: `eh` (default) and `noeh` (-fno-exceptions -fno-rtti,
how gcc builds itself). Only text the line markers attribute to
/usr/include/c++/15 and .../x86_64-linux-gnu/c++/15 counts, so pxx's prelude
and the C library headers (pxx crtl vs glibc) drop out. A name is a compiler
requirement when g++ 15's own `__has_builtin` says yes, or it is an extension
keyword; libstdc++'s many `__is_*` helper templates are dropped.

Columns of the table: kind, feature, headers needing it (eh), headers
needing it (noeh), headers needing it only with exceptions on, header list.
"80" means every header (they all include c++config.h).

## pxx's preprocessor on the headers

All 80 headers preprocess under pxx with no error in both modes. Identifier
counts differ from g++ by 0-10%. The two causes found:

1. **`__has_builtin` was not implemented** (`#ifdef __has_builtin` is false,
   `#if __has_builtin(x)` is 0 for every x, even for builtins pxx's C side
   has). libstdc++ chooses code paths by asking: for example
   `std::__is_constant_evaluated()` becomes `return false;` under pxx instead
   of `__builtin_is_constant_evaluated()`. The C++ frontend must answer
   `__has_builtin` the way it can honour, and C wants it too.
   **Done 2026-12-08 (pxx2):** cpreproc.inc's CPExprHasBuiltin answers 1
   for the 83 builtins measured to compile, link and work in a call
   (343 candidates probed; test/c_has_builtin.c, row c_hasbi26, matches
   gcc). The C++ frontend adds its own names (the traits) as it implements
   them; until then libstdc++ takes its fallbacks.
   **2026-12-09:** in C++ mode it also answers 1 for the 44 type-trait
   builtins the frontend evaluates (CP_HAS_BUILTIN_CXX, list from workstream
   B, each one checked against g++ 15's own answer; row cxx_hasbi_traits26).
   Census before/after: no header regressed; <chrono>, <condition_variable>,
   <ratio> and <shared_mutex> went from SIGSEGV to the ratio:437 parse error.
   __add_pointer/__add_lvalue_reference/__add_rvalue_reference follow when
   the frontend evaluates them.
2. `#pragma GCC diagnostic/visibility push/pop` lines are consumed by
   pxx's preprocessor (g++ -E keeps them). No effect on the code.

## Requirements, most common first (headers out of 80, eh mode)

**Builtins, non-math (34):** __builtin_is_constant_evaluated (80),
__builtin_addressof (52), __builtin_expect (49), __builtin_launder (44),
__builtin_constant_p (43), __builtin_clzg/ctzg/popcountg (41),
__builtin_memcmp (40), __builtin_memmove, __builtin_memset (39),
__builtin_operator_new/delete (38), __builtin_memcpy (31),
__builtin_strlen (30), __builtin_unreachable (29), __builtin_strcmp (26),
__builtin_labs/llabs (25), __builtin_memchr (24), __builtin_alloca,
__builtin_va_start/va_end/va_list, __builtin_vsnprintf (21),
__builtin_clzll (13), __builtin_abort (1; 10 with exceptions off),
__builtin_mul_overflow (5), __builtin_clear_padding (4),
__builtin_clzl (4), __builtin_trap (3), __builtin_add_overflow,
__builtin_ctzl, __builtin_popcountl (2), __builtin_strchr (1).

**Builtins, math (~243):** the C99 <cmath> set in double/float/long double,
used by <cmath> (4 headers) and <complex>/<valarray>/<random>; plus
__builtin_huge_val*/nan*/nans* in f32/f64/f128 variants (13, via <limits>),
and the C complex functions __builtin_c* (1, <complex>). Most map 1:1 onto
libm calls; the nan/huge_val ones must fold to constants (constexpr).

**Type-trait intrinsics (45), all in 56-57 headers via <type_traits>:**
__is_same, __is_function, __add_pointer, __decay, __remove_cv,
__remove_reference, __underlying_type, __has_trivial_destructor,
__has_unique_object_representations, __has_virtual_destructor,
__is_abstract, __is_aggregate, __is_array, __is_assignable, __is_base_of,
__is_class, __is_const, __is_constructible, __is_convertible, __is_empty,
__is_enum, __is_final, __is_invocable, __is_literal_type,
__is_member_function_pointer, __is_member_object_pointer,
__is_member_pointer, __is_nothrow_assignable, __is_nothrow_constructible,
__is_nothrow_invocable, __is_object, __is_pod, __is_pointer,
__is_polymorphic, __is_reference, __is_standard_layout, __is_trivial,
__is_trivially_assignable, __is_trivially_constructible,
__is_trivially_copyable, __is_union, __is_volatile; __integer_pack and
__type_pack_element (48, <utility>'s index sequences and tuple);
__has_trivial_constructor (5). Several have library fallbacks selected by
`_GLIBCXX_USE_BUILTIN_TRAIT` / `__has_builtin`; answering "no" for a trait
the frontend lacks makes the header use its template fallback, so traits
can be brought up one at a time. Those used with NO `_GLIBCXX_USE_BUILTIN_TRAIT(x)` guard anywhere in
<type_traits>, <utility>, <tuple> or bits/*.h (measured by grep, so decided
by the compiler alone): __has_trivial_destructor,
__has_trivial_constructor, __has_unique_object_representations,
__has_virtual_destructor, __underlying_type, __is_abstract,
__is_aggregate, __is_assignable, __is_base_of, __is_class,
__is_constructible, __is_empty, __is_enum, __is_final, __is_literal_type,
__is_nothrow_assignable, __is_nothrow_constructible, __is_pod,
__is_polymorphic, __is_standard_layout, __is_trivial,
__is_trivially_assignable, __is_trivially_constructible,
__is_trivially_copyable, __is_union, __integer_pack (26).

**Extension keywords (17):** __decltype (80), __extension__ (57),
__int128 (49), __null (22), __typeof (21), __alignof__ (14), _Float32,
_Float64, _Float128, __float128 (13), __restrict (10), __alignof (7),
__asm, __complex__, __real__, __imag__, __restrict__ (1).

**Attributes (31):** abi_tag, always_inline, cold, noreturn (80);
visibility (65); deprecated, maybe_unused, aligned (56); nodiscard (54);
the [[__gnu__::...]] namespace (49); externally_visible (44); format (43);
unused (41); [[no_unique_address]] (39, layout-relevant: it changes
sizeof, so it must be honoured, not ignored); pure, nonnull,
returns_nonnull (33-36); noinline (23); const (15); flag_enum (14);
likely/unlikely (11-13); assume (7); may_alias (4); malloc (1).
abi_tag matters for mangling (std::__cxx11 strings carry `B5cxx11`).

**Language:** inline namespace (80, `std::__cxx11`, `std::__8` none in
default builds), extern template (37: basic_string, iostreams,
locale facets; the frontend must NOT instantiate those bodies and must
call the .so's copies).

## Exceptions/RTTI off (gcc's own build) vs on

From g++ -E text of all 80 headers (max per header / headers using it):

| keyword | eh | noeh |
|---|---|---|
| try | 52 / 42 hdrs | 2 / 5 (glibc text, not libstdc++) |
| catch | 91 / 42 | 2 / 1 |
| throw | 170 / 46 | 116 / 46 (throw() specs and `throw` in glibc decls) |
| typeid | 11 / 23 | 0 |
| dynamic_cast | 4 / 22 | 3 / 21 (still used with RTTI off: only typeid goes) |

With exceptions off, libstdc++ routes every error through
`std::__throw_*` -> `__builtin_abort` (abort count 1 -> 10 headers) and
`__try`/`__catch` become `if (true)`/`if (false)`. No builtin, trait or
attribute requirement disappears. So for milestone (5)/(6) (gcc and
libstdc++ built from source, -fno-exceptions -fno-rtti) the frontend needs
all of the above except try/catch/throw lowering and typeid. The
dynamic_cast uses that remain with -fno-rtti are the ones g++ accepts
without RTTI (up-casts and casts to void*), so no type_info is needed.

## Suggested order (what unblocks the most headers soonest)

1. __has_builtin in the preprocessor, answering truthfully (done for C;
   the C++ frontend extends the table with each trait it implements).
2. Keywords: __decltype, __extension__, __int128, __null, __typeof,
   __alignof__ -- cheap, and in 57-80 headers.
3. Attributes: parse and ignore all except aligned, visibility,
   no_unique_address, abi_tag (mangling), noreturn, always_inline.
4. The 26 trait intrinsics without a guard (list above; __integer_pack
   is among them), then the guarded ones as wanted.
5. __builtin_is_constant_evaluated / __builtin_constant_p (constexpr
   evaluator: true only during constant evaluation), __builtin_addressof,
   __builtin_launder, __builtin_operator_new/delete, the bit builtins.
6. The math builtins (mostly libm calls; nan/huge_val as constants).

## Feature-test macros (added 2026-12-08, asked by the trunk)

libstdc++ chooses its C++17 branches by `__cpp_*` feature-test macros
(`__cpp_inline_variables`, `__cpp_if_constexpr`, `__cpp_deduction_guides`,
`__cpp_noexcept_function_type`, `__cpp_aligned_new`, ...). Without them
the headers take their pre-C++17 paths. g++ 15's complete -std=c++17 set
(51 __cpp_ macros, plus __GNUG__, __GXX_* and __STDCPP_*) is
tools/cxx/gxx15-cxx17-predefs.h,
ready to predefine. -fno-exceptions -fno-rtti drops exactly three:
__cpp_exceptions, __cpp_rtti and __GXX_RTTI. Predefine a macro only once
the frontend implements the feature it advertises, as with __has_builtin:
a false claim selects code the frontend then cannot compile.

## First parse error per header (added 2026-12-08, asked by the trunk)

tools/cxx/cxx_first_error.py runs the trunk's C++ command line
(`--cxx17-ast -nostdinc`, gcc's and glibc's include path, see its ARGS) on
`#include <H>` for each of the 80 headers and writes
tools/cxx/cxx17-first-error.tsv. Snapshot at master 4571880784 (parser
round 2): 55 parse whole, 21 error, 4 crash (SIGSEGV: <chrono>,
<condition_variable>, <ratio>, <shared_mutex>). Grouped by first error --
fix in this order:

| headers | where | error | which |
|---|---|---|---|
| 7 | bits/basic_ios.tcc:46 | expected `)` (at `__state`) | ios iostream istream ostream sstream fstream iomanip |
| 5 | ratio:437 | expected a base class (at `__ratio_less_impl_1`) | filesystem future memory_resource mutex thread |
| 2 | bitset:1356 | expected an expression (at `)`) | bitset regex |
| 2 | gcc include/stdarg.h:40 | expected `;` (at `__gnuc_va_list`) | codecvt locale |
| 1 | charconv:128 | expected an expression (at `,`) | charconv |
| 1 | bits/locale_facets.tcc:1340 | expected `;` (at `<`) | complex |
| 1 | pstl/utils.h:29 | expected a declarator (at `)`) | execution |
| 1 | bits/stl_list.h:2620 | expected `)` (at `<`) | list |
| 1 | bits/random.tcc:839 | expected `>` (at `;`) | random |

Rerun after trunk changes; the table is a snapshot. (The first run, at
77bbaf49c2 with crtl's headers, had 13 whole; with glibc's, 25.)
