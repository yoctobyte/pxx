---
slug: bug-n-a-dict-first-in-an-unparenthesised-tuple-is-read-as-a-set
track: N
prio: 50
type: bug
status: new
owner: ""
created: 2026-12-23
tags: [nilpy, silent]
blocked-by: []
summary: "`x = {3: {4}}, 1` raises TypeError unhashable type 'dict' at run time: with a comma after the dict the braces are taken for a set. `return {3: {4}}, 1` and `x = ({3: {4}}, 1)` are right. Measured 2026-12-23."
---

# A dict first in an unparenthesised tuple is read as a set

```python
x = {3: {4}}, 1
print(x)       # TypeError; CPython ({3: {4}}, 1)
```
