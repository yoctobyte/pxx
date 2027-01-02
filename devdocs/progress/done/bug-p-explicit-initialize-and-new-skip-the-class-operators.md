---
summary: "Pascal: New(p), Dispose(p), Initialize(x) and Finalize(x) did not run a record's class operators Initialize and Finalize; only variables and class fields did"
type: bug
prio: 65
track: P
status: done
---
# Explicit Initialize and New skip the class operators

Silent, also in v458: `New(p)` left `p^` without its Initialize, and `Dispose(p)` freed it without Finalize. Now every
explicit form runs them, for nested records, fixed arrays and the count form `Initialize(x, n)`, in fpc's order.
Tests: `test_explicit_forms_run_the_class_operators`, `test_class_operators_through_pointers`, `test_initialize_counts`.
