---
summary: "StrLen(r.C) was refused as a Char; c := r.C stored the first eight characters as the address"
type: bug
prio: 80
track: P
---

# StrLen(r.C) was refused as a Char; c := r.C stored the first eight characters as the address

**Status: fixed 2026-12-25 (dupwt).** CharArrayAsPChar takes the address. Format('%s', [r.C]) printed one character and prints the string.
