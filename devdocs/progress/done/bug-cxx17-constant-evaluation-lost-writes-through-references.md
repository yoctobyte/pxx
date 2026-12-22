---
title: "C++17: constexpr code that writes through a reference, or in a constructor body, gave wrong constants"
status: done
priority: 90
area: cxx17-frontend
created: 2026-12-23
---

Silently wrong, on the published compiler too (g++ in brackets):

- `void bump (int &r) { r++; }  int x = 1; bump (x); x` was 1 (2);
  `int &r = x; r = 7; x` was 1 (7); `const int &r = x; x = 9; r` was 1 (9).
- a constexpr constructor's body was ignored: a string_view whose constructor
  counts its length had size 0.
- its arguments were evaluated once per field: `Two t (x++)` was 577 (566).
- a GNU case range at RUN time, `case 1 ... 5:`, matched only 1 in C++.

The evaluator copied everything. A reference, a reference member and `this`
now name a binding and a field path in it (CxeLvOf, CxeLvLoad, CxeLvStore);
objects are never changed in place, a store makes new ones along the path. A
store to something the evaluator can't name fails instead of being lost. New
beside it: switch, pointers to literals in locals, implicit default
construction, delegating constructors, `ptr - ptr`.

Rows: cpp17/constexpr_writes_through_references_and_this,
constexpr_constructor_bodies_and_arguments, constexpr_reference_members,
constexpr_switch_literal_pointers_and_case_ranges.
PXXDBG=cxe.fail prints every refusal (cxe.why only the first).
