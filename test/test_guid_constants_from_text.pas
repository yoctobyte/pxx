{ const X: TGUID with the text of a GUID, in arrays and records; [SID] as a GUID of an interface. }
program gu1;
{$mode objfpc}{$H+}
uses SysUtils;
const
  SID = '{11111111-2222-3333-4444-555555555556}';
  GA: TGUID = '{00020400-0000-0000-C000-000000000046}';
  GB: TGUID = SID;
  GArr: array[0..1] of TGUID = ('{00000001-0002-0003-0405-060708090A0B}', '{11111111-2222-3333-4444-555555555556}');
type
  TEntry = record Id: TGUID; Name: string; end;
  IFoo = interface [SID] procedure P; end;
const
  Tab: array[0..1] of TEntry = ((Id: '{00000001-0002-0003-0405-060708090A0B}'; Name: 'one'), (Id: SID; Name: 'two'));
var
  V: TGUID = '{AABBCCDD-EEFF-0011-2233-445566778899}';
  G: TGUID; I: Integer;
procedure Loc;
const L: TGUID = '{00000001-0000-0000-C000-000000000046}';
var X: TGUID;
begin
  X := L; WriteLn(GUIDToString(X), GUIDToString(L));
end;
begin
  WriteLn(GUIDToString(GA), GA.D4[0], GA.D1);
  WriteLn(GUIDToString(GB), IsEqualGUID(GB, IFoo));
  for I := 0 to 1 do WriteLn(GUIDToString(GArr[I]), GUIDToString(Tab[I].Id), Tab[I].Name);
  WriteLn(GUIDToString(V)); Loc;
end.
