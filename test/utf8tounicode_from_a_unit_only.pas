{ The program names nothing wide; only the unit it uses calls Utf8ToUnicode.
  Output is fpc 3.2.2's.
  feature-b-utf8tounicode-and-unicodetoutf8-in-the-system-surface }
program utf8tounicode_from_a_unit_only;
uses utf8_pull_unit;
begin
  writeln(decode('a'#$C3#$A9'b'));
end.
