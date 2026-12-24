---
summary: "i386 objects: a routine with a temporary string crashed if the program uses exceptions"
type: bug
prio: 80
track: A
---

# i386 objects: a routine with a temporary string crashed if the program uses exceptions

**Status: fixed 2026-12-25 (dupwt).** The exception cleanup frame is
opened before the body, and reads a global through the PC anchor, which only the body put in the frame. The anchor is parked before
the cleanup frame now. Reported by the seven session, run 37.
