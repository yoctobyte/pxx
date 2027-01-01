program test_str_of_large_reals_with_decimals; {$mode objfpc}{$H+}
{ Str against a console write, and the digits of integers, which are exact }
var d: Double; s: string; i: Integer;
begin
  d := 1.5;
  for i := 1 to 22 do begin d := d * 10; str(d:0:2, s); write(s, ' '); str(-d:30:1, s); writeln(s); end;
  d := 13690094999999998.0; str(d:0:2, s); writeln(s); str(d:0:0, s); writeln(s);
  d := 9007199254740993.0 * 2; str(d:25:3, s); writeln(s);
end.
