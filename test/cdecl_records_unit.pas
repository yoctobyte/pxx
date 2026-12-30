unit cdecl_records_unit;
{$mode objfpc}{$H+}
interface
type
  TBig = record a, b, c, d: Int64; end;
  TPt = record x, y: Single; end;
  TCol = packed record r, g, b, a: Byte; end;
  TMix = record n: LongInt; p: TPt; v: array[0..2] of Word; end;
  TMan = record s: string; n: LongInt; end;
  TOp = function(b: TBig; p: TPt; c: TCol; m: TMix; d: Double): Double; cdecl;
function UseAll(b: TBig; p: TPt; c: TCol; m: TMix; d: Double): Double; cdecl;
function Early(p: TPt; b: TBig): Double;
function MakePt(x, y: Single): TPt; cdecl;
function Man(m: TMan; k: LongInt): string; cdecl;
implementation
function Early(p: TPt; b: TBig): Double;
var c: TCol; m: TMix;
begin
  c.r := 1; c.g := 2; c.b := 3; c.a := 4; m.n := 5; m.p := p; m.v[0] := 6; m.v[1] := 7; m.v[2] := 8;
  Result := UseAll(b, p, c, m, 0.5);
end;
function UseAll(b: TBig; p: TPt; c: TCol; m: TMix; d: Double): Double; cdecl;
begin
  Result := b.a + b.d * 2 + p.x + p.y * 3 + c.r + c.a * 4 + m.n + m.p.y + m.v[2] * 5 + d;
  b.a := 0; b.d := 0; p.x := 0; c.r := 0; m.n := 0; m.v[2] := 0;
end;
function MakePt(x, y: Single): TPt; cdecl;
begin Result.x := x; Result.y := y; end;
function Man(m: TMan; k: LongInt): string; cdecl;
begin m.s := m.s + '!'; Result := m.s + Chr(48 + k + m.n); end;
end.
