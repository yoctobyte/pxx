---
slug: bug-n-bytes-assigned-to-a-list-slice-store-none
track: N
prio: 45
type: bug
status: new
owner: ""
created: 2026-12-23
tags: [nilpy, silent]
blocked-by: []
summary: "`m[1:4] = b\"abc\"` on a list stores garbage and None where CPython stores 97, 98, 99: the bytes object is walked as a list. Silent. Measured 2026-12-23."
---

# Bytes assigned to a list slice store None

```python
m = [0] * 6
b = "abc".encode("latin-1")
m[1:1 + len(b)] = b
print(m)      # [0, , None, None, 0, 0]; CPython [0, 97, 98, 99, 0, 0]
```
