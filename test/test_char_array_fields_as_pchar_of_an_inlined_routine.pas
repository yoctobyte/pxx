{ a character array field or row for an inlined PChar parameter (-O3) }
{$mode objfpc}{$H+}
type TR = record b: array[0..7] of Char; end;
var r: TR; g: array[0..7] of Char; m: array[0..1, 0..7] of Char;
function Ln(p: PChar): Integer; begin Result := Ord(p[1]); end;
function L2(p: PChar): PChar; begin Result := p + 1; end;
function L3(p: PChar): PChar; begin Result := L2(p) + 1; end;
begin
  r.b := 'four'; g := 'glob'; m[1] := 'mat';
  WriteLn(Ln(g)); WriteLn(L2(g)); WriteLn(L3(g));
  WriteLn(Ln(m[1])); WriteLn(L2(m[1])); WriteLn(L3(m[1]));
  WriteLn(Ln(r.b)); WriteLn(L2(r.b)); WriteLn(L3(r.b));
end.
