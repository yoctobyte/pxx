program test_planes_rows_and_results_as_open_arrays_of_rows; {$mode objfpc}{$H+}
type R = array[1..3] of Integer; P2 = array[0..1] of R; P3 = array[1..2] of P2; S5 = string[5]; RS = array[1..2] of S5; PS = array[1..2] of RS; Q3 = array[1..2, 0..1] of R; M = array[1..2] of string; MM = array[1..2] of M; M3 = array[0..1] of MM; RX = record c: P3; p: ^P2; end;
var q: string;
procedure o(x: array of R); var i: Integer; begin write(length(x), ':'); for i := 0 to high(x) do write(x[i][1], x[i][3], ' '); x[0][1] := 99; end;
procedure oc(const x: array of R); var i: Integer; begin write(length(x), ':'); for i := 0 to high(x) do write(x[i][1], x[i][3], ' '); end;
procedure ov(var x: array of R); var i: Integer; begin for i := 0 to high(x) do inc(x[i][2], i + 1); end;
procedure os(const x: array of RS); begin write(length(x), x[1][2]); end;
procedure om(x: array of M); begin write(length(x), x[1][2]); x[1][2] := 'n'; end;
procedure o2(const x: array of P2); begin write(length(x), x[1][1][3]); end;
procedure fi(out x: P2; n: Integer); var i: Integer; begin for i := 0 to 1 do begin x[i][1] := n + i; x[i][2] := 0; x[i][3] := n * 2 + i; end; end;
function f: P2; begin fi(result, 4); end;
procedure c0; var c: P3; begin fi(c[1], 1); fi(c[2], 3); o(c[2]); oc(c[1]); ov(c[2]); write(c[2][1][2], c[2][0][1]); o2(c); end;
procedure c1; var p: ^P3; begin new(p); fi(p^[1], 1); fi(p^[2], 3); o(p^[2]); oc(p^[1]); ov(p^[2]); write(p^[2][1][2], p^[2][0][1]); o2(p^); dispose(p); end;
procedure c2; var h: RX; begin fi(h.c[1], 1); fi(h.c[2], 3); o(h.c[2]); h.p := @h.c[1]; oc(h.p^); ov(h.p^); o(h.p^); write(h.c[1][1][2]); o2(h.c); end;
procedure c3; var d: array of P2; begin setlength(d, 2); fi(d[1], 5); o(d[1]); oc(d[1]); ov(d[1]); write(d[1][1][2]); end;
procedure c4; var p: ^PS; begin new(p); p^[2][2] := 'abcdefg'; os(p^); dispose(p); end;
procedure c5; var p: ^MM; begin new(p); p^[2][2] := q + 'm'; om(p^); write(p^[2][2]); dispose(p); end;
procedure c6; begin o(f); oc(f); end;
procedure c7; var c: Q3; begin fi(P2(c[2]), 7); oc(c[2]); o(c[2]); end;
procedure c8; var c: P2; p: ^P2; begin fi(c, 2); p := @c; oc(c[0..0]); oc(p^); end;
procedure c9; var c: P2; d: array of R; u: R; h: RX; begin fi(c, 2); oc(c[1]); oc(c); setlength(d, 2); d[0] := c[0]; d[1] := c[1]; oc(d); oc(d[1]); u := c[1]; oc(u); o(u); fi(h.c[1], 1); oc(h.c[1][0]); oc([u, u]); end;
function fm: MM; begin result[2][2] := q + #102; end;
procedure c10; begin end;
type TP = procedure;
const t: array[0..10] of TP = (@c0, @c1, @c2, @c3, @c4, @c5, @c6, @c7, @c8, @c9, @c10);
var h: PtrUInt; i, k: Integer;
begin q := 'q'; q := q + 'r'; for k := 0 to 10 do begin for i := 1 to 2 do t[k](); h := getheapstatus.totalallocated; for i := 1 to 2 do t[k](); writeln(getheapstatus.totalallocated - h); end; end.
