{ The same inside a routine, as const and as var, and arrays of records. }
{$mode objfpc}{$H+}
type TI = array[0..2] of Integer; TR = record n: Integer; a: TI; s: array[0..1] of string; end; TE = (a0, a1); TN = record r: TR; c: Char; f: Double; e: TE; st: set of TE; p: Pointer; end; TV = record case b: Boolean of True: (x: Integer); False: (y: array[0..3] of Byte); end;
const G: TR = (n: 1; a: (1, 2, 3); s: ('g', 'h'));
procedure P;
const L: TR = (n: 2; a: (4, 5, 6); s: ('i', 'j'));
  N: TN = (r: (n: 3; a: (7, 8, 9); s: ('k', 'l')); c: 'c'; f: 1.5; e: a1; st: [a0]; p: nil);
  A: array[0..1] of TR = ((n: 4; a: (1, 1, 1); s: ('m', 'n')), (n: 5; a: (2, 2, 2); s: ('o', 'p')));
  V: TV = (b: False; y: (1, 2, 3, 4));
var X: TR = (n: 6; a: (3, 3, 3); s: ('q', 'r')); Y: TN = (r: (n: 7; a: (0, 0, 7)); c: 'y'); Z: array[1..2] of TR = ((n: 8; a: (0, 8, 0)), (n: 9; a: (0, 0, 0); s: ('', 'z')));
begin
  WriteLn(L.n, L.a[2], L.s[1]); WriteLn(N.r.a[1], N.r.s[0], N.c, N.f:0:1, Ord(N.e), a0 in N.st, N.p = nil); WriteLn(A[1].a[2], A[0].s[1], V.y[3]); WriteLn(X.a[0], X.s[1], Y.r.a[2], Y.c, Y.r.s[0], '.', Z[1].a[1], Z[2].s[1]); Inc(X.a[0]); X.s[1] := 'w'; Inc(L.a[2]);
end;
begin P; P; WriteLn(G.a[1], G.s[1]); end.
