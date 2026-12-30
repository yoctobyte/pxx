program test_short_strings_in_nested_dynamic_arrays;
{$mode objfpc}{$H+}
type S7 = string[7]; T1 = array of S7; T4 = array of T1; TF = array[0..1] of T1; T3 = array of array of array of S7; TR = record q: T4; r: T1; k: TF; end; TFF = array[0..1] of S7; TDF = array of TFF; TC = class q: T4; end;
var l: T4; m: T1; f: TF; t: T3; r: TR; p: ^T4; p1: ^T1; d: TDF; c: TC; a: string; i: Integer;
procedure O(var x: array of S7); begin x[0] := a; WriteLn('open ', x[0], '|', x[1]); end;
begin
  a := 'abcdefghijklmnop'; i := 1;
  SetLength(l, 2, 2); l[1][1] := 'q'; l[1][0] := a; WriteLn(l[1][0], '|', l[1][1]); l[i][0] := 'ABCDEFGHIJKL'; WriteLn(l[1][0], '|', l[1][1], '|', l[1][0][2], l[i, 0][i + 2]);
  SetLength(m, 2); m[1] := 'q'; m[0] := a; WriteLn(m[0], '|', m[1], m[0][2]);
  SetLength(f[1], 2); f[1][1] := 'q'; f[1][0] := a; WriteLn(f[1][0], '|', f[1][1], '|', f[1][0][2]);
  SetLength(t, 2, 2, 2); t[1][1][1] := 'q'; t[1][1][0] := a; WriteLn(t[1][1][0], '|', t[1][1][1], '|', t[1][1][0][2]);
  r.q := l; r.q[1][1] := 'r'; r.q[1][0] := a; WriteLn(r.q[1][0], '|', r.q[1][1], '|', r.q[1][0][2]); SetLength(r.r, 2); r.r[1] := 's'; r.r[0] := a; WriteLn(r.r[0], '|', r.r[1], '|', r.r[0][2]);
  SetLength(r.k[1], 2); r.k[1][1] := 's'; r.k[1][0] := a; WriteLn(r.k[1][0], '|', r.k[1][1], '|', r.k[1][0][2]);
  p1 := @m; p1^[1] := 'u'; p1^[0] := a; WriteLn(p1^[0], '|', p1^[1], '|', p1^[0][2]);
  SetLength(d, 2); d[1][1] := 'v'; d[1][0] := a; WriteLn(d[1][0], '|', d[1][1], '|', d[1][0][2]); c := TC.Create; c.q := l; c.q[1][1] := 'w'; c.q[1][0] := a; WriteLn(c.q[1][0], '|', c.q[1][1], '|', c.q[1][0][2]); O(m); O(l[1]); O(d[1]);
  l[1][0][3] := 'Z'; WriteLn(l[1][0]); d[1][0][3] := 'Z'; WriteLn(d[1][0]); m[0][3] := 'Z'; WriteLn(m[0]); SetLength(l[1][0], 2); WriteLn(l[1][0], '|', l[1][1]);
end.
