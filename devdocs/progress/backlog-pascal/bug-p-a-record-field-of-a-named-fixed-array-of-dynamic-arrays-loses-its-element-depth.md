---
slug: bug-p-a-record-field-of-a-named-fixed-array-of-dynamic-arrays-loses-its-element-depth
title: "A record/class/object FIELD of type `TFD = array[..] of TDyn` is laid out as an array of the dyn array's BASE scalar"
track: P
prio: 60
type: bug
status: backlog
owner: ""
found-by: claude-pxx
created: 2026-12-05
tags: [dynamic-arrays, records, fpc-corpus]
blocked-by: []
summary: "The FIELD half of bug-p-a-named-fixed-array-of-a-dynamic-array-type-loses-its-element-depth, which fixed only VARIABLES (SymElemDynDepth via VDElemDynDepth). A field declared with the same alias resolves to `array[1..3] of LongInt`: `r.parts[2] := t` is `cannot assign a dynamic array to LongInt`, and `SetLength(r.parts[2], 9)` is `SetLength expects an array variable in IR codegen` (NodeDynDepth's AN_INDEX arm knows only a fixed-array SYMBOL). FPC cmsgs.pas:139 (TMessage.msgidx/msgstates, `array[1..maxmsgidxparts] of TArrayOfPChar`) is the first failure of every corpus unit that uses cmsgs once `Fail` is fixed."
---

# A field of a named fixed array of dynamic arrays loses the element depth

Measured 2026-12-05 at the commit that fixed `Fail` (feature-p-legacy-value-object-types):

```pascal
type
  TArr = array of longint;
  TParts = array[1..3] of TArr;
  TRec = record a: longint; parts: TParts; z: longint; end;
var r: TRec; t: TArr;
begin
  SetLength(t, 4); t[3] := 7;
  r.parts[2] := t;            { pxx: cannot assign a dynamic array to LongInt }
  SetLength(r.parts[2], 9);   { pxx: SetLength expects an array variable in IR codegen }
end.
```

fpc 3.2.2: `4 0 7 11 22 40` (sizeof(TRec) = 40, three pointer slots).
Same failure from an object or class METHOD through implicit Self, which is
FPC's own shape: cmsgs.pas:132/134 `SetLength(msgidx[i], ...)`.

## What it needs

The variable fix threaded ArrTypeElemDynDepth -> VDElemDynDepth ->
SymElemDynDepth. A field needs the same depth on its UFld row, and every
reader that answers for a fixed-array SYMBOL's dyn element needs a FIELD arm:
layout (pointer-sized slots), NodeDynDepth/NodeDynBaseTk/Rec for an AN_INDEX
over an AN_FIELD, assignment typing, and finalisation of the slots (they are
managed handles; a record holding them must release them).

Umbrella: umbrella-pxx-compiles-fpc-itself.
