---
summary: "When CxbLayout fails for a class (a member type not resolvable, a base that cannot be laid out), sizeof and the C stage still give a size: a derived class was sized from its own members alone, without the failed base (cmGlobalCommonGenerator 0x60 bytes for g++'s 0x7d8), and member offsets were wrong with no diagnostic. The layout failure should be an error at the use that needs the size."
type: bug
track: C++
prio: 50
status: done
created: 2026-12-24
found-by: claude-dupwt
tags: [cxx17, abi, layout, silent-miscompile]
blocked-by: []
---
# A class whose layout fails is sized silently without it

Found while tracking cmake's configure crash (fixed by retrying a member
still naming a template-id in CxbClass0). Before that fix, in
cmNinjaNormalTargetGenerator.cxx:

- cmGlobalGenerator's layout failed every time ("the size of a member type
  is not known", PerConfigModuleDbs);
- cmGlobalCommonGenerator's then failed with "a base cannot be laid out";
- yet `sizeof (cmGlobalCommonGenerator)` was 0x60 (its two std::set
  members), and code reading cmGlobalNinjaGenerator::RuleCmdLength used
  offset 0xd0 instead of 0x8a8. No error, no warning.

Where the fallback size comes from is not traced yet: the C stage's own
struct layout for the lowered class, which skips a base it has no layout
for, is the likely place. With PXXDBG tracing in CxbLayout/CxbClass0 the
failures were visible (debug lines not kept).

A failed layout reaching code generation should be a compile error; a
silent wrong size turns into a crash far away.

Done 2026-12-24: CxgNeedStruct reports a failed layout of a class with bases that have data (or cannot be laid out) as an error.
