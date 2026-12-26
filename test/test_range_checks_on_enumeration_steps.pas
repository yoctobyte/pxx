{ Inc, Dec, Succ and Pred of an enumeration and a Char under {$R+}. }
{$mode objfpc}{$H+}{$R+}
uses SysUtils;
type TE = (e1, e2, e3); TS = e1..e2; TR = record E: TE; A: array[0..1] of TE; end;
var e: TE; s: TS; r: TR; a: array[TE] of TE; b: Boolean; c: 'a'..'f'; k: Integer; o: TE;
procedure T(n: Integer); begin e := e3; s := e2; r.E := e3; r.A[1] := e3; a[e2] := e3; c := 'f'; b := True; try case n of 0: Inc(e); 2: Inc(r.E); 3: Inc(r.A[1]); 5: Inc(a[e2]); 6: Inc(c); 7: begin e := e1; Dec(e); end; 8: begin r.E := e1; Dec(r.E, 2); end; 9: r.E := Succ(r.E); 10: a[e2] := Succ(a[e2]); 11: e := TE(k); 13: s := e; 14: Inc(e, -1); 15: c := Succ(c); 16: r.A[1] := Succ(r.A[1]); 18: Inc(c, -5); end; WriteLn(n, ' ok'); except on E: Exception do WriteLn(n, ' ', E.ClassName); end; end;
begin k := 2; for k := 0 to 18 do if not (k in [1, 4, 11, 12, 17]) then T(k); end.
