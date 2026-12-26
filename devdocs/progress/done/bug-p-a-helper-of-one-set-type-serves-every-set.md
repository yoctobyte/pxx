---
summary: "With helpers for two set types the newest one was called for every set, silently; for C in Self in such a helper was refused"
type: bug
prio: 55
track: P
---

# With helpers for two set types the newest one was called for every set, silently; for C in Self in such a helper was refused

**Status: fixed 2026-12-25 (dupwt).** A helper row keeps the element enumeration or kind of its set. Left: an element of an array of sets does not say its type and takes the newest helper.
