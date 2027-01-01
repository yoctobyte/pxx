program test_insert_converts_its_value; {$mode objfpc}{$H+}
uses variants;
type E = (ea, eb); S = set of E; S5 = string[5]; F2 = array[0..1] of Double;
var v: Variant; n: Integer; q: string;
function two: Integer; begin two := 2; end;
procedure c0; var a: array of Double; begin insert(5, a, 0); insert(n, a, 0); insert(v, a, 1); insert(2.5, a, 9); write(a[0]:4:1, a[1]:4:1, a[2]:4:1, a[3]:4:1); end;
procedure c1; var a: array of Single; begin insert(5, a, 0); insert(n, a, 0); insert(two, a, 1); write(a[0]:4:1, a[1]:4:1, a[2]:4:1); end;
procedure c2; var a: array of Integer; begin insert(v, a, 0); insert(n, a, 0); insert(two, a, 1); write(a[0], a[1], a[2]); end;
procedure c3; var a: array of Int64; b: array of Byte; begin insert(-3, a, 0); insert(n, a, 0); insert(two, b, 0); insert(200, b, 0); write(a[0], a[1], b[0], b[1]); end;
procedure c4; var a: array of string; begin insert('c', a, 0); insert(q, a, 0); insert(q + 'x', a, 1); insert(q[1], a, 0); insert(v, a, 0); write(a[0], a[1], a[2], a[3], a[4]); end;
procedure c5; var a: array of S5; begin insert('c', a, 0); insert(q + 'abcdef', a, 0); insert(q[1], a, 0); write(a[0], '|', a[1], '|', a[2]); end;
procedure c6; var a: array of S; x: S; begin x := [ea]; insert(x, a, 0); x := [ea, eb]; insert(x, a, 0); write(eb in a[0], eb in a[1]); end;
procedure c7; var a: array of Char; b: array of Boolean; c: array of Currency; t: Boolean; begin insert('x', a, 0); insert(q[1], a, 1); t := n > 1; insert(t, b, 0); insert(1.25, c, 0); write(a[0], a[1], b[0], c[0]:5:2); end;
procedure c8; var a: array of F2; x: F2; begin x[0] := 1; x[1] := 2; insert(x, a, 0); x[1] := 3; insert(x, a, 0); insert(a[0], a, 2); write(a[0][1]:3:1, a[1][1]:3:1, a[2][1]:3:1); end;
procedure all; begin c0; c1; c2; c3; c4; c5; c6; c7; c8; end;
var h: PtrUInt; i: Integer;
begin v := 7; n := 3; q := 'q'; q := q + 'r'; c0; writeln; c1; writeln; c2; writeln; c3; writeln; c4; writeln; c5; writeln; c6; writeln; c7; writeln; c8; writeln; begin all; h := getheapstatus.totalallocated; for i := 1 to 9 do all; write(getheapstatus.totalallocated - h); end; writeln; writeln; end.
