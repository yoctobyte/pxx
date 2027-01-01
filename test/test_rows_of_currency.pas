program test_rows_of_currency; {$mode objfpc}
var kase: Integer;
type T3 = array[5..7] of Currency; TD = array[1..2] of Double; T = class a: array[0..2] of T3; b: array[0..1] of TD; f: T3; end; R = record a: array[0..2] of T3; end; G = class g: array of T3; end;
var o: T; x: T3; v: array[0..2] of T3; r1: R; i: Integer; p: ^T3; h: G;
procedure d(const x: T3); begin write(x[5]:0:2, ' ', x[7]:0:2, ' '); end; procedure e(x: T3); begin write(x[5]:0:2, ' ', x[7]:0:2, ' '); end; procedure d2(const x: TD); begin write(x[1]:0:1, x[2]:0:1); end; procedure vv(var x: T3); begin x[6] := 1; write(x[7]:0:1); end; function fn(k: Integer): T3; begin result[5] := k; result[6] := k + 1; result[7] := k + 2; end;
procedure main;
begin case kase of 0: d(o.a[1]); 1: d(v[1]); 2: d(r1.a[1]); 3: e(o.a[1]); 4: d2(o.b[1]); 5: begin x := o.a[2]; d(x); end; 6: write(o.a[1][5]:0:1, o.a[1, 7]:0:1); 7: begin o.a[0] := o.a[1]; write(o.a[0][5]:0:1, o.a[0][7]:0:1); end; 8: begin vv(o.a[1]); write(o.a[1][6]:0:1); end; 9: d(h.g[1]); 10: begin p := @o.a[1]; d(p^); end; 11: d(o.f); 12: begin x := v[1]; d(x); v[2] := o.a[1]; write(v[2][7]:0:1); end; 13: begin with o do d(a[1]); for x in v do d(x); end; 14: write(length(o.a[1]), low(o.a[1]), sizeof(o.a[1])); end; writeln;
end;
begin o := T.Create; h := G.Create; setlength(h.g, 3); for i := 0 to 2 do begin o.a[i] := fn(i * 10); v[i] := fn(i * 10); r1.a[i] := fn(i * 10); h.g[i] := fn(i * 10); end; o.b[1][1] := 4; o.b[1][2] := 5; x := fn(50); o.f := x;
  for kase := 0 to 14 do main;
end.
