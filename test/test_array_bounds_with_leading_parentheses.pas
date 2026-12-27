{ fields, variables, locals }
{$mode objfpc}{$H+}
type TR = record a: array[0..((10 * 5 + 3) div 4) - 1] of Byte; b: array[2..(2 + 2) * 2] of Word; end; TC = class f: array[0..((10 * 5 + 3) div 4) - 1] of Byte; g: array[1..(2), 0..(1 + 2) - 1] of Byte; end;
var v: array[0..((10 * 5 + 3) div 4) - 1] of Byte; r: TR; c: TC; procedure P; var l: array[1..((3)) * 2] of Word; begin WriteLn(SizeOf(l)); end;
begin c := TC.Create; WriteLn(SizeOf(v), ' ', SizeOf(TR), ' ', Low(r.b), ' ', High(r.b), ' ', High(c.f), ' ', SizeOf(c.g)); P; end.
