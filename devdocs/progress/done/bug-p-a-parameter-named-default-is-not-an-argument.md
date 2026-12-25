---
summary: "F(s, Default) with a parameter named Default was refused"
type: bug
prio: 55
track: P
---

# F(s, Default) with a parameter named Default was refused

**Status: fixed 2026-12-25 (dupwt).** The word has a token of its own, for the property modifier and Default(T).
Before `:` `,` `=` `:=` the lexer pass makes it a name; elsewhere it is one
when a variable, member, or field of a `with` operand has it.
