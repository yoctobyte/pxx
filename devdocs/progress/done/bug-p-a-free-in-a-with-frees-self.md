---
summary: "with TFoo.Create do try .. finally Free; end inside a method destroyed Self"
type: bug
prio: 85
track: P
---

# with TFoo.Create do try .. finally Free; end inside a method destroyed Self

**Status: fixed 2026-12-25 (dupwt).** The receiverless-Free arm of a method ran ahead of the with scopes.
