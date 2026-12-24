{$mode objfpc}{$H+}
program test_short_string_alias_casts;
type TSS = ShortString;
var c: Char; ss: ShortString; a: AnsiString; ws: WideString; p: PChar; t: string[3];
begin c := 'a'; ss := 'abc'; a := 'hello'; ws := 'wide'; p := 'pch'; t := 'xy';
WriteLn(TSS(c)); WriteLn(TSS(ss)); WriteLn(TSS(a)); WriteLn(TSS(ws)); WriteLn(TSS(p)); WriteLn(TSS(t)); WriteLn(Length(TSS(a))); ss := TSS(a) + TSS(c); WriteLn(ss); end.
