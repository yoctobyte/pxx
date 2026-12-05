{ DefaultSystemCodePage is a system-unit variable in fpc: a unit that names it
  without sysutils and a program that names it through sysutils see ONE
  variable. The initial value is not printed: pxx reports CP_UTF8 by a
  documented choice (lib/rtl/sysutils.pas) where fpc 3.2.2 on Linux reports 0.
  Output is fpc 3.2.2's.
  feature-b-defaultsystemcodepage-and-utf8codepointlen-in-the-system-surface }
program defaultsystemcodepage_is_one_variable;
uses sysutils, dscp_unit;
begin
  SetIt(1252);
  writeln(DefaultSystemCodePage, ' ', ReadIt);
  DefaultSystemCodePage := 28591;
  writeln(DefaultSystemCodePage, ' ', ReadIt);
end.
