{ SPDX-License-Identifier: Zlib }
unit md5;
{ MD2, MD4 and MD5 (RFC 1319, 1320, 1321) under the names of FPC's unit.
  feature-p-hash-and-uri-units }
{$mode objfpc}{$H+}
interface

const
  MDDefBufSize = 1024;

type
  TMDVersion = (MD_VERSION_2, MD_VERSION_4, MD_VERSION_5);
  PMDDigest = ^TMDDigest;
  TMDDigest = array[0..15] of Byte;
  TMD2Digest = TMDDigest;
  TMD4Digest = TMDDigest;
  TMD5Digest = TMDDigest;
  PMDContext = ^TMDContext;
  TMDContext = record
    Version: TMDVersion;
    State: array[0..3] of LongWord;
    BufCnt: QWord;
    Buffer: array[0..63] of Byte;
    Length: QWord;
    Checksum: array[0..15] of Byte;
    Digest: array[0..15] of Byte;   { MD2's state }
  end;
  PMD2Context = PMDContext;
  TMD2Context = TMDContext;
  PMD4Context = PMDContext;
  TMD4Context = TMDContext;
  PMD5Context = PMDContext;
  TMD5Context = TMDContext;

procedure MDInit(out Context: TMDContext; const Version: TMDVersion);
procedure MDUpdate(var Context: TMDContext; var Buf; const BufLen: PtrUInt);
procedure MDFinal(var Context: TMDContext; out Digest: TMDDigest);
function MDString(const S: string; const Version: TMDVersion): TMDDigest;
function MDBuffer(var Buf; const BufLen: PtrUInt; const Version: TMDVersion): TMDDigest;
{ a file that does not open counts as empty }
function MDFile(const Filename: RawByteString; const Version: TMDVersion; const Bufsize: PtrUInt = MDDefBufSize): TMDDigest;
function MDPrint(const Digest: TMDDigest): string;
function MDMatch(const Digest1, Digest2: TMDDigest): Boolean;
function StrtoMD5(const MD5String: string): TMDDigest;
procedure MD2Init(out Context: TMD2Context);
procedure MD2Update(var Context: TMD2Context; var Buf; const BufLen: PtrUInt);
procedure MD2Final(var Context: TMD2Context; out Digest: TMD2Digest);
function MD2String(const S: string): TMD2Digest;
function MD2Buffer(var Buf; const BufLen: PtrUInt): TMD2Digest;
function MD2File(const Filename: RawByteString; const Bufsize: PtrUInt = MDDefBufSize): TMD2Digest;
function MD2Print(const Digest: TMD2Digest): string;
function MD2Match(const Digest1, Digest2: TMD2Digest): Boolean;
procedure MD4Init(out Context: TMD4Context);
procedure MD4Update(var Context: TMD4Context; var Buf; const BufLen: PtrUInt);
procedure MD4Final(var Context: TMD4Context; out Digest: TMD4Digest);
function MD4String(const S: string): TMD4Digest;
function MD4Buffer(var Buf; const BufLen: PtrUInt): TMD4Digest;
function MD4File(const Filename: RawByteString; const Bufsize: PtrUInt = MDDefBufSize): TMD4Digest;
function MD4Print(const Digest: TMD4Digest): string;
function MD4Match(const Digest1, Digest2: TMD4Digest): Boolean;
procedure MD5Init(out Context: TMD5Context);
procedure MD5Update(var Context: TMD5Context; var Buf; const BufLen: PtrUInt);
procedure MD5Final(var Context: TMD5Context; out Digest: TMD5Digest);
function MD5String(const S: string): TMD5Digest;
function MD5Buffer(var Buf; const BufLen: PtrUInt): TMD5Digest;
function MD5File(const Filename: RawByteString; const Bufsize: PtrUInt = MDDefBufSize): TMD5Digest;
function MD5Print(const Digest: TMD5Digest): string;
function MD5Match(const Digest1, Digest2: TMD5Digest): Boolean;

implementation

uses SysUtils;

const
  PiTable: array[0..255] of Byte = (
    41, 46, 67, 201, 162, 216, 124, 1, 61, 54, 84, 161, 236, 240, 6, 19,
    98, 167, 5, 243, 192, 199, 115, 140, 152, 147, 43, 217, 188, 76, 130, 202,
    30, 155, 87, 60, 253, 212, 224, 22, 103, 66, 111, 24, 138, 23, 229, 18,
    190, 78, 196, 214, 218, 158, 222, 73, 160, 251, 245, 142, 187, 47, 238, 122,
    169, 104, 121, 145, 21, 178, 7, 63, 148, 194, 16, 137, 11, 34, 95, 33,
    128, 127, 93, 154, 90, 144, 50, 39, 53, 62, 204, 231, 191, 247, 151, 3,
    255, 25, 48, 179, 72, 165, 181, 209, 215, 94, 146, 42, 172, 86, 170, 198,
    79, 184, 56, 210, 150, 164, 125, 182, 118, 252, 107, 226, 156, 116, 4, 241,
    69, 157, 112, 89, 100, 113, 135, 32, 134, 91, 207, 101, 230, 45, 168, 2,
    27, 96, 37, 173, 174, 176, 185, 246, 28, 70, 97, 105, 52, 64, 126, 15,
    85, 71, 163, 35, 221, 81, 175, 58, 195, 92, 249, 206, 186, 197, 234, 38,
    44, 83, 13, 110, 133, 40, 132, 9, 211, 223, 205, 244, 65, 129, 77, 82,
    106, 220, 55, 200, 108, 193, 171, 250, 36, 225, 123, 8, 12, 189, 177, 74,
    120, 136, 149, 139, 227, 99, 232, 109, 233, 203, 213, 254, 59, 0, 29, 57,
    242, 239, 183, 14, 102, 88, 208, 228, 166, 119, 114, 248, 235, 117, 75, 10,
    49, 68, 80, 180, 143, 237, 31, 26, 219, 153, 141, 51, 159, 17, 131, 20);
  K5: array[0..63] of LongWord = (
    $D76AA478, $E8C7B756, $242070DB, $C1BDCEEE, $F57C0FAF, $4787C62A, $A8304613, $FD469501,
    $698098D8, $8B44F7AF, $FFFF5BB1, $895CD7BE, $6B901122, $FD987193, $A679438E, $49B40821,
    $F61E2562, $C040B340, $265E5A51, $E9B6C7AA, $D62F105D, $02441453, $D8A1E681, $E7D3FBC8,
    $21E1CDE6, $C33707D6, $F4D50D87, $455A14ED, $A9E3E905, $FCEFA3F8, $676F02D9, $8D2A4C8A,
    $FFFA3942, $8771F681, $6D9D6122, $FDE5380C, $A4BEEA44, $4BDECFA9, $F6BB4B60, $BEBFBC70,
    $289B7EC6, $EAA127FA, $D4EF3085, $04881D05, $D9D4D039, $E6DB99E5, $1FA27CF8, $C4AC5665,
    $F4292244, $432AFF97, $AB9423A7, $FC93A039, $655B59C3, $8F0CCC92, $FFEFF47D, $85845DD1,
    $6FA87E4F, $FE2CE6E0, $A3014314, $4E0811A1, $F7537E82, $BD3AF235, $2AD7D2BB, $EB86D391);
  Shift4: array[0..2, 0..3] of Byte = ((3, 7, 11, 19), (3, 5, 9, 13), (3, 9, 11, 15));
  Shift5: array[0..3, 0..3] of Byte = ((7, 12, 17, 22), (5, 9, 14, 20), (4, 11, 16, 23), (6, 10, 15, 21));

{$push}{$Q-}{$R-}
procedure Block2(var c: TMDContext);
var x: array[0..47] of Byte; i, j: Integer; t: Byte;
begin
  t := c.Checksum[15];
  for i := 0 to 15 do
  begin
    c.Checksum[i] := c.Checksum[i] xor PiTable[c.Buffer[i] xor t];
    t := c.Checksum[i];
    x[i] := c.Digest[i];
    x[16 + i] := c.Buffer[i];
    x[32 + i] := c.Buffer[i] xor c.Digest[i];
  end;
  t := 0;
  for i := 0 to 17 do
  begin
    for j := 0 to 47 do
    begin
      x[j] := x[j] xor PiTable[t];
      t := x[j];
    end;
    t := Byte(t + i);
  end;
  for i := 0 to 15 do c.Digest[i] := x[i];
end;

function Word32(const c: TMDContext; i: Integer): LongWord; inline;
begin
  Result := c.Buffer[i * 4] or (LongWord(c.Buffer[i * 4 + 1]) shl 8) or (LongWord(c.Buffer[i * 4 + 2]) shl 16) or
    (LongWord(c.Buffer[i * 4 + 3]) shl 24);
end;

procedure Block45(var ctx: TMDContext);
var x: array[0..15] of LongWord; a, b, c, d, f, t: LongWord; i, g: Integer;
begin
  for i := 0 to 15 do x[i] := Word32(ctx, i);
  a := ctx.State[0]; b := ctx.State[1]; c := ctx.State[2]; d := ctx.State[3];
  if ctx.Version = MD_VERSION_4 then
    for i := 0 to 47 do
    begin
      case i div 16 of
        0: begin f := (b and c) or (not b and d); g := i; end;
        1: begin f := ((b and c) or (b and d) or (c and d)) + $5A827999; g := (i and 3) * 4 + (i - 16) div 4; end;
      else
        f := (b xor c xor d) + $6ED9EBA1;
        g := i and 15;   { the four bits, reversed }
        g := (g shr 3) or ((g shr 1) and 2) or ((g shl 1) and 4) or ((g shl 3) and 8);
      end;
      t := RolDWord(a + f + x[g], Shift4[i div 16, i and 3]);
      a := d; d := c; c := b; b := t;
    end
  else
    for i := 0 to 63 do
    begin
      case i div 16 of
        0: begin f := (b and c) or (not b and d); g := i; end;
        1: begin f := (d and b) or (not d and c); g := (5 * i + 1) and 15; end;
        2: begin f := b xor c xor d; g := (3 * i + 5) and 15; end;
      else
        f := c xor (b or not d);
        g := (7 * i) and 15;
      end;
      t := b + RolDWord(a + f + K5[i] + x[g], Shift5[i div 16, i and 3]);
      a := d; d := c; c := b; b := t;
    end;
  ctx.State[0] := ctx.State[0] + a;
  ctx.State[1] := ctx.State[1] + b;
  ctx.State[2] := ctx.State[2] + c;
  ctx.State[3] := ctx.State[3] + d;
end;

procedure MDInit(out Context: TMDContext; const Version: TMDVersion);
begin
  FillChar(Context, SizeOf(Context), 0);
  Context.Version := Version;
  Context.State[0] := $67452301;
  Context.State[1] := $EFCDAB89;
  Context.State[2] := $98BADCFE;
  Context.State[3] := $10325476;
end;

procedure MDUpdate(var Context: TMDContext; var Buf; const BufLen: PtrUInt);
var p: PByte; left, n, size: PtrUInt;
begin
  if Context.Version = MD_VERSION_2 then size := 16 else size := 64;
  p := @Buf;
  left := BufLen;
  Context.Length := Context.Length + BufLen;
  while left > 0 do
  begin
    n := size - PtrUInt(Context.BufCnt);
    if n > left then n := left;
    Move(p^, Context.Buffer[Context.BufCnt], n);
    Context.BufCnt := Context.BufCnt + n;
    Inc(p, n);
    left := left - n;
    if Context.BufCnt = size then
    begin
      if size = 16 then Block2(Context) else Block45(Context);
      Context.BufCnt := 0;
    end;
  end;
end;

procedure MDFinal(var Context: TMDContext; out Digest: TMDDigest);
var pad: array[0..71] of Byte; n, i: Integer; bits: QWord;
begin
  if Context.Version = MD_VERSION_2 then
  begin
    n := 16 - Integer(Context.BufCnt);
    FillChar(pad, n, n);
    MDUpdate(Context, pad, n);
    Move(Context.Checksum, pad, 16);
    MDUpdate(Context, pad, 16);
    Move(Context.Digest, Digest, 16);
  end
  else
  begin
    bits := Context.Length * 8;
    n := 56 - Integer(Context.BufCnt);
    if n <= 0 then n := n + 64;
    FillChar(pad, SizeOf(pad), 0);
    pad[0] := $80;
    for i := 0 to 7 do pad[n + i] := Byte(bits shr (8 * i));
    MDUpdate(Context, pad, n + 8);
    for i := 0 to 15 do Digest[i] := Byte(Context.State[i div 4] shr (8 * (i and 3)));
  end;
  FillChar(Context, SizeOf(Context), 0);
end;
{$pop}

function MDString(const S: string; const Version: TMDVersion): TMDDigest;
var c: TMDContext;
begin
  MDInit(c, Version);
  if S <> '' then MDUpdate(c, PByte(PChar(S))^, Length(S));
  MDFinal(c, Result);
end;

function MDBuffer(var Buf; const BufLen: PtrUInt; const Version: TMDVersion): TMDDigest;
var c: TMDContext;
begin
  MDInit(c, Version);
  MDUpdate(c, Buf, BufLen);
  MDFinal(c, Result);
end;

function MDFile(const Filename: RawByteString; const Version: TMDVersion; const Bufsize: PtrUInt): TMDDigest;
var c: TMDContext; h: THandle; b: array of Byte; n: LongInt;
begin
  MDInit(c, Version);
  h := FileOpen(Filename, fmOpenRead or fmShareDenyWrite);
  if h <> THandle(-1) then
  begin
    SetLength(b, Bufsize);
    repeat
      n := FileRead(h, b[0], Bufsize);
      if n > 0 then MDUpdate(c, b[0], n);
    until n <= 0;
    FileClose(h);
  end;
  MDFinal(c, Result);
end;

function MDPrint(const Digest: TMDDigest): string;
var i: Integer;
begin
  Result := '';
  for i := 0 to 15 do Result := Result + HexStr(Digest[i], 2);
  Result := LowerCase(Result);
end;

function MDMatch(const Digest1, Digest2: TMDDigest): Boolean;
begin
  Result := CompareByte(Digest1, Digest2, 16) = 0;
end;

function StrtoMD5(const MD5String: string): TMDDigest;
{ all zeroes for a text that is no digest }
var i, v: Integer;
begin
  FillChar(Result, SizeOf(Result), 0);
  if Length(MD5String) <> 32 then Exit;
  for i := 0 to 15 do
  begin
    if not TryStrToInt('$' + Copy(MD5String, i * 2 + 1, 2), v) then
    begin
      FillChar(Result, SizeOf(Result), 0);
      Exit;
    end;
    Result[i] := v;
  end;
end;

procedure MD2Init(out Context: TMD2Context);
begin
  MDInit(Context, MD_VERSION_2);
end;

procedure MD2Update(var Context: TMD2Context; var Buf; const BufLen: PtrUInt);
begin
  MDUpdate(Context, Buf, BufLen);
end;

procedure MD2Final(var Context: TMD2Context; out Digest: TMD2Digest);
begin
  MDFinal(Context, Digest);
end;

function MD2String(const S: string): TMD2Digest;
begin
  Result := MDString(S, MD_VERSION_2);
end;

function MD2Buffer(var Buf; const BufLen: PtrUInt): TMD2Digest;
begin
  Result := MDBuffer(Buf, BufLen, MD_VERSION_2);
end;

function MD2File(const Filename: RawByteString; const Bufsize: PtrUInt): TMD2Digest;
begin
  Result := MDFile(Filename, MD_VERSION_2, Bufsize);
end;

function MD2Print(const Digest: TMD2Digest): string;
begin
  Result := MDPrint(Digest);
end;

function MD2Match(const Digest1, Digest2: TMD2Digest): Boolean;
begin
  Result := MDMatch(Digest1, Digest2);
end;

procedure MD4Init(out Context: TMD4Context);
begin
  MDInit(Context, MD_VERSION_4);
end;

procedure MD4Update(var Context: TMD4Context; var Buf; const BufLen: PtrUInt);
begin
  MDUpdate(Context, Buf, BufLen);
end;

procedure MD4Final(var Context: TMD4Context; out Digest: TMD4Digest);
begin
  MDFinal(Context, Digest);
end;

function MD4String(const S: string): TMD4Digest;
begin
  Result := MDString(S, MD_VERSION_4);
end;

function MD4Buffer(var Buf; const BufLen: PtrUInt): TMD4Digest;
begin
  Result := MDBuffer(Buf, BufLen, MD_VERSION_4);
end;

function MD4File(const Filename: RawByteString; const Bufsize: PtrUInt): TMD4Digest;
begin
  Result := MDFile(Filename, MD_VERSION_4, Bufsize);
end;

function MD4Print(const Digest: TMD4Digest): string;
begin
  Result := MDPrint(Digest);
end;

function MD4Match(const Digest1, Digest2: TMD4Digest): Boolean;
begin
  Result := MDMatch(Digest1, Digest2);
end;

procedure MD5Init(out Context: TMD5Context);
begin
  MDInit(Context, MD_VERSION_5);
end;

procedure MD5Update(var Context: TMD5Context; var Buf; const BufLen: PtrUInt);
begin
  MDUpdate(Context, Buf, BufLen);
end;

procedure MD5Final(var Context: TMD5Context; out Digest: TMD5Digest);
begin
  MDFinal(Context, Digest);
end;

function MD5String(const S: string): TMD5Digest;
begin
  Result := MDString(S, MD_VERSION_5);
end;

function MD5Buffer(var Buf; const BufLen: PtrUInt): TMD5Digest;
begin
  Result := MDBuffer(Buf, BufLen, MD_VERSION_5);
end;

function MD5File(const Filename: RawByteString; const Bufsize: PtrUInt): TMD5Digest;
begin
  Result := MDFile(Filename, MD_VERSION_5, Bufsize);
end;

function MD5Print(const Digest: TMD5Digest): string;
begin
  Result := MDPrint(Digest);
end;

function MD5Match(const Digest1, Digest2: TMD5Digest): Boolean;
begin
  Result := MDMatch(Digest1, Digest2);
end;

end.
