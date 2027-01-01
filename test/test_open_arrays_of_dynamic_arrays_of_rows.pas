program test_open_arrays_of_dynamic_arrays_of_rows; {$mode objfpc}{$H+}
type T1 = array[5..7] of SmallInt; T2 = array of T1; T3 = array of T2; F3 = array[1..2] of T2; 
 TO1 = class procedure m(const x: array of T2); virtual; abstract; end; TO2 = class(TO1) procedure m(const x: array of T2); override; end;
 TP = procedure(x: array of T2);
procedure s(const x: T1); begin write(x[5], x[6], x[7], ' '); end;
procedure sd(const x: T2); var i: Integer; begin write(length(x), ':'); for i := 0 to high(x) do s(x[i]); end;
procedure o(const x: array of T2); var i, j: Integer; begin for i := 0 to high(x) do begin sd(x[i]); for j := 0 to high(x[i]) do write(x[i][j][6], ','); end; end;
procedure v(x: array of T2); begin x[0] := x[1]; if length(x[0]) > 1 then x[0][1][7] := 9; x[1] := nil; o(x); end;
procedure w(var x: array of T2); begin setlength(x[0], 1); x[0][0] := x[1][1]; x[0][0][5] := 8; end;
procedure TO2.m(const x: array of T2); begin o(x); end;
procedure fl(out x: T2; n: Integer); var i, j: Integer; begin setlength(x, 2); for i := 0 to 1 do for j := 5 to 7 do x[i][j] := n + i * 3 + j - 5; end;
var a: T3; b: F3; c: T2; c1: TO1; p: TP;
procedure f; begin setlength(a, 2); fl(a[0], 0); fl(a[1], 1); fl(b[1], 2); fl(b[2], 3); fl(c, 1); c1 := TO2.Create; p := @v; end;
procedure c0; begin o(a); o(b); end;
procedure c2; begin v(a); o(a); v(b); o(b); end;
procedure c3; begin w(a); o(a); w(b); o(b); end;
procedure c4; begin c1.m(a); p(b); o(b); end;
procedure c5; begin o([c, a[1]]); o([c]); end;
begin f; c0; writeln; c2; writeln; c3; writeln; c4; writeln; c5; writeln; writeln; end.
