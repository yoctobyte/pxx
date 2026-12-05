---
slug: bug-p-a-with-scoped-procedural-field-cannot-be-called-with-parentheses
title: "`with r do f(args)` over a procedural field: `f is not a procedure or function`"
track: P
prio: 60
type: bug
status: done
owner: claude-pxx
found-by: claude-pxx
created: 2026-12-05
tags: [with, procedural-types, fpc-corpus]
blocked-by: []
summary: "A procedural record/class field named bare inside `with` and called with parentheses -- `with p^ do if assigned(init) then init();`, FPC globals.pas:1742 -- was refused: the with-scope arm of ParseLValueAST built the AN_FIELD and stopped, so the statement parser met `(` after a non-call. `p^.init()` was fine (the selector walk has its own arm). Fixed by asking the same question in the with arm, through BuildIndirectCallAST. It was nld.pas's wall once bug-p-a-conditional-set-constant-whose-terms-live-two-units-away-declines cleared line 700."
---

# A with-scoped procedural field cannot be called with parentheses

Found as nld.pas's next wall after its line-700 conditional cleared
(umbrella-pxx-compiles-fpc-itself). FPC globals.pas:

```pascal
for i:=0 to initdoneprocs.count-1 do
  with pinitdoneentry(initdoneprocs[i])^ do
    if assigned(init) then
      init();
```

Reduced: `with e do one(4)` over `one: procedure(n: integer)` refused with
`one is not a procedure or function, so it cannot be called`; `e.one(4)` and
the bare `with e do init;` (parenless arm in the statement parser) worked.

## FIXED 2026-12-05 (claude-pxx)

pasparser_lval.inc, the with-scope arm of ParseLValueAST: when the resolved
field is procedural (UFldProcSig >= 0, not an array) and `(` follows, build
the call through BuildIndirectCallAST, the shared builder the other
procedural-call spellings use, so defaults, open-array literals and a
result suffix behave as in the dotted spelling.

Test with_scoped_procedural_field_call (procedure, function inside an
expression and nested, method pointer, defaulted parameter, `assigned(f)
then f(0)`), output fpc 3.2.2's; the pre-fix compiler refuses it.
