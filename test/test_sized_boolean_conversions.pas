{$mode objfpc}{$H+}
program test_sized_boolean_conversions;
var b: Boolean; bb: ByteBool; wb: WordBool; lb: LongBool; i: Integer; bs: ByteBool; b16: Boolean16;
procedure P(x: Boolean); begin WriteLn(x, Ord(x)); end;
procedure PL(x: LongBool); begin WriteLn(x, Ord(x)); end;
function F: Boolean; begin F := lb; end;
function G: Boolean; begin Result := i = 3; Result := Result and lb; end;
function H(x: Boolean): LongBool; begin H := x; end;
begin lb := True; wb := True; bb := True; i := 3; WriteLn(Ord(lb), ' ', Ord(wb), ' ', Ord(bb));
b := lb; WriteLn(Ord(b), b); b := wb; WriteLn(Ord(b)); b := bb; WriteLn(Ord(b)); P(lb); P(bb); P(wb); WriteLn(Ord(F), Ord(G), Ord(H(b)));
lb := LongBool(4); WriteLn(lb); b := lb; WriteLn(Ord(b)); P(lb); bb := lb; WriteLn(Ord(bb)); lb := b; WriteLn(Ord(lb)); PL(b); PL(bb);
b := Boolean(lb); WriteLn(Ord(b)); bs := LongBool(256); WriteLn(Ord(bs)); b := not lb; WriteLn(Ord(b)); b := lb and wb; WriteLn(Ord(b)); if b = lb then WriteLn('eq'); if b = True then WriteLn('T');
end.
