---
summary: "P(TRec(p^)) was refused; SetLength, Str, Insert and element stores on string(x) and TS(p^) were refused or changed other strings"
type: bug
prio: 60
track: P
---

# P(TRec(p^)) was refused; SetLength, Str, Insert and element stores on string(x) and TS(p^) were refused or changed other strings

**Status: fixed 2026-12-25 (dupwt).** UntypedPlaceAs builds a typed dereference; SetLength of a short string by reference works on every back end; an element of string(x) is made unique before it is written.
