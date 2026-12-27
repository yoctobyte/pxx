---
summary: "TextRec with OpenFunc, InOutFunc, FlushFunc, CloseFunc, UserData, LineEnd"
type: bug
prio: 25
track: P
---

# TextRec with OpenFunc, InOutFunc, FlushFunc, CloseFunc, UserData, LineEnd

**Status: fixed 2026-12-27 (dupwt).** Reset, Rewrite, Append, Close, Flush and every read and write go through them; new unit streamio. Not on ESP, where five standard files would each carry the fields.
