{$mode objfpc}{$H+}
type TI = record x, y: Integer; end; TR = packed record a: Byte; i: TI; s: string; e: array[0..2] of Word; end;
var g: TR; gy: Integer absolute g.i.y; gx: Integer absolute g.i.x; gz: Integer absolute g.i.x; ge: array[0..5] of Byte absolute g.e; gi: TI absolute g.i;
function P(n: Integer): Integer;
var l: TR; ly: Integer absolute l.i.y; ls: string absolute l.s;
begin
  l.i.y := n; for n := 1 to 5 do begin Inc(ly, n); l.i.y := l.i.y * 2; end; ls := 'ab'; l.s := l.s + 'c'; Result := ly + Length(ls);
end;
procedure Q(r: TI); var ry: Integer absolute r.y; begin ry := ry + 1; WriteLn(r.y, ' ', ry); r.y := 50; WriteLn(ry); end;
var p2: TI;
begin
  gy := 7; gx := 5; WriteLn(g.i.x, g.i.y, gz, gi.y); g.e[1] := $0203; WriteLn(ge[2], ge[3]); gi.x := 9; WriteLn(gx); WriteLn(P(1), ' ', P(2)); p2.x := 1; p2.y := 2; Q(p2); WriteLn(p2.y);
end.
