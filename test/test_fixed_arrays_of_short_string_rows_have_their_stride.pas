{ `array[0..1] of TF`, TF = array[1..2] of string[7]: 8-byte slots. }
{$mode objfpc}{$H+}
type TF = array[1..2] of string[7];
procedure F(const a: array of TF); begin WriteLn('F ', PtrUInt(@a[1]) - PtrUInt(@a[0]), ' ', PtrUInt(@a[0][2]) - PtrUInt(@a[0][1])); end;
var d: array of TF; f1: array[0..1] of TF; g: TF; f2: array[0..1, 1..2] of string[7];
begin SetLength(d, 2); WriteLn(PtrUInt(@d[1]) - PtrUInt(@d[0]), ' ', PtrUInt(@d[0][2]) - PtrUInt(@d[0][1])); F(d);
f1[1][2] := 'fix'; WriteLn(f1[1][2], PtrUInt(@f1[1]) - PtrUInt(@f1[0]), ' ', PtrUInt(@f1[0][2]) - PtrUInt(@f1[0][1])); 
f2[1][2] := 'fix'; WriteLn(f2[1][2], PtrUInt(@f2[1]) - PtrUInt(@f2[0]), ' ', PtrUInt(@f2[0][2]) - PtrUInt(@f2[0][1])); 
f1[1][1] := 'one'; d[0] := f1[1]; WriteLn(d[0][1], d[0][2]); g := f1[1]; WriteLn(g[1], g[2]); f1[0] := f1[1]; WriteLn(f1[0][1], f1[0][2]);
end.
