---
slug: bug-n-a-class-attribute-bound-to-a-def-that-is-defined-twice-takes-the-first
title: "A class attribute bound to a def that is defined twice takes the first one"
track: N
type: bug
prio: 25
status: backlog
owner: ""
created: 2026-12-29
found-by: pxx nilpy
tags: [nilpy, silent-wrong-answer]
blocked-by: []
summary: "`def f` twice in a module, then `class K: z = f`: K().z() runs the first f, or raises a TypeError about a missing argument."
---

```python
def f(self, i): print("first", i)
def f(self, i): print("second", i)
class K:
    z = f
K().z(4)        # CPython: second 4; pxx: first 4
```

With a class between the two defs that has `z = f` too, the call raises
`TypeError: f() missing 1 required positional argument: 'i'` instead.

A plain `x = f` between and after the two defs is right, and so is a direct
call. Only the attribute of a class body is wrong. Not new: master 93a05a8142
does the same. No library has needed it so far; it came up when two test
programs were joined into one file.
