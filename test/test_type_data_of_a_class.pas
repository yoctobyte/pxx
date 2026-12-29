program test_type_data_of_a_class;
{$mode objfpc}{$H+}{$M+}
uses typinfo, Classes, SysUtils;
type TP = class(TPersistent) private FA: Integer; published property Age: Integer read FA write FA; end; TQ = class(TP) end; TR = class end;
  IFoo = interface ['{00000001-0002-0003-0405-060708090A0B}'] procedure P; end;
  TE = (ea, eb, ec); TS = set of TE; TDA = array of Integer; TM = procedure(a: Integer; const s: string) of object;
var p: PTypeInfo; d: PTypeData;
begin
  p := TypeInfo(TQ); d := GetTypeData(p);
  WriteLn(d^.UnitName, ' ', d^.ClassType.ClassName, ' ', d^.ParentInfo^.Name, ' ', d^.PropCount, ' ', d^.ClassType = TQ);
  WriteLn(GetTypeData(d^.ParentInfo)^.UnitName, ' ', GetTypeData(GetTypeData(d^.ParentInfo)^.ParentInfo)^.UnitName);
  WriteLn(GetTypeData(TypeInfo(TR))^.ParentInfo^.Name, ' ', GetTypeData(GetTypeData(TypeInfo(TR))^.ParentInfo)^.ParentInfo = nil);
  while p <> nil do begin Write(p^.Name, ' '); p := GetTypeData(p)^.ParentInfo; end; WriteLn;
end.
