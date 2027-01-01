program test_currency_sums_and_products; {$mode objfpc}{$H+}
uses sysutils;
type TR = record c: Currency; end;
var c, d, t: Currency; r: TR; a: array[0..3] of Currency; i, n: Integer; x: QWord; w: Int64;
function f(q: Currency): Currency; begin Result := q + 0.1; end;
begin
  c := 0.1; d := 0.2; t := 0.3; r.c := 0.7; a[2] := 0.1;
  writeln(c + d = t, c + d > t, c * 3 = t, t - d = c, r.c + a[2] = 0.8, f(c) = d, f(c) + c = t, 3 * c = t, -c - d = -t, c + d + t = 0.6, c * d = 0.02, c * d * 100 = 2, 1 - c = 0.9, c + 1 - 1 = c);
  c := 4.35; writeln(trunc(c * 100), ' ', round(c * 100), ' ', c * 100 = 435, ' ', trunc(c * 0.07 * 10000), ' ', c * 1.1 = 4.785, ' ', frac(c * 100):0:6, ' ', int(c * 100):0:2);
  n := 0; x := 88172645463325252;
  for i := 1 to 3000 do
  begin
    x := x xor (x shl 13); x := x xor (x shr 7); x := x xor (x shl 17);
    c := Int64(x mod 2000000000) - 1000000000; c := c / 10000; d := Int64((x shr 32) mod 1000000) / 100;
    w := trunc((c + d) * 10000); if w <> trunc(c * 10000) + trunc(d * 10000) then inc(n); if c + d - d <> c then inc(n); if (c - d) + d <> c then inc(n); if c * 7 - c * 6 <> c then inc(n);
    if i mod 300 = 0 then writeln(CurrToStr(c), ' ', CurrToStr(d), ' ', trunc(c * 100), ' ', trunc(c * d), ' ', c < d, ' ', c * 7:0:4, ' ', CurrToStr(c * 1000));
  end; writeln(n);
end.
