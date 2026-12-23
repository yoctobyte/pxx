---
slug: bug-n-a-dict-first-in-an-unparenthesised-tuple-is-read-as-a-set
track: N
prio: 50
type: bug
status: done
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

## Fixed (2026-12-23, nilpy batch 13)

The cause was not a set: the tuple was built right, but a def RETURNING such a
name was inferred to return a TPyDict from the opening brace alone, and the
caller read the tuple as a dict. Module level was always right.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
