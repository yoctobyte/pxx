---
summary: "`array[0..1] of TF`, TF = array[1..2] of string[7], had 256-byte slots"
type: bug
prio: 60
track: P
---

# `array[0..1] of TF`, TF = array[1..2] of string[7], had 256-byte slots

**Status: fixed 2026-12-25 (dupwt).** The capacity of the row type was not taken over, so the array did not have the layout of its own rows and assigning one lost elements.
