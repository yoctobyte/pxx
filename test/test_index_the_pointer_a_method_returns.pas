{$mode objfpc}{$H+}
type PI = ^Word; PA = ^AnsiString; TC = class A: Word; function M: PI; function N: PA; function K(i: Integer): PI; end;
var c: TC; w: array[0..3] of Word = (10, 11, 12, 13); s: array[0..2] of AnsiString = ('p', 'q', 'r');
function TC.M: PI; begin Result := @w[0]; end; function TC.N: PA; begin Result := @s[0]; end; function TC.K(i: Integer): PI; begin Result := @w[i]; end;
begin c := TC.Create; WriteLn(c.M[2]); WriteLn(c.M()[2]); WriteLn(c.N()[2]); WriteLn(c.N[2]); WriteLn(c.K(1)[2]); c.M[3] := 77; WriteLn(w[3]); c.N[1] := 'new'; WriteLn(s[1]); WriteLn(c.M^, c.N^); end.
