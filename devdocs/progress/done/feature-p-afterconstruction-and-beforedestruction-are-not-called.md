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

## Done

A class that overrides one of them, or descends from one that does, carries the
extended data block FreeInstance introduced; other classes pay nothing.
AfterConstruction is called where the object is constructed, by name for a
known class and by a lookup for a class reference (a program that compiled such
a construction before it met an override is compiled a second time, as for
FreeInstance). BeforeDestruction: the VMT's Destroy slot holds PXXDestroyOuter,
which runs the hook and then the destructor; `inherited Destroy` is a direct
call, so only the outermost one passes there. Not on ESP, where classes have no
root slots (refused by name). A constructor run again on an existing object does
not call AfterConstruction; fpc does.
Test: test/test_afterconstruction_and_beforedestruction.pas (= fpc; same on
i386, aarch64, arm32 and riscv32).
