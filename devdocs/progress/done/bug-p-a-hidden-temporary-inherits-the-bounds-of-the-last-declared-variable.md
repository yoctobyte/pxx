---
summary: "for x in aSet raised a range error under {$R+} when the last variable declared was of a subrange type"
type: bug
prio: 60
track: P
---

# for x in aSet raised a range error under {$R+} when the last variable declared was of a subrange type

**Status: fixed 2026-12-25 (dupwt).** AllocVar and its three siblings gave an unnamed symbol the bounds of the last type parsed.
