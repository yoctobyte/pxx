{ constants, defaults and array elements }
{$mode objfpc}
uses Math;
const N = NaN; I = Infinity; J = -Infinity;
procedure P(a: Double = NaN; b: Double = Infinity; c: Double = NegInfinity); begin WriteLn(IsNan(a), IsInfinite(b), b > 0, c < 0); end;
const T: Double = NaN; A: array[0..1] of Double = (Infinity, NaN);
begin P; P(1, 2, 3); P(NaN); WriteLn(IsNan(N), I > 1, J < 1, IsNan(T), A[0] > 5, IsNan(A[1])); end.
