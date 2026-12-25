---
summary: "`F()(3);` as a statement did nothing; `o.G()(3)` was refused"
type: bug
prio: 60
track: P
---

# `F()(3);` as a statement did nothing

**Status: fixed 2026-12-25 (dupwt).** The second argument list was left in the
token stream, where `(3)` is a statement of its own, so the returned routine was
silently not called. CallsReturnedRoutine is asked once after every factor and
every statement, for all receivers. `GetHeapStatus` was added on the way.
