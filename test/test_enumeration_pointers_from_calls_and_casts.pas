{ F^, F()^, PTE(@e)^ }
{$mode objfpc}
type PTE = ^TE; TE = (x, y, z);
var e: TE; p: PTE; d: array[0..1] of PTE; r: record q: ^TE; end;
function F: PTE; begin F := @e; end;
procedure L(p: PTE); var i: Integer; begin i := 0; WriteLn(p^); WriteLn(p[i]); end;
begin e := y; p := @e; WriteLn(p^); WriteLn(F()^); WriteLn(F^); L(p); d[0] := p; WriteLn(PTE(@e)^); end.
