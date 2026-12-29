---
summary: "C++: a function-local static array, or static with a destructor and no constructor, was not destroyed at exit"
type: bug
prio: 45
track: C
---

# C++: a function-local static array, or static with a destructor and no constructor, was not destroyed at exit

**Status: done 2026-12-29 (dupwt).** Both register their destructor after the construction, as other statics do.
