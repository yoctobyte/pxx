---
summary: "F([5, 3]) with F(Word) and F(array of Word) was refused"
type: bug
prio: 50
track: P
---

# F([5, 3]) with F(Word) and F(array of Word) was refused

**Status: fixed 2026-12-25 (dupwt).** The element list was offered as an array of LongInt only. The other element
kinds it converts to are tried after it, nearest first; `[1.5, 2]` is a list
of Double.
