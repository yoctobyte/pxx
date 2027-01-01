program test_nested_routines_keep_the_type_of_a_captured_variable; {$mode objfpc}{$H+}
type TE = (ea, eb, ec); TS = set of TE; R2 = array[5..6] of Integer; R3 = array[5..6] of string; RR = array[0..1, 3..4] of Integer; S7 = string[7]; D = array of Integer; 
 A3 = array[1..3] of R2; PR2 = ^R2; AE = array[TE] of S7; DDD = array of array of Integer; PA = array[0..1] of PR2; AS1 = array[1..2] of TS;
procedure c0; var d: array of R2; procedure n; begin setlength(d, 2); d[1][5] := 7; d[1][6] := 8; d[0] := d[1]; end; begin n; write(d[1][5], d[0][6], length(d)); end;
procedure c1; var d: array of R3; procedure n; begin setlength(d, 2); d[1][5] := 'x'; d[1][6] := 'yz'; d[0] := d[1]; end; begin n; write(d[1][5], d[0][6], length(d)); end;
procedure c2; var d: array of RR; procedure n; begin setlength(d, 2); d[1][0, 4] := 7; d[1][1][3] := 8; d[0] := d[1]; end; begin n; write(d[0][0][4], d[0][1, 3], sizeof(d[0])); end;
procedure c3; var s: S7; procedure n; begin s := s + 'abcdefgh'; end; begin s := 'q'; n; write(s, length(s)); end;
procedure c4; var a: AE; e: TE; procedure n; var x: TE; begin for x := low(a) to high(a) do a[x] := 'abcdefghij'; a[eb] := 'z'; end; begin n; for e in TE do write(a[e], ','); end;
procedure c5; var a: A3; procedure n; begin a[2][6] := 5; a[3] := a[2]; write(high(a), high(a[1]), sizeof(a), sizeof(a[1])); end; begin n; write(a[3, 6]); end;
procedure c6; var a: DDD; procedure n; begin setlength(a, 2, 3); a[1][2] := 5; a[0] := a[1]; write(high(a), high(a[1])); end; begin n; write(a[0, 2]); end;
procedure c7; var a: PA; r: R2; procedure n; begin a[1] := @r; a[1]^[6] := 9; end; begin n; write(r[6]); end;
procedure c8; var a: AS1; e: TE; procedure n; begin a[1] := [ea, ec]; include(a[2], eb); end; begin a[2] := []; n; for e in TE do write(e in a[1], e in a[2]); end;
procedure c9; var e: TE; s: TS; procedure n; begin e := ec; s := [eb]; write(e, ord(high(e))); end; begin n; write(e, eb in s); end;
procedure c10; var a: array[1..2] of array of R2; procedure n; begin setlength(a[1], 2); a[1][1][6] := 4; a[2] := a[1]; end; begin n; write(a[2][1][6], length(a[2])); end;
procedure c11; var w: array[1..3] of string[5]; procedure n; begin w[2] := 'abcdefg'; w[3] := w[2] + 'x'; w[1] := ''; end; begin n; write(w[1], w[2], w[3]); end;
procedure c12; var d: array of string[5]; procedure n; begin setlength(d, 3); d[1] := 'abcdefg'; d[2] := 'u'; insert('klmnopq', d, 1); end; begin n; write(d[1], d[2], d[3], length(d)); end;
procedure c13; var e: array[1..2] of TE; d: array of TE; procedure n; begin e[1] := ec; setlength(d, 1); d[0] := eb; write(e[1], d[0]); end; begin n; end;
begin c0; writeln; c1; writeln; c2; writeln; c3; writeln; c4; writeln; c5; writeln; c6; writeln; c7; writeln; c8; writeln; c9; writeln; c10; writeln; c11; writeln; c12; writeln; c13; writeln; writeln; end.
