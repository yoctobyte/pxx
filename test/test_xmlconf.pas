{ XMLConf }
{$mode objfpc}{$H+}
uses {$ifdef FPC}cwstring,{$endif} DOM, XMLConf, Classes, SysUtils;
var c: TXMLConfig; m: TStringStream; k: Integer;
procedure Show(const t: string); var s: TStringStream; begin s := TStringStream.Create(''); c.SaveToStream(s); WriteLn('--', t, ' ', c.Modified); WriteLn(s.DataString); s.Free; end;
procedure Num(i: Integer);
begin
  try
    case i of
      1: c.SetValue('/', 'x');
      4: c.SetValue('a/', 'x');
      5: WriteLn(c.GetValue('a/', 'dd'));
      7: c.CloseKey;
      8: c.OpenKey('');
      9: c.LoadFromFile('/tmp/none.xml');
      11: c.RootName := 'cfg';
      14: c.DeletePath('zz/yy');
      15: c.DeleteValue('zz/yy');
    end;
    WriteLn(i, ' ok');
  except on e: Exception do WriteLn(i, ' ', e.ClassName, ' ', e.Message); end;
end;
begin
  c := TXMLConfig.Create(nil);
  WriteLn(c.RootName, c.StartEmpty, c.ReadOnly, c.Modified, '|', c.FileName);
  c.SetValue('window/width', 640); c.SetValue('/window/height', 480); c.SetValue('window/title', 'A & "B"');
  c.SetValue('window/pos/max', True); c.SetValue('top', 'x'); c.SetValue('flag', False);
  Show('set');
  WriteLn(c.GetValue('window/width', 1), ' ', c.GetValue('window/none', 7), ' ', c.GetValue('window/title', ''), ' ', c.GetValue('window/pos/max', False), ' ', c.GetValue('flag', True), ' ', c.GetValue('top', 3), ' ', c.GetValue('top', True), c.GetValue('nil', 'def'));
  c.SetDeleteValue('window/width', 5, 5); c.SetDeleteValue('window/height', 5, 6); c.SetDeleteValue('flag', True, True); c.SetDeleteValue('top', 'n', 'm');
  Show('delval');
  c.OpenKey('window'); c.SetValue('in', 1); c.SetValue('/abs', 2); c.OpenKey('deep/er'); c.SetValue('v', 'w'); c.CloseKey; c.SetValue('q', 'r'); WriteLn(c.GetValue('in', 0)); c.OpenKey('/root2'); c.SetValue('z', 1); c.ResetKey; c.SetValue('y', 1);
  Show('keys');
  c.DeletePath('window/deep'); c.DeleteValue('window/pos/max'); Show('delp');
  c.DeletePath('window'); Show('delw');
  for k := 1 to 15 do Num(k);
  Show('end');
  c.Clear; Show('clear');
  c.FileName := 'test_xmlconf_tmp.xml'; c.SetValue('a/b', 'saved'); c.Flush; WriteLn(c.Modified); c.Free;
  c := TXMLConfig.Create(nil); c.RootName := 'cfg'; try c.FileName := 'test_xmlconf_tmp.xml'; WriteLn(c.RootName, c.GetValue('a/b', '?')); except on e: Exception do WriteLn(e.ClassName, ' ', e.Message); end; c.Free;
  c := TXMLConfig.Create(nil); try c.FileName := 'test_xmlconf_tmp.xml'; WriteLn(c.RootName, c.GetValue('a/b', '?')); except on e: Exception do WriteLn(e.ClassName, ' ', e.Message); end;
  c.ReadOnly := True; try c.SetValue('a/b', 'no'); WriteLn(c.GetValue('a/b', '?'), c.Modified); except on e: Exception do WriteLn(e.ClassName, ' ', e.Message); end;
  c.StartEmpty := True; WriteLn(c.GetValue('a/b', '?')); c.Free;
  DeleteFile('test_xmlconf_tmp.xml');
end.
