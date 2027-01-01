program test_array_results_called_above_their_bodies; {$mode objfpc}{$H+} {$modeswitch advancedrecords}
type RS = record s, t: string; end; A2 = array[1..3] of RS; S7 = string[7]; AS7 = array[1..3] of S7; RI = record a, b, c: Integer; end; AI = array[0..3] of RI;
 IG = interface function m: A2; function k: AS7; function i: AI; end;
 TC = class(TInterfacedObject, IG) function m: A2; virtual; function k: AS7; virtual; function i: AI; virtual; end;
 TD = class(TC) function m: A2; override; end;
 RR = record function m: A2; class function j: AI; static; end;
var q: string; g: A2; s: AS7; n: AI; c: TC; f: IG; r: RR;
function f1: A2; forward; function f2: AS7; forward; function f3: AI; forward;
procedure sh(const x: A2); begin write(x[1].s, x[2].t, x[3].s, ' '); end;
procedure c0; begin g := f1; sh(g); sh(f1); write(f1[2].t); end;
procedure c1; begin s := f2; write(s[1], s[2], s[3], f2[3]); end;
procedure c2; begin n := f3; write(n[0].a, n[3].c, f3[3].b); end;
procedure c3; begin c := TD.Create; g := c.m; sh(g); s := c.k; write(s[3]); n := c.i; write(n[3].c); c.free; end;
procedure c4; begin f := TC.Create; g := f.m; sh(g); s := f.k; write(s[3]); n := f.i; write(n[3].c); f := nil; end;
procedure c5; begin g := r.m; sh(g); n := RR.j; write(n[3].c); end;
procedure c6; function z: A2; begin z := f1; end; function y: AS7; begin y := f2; end; begin g := z; sh(g); s := y; write(s[3]); end;
function f1: A2; begin f1[1].s := q + '1'; f1[2].t := q + '2'; f1[3].s := q + '3'; end;
function f2: AS7; begin f2[1] := 'abcdefghi'; f2[2] := 'b'; f2[3] := q + 'd'; end;
function f3: AI; var i: Integer; begin for i := 0 to 3 do begin f3[i].a := i + 1; f3[i].b := i + 2; f3[i].c := i + 3; end; end;
function TC.m: A2; begin result := f1; result[2].t := 'C'; end; function TC.k: AS7; begin result := f2; end; function TC.i: AI; begin result := f3; end;
function TD.m: A2; begin result := f1; result[2].t := q + 'D'; end;
function RR.m: A2; begin result := f1; end; class function RR.j: AI; begin result := f3; end;
type TP = procedure;
const t: array[0..6] of TP = (@c0, @c1, @c2, @c3, @c4, @c5, @c6);
var h: PtrUInt; i, k: Integer;
begin q := 'q'; q := q + 'r'; for k := 0 to 6 do begin for i := 1 to 3 do t[k](); h := getheapstatus.totalallocated; for i := 1 to 3 do t[k](); writeln(getheapstatus.totalallocated - h); end; end.
