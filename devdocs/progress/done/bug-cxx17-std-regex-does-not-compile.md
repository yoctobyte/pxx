---
title: "C++17: std::regex does not compile: no viable function for __last_char.reset (_BracketState::_Type::_Class)"
status: done
area: cxx17-frontend
created: 2026-12-23
---

    #include <regex>
    int main () { std::regex re ("a+b"); return !std::regex_search ("caab", re); }

g++ compiles and runs it. pxx stops at regex_compiler.tcc:456, in a generic
lambda `[&]` of _M_expression_term: "no viable function for a call to `reset`".
The published compiler does too.

## Fixed 2026-12-23, four causes

1. `S::E::cls` in a member of C<T>, E a scoped enum of its nested struct S, kept
   the pattern's E, no argument for a parameter of the instance's (CxiNode0).
2. A wide literal was emitted as the string of its bytes, at any address.
   glibc's wcslen and wmemchr read aligned words: wcslen (L"[a-z]") was 4, and
   std::wregex refused the pattern. Now a static array of its units
   (CxgStrLitNode).
3. A static data member of an `extern template class` instance was defined here:
   std::collate<char>::id had a number of its own, and use_facet read past the
   locale's table and crashed (CxgGlobalDecl).
4. `extern template class X<A>;` was ignored when the instance existed already,
   as an explicit specialization of a member makes it
   (CxsLateExternInstances).

Rows cpp17/locale_facets, cpp17/wide_literals. The published compiler fails both.
