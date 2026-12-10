---
title: "C++17: `T x ({a, b})` builds a T from the list and moves it"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: one braced list in a direct-initialization

gcc tree-if-conv.cc:2108: `scalar_cond_masked_key pred_cond ({ cond, 1 });`.
The only constructor that takes one argument is the implicit copy/move
constructor: the list makes a `scalar_cond_masked_key` through
`(tree, unsigned)`, and that object is moved. pxx resolved the call over the
user-declared constructors only ("no viable function for a call to
`scalar_cond_masked_key`"). An aggregate, `pt p ({ 3, 4 })`, failed too
("no constructor of `pt` takes <none>").

When there is one non-empty braced list, no user copy/move constructor and
no initializer-list constructor, the list now converts to the class first
(CxsInitListTo). The implicit move then takes it, for both classes with
constructors and aggregates.

tree-if-conv.cc compiles.

Test: `test/cpp17/braced_list_direct_init_through_copy.cpp` in the
`--cxx17` row.
