---
title: "C++17: a reference parameter did not bind through a conversion function returning a reference (gcc value_range to vrange &)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: [dcl.init.ref]/5.1.2 binding through `operator T &()`

gcc 15's `value_range` converts to `vrange &` through `operator vrange &()`.
`get_range_query (cfun)->range_of_expr (vr, rhs1, def)` was "no viable
function" (ipa-prop.cc:2406, gimple-pretty-print, tree-ssa-loop-niter,
tree-ssa-loop-split; 5 rows in the d433f1b716 census). For a reference
target, `CxoIcs` only tried direct binding of a reference-related operand,
and otherwise a temporary.

Now a class operand that is not reference-related to an lvalue-reference
target tries the class's conversion functions (`CxoUser`). One that returns
an lvalue reference binds directly.

ipa-prop.cc, gimple-pretty-print.cc and tree-ssa-loop-niter.cc compile.

Test: `test/cpp17/reference_binds_through_conversion_function.cpp` in the
`--cxx17` row.
