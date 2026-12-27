{ defaults, case labels, variants }
{$mode objfpc}{$H+}
uses arraysizeunit;
type S5 = string[5]; E = (a, b, c); ST = set of E; TC = class x: Integer; end; TP = ^Integer; TA2 = array[E] of S5;
var g: array[0..4] of Word; g2: array[1..2, 1..3] of LongInt; w: Word;
const C1 = SizeOf(S5); C2 = SizeOf(g); C3 = SizeOf(arraysizeunit.TU); C4 = SizeOf(g2) div SizeOf(LongInt); C5 = SizeOf(TA2); C6 = SizeOf(TC) + SizeOf(TP); C7 = SizeOf(E); C8 = SizeOf(w); K: array[0..SizeOf(g) - 1] of Byte = (1, 2, 3, 4, 5, 6, 7, 8, 9, 10);
type T = record case Integer of 0: (x: TU); 1: (y: array[0..SizeOf(TU) - 1] of Byte); end; TBuf = array[0..SizeOf(T) div 2 - 1] of Word;
procedure P(n: Integer = SizeOf(TU)); var loc: array[0..6] of Int64; q: array[0..SizeOf(loc) - 1] of Byte; begin WriteLn(n, ' ', High(q)); case n of SizeOf(TU): WriteLn('tu'); end; end;
begin WriteLn(C1, ' ', C2, ' ', C3, ' ', C4, ' ', C5, ' ', C6, ' ', C7, ' ', C8, ' ', SizeOf(K), ' ', SizeOf(T), ' ', High(TBuf), ' ', CU); P; end.
