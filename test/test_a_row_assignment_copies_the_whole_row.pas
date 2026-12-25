{ `m[0] := m[1]` on an array of two or more dimensions moved one element. }
{$mode objfpc}{$H+}
type TR = array[0..2] of Integer; TM = array[1..2] of TR; TC = array[0..1, 0..1, 0..1] of string; PM = ^TM; RX = record m: TM; s: array[0..1, 0..1] of string[5]; c: array[0..1] of array[0..3] of Char; end; TSR = array[0..1] of string;
function MkR: TR; begin Result[0] := 7; Result[1] := 8; Result[2] := 9; end;
function MkS: TSR; begin Result[0] := Copy('foo', 1, 2); Result[1] := Copy('bar', 1, 2); end;
var m: TM; r: TR; c: TC; p: PM; x: RX; i: Integer; q: array[0..1] of TSR; o: array of TM;
procedure V(a: TR); begin a[0] := 0; Write(a[2], ' '); end;
begin
  for i := 0 to 2 do begin m[1][i] := i; m[2][i] := 10 + i; end;
  m[1] := m[2]; WriteLn(m[1][0], m[1][2]); r[0] := 1; r[1] := 2; r[2] := 3; m[2] := r; WriteLn(m[2][1], m[2, 2]); r := m[1]; WriteLn(r[2]); V(m[1]); WriteLn(m[1][0]);
  m[1] := MkR; WriteLn(m[1][2]); p := @m; p^[2] := p^[1]; WriteLn(m[2][1]); x.m := m; x.m[1] := r; x.m[2] := x.m[1]; WriteLn(x.m[2][0]);
  c[1][0][1] := 'a'; c[1][1][0] := 'b'; c[0] := c[1]; c[1][1][0] := 'c'; c[0][0] := c[0][1]; WriteLn(c[0][0][0], c[0, 0, 1], c[0][1][0], '|', c[1][0][1]);
  x.s[1][0] := 'hello'; x.s[0] := x.s[1]; WriteLn(x.s[0][0]); x.c[1] := 'wxyz'; x.c[0] := x.c[1]; WriteLn(x.c[0]);
  q[1] := MkS; q[1] := MkS; q[0] := q[1]; q[1][0] := 'k'; WriteLn(q[0][0], q[0][1], q[1][0]);
  SetLength(o, 2); o[1] := m; o[1][1] := o[1][2]; o[0][2] := r; WriteLn(o[1][1][0], o[0][2][2]);
end.
