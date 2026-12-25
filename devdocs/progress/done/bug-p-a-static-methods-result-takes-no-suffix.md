---
summary: "TR.Mk(5).x, TR.Names[1], TR.P^ were refused; a record's static method could not call another bare"
type: bug
prio: 50
track: P
---

# A static method's result took no suffix

**Status: fixed 2026-12-25 (dupwt).** On a record's static function nothing
could follow the call, on a class method only `.member`. Both now use the
suffix routine of ordinary calls (ApplyCallResultPtrSuffix).

A `static` method of a record calling another one without the record's name was
`undefined variable`: the call was dropped for want of a Self that a static
method does not take.

Also: Math.IfThen lacked `overload`, so with `uses StrUtils, Math` the strings
version was hidden and IfThen(True, 'y', 'n') answered 121.
