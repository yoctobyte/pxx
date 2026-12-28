---
summary: "With R+ an Integer parameter had the bounds of the subrange its function returns"
type: bug
prio: 60
track: P
---

# With R+ an Integer parameter had the bounds of the subrange its function returns

**Status: done 2026-12-28 (dupwt).** `function A(x: Integer): TS; begin x := x * 50;` raised ERangeError for a value an Integer holds, and `Exit(x)` was not checked because x seemed to fit. AllocParam took the bounds of the type read last, which is the result; each parameter now brings its own.
