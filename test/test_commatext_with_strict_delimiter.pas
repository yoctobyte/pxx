{ CommaText honours StrictDelimiter }
{$mode objfpc}{$H+}
uses Classes;
var l: TStringList;
begin
  l := TStringList.Create; l.CommaText := 'a b,c "d e",f'; WriteLn(l.Count);
  l.StrictDelimiter := True; l.CommaText := 'a b,c d,"e,f"'; WriteLn(l.Count, '|', l[0], '|', l[2]); WriteLn(l.CommaText); l.Free;
end.
