{ TIniFile and TMemIniFile: reading, writing, comments, quotes, dates, streams. }
{$mode objfpc}{$H+}
uses SysUtils, Classes, IniFiles;
var fn: string;
procedure Show(const t: string; l: TStrings); var i: Integer; begin Write(t, ':'); for i := 0 to l.Count - 1 do Write(' <', l[i], '>'); WriteLn; end;
procedure ShowFile; var l: TStringList; begin l := TStringList.Create; l.LoadFromFile(fn); Show('file', l); l.Free; end;
var l: TStringList; ini: TIniFile; m: TMemIniFile; c: TCustomIniFile; ms: TMemoryStream; ss: TStringStream; b: Byte; d: TDateTime;
begin
  fn := GetTempDir + 'pxx_ini_' + IntToStr(GetProcessID) + '.ini'; l := TStringList.Create;
  l.Text := '; head'#10'[Main]'#10'name = "Quoted value"'#10'; note'#10'n=0x1F'#10'loose line'#10'n2=$ff'#10'e='#10#10'[ Two ]'#10'x=1=2'#10'single='''#10'[empty]'#10'; only'#10; l.SaveToFile(fn);
  ini := TIniFile.Create(fn);
  WriteLn(ini.ReadString('main', 'NAME', '-'), '|', ini.ReadInteger('Main', 'n', 7), '|', ini.ReadInteger('Main', 'n2', 7), '|', ini.ReadInteger('Main', 'name', 7), '|', ini.ReadString('Main', 'e', 'def'), '|', ini.ReadString(' Two ', 'x', ''), '|', ini.ReadString(' Two ', 'single', ''), '|', ini.ReadString('nope', 'x', 'dflt'));
  ini.ReadSections(l); Show('sections', l); ini.ReadSection('Main', l); Show('keys', l); ini.ReadSectionValues('Main', l); Show('values', l); ini.ReadSectionValues('Main', l, [svoIncludeComments, svoIncludeQuotes]); Show('all', l); ini.ReadSectionRaw('Main', l); Show('raw', l);
  WriteLn(ini.SectionExists('Main'), ini.SectionExists('empty'), ini.SectionExists('zz'), ini.ValueExists('Main', 'E'), ini.ValueExists('Main', 'q'));
  ini.WriteBool('New', 'b', True); ini.WriteInteger('New', 'i', -5); ini.WriteFloat('New', 'f', 2.5); ini.WriteInt64('New', 'q', 5000000000); ini.WriteString('Main', 'name', 'plain'); ShowFile;
  WriteLn(ini.ReadBool('New', 'b', False), ini.ReadBool('New', 'zz', True), ini.ReadFloat('New', 'f', 0):0:2, ini.ReadInt64('New', 'q', 0)); ini.DeleteKey('New', 'i'); ini.EraseSection('empty'); ini.EraseSection('none'); ShowFile;
  ini.CacheUpdates := True; ini.WriteString('New', 'late', 'x'); ShowFile; ini.Free; ShowFile;
  m := TMemIniFile.Create(fn, [ifoStripComments, ifoStripInvalid, ifoFormatSettingsActive]); m.GetStrings(l); Show('mem', l); d := EncodeDate(2024, 2, 9) + EncodeTime(13, 5, 7, 0);
  m.WriteDate('d', 'date', d); m.WriteTime('d', 'time', d); m.WriteDateTime('d', 'dt', d); m.ReadSectionValues('d', l); Show('dates', l); WriteLn(FormatDateTime('yyyy-mm-dd hh:nn:ss', m.ReadDateTime('d', 'dt', 0)), ' ', m.ReadDate('d', 'date', 0) = Trunc(d), ' ', m.ReadDate('d', 'none', 5):0:0, ' ', FormatDateTime('hh:nn', m.ReadTime('d', 'time', 0)));
  m.Options := m.Options + [ifoWriteStringBoolean]; m.SetBoolStringValues(True, ['yes', 'on']); m.SetBoolStringValues(False, ['no', 'off']); m.WriteBool('d', 'bb', True); m.WriteString('d', 'cc', 'OFF'); WriteLn(m.ReadString('d', 'bb', ''), m.ReadBool('d', 'bb', False), m.ReadBool('d', 'cc', True), m.ReadBool('d', 'date', True));
  ms := TMemoryStream.Create; for b := 250 to 255 do ms.WriteBuffer(b, 1); m.WriteBinaryStream('bin', 'data', ms); WriteLn(m.ReadString('bin', 'data', '')); ms.Clear; WriteLn(m.ReadBinaryStream('bin', 'data', ms), ms.Size); ms.Position := 5; ms.ReadBuffer(b, 1); WriteLn(b); ms.Free;
  try m.Options := []; except on e: Exception do WriteLn(e.Message); end; ShowFile; m.UpdateFile; ShowFile; m.Clear; m.ReadSections(l); WriteLn(l.Count); m.Free;
  l.Text := '[a]'#10'v=one\'#10'two'#10'V=x'; m := TMemIniFile.Create('', True); m.SetStrings(l); WriteLn(m.ReadString('a', 'v', '')); m.Free; m := TMemIniFile.Create('', [ifoCaseSensitive]); m.SetStrings(l); WriteLn(m.ReadString('a', 'v', ''), m.ReadString('a', 'V', ''), m.ReadString('A', 'v', 'no')); m.Free;
  ss := TStringStream.Create('[s]'#10'k="q"'#10); c := TIniFile.Create(ss); WriteLn(c.ReadString('s', 'k', ''), c.FileName = ''); c.WriteString('s', 'z', '1'); WriteLn(StringReplace(ss.DataString, LineEnding, '/', [rfReplaceAll])); c.Free; ss.Free;
  l.Free; DeleteFile(fn);
end.
