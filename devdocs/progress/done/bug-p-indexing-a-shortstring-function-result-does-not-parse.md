---
slug: bug-p-indexing-a-shortstring-function-result-does-not-parse
title: "Indexing a ShortString function result, `g(x)[1]`, does not parse"
track: P
prio: 60
type: bug
status: done
owner: claude-pxx
found-by: claude-pxx
created: 2026-12-05
tags: [strings, fpc-corpus]
blocked-by: []
summary: "DONE 2026-12-05. `g(x)[1]` on a ShortString-returning call reached the statement parser as a stray `[` (FPC widestr.pas:201, `getascii(c, map)[1]`); the AnsiString form worked. ApplyCallResultPtrSuffix now has the frozen sibling arm: materialise into a frozen temp (GenMakeStringValueIndexAs) and index, so `[0]` is the length byte as in fpc."
---

# Indexing a ShortString function result does not parse

`Result := g(x, 3)[1]` with `function g(...): shortstring` failed with
"a statement cannot start with '['"; with an AnsiString result it worked.
ApplyCallResultPtrSuffix had the AnsiString arm only.

## Fix

A frozen-string arm beside the AnsiString one, excluded for array results
for the same reason. GenMakeStringValueIndex grew a kind parameter
(GenMakeStringValueIndexAs); the frozen temp is tyString, so `g()[0]` is
the length byte, as fpc answers.

Test index_a_shortstring_function_result (fpc 3.2.2): two-argument,
parenless and `()` calls, a `string[8]` result, `[0]`, a comparison, 2000
calls with the call count proving one evaluation per index. -O2, i386,
aarch64, arm32, riscv32, wasm32 by hand.

widestr now stops at line 229, `Utf8ToUnicode` (system RTL), then
`DefaultSystemCodePage` (358).

## Log
- 2026-12-05 — resolved.
