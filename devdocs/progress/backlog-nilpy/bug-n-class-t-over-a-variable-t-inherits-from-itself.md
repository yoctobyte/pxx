---
slug: bug-n-class-t-over-a-variable-t-inherits-from-itself
title: "class T(t), t a variable that holds a class, is refused: cannot inherit from itself"
track: N
type: bug
prio: 25
status: backlog
owner:
created: 2026-12-30
found-by: probes behind the decorator library
tags: [nilpy, classes, case]
blocked-by:
summary: "the base name of a class line is matched without case, so t is the class T being declared"
---

    class A: pass
    t = A
    class T(t):
        q = 1
    print(T().q)        # 1

"Nil Python: class T cannot inherit from itself". With `base = A` it runs. The
class table is looked up without case for the base; `t` only differs from `T`
there. Refused, not wrong.
