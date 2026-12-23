---
title: "C++17: an aggregate's default member initializer can not read another member"
status: open
priority: 45
area: cxx17-frontend
created: 2026-12-23
---

    struct A { int n = 5; int m { n + 1 }; };
    int main () { A b { 7 }; return b.m; }   // g++: 8

pxx: "undeclared identifier 'this' used as value". Sema puts m's initializer
in the braced list as it is written, and `n` in it is `this->n`, with no
object at that place. It needs the object being built (a compound literal
followed by assignments, or the initializer's `this` rewritten to it). The
constant evaluator has the same gap: CxeObjFields evaluates such an initializer
with no `this` (it needs a binding for the object, as a constructor gets
through CxeCtorSlot).
