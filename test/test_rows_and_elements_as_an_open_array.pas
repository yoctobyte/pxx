{ A row is an array, a fully subscripted element is one value.
  bug-p-a-row-of-a-dynamic-array-is-passed-as-one-value }
{$mode objfpc}{$H+}
type TRow = array[0..2] of LongInt; TA = array of TRow;
  TC = class D: TA; F: array[0..1] of TRow; procedure Q; end;
procedure P(const a: array of LongInt); var i: Integer;
begin Write(Length(a), ':'); for i := 0 to High(a) do Write(a[i], ' '); WriteLn; end;
procedure V(var a: array of LongInt); begin a[0] := a[0] + 100; P(a); end;
procedure TC.Q; begin P(D[1]); P(F[1]); V(D[1]); P(D[1][2]); P(D[1, 2]); end;
var c: TC; d: TA; m: array of array of TRow; n: array[0..1, 0..1] of LongInt; t: array[0..1, 0..1, 1..2] of LongInt; i: Integer;
begin
  c := TC.Create; SetLength(c.D, 2);
  for i := 0 to 2 do begin c.D[1][i] := i + 1; c.F[1][i] := i + 5; end;
  c.Q; d := c.D; P(d[1]); V(d[1]); V(d[1][1]); P(d[1]);
  SetLength(m, 1, 2); m[0][1] := d[1]; P(m[0][1]); P(m[0][1][1]);
  n[1][0] := 4; P(n[1]); P(n[1][0]); P(n[1, 0]); V(n[1]); V(n[1][1]);
  t[1, 1, 2] := 7; P(t[1, 1, 2]); P(t[1][1][2]); P(t[1, 1]);
end.
