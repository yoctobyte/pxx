program test_named_dynamic_array_of_rows_param_and_result;
{ A NAMED dynamic array of fixed rows (TDR = array of TRow) as a parameter
  and as a function result. Before 2026-12-08 both strode ONE ELEMENT per
  row -- `p[1][0]` read `p[0][1]` -- and only a local variable of the type
  was laid out right. As an array element or record field the type is now
  refused (test_dynamic_array_of_rows_as_an_element_refused).
  bug-p-a-fixed-array-of-dynamic-arrays-of-rows-loses-the-row }
{$mode objfpc}
type
  TRow = array[1..3] of LongInt;
  TDR = array of TRow;

procedure P(const p: TDR);
var i, j: Integer;
begin
  for i := 0 to High(p) do for j := 1 to 3 do write(p[i][j], ' ');
  write('| ');
end;

procedure V(var p: TDR);
begin
  SetLength(p, Length(p) + 1);
  p[High(p)][3] := 99; p[High(p)][1] := 77;
end;

function F(n: Integer): TDR;
var i, j: Integer;
begin
  SetLength(Result, n);
  for i := 0 to n - 1 do for j := 1 to 3 do Result[i][j] := i * 10 + j;
end;

var
  d: TDR;
  r: TRow;
begin
  d := F(3);
  P(d);
  V(d);
  P(d);
  r := d[1];
  writeln(Length(d), ' ', r[1], r[3], ' ', d[3][1], ' ', d[3][3]);
end.
