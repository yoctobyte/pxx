program test_currency_in_expressions; {$mode objfpc}{$H+}
uses sysutils;
type TR = record c: Currency; end;
var c, d, t: Currency; i: Integer; r: TR; a: array[0..2] of Currency; x: Double;
function f(q: Currency): Currency; begin Result := q / 3; end;
begin
  c := 0; for i := 1 to 10 do c := c + 0.1; writeln(c = 1, ' ', c = 1.0, ' ', c:0:10);
  c := 1; d := c / 3; writeln(d:0:8, ' ', d * 3 = c, ' ', d * 3:0:8);
  c := 0.1; d := 0.2; t := 0.3; writeln(c + d = t, ' ', c + d > t, ' ', c * 3 = t, ' ', t - d = c);
  r.c := 2 / 3; a[1] := 2 / 3; writeln(r.c:0:8, ' ', a[1]:0:8, ' ', f(1):0:8, ' ', f(f(1)):0:8);
  c := 19.99; d := c * 1.21; writeln(d:0:6, ' ', d = 24.1879, ' ', trunc(d * 100), ' ', round(c * 100));
  c := 0; for i := 1 to 100000 do c := c + 0.01; writeln(c = 1000, ' ', c:0:8);
  x := 1 / 3; c := x; x := c; writeln(x:0:8); c := 4.35; writeln(trunc(c * 100), ' ', c * 100 = 435); c += 1 / 3; writeln(c:0:8);
  writeln(sizeof(c), ' ', c - 4.35 - 0.3333:0:8); inc(i); c := i; c := c / 7; writeln(c:0:10);
end.
