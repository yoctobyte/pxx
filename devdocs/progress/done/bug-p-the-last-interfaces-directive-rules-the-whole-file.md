---
summary: "an interface declared before a later interfaces corba directive was not reference counted: its object was never freed"
type: bug
prio: 90
track: P
---

# an interface declared before a later interfaces corba directive was not reference counted: its object was never freed

**Status: fixed 2026-12-25 (dupwt).** Directives run in the lexing pass, so the parser saw the last one. The state travels with each token now, in the word that carries PACKENUM and M+.
