{$mode objfpc}{$H+}
type R = record v: LongInt; end; TC = class h: R; n, k: LongInt; a: array[0..2] of LongInt; s: string; procedure Go(q: LongInt); procedure VV(var x: LongInt); end;
  TO1 = object n: LongInt; procedure Go; end;
var h: R; n, m, k: LongInt; a: array[0..2] of LongInt; s: string; c: TC; o: TO1;
procedure TC.VV(var x: LongInt); begin x := x + 100; end;
procedure TC.Go(q: LongInt); var m: LongInt; begin n := 5; h.v := 6; a[1] := 7; s := 'f'; m := 8; k := 9; VV(n);  WriteLn(n, h.v, a[1], s, m, k); n += 1; a[2] += 4; with h do v := 3; if n > 3 then Exit; Inc(a[0]); end;
procedure TO1.Go; begin n := 5; Inc(n); end;
begin c := TC.Create; c.Go(1); WriteLn(n, h.v, a[1], a[2], s, m, k, '|', c.n, c.h.v, c.a[1], c.a[2], c.s, c.k, c.a[0]); o.Go; WriteLn(n, o.n); end.
