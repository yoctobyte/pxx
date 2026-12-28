{ PF = ^TF of a unit, in a program with its own TF }
{$mode objfpc}{$H+}
uses qualarr_types_b;
type TB = array[0..1] of Char; TF = array[0..1] of string; TR = record s: string; end;
var z: PB; f: PF; r: PR; b: array[0..2] of Byte = (1, 2, 3); w: array[0..3] of Word = (5, 6, 7, 8); i: array[0..1] of Integer = (9, 10); p: Pointer;
begin p := @b; f := @w; WriteLn(f^[2], SizeOf(f^)); r := @i; WriteLn(r^.b, SizeOf(r^)); end.
