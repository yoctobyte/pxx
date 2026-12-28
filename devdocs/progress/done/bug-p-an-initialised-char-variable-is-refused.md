---
summary: "var c: Char = 'x' was refused: cannot assign ShortString to Char"
type: bug
prio: 70
track: P
---

# var c: Char = 'x' was refused: cannot assign ShortString to Char

**Status: fixed 2026-12-28 (dupwt).** Globals, routine locals and WideChar. The initialiser built a string literal; the assignment check refuses that pair since it exists. A one-character literal is now the character (CharInitLit).
