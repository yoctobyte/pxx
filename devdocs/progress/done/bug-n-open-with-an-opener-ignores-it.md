---
prio: 30
type: bug
track: N
status: done
---
# `open(path, opener=f)` ignores the opener

The compiler reads `open(...)` itself (pyparser.inc, `name = 'open'`) and skips
`opener=`: the file is opened without it, and nothing says so. Through a value
(`o = open; o(p, opener=f)`) it is a TypeError for a keyword nobody knows.

`from builtins import open as o`, in a file with an `open` of its own, knows both `closefd` and `opener` since
2027-01-01: that is `b_open` in lib/rtl/mimic__pxxbuiltins.py. `open` as a value
(pysub.inc, q = 28) is a lambda that knows neither. Both could go to `b_open`
when the call names `opener`.

## Fixed

2027-01-01, commit PENDING-COMMIT. PySubOpenWith sends a call with `opener=` to b_open of _pxxbuiltins, and `open`
as a value too in a module that names an opener.
Test: test_nilpy_open_with_an_opener.

## Log
- 2027-01-01 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
