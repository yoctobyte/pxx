program test_insert_an_array_that_is_no_variable; {$mode objfpc}{$H+}
{ Insert took the address of such an array as one element. }
type IA = array of Integer; IAA = array of IA; R = record a: IA; end; SA = array of string;
var q, r1: IAA; v: R; w: IA; i: Integer; s: SA; ss: array of SA; function f: IA; begin f := q[0]; end; procedure d(const x: IA); var i: Integer; begin for i := 0 to high(x) do write(x[i], ' '); write('| '); end;
begin setlength(q, 1, 2); setlength(r1, 1, 2); q[0][0] := 1; q[0][1] := 2; r1[0][0] := 8; r1[0][1] := 9; insert(q[0], r1[0], 1); d(r1[0]); setlength(v.a, 1); v.a[0] := 5; insert(v.a, r1[0], 0); d(r1[0]); insert(f, w, 0); d(w); insert(q[0], w, 1); d(w); insert(copy(w, 0, 2), w, 2); d(w); insert(v.a, v.a, 0); d(v.a); insert(f(), q, 0); writeln(length(q)); setlength(ss, 1, 1); ss[0][0] := 'x'; insert(ss[0], s, 0); insert(ss[0], s, 0); writeln(length(s), s[0], s[1]); end.
