{$mode objfpc}{$H+}
uses {$ifndef PXX}{$ifdef UNIX}cwstring,{$endif}{$endif} SysUtils, StrUtils;
var s, t: string; i: Integer;
procedure R(const x: string);
var a: Integer; st: TRomanConversionStrictness;
begin
  Write(x, ':');
  for st := rcsStrict to rcsDontCare do begin a := -7; if TryRomanToInt(x, a, st) then Write(a, ' ') else Write('- '); end;
end;
procedure B(start, len: Integer; const w: string; o: TStringSearchOptions);
var p: PChar;
begin
  p := SearchBuf(PChar(s), Length(s), start, len, w, o);
  if p = nil then Write('nil ') else Write(p - PChar(s), ' ');
end;
begin
  WriteLn(Soundex('Ashcraft'), ' ', Soundex('Pfister'), ' ', Soundex('Honeyman'), ' ', Soundex('Gauss-Hoff'), ' ', Soundex('x1y'), ' ', Soundex('lloyd'), ' ', Soundex('1abc'), ' ', Soundex('Tuttwhtt', 6), ' ', SoundexInt('Robert', 6), ' ', DecodeSoundexInt(SoundexInt('Robert', 6)), ' ', SoundexInt('R', 1), ' ', DecodeSoundexInt(SoundexInt('R', 1)), ' ', SoundexInt('Zoo', 3));
  R('IIII'); R('IIIII'); R('VV'); R('IX'); R('VIIII'); R('MMMM'); R('MMMMM'); R('IM'); R('XM'); R('IXI'); R('LXXXX'); R('IVI'); R('IIX'); R('abc'); R(''); R('MDCLXVI'); WriteLn;
  WriteLn(Numb2USA('-1234'), ' ', Numb2USA('1'), ' ', Numb2USA(''), ' ', Numb2USA('1234.5'));
  s := 'ab  cd ef '; t := Copy2SymbDel(s, ' '); WriteLn(t, '|', s, '|'); s := 'nosep'; t := Copy2SymbDel(s, '='); WriteLn(t, '|', s, '|'); s := ' lead x'; t := Copy2SpaceDel(s); WriteLn(t, '|', s, '|');
  for i := 0 to 7 do Write(RPosEx('an', 'banana', i), ' '); for i := 0 to 6 do Write(RPosEx('a', 'banana', i), ' '); WriteLn(RPos('', 'abc'), NPos('', 'abc', 1), NPos('aa', 'aaaa', 2), PosEx('', 'abc', 1), PosEx('a', 'aaa'), PosEx('a', 'aaa', 9));
  s := 'foo bar foobar foo'; B(0, 0, 'foo', [soDown, soWholeWord]); B(1, 0, 'foo', [soDown, soWholeWord]); B(0, 3, 'foo', [soDown]); B(18, 0, 'foo', []); B(17, 0, 'foo', []); B(15, 0, 'foo', []); B(14, 0, 'foo', [soWholeWord]); B(3, 0, 'foo', []); B(2, 0, 'foo', []); B(0, 0, '', [soDown]); B(5, 4, 'BAR', [soDown]); B(5, 4, 'BAR', [soDown, soMatchCase]); B(30, 0, 'foo', [soDown]); WriteLn;
  WriteLn(StringsReplace('aabb', ['a', 'b'], ['1', '2'], []), ' ', StringsReplace('abab', ['a', 'ab'], ['2', '1'], [rfReplaceAll]), ' ', StringsReplace('bba', ['a', 'b'], ['1', '2'], []));
  try s := StringsReplace('a', ['a', 'b'], ['1'], []); WriteLn(s); except on e: Exception do WriteLn(e.ClassName, ' ', e.Message); end;
  try WriteLn(RomanToInt('zz')); except on e: Exception do WriteLn(e.ClassName, ' ', e.Message); end;
  s := StringReplace('a.b.c', '.', '-', [rfReplaceAll], i); WriteLn(s, i); s := StringReplace('a.b.c', '.', '-', [], i); WriteLn(s, i);
  for s in SplitCommandLine('ab "c d" ''e f''  g"h i"j ""') do Write('[', s, ']'); WriteLn;
  WriteLn(StuffString('abc', 2, 10, 'X'), ' ', DelSpace('a'#9' b'), '|', Tab2Space(#9, 0), '|', PadCenter('abcdef', 3), '|', FindPart('', 'abc'), FindPart('abcd', 'abc'), FindPart('??', 'abc'), IsWild('abc', 'a*c*', False), IsWild('abc', '', False), IsWild('', '*', False), IsWild('ab', 'a**b', False), IsWild('axxbyc', 'a*b?c', False), '|', AnsiProperCase('a.bC d', ['.']), '|', Dec2Numb(0, 0, 2), '|', IntToBin(-1, 32), '|', IntToBin(5, 2), '|', IntToBin(Int64(-1), 64), '|', IntToBin(5, 0, 0), '|', XorEncode('', 'ab'), '|', Numb2Dec('zz', 36), '|', DupeString('ab', 0), IfThen(True, 'q'), IfThen(False, 'q'), '|');
  try WriteLn(Hex2Dec('xyz')); except on e: Exception do WriteLn(e.ClassName, ' ', e.Message); end;
end.
