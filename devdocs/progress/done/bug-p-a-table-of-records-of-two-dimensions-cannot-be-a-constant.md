---
summary: "const T: array[0..1, 0..1] of TRec = (((x: 1; y: 2), ...)) was refused with "not a constant""
type: bug
prio: 70
track: P
---

# const T: array[0..1, 0..1] of TRec = (((x: 1; y: 2), ...)) was refused with "not a constant"

**Status: fixed 2026-12-25 (dupwt).** The record arm of both element loops asked for nesting depth 1. A name and a colon after the parenthesis start a record at any depth.
