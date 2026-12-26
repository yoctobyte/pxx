{ GetTypeData(TypeInfo(TEnum)): MinValue, MaxValue, OrdType, also of a published property. }
{$mode objfpc}{$H+}
uses TypInfo, SysUtils, Classes;
type TColor = (cRed, cBlue, cG); TP = (pa, pb);
TC = class(TPersistent) private FC: TColor; FP: TP; FB: Boolean; published property C: TColor read FC write FC; property P: TP read FP write FP; property B: Boolean read FB write FB; end;
procedure Show(t: PTypeInfo); var p: PTypeData; i: Integer; begin p := GetTypeData(t); Write(t^.Name, ' ', p^.MinValue, '..', p^.MaxValue, ' ', Ord(p^.OrdType)); if p^.MinValue >= 0 then for i := p^.MinValue to p^.MaxValue do Write(' ', GetEnumName(t, i)); WriteLn; end;
var o: TC; i: Integer; l: PPropList;
begin Show(TypeInfo(TColor)); Show(TypeInfo(TP)); o := TC.Create; 
for i := 0 to GetPropList(PTypeInfo(o.ClassInfo), l) - 1 do Show(l^[i]^.PropType);
WriteLn(GetEnumValue(TypeInfo(TColor), 'cG'), ' ', GetEnumProp(o, 'C'), ' ', GetTypeData(TypeInfo(TColor))^.MaxValue.ToString); end.
