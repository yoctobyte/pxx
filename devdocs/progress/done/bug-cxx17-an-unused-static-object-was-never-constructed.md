---
title: "C++17: a static object nothing refers to was never constructed"
status: done
priority: 90
area: cxx17-frontend
created: 2026-12-23
---

`static struct A { A () { puts ("A"); } } a;` printed nothing: a `static`
without an initializer was no root, nor was one in a header. Silent, also on
the published compiler. Class-typed ones are roots now (CxsMayConstruct).
Row cpp17/an_unused_static_object_is_constructed.
