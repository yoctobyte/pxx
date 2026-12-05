{ ReadStr(s, ...) reads from a string exactly as Read reads a Text file:
  numbers are whitespace-delimited tokens, a Char takes one character, a
  string takes the rest of the line, a ShortString destination, several
  calls on one source each starting from its beginning, an empty source.
  Output is fpc 3.2.2's.
  feature-b-writestr-and-readstr-are-missing-from-system }
{$mode objfpc}
program readstr_reads_like_read;
var
  i, j: longint; d: double; q: qword; c, c2: char; s: string; sh: string[5];
  src: string; k: longint; total: int64; b: byte;
begin
  ReadStr('12 -34  5.5', i, j, d);
  writeln(i, ' ', j, ' ', d:0:2);
  ReadStr('18446744073709551615 7', q, b);
  writeln(q, ' ', b);
  ReadStr('xy rest of it', c, c2, s);
  writeln('[', c, '][', c2, '][', s, ']');
  ReadStr('abcdefgh', sh);
  writeln('[', sh, '] ', length(sh));
  src := '  42';
  ReadStr(src, i); writeln(i);
  ReadStr(src, j); writeln(j);
  s := 'unchanged';
  ReadStr('', s);
  writeln('[', s, ']');
  total := 0;
  for k := 1 to 100 do
  begin
    WriteStr(src, k, ' ', k * 3);
    ReadStr(src, i, j);
    total := total + i + j;
  end;
  writeln(total);
  ReadStr('first line'#10'second', s);
  writeln('[', s, ']');
end.
