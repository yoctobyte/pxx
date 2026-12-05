{ FPC's system-unit SwapEndian and the four endian conversions, overloaded
  by argument type and returning it: SmallInt, Word, LongInt, DWord, Int64,
  QWord. On a little-endian target (every pxx target) BEtoN/NtoBE swap and
  LEtoN/NtoLE are the identity. FPC entfile.pas:803 and ppu.pas use them 750
  times. Output is fpc 3.2.2's. }
program swapendian_and_the_endian_conversions;
{$mode objfpc}
type
  TEntry = record id: byte; size: longint; nr: word; end;
var
  si: smallint; w: word; li: longint; dw: dword; i6: int64; q: qword;
  e: TEntry;
begin
  si := -2; w := $1234; li := -2; dw := $11223344;
  i6 := $0102030405060708; q := qword($F102030405060708);
  writeln(SwapEndian(si), ' ', SwapEndian(w), ' ', SwapEndian(li), ' ', SwapEndian(dw));
  writeln(SwapEndian(i6), ' ', SwapEndian(q));
  writeln(SwapEndian(SwapEndian(li)) = li, ' ', SwapEndian(SwapEndian(q)) = q);
  writeln(BEtoN(w), ' ', NtoBE(dw), ' ', LEtoN(li), ' ', NtoLE(q));
  e.size := $00000100; e.nr := $0102;
  e.size := SwapEndian(e.size);
  e.nr := NtoBE(e.nr);
  writeln(e.size, ' ', e.nr);
  writeln(SizeOf(SwapEndian(si)), ' ', SizeOf(SwapEndian(i6)));
end.
