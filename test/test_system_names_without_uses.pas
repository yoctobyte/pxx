{ CP_UTF8, fmClosed, varInteger, SarLongint, ReadBarrier... }
{$mode objfpc}
var f: Text; w: Word; d: Cardinal; q: QWord; i: LongInt; s: string; c: UCS2Char;
begin
  writeln(CP_UTF8, ' ', CP_ACP, ' ', CP_NONE, ' ', CP_UTF16);
  writeln(fmClosed, ' ', fmInput, ' ', fmOutput, ' ', fmInOut);
  writeln(varEmpty, ' ', varInteger, ' ', varString, ' ', varArray);
  w := $1234; d := $12345678; q := $0102030405060708;
  writeln(SwapEndian(w), ' ', SwapEndian(d), ' ', SwapEndian(q));
  writeln(BEtoN(w), ' ', NtoBE(d), ' ', LEtoN(w), ' ', NtoLE(d));
  writeln(RolDWord(d), ' ', RorDWord(d, 4), ' ', RolQWord(q, 8), ' ', RorQWord(q));
  i := -16; writeln(SarLongint(i), ' ', SarLongint(i, 2), ' ', SarInt64(-256, 4), ' ', SarShortint(-8), ' ', SarSmallint(-32, 3));
  ReadBarrier; WriteBarrier; ReadWriteBarrier;
  writeln(IsMultiThread, ' ', IsLibrary, ' ', IsConsole, ' ', FileMode);
  writeln(LFNSupport, FileNameCaseSensitive);
  s := 'ab'; writeln(StringElementSize(s), ' ', UTF8ToAnsi(s), AnsiToUtf8(s));
  c := 'x'; writeln(c);
  writeln(BEtoN(LongInt(1)), ' ', SwapEndian(SmallInt(1)), ' ', SwapEndian(Int64(1)));
end.
