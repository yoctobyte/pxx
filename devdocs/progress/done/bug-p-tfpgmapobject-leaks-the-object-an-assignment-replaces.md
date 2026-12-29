---
summary: "m[k] := obj over an existing key did not free the old object"
type: bug
prio: 45
track: P
---

# m[k] := obj over an existing key did not free the old object

**Status: done 2026-12-29 (dupwt).** PutData calls a virtual Replacing first; TFPGMapObject with FreeObjects frees the old one there, unless it is the same object.
