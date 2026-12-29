{ Find of an unsorted list, text behind a closing quote, the position after Size := }
{$mode objfpc}{$H+}
uses SysUtils, Classes;
var l: TStringList; i: Integer; f: TFileStream; n: string;
begin
  l := TStringList.Create;
  l.Delimiter := ';'; l.StrictDelimiter := True;
  l.DelimitedText := 'b=2;a=1;"c d"=3;';
  WriteLn(l.Count, ' ', l.CommaText);
  l.DelimitedText := '"a"b;"c";d';
  WriteLn(l.Count, ' ', l.CommaText);
  try
    WriteLn(l.Find('d', i));
  except
    on E: EListError do WriteLn(E.Message);
  end;
  l.Sorted := True;
  WriteLn(l.Find('d', i), ' ', i);
  l.Free;
  n := GetTempFileName;
  f := TFileStream.Create(n, fmCreate);
  for i := 1 to 10 do f.WriteByte(i);
  f.Position := 3; f.Size := 6; WriteLn(f.Position);
  f.Size := 20; WriteLn(f.Position, ' ', f.Size);
  f.Position := 0; WriteLn(f.ReadByte);
  f.Free;
  DeleteFile(n);
end.
