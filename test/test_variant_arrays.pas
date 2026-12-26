{ VarArrayCreate, VarArrayOf, v[i], v[i, j], copies, bounds, typed elements. }
{$mode objfpc}{$H+}
uses {$ifndef PXX}cwstring,{$endif} SysUtils, Variants;
type TR = record V: Variant; end;
var v, w, m, e: Variant; i, j: Integer; r: TR; va: array[0..1] of Variant;
function Mk: Variant; begin Result := VarArrayOf([7, 'seven', 7.5]); end;
procedure Show(const x: Variant); var k: Integer; begin for k := VarArrayLowBound(x, 1) to VarArrayHighBound(x, 1) do Write(VarToStr(x[k]), ' '); WriteLn; end;
begin
  v := VarArrayOf([1, 'two', 3.5, True, Null]); WriteLn(VarIsArray(v), VarArrayDimCount(v), VarArrayLowBound(v, 1), VarArrayHighBound(v, 1)); WriteLn(v[0], v[1], VarIsNull(v[4])); Show(v);
  w := v; w[0] := 99; v[1] := 'zwei'; Show(v); Show(w); v[0] := v[0] + 5; WriteLn(v[0]);
  m := VarArrayCreate([0, 2, 1, 3], varInteger); for i := 0 to 2 do for j := 1 to 3 do m[i, j] := i * 10 + j; WriteLn(m[2, 3], ' ', m[1, 1], ' ', VarArrayDimCount(m), VarArrayHighBound(m, 2), VarArrayLowBound(m, 2)); WriteLn(VarType(m) = varArray or varInteger, VarType(v) = varArray or varVariant);
  e := VarArrayCreate([1, 3], varVariant); e[2] := v; e[3] := 5; WriteLn(VarIsEmpty(e[1]), e[2][1], VarIsArray(e[2]), VarIsArray(e[3]));
  WriteLn(Mk[1]); r.V := Mk; r.V[2] := 8; WriteLn(r.V[2], r.V[0]); va[1] := Mk; WriteLn(va[1][1]); va[1][0] := 'q'; WriteLn(va[1][0]);
  try WriteLn(v[9]); except on x: Exception do WriteLn(x.ClassName); end; try i := 5; w := i; WriteLn(w[0]); except on x: Exception do WriteLn(x.ClassName); end; try WriteLn(v[0, 0]); except on x: Exception do WriteLn(x.ClassName); end;
  v := VarArrayCreate([0, 1], varOleStr); v[0] := 12; WriteLn('[', v[0], '][', v[1], ']'); v := VarArrayCreate([0, 1], varDouble); v[1] := 3; WriteLn(v[0] = 0, ' ', Double(v[1]):0:2); VarArrayRedim(v, 3); v[3] := 1.5; WriteLn(VarArrayHighBound(v, 1), ' ', Double(v[3]):0:2, ' ', Double(v[1]):0:1);
  VarArrayPut(v, 9, [0]); i := VarArrayGet(v, [0]); WriteLn(i); v := Unassigned; WriteLn(VarIsArray(v));
end.
