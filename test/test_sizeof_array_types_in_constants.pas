{ bounds, constants, string lengths }
{$mode objfpc}{$H+}
type JB = array[0..63] of SmallInt; TN = 0..(MaxInt div SizeOf(JB)) - 1; RW = array[TN] of JB; ROW = ^RW; TM = 1..SizeOf(JB); T4 = 0..SizeOf(JB) - 1; S = string[SizeOf(JB)];
 J2 = array[0..3, 0..4] of LongInt; T5 = 0..SizeOf(J2); J3 = array[0..5] of JB; T6 = 0..SizeOf(J3); R = record a: JB; b: Byte; end; T7 = 0..SizeOf(R); J4 = array[0..2] of R; T8 = 0..SizeOf(J4); J5 = array of Byte; T9 = 0..SizeOf(J5); J6 = array[1..3] of string[5]; T10 = 0..SizeOf(J6);
const C = SizeOf(JB); C2 = SizeOf(J3);
begin WriteLn(High(TN), ' ', SizeOf(RW), ' ', High(TM), ' ', High(T4), ' ', SizeOf(S), ' ', C, ' ', C2, ' ', High(T5), ' ', High(T6), ' ', High(T7), ' ', High(T8), ' ', High(T9), ' ', High(T10)); end.
