{ records, arrays, short strings, in constants }
{$mode objfpc}
type PE = ^TE; TE = record a, b, c: Integer; end; PA = ^TA; TA = array[0..4] of Word; PS = ^TS; TS = string[10]; PI = ^Byte; PPE = ^PE;
TB = class private type PN = ^TN; TN = record a, b, c, d: Integer; end; public procedure Z; end;
procedure TB.Z; begin WriteLn(SizeOf(PN^), ' ', SizeOf(PN(nil)^), ' ', SizeOf(PN(nil)^.d)); end;
const C = SizeOf(PE^); C2 = SizeOf(PA^) * 2;
var x: array[0..SizeOf(PI^)] of Byte;
begin WriteLn(SizeOf(PE(nil)^), ' ', SizeOf(PA(nil)^), ' ', SizeOf(PS(nil)^), ' ', SizeOf(PI(nil)^), ' ', SizeOf(PPE(nil)^) = SizeOf(Pointer)); WriteLn(SizeOf(PE^), ' ', SizeOf(PA^), ' ', SizeOf(PS^), ' ', SizeOf(PI^), ' ', SizeOf(PPE^) = SizeOf(Pointer), ' ', C, ' ', C2, ' ', SizeOf(x));
TB.Create.Z; end.
