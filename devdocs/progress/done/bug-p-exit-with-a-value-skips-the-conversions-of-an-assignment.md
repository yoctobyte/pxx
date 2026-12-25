---
summary: "Exit(value) stored the value unconverted: arrays lost all but one element"
type: bug
prio: 85
track: P
---

# `Exit(value)` skipped the conversions of an assignment

**Status: fixed 2026-12-25 (dupwt).** A fixed-array result got one element,
silently, for every element type. A class for an interface result and an
implicit operator crashed, an array of char lost its last character, a list for
a dynamic array of strings was refused. ExitNeedsAssign makes these an
assignment to Result and a bare Exit; a plain value of the result's own kind
still goes direct.
