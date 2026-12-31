program test_packed_record_set_fields;
{ whole-set operations on set fields at odd addresses }
{$mode objfpc}
type
  TSt = set of Byte;
  TP = packed record a: Byte; s: TSt; b: Byte; r: array[1..2] of TSt; end;
function Cnt(x: TSt): Integer;
var i: Integer;
begin
  Result := 0;
  for i := 0 to 255 do if i in x then Inc(Result);
end;
function Mk(n: Integer): TSt; begin Result := [n, n + 100]; end;
function Both(k: Integer; x: TSt; y: Integer; z: TSt): Integer; begin Result := k + Cnt(x) * 10 + y + Cnt(z) * 100; end;
var p, q: TP; s: TSt; i: Integer; v: array[0..1] of TP;
begin
  FillChar(p, SizeOf(p), 0); i := 2; p.b := 9;
  p.s := [1, 40, 200]; WriteLn(Cnt(p.s), ' ', p.b);
  s := p.s; WriteLn(s = p.s, ' ', p.s <> s, ' ', p.s = [1, 40]);
  s := p.s + [3]; WriteLn(Cnt(s), ' ', p.s <= s, ' ', p.s >= s, ' ', s <= p.s);
  p.s := p.s * [40, 200, 7]; WriteLn(Cnt(p.s), ' ', 40 in p.s, ' ', 1 in p.s);
  p.s := p.s - [40]; p.s := p.s >< [200, 255]; WriteLn(Cnt(p.s), ' ', 255 in p.s);
  p.r[i] := Mk(5); p.r[1] := p.r[i] + [6]; WriteLn(Cnt(p.r[1]), ' ', Cnt(p.r[i]), ' ', p.r[1] = p.r[2]);
  Include(p.r[i], 77); Exclude(p.s, 255); WriteLn(77 in p.r[2], ' ', p.s = []);
  WriteLn(Both(1, p.r[1], 2, p.r[i]), ' ', Both(1, p.s, 2, [1]));
  q := p; q.s := Mk(1); v[1] := q; v[1].s := v[1].s + v[1].r[1]; WriteLn(Cnt(v[1].s), ' ', v[1].b, ' ', v[1].r[2] = p.r[2]);
  with v[1] do begin s := s - r[1]; WriteLn(Cnt(s), ' ', 101 in s); end;
end.
