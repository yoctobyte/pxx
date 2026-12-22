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
