---
summary: "C: a missing semicolon was accepted: `x = 12 7;`, `return x 5;`, `g(1) g(2);`"
type: bug
prio: 70
track: C
---

# C: a missing semicolon was accepted: `x = 12 7;`, `return x 5;`, `g(1) g(2);`

**Status: done 2026-12-29 (dupwt).** Statements and declarations took a `;` when there was one and went on otherwise. 26 places in cparser.inc now require it (CEndStmt). The C tests, Lua, zlib, SQLite, cJSON and busybox compile as before.
