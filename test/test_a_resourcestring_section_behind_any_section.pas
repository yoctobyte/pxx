{ behind var, type and threadvar }
{$mode objfpc}{$H+}
var a: Integer = 3;
resourcestring sA = 'x'; sB = 'y';
type T = Integer;
resourcestring sC = 'z';
threadvar q: Integer;
resourcestring sD = 'w';
var b: T;
procedure P; begin WriteLn(sA, sB, sC, sD, a); end;
begin P; end.
