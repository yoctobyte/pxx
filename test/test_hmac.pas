{ hmac }
{$mode objfpc}{$H+}
uses hmac; var i: Integer; k, m: string;
begin
  WriteLn(HMACMD5('key', 'The quick brown fox jumps over the lazy dog')); WriteLn(HMACSHA1('key', 'The quick brown fox jumps over the lazy dog')); WriteLn(HMACMD5('', ''), HMACSHA1('', ''));
  k := ''; m := ''; for i := 1 to 64 do begin k := k + Chr(i); m := m + Chr(255 - i); if (i mod 33 = 0) or (i in [63, 64]) then WriteLn(HMACMD5(k, m), ' ', HMACSHA1(k, m)); end;
  WriteLn(HMACMD5Match(HMACMD5Digest('a', 'b'), HMACMD5Digest('a', 'b')), HMACSHA1Match(HMACSHA1Digest('a', 'b'), HMACSHA1Digest('a', 'c')), HMACSHA1Print(HMACSHA1Digest('a', 'b')) = HMACSHA1('a', 'b'));
end.
