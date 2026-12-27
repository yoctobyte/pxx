{ ((-1) shl 1) + 1 }
{$mode objfpc}{$H+}
const X: array[0..4] of Integer = (0, ((-1) shl 1) + 1, ((-1) shl 2) + 1, (3), (2) * 4); Y: array[0..1, 0..1] of Integer = (((1), (2) + 1), ((3) - 1, 4)); Z: array[0..1] of Double = ((1.5) * 2, (2 + 1) / 2);
var V: array[0..2] of LongInt = ((1 shl 4) - 1, (5), -(6)); i: Integer;
begin for i in X do Write(i, ' '); WriteLn(Y[0, 0], Y[0, 1], Y[1, 0], Y[1, 1], ' ', Z[0]:0:1, ' ', Z[1]:0:1, ' ', V[0], ' ', V[1], ' ', V[2]); end.
