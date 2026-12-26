{ is, as, on, Inc and SetLength with Unit.Name. }
{$mode objfpc}{$H+}
uses SysUtils, Classes;
var o: TObject; l: Classes.TStringList; i: Integer;
begin
  o := Classes.TStringList.Create; WriteLn(o is Classes.TStringList, o is Classes.TStream, o is Classes.TStrings);
  (o as Classes.TStringList).Add('x'); l := o as Classes.TStringList; WriteLn(l.Count);
  try i := StrToInt('q'); except on e: SysUtils.EConvertError do WriteLn(e.ClassName); end;
  try i := StrToInt('q'); except on SysUtils.EConvertError do WriteLn('conv'); end;
  try l := TObject(Classes.TList.Create) as Classes.TStringList; except on SysUtils.EInvalidCast do WriteLn('cast'); end;
  Inc(SysUtils.FormatSettings.CurrencyDecimals); WriteLn(SysUtils.FormatSettings.CurrencyDecimals); SetLength(SysUtils.TrueBoolStrs, 1); SysUtils.TrueBoolStrs[0] := 'ja'; WriteLn(Length(SysUtils.TrueBoolStrs), BoolToStr(True, True), StrToBoolDef('JA', False), StrToBoolDef('true', False), StrToBool('false'), BoolToStr(False, True));
  o.Free;
end.
