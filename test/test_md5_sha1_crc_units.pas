{ the digests and checksums of FPC units }
{$mode objfpc}{$H+}
uses SysUtils, md5, sha1, crc;
var s: string; c: LongWord; q: QWord; i: Integer; ctx: TMD5Context; d: TMD5Digest; sc: TSHA1Context; sd: TSHA1Digest; f: Text;
begin
  for i := 0 to 5 do
  begin
    case i of 0: s := ''; 1: s := 'a'; 2: s := 'abc'; 3: s := StringOfChar('x', 55); 4: s := StringOfChar('y', 64); 5: s := StringOfChar('z', 1000); end;
    WriteLn(MD2Print(MD2String(s)), ' ', MD4Print(MD4String(s)), ' ', MD5Print(MD5String(s)), ' ', SHA1Print(SHA1String(s)));
    c := crc32(0, nil, 0); c := crc32(c, PByte(PChar(s)), Length(s)); q := crc64(0, nil, 0); q := crc64(q, PByte(PChar(s)), Length(s)); WriteLn(HexStr(c, 8), ' ', HexStr(Int64(q), 16));
  end;
  MD5Init(ctx); for i := 1 to 200 do begin s := IntToStr(i); MD5Update(ctx, s[1], Length(s)); end; MD5Final(ctx, d); WriteLn(MD5Print(d));
  SHA1Init(sc); for i := 1 to 200 do begin s := IntToStr(i); SHA1Update(sc, s[1], Length(s)); end; SHA1Final(sc, sd); WriteLn(SHA1Print(sd));
  Assign(f, GetTempDir + 'pxx_hs225.tmp'); Rewrite(f); for i := 1 to 999 do WriteLn(f, i); Close(f); WriteLn(MD5Print(MD5File(GetTempDir + 'pxx_hs225.tmp')), SHA1Print(SHA1File(GetTempDir + 'pxx_hs225.tmp')), MD5Print(MDFile(GetTempDir + 'pxx_hs225.tmp', MD_VERSION_5, 100)));
  Erase(f); WriteLn(MD5Match(MD5String('a'), StrToMD5('0cc175b9c0f1b6a831c399e269772661')), MD5Match(d, MD5String('a')), SHA1Match(sd, sd)); s := 'buffer'; WriteLn(MD5Print(MD5Buffer(s[1], 6)), SHA1Print(SHA1Buffer(s[1], 6))); WriteLn(MD5Print(MD5File('nofile')));
  WriteLn(get_crc32_table^, ' ', get_crc32_table[1], ' ', get_crc64_table[1], ' ', get_crc64_table[255]);
end.
