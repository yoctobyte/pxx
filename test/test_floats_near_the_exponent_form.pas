{ FloatToStr from 1e-6 to 1e15. }
{$mode objfpc}{$H+}
uses SysUtils;
const A: array[0..11] of Double = (1e-5, 1.5e-5, 1.23456789e-5, 1e-6, 9.99e-6, 1.25e-4, 123456789012345, 999999999999999, 1e14, 1e15, 1e-4, 2e-5);
var i: Integer;
begin for i := 0 to 11 do WriteLn(FloatToStr(A[i]), ' ', FloatToStr(-A[i])); end.
