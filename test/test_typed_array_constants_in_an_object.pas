{ typed constants of an object file }
{$mode objfpc}{$H+}
program kq;
type
  TRow = record Id: Integer; W: Word; F: Double; B: Boolean; C: Char; end;
  TPt = packed record x, y: SmallInt; end;
  TFn = function(a: Integer): Integer;
const
  Table: array[0..7] of Integer = (3, 1, 4, 1, 5, 9, 2, 6);
  Words: array[0..3] of Word = (65535, 2, 3, 4);
  Rows: array[0..2] of TRow = ((Id: 1; W: 7; F: 1.5; B: True; C: 'a'), (Id: -2; W: 8; F: 2.25; B: False; C: 'b'), (Id: 3; W: 9; F: -0.5; B: True; C: 'c'));
  One: TPt = (x: -5; y: 12);
  Names: array[0..2] of string = ('zero', 'one', 'three');
  Grid: array[0..1, 0..2] of Byte = ((1, 2, 3), (4, 5, 250));
  Ps: array[0..1] of PChar = ('ab', 'cde');
var Count: Integer = 40;
function kosum(i: Integer): Integer; cdecl;
var k: Integer;
begin
  Result := Table[i] * 1000 + Words[i and 3] + Rows[i mod 3].Id * 10 + Trunc(Rows[i mod 3].F * 4) + Rows[i mod 3].W + Ord(Rows[i mod 3].C) + One.x + One.y + Length(Names[i mod 3]) + Grid[1, i mod 3];
  for k := 0 to 1 do Inc(Result, Ord(Ps[k][1]));
  Inc(Count); Inc(Result, Count); if Rows[i mod 3].B then Inc(Result);
end;
var i: Integer;
begin
  for i := 0 to 7 do WriteLn(kosum(i));
end.
