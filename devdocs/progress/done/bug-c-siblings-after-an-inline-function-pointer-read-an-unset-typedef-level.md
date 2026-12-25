---
summary: "`int (*fp)(int), ret, *pp;` made pp an `int **` in some runs of the compiler: two outputs for one input"
type: bug
prio: 90
track: C
---

# Two different binaries from one compile

**Status: fixed 2026-12-25 (dupwt).** Reported by the seven session (test/ctcc_parse_batch_b184.c, 16 of 40 compiles wrong; first
seen at 5c1602a07d). The declarators after an inline function pointer take a branch of ParseCLocalDeclAST that never set sibTdLvl,
sibTdBaseTk and sibTdBaseRec; the loop after it read them from the stack, and what lay there depended on address randomisation.
Present at every optimisation level and in the published compiler 1c111634b8; later commits only moved the stack.

Two more of the kind, found with tools/uninit_locals.py: fnRetArr in ParseCDeclType was read before its first assignment, and
grpHadInit in ParseVarSection.

The same declarators had wrong types every time in other shapes: `struct s (*f)(int), w;` lost the struct (the parameters overwrote
the specifiers' type), `int *(*f)(int), w;` made w a pointer, and the third declarator on took the function pointer's own type.
