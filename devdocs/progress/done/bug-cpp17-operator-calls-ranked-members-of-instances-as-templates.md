---
slug: bug-cpp17-operator-calls-ranked-members-of-instances-as-templates
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: `std::cout << 42` was ambiguous between basic_ostream<char>::operator<<(int) and libstdc++'s rvalue-insertion template operator<<(_Ostream&&, const _Tp&). Two bugs in CxoResolve's ranking. A member function of a class template instance counted as a function template specialization, losing the non-template tiebreak. With operator syntax, the member's object conversion sat in a different row slot than a non-member's first argument, so they were never compared. Row cxx_template covers it."
status: done
---

# Operator calls ranked members of instances as templates

`std::cout << 42` and `std::cout << "n="` were "ambiguous for `operator<<`". A temporary candidate dump showed `basic_ostream<char>::operator<<(int)` tied with `template<class _Ostream, class _Tp> operator<<(_Ostream&&, const _Tp&)`, deduced as `(basic_ostream&, const int&)`. Both are exact on both operands. g++ picks the member, because it is not a template specialization ([over.match.best]/2.4).

Two bugs:
- `CxoBetterRow` decided "template specialization" by `cdfInstantiated`. Members of class template instances carry that flag too, but they are ordinary functions.
- For operator syntax (the object among the arguments), `CxoRow` put the member's implicit object conversion in row slot 0 and the arguments from slot 2. A non-member's operands sit in slots 1 and 2. The object was compared against nothing, and the argument comparison was off by one.

## Fix

- A candidate is a function template specialization when it is instantiated and its pattern is a template, which is what `CxtSpecialize` produces.
- With operator syntax, the member's object conversion goes in the first operand's slot ([over.match.oper]: the implicit object parameter competes with the non-member's first parameter).

## Test

Row `cxx_template`: `Ob<char> ob; ob << 42;` with `Ob<C>::operator<<(int)` and a free `template<class O, class T> int operator<<(O&&, const T&)` gives `_ZN2ObIcElsEi`, as g++ does. Before, it was ambiguous.

End to end, `std::cout << 42` now gets past overload resolution. It stops later, at `_M_insert` in bits/ostream.tcc, which is next.
