{ PWideChar / PUnicodeChar of an operand that is NOT a string: a dynamic
  array of word (FPC widestr.pas:229, `punicodechar(r.data)`), a typed
  pointer, an untyped pointer. A reinterpret, as for PChar, with or without
  the wide-payload define. Output is fpc 3.2.2's.
  bug-p-pwidechar-of-a-non-string-is-refused-without-the-wide-payload-define }
program pwidechar_of_a_non_string;
{$mode objfpc}
type
  TWArr = array of word;
  TRec = class
    data: TWArr;
  end;
var
  a: TWArr;
  r: TRec;
  pw: ^word;
  p: Pointer;
  u: PUnicodeChar;
  n: SizeUInt;
  i: longint;
begin
  SetLength(a, 4);
  a[0] := 72; a[1] := 233; a[2] := 8364; a[3] := 0;
  u := PUnicodeChar(a);
  writeln(Ord(u[0]), ' ', Ord(u[1]), ' ', Ord(PWideChar(a)[2]), ' ', Ord(PUnicodeChar(a)^));
  pw := @a[1];
  writeln(Ord(PWideChar(pw)^), ' ', Ord(PUnicodeChar(pw)[1]));
  p := @a[2];
  writeln(Ord(PUnicodeChar(p)^));
  PWideChar(a)[2] := WideChar(500);
  PUnicodeChar(p)[1] := UnicodeChar(7);
  writeln(a[0], ' ', a[1], ' ', a[2], ' ', a[3]);
  r := TRec.Create;
  SetLength(r.data, 8);
  n := Utf8ToUnicode(punicodechar(r.data), 8, PAnsiChar('a'#$C3#$A9#$E2#$82#$AC), 6);
  write(n, ':');
  for i := 0 to 3 do write(' ', r.data[i]);
  writeln;
  r.Free;
end.
