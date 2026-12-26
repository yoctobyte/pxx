{ Interfaces, distinct types, TDateTime, NativeInt. }
{$mode objfpc}{$H+}
uses SysUtils, TypInfo;
type IA = interface ['{00000000-0000-0000-0000-0000000000A2}'] end; TS2 = type string; TD2 = type Double; TI3 = type Integer;

procedure P(p: PTypeInfo); begin WriteLn(p^.Name, ' ', p^.Kind, ' ', GetEnumName(TypeInfo(TTypeKind), Ord(p^.Kind)), ' ', p^.Kind in [tkInteger, tkInt64]); end;
begin
  P(TypeInfo(IA));  P(TypeInfo(TS2)); P(TypeInfo(TD2)); P(TypeInfo(TI3)); P(TypeInfo(TDateTime)); P(TypeInfo(TDate)); P(TypeInfo(NativeInt)); P(TypeInfo(PtrUInt)); P(TypeInfo(Integer)); P(TypeInfo(TObject));
  WriteLn(TypeInfo(TDateTime) = TypeInfo(Double), TypeInfo(NativeInt) = TypeInfo(Int64), TypeInfo(LongInt) = TypeInfo(Integer), TypeInfo(TD2) = TypeInfo(Double), GetTypeData(TypeInfo(TDateTime))^.FloatType = ftDouble);
  case PTypeInfo(TypeInfo(Integer))^.Kind of tkInteger: WriteLn('int'); else WriteLn('other'); end;
end.
