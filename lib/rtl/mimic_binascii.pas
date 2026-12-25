{ SPDX-License-Identifier: Zlib }
unit mimic_binascii;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ Python's `binascii`.

  `import binascii` RESOLVES here through the NilPy import resolver's `mimic_`
  fallback; `--no-shims` turns it into an error. MicroPython's libraries ask for
  it too, with a str separator: `hexlify(mac, ':')`. }

interface

uses hashing, zlib, pymarshal, base64, pylib;   { TByteArray }

type
  { base64's class, not a second one: a2b_base64 is b64decode, which raises
    it, and `except binascii.Error` has to catch what b64decode raises. }
  Error = BinasciiError;
  Incomplete = class(Exception) end;

{ sep 0: none given }
function hexlify(const data: Variant; const sep: Variant = 0; bytes_per_sep: Integer = 1): TPyBytes;
function b2a_hex(const data: Variant; const sep: Variant = 0; bytes_per_sep: Integer = 1): TPyBytes;
function unhexlify(const data: Variant): TPyBytes;
function a2b_hex(const data: Variant): TPyBytes;
function a2b_base64(const data: Variant; strict_mode: Boolean = False): TPyBytes;
function b2a_base64(const data: Variant; newline: Boolean = True): TPyBytes;
function a2b_uu(const data: Variant): TPyBytes;
function b2a_uu(const data: Variant; backtick: Boolean = False): TPyBytes;
function a2b_qp(const data: Variant; header: Boolean = False): TPyBytes;
function b2a_qp(const data: Variant; quotetabs: Boolean = False; istext: Boolean = True;
                header: Boolean = False): TPyBytes;
function crc32(const data: Variant; const crc: Variant = 0): Int64;
function crc_hqx(const data: Variant; crc: Int64): Int64;

implementation

const
  HexDigits: AnsiString = '0123456789abcdef';
  HexUpper: AnsiString = '0123456789ABCDEF';

{ what the b2a functions take: bytes, never a str }
function BytesOnly(const data: Variant): AnsiString;
begin
  if (pyvartag(data) = 5) or (pyvartag(data) = 6) then
    raise TypeError.Create('a bytes-like object is required, not ''str''');
  BytesOnly := PyToText(data);
end;

{ what the a2b functions take: bytes, or a str of ASCII }
function AsciiText(const data: Variant): AnsiString;
var s: AnsiString; i: Integer;
begin
  s := PyToText(data);
  if (pyvartag(data) = 5) or (pyvartag(data) = 6) then
    for i := 1 to Length(s) do
      if Ord(s[i]) > 127 then
        raise ValueError.Create('string argument should contain only ASCII characters');
  AsciiText := s;
end;

function hexlify(const data: Variant; const sep: Variant = 0; bytes_per_sep: Integer = 1): TPyBytes;
var raw, s, sp: AnsiString; i, n, per: Integer; brk: Boolean; cp: Int64;
begin
  raw := BytesOnly(data);
  sp := '';
  if (pyvartag(sep) = 5) or (pyvartag(sep) = 6) then
  begin
    sp := pystr_of(sep);
    if pystr_len(sp) <> 1 then raise ValueError.Create('sep must be length 1.');
    cp := pyord_s(sp);
    if cp > 255 then raise ValueError.Create('sep must be ASCII.');
    sp := AnsiChar(cp);
  end
  else if pyvartag(sep) = 7 then
  begin
    sp := PyToText(sep);
    if Length(sp) <> 1 then raise ValueError.Create('sep must be length 1.');
  end;
  n := Length(raw);
  per := bytes_per_sep;
  s := '';
  for i := 0 to n - 1 do
  begin
    { groups count from the right, from the left when negative }
    if per > 0 then brk := (n - i) mod per = 0
    else if per < 0 then brk := i mod (-per) = 0
    else brk := False;
    if brk and (i > 0) and (sp <> '') then s := s + sp;
    s := s + HexDigits[(Ord(raw[i + 1]) shr 4) + 1] + HexDigits[(Ord(raw[i + 1]) and 15) + 1];
  end;
  hexlify := StrToPy(s);
end;

function b2a_hex(const data: Variant; const sep: Variant = 0; bytes_per_sep: Integer = 1): TPyBytes;
begin
  b2a_hex := hexlify(data, sep, bytes_per_sep);
end;

function HexValue(c: AnsiChar): Integer;
begin
  case c of
    '0'..'9': HexValue := Ord(c) - Ord('0');
    'a'..'f': HexValue := Ord(c) - Ord('a') + 10;
    'A'..'F': HexValue := Ord(c) - Ord('A') + 10;
  else
    HexValue := -1;
  end;
end;

function unhexlify(const data: Variant): TPyBytes;
var s, outs: AnsiString; i, hi, lo: Integer;
begin
  s := AsciiText(data);
  if Odd(Length(s)) then
    raise Error.Create('Odd-length string');
  outs := '';
  i := 1;
  while i < Length(s) do
  begin
    hi := HexValue(s[i]);
    lo := HexValue(s[i + 1]);
    if (hi < 0) or (lo < 0) then
      raise Error.Create('Non-hexadecimal digit found');
    outs := outs + AnsiChar(hi * 16 + lo);
    i := i + 2;
  end;
  unhexlify := StrToPy(outs);
end;

function a2b_hex(const data: Variant): TPyBytes;
begin
  a2b_hex := unhexlify(data);
end;

function IsB64(c: AnsiChar): Boolean;
begin
  IsB64 := c in ['A'..'Z', 'a'..'z', '0'..'9', '+', '/'];
end;

function a2b_base64(const data: Variant; strict_mode: Boolean = False): TPyBytes;
var s: AnsiString; i, n, pads: Integer;
begin
  s := AsciiText(data);
  if strict_mode then
  begin
    n := 0;
    pads := 0;
    if (s <> '') and (s[1] = '=') then raise Error.Create('Leading padding not allowed');
    for i := 1 to Length(s) do
      if s[i] = '=' then
      begin
        Inc(pads);
        if (n mod 4 < 2) or ((n mod 4) + pads > 4) then
          raise Error.Create('Excess padding not allowed');
      end
      else if not IsB64(s[i]) then raise Error.Create('Only base64 data is allowed')
      else if pads > 0 then
      begin
        if (n mod 4) + pads = 4 then raise Error.Create('Excess data after padding');
        raise Error.Create('Discontinuous padding not allowed');
      end
      else Inc(n);
  end;
  a2b_base64 := b64decode(data);
end;

function b2a_base64(const data: Variant; newline: Boolean = True): TPyBytes;
var s: AnsiString;
begin
  BytesOnly(data);
  s := Base64Encode(PyToBytes(data));
  if newline then s := s + #10;
  b2a_base64 := StrToPy(s);
end;

function a2b_uu(const data: Variant): TPyBytes;
var s, outs: AnsiString; i, want, acc, bits, v: Integer;
begin
  s := AsciiText(data);
  { an empty line reads as a count of 32 }
  if s = '' then want := 32 else want := (Ord(s[1]) - 32) and 63;
  outs := '';
  acc := 0;
  bits := 0;
  i := 2;
  while Length(outs) < want do
  begin
    { a line that lost its trailing blanks is filled up with zeros }
    v := 0;
    if i <= Length(s) then
    begin
      if not (s[i] in [#10, #13]) then
      begin
        v := Ord(s[i]) - 32;
        if (v < 0) or (v > 64) then raise Error.Create('Illegal char');
        v := v and 63;
        Inc(i);
      end;
    end;
    acc := ((acc shl 6) or v) and $FFFF;
    bits := bits + 6;
    if bits >= 8 then
    begin
      bits := bits - 8;
      outs := outs + AnsiChar((acc shr bits) and 255);
    end;
  end;
  while i <= Length(s) do
  begin
    if not (s[i] in [' ', '`', #10, #13]) then raise Error.Create('Trailing garbage');
    Inc(i);
  end;
  a2b_uu := StrToPy(outs);
end;

function b2a_uu(const data: Variant; backtick: Boolean = False): TPyBytes;
var s, outs: AnsiString; i, w: Integer;

  procedure Put(v: Integer);
  begin
    if (v = 0) and backtick then outs := outs + '`'
    else outs := outs + AnsiChar(v + 32);
  end;

begin
  s := BytesOnly(data);
  if Length(s) > 45 then raise Error.Create('At most 45 bytes at once');
  outs := '';
  Put(Length(s));
  while Length(s) mod 3 <> 0 do s := s + #0;
  i := 1;
  while i < Length(s) do
  begin
    w := (Ord(s[i]) shl 16) or (Ord(s[i + 1]) shl 8) or Ord(s[i + 2]);
    Put(w shr 18);
    Put((w shr 12) and 63);
    Put((w shr 6) and 63);
    Put(w and 63);
    i := i + 3;
  end;
  b2a_uu := StrToPy(outs + #10);
end;

function a2b_qp(const data: Variant; header: Boolean = False): TPyBytes;
var s, outs: AnsiString; i, n: Integer;
begin
  s := AsciiText(data);
  n := Length(s);
  outs := '';
  i := 1;
  while i <= n do
  begin
    if s[i] = '=' then
    begin
      Inc(i);
      if i > n then Break;
      if s[i] in [#10, #13] then
      begin
        { a soft line break }
        while (i <= n) and (s[i] <> #10) do Inc(i);
        Inc(i);
      end
      else if s[i] = '=' then
      begin
        outs := outs + '=';
        Inc(i);
      end
      else if (i < n) and (HexValue(s[i]) >= 0) and (HexValue(s[i + 1]) >= 0) then
      begin
        outs := outs + AnsiChar(HexValue(s[i]) * 16 + HexValue(s[i + 1]));
        i := i + 2;
      end
      else outs := outs + '=';
    end
    else
    begin
      if header and (s[i] = '_') then outs := outs + ' ' else outs := outs + s[i];
      Inc(i);
    end;
  end;
  a2b_qp := StrToPy(outs);
end;

function b2a_qp(const data: Variant; quotetabs: Boolean = False; istext: Boolean = True;
                header: Boolean = False): TPyBytes;
const LineMax = 76;
var s, outs, eol: AnsiString; i, n, width: Integer; c: AnsiChar; atEnd, quote: Boolean;
begin
  s := BytesOnly(data);
  n := Length(s);
  { the first line's ending is every line's }
  eol := #10;
  i := Pos(#10, s);
  if (i > 1) and (s[i - 1] = #13) then eol := #13#10;
  outs := '';
  width := 0;
  i := 1;
  while i <= n do
  begin
    c := s[i];
    if istext and ((c = #10) or ((c = #13) and (i < n) and (s[i + 1] = #10))) then
    begin
      { no blank at the end of a line }
      if (outs <> '') and (outs[Length(outs)] in [' ', #9]) then
      begin
        c := outs[Length(outs)];
        SetLength(outs, Length(outs) - 1);
        outs := outs + '=' + HexUpper[(Ord(c) shr 4) + 1] + HexUpper[(Ord(c) and 15) + 1];
      end;
      outs := outs + eol;
      width := 0;
      if s[i] = #13 then Inc(i);
      Inc(i);
      Continue;
    end;
    atEnd := (i = n) or (s[i + 1] = #10);
    quote := (c > '~') or (c = '=') or (header and (c = '_')) or
             ((c = '.') and (width = 0) and ((i = n) or (s[i + 1] in [#10, #13, #0]))) or
             ((c in [#10, #13]) and not istext) or
             ((c in [' ', #9]) and (i = n)) or
             ((c < ' ') and not (c in [#9, #10, #13])) or
             ((c in [' ', #9]) and quotetabs);
    if quote then
    begin
      if width + 3 >= LineMax then
      begin
        outs := outs + '=' + eol;
        width := 0;
      end;
      outs := outs + '=' + HexUpper[(Ord(c) shr 4) + 1] + HexUpper[(Ord(c) and 15) + 1];
      width := width + 3;
    end
    else
    begin
      if (not atEnd) and (width + 1 >= LineMax) then
      begin
        outs := outs + '=' + eol;
        width := 0;
      end;
      if header and (c = ' ') then outs := outs + '_' else outs := outs + c;
      Inc(width);
    end;
    Inc(i);
  end;
  b2a_qp := StrToPy(outs);
end;

function crc32(const data: Variant; const crc: Variant = 0): Int64;
begin
  BytesOnly(data);
  crc32 := zlib.crc32(data, crc);
end;

{ CRC-CCITT, the polynomial $1021, from the top bit down }
function crc_hqx(const data: Variant; crc: Int64): Int64;
var s: AnsiString; i, k: Integer; v: Int64;
begin
  s := BytesOnly(data);
  v := crc and $FFFF;
  for i := 1 to Length(s) do
  begin
    v := v xor (Ord(s[i]) shl 8);
    for k := 1 to 8 do
      if (v and $8000) <> 0 then v := ((v shl 1) xor $1021) and $FFFF
      else v := (v shl 1) and $FFFF;
  end;
  crc_hqx := v;
end;

end.
