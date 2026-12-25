{ The Variants unit: type tests, VarAsType, ranges, dates, type names. }
{$mode objfpc}{$H+}
uses SysUtils, Variants;
var v, w: Variant; i: Integer; u: UnicodeString;
begin
  i := 42; v := i; WriteLn(VarIsOrdinal(v), VarIsFloat(v), VarIsBool(v), VarIsStr(v), VarIsNumeric(v), VarIsType(v, varInteger), VarIsType(v, [varDouble, varInteger]), VarIsType(v, [varString]));
  v := 2.5; WriteLn(VarIsOrdinal(v), VarIsFloat(v), VarIsNumeric(v)); v := True; WriteLn(VarIsOrdinal(v), VarIsBool(v), VarIsNumeric(v)); v := 'x'; WriteLn(VarIsStr(v), VarIsArray(v), VarIsByRef(v), VarIsCustom(v), VarIsError(v), VarIsEmptyParam(v));
  v := i; w := VarAsType(v, varString); WriteLn(VarTypeAsText(VarType(w)), w); w := VarAsType('17', varInteger); WriteLn(VarTypeAsText(VarType(w)), Integer(w) + 1); w := VarAsType(3, varDouble); WriteLn(VarTypeAsText(VarType(w)), Double(w):0:2); w := VarAsType('2.5', varDouble); WriteLn(Double(w):0:2); w := VarAsType(0, varBoolean); WriteLn(VarTypeAsText(VarType(w)), Boolean(w));
  WriteLn(VarInRange(5, 1, 10), VarInRange(11, 1, 10), VarEnsureRange(50, 1, 10), VarEnsureRange(-5, 1, 10), VarEnsureRange(5, 1, 10), VarSameValue(1, 1.0), VarSameValue('a', 'b'));
  u := VarToUnicodeStr(v); WriteLn(u, VarToWideStrDef(Null, 'dflt'), VarToUnicodeStrDef(5, 'd'));
  v := VarFromDateTime(EncodeDate(2020, 2, 3)); WriteLn(FormatDateTime('yyyy-mm-dd', VarToDateTime(v)));
  try VarCheckEmpty(Unassigned); except on E: EVariantError do WriteLn(E.Message); end;
  for i := 0 to 21 do Write(VarTypeAsText(i), ','); WriteLn(VarTypeAsText(varString), VarTypeAsText(varUString), VarTypeAsText(varArray or varInteger), VarTypeAsText(varByRef or varByte), VarTypeAsText(999));
end.
