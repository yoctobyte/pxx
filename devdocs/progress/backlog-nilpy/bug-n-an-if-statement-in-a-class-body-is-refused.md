---
slug: bug-n-an-if-statement-in-a-class-body-is-refused
title: "an if statement in a class body is refused"
track: N
type: bug
prio: 35
status: backlog
owner: ""
created: 2026-12-24
found-by: pxx nilpy
tags: [nilpy, parser, class-body]
blocked-by: []
summary: "`class C:` followed by `if sys.platform == 'linux': x = 1` or a conditional `def` is a compile error: expected 'def' before 'if'. CPython runs a class body like any other suite."
---

# Repro

```python
class C:
    if True:
        x = 1
print(C.x)
```

    error: expected 'def' before 'if'
