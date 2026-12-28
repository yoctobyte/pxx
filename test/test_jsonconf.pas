{ jsonConf }
{$mode objfpc}{$H+}
uses {$ifdef FPC}cwstring,{$endif} jsonConf, Classes, SysUtils;
var c: TJSONConfig; l: TStringList; k: Integer;
procedure Num(i: Integer);
begin
  try
    case i of
      1: c.SetValue('/', 'x');
      2: c.SetValue('', 'x');
      3: c.SetValue('a//b', 'x');
      4: c.SetValue('win/width/sub', 5);
      5: c.OpenKey('nokey', False);
      7: c.CloseKey;
      8: c.DeletePath('zz');
      9: c.DeleteValue('zz/yy');
      10: WriteLn(c.GetValue('win', 'def'));
      11: WriteLn(c.GetValue('win/width', 'def'));
      12: WriteLn(c.GetValue('win/title', 7));
      13: WriteLn(c.GetValue('win/width', True));
      14: WriteLn(c.GetValue('win/f', 1.5):0:3);
      15: WriteLn(c.GetValue('win/f', 3));
      16: WriteLn(c.GetValue('numstr', 3));
      17: c.OpenKey('win/width', True);
    end;
    WriteLn(i, ' ok');
  except on e: Exception do WriteLn(i, ' ', e.ClassName, ' ', e.Message); end;
end;
procedure Show(const t: string); var s: TStringList; begin WriteLn('--', t, ' ', c.Modified); c.Flush; s := TStringList.Create; s.LoadFromFile(c.FileName); Write(s.Text); s.Free; end;
begin
  DeleteFile('test_jsonconf_tmp.json');
  c := TJSONConfig.Create(nil); WriteLn(c.Formatted, c.FormatIndentSize, c.Modified, '|', c.FileName);
  c.Formatted := True; c.FileName := 'test_jsonconf_tmp.json';
  c.SetValue('win/width', 640); c.SetValue('/win/title', 'A "q" \'); c.SetValue('win/max', True); c.SetValue('win/f', 2.25); c.SetValue('win/big', Int64(12345678901234)); c.SetValue('top', 'x'); c.SetValue('numstr', '42');
  l := TStringList.Create; l.Add('one'); l.Add('two=2'); c.SetValue('list', l); l.Clear; l.Add('k=v'); l.Add('k2=v2'); c.SetValue('obj', l, True);
  Show('set');
  WriteLn(c.GetValue('win/width', 0), c.GetValue('/win/title', ''), c.GetValue('win/max', False), c.GetValue('win/big', Int64(0)), c.GetValue('none', 'dd'), c.GetValue('none', 9), c.GetValue('a/b/c', True));
  WriteLn(c.GetValue('list', l, ''), l.CommaText); WriteLn(c.GetValue('obj', l, ''), l.CommaText); WriteLn(c.GetValue('noo', l, 'a,b'), l.CommaText);
  c.EnumSubKeys('/', l); WriteLn(l.CommaText); l.Clear; c.EnumValues('/', l); WriteLn(l.CommaText); l.Clear; c.EnumValues('win', l); WriteLn(l.CommaText);
  c.OpenKey('win', False); WriteLn(c.GetValue('width', 1)); c.SetValue('/abs', 1); c.OpenKey('deep/er', True); c.SetValue('v', 1); c.CloseKey; WriteLn(c.GetValue('width', 1)); c.OpenKey('/obj', False); WriteLn(c.GetValue('k', '')); c.ResetKey; WriteLn(c.GetValue('top', ''));
  c.SetDeleteValue('win/width', 5, 5); c.SetDeleteValue('win/max', False, True); c.SetDeleteValue('top', 'm', 'n'); Show('keys');
  c.DeletePath('win/deep'); c.DeleteValue('win/f'); Show('del');
  for k := 1 to 17 do Num(k);
  c.ResetKey; Show('end'); c.Formatted := False; c.SetValue('q', 1); Show('plain');
  c.Free;
  c := TJSONConfig.Create(nil); c.FileName := 'test_jsonconf_tmp.json'; WriteLn(c.GetValue('q', 0), c.Modified); c.Clear; WriteLn(c.Modified, c.GetValue('q', 0)); c.Free;
  l.Text := '[1,2]'; l.SaveToFile('test_jsonconf_tmp.json'); c := TJSONConfig.Create(nil); try c.FileName := 'test_jsonconf_tmp.json'; except on e: Exception do WriteLn(e.ClassName, ' ', e.Message); end;
  l.Text := '{"a":'; l.SaveToFile('test_jsonconf_tmp.json'); try c.Reload; c.FileName := 'test_jsonconf_tmp.json'; except on e: Exception do WriteLn(e.ClassName, ' ', e.Message); end;
  c.Free; DeleteFile('test_jsonconf_tmp.json');
end.
