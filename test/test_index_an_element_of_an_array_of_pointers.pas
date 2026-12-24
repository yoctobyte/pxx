{$mode objfpc}{$H+}
type PI = ^Integer; PA = ^AnsiString; S8 = string[8]; P8 = ^S8; TR = record G: array[0..1] of PI; H: array[0..1] of PA; K: array[0..1] of P8; end;
var r: TR; i: array[0..2] of Integer = (1, 2, 3); s: array[0..2] of AnsiString = ('p', 'q', 'r'); b: array[0..2] of S8 = ('x', 'yy', 'zzz'); g: array[0..1] of P8; h: array[0..1] of PA;
function FI: PI; begin Result := @i[0]; end;
function FA: PA; begin Result := @s[0]; end;
function F8: P8; begin Result := @b[0]; end;
begin
  r.G[1] := @i[0]; r.H[1] := @s[0]; r.K[1] := @b[0]; g[1] := @b[0]; h[1] := @s[0];
  WriteLn(r.G[1][2]); WriteLn(h[1][2]); WriteLn(r.H[1][2]); WriteLn(FI[2]); WriteLn(FA[2]); WriteLn(F8()[2]); WriteLn(F8[1]);
  WriteLn(g[1][2]); WriteLn(r.K[1][2]); WriteLn((F8 + 2)^); g[1][1] := 'new'; WriteLn(b[1], Length(g[1][2]));
end.
