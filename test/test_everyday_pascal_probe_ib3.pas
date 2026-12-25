{ Found by a batch of everyday programs. }
{$mode objfpc}{$H+}
procedure P; const L: array[0..1] of array[1..2] of Integer = ((1, 2), (3, 4)); var V: array[0..1] of array[0..1] of Byte = ((1, 2), (3, 4)); begin WriteLn(L[1][2], L[1, 1], V[1][0]); end; begin P; end.
