---
summary: "type PF = ^TF; TF = array[..] in a routine: forward type not resolved"
type: bug
prio: 60
track: P
---

# type PF = ^TF; TF = array[..] in a routine: forward type not resolved

**Status: fixed 2026-12-27 (dupwt).** The list of open pointees was asked at the end of the unit, where the types of a routine are out of sight.
