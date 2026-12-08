program test_dynamic_array_of_rows_as_an_element_refused;
{ A named dynamic array of fixed rows as a FIXED ARRAY'S ELEMENT is refused
  with a named diagnostic: before 2026-12-08 it compiled and `x[1][1][1]` read
  `x[1][0][2]` (rows one element apart) and SetLength under-allocated.
  bug-p-a-fixed-array-of-dynamic-arrays-of-rows-loses-the-row }
{$mode objfpc}
type
  TRow = array[0..2] of LongInt;
  TDR = array of TRow;
var
  x: array[0..1] of TDR;
begin
  SetLength(x[1], 3);
  x[1][1][0] := 5;
  writeln(x[1][0][1]);
end.
