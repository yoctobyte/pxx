{ GetPropList allocates. }
{$mode objfpc}{$H+}
uses SysUtils, Classes, Contnrs, Variants, TypInfo;
type
  TColor = (clRed, clGreen, clBlue); TColors = set of TColor;
  {$M+}
  TBase = class(TPersistent) private FName: string; FC: TColor; FCs: TColors; FN: Integer; FD: Double; FOn: TNotifyEvent; FB: Boolean; procedure SetN(v: Integer); published property Name: string read FName write FName; property Color: TColor read FC write FC default clGreen; property Colors: TColors read FCs write FCs; property N: Integer read FN write SetN; property D: Double read FD write FD; property B: Boolean read FB write FB; property OnX: TNotifyEvent read FOn write FOn; end;
  TKid = class(TBase) private FS: TStrings; published property Lines: TStrings read FS write FS; procedure Hit(Sender: TObject); end;
procedure TBase.SetN(v: Integer); begin FN := v * 2; end;
procedure TKid.Hit(Sender: TObject); begin WriteLn('hit ', Sender.ClassName); end;
procedure Dump(o: TObject); var pl: PPropList; n, i: Integer; pi: PPropInfo;
begin n := GetPropList(o, pl); WriteLn(o.ClassName, ' ', n); for i := 0 to n - 1 do begin pi := pl^[i]; Write(pi^.Name, ' = '); case PropType(o, pi^.Name) of tkInteger: WriteLn(GetOrdProp(o, pi)); tkEnumeration, tkBool: WriteLn(GetEnumProp(o, pi)); tkSet: WriteLn(GetSetProp(o, pi, True)); tkAString, tkSString: WriteLn(GetStrProp(o, pi)); tkFloat: WriteLn(GetFloatProp(o, pi):0:2); tkClass: if GetObjectProp(o, pi) = nil then WriteLn('nil') else WriteLn(GetObjectProp(o, pi).ClassName); else WriteLn('-'); end; end; FreeMem(pl); end;
var k: TKid; m: TMethod; ev: TNotifyEvent; v: Variant; os: TObjectStack; oq: TObjectQueue; i: Integer;
begin
  k := TKid.Create; k.FS := TStringList.Create; SetPropValue(k, 'Name', 'joe'); SetOrdProp(k, 'N', 21); SetEnumProp(k, 'Color', 'clBlue'); SetSetProp(k, 'Colors', '[clRed,clBlue]'); SetFloatProp(k, 'D', 1.25); SetPropValue(k, 'B', True); Dump(k);
  m.Data := k; m.Code := k.MethodAddress('Hit'); ev := TNotifyEvent(m); ev(k); WriteLn(k.MethodName(m.Code), IsPublishedProp(k, 'zz'), PropIsType(k, 'Name', tkAString)); v := GetPropValue(k, 'Color'); WriteLn(v); v := GetPropValue(k, 'N') + 0.5; WriteLn(v);
  k.OnX := @k.Hit; m := GetMethodProp(k, 'OnX'); WriteLn(m.Data = Pointer(k)); os := TObjectStack.Create; oq := TObjectQueue.Create; for i := 1 to 3 do begin os.Push(TObject(PtrInt(i))); oq.Push(TObject(PtrInt(i))); end; WriteLn(PtrInt(os.Pop), PtrInt(oq.Pop), os.Count, PtrInt(oq.Peek)); os.Free; oq.Free; k.FS.Free; k.Free;
end.
