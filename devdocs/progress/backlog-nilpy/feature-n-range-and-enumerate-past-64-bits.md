---
slug: feature-n-range-and-enumerate-past-64-bits
title: "range() and enumerate(start) with a number past 64 bits raise OverflowError"
track: N
type: feature
prio: 20
status: backlog
owner: ""
created: 2027-01-01
found-by: pxx nilpy
tags: [int]
blocked-by: []
summary: "The counter is a machine integer. range(2**70, 2**70 + 3) and enumerate(xs, 2**64) raise OverflowError; CPython counts on."
---

Bounds from 2**63 to 2**64 used to be read as negative numbers, so such a loop
ran zero times without an error. That is fixed; they raise now. Counting past 64
bits is still missing.
