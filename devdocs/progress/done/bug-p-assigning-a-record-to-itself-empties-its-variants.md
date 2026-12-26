---
summary: "r := r cleared every Variant in the record"
type: bug
prio: 70
track: P
---

# r := r cleared every Variant in the record

**Status: fixed 2026-12-25 (dupwt).** PXXRecordRelease keeps the bytes of a Variant slot, as it does for strings.
