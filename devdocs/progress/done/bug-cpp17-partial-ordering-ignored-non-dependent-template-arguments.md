---
slug: bug-cpp17-partial-ordering-ignored-non-dependent-template-arguments
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: `cout << \"hi\"` was ambiguous between operator<<(basic_ostream<C,T>&, const char*) and the more specialized operator<<(basic_ostream<char,T>&, const char*) (frank-user). Deduction skipped a template argument with nothing to deduce (char in O<char, T>), so O<char, T> 'deduced' from O<S0, S1> and both templates looked equally specialized. CxtDeduceArgs now requires such an argument to be the same type. Row cxx_template covers it."
status: done
---

# Partial ordering ignored non-dependent template arguments

frank-user's repro, without headers:

    template <class C, class T = int> struct O { };
    template <class C, class T> O<C, T> &operator<<(O<C, T> &o, const char *s) { return o; }
    template <class T> O<char, T> &operator<<(O<char, T> &o, const char *s) { return o; }
    int main() { O<char> o; o << "x"; return 0; }

This was ambiguous; g++ picks the second. A plain function with one `O<char, T>&` parameter was ambiguous too.

`CxtDeduceType` returns True for a P that is not dependent. That is right for a function parameter, because the argument's conversion is checked later. It is wrong inside a template argument list, where there are no conversions: `O<char, T>` deduced from `O<S0, S1>` succeeded. So partial ordering found each template at least as specialized as the other.

## Fix

In `CxtDeduceArgs`, a type argument of P that is not dependent must be the same type as A's.

## Test

Row `cxx_template`: `ins(Os<C, T>&, const char*)` against `ins(Os<char, T>&, const char*)`, called with an `Os<char>` lvalue, gives `_Z3insIiEiR2OsIcT_EPKc`, as g++ does.
