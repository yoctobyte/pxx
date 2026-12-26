---
summary: "ps^[1] := 'S', ps a PString, crashed on a literal and changed every string that shared the text"
type: bug
prio: 85
track: P
---

# ps^[1] := 'S', ps a PString, crashed on a literal and changed every string that shared the text

**Status: fixed 2026-12-25 (dupwt).** The slot goes through the copy step of an array element, on all targets. A var parameter ps^[i] does too.
