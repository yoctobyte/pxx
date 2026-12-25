{ GetEnumName and GetEnumValue of Boolean. }
{$mode objfpc}
uses TypInfo;
begin
  WriteLn(GetEnumName(TypeInfo(Boolean), 1), GetEnumName(TypeInfo(Boolean), 0),
    GetEnumValue(TypeInfo(Boolean), 'true'), GetEnumValue(TypeInfo(Boolean), 'maybe'),
    GetEnumNameCount(TypeInfo(Boolean)));
end.
