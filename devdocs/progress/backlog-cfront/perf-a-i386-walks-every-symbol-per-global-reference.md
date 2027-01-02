---
summary: "i386: compile time grows with (global references) x (symbols)"
type: perf
prio: 25
track: A
status: open
---

# i386 walks every symbol for each global reference

test/c_object_with_more_than_65535_sections.c (48000 variables) takes 9 s for
x86-64 and over 250 s for --target=i386. Samples of the compiler show two walks:

- I386ImportSlotForOff (emit.inc), from every EmitGlobRef while code is
  generated. An index by offset must follow CPlaceGlobalInData, which moves a
  symbol, and SymObjDataExternOnly, which a later definition clears.
- ObjBssKeepMask under ObjBssPlanGapDrops, which calls ObjGlobFixDataSym per
  reference before the symbol table is laid out. ObjOffIdxOpen (elfwriter.inc)
  could serve it if nothing moves inside that plan.
