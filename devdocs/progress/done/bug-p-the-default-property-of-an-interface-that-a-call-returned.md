---
summary: "F()[i] with F returning an interface that has a default property crashed"
type: bug
prio: 80
track: P
---

# F()[i] with F returning an interface that has a default property crashed

**Status: fixed 2026-12-27 (dupwt).** The getter was called as the method of an object.
