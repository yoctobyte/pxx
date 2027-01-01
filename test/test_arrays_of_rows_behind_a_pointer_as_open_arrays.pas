program test_arrays_of_rows_behind_a_pointer_as_open_arrays; {$mode objfpc}{$H+}
type T1 = array[5..7] of SmallInt; T2 = array[5..5] of T1; T3 = array[1..2] of T1; T4 = array[1..2, 1..3] of Integer; R3 = array[1..3] of Integer; HR = record x: Byte; y: T2; z: T3; end;
 TS = array[1..2] of string; TT = array[1..2] of TS; 
var q: string;
procedure o(x: array of T1); var i: Integer; begin for i := 0 to high(x) do write(x[i][5], x[i][7], ' '); x[0][5] := 99; write(x[0][5]); end;
procedure oc(const x: array of T1); var i: Integer; begin for i := 0 to high(x) do write(x[i][5], x[i][7], ' '); end;
procedure ov(var x: array of T1); var i: Integer; begin for i := 0 to high(x) do inc(x[i][6], i + 1); end;
procedure os(x: array of TS); var i: Integer; begin for i := 0 to high(x) do write(x[i][1], x[i][2], ' '); x[0][1] := 'n'; end;
procedure c0; var p: ^T2; begin new(p); p^[5][5] := 1; p^[5][7] := 3; o(p^); write(p^[5][5]); dispose(p); end;
procedure c1; var p: ^T3; begin new(p); p^[1][5] := 1; p^[1][7] := 3; p^[2][5] := 4; p^[2][7] := 5; o(p^); write(p^[1][5]); dispose(p); end;
procedure c2; var p: ^T3; begin new(p); p^[1][5] := 1; p^[1][7] := 3; p^[2][5] := 4; p^[2][7] := 5; p^[1][6] := 0; p^[2][6] := 0; oc(p^); ov(p^); write(p^[2][6]); dispose(p); end;
procedure c3; var h: HR; p: ^HR; begin h.y[5][5] := 1; h.y[5][7] := 3; o(h.y); p := @h; o(p^.y); oc(p^.y); write(h.y[5][5]); end;
procedure c4; var h: HR; a: T2; begin a[5][5] := 1; a[5][7] := 3; o(a); oc(a); h.y := a; ov(h.y); end;
procedure c5; var p: ^TT; begin new(p); p^[1][1] := q + 'a'; p^[2][2] := q + 'b'; os(p^); write(p^[1][1]); dispose(p); end;
procedure c6; var p: ^T3; d: array of ^T3; begin new(p); setlength(d, 2); d[1] := p; p^[1][5] := 1; p^[1][7] := 3; p^[2][5] := 4; p^[2][7] := 5; o(d[1]^); write(p^[1][5]); dispose(p); end;
type TP = procedure;
const t: array[0..6] of TP = (@c0, @c1, @c2, @c3, @c4, @c5, @c6);
var h: PtrUInt; i, k: Integer;
begin q := 'q'; q := q + 'r'; for k := 0 to 6 do begin for i := 1 to 3 do t[k](); h := getheapstatus.totalallocated; for i := 1 to 3 do t[k](); writeln(getheapstatus.totalallocated - h); end; end.
