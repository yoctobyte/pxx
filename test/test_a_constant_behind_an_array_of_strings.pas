{ a constant behind an array of strings keeps its first bytes (32-bit targets) }
{$mode objfpc}{$H+}
program r3;
const Names: array[0..2] of string = ('zero', 'one', 'three'); Grid: array[0..1, 0..2] of Byte = ((1, 2, 3), (4, 5, 250));
function g(i: Integer): Integer; begin Result := Grid[1, i mod 3]; end;
function g2(i: Integer): Integer; begin Result := 7 + Grid[1, i]; end;
function g3(i: Integer): Integer; begin Result := 7 + Grid[1, i mod 3]; end;
function n(i: Integer): Integer; begin Result := 7 + Length(Names[i mod 3]); end;
function n2(i: Integer): Integer; begin Result := Length(Names[i]) + Grid[1, i]; end;
function n3(i: Integer): Integer; begin Result := Length(Names[i mod 3]) + Grid[1, i mod 3]; end;
var i: Integer;
begin for i := 0 to 2 do WriteLn(g(i), ' ', g2(i), ' ', g3(i), ' ', n(i), ' ', n2(i), ' ', n3(i)); end.
