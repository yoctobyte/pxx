program test_rposex_offsets_past_the_end;
{$mode objfpc}{$H+}
uses strutils;
var i: Integer;
begin
  for i := -1 to 9 do write(RPosEx('an', 'banana', i), ' '); writeln;
  for i := -1 to 9 do write(RPosEx('a', 'banana', i), ' '); writeln;
  for i := -1 to 9 do write(RPosEx(Char('a'), 'banana', i), ' '); writeln;
  for i := -1 to 9 do write(RPosEx('banana', 'banana', i), ' '); writeln;
  for i := -1 to 3 do write(RPosEx('', 'ab', i), RPosEx('a', '', i), RPosEx('ab', '', i), ' '); writeln;
  writeln(RPos('an', 'banana'), RPos(Char('n'), 'banana'), RPos('x', 'banana'));
end.
