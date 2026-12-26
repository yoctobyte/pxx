---
slug: feature-n-exception-groups-and-except-star
title: "ExceptionGroup and except*"
track: N
type: feature
prio: 25
status: done
owner: ""
created: 2026-12-24
found-by: pxx nilpy
tags: [nilpy]
blocked-by: []
summary: "ExceptionGroup is an undefined variable and except* is refused, both at compile time."
---

```python
try: raise ExceptionGroup("g", [ValueError("v"), TypeError("t")])
except* ValueError as eg: print(eg.exceptions)
except* TypeError as eg: print(len(eg.exceptions))
```

Wanted: the class (message, exceptions, split, subgroup, its str and repr), and
except* as a split per arm with the rest raised again behind the arms. A bare
exception reaching an except* arm is wrapped in a group with an empty message.
asyncio.TaskGroup raises these, so async needs it too.

## Fixed

`ExceptionGroup` and `BaseExceptionGroup` are classes of
`lib/rtl/mimic__pxxeg.py` (message, exceptions, split, subgroup, derive, str,
repr, the checks of the constructor). `PySubExceptStar` in `compiler/pysub.inc`
turns the `except*` arms of a try into one `except BaseException` that splits
the group per arm; what no arm took, what an arm raised and what a bare `raise`
passed on is raised behind the arms, in the groups CPython makes. Test
`test_nilpy_exception_groups`. Not done: the traceback of an uncaught group is
one line, not CPython's tree. commit PENDING-COMMIT.

## Log
- 2026-12-26 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
