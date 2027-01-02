program test_local_types_constants_and_on_variables;
{$mode objfpc}{$H+}
uses names_scope_levels_unit, sysutils;
type
  TKind2 = (kC2, kA2);
  TNum = Byte;
  TMid = class(TBase) procedure Run; override; function Tag: string; override; end;
  TLeaf = class(TMid) Level: Integer; procedure Run; override; function Tag: string; override; class function Cls: string; override; procedure Loc; end;
const Mask = 30; E = 2.5;
var n: TNum; Hidden: Integer = 77;
procedure TMid.Run; begin inherited; V := V * 2; end;
function TMid.Tag: string; begin Result := inherited Tag + '.mid'; end;
procedure TLeaf.Run; begin inherited Run; V := V + 1; Level := Level + 1; end;
function TLeaf.Tag: string; begin Result := inherited + '.leaf'; end;
class function TLeaf.Cls: string; begin Result := inherited Cls + '/' + 'TLeaf'; end;
procedure TLeaf.Loc;
type TNum = Word; TRec = record V, Level: TNum; end; TK = (kB, kX);
const Size = 99; Mask: Integer = 4;
var r: TRec; k: TK;
  procedure In1;
  type TNum = Int64;
  const Size = 98;
  var z: TNum;
  begin z := 1; writeln(SizeOf(z), ' ', SizeOf(TNum), ' ', Size, ' ', Mask, ' ', V, ' ', Level, ' ', Ord(kB), ' ', Ord(kX)); Mask := Mask + 1; end;
begin
  In1; r.V := 70000 and $FFFF; r.Level := 5; k := kX;
  writeln(SizeOf(TNum), ' ', SizeOf(r), ' ', Size, ' ', Mask, ' ', r.V, ' ', Ord(k), ' ', Ord(names_scope_levels_unit.kB), ' ', names_scope_levels_unit.Size, ' ', names_scope_levels_unit.Mask);
  with r do begin V := 1; Level := 2; end; writeln(V, ' ', Level, ' ', r.V, r.Level, ' ', names_scope_levels_unit.Level);
end;
procedure Exc;
var E: Integer;
begin
  E := 5;
  try raise Exception.Create('m1'); except on E: Exception do begin writeln(E.Message); try raise EConvertError.Create('m2'); except on E: EConvertError do writeln(E.Message, ' ', E.ClassName); end; writeln(E.Message); end; end;
  writeln(E); E := E + 1; writeln(E);
  try try raise EAbort.Create('q'); finally E := 50; end; except on EAbort do writeln(E); end;
end;
var l: TLeaf; b: TBase; c: class of TBase;
begin
  n := 255; writeln(SizeOf(n), ' ', SizeOf(names_scope_levels_unit.TNum), ' ', n, ' ', Mask, ' ', names_scope_levels_unit.Mask, ' ', Size, ' ', Hidden, ' ', Ord(kC), ' ', Ord(kC2));
  writeln(Describe(kB), ' ', Peek, ' ', Level);
  l := TLeaf.Create; b := l; b.Run; b.Run; writeln(b.V, ' ', l.Level, ' ', b.Tag, ' ', b.Cls); c := TLeaf; writeln(c.Cls, ' ', TMid.Cls);
  l.Loc; Exc; writeln(E:0:1); l.Free;
end.
