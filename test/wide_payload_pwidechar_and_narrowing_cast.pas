{ Under PXX_WIDE_PAYLOAD: a PWideChar assigned to a UnicodeString carries its
  length, AnsiString(w) narrows rather than relabelling the UTF-16 bytes, and
  (on wasm32) a UnicodeString assignment no longer lowers to `unreachable`.
  Output is fpc 3.2.2's. bug-a-three-wide-payload-unicodestring-paths-are-wrong }
program ws;
{$mode objfpc}{$H+}
{$define PXX_WIDE_PAYLOAD}
var a: array[0..3] of WideChar; q: PWideChar; w: UnicodeString; s: AnsiString;
begin
  a[0] := 'h'; a[1] := 'i'; a[2] := '!'; a[3] := #0;
  q := @a[0];
  w := q;
  writeln(Length(w));
  writeln(Ord(w[1]), ' ', Ord(w[3]));
  s := AnsiString(w);
  writeln(Length(s), ' ', s);
  w := 'abc';
  s := AnsiString(w);
  writeln(Length(s), ' ', s);
  s := w;
  writeln(Length(s), ' ', s);
end.
