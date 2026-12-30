program test_copy_a_row_of_short_strings;
type T7 = array[1..2] of string[10]; M7 = array[1..3] of T7; TS = array[1..2] of string; MS = array[1..3] of ShortString; MM = array[1..3] of MS;
var n: M7; k: MM; b: T7;
begin n[2][1] := 'c'; n[2][2] := 'd'; n[1] := n[2]; writeln(n[1][1], n[1][2]); b := n[2]; n[3] := b; writeln(n[3][1], n[3][2]); k[2][3] := 'z'; k[1] := k[2]; writeln(k[1][3]); end.
