program test_nested_element_lists_into_dynamic_arrays;
{ Three defects met on the way through tarrconstr5, all on master 2026-12-08:
  (1) `sa := [[One], [Two, Three]]` (sa: array of TSet) SEGFAULTED: the whole
      dyn array carries its element kind, tySet, so the assignment took the
      32-byte SET copy into the nil address `sa` held;
  (2) `P([[1, 2], [3]])` against `P(a: array of TLA)` built each row as an
      array of POINTERS (`a[0][1]` printed 0) -- the inner list was retagged
      from the slot's tyPointer kind;
  (3) with `P(a: array of LongInt)` also declared, that call bound the flat
      overload by declaration order.
  bug-a-a-nested-set-literal-assigned-to-a-dynamic-array-of-sets-segfaults }
{$mode objfpc}
type
  TSet = set of (One, Two, Three);
  TSA = array of TSet;
  TSAA = array of TSA;
  TLA = array of LongInt;

procedure Rows(a: array of TLA);
begin write('rows ', Length(a), ':', Length(a[0]), ':', a[0][1], ':', a[1][0], ' '); end;

procedure P(a: array of LongInt); begin write('flat ', Length(a), ' '); end;
procedure P(a: array of TLA); begin write('nested ', Length(a), ':', a[0][1], ' '); end;
procedure Q(a: array of TLA); begin write('nested ', Length(a), ':', a[0][1], ' '); end;
procedure Q(a: array of LongInt); begin write('flat ', Length(a), ' '); end;

procedure CheckSet(aActual, aExpected: array of TSet);
var i: LongInt;
begin
  write('sets ', Length(aActual), ' ');
  for i := Low(aActual) to High(aActual) do
    if aActual[i] <> aExpected[i] then write('DIFF ');
end;
procedure CheckSet(aActual, aExpected: array of TSA);
var i: LongInt;
begin
  write('setrows ', Length(aActual), ' ');
  for i := Low(aActual) to High(aActual) do
    CheckSet(aActual[i], aExpected[i]);
end;

var
  sa: TSA;
  saa: TSAA;
  s1, s2: TSet;
begin
  s1 := [One]; s2 := [Two, Three];
  sa := [s1, s2];            write(Length(sa), ' ', Two in sa[1], ' ');
  sa := [[One], [Two, Three]]; write(Length(sa), ' ', One in sa[0], ' ');
  sa := [[], [Two]];         write(Two in sa[0], ' ');
  sa := [];                  write(Length(sa), ' ');
  saa := [[[Two]], [[One], []]];
  write(Length(saa[1]), ' ', Two in saa[0][0], ' ');
  writeln;
  Rows([[1, 2], [3]]);
  P([[1, 2], [3]]);  P([1, 2]);
  Q([[1, 2], [3]]);  Q([1, 2]);
  writeln;
  saa := [[[]]];
  CheckSet(saa, [[[]]]);
  saa := [[[One]], [[Two], [Three]]];
  CheckSet(saa, [[[One]], [[Two], [Three]]]);
  CheckSet(sa, [[Two]]);
  writeln;
end.
