---
summary: "TObject has no AfterConstruction and BeforeDestruction"
type: feature
prio: 50
track: P
---

# TObject has no AfterConstruction and BeforeDestruction

`procedure AfterConstruction; override;` is refused: no virtual method found in
the parent chain. fpc declares both on TObject and calls the first after the
outermost constructor of a new object returns, the second before the outermost
destructor starts. A class made through a class reference must run the one of
its own class, so the call needs a slot or a lookup at run time.
