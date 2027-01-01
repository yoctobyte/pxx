---
summary: "C++17: a throw left temporaries, listed elements and a union constructor's named member undestroyed"
type: bug
prio: 45
track: C
status: done
---

# C++17: a throw leaves temporaries and listed elements undestroyed

Done 2027-01-01. Temporaries, braced aggregates, `new T[n]{a, b}` and destructor
try blocks were fixed 30 Dec (e085a22215, 49750033a4). The last one: a constructor
that names a variant member (`U() : a(5) { throw 1; }`, or a member of an
anonymous union) now destroys it when it throws, in reverse order with the other
members, as g++ does.
Test: cpp17/a_throwing_union_constructor_destroys_the_member_it_named.
