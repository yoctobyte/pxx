---
summary: "GetPropInfo(TComponent, 'Tag') is nil: Name and Tag are public here, published in fpc"
type: feature
prio: 20
track: P
---

# TComponent does not publish Name and Tag

Publishing them puts every TComponent descendant into the streaming registry,
which keeps them all through dead-code elimination. Measure the size first,
the ESP programs above all.
