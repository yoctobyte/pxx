---
title: "C++17: `T x (U (a, b), c)` parsed as a function declaration"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: a direct initialization starting with a functional cast

`CpParenStartsParams` took `x (` followed by a type as a parameter list. In
`range r (bound (lhs_const, c_op == CONSTRAINT_LE), ...)` the parameter
"declarator" `(lhs_const, ...)` then failed with "expected `)`". The same
happened in constraint-manager.cc, access-diagram.cc (`table::size_t
(btm.get_num_columns (), max_rows)`), diagnostic-show-locus.cc,
tree-loop-distribution.cc and gimple-match-exports.cc (`res_op->ops[0]`).

A parenthesized declarator holds no top-level comma, `.`, `->`, binary
operator or literal. When the group after the type has one, the
parentheses are an initializer. `int (a)`, `int (*g)(int)` and `R (*fp)`
still declare.

diagnostic-show-locus.cc and gimple-match-exports.cc compile; the other
three move on.

Test: `test/cpp17/direct_init_with_functional_cast_arg.cpp` in the
`--cxx17` row.
