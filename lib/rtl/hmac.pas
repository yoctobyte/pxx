{ SPDX-License-Identifier: Zlib }
unit HMAC;
{ Keyed message digests (RFC 2104) over MD5 and SHA-1. feature-p-xml-units }
{$mode objfpc}{$H+}
interface

uses md5, sha1;

type
  THMACMD5Digest = TMD5Digest;
  THMACSHA1Digest = TSHA1Digest;

function HMACMD5Digest(const AKey, AMessage: string): THMACMD5Digest;
function HMACMD5Print(const ADigest: THMACMD5Digest): string;
function HMACMD5Match(const ADigest1, ADigest2: THMACMD5Digest): Boolean;
function HMACMD5(const AKey, AMessage: string): string;

function HMACSHA1Digest(const AKey, AMessage: string): THMACSHA1Digest;
function HMACSHA1Print(const ADigest: THMACSHA1Digest): string;
function HMACSHA1Match(const ADigest1, ADigest2: THMACSHA1Digest): Boolean;
function HMACSHA1(const AKey, AMessage: string): string;

implementation

const Block = 64;

{ the key filled to a block, every byte xor pad }
function Padded(const k: string; pad: Byte): string;
var i: Integer;
begin
  SetLength(Result, Block);
  for i := 1 to Block do
    if i <= Length(k) then Result[i] := Chr(Ord(k[i]) xor pad) else Result[i] := Chr(pad);
end;

function Raw(const d; n: Integer): string;
begin
  SetLength(Result, n);
  Move(d, Result[1], n);
end;

function HMACMD5Digest(const AKey, AMessage: string): THMACMD5Digest;
var k: string; d: TMD5Digest;
begin
  k := AKey;
  if Length(k) > Block then begin d := MD5String(k); k := Raw(d, SizeOf(d)); end;
  d := MD5String(Padded(k, $36) + AMessage);
  Result := MD5String(Padded(k, $5C) + Raw(d, SizeOf(d)));
end;

function HMACMD5Print(const ADigest: THMACMD5Digest): string;
begin
  Result := MD5Print(ADigest);
end;

function HMACMD5Match(const ADigest1, ADigest2: THMACMD5Digest): Boolean;
begin
  Result := MD5Match(ADigest1, ADigest2);
end;

function HMACMD5(const AKey, AMessage: string): string;
begin
  Result := MD5Print(HMACMD5Digest(AKey, AMessage));
end;

function HMACSHA1Digest(const AKey, AMessage: string): THMACSHA1Digest;
var k: string; d: TSHA1Digest;
begin
  k := AKey;
  if Length(k) > Block then begin d := SHA1String(k); k := Raw(d, SizeOf(d)); end;
  d := SHA1String(Padded(k, $36) + AMessage);
  Result := SHA1String(Padded(k, $5C) + Raw(d, SizeOf(d)));
end;

function HMACSHA1Print(const ADigest: THMACSHA1Digest): string;
begin
  Result := SHA1Print(ADigest);
end;

function HMACSHA1Match(const ADigest1, ADigest2: THMACSHA1Digest): Boolean;
begin
  Result := SHA1Match(ADigest1, ADigest2);
end;

function HMACSHA1(const AKey, AMessage: string): string;
begin
  Result := SHA1Print(HMACSHA1Digest(AKey, AMessage));
end;

end.
