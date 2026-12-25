{ F^[i], Obj.F^[i], P^^[i], T(p)^[i]: strides and types. }
{$mode objfpc}{$H+}
type PI = ^Integer; PPI = ^PI; PPPI = ^PPI; TR = record a, b: Integer; end; PR = ^TR; PPR = ^PR; TC = class f: PPI; r: PPR; function G: PPI; virtual; end; TF = function: PPI;
var b: array[0..3] of Integer = (1, 2, 3, 4); x: PI; y: PPI; z: PPPI; q: array[0..2] of TR; u: PR; c: TC; h: TF; v: record p: PPI; end;
function K: PPI; begin K := @x; end; function TC.G: PPI; begin G := @x; end; function KR: PPR; begin KR := @u; end; function K3: PPPI; begin K3 := @z^; end;
begin x := @b; y := @x; z := @y; u := @q; q[2].b := 9; c := TC.Create; c.f := y; c.r := @u; h := @K; v.p := y;
 WriteLn(K^[2], K()^[3], c.G^[1], c.f^[2], c.r^[2].b, KR^[2].b, h()^[3], v.p^[1], PPI(@x)^[2], z^^[3], PPR(@u)^[2].b, (c.G)^[1]); c.f^[1] := 20; K^[2] := 30; WriteLn(b[1], b[2], (K^ + 1)^, K^ + 3 - c.f^); end.
