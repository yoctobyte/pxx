---
slug: feature-n-a-starred-target-in-a-comprehension
title: A starred target in a comprehension, [a for a, *b in xs]
track: N
type: feature
prio: 25
status: backlog
owner:
created: 2026-12-25
found-by: pxx nilpy
tags: [nilpy, unpacking]
blocked-by:
summary: Refused at compile time ("a STARRED loop target is not supported yet"); a for statement and an assignment take one at any depth.
---

```python
[a for a, *b in ["xy", "z"]]
```

`PyParseForTargetSlot` (pyparser.inc) refuses it. `PySubListTargets` (pysub.inc)
rewrites the statement forms: the bracket with the star takes the value whole and
is unpacked by a statement of its own, which a comprehension has no place for. A
second clause would do: `for t in xs for a, b in [pyunpack_star(t, 1, 0)]`.
