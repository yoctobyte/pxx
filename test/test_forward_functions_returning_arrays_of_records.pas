program test_forward_functions_returning_arrays_of_records; {$mode objfpc}{$H+}
type RS = record s, t: string; end; A1 = array[1..1] of RS; A2 = array[1..2] of RS; A3 = array[1..2] of string; RA = record a: array[1..2] of string; end; AD = array[1..2] of array of Integer;
var q: string; g1: A1; g2: A2; g3: A3; gr: RS; ga: RA; gd: AD;
function f1: A1; forward;
function f2: A2; forward;
function f3: A3; forward;
procedure c0; begin g1[1].s := q + 'a'; g1 := f1; finalize(g1); end;
procedure c1; begin g2[1].s := q + 'a'; g2 := f2; finalize(g2); end;
procedure c2; begin g3[1] := q + 'a'; g3 := f3; finalize(g3); end;
function f1: A1; begin result := g1; end;
function f2: A2; begin result := g2; end;
function f3: A3; begin result := g3; end;
procedure c3; function n: A1; begin result := g1; end; begin g1[1].s := q + 'a'; g1 := n; finalize(g1); end;
procedure c4; function n: A2; begin result := g2; end; begin g2[1].s := q + 'a'; g2 := n; finalize(g2); end;
procedure c5; function n: A3; begin result := g3; end; begin g3[1] := q + 'a'; g3 := n; finalize(g3); end;
procedure c6; function n: RS; begin result := gr; end; begin gr.s := q + 'a'; gr := n; finalize(gr); end;
procedure c7; function n: RA; begin result := ga; end; begin ga.a[2] := q + 'a'; ga := n; finalize(ga); end;
procedure c8; function n: AD; begin result := gd; end; begin setlength(gd[2], 9); gd := n; finalize(gd); end;
procedure c9; var l: A1; function n: A1; begin result := l; end; begin l[1].s := q + 'a'; l := n; end;
type TP = procedure;
const t: array[0..9] of TP = (@c0, @c1, @c2, @c3, @c4, @c5, @c6, @c7, @c8, @c9);
var h: PtrUInt; i, k: Integer;
begin q := 'q'; q := q + 'r'; for k := 0 to 9 do begin for i := 1 to 3 do t[k](); h := getheapstatus.totalallocated; for i := 1 to 3 do t[k](); writeln(getheapstatus.totalallocated - h); end; end.
