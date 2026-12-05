---
slug: bug-p-a-conditional-sizeof-of-a-record-a-used-unit-declares-is-refused
title: "`{$if sizeof(R) = ...}` refuses a record R a used unit declares"
track: P
prio: 40
type: bug
status: backlog
owner: unassigned
found-by: claude-pxx
created: 2026-12-05
tags: [fpc-corpus, preprocessor, needs-design]
blocked-by: []
summary: "FPC nadd.pas:1352 `{$if sizeof(bestrealrec) = sizeof(bestreal)}` (bestrealrec = TDoubleRec, from cpuinfo/floatrec) dies with `sizeof cannot size this type here: bestrealrec`. The obvious fix, asking the record table from the lexer, is wrong: tried 2026-12-05 and dropped. Needs a design choice."
---

# A conditional sizeof of a used unit's record

The last single wall of nadd in the FPC compiler corpus probe.

## What was tried, and why it was dropped (2026-12-05)

PasCondSizeOfNameOrAlias, after the alias chain, asked IsRecordType ->
NamedRecTypeSize for a record the unit being lexed does not declare.
It hung: FindUClassImpl looped on its name-index chain when it was called
from EvalPasCondExprText, and the result was never measured. Even with the
hang fixed, it would be wrong in two ways:

- A PROGRAM's conditionals are resolved in LexAll, BEFORE its `uses` are
  parsed, so no used unit's record is laid out yet. It would work for nadd
  only because some EARLIER unit pulled cpuinfo/floatrec, so the answer
  would depend on unit load order.
- Computing a layout from tokens in paslexer.inc would be the second
  source of size truth that PasCondSizeOfTypeName's header refuses.

## Options for whoever picks this up

1. Lay out (parse) the used units a conditional's sizeof names before the
   conditional is decided. The probe machinery in PasCondProbeUsedUnits
   only lexes; this would need a real parse.
2. Defer the conditional: keep both arms and decide after `uses` is parsed.
   This is a bigger change to LexAll.

Repro (fpc 3.2.2 prints `twelve`): a unit declares
`TTwelve = record a, b, c: longint; end;`, and a program that uses it asks
`{$if sizeof(TTwelve) = 12}`.
