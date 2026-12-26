---
summary: "v := r.Name with a string[20] field or a function result was refused; v := string(s) of a short string gave an empty text or a crash; r.Name := v crashed; a WordBool came out as -1"
type: bug
prio: 80
track: P
---

# v := r.Name with a string[20] field or a function result was refused; v := string(s) of a short string gave an empty text or a crash; r.Name := v crashed; a WordBool came out as -1

**Status: fixed 2026-12-25 (dupwt).** IRVariantTextOf sends these through a hidden AnsiString or a Boolean, for stores and for operands.
