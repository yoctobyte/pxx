{ A typed constant of a dynamic array -- inline, named, specialize TArray<T>,
  nil or a list -- reads as fpc 3.2.2 reads it: an initialised writable
  variable. Before 2026-12-08 the inline form was refused (expected [ before of)
  and a TArray one hid the program TArray sweep (unknown type).
  bug-p-a-typed-const-of-an-inline-specialize-tarray-is-an-unknown-type }
program test_typed_const_of_a_dynamic_array;
{$mode objfpc}
type TLA = array of LongInt;
const
  a = 7;
  ce: array of LongInt = nil;
  cf: array of LongInt = (1, 2, 3);
  cg: TLA = (4, 5);
  ch: specialize TArray<LongInt> = (6, 7, 8, 9);
  b = 'x';
  ci: specialize TArray<LongInt> = nil;
var v: specialize TArray<LongInt>;
begin
  writeln(a, ' ', b, ' ', Length(ce), ' ', Length(cf), ' ', cf[2], ' ', Length(cg), ' ', cg[1], ' ', Length(ch), ' ', ch[3], ' ', Length(ci), ' ', Length(v));
  cf[0] := 10; writeln(cf[0]);
end.
