{ Inc(Integer(p^)) }
{$mode objfpc}{$H+}
type PN = ^TN; TN = record data: Pointer; end;
var n: PN; v: Integer;
begin New(n); n^.data := GetMem(8); Integer(n^.data^) := 5; v := 3; Inc(Integer(n^.data^), v); Dec(Integer(n^.data^)); Inc(LongInt(n^.data^)); WriteLn(Integer(n^.data^)); Inc(PInteger(n^.data)^, 2); Integer(n^.data^) += 4; WriteLn(Integer(n^.data^)); end.
