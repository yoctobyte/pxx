{ The unit exists. }
program cw1;
{$mode objfpc}{$H+}
uses cwstring, SysUtils;
var w: UnicodeString; s: string;
begin
  w := 'plain'; s := UTF8Encode(w); WriteLn(s, Length(s)); WriteLn(LowerCase('ABC'));
end.
