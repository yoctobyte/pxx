{ Finalize(a[0], n) of fixed rows; GetPropInfo(TypeInfo(T), name) }
{$mode objfpc}{$H+}
uses SysUtils, TypInfo;
type TA = array[0..3] of AnsiString;
  {$M+}TThing = class private FN: Integer; published property Num: Integer read FN write FN; end;{$M-}
var a: array[0..3] of TA; i: Integer;
begin
  for i := 0 to 3 do a[i][3] := StringOfChar('a', i + 1);
  Finalize(a[0], 4);
  for i := 0 to 3 do write(Length(a[i][3]), ' '); WriteLn;
  WriteLn(GetPropInfo(TypeInfo(TThing), 'Num') <> nil);
  WriteLn(GetPropInfo(TThing, 'Num') <> nil);
end.
