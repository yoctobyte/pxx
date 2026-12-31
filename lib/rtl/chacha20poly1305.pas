{ SPDX-License-Identifier: Zlib }
unit chacha20poly1305;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ ChaCha20 + Poly1305 + the ChaCha20-Poly1305 AEAD (RFC 8439). Pure Pascal, no
  external library — a TLS 1.3 AEAD (TLS_CHACHA20_POLY1305_SHA256) and the M2
  step of feature-tls13-from-scratch.

  ChaCha20 is 32-bit ARX (fast, table-free). Poly1305 uses the standard 5x26-bit
  limb representation with Int64 products (poly1305-donna style) — self-contained,
  no bignum. Byte buffers are AnsiString (one byte per char). Verified against the
  RFC 8439 vectors in test/lib_chacha20poly1305.

  A key that is not 32 bytes, or a nonce that is not 12, RAISES
  EChaCha20Poly1305. Until 2026-09-29 nothing was checked: a 16-byte key read
  key[17..32] past the end of the string, which on x86-64 was the allocation's
  zeroed slack, so it silently encrypted under key||0^16 (measured against
  Python's cryptography, which refuses the key). }

interface

uses sysutils;   { Exception, for the refusal below }

type
  { A key or nonce of the wrong length. A programming error, not an
    authentication failure, so the Open side raises it too. }
  EChaCha20Poly1305 = class(Exception) end;

{ ChaCha20 keystream/cipher. key = 32 bytes, nonce = 12 bytes, counter = initial
  block counter (RFC uses 1 for payload; 0 generates the Poly1305 key). XORs data
  with the keystream — same call encrypts and decrypts. }
function ChaCha20(const key: AnsiString; counter: LongWord;
                  const nonce, data: AnsiString): AnsiString;

{ Poly1305 one-time MAC. key = 32 bytes (r||s). Returns the 16-byte tag. }
function Poly1305(const key, msg: AnsiString): AnsiString;

{ AEAD seal: returns ciphertext || 16-byte tag. key=32, nonce=12. }
function Chacha20Poly1305Seal(const key, nonce, aad, plaintext: AnsiString): AnsiString;

{ AEAD open: verifies the trailing tag over aad+ciphertext; on success sets
  plaintext and returns True, else returns False (plaintext = ''). }
function Chacha20Poly1305Open(const key, nonce, aad, ciphertextAndTag: AnsiString;
                             var plaintext: AnsiString): Boolean;

implementation

function LenName(n: Integer): AnsiString;
begin
  Str(n, Result);
end;

procedure CheckKeyNonce(const key, nonce: AnsiString);
begin
  if Length(key) <> 32 then
    raise EChaCha20Poly1305.Create('chacha20poly1305: the key must be 32 bytes, not ' +
                                   LenName(Length(key)));
  if Length(nonce) <> 12 then
    raise EChaCha20Poly1305.Create('chacha20poly1305: the nonce must be 12 bytes, not ' +
                                   LenName(Length(nonce)));
end;

function Le32(const s: AnsiString; off: Integer): LongWord;   { 1-based off }
begin
  Result :=  LongWord(Ord(s[off])) or
            (LongWord(Ord(s[off+1])) shl 8) or
            (LongWord(Ord(s[off+2])) shl 16) or
            (LongWord(Ord(s[off+3])) shl 24);
end;

function PutLe32(x: LongWord): AnsiString;
begin
  SetLength(Result, 4);
  Result[1] := Chr(x and $FF);
  Result[2] := Chr((x shr 8) and $FF);
  Result[3] := Chr((x shr 16) and $FF);
  Result[4] := Chr((x shr 24) and $FF);
end;

type
  TChaChaState = array[0..15] of LongWord;

{ A word at any address, the low byte first. }
function GetLe(p: PByte): LongWord;
begin
{$if defined(CPUX86_64) or defined(CPUI386) or defined(CPUAARCH64)}
  GetLe := PLongWord(p)^;
{$else}
  GetLe := LongWord(p[0]) or (LongWord(p[1]) shl 8) or (LongWord(p[2]) shl 16) or (LongWord(p[3]) shl 24);
{$endif}
end;

procedure PutLe(p: PByte; x: LongWord);
begin
{$if defined(CPUX86_64) or defined(CPUI386) or defined(CPUAARCH64)}
  PLongWord(p)^ := x;
{$else}
  p[0] := x and $FF;
  p[1] := (x shr 8) and $FF;
  p[2] := (x shr 16) and $FF;
  p[3] := (x shr 24) and $FF;
{$endif}
end;

procedure ChaChaInit(var st: TChaChaState; const key: AnsiString; counter: LongWord; const nonce: AnsiString);
var i: Integer;
begin
  CheckKeyNonce(key, nonce);   { every path to the key comes through here }
  st[0] := $61707865; st[1] := $3320646e; st[2] := $79622d32; st[3] := $6b206574;
  for i := 0 to 7 do st[4 + i] := Le32(key, 1 + i*4);
  st[12] := counter;
  st[13] := Le32(nonce, 1);
  st[14] := Le32(nonce, 5);
  st[15] := Le32(nonce, 9);
end;

{ One block: its 64 bytes of keystream go to `w`, the counter steps on. The
  rounds are written out over sixteen variables: this is the inner loop of every
  byte that goes over TLS. }
procedure ChaChaBlock(var st, w: TChaChaState);
var x0, x1, x2, x3, x4, x5, x6, x7, x8, x9, x10, x11, x12, x13, x14, x15: LongWord;
    i: Integer;
begin
  x0 := st[0];  x1 := st[1];  x2 := st[2];  x3 := st[3];
  x4 := st[4];  x5 := st[5];  x6 := st[6];  x7 := st[7];
  x8 := st[8];  x9 := st[9];  x10 := st[10];  x11 := st[11];
  x12 := st[12];  x13 := st[13];  x14 := st[14];  x15 := st[15];
  for i := 1 to 10 do
  begin
    x0 := x0 + x4; x12 := x12 xor x0; x12 := (x12 shl 16) or (x12 shr 16);
    x8 := x8 + x12; x4 := x4 xor x8; x4 := (x4 shl 12) or (x4 shr 20);
    x0 := x0 + x4; x12 := x12 xor x0; x12 := (x12 shl 8) or (x12 shr 24);
    x8 := x8 + x12; x4 := x4 xor x8; x4 := (x4 shl 7) or (x4 shr 25);
    x1 := x1 + x5; x13 := x13 xor x1; x13 := (x13 shl 16) or (x13 shr 16);
    x9 := x9 + x13; x5 := x5 xor x9; x5 := (x5 shl 12) or (x5 shr 20);
    x1 := x1 + x5; x13 := x13 xor x1; x13 := (x13 shl 8) or (x13 shr 24);
    x9 := x9 + x13; x5 := x5 xor x9; x5 := (x5 shl 7) or (x5 shr 25);
    x2 := x2 + x6; x14 := x14 xor x2; x14 := (x14 shl 16) or (x14 shr 16);
    x10 := x10 + x14; x6 := x6 xor x10; x6 := (x6 shl 12) or (x6 shr 20);
    x2 := x2 + x6; x14 := x14 xor x2; x14 := (x14 shl 8) or (x14 shr 24);
    x10 := x10 + x14; x6 := x6 xor x10; x6 := (x6 shl 7) or (x6 shr 25);
    x3 := x3 + x7; x15 := x15 xor x3; x15 := (x15 shl 16) or (x15 shr 16);
    x11 := x11 + x15; x7 := x7 xor x11; x7 := (x7 shl 12) or (x7 shr 20);
    x3 := x3 + x7; x15 := x15 xor x3; x15 := (x15 shl 8) or (x15 shr 24);
    x11 := x11 + x15; x7 := x7 xor x11; x7 := (x7 shl 7) or (x7 shr 25);
    x0 := x0 + x5; x15 := x15 xor x0; x15 := (x15 shl 16) or (x15 shr 16);
    x10 := x10 + x15; x5 := x5 xor x10; x5 := (x5 shl 12) or (x5 shr 20);
    x0 := x0 + x5; x15 := x15 xor x0; x15 := (x15 shl 8) or (x15 shr 24);
    x10 := x10 + x15; x5 := x5 xor x10; x5 := (x5 shl 7) or (x5 shr 25);
    x1 := x1 + x6; x12 := x12 xor x1; x12 := (x12 shl 16) or (x12 shr 16);
    x11 := x11 + x12; x6 := x6 xor x11; x6 := (x6 shl 12) or (x6 shr 20);
    x1 := x1 + x6; x12 := x12 xor x1; x12 := (x12 shl 8) or (x12 shr 24);
    x11 := x11 + x12; x6 := x6 xor x11; x6 := (x6 shl 7) or (x6 shr 25);
    x2 := x2 + x7; x13 := x13 xor x2; x13 := (x13 shl 16) or (x13 shr 16);
    x8 := x8 + x13; x7 := x7 xor x8; x7 := (x7 shl 12) or (x7 shr 20);
    x2 := x2 + x7; x13 := x13 xor x2; x13 := (x13 shl 8) or (x13 shr 24);
    x8 := x8 + x13; x7 := x7 xor x8; x7 := (x7 shl 7) or (x7 shr 25);
    x3 := x3 + x4; x14 := x14 xor x3; x14 := (x14 shl 16) or (x14 shr 16);
    x9 := x9 + x14; x4 := x4 xor x9; x4 := (x4 shl 12) or (x4 shr 20);
    x3 := x3 + x4; x14 := x14 xor x3; x14 := (x14 shl 8) or (x14 shr 24);
    x9 := x9 + x14; x4 := x4 xor x9; x4 := (x4 shl 7) or (x4 shr 25);
  end;
  w[0] := x0 + st[0];  w[1] := x1 + st[1];  w[2] := x2 + st[2];  w[3] := x3 + st[3];
  w[4] := x4 + st[4];  w[5] := x5 + st[5];  w[6] := x6 + st[6];  w[7] := x7 + st[7];
  w[8] := x8 + st[8];  w[9] := x9 + st[9];  w[10] := x10 + st[10];  w[11] := x11 + st[11];
  w[12] := x12 + st[12];  w[13] := x13 + st[13];  w[14] := x14 + st[14];  w[15] := x15 + st[15];
  st[12] := st[12] + 1;
end;

function ChaCha20(const key: AnsiString; counter: LongWord;
                  const nonce, data: AnsiString): AnsiString;
var st, w: TChaChaState; ks: array[0..63] of Byte; i, k, n: Integer; src, dst: PByte;
begin
  ChaChaInit(st, key, counter, nonce);
  n := Length(data);
  SetLength(Result, n);
  if n = 0 then Exit;
  src := PByte(@data[1]);
  dst := PByte(@Result[1]);
  while n >= 64 do
  begin
    ChaChaBlock(st, w);
    for i := 0 to 15 do PutLe(dst + 4 * i, GetLe(src + 4 * i) xor w[i]);
    src := src + 64;
    dst := dst + 64;
    n := n - 64;
  end;
  if n > 0 then
  begin
    ChaChaBlock(st, w);
    for i := 0 to 15 do PutLe(PByte(@ks[0]) + 4 * i, w[i]);
    for k := 0 to n - 1 do dst[k] := src[k] xor ks[k];
  end;
end;

{ --- Poly1305 (RFC 8439) over native 5x26-bit limbs (poly1305-donna style);
      no bignum, all arithmetic in Int64. --- }

type
  TPoly = record
    r0, r1, r2, r3, r4: Int64;
    h0, h1, h2, h3, h4: Int64;
  end;

const
  M26 = $3ffffff;

procedure PolyInit(var a: TPoly; const key: AnsiString);
var t0, t1, t2, t3: Int64;
begin
  if Length(key) <> 32 then
    raise EChaCha20Poly1305.Create('poly1305: the key must be 32 bytes, not ' +
                                   LenName(Length(key)));
  t0 := Le32(key, 1); t1 := Le32(key, 5); t2 := Le32(key, 9); t3 := Le32(key, 13);
  { r, with the clamp folded into the masks }
  a.r0 :=  t0                         and $3ffffff;
  a.r1 := ((t0 shr 26) or (t1 shl 6)) and $3ffff03;
  a.r2 := ((t1 shr 20) or (t2 shl 12)) and $3ffc0ff;
  a.r3 := ((t2 shr 14) or (t3 shl 18)) and $3f03fff;
  a.r4 :=  (t3 shr 8)                 and $00fffff;
  a.h0 := 0; a.h1 := 0; a.h2 := 0; a.h3 := 0; a.h4 := 0;
end;

{ `count` whole blocks of 16 bytes; hibit is the bit after a block's 128 }
procedure PolyBlocks(var a: TPoly; p: PByte; count: Integer; hibit: Int64);
var
  r0, r1, r2, r3, r4, s1, s2, s3, s4: Int64;
  h0, h1, h2, h3, h4: Int64;
  d0, d1, d2, d3, d4, c: Int64;
  t0, t1, t2, t3: Int64;
begin
  r0 := a.r0; r1 := a.r1; r2 := a.r2; r3 := a.r3; r4 := a.r4;
  s1 := r1 * 5; s2 := r2 * 5; s3 := r3 * 5; s4 := r4 * 5;
  h0 := a.h0; h1 := a.h1; h2 := a.h2; h3 := a.h3; h4 := a.h4;
  while count > 0 do
  begin
    t0 := GetLe(p); t1 := GetLe(p + 4); t2 := GetLe(p + 8); t3 := GetLe(p + 12);
    h0 := h0 + ( t0                          and M26);
    h1 := h1 + (((t0 shr 26) or (t1 shl 6))  and M26);
    h2 := h2 + (((t1 shr 20) or (t2 shl 12)) and M26);
    h3 := h3 + (((t2 shr 14) or (t3 shl 18)) and M26);
    h4 := h4 + ((t3 shr 8) or hibit);

    { d = h * r mod (2^130-5), schoolbook with the *5 reduction baked in }
    d0 := h0*r0 + h1*s4 + h2*s3 + h3*s2 + h4*s1;
    d1 := h0*r1 + h1*r0 + h2*s4 + h3*s3 + h4*s2;
    d2 := h0*r2 + h1*r1 + h2*r0 + h3*s4 + h4*s3;
    d3 := h0*r3 + h1*r2 + h2*r1 + h3*r0 + h4*s4;
    d4 := h0*r4 + h1*r3 + h2*r2 + h3*r1 + h4*r0;

    c := d0 shr 26; h0 := d0 and M26;
    d1 := d1 + c; c := d1 shr 26; h1 := d1 and M26;
    d2 := d2 + c; c := d2 shr 26; h2 := d2 and M26;
    d3 := d3 + c; c := d3 shr 26; h3 := d3 and M26;
    d4 := d4 + c; c := d4 shr 26; h4 := d4 and M26;
    h0 := h0 + c * 5; c := h0 shr 26; h0 := h0 and M26;
    h1 := h1 + c;

    p := p + 16;
    count := count - 1;
  end;
  a.h0 := h0; a.h1 := h1; a.h2 := h2; a.h3 := h3; a.h4 := h4;
end;

{ All of `s`; its last block when that is not whole: with zeroes behind it when
  `padded`, as the AEAD has it, else with the MAC's own 0x01 byte. }
procedure PolyBytes(var a: TPoly; const s: AnsiString; padded: Boolean);
var n, whole, i: Integer; last: array[0..15] of Byte; hibit: Int64;
begin
  n := Length(s);
  whole := n div 16;
  if whole > 0 then PolyBlocks(a, PByte(@s[1]), whole, 1 shl 24);
  n := n - 16 * whole;
  if n = 0 then Exit;
  for i := 0 to 15 do
    if i < n then last[i] := Ord(s[16 * whole + i + 1]) else last[i] := 0;
  hibit := 1 shl 24;
  if not padded then begin last[n] := 1; hibit := 0; end;
  PolyBlocks(a, PByte(@last[0]), 1, hibit);
end;

function PolyTag(var a: TPoly; const key: AnsiString): AnsiString;
var
  h0, h1, h2, h3, h4, c, keep, take: Int64;
  g0, g1, g2, g3, g4: Int64;
  f0, f1, f2, f3: Int64;
begin
  h0 := a.h0; h1 := a.h1; h2 := a.h2; h3 := a.h3; h4 := a.h4;
  { fully carry h }
  c := h1 shr 26; h1 := h1 and M26; h2 := h2 + c;
  c := h2 shr 26; h2 := h2 and M26; h3 := h3 + c;
  c := h3 shr 26; h3 := h3 and M26; h4 := h4 + c;
  c := h4 shr 26; h4 := h4 and M26; h0 := h0 + c * 5;
  c := h0 shr 26; h0 := h0 and M26; h1 := h1 + c;

  { g = h - p (where p = 2^130-5) }
  g0 := h0 + 5; c := g0 shr 26; g0 := g0 and M26;
  g1 := h1 + c; c := g1 shr 26; g1 := g1 and M26;
  g2 := h2 + c; c := g2 shr 26; g2 := g2 and M26;
  g3 := h3 + c; c := g3 shr 26; g3 := g3 and M26;
  g4 := h4 + c - (1 shl 26);

  { if g >= 0 then h >= p: use g (= h-p), else keep h. Without a branch: which
    of the two it is depends on the secret }
  keep := -(g4 shr 63);              { all ones when g4 is negative }
  take := not keep;
  h0 := (h0 and keep) or (g0 and take);
  h1 := (h1 and keep) or (g1 and take);
  h2 := (h2 and keep) or (g2 and take);
  h3 := (h3 and keep) or (g3 and take);
  h4 := (h4 and keep) or (g4 and take and M26);

  { pack 5x26 -> 4x32, then add s = key[16..31] with carry }
  f0 := ( h0        or (h1 shl 26)) and $ffffffff;
  f1 := ((h1 shr 6) or (h2 shl 20)) and $ffffffff;
  f2 := ((h2 shr 12) or (h3 shl 14)) and $ffffffff;
  f3 := ((h3 shr 18) or (h4 shl 8)) and $ffffffff;

  f0 := f0 + Le32(key, 17); c := f0 shr 32; f0 := f0 and $ffffffff;
  f1 := f1 + Le32(key, 21) + c; c := f1 shr 32; f1 := f1 and $ffffffff;
  f2 := f2 + Le32(key, 25) + c; c := f2 shr 32; f2 := f2 and $ffffffff;
  f3 := f3 + Le32(key, 29) + c; f3 := f3 and $ffffffff;

  Result := PutLe32(LongWord(f0)) + PutLe32(LongWord(f1)) +
            PutLe32(LongWord(f2)) + PutLe32(LongWord(f3));
end;

function Poly1305(const key, msg: AnsiString): AnsiString;
var a: TPoly;
begin
  PolyInit(a, key);
  PolyBytes(a, msg, False);
  Poly1305 := PolyTag(a, key);
end;

{ --- AEAD --- }

function Le64(n: Integer): AnsiString;
var i: Integer; v: Int64;
begin
  SetLength(Result, 8);
  v := n;
  for i := 1 to 8 do begin Result[i] := Chr(v and $FF); v := v shr 8; end;
end;

function Poly1305KeyGen(const key, nonce: AnsiString): AnsiString;
var st, w: TChaChaState; i: Integer;
begin
  ChaChaInit(st, key, 0, nonce);
  ChaChaBlock(st, w);
  Result := '';
  for i := 0 to 7 do Result := Result + PutLe32(w[i]);
end;

{ The tag over aad || pad || ct || pad || the two lengths }
function AeadTag(const otk, aad, ct: AnsiString): AnsiString;
var a: TPoly;
begin
  PolyInit(a, otk);
  PolyBytes(a, aad, True);
  PolyBytes(a, ct, True);
  PolyBytes(a, Le64(Length(aad)) + Le64(Length(ct)), True);
  AeadTag := PolyTag(a, otk);
end;

function Chacha20Poly1305Seal(const key, nonce, aad, plaintext: AnsiString): AnsiString;
var ct: AnsiString;
begin
  ct := ChaCha20(key, 1, nonce, plaintext);
  Result := ct + AeadTag(Poly1305KeyGen(key, nonce), aad, ct);
end;

function ConstEq(const a, b: AnsiString): Boolean;
var i, diff: Integer;
begin
  if Length(a) <> Length(b) then begin Result := False; Exit; end;
  diff := 0;
  for i := 1 to Length(a) do diff := diff or (Ord(a[i]) xor Ord(b[i]));
  Result := diff = 0;
end;

function Chacha20Poly1305Open(const key, nonce, aad, ciphertextAndTag: AnsiString;
                             var plaintext: AnsiString): Boolean;
var otk, ct, tag, want: AnsiString; clen: Integer;
begin
  plaintext := '';
  Result := False;
  otk := Poly1305KeyGen(key, nonce);   { first: a bad key raises, whatever the input }
  if Length(ciphertextAndTag) < 16 then Exit;
  clen := Length(ciphertextAndTag) - 16;
  ct  := Copy(ciphertextAndTag, 1, clen);
  tag := Copy(ciphertextAndTag, clen + 1, 16);
  want := AeadTag(otk, aad, ct);
  if not ConstEq(tag, want) then Exit;            { auth fail — do not release }
  plaintext := ChaCha20(key, 1, nonce, ct);
  Result := True;
end;

end.
