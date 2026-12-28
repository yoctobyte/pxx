---
summary: "Units heaptrc, cmem, lineinfo"
type: bug
prio: 25
track: P
---

# Units heaptrc, cmem, lineinfo

**Status: fixed 2026-12-28 (dupwt).** By name, for programs that use them. heaptrc and lineinfo report nothing; cmem gives the C functions and leaves the heap of pxx in place.
