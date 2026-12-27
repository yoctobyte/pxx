{ arguments and assignments }
{$mode objfpc}
type PE = ^TE; TE = record a: SmallInt; b: Word; end; PL = ^LongInt; PW = ^Word;
procedure B(t: PE); begin WriteLn(t^.a, ' ', t[1].b); end;
procedure C(t: PL); begin WriteLn(t^, ' ', t[1]); end;
procedure V(t: Pointer); begin WriteLn(PL(t)^); end;
var g: array[0..3] of TE; q: array[0..2] of LongInt = (1, 2, 3); p: PE; r: PL; m: array[0..1, 0..1] of LongInt = ((5, 6), (7, 8));
begin g[0].a := 3; g[1].b := 4; B(g); C(q); p := g; WriteLn(p^.a); r := q; WriteLn(r[2]); C(m[1]); end.
