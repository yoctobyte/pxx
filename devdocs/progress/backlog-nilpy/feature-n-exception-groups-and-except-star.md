---
slug: feature-n-exception-groups-and-except-star
title: "ExceptionGroup and except*"
track: N
type: feature
prio: 25
status: backlog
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
