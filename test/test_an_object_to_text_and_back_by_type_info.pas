{ Everyday program. }
{$mode delphi}{$H+}
uses SysUtils, Variants, Classes, TypInfo;
type
  TPriority = (prLow, prMid, prHigh); TTags = set of TPriority;
  TTask = class(TPersistent) private FName: string; FPrio: TPriority; FTags: TTags; FCost: Double; FDone: Boolean; FCount: Integer; procedure SetCount(v: Integer); published property Name: string read FName write FName; property Prio: TPriority read FPrio write FPrio default prMid; property Tags: TTags read FTags write FTags; property Cost: Double read FCost write FCost; property Done: Boolean read FDone write FDone; property Count: Integer read FCount write SetCount; end;
procedure TTask.SetCount(v: Integer); begin FCount := v * 2; end;
function ToText(o: TPersistent): string; var l: PPropList; n, i: Integer; begin Result := ''; n := GetPropList(o.ClassInfo, l); try for i := 0 to n - 1 do begin Result := Result + l[i].Name + ':' + l[i].PropType^.Name + '='; case l[i].PropType^.Kind of tkInteger: Result := Result + IntToStr(GetOrdProp(o, l[i])); tkEnumeration, tkBool: Result := Result + GetEnumProp(o, l[i]); tkSet: Result := Result + GetSetProp(o, l[i], True); tkFloat: Result := Result + FormatFloat('0.0', GetFloatProp(o, l[i])); tkAString, tkUString, tkLString: Result := Result + QuotedStr(GetStrProp(o, l[i])); end; Result := Result + ' '; end; finally FreeMem(l); end; end;
procedure FromText(o: TPersistent; const s: string); var part: string; p: Integer; pi: PPropInfo; k, v: string; begin for part in s.Split([';']) do begin p := Pos('=', part); k := Trim(Copy(part, 1, p - 1)); v := Trim(Copy(part, p + 1, MaxInt)); pi := GetPropInfo(o.ClassType, k); if pi = nil then begin WriteLn('no ', k); Continue; end; case PropType(o, k) of tkInteger: SetOrdProp(o, pi, StrToInt(v)); tkEnumeration: SetEnumProp(o, pi, v); tkBool: SetOrdProp(o, pi, Ord(StrToBool(v))); tkSet: SetSetProp(o, pi, v); tkFloat: SetFloatProp(o, pi, StrToFloat(v)); else SetStrProp(o, pi, v); end; end; end;
var t: TTask;
begin
  t := TTask.Create; FromText(t, 'name=Build it; prio=prHigh; tags=[prLow,prHigh]; cost=2.5; done=True; count=21; zork=1'); WriteLn(ToText(t)); WriteLn(GetPropValue(t, 'Count'), ' ', GetPropValue(t, 'Prio'), ' ', IsPublishedProp(t, 'cost')); SetPropValue(t, 'Name', 'x'); SetPropValue(t, 'Prio', 'prLow'); WriteLn(t.Name, Ord(t.Prio)); t.Free;
end.
