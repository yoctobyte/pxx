{ EncodeStringBase64, DecodeStringBase64 }
{$mode objfpc}{$H+}
uses base64; var s: AnsiString; i: Integer;
begin s := ''; for i := 0 to 9 do begin WriteLn(EncodeStringBase64(s), '|', DecodeStringBase64(EncodeStringBase64(s))); s := s + Chr(65 + i * 7); end;
 WriteLn(DecodeStringBase64('aGVs' + #10 + 'bG8='), '|', DecodeStringBase64('aGV*sbG8='), '|', DecodeStringBase64('aGVsbG8'), '|', DecodeStringBase64('aGVsbG8=aGVs'), '|', DecodeStringBase64('aGVsbG8=', True), '|', Length(DecodeStringBase64('')), '|', DecodeStringBase64('aGVsb')); 
 try WriteLn(DecodeStringBase64('aG*sbG8=', True)); except WriteLn('exc'); end; try WriteLn(DecodeStringBase64('aGVsbG8', True)); except WriteLn('exc'); end; end.
