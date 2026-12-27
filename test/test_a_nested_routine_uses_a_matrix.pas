{ two and three dimensions, strings }
{$mode objfpc}{$H+}
type TM = array[1..3, 0..2] of Integer; TS = array[0..1, 0..1] of string;
procedure P(n: Integer);
var a: TM; b: array[0..1, 1..2, 0..1] of Double; s: TS; i, j: Integer; t: array[1..2] of array[1..2] of Byte;
  procedure Q(k: Integer);
  var u, v: Integer;
    procedure R; begin Inc(a[k][1], 100); s[1, 1] := s[1, 1] + '!'; end;
  begin for u := 1 to 3 do for v := 0 to 2 do a[u, v] := a[u][v] + k; b[1, 2, 1] := b[0][1][0] + k; s[1, 0] := 'x' + s[0, 1]; t[2, 1] := 9; WriteLn(Length(a), High(a[1]), Low(a), SizeOf(a)); if k > 1 then Q(k - 1); R; end;
begin for i := 1 to 3 do for j := 0 to 2 do a[i, j] := i * 10 + j; b[0, 1, 0] := 1.5; b[1, 2, 1] := 0; s[0, 1] := 'q'; s[1, 1] := 'e'; t[2, 1] := 0; Q(n); for i := 1 to 3 do for j := 0 to 2 do Write(a[i, j], ' '); WriteLn(b[1, 2, 1]:0:2, s[1, 0], s[1, 1], t[2, 1]); end;
begin P(2); end.
