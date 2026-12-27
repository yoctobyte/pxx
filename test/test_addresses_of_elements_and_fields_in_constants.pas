{ in records, arrays and plain constants }
{$mode objfpc}{$H+}
type PI = ^Integer; TR = record P: PI; Q: PI; N: Integer; end; TE = record A, B: Integer; end; PE = ^TE;
const T: array[0..4] of Integer = (1, 2, 3, 4, 5); E: array[0..2] of TE = ((A: 1; B: 2), (A: 3; B: 4), (A: 5; B: 6)); M: array[0..1, 0..2] of Integer = ((1, 2, 3), (4, 5, 6));
 R: TR = (P: @T[0]; Q: @T[2]; N: 9); G: PI = @T[3]; GA: array[0..1] of PI = (@T[1], @T[4]); H: PE = @E[1]; F: PI = @E[2].B; X: PI = @M[1, 2]; Y: PI = @M[1][0];
 S1: record L: PE; end = (L: @E);
var V: array[1..3] of Byte = (7, 8, 9); PV: ^Byte = @V[2];
begin WriteLn(R.P^, R.Q^, R.N, G^, GA[0]^, GA[1]^, H^.A, F^, X^, Y^, S1.L^.B, PV^); end.
