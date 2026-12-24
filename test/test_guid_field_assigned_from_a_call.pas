{$mode objfpc}{$H+}
type TR = record a: LongWord; b: Word; end;
var g0: TGUID;
function G1(x: Integer): Int64; begin Result := x; end;
procedure P1; var g: TGUID; begin g.D1 := G1(1); WriteLn(g.D1); end;
procedure P2(out r: TR); begin r.a := G1(2); end;
procedure P3(out g: TGUID); begin g.D1 := G1(3); end;
var r: TR;
begin P1; P2(r); P3(g0); WriteLn(r.a, g0.D1); end.
