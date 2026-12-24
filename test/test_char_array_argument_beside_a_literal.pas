{$mode objfpc}{$H+}
function F(a, b: PChar; n: Integer): Integer; begin b[0] := a[0]; b[1] := a[1]; Result := n; end;
function G(b: PChar): Integer; begin Result := Ord(b[0]); end;
function H(a, b: PChar): Integer; begin Result := Ord(a[0]) + Ord(b[1]); end;
var b: array[0..3] of Char; s: string;
begin
  WriteLn(F('4142', b, 2), b[0]); WriteLn(G(b)); s := 'xy'; WriteLn(H(PChar(s), b)); WriteLn(H(b, b)); WriteLn(F(PChar(s), b, 2)); F('ab', b, 2); WriteLn(b[1]);
end.
