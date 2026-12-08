{ d[i] of a dynamic array of fixed rows, passed to an open-array parameter:
  const, value and var. Before 2026-12-08 the row arrived with Length 0 and
  `a[2]` SEGFAULTED (fpc-testsuite tarray15, CheckArray(v6[0], ...)).
  bug-p-a-row-of-a-dynamic-array-of-rows-passed-as-an-open-array-segfaults }
program test_row_of_a_dynamic_array_of_rows_as_an_open_array;
{$mode objfpc}
type TRow = array[0..2] of LongInt;
procedure V(var a: array of LongInt); begin a[High(a)] := 42; writeln(Length(a), ' ', Low(a), High(a)); end;
procedure P(a: array of LongInt); begin writeln(Length(a), ' ', a[0], a[2]); end;
generic procedure G<T>(a: array of T); begin writeln(Length(a), ' ', a[0], a[2]); end;
var v6: array of array[0..2] of LongInt; w: array of TRow; r: TRow;
begin
  SetLength(v6, 2); v6[1][0] := 4; v6[1][1] := 5; v6[1][2] := 6;
  SetLength(w, 1); w[0][0] := 7; w[0][2] := 9;
  r := v6[1]; P(r);
  P(w[0]);
  P(v6[1]);
  specialize G<LongInt>(v6[1]);
  V(w[0]); writeln(w[0][2], ' ', v6[1][2]);
end.
