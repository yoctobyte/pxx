---
summary: "Exit(P) with an interface, or a record holding one or a string, copied the bytes and took no reference: the object was destroyed while still in use, and the program crashed later"
type: bug
prio: 85
track: P
---

# Exit(P) with an interface, or a record holding one or a string, copied the bytes and took no reference: the object was destroyed while still in use, and the program crashed later

**Status: fixed 2026-12-25 (dupwt).** ExitNeedsAssign answers True for every record result, so Exit(x) is Result := x; Exit.
