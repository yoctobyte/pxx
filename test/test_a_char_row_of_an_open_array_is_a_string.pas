program test_a_char_row_of_an_open_array_is_a_string; {$mode objfpc}{$H+}
type T = array[1..4] of Char;
procedure o(const x: array of T; i: Integer); var s: string; c: T; begin s := x[i]; c := x[i]; write(s, c, x[i], length(s), x[i] = 'efgh', ' ', x[i] + '!', pos('g', x[i])); end;
procedure v(var x: array of T); begin x[0] := 'zz'; x[1] := x[0]; write(x[1], length(string(x[1]))); end;
procedure w(x: array of T); begin x[0] := 'yyyy'; write(x[0], x[1]); end;
var a: array[2..3] of T;
begin a[2] := 'abcd'; a[3] := 'efgh'; o(a, 1); w(a); write(a[2]); v(a); writeln(a[3][1], ord(a[3][4])); end.
