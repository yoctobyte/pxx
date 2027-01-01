---
prio: 30
type: bug
track: N
---
# `open(path, opener=f)` ignores the opener

The compiler reads `open(...)` itself (pyparser.inc, `name = 'open'`) and skips
`opener=`: the file is opened without it, and nothing says so. Through a value
(`o = open; o(p, opener=f)`) it is a TypeError for a keyword nobody knows.

`from builtins import open as o`, in a file with an `open` of its own, knows both `closefd` and `opener` since
2027-01-01: that is `b_open` in lib/rtl/mimic__pxxbuiltins.py. `open` as a value
(pysub.inc, q = 28) is a lambda that knows neither. Both could go to `b_open`
when the call names `opener`.
