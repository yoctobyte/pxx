program test_same_names_in_two_units;
{$mode objfpc}{$H+}
uses sysutils, qualified_types_a_unit, qualified_types_b_unit;
type
  TD = class(qualified_types_a_unit.TObj) function N: string; override; procedure T; end;
  TE = class(TObj) function N: string; override; end;
  TW = class g: Integer; lim: string; function Who: string; procedure P(nm: Integer); function Length(s: string): Integer; end;
function TD.N: string; begin Result := 'D' + inherited N; end;
function TE.N: string; begin Result := 'E' + inherited N; end;
procedure TD.T; var i2: TIn; begin i2.z := 5; i.z := 6; writeln(i2.z + i.z, K); end;
function TW.Who: string; begin g := 7; qualified_types_b_unit.g := 9; lim := 'L'; Result := 'W' + qualified_types_a_unit.Who + lim + IntToStr(qualified_types_a_unit.lim) + IntToStr(g); end;
function TW.Length(s: string): Integer; begin Result := -System.Length(s); end;
procedure TW.P(nm: Integer); var Wh: string;
  function red: Integer; var g: string; begin g := 'inner'; Result := System.Length(g) + nm; end;
begin Wh := 'v'; writeln(nm, Wh, Self.Who, red, Length('abc')); end;
procedure Sh(g: string);
type TRec = record q: Char; end; TCol = (x1, red);
const lim = 'loc';
var r: TRec; c: TCol; lst: array[TCol] of Integer;
begin r.q := 'q'; c := red; lst[red] := 4; writeln(g, r.q, Ord(c), lim, lst[c], SizeOf(r), Ord(qualified_types_a_unit.red), Ord(qualified_types_b_unit.red), Ord(High(TCol)), qualified_types_b_unit.lim); end;
var ra: qualified_types_a_unit.TRec; rb: qualified_types_b_unit.TRec; r: TRec; c: TCol; ca: qualified_types_a_unit.TCol; d: TD; e: TE; w: TW; aa: qualified_types_a_unit.TArr; ab: TArr; s1: qualified_types_a_unit.TStr; s2: TStr; i: Integer;
begin
  ra.a := 1; rb.b := 'x'; r := rb; r := r + rb; ra := ra + ra; writeln(ra.a, ra.F, rb.F, r.F, r.b); writeln(Who, qualified_types_a_unit.Who, qualified_types_b_unit.Who, lim, qualified_types_a_unit.lim, nm, qualified_types_a_unit.nm, g, qualified_types_a_unit.g, tab[1], qualified_types_a_unit.tab[1]);
  c := red; ca := qualified_types_a_unit.red; writeln(Ord(c), Ord(ca), Ord(green), Ord(white), Ord(qualified_types_a_unit.TCol.red), Ord(TCol.red)); writeln(Ov(1), Ov('s'), Dual('q'), qualified_types_a_unit.Dual('q'));
  d := TD.Create; e := TE.Create; writeln(d.N, e.N, d.K, e.K, qualified_types_a_unit.TObj(d).N, qualified_types_a_unit.TObj.K, TObj.K); d.T; d.Free; e.Free; w := TW.Create; w.P(3); w.Free; Sh('gg'); writeln(g, qualified_types_a_unit.g);
  writeln(SizeOf(aa), SizeOf(ab), Low(ab), High(aa)); s1 := 'abcdefghijk'; s2 := 'abcdefghijk'; writeln(s1, s2, SizeOf(qualified_types_a_unit.TObj.TIn), ' ', SizeOf(TObj.TIn));
  for i in ab do ; for c in TCol do write(Ord(c), ' '); writeln(Low(qualified_types_a_unit.TCol), High(TCol), c);
end.
