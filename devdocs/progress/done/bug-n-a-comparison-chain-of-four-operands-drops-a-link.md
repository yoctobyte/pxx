---
slug: bug-n-a-comparison-chain-of-four-operands-drops-a-link
title: "A comparison chain of four operands drops the link before a computed one"
track: N
type: bug
prio: 90
status: done
owner: ""
created: 2026-12-30
found-by: pxx nilpy
tags: [nilpy, silent-wrong-answer]
blocked-by: []
summary: "a == b == f() == c: b == f() was not checked, the truth of f() stood in for it."
---

# A comparison chain of four operands drops the link before a computed one

`0 == 0 == l[j] == l[j - 1]` was True for l[j] = 1, l[j - 1] = 1. The third
operand of such a chain is computed once, into a temporary; the assignment to it
replaced the whole comparison before it instead of that comparison's right side.
Every chain of four or more operands was affected whose third or later operand,
not the last, is more than a name or a number. Found with segno, which chose
other QR masks than CPython.

## Fixed

2026-12-30, commit PENDING-COMMIT. `compiler/pasparser_expr.inc`, test
`test_nilpy_comparison_chains_of_four_with_a_computed_middle`.

## Log
- 2026-12-30 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
