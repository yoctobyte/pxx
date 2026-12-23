---
slug: feature-n-an-augmented-store-to-a-slice
title: "l[a:b] += x is refused"
track: N
prio: 20
type: feature
status: backlog
owner: ""
created: 2026-12-23
found-by: pxx-nilpy
tags: [nilpy, slice, assignment]
blocked-by: []
summary: "`l[1:2] += [8]` stops with IR_UNSUPPORTED (kind 8). Loud. Spell it `l[1:2] = l[1:2] + [8]`."
---

# `l[a:b] += x` is refused

CPython reads the slice, adds, and stores the slice back, evaluating l, a and b
once. PyRewriteSliceAssign has the plain store; the augmented one needs the read
over the same three temps (PyAugOnce) and PyAugValue in between.
