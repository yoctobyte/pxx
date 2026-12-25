---
summary: "(o as TX).N got the object as Self: ClassName empty, silently"
type: bug
prio: 85
track: P
---

# (o as TX).N got the object as Self: ClassName empty, silently

**Status: fixed 2026-12-25 (dupwt).** Also TX(o).N, (o).N and with o do N. ClassMethodCallOn passes the class.
ClassName & co. are found inside with.
