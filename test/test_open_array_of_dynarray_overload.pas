program test_open_array_of_dynarray_overload;
{ `P(a: array of LongInt)` and `P(a: array of TLA)` (TLA = array of LongInt)
  are two overloads in fpc. pxx made them ONE row -- an open array's element
  kind is LongInt either way, and the element's dynamism was not compared --
  so it warned "duplicate definition", the later body won, and `P([1, 2])`
  ran the nested body. Both declaration orders, because an exact-phase tie
  resolves by declaration order and one order alone can look fixed.
  tarrconstr5;
  bug-p-an-open-array-of-a-dynamic-array-and-an-open-array-of-its-element-are-one-signature }
{$mode objfpc}
type
  TLA = array of LongInt;
  TLAA = array of TLA;
  TSet = set of (One, Two, Three);
  TSetArray = array of TSet;

procedure P(a: array of LongInt); begin write('flat ', Length(a), ' '); end;
procedure P(a: array of TLA); begin write('nested ', Length(a), ':', Length(a[0]), ' '); end;

procedure Q(a: array of TLA); begin write('nested ', Length(a), ':', Length(a[0]), ' '); end;
procedure Q(a: array of LongInt); begin write('flat ', Length(a), ' '); end;

procedure S(a: array of TSet); begin write('sets ', Length(a), ' '); end;
procedure S(a: array of TSetArray); begin write('setrows ', Length(a), ':', Length(a[0]), ' '); end;

var
  x, y: TLA;
  m: TLAA;
  sa: TSetArray;
begin
  SetLength(x, 3); SetLength(y, 1);
  m := [x, y, x];
  SetLength(sa, 2); sa[0] := [One]; sa[1] := [Two, Three];
  P([1, 2]);  P([x, y]);  P(x);  P(m);  writeln;
  Q([1, 2]);  Q([x, y]);  Q(x);  Q(m);  writeln;
  S([[One]]);  S([sa]);  S(sa);  writeln;
end.
