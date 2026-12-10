---
title: "C++17: user-defined conversions ignored conversion functions inherited from a base (gcc bitmap_view to const_bitmap)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: inherited conversion functions

`CxoUser` searched only the source class's own members for conversion
functions. gcc's `bitmap_view<HARD_REG_SET>` (a partial specialization)
converts to `const_bitmap` through `base_bitmap_view`'s
`operator const_bitmap`. That made `IOR_REG_SET_HRS (to, from)`, i.e.
`bitmap_ior_into (to, bitmap_view<HARD_REG_SET> (from))`, "no viable
function" (loop-iv, lra-remat, sched-deps, sel-sched-ir: 4 rows in the
census).

The conversion-function search now walks the bases too, at any depth.
The base's operator is called on the base subobject, including one at a
non-zero offset.

lra-remat.cc, sched-deps.cc and sel-sched-ir.cc compile. loop-iv.cc moves
on to `wi::add` at line 1662 (wide-int lane).

Test: `test/cpp17/inherited_conversion_function.cpp` in the `--cxx17` row.
