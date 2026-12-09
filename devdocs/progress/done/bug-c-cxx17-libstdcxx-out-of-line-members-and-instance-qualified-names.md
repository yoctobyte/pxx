---
title: "--cxx17: out-of-line members of class templates were second overloads; O<char>::f found the pattern's member; [over.over]"
status: done
owner: claude-dupwt
track: C
area: c
---

## Problem (found 2026-12-09, claude-dupwt, on the way to iostream hello)

`std::cout.put('A')` and every `std::cout << x` reported "ambiguous", and
`std::cout` was not even a class. Six causes, all on the iostream path:

1. **`extern ostream cout;` kept an uninstantiated type.** A global with no
   initializer is never analysed, and CxsName used its declared type (a
   typedef of `basic_ostream<char>`) as it was.
2. **Out-of-line members of a class template were second declarations.**
   The redeclaration matcher compared interned types, but the in-class
   `__ostream_type& put(char_type);` and the out-of-line
   `basic_ostream<_CharT,_Traits>& basic_ostream<_CharT,_Traits>::put(char_type)`
   spell their types differently. The injected name is `O<-1>`, a typedef
   gives `O<own params>`, and the definition uses its own parameter decls.
   Each member therefore existed twice, and every call was ambiguous.
3. **`extern template class basic_ostream<char>;`** declared an empty
   explicit specialization, which hid every member of the instance.
4. **`O<char>::count(o)` and `nt<int>::d`** were looked up in the primary
   template's scope, where the parser leaves a qualifier that has concrete
   arguments. That gave the pattern's member, with dependent parameter types
   ("no viable function") or an undefined pattern symbol (`_ZN2nt1dE`).
5. **[over.over]: an overload set used as a function pointer** (`pick(half)`,
   `cout << endl`) had no conversion. A set of several non-templates also
   carried its first member's type, so ranking never saw it as a set.

## Fix

1. CxsName resolves a variable's type (CxsResolveT) when the variable is
   first named.
2. CpSameRedeclType compares a redeclaration's type structurally:
   - an injected `O` (a -1 list) matches any argument list of O;
   - argument lists compare element by element;
   - template parameters compare by depth and index.
3. A class explicit instantiation is skipped, like the function form
   (bug-c-cxx17-function-explicit-instantiations-became-plain-overloads).
4. A name qualified by a specialization records it (CtNType2, which
   instantiation already substitutes). CxsName looks the name up in the
   resolved instance.
5. CxsAddrOfOverload:
   - picks a non-template whose type is the target function type, else the
     one template that CxtDeduceFromType (workstream B) deduces to it;
   - is installed as CxoAddrOfHook for overload ranking;
   - is used by CxsConvert to rewrite the name.
   An overload set has no CtNType unless it has one member.

## Test

test/cpp17/out_of_line_members.cpp is in the `--cxx17` row and equals g++.
It fails on master ("`O` has no member `put`"). It covers out-of-line
members returning `O<X>&` and a typedef, a static member through
`O<char>::count`, `extern template struct O<char>;`, and `pick(half)`
over two overloads. parse_cases.expected loses the duplicate
`hsh::operator()` declaration, which is the fix showing.

## Still open (iostream hello)

`std::cout << 5` is still ambiguous, and `put`'s body stops at
`sentry __cerb(*this);`: `basic_ostream<_CharT,_Traits>::sentry` is a nested
class defined out of line.
