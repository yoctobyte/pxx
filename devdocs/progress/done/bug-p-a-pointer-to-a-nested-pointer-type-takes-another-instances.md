---
summary: "two instances of a generic with PT = ^T; PPT = ^PT: PPT of one pointed to the other's PT"
type: bug
prio: 60
track: P
---

# A nested pointer type took another instance's pointee

**Status: fixed 2026-12-25 (dupwt).** The pass that completes pointer types
after a type section looked the pointee's name up without the class body it was
written in, so of two instances (or two classes) with a `PPT = ^PT` one got the
other's PT: strings read as integers, silently. The pass now asks in the class
that declared the type (ResolvePendingPointerAliases).
