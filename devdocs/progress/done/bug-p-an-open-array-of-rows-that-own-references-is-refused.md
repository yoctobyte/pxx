---
summary: "`array of TS`, TS = array[0..1] of string, was refused as a parameter"
type: bug
prio: 55
track: P
---

# `array of TS`, TS = array[0..1] of string, was refused as a parameter

**Status: fixed 2026-12-25 (dupwt).** The row is the hidden one-field record that dynamic arrays use. Whole arrays, slices, lists and single rows are accepted.
