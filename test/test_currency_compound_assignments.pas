program test_currency_compound_assignments;
{$mode objfpc}{$coperators on}
type TR = record c: Currency; end; PR = ^TR; TA = array of Currency;
var g: TR; n: Integer; a: TA; d: Double; c: Currency;
function F(k: Integer): PR; begin Inc(n); F := @g; end;
function H: TA; begin Inc(n); H := a; end;
function I1: Integer; begin Inc(n); I1 := 1; end;
begin
  SetLength(a, 3); a[1] := 2; g.c := 1.5; F(1)^.c += 2.25; F(1)^.c *= 3; F(2)^.c /= 7; F(2)^.c -= n; writeln(g.c:0:4, ' ', n);
  a[I1] += 1.1; a[I1] *= 2; writeln(a[1]:0:4); d := 1.5; c := 2.5; d += c; d *= c / 3; writeln(d:0:6);
end.
