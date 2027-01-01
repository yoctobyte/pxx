program test_variant_integers_that_overflow; {$mode objfpc}{$H+}{$Q-}{$R-}
uses sysutils, variants, dateutils;
procedure p(const v: Variant); begin write(vartype(v) = 5, ':', vartostr(v), ' '); end;
var a, b: Variant; i: Int64; n: Integer;
begin
  i := High(Int64); a := i; b := 1; p(a + b); p(a * 2); p(a - (-1)); p(a - b); b := i; p(a + b); p(a * b); p(a * 1); p(a * (-1)); writeln;
  i := Low(Int64); a := i; b := 1; p(a - b); p(a + b); p(a * 2); p(a * (-1)); p(a + a); b := -1; p(b * a); writeln;
  n := MaxInt; a := n; b := 1; p(a + b); p(a * 2); p(a * a); p(a * a * a); p(a - (-n)); p(-3000000000 * a); p(a * 0); writeln;
  i := 3037000500; a := i; p(a * a); i := 3037000499; a := i; p(a * a); i := 4611686018427387904; a := i; p(a + a); p(a * (-2)); p(a * 2); p(0 - a - a); writeln; a := 1; for n := 1 to 25 do a := a * n; p(a); writeln;
  writeln(WeeksInYear(EncodeDate(2010, 1, 1)), ' ', WeeksInYear(EncodeDate(2009, 12, 31)), ' ', WeeksInYear(EncodeDate(2015, 6, 1)), ' ', WeeksInYear(EncodeDate(2018, 12, 31)), ' ', WeeksInYear(EncodeDate(2021, 1, 2)));
end.
