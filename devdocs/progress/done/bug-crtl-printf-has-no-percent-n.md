---
summary: "printf printed %n instead of storing the count, and %.3s read past the precision"
type: bug
prio: 50
track: C
---

# printf printed %n instead of storing the count, and %.3s read past the precision

**Status: done 2026-12-29 (dupwt).** The pointer was not taken either, so every later conversion was one argument off. A string with a precision needs no terminator (C99 7.19.6.1); the scan went on to the next zero byte.
