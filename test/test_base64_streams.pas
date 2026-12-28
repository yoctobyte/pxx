{ TBase64EncodingStream and TBase64DecodingStream }
{$mode objfpc}{$H+}
uses Classes, SysUtils, base64;
var s: TStringStream; b: TBase64EncodingStream; d: TBase64DecodingStream; buf: array[0..99] of Char; n, k: Integer; t: string;
begin
  for k := 1 to 7 do
  begin
    s := TStringStream.Create(''); b := TBase64EncodingStream.Create(s); t := Copy('abcdefgh', 1, k);
    for n := 1 to k do b.Write(t[n], 1); Write(b.Position, ' '); b.Free; Write(s.DataString, ' ');
    s.Position := 0; d := TBase64DecodingStream.Create(s); Write(d.Size, ' ', d.EOF, ' '); n := d.Read(buf, 3); Write(n, ':', Copy(buf, 1, n), ' '); n := d.Read(buf, 50); WriteLn(n, ':', Copy(buf, 1, n), ' ', d.Position, d.EOF); d.Free; s.Free;
  end;
end.
