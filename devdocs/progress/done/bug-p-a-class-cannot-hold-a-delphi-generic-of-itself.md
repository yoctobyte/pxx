---
summary: "TNode = class Kids: TObjectList<TNode> was an unknown type"
type: bug
prio: 80
track: P
---

# TNode = class Kids: TObjectList<TNode> was an unknown type

**Status: fixed 2026-12-25 (dupwt).** The alias goes in front of the class, so a forward declaration of the class
goes in front of the alias.
