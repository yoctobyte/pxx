---
slug: bug-cpp17-injected-class-names-of-bases-in-typename-specifiers
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: typename basic_ostream<C,T>::ios_base stayed dependent in an instance (cout << "n=" stopped at ostream_insert.h:98 adjustfield)
status: done
---

# typename X<T>::Base, where Base is a base class's injected class name

libstdc++'s `__ostream_insert` says `typedef typename __ostream_type::ios_base
__ios_base;`. `ios_base` is not a member of `basic_ostream`: it is the injected
class name of a base two levels up (basic_ostream → basic_ios → ios_base).
Substitution looked the name up as an ordinary member, found nothing (or,
inside `ios_base`, its constructor `ios_base()`), and left the type dependent,
so `__ios_base::adjustfield` failed with "a dependent name outside a template
instantiation".

Fix (cxx_template.inc): `CxtMemberType` falls back to `CxtInjectedClass`, which
finds the class itself or a base whose name is the looked-up name, and in a
typename-specifier prefers it over a constructor of the same name.

Row: cpp17/injected_class_names (equal to g++). `std::cout << "n="` now reaches
basic_string.h:1186, the parenthesised `(std::min)` callee (workstream A).
