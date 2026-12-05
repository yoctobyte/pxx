{ PUnicodeChar is FPC's other name for PWideChar (system unit: PUnicodeChar =
  ^UnicodeChar, UnicodeChar = WideChar): declaration, cast, SizeOf, indexing,
  assignment between the two names, and a function result -- the FPC
  widestr.pas:43 shape. Output is fpc 3.2.2's. }
program punicodechar_is_pwidechar;
{$mode objfpc}{$H+}
{$define PXX_WIDE_PAYLOAD}   { pxx: a WideString holds UTF-16, as in fpc; fpc ignores it }
type
  TWideBuf = class
    data: array of WideChar;
    function AsPtr: PUnicodeChar;
  end;
function TWideBuf.AsPtr: PUnicodeChar;
begin
  Result := @data[0];
end;
var b: TWideBuf; p: PUnicodeChar; q: PWideChar; w: UnicodeString;
begin
  b := TWideBuf.Create;
  SetLength(b.data, 4);
  b.data[0] := 'h'; b.data[1] := 'i'; b.data[2] := '!'; b.data[3] := #0;
  p := b.AsPtr;
  q := p;
  p := q;
  writeln(SizeOf(PUnicodeChar) = SizeOf(Pointer), ' ', Ord(p[1]), ' ', Ord(q^));
  Inc(p);
  writeln(Ord(p^), ' ', p - q);
  w := 'xyz';
  p := PUnicodeChar(w);
  writeln(Ord(p[2]));
  b.Free;
end.
