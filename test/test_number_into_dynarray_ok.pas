program test_number_into_dynarray_ok;
{ The legal neighbours of test_number_into_dynarray_refused: nil, another
  array, a constructor, a function result, a set-literal element list, a raw
  Pointer round-trip, and an element store. All must still compile and answer.
  bug-a-an-integer-assigned-to-a-dynamic-array-compiles-and-becomes-its-handle }
{$mode objfpc}
type TA = array of LongInt;
function Mk(n: LongInt): TA;
begin SetLength(Result, n); Result[0] := n; end;
var
  v, w: TA;
  p: Pointer;
begin
  v := nil; write(Length(v), ' ');
  v := [4, 5, 6]; write(Length(v), ' ');
  w := v; write(w[2], ' ');
  v := Mk(2); write(v[0], ' ');
  v := TA.Create(7, 8); write(v[1], ' ');
  p := Pointer(w); v := TA(p); write(v[0], ' ');
  v[1] := 9; write(v[1]);
  writeln;
end.
