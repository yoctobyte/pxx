program test_currency_text_and_rounding;
{$mode objfpc}
var a, e: Currency; d: Double; s: Single; i: Integer; x: Double;
begin
  a := 3; d := 1.00004; e := a * d; writeln('mul ', e:0:4); e := a + d + d + d; writeln('add ', e:0:4); e := d * 3 + a; writeln('dd ', e:0:4);
  a := 1.0001; d := 1.00010001; writeln('eq ', a = d, ' ', a < d, ' ', d > a, ' ', a >= d); d := 1.0000999; writeln('eq ', a = d, ' ', a < d, ' ', d < a);
  a := 3; d := 1.00004; x := a * d; writeln('x ', x:0:8); x := a / d; writeln('x ', x:0:8); x := a * 1.00004; writeln('xl ', x:0:8); x := a / 1.00004; writeln('xl ', x:0:8); x := a + 0.00004; writeln('xl ', x:0:8);
  i := 7; x := a / i; writeln('q ', x:0:10); x := a / i * i; writeln('q ', x:0:10); x := (a / 7) * 7 - 3; writeln('q ', x); writeln('t ', Trunc(a / i * 10000000)); writeln('r ', Round(a / i * 1000000));
  a := 0.0001; x := a * a; writeln('p ', x:0:10); x := a * a * 100000; writeln('p ', x:0:10); x := Sqr(a); writeln('p ', x:0:10); x := Abs(a * a); writeln('p ', x:0:10);
  writeln('c ', a * a = 0, ' ', a * a > 0, ' ', a / 3 > 0.0000, ' ', a / 3 < 0.0001); d := 0.00003; writeln('c ', a * d > 0, ' ', a > d, ' ', d > 0.00001);
  a := 2.5; d := 2.5; writeln('m ', a = d, ' ', a <> d); s := 0.1; a := 0.1; writeln('s ', a = s, ' ', a < s, ' ', a > s); d := 0.1; writeln('s ', a = d);
end.
