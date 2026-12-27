{ all option calls }
{$mode objfpc}{$H+}
uses Classes, SysUtils, CustApp;
var A: TCustomApplication; o, m, l: TStringList; r: string; x: TStringArray; i: Integer; lo: array of string; all: Boolean;
begin A := TCustomApplication.Create(nil); o := TStringList.Create; m := TStringList.Create; l := TStringList.Create; all := GetEnvironmentVariable('ALL') = '1';
 l.CommaText := GetEnvironmentVariable('LO'); SetLength(lo, l.Count); for i := 0 to l.Count - 1 do lo[i] := l[i];
 r := A.CheckOptions(GetEnvironmentVariable('SH'), lo, o, m, all); WriteLn('"', StringReplace(r, LineEnding, '|', [rfReplaceAll]), '" o=', o.CommaText, ' n=', m.CommaText);
 WriteLn(' s ', A.CheckOptions(GetEnvironmentVariable('SH'), lo, all) = r); x := A.GetNonOptions(GetEnvironmentVariable('SH'), lo); Write(' non'); for i := 0 to High(x) do Write(' ', x[i]); WriteLn; if Length(lo) > 0 then WriteLn(' 1 ', A.CheckOptions(GetEnvironmentVariable('SH'), l.DelimitedText)); 
 Write(' ', A.HasOption('h', 'help'), A.GetOptionValue('f', 'file')); x := A.GetOptionValues('f', 'file'); for i := 0 to High(x) do Write(' <', x[i], '>'); WriteLn; end.
