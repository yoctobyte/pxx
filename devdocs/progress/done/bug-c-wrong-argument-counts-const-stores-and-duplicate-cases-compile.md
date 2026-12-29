---
prio: 40
type: bug
status: done
---

# C: wrong argument counts, stores to const objects and duplicate case labels compiled

Found and fixed 2026-12-29 (batch 235), from one-line programs gcc refuses.

- A call with too many or too few arguments for its prototype passed or read
  garbage, also through a function pointer. CConvertArgs now counts them. `f()`
  and old-style definitions (CKnRDefined) still take any number.
- A store to a file-scope const object, or an element of a const array,
  compiled and crashed at run time: CCheckNotConst.
- The second of two equal `case` labels (ranges included) or of two `default`s
  was never reached: CNoteCaseLabel.

Tests: c_wrong_argument_counts_are_errors,
c_const_stores_and_duplicate_cases_are_errors. What is still accepted is in
bug-c-constraint-violations-are-accepted.
