program test_for_in_over_char_rows; {$mode objfpc}{$H+}
type T1 = array[-1..-1] of Char; T2 = array[0..2] of T1; T3 = array of T2; U1 = array[0..1] of Char; U2 = array[0..2] of U1; B2 = array[0..2] of array[0..1] of Byte;
var i, j, k: Integer;
procedure c0; var b: T3; e: T2; begin setlength(b, 2); for i := 0 to 1 do for j := 0 to 2 do b[i][j][-1] := chr(65 + i * 3 + j); for e in b do for j := 0 to 2 do write(ord(e[j][-1]), ' '); end;
procedure c1; var b: T3; e: T2; begin setlength(b, 2); for i := 0 to 1 do for j := 0 to 2 do b[i][j][-1] := chr(65 + i * 3 + j); e := b[1]; for j := 0 to 2 do write(ord(e[j][-1]), ' '); end;
procedure c2; var b: array of U2; e: U2; begin setlength(b, 2); for i := 0 to 1 do for j := 0 to 2 do for k := 0 to 1 do b[i][j][k] := chr(65 + i * 6 + j * 2 + k); for e in b do for j := 0 to 2 do for k := 0 to 1 do write(ord(e[j][k]), ' '); end;
procedure c3; var b: array of B2; e: B2; begin setlength(b, 2); for i := 0 to 1 do for j := 0 to 2 do for k := 0 to 1 do b[i][j][k] := 65 + i * 6 + j * 2 + k; for e in b do for j := 0 to 2 do for k := 0 to 1 do write(e[j][k], ' '); end;
procedure c4; var b: array[0..1] of U2; e: U2; begin for i := 0 to 1 do for j := 0 to 2 do for k := 0 to 1 do b[i][j][k] := chr(65 + i * 6 + j * 2 + k); for e in b do for j := 0 to 2 do for k := 0 to 1 do write(ord(e[j][k]), ' '); end;
procedure c5; var b: array of U1; e: U1; begin setlength(b, 2); for i := 0 to 1 do for k := 0 to 1 do b[i][k] := chr(65 + i * 2 + k); for e in b do for k := 0 to 1 do write(ord(e[k]), ' '); for e in b do write(e); end;
procedure c6; var b: array[0..1, 0..2] of string; e: array[0..2] of string; r: array of array[0..1, 0..1] of string; s: array[0..1, 0..1] of string; begin setlength(r, 2); r[1][1][0] := 'x' + chr(65); r[1][0][1] := 'y'; s := r[1]; write(s[1][0], s[0][1]); end;
procedure c7; var b: array of T1; e: T1; begin setlength(b, 2); b[0][-1] := 'a'; b[1][-1] := 'b'; for e in b do write(e[-1]); e := b[0]; write(e[-1]); end;
begin c0; writeln; c1; writeln; c2; writeln; c3; writeln; c4; writeln; c5; writeln; c6; writeln; c7; writeln; writeln; end.
