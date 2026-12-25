{ Found by a batch of everyday programs. }
{$mode objfpc}{$H+}
const L: array[0..1] of array[0..2] of string = (('a', 'b', 'c'), ('d', 'e', 'f')); var i: Integer; begin for i := 0 to 2 do Write(L[1][i], L[0, i]); WriteLn(Length(L), High(L[0])); end.
