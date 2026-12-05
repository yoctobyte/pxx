{ With sysutils used, its StrLen and System's are the same answer.
  Output is fpc 3.2.2's. feature-b-strlen-in-the-system-surface }
program strlen_with_sysutils;
uses sysutils, strlen_unit;
var s: AnsiString;
begin
  s := 'abcdef';
  writeln(StrLen(PAnsiChar(s)), ' ', UnitLen(PAnsiChar(s)), ' ', StrLen(nil));
end.
