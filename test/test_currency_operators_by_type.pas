program test_currency_operators_by_type;
{$mode objfpc}{$H+}
{ how many digits mixed expressions keep }
var a, b, e: Currency; d: Double; i: Integer; q: Int64;
begin
  a := 1.0001; b := 2.0003; d := 1.00005; i := 3; q := 9000000000;
  writeln((a * b):0:8); e := a * b; writeln(e:0:8);
  writeln((a * b * b):0:12); writeln((a * b + a):0:8);
  writeln((a / b):0:8); writeln((a / i):0:8); writeln((a * d):0:10); writeln((a + d):0:8);
  writeln((a * i):0:8, ' ', (q * a):0:8); writeln((a / b * b):0:8); writeln((i / a):0:8);
  writeln(a * b = 2.0005, ' ', a * b > 2.0005, ' ', a / b > 0.4999, ' ', a = 1.0001, ' ', a < d, ' ', a = d);
  writeln(Trunc(a * 10000), ' ', Round(a * b * 10000), ' ', Frac(a * b):0:8);
  b := 90000000; a := 1000000.0001; writeln((a * b):0:4); writeln((a * b - 0.0001):0:6);
  a := 12345.6789; b := 98765.4321; writeln((a * b):0:8); e := a * b; writeln(e:0:4); e := a / b; writeln(e:0:4);
  e := -a / 7; writeln(e:0:4); e := 0.00005; writeln(e:0:4); e := 0.00015; writeln(e:0:4); e := -0.00025; writeln(e:0:4);
  a := 0.0001; e := a / 2; writeln(e:0:4); e := a * 1.5; writeln(e:0:4); e := a * 3 / 2; writeln(e:0:4); e := a * 0.5; writeln(e:0:4);
  a := 0.01; b := 0.005; e := a * b; writeln(e:0:4); b := 0.015; e := a * b; writeln(e:0:4); b := 0.025; e := a * b; writeln(e:0:4); e := -a * b; writeln(e:0:4);
end.
