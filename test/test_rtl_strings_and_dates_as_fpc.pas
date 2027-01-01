program test_rtl_strings_and_dates_as_fpc; {$mode objfpc}{$H+} uses sysutils, strutils, dateutils; var i: Integer; l: LongWord; n: Int64; w: Word; b: Byte; s: SmallInt; k: Integer;
begin i := -5; l := 4000000000; n := -5; w := 65000; b := 200; s := -3;
writeln(HexStr(i, 10), ' ', HexStr(i, 4), ' ', HexStr(l, 10), ' ', HexStr(n, 16), ' ', HexStr(w, 6), ' ', HexStr(b, 2), ' ', HexStr(s, 12), ' ', HexStr(-1, 9), ' ', HexStr($FFFFFFFF, 9), ' ', HexStr(i + 1, 12), ' ', HexStr(i * 2, 4));
writeln(OctStr(i, 14), ' ', OctStr(n, 22), ' ', OctStr(l, 12), ' ', BinStr(i, 36), ' ', BinStr(n, 40), ' ', BinStr(b, 9), ' ', BinStr(s, 34));
writeln('[', ExcludeTrailingPathDelimiter('/'), '][', ExcludeTrailingPathDelimiter('/a/'), '][', ExcludeTrailingPathDelimiter(''), '][', ExcludeTrailingBackslash('/'), ']');
writeln(FloatToStrF(1.5, ffExponent, 5, 9), ' ', FloatToStrF(1.5, ffExponent, 5, 3), ' ', FloatToStrF(1.5, ffExponent, 5, 0));
for k := -3 to 3 do write(FormatDateTime('yyyy-mm-dd hh:nn:ss', IncMonth(1.5, k)), ' ', FormatDateTime('yyyy-mm-dd hh:nn:ss', IncMonth(-400.25, k * 5)), ' '); writeln;
writeln(StuffString('abcdef', 3, -1, 'X'), ' ', StuffString('abcdef', 3, 2, 'X'), ' ', StuffString('abcdef', 3, 0, 'X'), ' ', StuffString('abcdef', 9, 2, 'X'), ' ', StuffString('abcdef', 3, 99, 'X'));
writeln(RPosEx('a', 'banana', 6), RPosEx('a', 'banana', 7), RPosEx('a', 'banana', 5), RPosEx('an', 'banana', 4), RPosEx('an', 'banana', 5), RPosEx('b', 'banana', 1), RPosEx('b', 'banana', 0));
writeln(AnsiProperCase('abc bcd XYZ', ['a'..'c', ' ']), ' ', AnsiProperCase('hello wORLD', [' '])); end.
