{ A dynamic array of fixed ROWS initialised from a nested element list at its
  declaration -- fpc-testsuite tarray15's line 36. Global and routine-local,
  a row with a non-zero low bound, a float row, and the copy is a copy: the
  rows can be changed without touching a second initialised array.
  Output is fpc 3.2.2's.
  bug-a-a-static-array-assigned-to-a-dynamic-array-stores-its-address }
program dyn_array_of_rows_from_an_element_list;
{$mode objfpc}
type
  TRow = array[1..3] of LongInt;
var
  v6: array of array[0..2] of LongInt = ((1, 2, 3), (4, 5, 6));
  w: array of TRow = ((7, 8, 9), (10, 11, 12), (13, 14, 15));
  f: array of array[0..1] of Double = ((0.5, 1.5));
  i, j: Integer;

procedure Local;
var
  l: array of array[0..1] of Int64 = ((100, 200), (300, 400));
  m: array of array[0..1] of Int64 = ((100, 200), (300, 400));
  k: Integer;
begin
  l[1][0] := -1;
  write('local ', Length(l), ':');
  for k := 0 to High(l) do write(' ', l[k][0], ' ', l[k][1]);
  writeln(' | m ', m[1][0]);
end;

begin
  write('v6 ', Length(v6), ':');
  for i := 0 to High(v6) do for j := 0 to 2 do write(' ', v6[i][j]);
  writeln;
  write('w ', Length(w), ':');
  for i := 0 to High(w) do for j := 1 to 3 do write(' ', w[i][j]);
  writeln;
  writeln('f ', Length(f), ': ', f[0][0]:0:1, ' ', f[0][1]:0:1);
  Local;
  Local;
end.
