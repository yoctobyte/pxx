{ arrays, sets, pointers, numbers }
{$mode objfpc}
uses Classes, SysUtils;
type TList = array[0..3] of Integer; TComponent = (cA, cB, cC); TStream = Integer; TPersistent = ^Integer; TBits = set of 0..7; TStringList = array of Byte; TFPList = string[5]; TReader = Int64; TCollection = 3..9; Exception = procedure(i: Integer);
procedure Sh(i: Integer); begin Write(i, ';'); end;
var l: TList; c: TComponent; s: TStream; p: TPersistent; b: TBits; sl: TStringList; f: TFPList; r: TReader; col: TCollection; e: Exception;
begin
  l[2] := 7; c := cB; s := 5; p := @s; p^ := 6; b := [1, 3]; SetLength(sl, 4); sl[1] := 9; f := 'abc'; r := 1 shl 40; col := 4; e := @Sh; e(3);
  WriteLn(l[2], Ord(c), s, 3 in b, Length(sl), sl[1], f, r, col, SizeOf(TList), Ord(High(TComponent)), SizeOf(TStream), Low(TCollection), TStream(c), Ord(TComponent(2)));
end.
