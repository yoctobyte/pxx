---
summary: "var h: string absolute s emptied s on entry and released it on exit"
type: bug
prio: 85
track: P
---

# var h: string absolute s emptied s on entry and released it on exit

**Status: fixed 2026-12-27 (dupwt).** An overlay is neither set up nor released. A dynamic array may overlay a string, a pointer or a dynamic array.
