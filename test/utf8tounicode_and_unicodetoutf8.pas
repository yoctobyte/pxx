{ fpc 3.2.2's system-unit raw-buffer transcoders, Utf8ToUnicode and UnicodeToUtf8,
  every overload, at every room size from 0, over valid, overlong, truncated,
  surrogate and 5/6-byte input. 3.2.2's rules are not trunk's: no terminator
  is stored and a pair that does not fit is skipped. Output is fpc 3.2.2's.
  feature-b-utf8tounicode-and-unicodetoutf8-in-the-system-surface }
program utf8tounicode_and_unicodetoutf8;
uses sysutils;
{$mode objfpc}
const
  inputs: array[0..13] of AnsiString = (
    'abc', 'a'#$C3#$A9'z', #$E2#$82#$AC'!', #$F0#$9F#$98#$80'x',
    #$C3'q', #$80#$80'a', #$E0#$80#$80'b', #$ED#$A0#$80'c',
    #$F4#$90#$80#$80'd', #$F0#$9F#$98, #$FF'e', #$F8#$80#$80#$80#$80'f',
    #$C0#$80'g', 'h'#$E2#$82);
var
  d: array[0..15] of UnicodeChar;
  o: array[0..15] of AnsiChar;
  w: array[0..7] of UnicodeChar;
  i, k, m: longint; n: SizeUInt;
  s: AnsiString;
begin
  for i := 0 to High(inputs) do
    for m := 0 to 4 do
    begin
      for k := 0 to 15 do d[k] := UnicodeChar($5555);
      n := Utf8ToUnicode(@d[0], m, PAnsiChar(inputs[i]), Length(inputs[i]));
      s := IntToStr(i) + '/' + IntToStr(m) + ' ' + IntToStr(n) + ':';
      for k := 0 to 5 do s := s + ' ' + IntToStr(Ord(d[k]));
      writeln(s, ' nil=', Utf8ToUnicode(nil, 0, PAnsiChar(inputs[i]), Length(inputs[i])));
    end;
  writeln(Utf8ToUnicode(@d[0], PAnsiChar('h'#$C3#$A9), 8), ' ', Ord(d[1]));
  w[0] := 'a'; w[1] := UnicodeChar($E9); w[2] := UnicodeChar($20AC);
  w[3] := UnicodeChar($D83D); w[4] := UnicodeChar($DE00);
  w[5] := UnicodeChar($DC00); w[6] := UnicodeChar($D800); w[7] := 'z';
  for m := 0 to 14 do
  begin
    for k := 0 to 15 do o[k] := '.';
    n := UnicodeToUtf8(@o[0], m, @w[0], 8);
    s := IntToStr(m) + ' ' + IntToStr(n) + ':';
    for k := 0 to 13 do s := s + ' ' + IntToStr(Ord(o[k]));
    writeln(s, ' nil=', UnicodeToUtf8(nil, 0, @w[0], 8));
  end;
  w[7] := #0;
  writeln(UnicodeToUtf8(@o[0], @w[0], 16));
end.
