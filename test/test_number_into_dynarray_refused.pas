program test_number_into_dynarray_refused;
{ SIX stores of a number into a dynamic array. Each compiled before
  2026-12-07 and stored the number as the array's HANDLE, so Length read
  below a tiny address and the program died. fpc 3.2.2 refuses `v := 5`,
  `v := i`, `v := d` and `v := true` (Incompatible types) and has no comma
  operator for the last two -- in pxx `(1, 2)` is the integer 2. The row
  counts the refusals, so a shape that slips back to a silent accept goes red.
  bug-a-an-integer-assigned-to-a-dynamic-array-compiles-and-becomes-its-handle }
{$mode objfpc}
var
  v: array of LongInt;
  rows: array of array[0..1] of LongInt;
  b: array of Boolean;
  fa: array of Double;
  i: LongInt;
  d: Double;
begin
  i := 3; d := 1.5;
  v := 5;
  v := i;
  fa := d;
  b := true;
  v := (1, 2);
  rows := ((1, 2));
end.
