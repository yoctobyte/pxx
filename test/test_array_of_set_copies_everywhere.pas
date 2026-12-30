program test_array_of_set_copies_everywhere;
{$mode objfpc}
type TE = (e0, e1, e2, e3); TSt = set of Byte; TSe = set of TE; TA = array[0..2] of TSt; TS = array[1..3] of TSe; TD = array of TA; TN = array[0..1] of TA; TP = array of TSt;
 TC = class a: TA; s: TS; d: TP; property P: TA read a write a; end; TR = record a: TA; n: TN; end;
function F(k: Integer): TA; begin FillChar(Result, SizeOf(Result), 0); Result[2] := [k]; end;
function G: TR; begin FillChar(Result, SizeOf(Result), 0); Result.a := F(8); Result.n[1] := F(9); end;
procedure O(const x: array of TSt; k: Byte); begin Write(k in x[High(x)], ' '); end;
procedure V(x: TA; k: Byte); begin Write(k in x[2], ' '); x[2] := []; end;
var a, b: TA; x: TN; d: TD; c: TC; s, t: TS; p: ^TA; r: TR; ps: ^TS; q, q2: TP; i: Integer; ar: array[1..2] of TR;
begin
  i := 1; a := F(3); x[1] := F(4); WriteLn(4 in x[1][2]); x[i] := a; WriteLn(3 in x[1][2]); SetLength(d, 2); d[1] := a; WriteLn(3 in d[1][2]); d[0] := F(5); WriteLn(5 in d[0][2]); b := d[i]; WriteLn(3 in b[2]);
  c := TC.Create; c.a := a; WriteLn(3 in c.a[2]); b := c.P; WriteLn(3 in b[2]); c.P := F(6); WriteLn(6 in c.a[2]); s[1] := [e1]; s[3] := [e3]; t := s; WriteLn(e3 in t[3]); c.s := t; WriteLn(e3 in c.s[3], e1 in c.s[1]); New(ps); ps^ := c.s; WriteLn(e3 in ps^[3]);
  New(p); p^ := F(7); WriteLn(7 in p^[2]); r := G; WriteLn(8 in r.a[2], 9 in r.n[1][2]); ar[2] := r; WriteLn(9 in ar[2].n[1][2]); ar[1].n := ar[2].n; WriteLn(9 in ar[1].n[1][2]); ar[1].n[0] := ar[1].n[1]; WriteLn(9 in ar[1].n[0][2]);
  with ar[2] do begin a := n[1]; WriteLn(9 in a[2]); end; O(a, 3); O(r.a, 8); V(a, 3); V(r.n[1], 9); V(p^, 7); WriteLn(3 in a[2]);
  SetLength(q, 2); q[1] := [5]; q2 := q; WriteLn(5 in q2[1]); c.d := q; WriteLn(5 in c.d[1]); q2 := Copy(q); q[1] := []; WriteLn(5 in q2[1]); WriteLn(CompareByte(a, a, SizeOf(a)));
  a[0] := a[2]; WriteLn(3 in a[0]); a[0] := a[0] + [1] - [3]; WriteLn(1 in a[0], 3 in a[0]); x[0][1] := a[0]; WriteLn(1 in x[0][1]); s[2] := s[3] + [e0]; WriteLn(e0 in s[2]); c.Free;
end.
