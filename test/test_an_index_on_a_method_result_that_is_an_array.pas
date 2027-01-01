program test_an_index_on_a_method_result_that_is_an_array; {$mode objfpc}{$H+}{$modeswitch advancedrecords}
type TR = record s: string; n: Integer; end; AR = array[1..2] of TR; AC = array[1..2] of TObject; AI = array[1..2] of Integer; A2 = array[1..2, 0..1] of TR; RA = record function f: AR; function i: AI; end;
 T = class function f: AR; function i: AI; function m: A2; function fa(x: Integer): AR; class function cf: AR; property pr: AR read f; end;
function T.f: AR; begin result[2].s := 'b'; result[2].n := 4; end; function T.i: AI; begin result[2] := 5; end; function T.m: A2; begin result[2, 1].s := 'm'; end; function T.fa(x: Integer): AR; begin result[x].n := 8; end; class function T.cf: AR; begin result[1].s := 'c'; end;
function RA.f: AR; begin result[2].s := 'rb'; end; function RA.i: AI; begin result[2] := 6; end;
function gf: AR; begin result[2].s := 'g'; end;
var o: T; r: RA;
begin o := T.Create;
 writeln(o.i[2]);
 writeln(r.i[2]);
 writeln(gf[2].s);
 writeln(gf()[2].s);
 writeln(o.f[2].s);
 writeln(o.f()[2].n);
 writeln(o.fa(1)[1].n);
 writeln(o.m[2, 1].s);
 writeln(T.cf[1].s);
 writeln(r.f[2].s);
 writeln(o.pr[2].s);
 with o do writeln(f[2].n);
end.
