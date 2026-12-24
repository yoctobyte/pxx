{ SPDX-License-Identifier: 0BSD }
unit mimic_hashlib;

{ hashlib for Nil Python: MD5 (RFC 1321), SHA-1 and SHA-2 (FIPS 180-4), SHA-3 and
  SHAKE (FIPS 202), BLAKE2 (RFC 7693, without the tree parameters), PBKDF2
  (RFC 8018) and scrypt (RFC 7914). An object keeps the state and one block, not
  what it was given. The tables are the ones the standards define: the leading
  bits of square and cube roots of the first primes, of sines, and Keccak's
  shift register. }

interface

uses pylib, pyeval, sysutils;

type
  { CPython calls this type `_hashlib.HASH`. }
  HASH = class
  public
    name: AnsiString;
    digest_size: Integer;
    block_size: Integer;
    FAlg: Integer;
    S32: array[0..7] of LongWord;
    S64: array[0..24] of UInt64;
    FBuf: array[0..199] of Byte;
    FFill: Integer;
    FTotal: Int64;
    procedure update(const data: Variant);
    function digest(const length: Variant = 0): TPyBytes;
    function hexdigest(const length: Variant = 0): AnsiString;
    function copy: HASH;
    function __repr__: AnsiString;
    procedure Feed(p: PByte; n: Int64);
    procedure Block(p: PByte);
    procedure Finish(outp: PByte; n: Integer);
    function Raw(const length: Variant): AnsiString;
  end;

function md5(const data: Variant = 0; usedforsecurity: Boolean = True): HASH;
function sha1(const data: Variant = 0; usedforsecurity: Boolean = True): HASH;
function sha224(const data: Variant = 0; usedforsecurity: Boolean = True): HASH;
function sha256(const data: Variant = 0; usedforsecurity: Boolean = True): HASH;
function sha384(const data: Variant = 0; usedforsecurity: Boolean = True): HASH;
function sha512(const data: Variant = 0; usedforsecurity: Boolean = True): HASH;
function sha3_224(const data: Variant = 0; usedforsecurity: Boolean = True): HASH;
function sha3_256(const data: Variant = 0; usedforsecurity: Boolean = True): HASH;
function sha3_384(const data: Variant = 0; usedforsecurity: Boolean = True): HASH;
function sha3_512(const data: Variant = 0; usedforsecurity: Boolean = True): HASH;
function shake_128(const data: Variant = 0; usedforsecurity: Boolean = True): HASH;
function shake_256(const data: Variant = 0; usedforsecurity: Boolean = True): HASH;
function blake2b(const data: Variant = 0; digest_size: Integer = 64; const key: Variant = 0;
                 const salt: Variant = 0; const person: Variant = 0;
                 usedforsecurity: Boolean = True): HASH;
function blake2s(const data: Variant = 0; digest_size: Integer = 32; const key: Variant = 0;
                 const salt: Variant = 0; const person: Variant = 0;
                 usedforsecurity: Boolean = True): HASH;
{ hashlib.new: `new` is a word of Pascal's own }
function &new(const name: AnsiString; const data: Variant = 0; usedforsecurity: Boolean = True): HASH;
function pbkdf2_hmac(const hash_name: AnsiString; const password, salt: Variant; iterations: Int64;
                     const dklen: Variant = 0): TPyBytes;
function scrypt(const password: Variant; const salt: Variant = 0; n: Int64 = 0; r: Int64 = 0;
                p: Int64 = 0; maxmem: Int64 = 0; dklen: Integer = 64): TPyBytes;
function file_digest(const fileobj, digest: Variant): HASH;

var
  algorithms_guaranteed, algorithms_available: Variant;

{ Pascal surface: the 20-byte SHA-1 of `msg`, as raw bytes in a string. }
function Sha1Raw(const msg: AnsiString): AnsiString;
{ ...and any of them by name }
function HashRaw(const name, msg: AnsiString): AnsiString;

implementation

const
  MD5_K: array[0..63] of LongWord = (
    $D76AA478, $E8C7B756, $242070DB, $C1BDCEEE, $F57C0FAF, $4787C62A,
    $A8304613, $FD469501, $698098D8, $8B44F7AF, $FFFF5BB1, $895CD7BE,
    $6B901122, $FD987193, $A679438E, $49B40821, $F61E2562, $C040B340,
    $265E5A51, $E9B6C7AA, $D62F105D, $02441453, $D8A1E681, $E7D3FBC8,
    $21E1CDE6, $C33707D6, $F4D50D87, $455A14ED, $A9E3E905, $FCEFA3F8,
    $676F02D9, $8D2A4C8A, $FFFA3942, $8771F681, $6D9D6122, $FDE5380C,
    $A4BEEA44, $4BDECFA9, $F6BB4B60, $BEBFBC70, $289B7EC6, $EAA127FA,
    $D4EF3085, $04881D05, $D9D4D039, $E6DB99E5, $1FA27CF8, $C4AC5665,
    $F4292244, $432AFF97, $AB9423A7, $FC93A039, $655B59C3, $8F0CCC92,
    $FFEFF47D, $85845DD1, $6FA87E4F, $FE2CE6E0, $A3014314, $4E0811A1,
    $F7537E82, $BD3AF235, $2AD7D2BB, $EB86D391);
  MD5_S: array[0..15] of Integer = (7, 12, 17, 22, 5, 9, 14, 20, 4, 11, 16, 23, 6, 10, 15, 21);
  SHA256_K: array[0..63] of LongWord = (
    $428A2F98, $71374491, $B5C0FBCF, $E9B5DBA5, $3956C25B, $59F111F1,
    $923F82A4, $AB1C5ED5, $D807AA98, $12835B01, $243185BE, $550C7DC3,
    $72BE5D74, $80DEB1FE, $9BDC06A7, $C19BF174, $E49B69C1, $EFBE4786,
    $0FC19DC6, $240CA1CC, $2DE92C6F, $4A7484AA, $5CB0A9DC, $76F988DA,
    $983E5152, $A831C66D, $B00327C8, $BF597FC7, $C6E00BF3, $D5A79147,
    $06CA6351, $14292967, $27B70A85, $2E1B2138, $4D2C6DFC, $53380D13,
    $650A7354, $766A0ABB, $81C2C92E, $92722C85, $A2BFE8A1, $A81A664B,
    $C24B8B70, $C76C51A3, $D192E819, $D6990624, $F40E3585, $106AA070,
    $19A4C116, $1E376C08, $2748774C, $34B0BCB5, $391C0CB3, $4ED8AA4A,
    $5B9CCA4F, $682E6FF3, $748F82EE, $78A5636F, $84C87814, $8CC70208,
    $90BEFFFA, $A4506CEB, $BEF9A3F7, $C67178F2);
  SHA512_K: array[0..79] of UInt64 = (
    $428A2F98D728AE22, $7137449123EF65CD, $B5C0FBCFEC4D3B2F,
    $E9B5DBA58189DBBC, $3956C25BF348B538, $59F111F1B605D019,
    $923F82A4AF194F9B, $AB1C5ED5DA6D8118, $D807AA98A3030242,
    $12835B0145706FBE, $243185BE4EE4B28C, $550C7DC3D5FFB4E2,
    $72BE5D74F27B896F, $80DEB1FE3B1696B1, $9BDC06A725C71235,
    $C19BF174CF692694, $E49B69C19EF14AD2, $EFBE4786384F25E3,
    $0FC19DC68B8CD5B5, $240CA1CC77AC9C65, $2DE92C6F592B0275,
    $4A7484AA6EA6E483, $5CB0A9DCBD41FBD4, $76F988DA831153B5,
    $983E5152EE66DFAB, $A831C66D2DB43210, $B00327C898FB213F,
    $BF597FC7BEEF0EE4, $C6E00BF33DA88FC2, $D5A79147930AA725,
    $06CA6351E003826F, $142929670A0E6E70, $27B70A8546D22FFC,
    $2E1B21385C26C926, $4D2C6DFC5AC42AED, $53380D139D95B3DF,
    $650A73548BAF63DE, $766A0ABB3C77B2A8, $81C2C92E47EDAEE6,
    $92722C851482353B, $A2BFE8A14CF10364, $A81A664BBC423001,
    $C24B8B70D0F89791, $C76C51A30654BE30, $D192E819D6EF5218,
    $D69906245565A910, $F40E35855771202A, $106AA07032BBD1B8,
    $19A4C116B8D2D0C8, $1E376C085141AB53, $2748774CDF8EEB99,
    $34B0BCB5E19B48A8, $391C0CB3C5C95A63, $4ED8AA4AE3418ACB,
    $5B9CCA4F7763E373, $682E6FF3D6B2B8A3, $748F82EE5DEFB2FC,
    $78A5636F43172F60, $84C87814A1F0AB72, $8CC702081A6439EC,
    $90BEFFFA23631E28, $A4506CEBDE82BDE9, $BEF9A3F7B2C67915,
    $C67178F2E372532B, $CA273ECEEA26619C, $D186B8C721C0C207,
    $EADA7DD6CDE0EB1E, $F57D4F7FEE6ED178, $06F067AA72176FBA,
    $0A637DC5A2C898A6, $113F9804BEF90DAE, $1B710B35131C471B,
    $28DB77F523047D84, $32CAAB7B40C72493, $3C9EBE0A15C9BEBC,
    $431D67C49C100D4C, $4CC5D4BECB3E42B6, $597F299CFC657E2A,
    $5FCB6FAB3AD6FAEC, $6C44198C4A475817);
  INIT224: array[0..7] of LongWord = (
    $C1059ED8, $367CD507, $3070DD17, $F70E5939,
    $FFC00B31, $68581511, $64F98FA7, $BEFA4FA4);
  INIT256: array[0..7] of LongWord = (
    $6A09E667, $BB67AE85, $3C6EF372, $A54FF53A,
    $510E527F, $9B05688C, $1F83D9AB, $5BE0CD19);
  INIT384: array[0..7] of UInt64 = (
    $CBBB9D5DC1059ED8, $629A292A367CD507, $9159015A3070DD17,
    $152FECD8F70E5939, $67332667FFC00B31, $8EB44A8768581511,
    $DB0C2E0D64F98FA7, $47B5481DBEFA4FA4);
  INIT512: array[0..7] of UInt64 = (
    $6A09E667F3BCC908, $BB67AE8584CAA73B, $3C6EF372FE94F82B,
    $A54FF53A5F1D36F1, $510E527FADE682D1, $9B05688C2B3E6C1F,
    $1F83D9ABFB41BD6B, $5BE0CD19137E2179);
  KECCAK_RC: array[0..23] of UInt64 = (
    $0000000000000001, $0000000000008082, $800000000000808A,
    $8000000080008000, $000000000000808B, $0000000080000001,
    $8000000080008081, $8000000000008009, $000000000000008A,
    $0000000000000088, $0000000080008009, $000000008000000A,
    $000000008000808B, $800000000000008B, $8000000000008089,
    $8000000000008003, $8000000000008002, $8000000000000080,
    $000000000000800A, $800000008000000A, $8000000080008081,
    $8000000000008080, $0000000080000001, $8000000080008008);
  KECCAK_ROT: array[0..23] of Integer = (1, 3, 6, 10, 15, 21, 28, 36, 45, 55, 2, 14, 27, 41, 56, 8, 25, 43, 62, 18, 39, 61, 20, 44);
  KECCAK_LANE: array[0..23] of Integer = (10, 7, 11, 17, 18, 3, 5, 16, 8, 21, 24, 4, 15, 23, 19, 13, 12, 2, 20, 14, 22, 9, 6, 1);
  { the message word order of each BLAKE2 round, one hexadecimal digit a word }
  BLAKE_SIGMA: array[0..9] of AnsiString = (
    '0123456789ABCDEF',
    'EA489FD61C02B753',
    'B8C052FDAE367194',
    '7931DCBE265A40F8',
    '905724AFE1BC683D',
    '2C6A0B834D75FE19',
    'C51FED4A0763928B',
    'DB7EC13950F4862A',
    '6FE9B308C2D714A5',
    'A2847615FB9E3CD0');

  A_MD5 = 1; A_SHA1 = 2; A_SHA256 = 3; A_SHA512 = 4; A_SHA3 = 5; A_SHAKE = 6;
  A_BLAKE2B = 7; A_BLAKE2S = 8;
  ALGOS = 'blake2b blake2s md5 sha1 sha224 sha256 sha384 sha3_224 sha3_256 sha3_384 sha3_512 '
        + 'sha512 shake_128 shake_256';

function Be32(p: PByte): LongWord;
begin
  Result := (LongWord(p[0]) shl 24) or (LongWord(p[1]) shl 16) or (LongWord(p[2]) shl 8) or LongWord(p[3]);
end;

function Le32(p: PByte): LongWord;
begin
  Result := (LongWord(p[3]) shl 24) or (LongWord(p[2]) shl 16) or (LongWord(p[1]) shl 8) or LongWord(p[0]);
end;

function Be64(p: PByte): UInt64;
begin
  Result := (UInt64(Be32(p)) shl 32) or UInt64(Be32(PByte(NativeInt(p) + 4)));
end;

function Le64(p: PByte): UInt64;
begin
  Result := (UInt64(Le32(PByte(NativeInt(p) + 4))) shl 32) or UInt64(Le32(p));
end;

function At(p: PByte; n: Int64): PByte;
begin
  Result := PByte(NativeInt(p) + n);
end;

procedure Md5Block(h: HASH; p: PByte);
var w: array[0..15] of LongWord; a, b, c, d, f, t: LongWord; i, g, s: Integer;
begin
  for i := 0 to 15 do w[i] := Le32(At(p, i * 4));
  a := h.S32[0]; b := h.S32[1]; c := h.S32[2]; d := h.S32[3];
  for i := 0 to 63 do
  begin
    if i < 16 then begin f := (b and c) or ((not b) and d); g := i; end
    else if i < 32 then begin f := (d and b) or ((not d) and c); g := (5 * i + 1) and 15; end
    else if i < 48 then begin f := b xor c xor d; g := (3 * i + 5) and 15; end
    else begin f := c xor (b or (not d)); g := (7 * i) and 15; end;
    s := MD5_S[(i shr 4) * 4 + (i and 3)];
    t := a + f + MD5_K[i] + w[g];
    a := d; d := c; c := b;
    t := (t shl s) or (t shr (32 - s));
    b := b + t;
  end;
  h.S32[0] := h.S32[0] + a; h.S32[1] := h.S32[1] + b;
  h.S32[2] := h.S32[2] + c; h.S32[3] := h.S32[3] + d;
end;

procedure Sha1Block(h: HASH; p: PByte);
var w: array[0..79] of LongWord; a, b, c, d, e, f, k, t: LongWord; i: Integer;
begin
  for i := 0 to 15 do w[i] := Be32(At(p, i * 4));
  for i := 16 to 79 do
  begin
    t := w[i - 3] xor w[i - 8] xor w[i - 14] xor w[i - 16];
    w[i] := (t shl 1) or (t shr 31);
  end;
  a := h.S32[0]; b := h.S32[1]; c := h.S32[2]; d := h.S32[3]; e := h.S32[4];
  for i := 0 to 79 do
  begin
    if i < 20 then begin f := (b and c) or ((not b) and d); k := $5A827999; end
    else if i < 40 then begin f := b xor c xor d; k := $6ED9EBA1; end
    else if i < 60 then begin f := (b and c) or (b and d) or (c and d); k := $8F1BBCDC; end
    else begin f := b xor c xor d; k := $CA62C1D6; end;
    t := (a shl 5) or (a shr 27);
    t := t + f + e + k + w[i];
    e := d; d := c; c := (b shl 30) or (b shr 2); b := a; a := t;
  end;
  h.S32[0] := h.S32[0] + a; h.S32[1] := h.S32[1] + b; h.S32[2] := h.S32[2] + c;
  h.S32[3] := h.S32[3] + d; h.S32[4] := h.S32[4] + e;
end;

procedure Sha256Block(h: HASH; p: PByte);
var w: array[0..63] of LongWord; v: array[0..7] of LongWord; x, s0, s1, t1, t2: LongWord; i: Integer;
begin
  for i := 0 to 15 do w[i] := Be32(At(p, i * 4));
  for i := 16 to 63 do
  begin
    x := w[i - 15];
    s0 := ((x shr 7) or (x shl 25)) xor ((x shr 18) or (x shl 14)) xor (x shr 3);
    x := w[i - 2];
    s1 := ((x shr 17) or (x shl 15)) xor ((x shr 19) or (x shl 13)) xor (x shr 10);
    w[i] := w[i - 16] + s0 + w[i - 7] + s1;
  end;
  for i := 0 to 7 do v[i] := h.S32[i];
  for i := 0 to 63 do
  begin
    x := v[4];
    s1 := ((x shr 6) or (x shl 26)) xor ((x shr 11) or (x shl 21)) xor ((x shr 25) or (x shl 7));
    t1 := v[7] + s1 + ((x and v[5]) xor ((not x) and v[6])) + SHA256_K[i] + w[i];
    x := v[0];
    s0 := ((x shr 2) or (x shl 30)) xor ((x shr 13) or (x shl 19)) xor ((x shr 22) or (x shl 10));
    t2 := s0 + ((x and v[1]) xor (x and v[2]) xor (v[1] and v[2]));
    v[7] := v[6]; v[6] := v[5]; v[5] := v[4]; v[4] := v[3] + t1;
    v[3] := v[2]; v[2] := v[1]; v[1] := v[0]; v[0] := t1 + t2;
  end;
  for i := 0 to 7 do h.S32[i] := h.S32[i] + v[i];
end;

procedure Sha512Block(h: HASH; p: PByte);
var w: array[0..79] of UInt64; v: array[0..7] of UInt64; x, s0, s1, t1, t2: UInt64; i: Integer;
begin
  for i := 0 to 15 do w[i] := Be64(At(p, i * 8));
  for i := 16 to 79 do
  begin
    x := w[i - 15];
    s0 := ((x shr 1) or (x shl 63)) xor ((x shr 8) or (x shl 56)) xor (x shr 7);
    x := w[i - 2];
    s1 := ((x shr 19) or (x shl 45)) xor ((x shr 61) or (x shl 3)) xor (x shr 6);
    w[i] := w[i - 16] + s0 + w[i - 7] + s1;
  end;
  for i := 0 to 7 do v[i] := h.S64[i];
  for i := 0 to 79 do
  begin
    x := v[4];
    s1 := ((x shr 14) or (x shl 50)) xor ((x shr 18) or (x shl 46)) xor ((x shr 41) or (x shl 23));
    t1 := v[7] + s1 + ((x and v[5]) xor ((not x) and v[6])) + SHA512_K[i] + w[i];
    x := v[0];
    s0 := ((x shr 28) or (x shl 36)) xor ((x shr 34) or (x shl 30)) xor ((x shr 39) or (x shl 25));
    t2 := s0 + ((x and v[1]) xor (x and v[2]) xor (v[1] and v[2]));
    v[7] := v[6]; v[6] := v[5]; v[5] := v[4]; v[4] := v[3] + t1;
    v[3] := v[2]; v[2] := v[1]; v[1] := v[0]; v[0] := t1 + t2;
  end;
  for i := 0 to 7 do h.S64[i] := h.S64[i] + v[i];
end;

procedure Keccak(h: HASH);
var c: array[0..4] of UInt64; r, x, y, n, k: Integer; t, u: UInt64;
begin
  for r := 0 to 23 do
  begin
    for x := 0 to 4 do
      c[x] := h.S64[x] xor h.S64[x + 5] xor h.S64[x + 10] xor h.S64[x + 15] xor h.S64[x + 20];
    for x := 0 to 4 do
    begin
      u := c[(x + 1) mod 5];
      t := c[(x + 4) mod 5] xor ((u shl 1) or (u shr 63));
      for y := 0 to 4 do h.S64[x + y * 5] := h.S64[x + y * 5] xor t;
    end;
    t := h.S64[1];
    for x := 0 to 23 do
    begin
      n := KECCAK_LANE[x];
      k := KECCAK_ROT[x];
      u := h.S64[n];
      h.S64[n] := (t shl k) or (t shr (64 - k));
      t := u;
    end;
    for y := 0 to 4 do
    begin
      for x := 0 to 4 do c[x] := h.S64[y * 5 + x];
      for x := 0 to 4 do
        h.S64[y * 5 + x] := c[x] xor ((not c[(x + 1) mod 5]) and c[(x + 2) mod 5]);
    end;
    h.S64[0] := h.S64[0] xor KECCAK_RC[r];
  end;
end;

{ BLAKE2's compression: count is what has been hashed with this block, last its flag }
procedure Blake2bBlock(h: HASH; p: PByte; count: Int64; last: Boolean);
var m: array[0..15] of UInt64; v: array[0..15] of UInt64; r, i, ia, ib, ic, id, n: Integer; t: UInt64;
    sg: AnsiString;
begin
  for i := 0 to 15 do m[i] := Le64(At(p, i * 8));
  for i := 0 to 7 do begin v[i] := h.S64[i]; v[i + 8] := INIT512[i]; end;
  v[12] := v[12] xor UInt64(count);
  if last then v[14] := not v[14];
  for r := 0 to 11 do
  begin
    sg := BLAKE_SIGMA[r mod 10];
    for i := 0 to 7 do
    begin
      ia := i and 3;
      if i < 4 then begin ib := ia + 4; ic := ia + 8; id := ia + 12; end
      else begin ib := 4 + ((ia + 1) and 3); ic := 8 + ((ia + 2) and 3); id := 12 + ((ia + 3) and 3); end;
      n := Ord(sg[i * 2 + 1]) - 48; if n > 9 then n := n - 7;
      v[ia] := v[ia] + v[ib] + m[n];
      t := v[id] xor v[ia]; v[id] := (t shr 32) or (t shl 32);
      v[ic] := v[ic] + v[id];
      t := v[ib] xor v[ic]; v[ib] := (t shr 24) or (t shl 40);
      n := Ord(sg[i * 2 + 2]) - 48; if n > 9 then n := n - 7;
      v[ia] := v[ia] + v[ib] + m[n];
      t := v[id] xor v[ia]; v[id] := (t shr 16) or (t shl 48);
      v[ic] := v[ic] + v[id];
      t := v[ib] xor v[ic]; v[ib] := (t shr 63) or (t shl 1);
    end;
  end;
  for i := 0 to 7 do h.S64[i] := h.S64[i] xor v[i] xor v[i + 8];
end;

procedure Blake2sBlock(h: HASH; p: PByte; count: Int64; last: Boolean);
var m: array[0..15] of LongWord; v: array[0..15] of LongWord; r, i, ia, ib, ic, id, n: Integer; t: LongWord;
    sg: AnsiString;
begin
  for i := 0 to 15 do m[i] := Le32(At(p, i * 4));
  for i := 0 to 7 do begin v[i] := h.S32[i]; v[i + 8] := INIT256[i]; end;
  v[12] := v[12] xor LongWord(count and $FFFFFFFF);
  v[13] := v[13] xor LongWord((count shr 32) and $FFFFFFFF);
  if last then v[14] := not v[14];
  for r := 0 to 9 do
  begin
    sg := BLAKE_SIGMA[r];
    for i := 0 to 7 do
    begin
      ia := i and 3;
      if i < 4 then begin ib := ia + 4; ic := ia + 8; id := ia + 12; end
      else begin ib := 4 + ((ia + 1) and 3); ic := 8 + ((ia + 2) and 3); id := 12 + ((ia + 3) and 3); end;
      n := Ord(sg[i * 2 + 1]) - 48; if n > 9 then n := n - 7;
      v[ia] := v[ia] + v[ib] + m[n];
      t := v[id] xor v[ia]; v[id] := (t shr 16) or (t shl 16);
      v[ic] := v[ic] + v[id];
      t := v[ib] xor v[ic]; v[ib] := (t shr 12) or (t shl 20);
      n := Ord(sg[i * 2 + 2]) - 48; if n > 9 then n := n - 7;
      v[ia] := v[ia] + v[ib] + m[n];
      t := v[id] xor v[ia]; v[id] := (t shr 8) or (t shl 24);
      v[ic] := v[ic] + v[id];
      t := v[ib] xor v[ic]; v[ib] := (t shr 7) or (t shl 25);
    end;
  end;
  for i := 0 to 7 do h.S32[i] := h.S32[i] xor v[i] xor v[i + 8];
end;

procedure HASH.Block(p: PByte);
var i: Integer;
begin
  case FAlg of
    A_MD5: Md5Block(Self, p);
    A_SHA1: Sha1Block(Self, p);
    A_SHA256: Sha256Block(Self, p);
    A_SHA512: Sha512Block(Self, p);
    A_SHA3, A_SHAKE:
      begin
        for i := 0 to block_size div 8 - 1 do S64[i] := S64[i] xor Le64(At(p, i * 8));
        Keccak(Self);
      end;
    A_BLAKE2B: Blake2bBlock(Self, p, FTotal, False);
    A_BLAKE2S: Blake2sBlock(Self, p, FTotal, False);
  end;
end;

procedure HASH.Feed(p: PByte; n: Int64);
var k: Int64; blake: Boolean;
begin
  { BLAKE2 marks its last block, so a full one waits until more comes }
  blake := FAlg >= A_BLAKE2B;
  while n > 0 do
  begin
    if blake and (FFill = block_size) then
    begin
      Block(@FBuf[0]);
      FFill := 0;
    end;
    if (FFill = 0) and ((n > block_size) or ((n = block_size) and not blake)) then
    begin
      FTotal := FTotal + block_size;
      Block(p);
      p := At(p, block_size);
      n := n - block_size;
      Continue;
    end;
    k := block_size - FFill;
    if k > n then k := n;
    Move(p^, FBuf[FFill], k);
    FFill := FFill + Integer(k);
    FTotal := FTotal + k;
    p := At(p, k);
    n := n - k;
    if (FFill = block_size) and not blake then
    begin
      Block(@FBuf[0]);
      FFill := 0;
    end;
  end;
end;

{ Ends the hash: Self is of no use after it. }
procedure HASH.Finish(outp: PByte; n: Integer);
var i, k, lenAt: Integer; bits: Int64;
begin
  if FAlg >= A_BLAKE2B then
  begin
    for i := FFill to block_size - 1 do FBuf[i] := 0;
    if FAlg = A_BLAKE2B then Blake2bBlock(Self, @FBuf[0], FTotal, True)
    else Blake2sBlock(Self, @FBuf[0], FTotal, True);
    for i := 0 to n - 1 do
      if FAlg = A_BLAKE2B then outp[i] := Byte((S64[i shr 3] shr ((i and 7) * 8)) and $FF)
      else outp[i] := Byte((S32[i shr 2] shr ((i and 3) * 8)) and $FF);
    Exit;
  end;
  if (FAlg = A_SHA3) or (FAlg = A_SHAKE) then
  begin
    for i := FFill to block_size - 1 do FBuf[i] := 0;
    if FAlg = A_SHA3 then FBuf[FFill] := $06 else FBuf[FFill] := $1F;
    FBuf[block_size - 1] := FBuf[block_size - 1] or $80;
    Block(@FBuf[0]);
    k := 0;
    for i := 0 to n - 1 do
    begin
      if k = block_size then begin Keccak(Self); k := 0; end;
      outp[i] := Byte((S64[k shr 3] shr ((k and 7) * 8)) and $FF);
      Inc(k);
    end;
    Exit;
  end;
  bits := FTotal * 8;
  if FAlg = A_SHA512 then lenAt := 120 else lenAt := 56;
  k := FFill;
  FBuf[k] := $80;
  Inc(k);
  { the length field of SHA-512 is 16 bytes, of which the first 8 stay zero }
  if ((FAlg = A_SHA512) and (k > 112)) or ((FAlg <> A_SHA512) and (k > 56)) then
  begin
    for i := k to block_size - 1 do FBuf[i] := 0;
    Block(@FBuf[0]);
    k := 0;
  end;
  for i := k to block_size - 1 do FBuf[i] := 0;
  for i := 0 to 7 do
    if FAlg = A_MD5 then FBuf[lenAt + i] := Byte((bits shr (i * 8)) and $FF)
    else FBuf[lenAt + 7 - i] := Byte((bits shr (i * 8)) and $FF);
  Block(@FBuf[0]);
  for i := 0 to n - 1 do
    case FAlg of
      A_MD5: outp[i] := Byte((S32[i shr 2] shr ((i and 3) * 8)) and $FF);
      A_SHA512: outp[i] := Byte((S64[i shr 3] shr (56 - (i and 7) * 8)) and $FF);
    else outp[i] := Byte((S32[i shr 2] shr (24 - (i and 3) * 8)) and $FF);
    end;
end;

{ -- the Python side ------------------------------------------------------ }

function Given(const v: Variant): Boolean;
{ An argument left out arrives as the 0 its declaration has. }
begin
  Result := not ((pyvartag(v) = 0) or ((pyvartag(v) = 1) and (Int64(v) = 0)));
end;

function BytesOf(const v: Variant; var n: Int64): PByte;
var o: TObject;
begin
  if pyvartag(v) = 7 then
  begin
    o := TObject(pyvarobj(v));
    if o is TPyBytes then
    begin
      n := TPyBytes(o).FLen;
      Result := PByte(TPyBytes(o).FData);
      Exit;
    end;
  end;
  n := 0;
  Result := nil;
  if (pyvartag(v) in [5, 6]) then
    raise TypeError.Create('Strings must be encoded before hashing');
  raise TypeError.Create('object supporting the buffer API required');
end;

function StrOfBytes(const v: Variant; const what: AnsiString): AnsiString;
var p: PByte; n: Int64;
begin
  Result := '';
  if not Given(v) then Exit;
  if (pyvartag(v) in [5, 6]) or (pyvartag(v) <> 7) then
    raise TypeError.Create('a bytes-like object is required, not ''' + pytype_name_v(v) + '''');
  p := BytesOf(v, n);
  SetLength(Result, n);
  if n > 0 then Move(p^, Result[1], n);
end;

function BytesFromStr(const s: AnsiString): TPyBytes;
begin
  Result := TPyBytes.Create(Length(s));
  if Length(s) > 0 then Move(s[1], PByte(Result.FData)^, Length(s));
end;

function Fresh(const nm: AnsiString; alg, size, blk: Integer): HASH;
var i: Integer;
begin
  Result := HASH.Create;
  Result.name := nm;
  Result.FAlg := alg;
  Result.digest_size := size;
  Result.block_size := blk;
  Result.FFill := 0;
  Result.FTotal := 0;
  for i := 0 to 7 do Result.S32[i] := 0;
  for i := 0 to 24 do Result.S64[i] := 0;
  case alg of
    A_MD5, A_SHA1:
      begin
        Result.S32[0] := $67452301; Result.S32[1] := $EFCDAB89;
        Result.S32[2] := $98BADCFE; Result.S32[3] := $10325476;
        Result.S32[4] := $C3D2E1F0;
      end;
    A_SHA256:
      for i := 0 to 7 do
        if size = 28 then Result.S32[i] := INIT224[i] else Result.S32[i] := INIT256[i];
    A_SHA512:
      for i := 0 to 7 do
        if size = 48 then Result.S64[i] := INIT384[i] else Result.S64[i] := INIT512[i];
  end;
end;

function ByName(const nm: AnsiString): HASH;
var s: AnsiString; i: Integer;
begin
  s := LowerCase(nm);
  { OpenSSL's spellings }
  for i := 1 to Length(s) do if s[i] = '-' then s[i] := '_';
  if (s = 'sha_1') then s := 'sha1'
  else if (Pos('sha_', s) = 1) or (Pos('sha2_', s) = 1) then s := 'sha' + System.Copy(s, Pos('_', s) + 1, 9);
  if s = 'shake128' then s := 'shake_128' else if s = 'shake256' then s := 'shake_256';
  if s = 'md5' then Result := Fresh(s, A_MD5, 16, 64)
  else if s = 'sha1' then Result := Fresh(s, A_SHA1, 20, 64)
  else if s = 'sha224' then Result := Fresh(s, A_SHA256, 28, 64)
  else if s = 'sha256' then Result := Fresh(s, A_SHA256, 32, 64)
  else if s = 'sha384' then Result := Fresh(s, A_SHA512, 48, 128)
  else if s = 'sha512' then Result := Fresh(s, A_SHA512, 64, 128)
  else if s = 'sha3_224' then Result := Fresh(s, A_SHA3, 28, 144)
  else if s = 'sha3_256' then Result := Fresh(s, A_SHA3, 32, 136)
  else if s = 'sha3_384' then Result := Fresh(s, A_SHA3, 48, 104)
  else if s = 'sha3_512' then Result := Fresh(s, A_SHA3, 64, 72)
  else if s = 'shake_128' then Result := Fresh(s, A_SHAKE, 0, 168)
  else if s = 'shake_256' then Result := Fresh(s, A_SHAKE, 0, 136)
  else Result := nil;
end;

function Begun(const nm: AnsiString; const data: Variant): HASH;
begin
  Result := ByName(nm);
  if Given(data) then Result.update(data);
end;

procedure HASH.update(const data: Variant);
var p: PByte; n: Int64;
begin
  p := BytesOf(data, n);
  Feed(p, n);
end;

function HASH.copy: HASH;
var i: Integer;
begin
  Result := Fresh(name, FAlg, digest_size, block_size);
  for i := 0 to 7 do Result.S32[i] := S32[i];
  for i := 0 to 24 do Result.S64[i] := S64[i];
  for i := 0 to FFill - 1 do Result.FBuf[i] := FBuf[i];
  Result.FFill := FFill;
  Result.FTotal := FTotal;
end;

function HASH.Raw(const length: Variant): AnsiString;
var h: HASH; n: Int64;
begin
  n := digest_size;
  if FAlg = A_SHAKE then
  begin
    if pyvartag(length) = 0 then
      raise TypeError.Create('digest() missing required argument ''length'' (pos 1)');
    n := pyvar_to_int(length);
    if n < 0 then raise ValueError.Create('value must be positive');
  end;
  SetLength(Result, n);
  h := copy;
  if n > 0 then h.Finish(PByte(@Result[1]), n);
  PXXObjRelease(Pointer(h));
end;

function HASH.digest(const length: Variant): TPyBytes;
begin
  Result := BytesFromStr(Raw(length));
end;

function HASH.hexdigest(const length: Variant): AnsiString;
const
  DIGITS: AnsiString = '0123456789abcdef';
var r: AnsiString; i: Integer;
begin
  r := Raw(length);
  SetLength(Result, System.Length(r) * 2);
  for i := 1 to System.Length(r) do
  begin
    Result[i * 2 - 1] := DIGITS[(Ord(r[i]) shr 4) + 1];
    Result[i * 2] := DIGITS[(Ord(r[i]) and $0F) + 1];
  end;
end;

function HASH.__repr__: AnsiString;
begin
  Result := '<' + name + ' _hashlib.HASH object @ 0x' + LowerCase(IntToHex(Int64(NativeInt(Self)), 12)) + '>';
end;

function md5(const data: Variant; usedforsecurity: Boolean): HASH;
begin Result := Begun('md5', data); end;
function sha1(const data: Variant; usedforsecurity: Boolean): HASH;
begin Result := Begun('sha1', data); end;
function sha224(const data: Variant; usedforsecurity: Boolean): HASH;
begin Result := Begun('sha224', data); end;
function sha256(const data: Variant; usedforsecurity: Boolean): HASH;
begin Result := Begun('sha256', data); end;
function sha384(const data: Variant; usedforsecurity: Boolean): HASH;
begin Result := Begun('sha384', data); end;
function sha512(const data: Variant; usedforsecurity: Boolean): HASH;
begin Result := Begun('sha512', data); end;
function sha3_224(const data: Variant; usedforsecurity: Boolean): HASH;
begin Result := Begun('sha3_224', data); end;
function sha3_256(const data: Variant; usedforsecurity: Boolean): HASH;
begin Result := Begun('sha3_256', data); end;
function sha3_384(const data: Variant; usedforsecurity: Boolean): HASH;
begin Result := Begun('sha3_384', data); end;
function sha3_512(const data: Variant; usedforsecurity: Boolean): HASH;
begin Result := Begun('sha3_512', data); end;
function shake_128(const data: Variant; usedforsecurity: Boolean): HASH;
begin Result := Begun('shake_128', data); end;
function shake_256(const data: Variant; usedforsecurity: Boolean): HASH;
begin Result := Begun('shake_256', data); end;

function Blake(big: Boolean; const data: Variant; size: Integer; const key, salt, person: Variant): HASH;
var par: array[0..63] of Byte; k, t: AnsiString; i, most, part: Integer; nm: AnsiString;
    kb: array[0..127] of Byte;
begin
  if big then begin most := 64; nm := 'blake2b'; end else begin most := 32; nm := 'blake2s'; end;
  if (size < 1) or (size > most) then
    raise ValueError.Create('digest_size for ' + UpperCase(System.Copy(nm, 1, 1)) + System.Copy(nm, 2, 9)
                            + ' must be between 1 and ' + IntToStr(most) + ' bytes, here it is ' + IntToStr(size));
  k := StrOfBytes(key, 'key');
  if Length(k) > most then
    raise ValueError.Create('maximum key length is ' + IntToStr(most) + ' bytes');
  part := most div 4;                  { of salt and of person }
  for i := 0 to 63 do par[i] := 0;
  par[0] := size;
  par[1] := Length(k);
  par[2] := 1;
  par[3] := 1;
  t := StrOfBytes(salt, 'salt');
  if Length(t) > part then raise ValueError.Create('maximum salt length is ' + IntToStr(part) + ' bytes');
  for i := 1 to Length(t) do par[most div 2 + i - 1] := Ord(t[i]);
  t := StrOfBytes(person, 'person');
  if Length(t) > part then raise ValueError.Create('maximum person length is ' + IntToStr(part) + ' bytes');
  for i := 1 to Length(t) do par[most div 2 + part + i - 1] := Ord(t[i]);
  if big then
  begin
    Result := Fresh(nm, A_BLAKE2B, size, 128);
    for i := 0 to 7 do Result.S64[i] := INIT512[i] xor Le64(@par[i * 8]);
  end
  else
  begin
    Result := Fresh(nm, A_BLAKE2S, size, 64);
    for i := 0 to 7 do Result.S32[i] := INIT256[i] xor Le32(@par[i * 4]);
  end;
  if Length(k) > 0 then
  begin
    for i := 0 to 127 do kb[i] := 0;
    for i := 1 to Length(k) do kb[i - 1] := Ord(k[i]);
    Result.Feed(@kb[0], Result.block_size);
  end;
  if Given(data) then Result.update(data);
end;

function blake2b(const data: Variant; digest_size: Integer; const key, salt, person: Variant;
                 usedforsecurity: Boolean): HASH;
begin
  Result := Blake(True, data, digest_size, key, salt, person);
end;

function blake2s(const data: Variant; digest_size: Integer; const key, salt, person: Variant;
                 usedforsecurity: Boolean): HASH;
begin
  Result := Blake(False, data, digest_size, key, salt, person);
end;

function &new(const name: AnsiString; const data: Variant; usedforsecurity: Boolean): HASH;
var none: Variant;
begin
  if LowerCase(name) = 'blake2b' then begin Result := Blake(True, data, 64, pynone, pynone, pynone); Exit; end;
  if LowerCase(name) = 'blake2s' then begin Result := Blake(False, data, 32, pynone, pynone, pynone); Exit; end;
  Result := ByName(name);
  if Result = nil then raise ValueError.Create('unsupported hash type ' + name);
  if Given(data) then Result.update(data);
end;

function HashRaw(const name, msg: AnsiString): AnsiString;
var h: HASH; p: PByte;
begin
  h := ByName(name);
  if h = nil then raise ValueError.Create('unsupported hash type ' + name);
  if Length(msg) > 0 then begin p := PByte(@msg[1]); h.Feed(p, Length(msg)); end;
  SetLength(Result, h.digest_size);
  h.Finish(PByte(@Result[1]), h.digest_size);
  PXXObjRelease(Pointer(h));
end;

function Sha1Raw(const msg: AnsiString): AnsiString;
begin
  Result := HashRaw('sha1', msg);
end;

{ HMAC's two hashes with the key already in, to be copied for every message }
procedure HmacBegin(const alg, key: AnsiString; var inner, outer: HASH);
var k: AnsiString; b: array[0..199] of Byte; i, blk: Integer;
begin
  inner := ByName(alg);
  if (inner = nil) or (inner.FAlg = A_SHAKE) then raise ValueError.Create('unsupported hash type ' + alg);
  outer := ByName(alg);
  blk := inner.block_size;
  k := key;
  if Length(k) > blk then k := HashRaw(alg, k);
  for i := 0 to blk - 1 do b[i] := $36;
  for i := 1 to Length(k) do b[i - 1] := Ord(k[i]) xor $36;
  inner.Feed(@b[0], blk);
  for i := 0 to blk - 1 do b[i] := b[i] xor $36 xor $5C;
  outer.Feed(@b[0], blk);
end;

function Pbkdf2(const alg, pass, salt: AnsiString; rounds: Int64; want: Integer): AnsiString;
var inner, outer, h: HASH; u, acc: array[0..63] of Byte; num: array[0..3] of Byte;
    n, i, j, got: Integer; k: Int64;
begin
  HmacBegin(alg, pass, inner, outer);
  n := inner.digest_size;
  SetLength(Result, want);
  got := 0;
  i := 1;
  while got < want do
  begin
    h := inner.copy;
    if Length(salt) > 0 then h.Feed(PByte(@salt[1]), Length(salt));
    num[0] := (i shr 24) and $FF; num[1] := (i shr 16) and $FF; num[2] := (i shr 8) and $FF; num[3] := i and $FF;
    h.Feed(@num[0], 4);
    h.Finish(@u[0], n);
    PXXObjRelease(Pointer(h));
    h := outer.copy;
    h.Feed(@u[0], n);
    h.Finish(@u[0], n);
    PXXObjRelease(Pointer(h));
    for j := 0 to n - 1 do acc[j] := u[j];
    for k := 2 to rounds do
    begin
      h := inner.copy;
      h.Feed(@u[0], n);
      h.Finish(@u[0], n);
      PXXObjRelease(Pointer(h));
      h := outer.copy;
      h.Feed(@u[0], n);
      h.Finish(@u[0], n);
      PXXObjRelease(Pointer(h));
      for j := 0 to n - 1 do acc[j] := acc[j] xor u[j];
    end;
    for j := 0 to n - 1 do
      if got < want then
      begin
        Result[got + 1] := Chr(acc[j]);
        Inc(got);
      end;
    Inc(i);
  end;
  PXXObjRelease(Pointer(inner));
  PXXObjRelease(Pointer(outer));
end;

function pbkdf2_hmac(const hash_name: AnsiString; const password, salt: Variant; iterations: Int64;
                     const dklen: Variant): TPyBytes;
var n: Int64; h: HASH;
begin
  h := ByName(hash_name);
  if h = nil then raise ValueError.Create('unsupported hash type ' + hash_name);
  n := h.digest_size;
  PXXObjRelease(Pointer(h));
  if iterations < 1 then raise ValueError.Create('iteration value must be greater than 0.');
  if Given(dklen) then n := pyvar_to_int(dklen);
  if n < 1 then raise ValueError.Create('key length must be greater than 0.');
  Result := BytesFromStr(Pbkdf2(hash_name, StrOfBytes(password, 'password'), StrOfBytes(salt, 'salt'),
                                iterations, n));
end;

type
  PLw = ^LongWord;

procedure Salsa8(b: PLw);
{ b := b + the Salsa20/8 core of b }
const
  { the four words of each quarter round: columns, then rows }
  Q: array[0..31] of Integer = (0, 4, 8, 12, 5, 9, 13, 1, 10, 14, 2, 6, 15, 3, 7, 11,
                                0, 1, 2, 3, 5, 6, 7, 4, 10, 11, 8, 9, 15, 12, 13, 14);
var x: array[0..15] of LongWord; i, r, ia, ib, ic, id: Integer; t: LongWord;
begin
  for i := 0 to 15 do x[i] := b[i];
  for r := 1 to 4 do
    for i := 0 to 7 do
    begin
      ia := Q[i * 4]; ib := Q[i * 4 + 1]; ic := Q[i * 4 + 2]; id := Q[i * 4 + 3];
      t := x[ia] + x[id]; t := (t shl 7) or (t shr 25); x[ib] := x[ib] xor t;
      t := x[ib] + x[ia]; t := (t shl 9) or (t shr 23); x[ic] := x[ic] xor t;
      t := x[ic] + x[ib]; t := (t shl 13) or (t shr 19); x[id] := x[id] xor t;
      t := x[id] + x[ic]; t := (t shl 18) or (t shr 14); x[ia] := x[ia] xor t;
    end;
  for i := 0 to 15 do b[i] := b[i] + x[i];
end;

procedure BlockMix(b, y: PLw; r: Integer);
var x: array[0..15] of LongWord; i, j, at: Integer;
begin
  for j := 0 to 15 do x[j] := b[(2 * r - 1) * 16 + j];
  for i := 0 to 2 * r - 1 do
  begin
    for j := 0 to 15 do x[j] := x[j] xor b[i * 16 + j];
    Salsa8(@x[0]);
    if (i and 1) = 0 then at := (i shr 1) * 16 else at := (r + (i shr 1)) * 16;
    for j := 0 to 15 do y[at + j] := x[j];
  end;
  Move(y^, b^, Int64(r) * 128);
end;

function scrypt(const password: Variant; const salt: Variant; n, r, p, maxmem: Int64;
                dklen: Integer): TPyBytes;
var pw, b: AnsiString; v, x, y, vj: PLw; words, i, k, j: Int64; m: Integer; bp: PByte;
begin
  if (n < 2) or ((n and (n - 1)) <> 0) then raise ValueError.Create('n must be a power of 2.');
  if (r < 1) or (p < 1) then raise ValueError.Create('Invalid parameter combination for n, r, p, maxmem.');
  if maxmem = 0 then maxmem := 32 * 1024 * 1024;
  if 128 * r * (n + p + 2) > maxmem then
    raise ValueError.Create('Invalid parameter combination for n, r, p, maxmem.');
  if dklen < 1 then raise ValueError.Create('dklen must be greater than 0 and smaller than 2147483647');
  pw := StrOfBytes(password, 'password');
  b := Pbkdf2('sha256', pw, StrOfBytes(salt, 'salt'), 1, p * 128 * r);
  words := 32 * r;
  v := PLw(GetMem(n * words * 4));
  x := PLw(GetMem(words * 4));
  y := PLw(GetMem(words * 4));
  for m := 0 to p - 1 do
  begin
    bp := PByte(@b[m * 128 * r + 1]);
    for i := 0 to words - 1 do x[i] := Le32(At(bp, i * 4));
    for i := 0 to n - 1 do
    begin
      Move(x^, PByte(NativeInt(v) + i * words * 4)^, words * 4);
      BlockMix(x, y, r);
    end;
    for i := 0 to n - 1 do
    begin
      j := Int64(x[(2 * r - 1) * 16]) and (n - 1);
      vj := PLw(NativeInt(v) + j * words * 4);
      for k := 0 to words - 1 do x[k] := x[k] xor vj[k];
      BlockMix(x, y, r);
    end;
    for i := 0 to words - 1 do
    begin
      b[m * 128 * r + i * 4 + 1] := Chr(x[i] and $FF);
      b[m * 128 * r + i * 4 + 2] := Chr((x[i] shr 8) and $FF);
      b[m * 128 * r + i * 4 + 3] := Chr((x[i] shr 16) and $FF);
      b[m * 128 * r + i * 4 + 4] := Chr((x[i] shr 24) and $FF);
    end;
  end;
  FreeMem(v); FreeMem(x); FreeMem(y);
  Result := BytesFromStr(Pbkdf2('sha256', pw, b, 1, dklen));
end;

function file_digest(const fileobj, digest: Variant): HASH;
var chunk: Variant; n: Int64; p: PByte;
begin
  if not (pyvartag(digest) in [5, 6]) then
    raise TypeError.Create('Nil Python: file_digest takes the name of the hash');
  Result := &new(pystr_of(digest));
  while True do
  begin
    chunk := pydyn_meth1(fileobj, 'read', 65536);
    p := BytesOf(chunk, n);
    if n = 0 then Break;
    Result.Feed(p, n);
  end;
end;

function Names: Variant;
var l: TPyList; i, st: Integer; s: AnsiString;
begin
  l := TPyList.Create;
  s := ALGOS + ' ';
  st := 1;
  for i := 1 to Length(s) do
    if s[i] = ' ' then
    begin
      l.append(System.Copy(s, st, i - st));
      st := i + 1;
    end;
  Result := pyset_of(l);
  PXXObjRelease(Pointer(l));
end;

initialization
  algorithms_guaranteed := Names;
  algorithms_available := algorithms_guaranteed;
end.
