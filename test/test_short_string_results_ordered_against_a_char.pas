program test_short_string_results_ordered_against_a_char; {$mode objfpc}{$H+}
var kase: Integer;
type S20 = string[20]; T = class function s: S20; virtual; function n: S20; end; TR = record a: S20; end; TF = function: S20;
function T.s: S20; begin result := 'utt'; end; function T.n: S20; begin result := 'utt'; end; function f: S20; begin result := 'utt'; end;
procedure pv(a: S20); begin a := a + '!'; write(a, ' '); end;  procedure pw(a: S20); begin writeln(a); end; procedure pr(var a: S20); begin writeln(a); end;
var x: T; z: S20; g: TF; r: TR; q: string; c: Char;
procedure main;
begin x := T.Create; z := 'utt'; r.a := z; g := @f; q := 'v'; c := 'v'; case kase of
0: writeln(x.s < 'v', x.s <= 'v', x.s > 'v', x.s >= 'v', x.s < 'uu', x.s < 'abc'); 1: writeln(x.n < 'v', f < 'v', g() < 'v', z < 'v', r.a < 'v', z > 'v'); 2: writeln(x.s < q, x.n < q, f < q, z < q, r.a < q); 3: writeln('v' > x.s, 'v' > f, 'v' > z, q > z, q > x.s); 4: writeln(x.s < c, f < c, z < c, c > z, c > f); 5: writeln(x.s < 'vv', f < 'vv', z < 'vv', x.s = 'u', f > 'u', z > 'u', x.s > 'u');
6: pv(x.s); 7: pv(x.n); 8: pv(f); 9: pv(g()); 10: pw(x.s); 11: pw(f); 12: writeln(x.s < z, x.s <= z, f < z, f >= x.s, x.s < x.s); 13: writeln(z < '', x.s < '', '' < x.s, x.s = ''); end; end;
begin for kase := 0 to 13 do main; end.
