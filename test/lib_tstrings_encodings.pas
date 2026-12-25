{ TStrings: byte order marks and encodings in load and save. }
{$mode objfpc}{$H+}
uses SysUtils, Classes;
procedure Dump(ms: TMemoryStream); var i: Integer; begin for i := 0 to ms.Size - 1 do Write(IntToHex(PByte(ms.Memory)[i], 2)); WriteLn; ms.Clear; end;
var l: TStringList; ms: TMemoryStream; fn: string; b: TBytes;
procedure Put(const s: string); begin ms.Clear; if s <> '' then ms.WriteBuffer(s[1], Length(s)); ms.Position := 0; end;
begin
  l := TStringList.Create; ms := TMemoryStream.Create; WriteLn(l.Encoding = nil, l.DefaultEncoding = TEncoding.Default, l.WriteBOM);
  l.Add('ab'); l.Add(''); l.Add('c'); l.SaveToStream(ms); Dump(ms); l.SaveToStream(ms, TEncoding.Unicode); Dump(ms); l.SaveToStream(ms, TEncoding.UTF8); Dump(ms); l.WriteBOM := True; l.SaveToStream(ms, TEncoding.UTF8); Dump(ms); l.SaveToStream(ms, TEncoding.BigEndianUnicode); Dump(ms); l.SaveToStream(ms); Dump(ms); l.SaveToStream(ms, nil); Dump(ms); l.WriteBOM := False;
  Put(#$EF#$BB#$BF'x=1'#10'y=2'#10); l.LoadFromStream(ms); WriteLn(l.Count, l[0], Length(l[0]), l.Encoding = TEncoding.UTF8, l.WriteBOM); ms.Clear; l.SaveToStream(ms); Dump(ms);
  Put('p'#10'q'); l.LoadFromStream(ms); WriteLn(l.Count, l[1], l.Encoding = TEncoding.Default, l.WriteBOM); ms.Clear; l.SaveToStream(ms); Dump(ms);
  Put(#$FF#$FE'h'#0'i'#0#13#0#10#0'j'#0); l.LoadFromStream(ms); WriteLn(l.Count, l[0], l[1], l.Encoding = TEncoding.Unicode); ms.Clear; l.SaveToStream(ms); Dump(ms);
  Put('k'#0'l'#0#10#0'm'#0); l.LoadFromStream(ms, TEncoding.Unicode); WriteLn(l.Count, l[0], l[1], l.Encoding = TEncoding.Unicode);
  fn := GetTempDir + 'pxx_te2_' + IntToStr(GetProcessID); l.SaveToFile(fn, TEncoding.UTF8); l.Clear; l.LoadFromFile(fn, TEncoding.UTF8); WriteLn(l.CommaText); l.SaveToFile(fn, TEncoding.Unicode); l.LoadFromFile(fn, TEncoding.Unicode); WriteLn(l.CommaText); DeleteFile(fn);
  Put(''); l.LoadFromStream(ms); WriteLn(l.Count); b := TEncoding.UTF8.GetAnsiBytes('hallo'); WriteLn(TEncoding.UTF8.GetAnsiString(b, 1, 3)); l.Free; ms.Free;
end.
