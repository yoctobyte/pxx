program test_dynamic_arrays_given_to_value_open_arrays; {$mode objfpc}{$H+}
type D = array of Integer; PD = ^D; R = record d: D; end;
var g: D; h: R; m: array of D; fx: array[0..1] of D; p: PD;
procedure o(x: array of Integer); begin x[0] := 9; end;
function f: D; begin f := g; end;
procedure l; var q: D; begin q := [1, 2]; o(q); write(q[0], ' '); end;
procedure pa(x: D); begin o(x); write(x[0], ' '); end;
procedure pc(const x: D); begin o(x); write(x[0], ' '); end;
procedure pv(var x: D); begin o(x); write(x[0], ' '); end;
procedure oo(x: array of Integer); begin o(x); write(x[0], ' '); end;
begin g := [1, 2]; h.d := [1, 2]; m := [[1, 2], [1, 2]]; fx[1] := [1, 2]; new(p); p^ := [1, 2];
 l; o(g); write(g[0], ' '); o(h.d); write(h.d[0], ' '); o(m[1]); write(m[1][0], ' '); o(fx[1]); write(fx[1][0], ' '); o(p^); write(p^[0], ' '); g := [1, 2]; o(f); write(g[0], ' '); o(copy(g)); write(g[0], ' ');
 pa([1, 2]); pc(g); g := [1, 2]; pv(g); g := [1, 2]; oo(g); writeln(g[0]); end.
