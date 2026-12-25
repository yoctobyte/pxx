{ A string or set constant of the program wins over a used unit's constant of another kind. }
{$mode objfpc}{$H+}
uses SysUtils, Math;
const
  PathSeparator = 'mine';      { SysUtils: a char }
  MaxLongint = 'big';          { System: an integer }
  Pi2 = 'two';
  Infinity = 'inf';            { Math: a real }
  DirectorySeparator = [1, 5]; { SysUtils: a char }
  A: string = PathSeparator;
  B = PathSeparator + '!';
  C: array[0..1] of string = (Infinity, 'x');
procedure P(const s: string = PathSeparator);
const Infinity = 3;
begin
  WriteLn(s, ' ', Infinity);
end;
begin
  P;
  WriteLn(PathSeparator, ' ', MaxLongint, ' ', Pi2, ' ', Infinity, ' ', A, ' ', B, ' ', C[0]);
  WriteLn(5 in DirectorySeparator, 2 in DirectorySeparator);
end.
