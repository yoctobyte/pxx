{$mode objfpc}{$H+}
program test_text_conversions_to_short_strings;
type TS3 = string[3];
var c: Char; wc: WideChar; ss: ShortString; t: TS3; a: AnsiString; ws: WideString; p: PChar; sg: Single; r: LongWord;
procedure Q(x: ShortString); begin WriteLn(x, Length(x)); end;
procedure Q3(const x: TS3); begin WriteLn(x, Length(x)); end;
begin c := 'a'; wc := 'b'; ss := 'abc'; t := 'xy'; a := 'hello'; ws := 'wide'; p := 'pch'; sg := 1.5;
Q(c); Q(wc); Q(ss); Q(t); Q(a); Q(ws); Q(p); Q3(c); Q3(wc); Q3(ss); Q3(t); Q3(a); Q3(ws); Q3(p);
WriteLn(ShortString(c)); WriteLn(ShortString(ss)); WriteLn(ShortString(a)); WriteLn(ShortString(t)); WriteLn(ShortString(ws)); WriteLn(ShortString(p)); WriteLn(Length(ShortString(a)));
ss := ShortString(a) + ShortString(c); WriteLn(ss);
WriteLn(LongInt(sg), ' ', LongWord(sg)); r := LongWord(sg) shr 23; WriteLn(r); LongInt(sg) := $40000000; WriteLn(sg:0:1); WriteLn(Single(r):0:1);
end.
