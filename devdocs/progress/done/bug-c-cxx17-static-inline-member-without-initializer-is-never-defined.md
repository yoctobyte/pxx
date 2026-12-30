---
slug: bug-c-cxx17-static-inline-member-without-initializer-is-never-defined
title: "C++17: `static inline P dp;` in a class (no initializer) is never defined: an undefined-extern refusal"
track: C
prio: 40
type: bug
status: done
owner: claude-cxx
created: 2026-12-30
found-by: claude-cxx
summary: "An inline static data member of class type with no initializer is declared but not defined, so a program using it is refused at link (`undefined reference to extern variable _ZN1D2dpE`). g++ defines it (a unique/comdat symbol) and default-constructs it. Loud, not silent. Same on v457. With an initializer (`static inline P dp{};`, `= P()`) not checked."
---

# Repro

    extern "C" int printf(const char *, ...);
    struct P { int v; P(int x = 42) : v(x) {} };
    struct D { static inline P dp; };
    int main() { printf("%d\n", D::dp.v); return 0; }

g++ -std=c++17 prints 42. pxx --cxx17:

    error: undefined reference to extern variable `_ZN1D2dpE': it is declared
    `extern' and used, and nothing defines it.

Found while checking the siblings of the global-constructor fix (namespace
statics, out-of-class static members, template static members and `inline`
namespace-scope variables are all right now; this one is the only shape that
does not compile).

# Done when

The repro prints 42, a cpp17 test covers it, and the member is defined once
across several objects (weak or comdat, as for a template's static member).

# Fixed 2026-12-30

CxgGlobalDecl defines an inline static member without an initializer (weak)
instead of declaring it extern, and CxgGlobal guards the initializer of every
shared (weak) definition with a g++-style _ZGV variable, so it is built once
across objects. test/cpp17/shared_static_once_{a,b}.cpp, in the cxx17 rows.
