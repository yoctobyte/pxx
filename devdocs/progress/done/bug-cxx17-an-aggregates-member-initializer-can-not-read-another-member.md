---
title: "C++17: an aggregate's default member initializer can not read another member"
status: done
priority: 45
area: cxx17-frontend
created: 2026-12-23
---

    struct A { int n = 5; int m { n + 1 }; };
    int main () { A b { 7 }; return b.m; }   // g++: 8

pxx gave "undeclared identifier 'this' used as value": sema puts m's
initializer in the braced list as it is written, and `n` in it is `this->n`,
with no object at that place.

Now such an element is marked ('dmi', CxsSkippedElem). A list holding one that
reads `this` is built in place (CxgSelfInit, CxgListInto), with `this` written
as the object's address (CxgThisText); an element the program wrote keeps the
surrounding `this`. The constant evaluator gives it a binding for the object as
far as made (CxeAggSlot).

Row: an_aggregates_member_initializer_reads_other_members.
