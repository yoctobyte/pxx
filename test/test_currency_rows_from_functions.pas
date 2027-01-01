program test_currency_rows_from_functions; {$mode objfpc}
var kase: Integer;
type TD = array[1..2] of Double; TC = array[1..2] of Currency; TCD = array of Currency; TS = array[1..2] of Single; var v: array[0..1] of TC; w: array[0..1] of TD; s: array[0..1] of TS; c: TC; cd: TCD; m: array of TCD; d: TD; ss: TS; r: record q: array[0..1] of TC; c: TC; end; n: array[0..1, 0..1] of Currency; x: Currency;
procedure pp(const a: TC); begin write(a[2]:0:4, ' '); end; function fc: TC; begin result[1] := 1; result[2] := 1.23456; end; procedure dd(const a: TCD); begin write(a[1]:0:4, ' '); end; function fd: TD; begin result[1] := 1; result[2] := 1.23456; end;
procedure main;
begin case kase of 0: begin v[1] := c; pp(v[1]); end; 1: begin v[1] := fc; pp(v[1]); v[0] := v[1]; pp(v[0]); end; 2: begin r.q[1] := c; pp(r.q[1]); r.c := r.q[1]; pp(r.c); end; 3: begin m[1] := cd; dd(m[1]); m[0] := m[1]; dd(m[0]); dd(copy(cd)); end; 4: begin w[1] := fd; write(w[1][2]:0:5); d := w[1]; write(d[2]:0:5); end; 5: begin n[1] := n[0]; n[1, 1] := 2.34567; n[0] := n[1]; write(n[0, 1]:0:5); end; 6: begin x := 2; c[1] := x / 3; v[1] := c; write(v[1][1]:0:6); end; end; writeln;
end;
begin c := fc; setlength(cd, 2); cd[1] := 7.5; setlength(m, 2);
  for kase := 0 to 6 do main;
end.
