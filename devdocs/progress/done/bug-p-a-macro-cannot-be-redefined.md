---
summary: "{$DEFINE X:=a} then {$DEFINE X:=b}: the first one stayed"
type: bug
prio: 60
track: P
---

# {$DEFINE X:=a} then {$DEFINE X:=b}: the first one stayed

**Status: fixed 2026-12-27 (dupwt).** Text macros are expanded by the lexer, in order. An include file may be read twice with other macros.
