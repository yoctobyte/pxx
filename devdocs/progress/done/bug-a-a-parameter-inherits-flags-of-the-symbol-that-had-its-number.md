---
slug: bug-a-a-parameter-inherits-flags-of-the-symbol-that-had-its-number
title: "A parameter inherits flags of the symbol that had its number before"
track: A
type: bug
prio: 75
status: done
owner: "pxx nilpy"
created: 2026-12-24
found-by: seven (test-nilpy#1283)
tags: [symtab, lifetime, silent]
blocked-by: []
summary: "AllocParam did not reset 14 per-symbol flags AllocVar does. With SymIsCtorResultTemp left over from an earlier routine's temporary, boxing the parameter took no reference: use after free, appearing and vanishing with unrelated code."
---

## Fixed

2026-12-24, commit PENDING-COMMIT. AllocParam and AddConst (compiler/symtab.inc)
reset what the other allocators reset. Seen through
test_nilpy_a_lambda_that_collects_keywords.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
