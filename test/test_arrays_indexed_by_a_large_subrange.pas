{ over 65535, negative, MaxInt div SizeOf }
{$mode objfpc}{$H+}
type TI = 0..100000; TN = -70000..70000; TA = array[TI] of Byte; TB = array[TN] of Word; TC = array[0..(MaxInt div SizeOf(Integer)) - 1] of Integer; PC = ^TC; TBig = 0..(MaxInt div SizeOf(Byte))-1; TD = array[TBig] of Byte; PD = ^TD;
var a: TA; b: TB; p: PC; q: PD; i: TI;
begin a[100000] := 7; a[70000] := 5; b[-70000] := 3; b[70000] := 9; WriteLn(a[100000], a[70000], b[-70000], b[70000], ' ', SizeOf(TA), ' ', SizeOf(TB), ' ', Low(b), ' ', High(b), ' ', SizeOf(TC), ' ', SizeOf(TD)); GetMem(p, 40); q := PD(p); p^[9] := 258; WriteLn(q^[36], q^[37], p^[9]); for i := 99999 to High(a) do Write(a[i], ' '); WriteLn; FreeMem(p); end.
