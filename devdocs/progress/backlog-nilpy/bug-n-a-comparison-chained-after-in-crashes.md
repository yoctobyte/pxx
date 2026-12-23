---
track: N
prio: 10
type: bug
status: backlog
owner: ""
summary: "`x in t == t` ends in a segmentation fault; Python reads it as `(x in t) and (t == t)`."
---

# `x in t == t` crashes instead of chaining

Python chains: `x in t == t` is `(x in t) and (t == t)`. pxx parses it as
`x in (t == t)` and the program ends in a segmentation fault. Found 2026-12-23
while writing test_nilpy_tuple_after_in_goes_on. Nobody writes this on purpose,
but a compile error would be better than a crash.
