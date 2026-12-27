---
summary: "There was no crt, and termio had three constants"
type: bug
prio: 45
track: P
---

# There was no crt, and termio had three constants

**Status: fixed 2026-12-27 (dupwt).** crt works on ANSI terminals; the key codes were compared with those of fpc on a pseudo terminal. Writes go past the unit: a narrow window does not wrap text, and a changed TextAttr shows with the next colour call.
