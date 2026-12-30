program test_short_strings_read_from_nested_dynamic_arrays;
{$mode objfpc}{$H+}
type S7 = string[7]; T1 = array of S7; T4 = array of T1; T13 = record f0: S7; e: Byte; end; T5 = array[0..1] of T1; TR = record q: T4; r: T1; end;
var l: T4; g: T13; s: S7; p: ^T13; a: string; m: T1; k: T5; r: TR; i: Integer; f: array[0..1] of S7; h: ShortString;
begin
  i := 1; SetLength(l, 2, 3); l[1][1] := 'abc'; l[i][2] := 'c'; WriteLn(l[1][1], l[1][2], Length(l[1][1]));
  s := l[1][1]; WriteLn(s); g.f0 := l[1][1]; WriteLn(g.f0); g.f0 := l[i][i + 1]; WriteLn(g.f0); New(p); p^.f0 := l[1][1]; WriteLn(p^.f0); a := l[1][1]; WriteLn(a); h := l[1][1]; WriteLn(h); f[1] := l[1][1]; WriteLn(f[1]);
  SetLength(m, 3); m[2] := l[1][1]; WriteLn(m[2]); g.f0 := m[2]; WriteLn(g.f0); l[0][0] := m[2]; WriteLn(l[0][0]); l[0][1] := l[1][1]; WriteLn(l[0][1]); m := l[1]; WriteLn(m[1]);
  SetLength(k[1], 2); k[1][1] := 'kk'; g.f0 := k[1][1]; WriteLn(g.f0); k[1][0] := l[1][1]; WriteLn(k[1][0]); r.q := l; g.f0 := r.q[1][1]; WriteLn(g.f0); SetLength(r.r, 2); r.r[1] := g.f0; g.f0 := r.r[1]; WriteLn(g.f0);
  if l[1][1] <> 'abc' then WriteLn('ne'); if g.f0 <> l[1][1] then WriteLn('ne2'); if l[1][1] + 'x' <> 'abcx' then WriteLn('ne3'); a := l[1][1] + l[1][2]; WriteLn(a, Pos('b', l[1][1]), Copy(l[1][1], 2, 2), l[1][1][2]); g.f0 := l[1][1] + 'y'; WriteLn(g.f0);
end.
