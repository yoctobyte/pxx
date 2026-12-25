{ Order, filter, sorting. }
{$mode objfpc}{$H+}
uses TypInfo, Classes;
type {$M+} TP = class private F: Integer; published property Z: Integer read F; property A: Integer read F; end; TQ = class(TP) private S: string; published property M: string read S; property B: Integer read F; end;
procedure L(const h: string; p: PPropList; n: Integer); var i: Integer; begin Write(h, n); for i := 0 to n - 1 do Write(' ', p^[i]^.Name); WriteLn; end;
var q: TQ; p: PPropList; n: Integer; ti: PTypeInfo; i: PPropInfo; c: TClass;
begin q := TQ.Create; q.F := 5; q.S := 'x'; n := GetPropList(q, p); L('obj ', p, n); FreeMem(p); n := GetPropList(TQ, p); L('cls ', p, n); FreeMem(p); ti := TypeInfo(TQ); n := GetPropList(ti, p); L('ti ', p, n); FreeMem(p);
 ti := PTypeInfo(q.ClassInfo); WriteLn(ti^.Name, ti^.Kind = tkClass, ti = TypeInfo(TQ)); n := GetTypeData(ti)^.PropCount; WriteLn(n); GetMem(p, n * SizeOf(Pointer)); GetPropInfos(ti, p); L('infos ', p, n); n := GetPropList(ti, [tkInteger], p); L('int ', p, n); n := GetPropList(ti, tkAny, p); L('any ', p, n); n := GetPropList(ti, tkProperties, p, False); L('uns ', p, n); FreeMem(p);
 i := GetPropInfo(ti, 'z'); WriteLn(i^.Name, GetOrdProp(q, i)); c := TQ; i := GetPropInfo(c, 'm'); WriteLn(i^.Name, GetStrProp(q, i)); i := GetPropInfo(TQ, 'b'); WriteLn(i^.Name); i := GetPropInfo(q, 'q'); WriteLn(i = nil); WriteLn(IsPublishedProp(TQ, 'A'), PropType(TQ, 'M') = tkAString); q.Free; end.
