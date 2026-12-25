{ q[k][i]. }
{$mode objfpc}{$H+}
type PPC = ^PChar; TR = record q: PPC; end;
var a: array[0..1] of PChar; q: PPC; r: TR; c: Char;
begin
  a[0] := 'abc'; a[1] := 'xyz'; q := @a[0]; r.q := q;
  WriteLn(a[1][1]);
  WriteLn(q[0][1]);
  WriteLn(q[1][2]);
  c := q[1][0]; WriteLn(c);
  WriteLn(r.q[1][1]);
  if q[0][0] = 'a' then WriteLn('eq');
end.
