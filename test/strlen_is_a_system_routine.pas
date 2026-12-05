{ StrLen is a System routine in fpc: a program and a unit call it with no
  `uses`, nil is 0, and the result is SizeInt. Output is fpc 3.2.2's.
  feature-b-strlen-in-the-system-surface }
program strlen_is_a_system_routine;
uses strlen_unit;
var a: array[0..7] of AnsiChar; s: AnsiString; i, total: longint;
begin
  a[0] := 'a'; a[1] := 'b'; a[2] := #0;
  s := 'hello';
  writeln(StrLen(@a[0]), ' ', StrLen(PAnsiChar(s)), ' ', StrLen(nil), ' ',
          UnitLen(PAnsiChar(s)), ' ', UnitLen(nil), ' ', SizeOf(StrLen(nil)) = SizeOf(SizeInt));
  total := 0;
  for i := 1 to 1000 do
    total := total + StrLen(PAnsiChar(s)) + UnitLen(@a[0]);
  writeln(total);
end.
