{ TCompressionStream, TDecompressionStream, TGZFileStream }
{$mode objfpc}{$H+}
uses SysUtils, Classes, zstream;
var m, o: TMemoryStream; c: TCompressionStream; d: TDecompressionStream; s, t: string; i: Integer; l: TCompressionLevel; b: array[0..99] of Char; n: Integer; g: TGZFileStream; k: Boolean; f: string; sl: TStringList;
begin
  s := ''; for i := 1 to 3000 do s := s + 'line ' + IntToStr(i mod 77) + #10;
  for k := False to True do for l := clNone to clMax do begin m := TMemoryStream.Create; c := TCompressionStream.Create(l, m, k); for i := 1 to Length(s) div 1000 do c.Write(s[(i - 1) * 1000 + 1], 1000); c.Write(s[Length(s) div 1000 * 1000 + 1], Length(s) mod 1000); c.Free; Write(m.Size < Length(s), ' '); m.WriteByte(7); m.Position := 0; d := TDecompressionStream.Create(m, k); SetLength(t, Length(s)); n := d.Read(t[1], Length(s)); WriteLn(n = Length(s), t = s, d.Read(b, 5), ' ', d.Position = Length(s)); d.Free; m.Free; end;
  m := TMemoryStream.Create; c := TCompressionStream.Create(clDefault, m); s := 'hello hello hello'; c.WriteBuffer(s[1], Length(s)); c.Free; m.Position := 0; d := TDecompressionStream.Create(m); n := d.Read(b, 5); WriteLn(n, Copy(b, 1, 5), d.Position); n := d.Read(b, 100); WriteLn(n, d.Seek(0, soBeginning)); d.ReadBuffer(b, 17); WriteLn(Copy(b, 1, 17)); try d.ReadBuffer(b, 1); except on x: Exception do WriteLn(x.ClassName); end; d.Free;
  m.Clear; m.WriteBuffer('garbage!'[1], 8); m.Position := 0; try d := TDecompressionStream.Create(m); d.Read(b, 5); WriteLn('?'); except on x: Exception do WriteLn(x.ClassName); end; m.Clear;
  f := GetTempDir + 'pxx_zs226.gz'; g := TGZFileStream.Create(f, gzOpenWrite); s := 'gz text '; for i := 1 to 100 do g.WriteBuffer(s[1], Length(s)); try g.Read(b, 1); except on x: Exception do WriteLn(x.ClassName, ' ', x.Message); end; g.Free; g := TGZFileStream.Create(f, gzOpenRead); n := g.Read(b, 16); WriteLn(n, Copy(b, 1, 16)); n := 16; while g.Read(b, 100) > 0 do Inc(n); WriteLn(n); g.Free;
  sl := TStringList.Create; sl.Text := 'plain'; sl.SaveToFile(f); g := TGZFileStream.Create(f, gzOpenRead); n := g.Read(b, 100); WriteLn(n, Copy(b, 1, 5)); g.Free; DeleteFile(f); try g := TGZFileStream.Create('/no/such.gz', gzOpenRead); except on x: Exception do WriteLn(x.ClassName, ' ', x.Message); end;
end.
