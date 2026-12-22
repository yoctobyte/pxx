---
title: "C++17: a class-typed default member value of an aggregate was copied bitwise"
status: done
priority: 90
area: cxx17-frontend
created: 2026-12-23
---

`struct S { std::string s; int n; std::string t = "tt"; }; S s = {"abc", 3};`
aborted in free (): t was built in a temporary and copied bytewise, its short
buffer pointer still pointing there. The same for `new S {"a", 5}` and for
elements of `new S[n] {...}`. Also on the published compiler. Built in place
now (CxgStripSame, CxgInitAt).
Row cpp17/an_aggregates_default_member_values_are_built_in_place.
