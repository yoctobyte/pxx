---
summary: "v[1] := 3 on a Variant wrote into the slot itself and v[i] read its bytes, silently"
type: bug
prio: 85
track: P
---

# v[1] := 3 on a Variant wrote into the slot itself and v[i] read its bytes, silently

**Status: fixed 2026-12-25 (dupwt).** It is an element of a variant array now, and raises EVariantInvalidArgError for any other value; without the unit Variants it is refused.
