program test_routine_local_typed_const_of_a_dynamic_array;
{ A routine-local typed constant of a dynamic array is STATIC in fpc 3.2.2:
  growth in one call is seen by the next. pxx refused the declaration
  (`expected '[' before 'of'`) until 2026-12-08.
  bug-p-a-routine-local-typed-const-of-a-dynamic-array-is-refused }
{$mode objfpc}
type TLA = array of LongInt;
procedure P;
const c: array of LongInt = (1, 2);
      d: TLA = nil;
      k: Integer = 0;
      e: array of string = ('a', 'bc');
begin
  Inc(k);
  write(Length(c), ':', c[High(c)], ':', Length(d), ':', k, ':', e[High(e)], ' ');
  SetLength(c, Length(c) + 1); c[High(c)] := 9 + k;
  SetLength(d, Length(d) + 2);
  SetLength(e, Length(e) + 1); e[High(e)] := e[High(e) - 1] + '!';
end;
function Q: LongInt;
const bq: array of Byte = (5, 6, 7);
begin Result := bq[2]; bq[2] := bq[2] * 2; end;
procedure G;
const t: specialize TArray<LongInt> = (3);
begin write(Length(t), ':', t[High(t)], ' '); SetLength(t, Length(t) + 1); t[High(t)] := 30; end;
begin P; P; P; write(Q, ' ', Q, ' '); G; G; writeln; end.
