{ fpc 3.2.2's system-unit Utf8CodePointLen: hand-picked sequences at every
  look-ahead, and 4000 generated buffers biased to lead, continuation and
  combining-mark bytes, with and without the combining-mark flag. Output is
  fpc 3.2.2's. feature-b-defaultsystemcodepage-and-utf8codepointlen-in-the-system-surface }
program utf8codepointlen_matches_fpc;
uses sysutils;
{$mode objfpc}
const
  pool: array[0..23] of byte = ($41, $7F, $80, $8F, $A0, $AF, $B7, $BF, $C2, $CC,
    $CD, $CF, $DC, $DF, $E1, $E2, $E3, $EF, $AA, $83, $B8, $F0, $F8, $FF);
  fixed: array[0..9] of AnsiString = (
    'a', #$C3#$A9, #$E2#$82#$AC, #$F0#$9F#$98#$80, 'e'#$CC#$81, 'a'#$E1#$AA#$B0,
    'x'#$E2#$83#$90'y', #$FF, #$F8#$80#$80#$80#$80, 'e'#$CC);
var
  buf: array[0..7] of AnsiChar;
  seed: longword;
  i, j, la, sum: longint;
  f: boolean;
  r: SizeInt;
  line: AnsiString;
begin
  for i := 0 to High(fixed) do
  begin
    line := '';
    for la := 0 to Length(fixed[i]) + 1 do
      for f := False to True do
        line := line + ' ' + IntToStr(Utf8CodePointLen(PAnsiChar(fixed[i]), la, f));
    writeln(i, ':', line);
  end;
  seed := 12345;
  sum := 0;
  for i := 1 to 4000 do
  begin
    for j := 0 to 6 do
    begin
      seed := seed * 1103515245 + 12345;
      buf[j] := AnsiChar(pool[(seed shr 16) mod 24]);
    end;
    buf[7] := #0;
    for la := 0 to 6 do
      for f := False to True do
      begin
        r := Utf8CodePointLen(@buf[0], la, f);
        sum := (sum * 31 + r + 7) and $FFFFFF;
      end;
    if i mod 1000 = 0 then writeln(i, ' ', sum);
  end;
end.
