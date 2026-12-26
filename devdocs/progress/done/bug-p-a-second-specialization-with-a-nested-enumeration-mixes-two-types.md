---
summary: "I.K := kB was refused in the second specialization of a generic with a nested enumeration"
type: bug
prio: 70
track: P
---

# I.K := kB was refused in the second specialization of a generic with a nested enumeration

**Status: fixed 2026-12-25 (dupwt).** The enumeration was one type per specialization while its members are names of the whole scope. It is one type for all of them now.
