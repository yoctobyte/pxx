{ with d[i] do begin Inc(i); writes the first element. }
{$mode objfpc}{$H+}
type PN = ^TN; TN = record V, W: Integer; Next: PN; end; TS = record In_: TN; Q: Integer; end; TC = class N, M: Integer; Nx: TC; end;
var a: array[0..3] of TN; d: array of TN; cl: array[0..3] of TC; i, cnt: Integer; p: PN; c: TC; s: TS;
function Idx: Integer; begin Inc(cnt); Idx := 1; end; function Ptr1: PN; begin Inc(cnt); Ptr1 := @a[2]; end; function FS: TS; begin Inc(cnt); FS.In_.V := cnt; FS.In_.W := 7; FS.In_.Next := nil; FS.Q := cnt; end;
begin SetLength(d, 4); for i := 0 to 3 do begin a[i].V := i; a[i].W := i * 10; a[i].Next := @a[(i + 1) mod 4]; d[i] := a[i]; cl[i] := TC.Create; cl[i].N := i; cl[i].M := i * 100; end; for i := 0 to 3 do cl[i].Nx := cl[(i + 1) mod 4]; i := 1; p := @a[1]; c := cl[1]; cnt := 0;
with d[i] do begin Inc(i); V := 55; WriteLn(V, W); end; WriteLn(d[1].V, d[2].V); WriteLn(cnt); end.
