{$mode objfpc}{$H+}
program test_character_to_string_casts;
type TA = AnsiString; TW = WideString; TS = string;
var c: Char; w: WideChar; a: AnsiString; ws: WideString;
begin c := 'q'; w := 'z';
WriteLn(AnsiString(w), WideString(w), UnicodeString(w), String(w), TA(w), TW(w), TS(w), UTF8String(w));
WriteLn(AnsiString(c), WideString(c), UnicodeString(c), String(c), TA(c), TW(c), TS(c), UTF8String(c));
WriteLn(Length(AnsiString(w)), Length(TA(c)), Length(String(w)), Length(WideString(w)));
a := AnsiString(w) + String(c) + TA(w); WriteLn(a, Length(a)); ws := WideString(w) + TW(c); WriteLn(ws, Length(ws)); WriteLn(TA(w)[1], String(w)[1], AnsiString(c)[1]);
end.
