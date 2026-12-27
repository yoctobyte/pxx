{ T(Integer(p^)) }
{$mode objfpc}{$H+}
var p: Pointer; i: Integer; procedure T(var x: Integer); begin x := x + 1; end;
procedure O(var x: Word); overload; begin x := x + 1; end;
procedure O(var x: Int64); overload; begin x := x + 10; end;
begin
GetMem(p, 8); Integer(p^) := 5; i := Integer(p^); T(Integer(p^)); T(PInteger(p)^); WriteLn(Integer(p^)); Int64(p^) := 1; O(Word(p^)); O(Int64(p^)); WriteLn(Int64(p^)); Inc(Byte(p^)); Dec(Word(p^), 3); WriteLn(Int64(p^)); end.
