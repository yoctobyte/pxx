---
title: "C++17: a local class's member alias over a decltype stays unresolved when a template reads it (fmt FMT_STRING, xchar-test)"
status: open
area: cxx17-frontend
created: 2026-12-22
---

```cpp
template <typename T> using rcv = std::remove_cv_t<std::remove_reference_t<T>>;
struct base {};
template <typename S, typename = void> struct fsc {};
template <typename S> struct fsc<S, std::enable_if_t<std::is_base_of<base, S>::value>> { using type = typename S::char_type; };
template <typename S> using fsc_t = typename fsc<S>::type;
template <typename S, typename Char = fsc_t<S>> int ff (const S &) { return std::is_same<Char, wchar_t>::value * 10 + (int) sizeof (Char); }
#define MK(s) [] { struct CS : base { using char_type = rcv<decltype (s[0])>; }; return CS (); }()
int main () { std::printf ("%d %d\n", ff (MK (L"{}")), ff (MK ("{}"))); }
// g++ "14 1"; pxx: the emitted C has a mangled name with `?` (a string
// literal in the decltype) and Char stays rcv<decltype (...)>
```

This is fmt's FMT_STRING (format.h FMT_STRING_IMPL). Through
format_string_char_t<S>, xchar.h's exotic-char `format (const S &, T &&...)`
(Char neither char nor wchar_t) was chosen for a wchar_t string, and its
to_string_view had no viable function (xchar-test.cc, compile_time_string,
xchar.h:205).

Two parts: (1) CxtSubstType's ctkDecltype arm leaves a decltype written in
a local class (no template parameters, outside CxiInBody) unresolved when
it is reached through another template's substitution; (2) the Itanium
mangler writes `?` for a string literal operand (`ixcvPKw1?Li0E`); g++
mangles it as the literal's type (L...).

Also `decltype (h ())::member` with h a lambda, as a template argument,
cannot resolve at parse time (the lambda's return type is deduced later):
CpResolvedQualIsType handles only qualifiers that resolve when parsed.

## Tried 2026-12-22 (not it)

A last-resort arm in CxtSubstType0 ctkDecltype (resolve through
CxtResolveHook when the decltype is written outside every template) changed
nothing: the type does not reach that arm. Likely path: format_string_char
<S>::type -> S::char_type -> the local class member alias type
(rcv<decltype ...>, an alias template-id) returned by CxtMemberType as is.
Look there, and at whether the alias of a decltype resolves at all.

## Progress 2026-12-22 (late)

Landed 01f9ec84fb, 59401dce14 and deeee3a32c: a qualified name or a decltype the
parser could not type, in a template argument, is typed in sema
(CxsQualTypeArg, CxsDecltypeTypeArg). The toys cx, cw, cv2, cu, cs
(/data/tmp/nj-red/ac) now match g++. Left: cy.cpp, the function template
default argument `Char = fsc_t<S>`: Char stays `rcv<decltype (s[0])>` and
the mangled name carries `?`. Tried and reverted (no change): a fallback
in CxtSubstType0's ctkDecltype arm (that arm is never reached for it), and
resolving a concrete class's member alias in CxtMemberType through
CxtResolveHook. Next: find where the default argument is substituted
(CxtDedFinish) and what type it really sees.

## Fixed 2026-12-23

5ed7cb0ed5: the default-argument case (cy.cpp) too. CxtMemberType resolves a
member type of a class no template makes (CxtResolveHook); the decltype
only looked dependent because it was untyped. All seven toys match g++.
Not yet rerun: fmt xchar-test itself (regression round).
