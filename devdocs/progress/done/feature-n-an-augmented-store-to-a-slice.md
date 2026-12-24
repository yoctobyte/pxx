---
slug: feature-n-an-augmented-store-to-a-slice
title: "l[a:b] += x is refused"
track: N
prio: 20
type: feature
status: done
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

## Fixed

PySubSliceAug (pysub.inc): the slice is bound to a name, added to, stored back; object and bounds are evaluated once. With it: `+=` on a bytearray is in place (it crashed at module level), on bytes it binds a new one.
Commit PENDING-COMMIT. Test: test_nilpy_augmented_slice_and_bytes.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
