{$mode objfpc}{$H+}
program test_short_string_cast_index_in_place;
type TS = string[5]; R = record f: TS; end; P = ^TS;
var s: TS; n: ShortString; r1: R; a: array[0..1] of TS; q: P; h: AnsiString;
begin s := 'abc'; n := 'defg'; r1.f := 'hij'; a[1] := 'klm'; q := @a[1]; h := 'zyx';
TS(s)[1] := '1';  TS(r1.f)[3] := '3'; TS(a[1])[1] := '4'; TS(q^)[2] := '5'; 
WriteLn(s, ' ', n, ' ', r1.f, ' ', a[1], ' ', TS(h)[2], ShortString(h)[3], ShortString(r1.f)[1]);
end.
