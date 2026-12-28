{ zipper: write and read an archive }
{$mode objfpc}{$H+}
uses zipper, Classes, SysUtils;
var z: TZipper; u: TUnZipper; s, t: TStringStream; i: Integer; dir, big: string; l: TStringList;
begin
  dir := 'zip9.tmpd'; big := ''; for i := 1 to 500 do big := big + 'line ' + IntToStr(i * i) + #10;
  s := TStringStream.Create('some text some text some text some text'); t := TStringStream.Create(big);
  z := TZipper.Create; z.FileName := 'zip9.tmp'; z.Entries.AddFileEntry(s, 'dir/a.txt'); z.Entries.AddFileEntry(t, 'big.txt'); z.ZipAllFiles; WriteLn(z.Entries.Count); z.Free; s.Free; t.Free;
  u := TUnZipper.Create; u.FileName := 'zip9.tmp'; u.OutputPath := dir; u.Examine;
  for i := 0 to u.Entries.Count - 1 do WriteLn(u.Entries[i].ArchiveFileName, ' ', u.Entries[i].Size, ' ', HexStr(u.Entries[i].CRC32, 8), ' ', u.Entries[i].IsDirectory);
  u.UnZipAllFiles; u.Free;
  l := TStringList.Create; l.LoadFromFile(dir + '/dir/a.txt'); WriteLn(l.Text); l.LoadFromFile(dir + '/big.txt'); WriteLn(l.Count, ' ', l[499], ' ', l.Text = big); l.Free;
  WriteLn(DeleteFile(dir + '/dir/a.txt'), DeleteFile(dir + '/big.txt'), RemoveDir(dir + '/dir'), RemoveDir(dir), DeleteFile('zip9.tmp'));
end.
