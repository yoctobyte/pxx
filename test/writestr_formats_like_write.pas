{ WriteStr(s, ...) writes into a string exactly as Write would print: every
  kind, field widths and decimals, a float's default scientific form, an
  enum's member name (left-aligned in its field), Boolean TRUE/FALSE, a Char,
  a PChar, a ShortString destination, and an argument that reads the
  destination seeing its old value. Str and Write to a Text file print an
  enum's NAME too now. Output is fpc 3.2.2's.
  feature-b-writestr-and-readstr-are-missing-from-system }
{$mode objfpc}
program writestr_formats_like_write;
type TCol = (red, green, blue = 7);
var
  t: string; sh: string[12]; i: longint; d: double; b: boolean; c: char;
  q: qword; e: TCol; p: pchar; f: text; k: longint; u: string;
begin
  i := -42; d := 3.14159; b := true; c := 'Z'; q := 18446744073709551615;
  e := green; p := 'pc';
  WriteStr(t, 'x=', i, ' d=', d:0:2, ' ', b, ' ', c, ' ', e, '|', 'abc':5, '|', c:3);
  writeln('[', t, ']');
  WriteStr(t, i:6, '|', b:7, '|', e:7, '|', d:10:4, '|', q);
  writeln('[', t, ']');
  WriteStr(t, d);
  writeln('[', t, ']');
  WriteStr(t, p, ' ', blue, ' ', TCol(1), ' ', 1.5:4:1);
  writeln('[', t, ']');
  WriteStr(sh, 'short ', 12345, ' cut');
  writeln('[', sh, '] ', length(sh));
  t := 'old';
  WriteStr(t, t, '+', length(t));
  writeln('[', t, ']');
  u := '';
  for k := 1 to 5 do
  begin
    WriteStr(t, k, ':', k * k);
    u := u + t + ' ';
  end;
  writeln('[', u, ']');
  Str(e, t); writeln('[', t, ']');
  Str(e:7, t); writeln('[', t, ']');
  assign(f, 'writestr_formats_like_write.out'); rewrite(f);
  writeln(f, e, '|', e:7, '|', blue);
  close(f);
  reset(f); readln(f, t); close(f); erase(f);
  writeln('[', t, ']');
end.
