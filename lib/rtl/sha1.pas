{ SPDX-License-Identifier: Zlib }
unit sha1;
{ SHA-1 (RFC 3174) under the names of FPC's unit. feature-p-hash-and-uri-units }
{$mode objfpc}{$H+}
interface

type
  TSHA1Digest = array[0..19] of Byte;
  TSHA1Context = record
    State: array[0..4] of LongWord;
    Buffer: array[0..63] of Byte;
    BufCnt: PtrUInt;
    Length: QWord;
  end;

procedure SHA1Init(out ctx: TSHA1Context);
procedure SHA1Update(var ctx: TSHA1Context; const Buf; BufLen: PtrUInt);
procedure SHA1Final(var ctx: TSHA1Context; out Digest: TSHA1Digest);
function SHA1String(const S: string): TSHA1Digest;
function SHA1Buffer(const Buf; BufLen: PtrUInt): TSHA1Digest;
{ a file that does not open counts as empty }
function SHA1File(const Filename: string; const Bufsize: PtrUInt = 1024): TSHA1Digest;
function SHA1Print(const Digest: TSHA1Digest): string;
function SHA1Match(const Digest1, Digest2: TSHA1Digest): Boolean;

implementation

uses SysUtils;

{$push}{$Q-}{$R-}
procedure Block(var ctx: TSHA1Context);
var w: array[0..79] of LongWord; a, b, c, d, e, f, t: LongWord; i: Integer;
begin
  for i := 0 to 15 do
    w[i] := (LongWord(ctx.Buffer[i * 4]) shl 24) or (LongWord(ctx.Buffer[i * 4 + 1]) shl 16) or
      (LongWord(ctx.Buffer[i * 4 + 2]) shl 8) or ctx.Buffer[i * 4 + 3];
  for i := 16 to 79 do w[i] := RolDWord(w[i - 3] xor w[i - 8] xor w[i - 14] xor w[i - 16], 1);
  a := ctx.State[0]; b := ctx.State[1]; c := ctx.State[2]; d := ctx.State[3]; e := ctx.State[4];
  for i := 0 to 79 do
  begin
    case i div 20 of
      0: f := ((b and c) or (not b and d)) + $5A827999;
      1: f := (b xor c xor d) + $6ED9EBA1;
      2: f := ((b and c) or (b and d) or (c and d)) + $8F1BBCDC;
    else
      f := (b xor c xor d) + $CA62C1D6;
    end;
    t := RolDWord(a, 5) + f + e + w[i];
    e := d; d := c; c := RolDWord(b, 30); b := a; a := t;
  end;
  ctx.State[0] := ctx.State[0] + a;
  ctx.State[1] := ctx.State[1] + b;
  ctx.State[2] := ctx.State[2] + c;
  ctx.State[3] := ctx.State[3] + d;
  ctx.State[4] := ctx.State[4] + e;
end;

procedure SHA1Init(out ctx: TSHA1Context);
begin
  FillChar(ctx, SizeOf(ctx), 0);
  ctx.State[0] := $67452301;
  ctx.State[1] := $EFCDAB89;
  ctx.State[2] := $98BADCFE;
  ctx.State[3] := $10325476;
  ctx.State[4] := $C3D2E1F0;
end;

procedure SHA1Update(var ctx: TSHA1Context; const Buf; BufLen: PtrUInt);
var p: PByte; n: PtrUInt;
begin
  p := @Buf;
  ctx.Length := ctx.Length + BufLen;
  while BufLen > 0 do
  begin
    n := 64 - ctx.BufCnt;
    if n > BufLen then n := BufLen;
    Move(p^, ctx.Buffer[ctx.BufCnt], n);
    ctx.BufCnt := ctx.BufCnt + n;
    Inc(p, n);
    BufLen := BufLen - n;
    if ctx.BufCnt = 64 then
    begin
      Block(ctx);
      ctx.BufCnt := 0;
    end;
  end;
end;

procedure SHA1Final(var ctx: TSHA1Context; out Digest: TSHA1Digest);
var pad: array[0..71] of Byte; n, i: Integer; bits: QWord;
begin
  bits := ctx.Length * 8;
  n := 56 - Integer(ctx.BufCnt);
  if n <= 0 then n := n + 64;
  FillChar(pad, SizeOf(pad), 0);
  pad[0] := $80;
  for i := 0 to 7 do pad[n + i] := Byte(bits shr (56 - 8 * i));
  SHA1Update(ctx, pad, n + 8);
  for i := 0 to 19 do Digest[i] := Byte(ctx.State[i div 4] shr (24 - 8 * (i and 3)));
  FillChar(ctx, SizeOf(ctx), 0);
end;
{$pop}

function SHA1String(const S: string): TSHA1Digest;
var c: TSHA1Context;
begin
  SHA1Init(c);
  if S <> '' then SHA1Update(c, PByte(PChar(S))^, Length(S));
  SHA1Final(c, Result);
end;

function SHA1Buffer(const Buf; BufLen: PtrUInt): TSHA1Digest;
var c: TSHA1Context;
begin
  SHA1Init(c);
  SHA1Update(c, Buf, BufLen);
  SHA1Final(c, Result);
end;

function SHA1File(const Filename: string; const Bufsize: PtrUInt): TSHA1Digest;
var c: TSHA1Context; h: THandle; b: array of Byte; n: LongInt;
begin
  SHA1Init(c);
  h := FileOpen(Filename, fmOpenRead or fmShareDenyWrite);
  if h <> THandle(-1) then
  begin
    SetLength(b, Bufsize);
    repeat
      n := FileRead(h, b[0], Bufsize);
      if n > 0 then SHA1Update(c, b[0], n);
    until n <= 0;
    FileClose(h);
  end;
  SHA1Final(c, Result);
end;

function SHA1Print(const Digest: TSHA1Digest): string;
var i: Integer;
begin
  Result := '';
  for i := 0 to 19 do Result := Result + HexStr(Digest[i], 2);
  Result := LowerCase(Result);
end;

function SHA1Match(const Digest1, Digest2: TSHA1Digest): Boolean;
begin
  Result := CompareByte(Digest1, Digest2, 20) = 0;
end;

end.
