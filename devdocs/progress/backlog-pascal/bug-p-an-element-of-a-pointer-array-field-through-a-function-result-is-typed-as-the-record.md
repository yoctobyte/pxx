---
summary: "P^.A[1] with P a function returning ^TR and A an array of Pointer reads as the record: comparison silently FALSE, assignment refused"
type: bug
track: P
prio: 50
status: backlog
---

# An element of a pointer array field, through a function result, is typed as the record

```pascal
type PR = ^TR; TR = record A: array[0..3] of Pointer; end;
var One: TR; x: Pointer;
function P: PR; begin P := @One; end;
begin
  One.A[1] := @One;
  writeln(P^.A[1] = @One);   { FPC: TRUE.  pascal26: FALSE, silently }
  x := P^.A[1];              { refused: cannot assign record to Pointer }
end.
```

Arrays of Integer, Double and string through the same call are right, and so is
the same expression through a pointer variable (`q^.A[1]`). Found 2026-12-26
while writing `PyTh^.ReprObj[i]` in pylib.pas, which uses a local pointer
instead.
