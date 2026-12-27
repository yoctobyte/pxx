---
summary: "`var x: T; cvar; external;` needed --emit-obj"
type: bug
prio: 45
track: P
---

# `var x: T; cvar; external;` needed --emit-obj

**Status: fixed 2026-12-27 (dupwt).** Also external name and external lib name. The address comes from the dynamic linker through an imported symbol; IRAppend redirects every access to it. sqlite 6 of 6 units, and ncurses programs run.
