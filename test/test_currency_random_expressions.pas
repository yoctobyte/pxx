program test_currency_random_expressions;
{$mode objfpc}
var a,b,c,d,e,z: Currency; i: Integer; j: Word; q: Int64; x,y: Double; s: Single;
procedure P(n: Integer; v: Currency); begin writeln(n, ' ', v:0:4); end;
procedure D1(n: Integer; v: Double); begin writeln(n, ' ', v:0:3); end;
begin
a := -473781.8320;
b := 66.7794;
c := 8.4970;
d := 9.0686;
e := -685688.2580;
i := 29; j := 8; q := 872103; x := 1.5; y := 0.7; s := 0.5;
writeln(1, ' ', (b - -((b - a))):0:4);
z := (d * (11 / y)); writeln(2, ' ', z:0:4);
writeln(3, ' ', Trunc((e + (a + b))));
z := (d / (-(q) * (d + x))); writeln(4, ' ', z:0:4);
z := (d - ((b + d) - (76 * b))); writeln(5, ' ', z:0:4);
P(6, (e + 28));
z := (a * (b - c)); writeln(7, ' ', z:0:4);
z := (d - ((1.25 / 79) - e)); writeln(8, ' ', z:0:4);
writeln(9, ' ', Trunc((d / -(-(e)))));
z := (d * (j - x)); writeln(10, ' ', z:0:4);
z := (d + (96 + b)); writeln(11, ' ', z:0:4);
writeln(12, ' ', (b * (12 * c)):0:4);
z := (e - -(-(90))); writeln(13, ' ', z:0:4);
writeln(14, ' ', (a + ((y - e) * 95)):0:4);
writeln(15, ' ', Round((b * -(a))));
end.
