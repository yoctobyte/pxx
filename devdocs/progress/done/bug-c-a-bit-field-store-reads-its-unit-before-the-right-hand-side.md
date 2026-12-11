---
slug: bug-c-a-bit-field-store-reads-its-unit-before-the-right-hand-side
title: "A bit-field store loses a neighbouring write made by its right-hand side"
track: C
prio: 90
type: bug
status: done
created: 2026-12-11
found-by: pxx (cc1plus "invalid pure specifier": cp_lexer's token->type = c_lex_with_flags (..., &token->flags, ...))
owner: pxx2
blocked-by: []
summary: "FIXED 2026-12-11. IRLowerBitFieldStore builds load-unit / clear / or-in / store as one IR tree, and the old-unit load is evaluated before the right-hand side. A right-hand side that writes memory (a call writing a neighbouring field or a sibling bit-field, an assignment, ++) had its write overwritten by the stale unit. The assignment arm now pins such a value in a temp first (CASTMayWriteMemory, a conservative AST walk); plain right-hand sides keep their IR unchanged. Test test/c_bitfield_store_after_rhs_call.c (rc 42, gcc too). Compound bit-field assignment (`t.f += g ()`) goes through another arm and was not checked."
---
