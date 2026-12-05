{ A ShortString stored into a whole `array of Char` that is a record FIELD
  (also through `with`) or a DEREF, as FPC machoutils.pas:624 does with
  `segname := seg.segname`. It was refused as `cannot assign ShortString to
  Char`; and from a string[N] FIELD source, to any char array, it copied the
  length byte into the first element. fpc 3.2.2 copies the characters and
  zero-fills, truncating at the array's length.
  bug-p-a-string-assigned-to-a-char-array-field-is-refused-as-a-char }
program shortstring_into_a_char_array_field;
type
  TName = string[16];
  TCmd = record cmd: longint; segname: array[0..15] of char; end;
  TSeg = record segname: TName; end;
  TArr8 = array[0..7] of char;
  PArr8 = ^TArr8;
var
  m: TCmd; seg: TSeg; a: TArr8; p: PArr8; n: TName; i: longint;

procedure dump(const c: array of char);
var k: longint;
begin
  for k := 0 to High(c) do write(Ord(c[k]), ' ');
  writeln;
end;

begin
  FillChar(m, SizeOf(m), $41);
  seg.segname := '__TEXT';
  m.segname := seg.segname;            dump(m.segname);
  with m do segname := '__DATA';       dump(m.segname);
  n := '__LINKEDIT';
  with m do segname := n;              dump(m.segname);
  a := seg.segname;                    dump(a);
  new(p);
  p^ := seg.segname;                   dump(p^);
  seg.segname := 'abcdefghijkl';
  p^ := seg.segname;                   dump(p^);
  dispose(p);
  for i := 0 to 7 do a[i] := 'z';
  a := n;                              dump(a);
  writeln(m.cmd = $41414141);
end.
