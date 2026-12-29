{ SPDX-License-Identifier: Zlib }
unit base64;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ Standard RFC 4648 Base64 (alphabet A-Za-z0-9+/, '=' padding).

  Encode/decode over raw bytes (TByteArray) plus AnsiString convenience wrappers.
  Decode is lenient about ASCII whitespace (skipped) and rejects other invalid
  characters. Used by the net lib for HTTP Basic auth, data URIs, etc. }

interface

{ pylib for the Python spellings below: `base64.b64encode(b)` takes BYTES, and
  reading a TPyBytes needs the NilPy runtime. Ruled in by
  decide-pcl-may-use-pylib — a shim's job is to accept what the application
  already writes. Pascal callers of Base64Encode never touch it.
  pymarshal carries the bytes<->TByteArray pair that used to be open-coded here. }
uses {$ifndef PXX_NILPY}sysutils, classes, {$endif}hashing, pylib, pymarshal;   { TByteArray }

{$ifndef PXX_NILPY}
type
  TBase64DecodingMode = (bdmStrict, bdmMIME);
  EBase64DecodingException = class(Exception);

  { writes what it is given as base64 to its source; the rest and the padding
    follow when it is freed or flushed }
  TBase64EncodingStream = class(TOwnerStream)
  private
    FTotal: Int64;
    FRest: AnsiString;
  public
    destructor Destroy; override;
    function Flush: Boolean;
    function Write(const Buffer; Count: LongInt): LongInt; override;
    function Seek(const Offset: Int64; Origin: TSeekOrigin): Int64; override;
  end;

  { reads base64 from its source, whole, at the first use }
  TBase64DecodingStream = class(TOwnerStream)
  private
    FMode: TBase64DecodingMode;
    FLoaded: Boolean;
    FText: AnsiString;
    FPos: Int64;
    procedure Load;
    function GetAtEnd: Boolean;
    procedure SetMode(m: TBase64DecodingMode);
  public
    constructor Create(ASource: TStream);
    constructor Create(ASource: TStream; AMode: TBase64DecodingMode);
    procedure Reset;
    function Read(var Buffer; Count: LongInt): LongInt; override;
    function Seek(const Offset: Int64; Origin: TSeekOrigin): Int64; override;
    property EOF: Boolean read GetAtEnd;
    property Mode: TBase64DecodingMode read FMode write SetMode;
  end;
{$endif}

function Base64Encode(const data: TByteArray): AnsiString;
function Base64EncodeStr(const s: AnsiString): AnsiString;
function Base64Decode(const s: AnsiString; var data: TByteArray): Boolean;
function Base64DecodeStr(const s: AnsiString): AnsiString;
{ fpc's names. Decoding skips what is not in the alphabet; strict raises on it. }
function EncodeStringBase64(const s: AnsiString): AnsiString;
function DecodeStringBase64(const s: AnsiString; strict: Boolean = False): AnsiString;

{ Python's `base64` module surface, so `import base64` resolves to this unit and
  `base64.b64encode(data)` is the call an application writes.

  BOTH RETURN `bytes`, AS CPython DOES. They returned AnsiString until
  2026-09-14, with a comment here arguing that the value "is invariably handed
  straight to something that wants text". That was true of the two callers in
  this tree and false of Python as it is written: `b64encode(raw).decode()` and
  `b"Basic " + b64encode(cred)` are the idiomatic spellings and both failed,
  the first with no `decode` on a str and the second on str + bytes.

  NO EXISTING CALLER CHANGES BEHAVIOUR — measured before the flip, not assumed:
  a grep of every .py/.npy/.pas/.inc in the tree found no consumer of either
  name outside this unit, so the "produce the list first" the ticket asked for
  is an empty list.

  WHY NO TEST CAUGHT IT, because it is the cheapest instance of the
  assertion-class rule in CLAUDE.md: the bytes were already identical and only
  the `repr` differed, so every value comparison, every round trip through this
  module and every print agreed with CPython. The instrument that sees it is a
  diff of the two runtimes' repr.

  The Pascal surface above is untouched: Base64Encode/Base64EncodeStr keep
  returning AnsiString, which is what a Pascal caller wants.
  bug-b-base64-b64encode-returns-a-string-where-cpython-returns-bytes }
{ altchars = 0: not given, as None }
function b64encode(const s: Variant; const altchars: Variant = 0): TPyBytes;
function b64decode(const s: Variant; const altchars: Variant = 0; validate: Boolean = False): TPyBytes;
function standard_b64encode(const s: Variant): TPyBytes;
function standard_b64decode(const s: Variant): TPyBytes;
function urlsafe_b64encode(const s: Variant): TPyBytes;
function urlsafe_b64decode(const s: Variant): TPyBytes;
function encodebytes(const s: Variant): TPyBytes;
function decodebytes(const s: Variant): TPyBytes;
function b16encode(const s: Variant): TPyBytes;
function b16decode(const s: Variant; casefold: Boolean = False): TPyBytes;
function b32encode(const s: Variant): TPyBytes;
function b32decode(const s: Variant; casefold: Boolean = False): TPyBytes;
function b32hexencode(const s: Variant): TPyBytes;
function b32hexdecode(const s: Variant; casefold: Boolean = False): TPyBytes;
function b85encode(const b: Variant; pad: Boolean = False): TPyBytes;
function a85encode(const b: Variant; foldspaces: Boolean = False; wrapcol: Integer = 0; pad: Boolean = False; adobe: Boolean = False): TPyBytes;
function a85decode(const b: Variant; foldspaces: Boolean = False; adobe: Boolean = False; const ignorechars: Variant = 0): TPyBytes;
function z85encode(const s: Variant): TPyBytes;
function z85decode(const s: Variant): TPyBytes;
{ whole files, open for bytes }
{$ifdef PXX_NILPY}   { a file object is called through pyeval, which a Pascal program has not }
procedure encode(const input, output: Variant);
procedure decode(const input, output: Variant);
{$endif}
function b85decode(const b: Variant): TPyBytes;

type
  { CPython's `binascii.Error`, declared HERE because b64decode raises it and
    mimic_binascii already uses this unit; binascii re-exports it as `Error`.
    A ValueError, as in CPython, so `except ValueError` catches it too. }
  Error = class(ValueError) end;       { the name Python shows }
  BinasciiError = Error;

implementation

{$ifndef PXX_NILPY}
destructor TBase64EncodingStream.Destroy;
begin
  Flush;
  inherited Destroy;
end;

function TBase64EncodingStream.Flush: Boolean;
var t: AnsiString;
begin
  Result := FRest <> '';
  if not Result then Exit;
  t := Base64EncodeStr(FRest);
  FRest := '';
  Source.WriteBuffer(t[1], Length(t));
end;

function TBase64EncodingStream.Write(const Buffer; Count: LongInt): LongInt;
var s, t: AnsiString; n, have: Integer;
begin
  Result := Count;
  if Count <= 0 then Exit;
  FTotal := FTotal + Count;
  have := Length(FRest);
  s := FRest;
  SetLength(s, have + Count);
  Move(Buffer, s[have + 1], Count);
  n := Length(s) - Length(s) mod 3;
  if n > 0 then
  begin
    t := Base64EncodeStr(Copy(s, 1, n));
    Source.WriteBuffer(t[1], Length(t));
  end;
  FRest := Copy(s, n + 1, 2);
end;

function TBase64EncodingStream.Seek(const Offset: Int64; Origin: TSeekOrigin): Int64;
begin
  if not (((Origin = soCurrent) or (Origin = soEnd)) and (Offset = 0)) and
     not ((Origin = soBeginning) and (Offset = (FTotal + 2) div 3 * 4)) then
    raise EStreamError.Create('Invalid stream operation');
  Result := (FTotal + 2) div 3 * 4;   { of the text, as fpc }
end;

constructor TBase64DecodingStream.Create(ASource: TStream);
begin
  Create(ASource, bdmMIME);
end;

constructor TBase64DecodingStream.Create(ASource: TStream; AMode: TBase64DecodingMode);
begin
  inherited Create(ASource);
  FMode := AMode;
end;

procedure TBase64DecodingStream.Reset;
begin
  FLoaded := False;
  FText := '';
  FPos := 0;
end;

procedure TBase64DecodingStream.SetMode(m: TBase64DecodingMode);
begin
  if FMode = m then Exit;
  FMode := m;
  Reset;
end;

procedure TBase64DecodingStream.Load;
var s: AnsiString; at, n: Int64; i: Integer;
begin
  if FLoaded then Exit;
  FLoaded := True;
  at := Source.Position;
  n := Source.Size - at;
  SetLength(s, n);
  if n > 0 then Source.ReadBuffer(s[1], n);
  if FMode = bdmStrict then
  begin
    if n mod 4 <> 0 then
      raise EBase64DecodingException.Create('Input stream was truncated at non-4 byte boundary');
    for i := 1 to n do
      if not (s[i] in ['A'..'Z', 'a'..'z', '0'..'9', '+', '/']) and
         not ((s[i] = '=') and (i > n - 2)) then
        raise EBase64DecodingException.Create('Non-valid Base64 Encoding character in input');
  end;
  FText := DecodeStringBase64(s);
end;

function TBase64DecodingStream.GetAtEnd: Boolean;
begin
  Load;
  Result := FPos >= Length(FText);
end;

function TBase64DecodingStream.Read(var Buffer; Count: LongInt): LongInt;
begin
  Load;
  Result := Length(FText) - FPos;
  if Result > Count then Result := Count;
  if Result <= 0 then begin Result := 0; Exit; end;
  Move(FText[FPos + 1], Buffer, Result);
  FPos := FPos + Result;
end;

function TBase64DecodingStream.Seek(const Offset: Int64; Origin: TSeekOrigin): Int64;
begin
  Load;
  case Origin of
    soBeginning: Result := Offset;
    soCurrent: Result := FPos + Offset;
  else Result := Length(FText) + Offset;
  end;
  if (Result < 0) or (Result > Length(FText)) then
    raise EStreamError.Create('Invalid stream operation');
  FPos := Result;
end;
{$endif}

{ a bytes argument, which a str is not }
function NeedBytes(const v: Variant; const who: AnsiString = ''): AnsiString;
begin
  if (pyvartag(v) in [5, 6]) then
    raise TypeError.Create(who + 'a bytes-like object is required, not ''str''');
  Result := PyToText(v);
end;

procedure Swap2(var t: AnsiString; a, b, x, y: Char);
var i: Integer;
begin
  for i := 1 to Length(t) do
    if t[i] = a then t[i] := x
    else if t[i] = b then t[i] := y;
end;

{ altchars: None, or the two characters for + and / }
function AltOf(const v: Variant): AnsiString;
begin
  if (pyvartag(v) = 0) or (pyvartag(v) in [1, 2]) and (pyvar_to_int(v) = 0) then Result := '+/'
  else
  begin
    Result := PyToText(v);
    if Length(Result) <> 2 then raise ValueError.Create('invalid altchars: ' + pyrepr_of(v));
  end;
end;

function b64encode(const s: Variant; const altchars: Variant): TPyBytes;
var t, alt: AnsiString;
begin
  alt := AltOf(altchars);
  t := Base64Encode(PyToBytes(s));
  if alt <> '+/' then Swap2(t, '+', '/', alt[1], alt[2]);
  Result := StrToPy(t);
end;

function b64decode(const s: Variant; const altchars: Variant; validate: Boolean): TPyBytes;
var t, alt: AnsiString; i, n: Integer;
begin
  alt := AltOf(altchars);
  t := PyToText(s);
  if alt <> '+/' then Swap2(t, alt[1], alt[2], '+', '/');
  if validate then
  begin
    n := Length(t);
    while (n > 0) and (t[n] = '=') and (Length(t) - n < 2) do Dec(n);
    for i := 1 to n do
      if not (t[i] in ['A'..'Z', 'a'..'z', '0'..'9', '+', '/']) then
        raise BinasciiError.Create('Only base64 data is allowed');
  end;
  Result := StrToPy(PyB64DecodeText(t));
end;

function standard_b64encode(const s: Variant): TPyBytes;
begin Result := b64encode(s); end;
function standard_b64decode(const s: Variant): TPyBytes;
begin Result := b64decode(s); end;

function urlsafe_b64encode(const s: Variant): TPyBytes;
var t: AnsiString;
begin
  t := Base64Encode(PyToBytes(s));
  Swap2(t, '+', '/', '-', '_');
  Result := StrToPy(t);
end;

function urlsafe_b64decode(const s: Variant): TPyBytes;
var t: AnsiString;
begin
  t := PyToText(s);
  Swap2(t, '-', '_', '+', '/');
  Result := StrToPy(PyB64DecodeText(t));
end;

function encodebytes(const s: Variant): TPyBytes;
var t, r: AnsiString; i: Integer;
begin
  t := Base64Encode(PyToBytes(s));
  r := '';
  i := 1;
  while i <= Length(t) do
  begin
    r := r + Copy(t, i, 76) + #10;
    i := i + 76;
  end;
  Result := StrToPy(r);
end;

function decodebytes(const s: Variant): TPyBytes;
begin Result := StrToPy(PyB64DecodeText(NeedBytes(s))); end;

function b16encode(const s: Variant): TPyBytes;
const D = '0123456789ABCDEF';
var t, r: AnsiString; i: Integer;
begin
  t := NeedBytes(s);
  r := '';
  for i := 1 to Length(t) do r := r + D[(Ord(t[i]) shr 4) + 1] + D[(Ord(t[i]) and 15) + 1];
  Result := StrToPy(r);
end;

function b16decode(const s: Variant; casefold: Boolean): TPyBytes;
var t, r: AnsiString; i, v, hi: Integer;
begin
  t := PyToText(s);
  r := '';
  hi := 0;
  for i := 1 to Length(t) do
  begin
    v := Ord(t[i]);
    if (v >= 48) and (v <= 57) then v := v - 48
    else if (v >= 65) and (v <= 70) then v := v - 55
    else if casefold and (v >= 97) and (v <= 102) then v := v - 87
    else raise BinasciiError.Create('Non-base16 digit found');
    if Odd(i) then hi := v else r := r + Chr(hi * 16 + v);
  end;
  if Odd(Length(t)) then raise BinasciiError.Create('Odd-length string');
  Result := StrToPy(r);
end;

const
  B32 = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ234567';
  B32HEX = '0123456789ABCDEFGHIJKLMNOPQRSTUV';
  B85 = '0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz!#$%&()*+-;<=>?@^_`{|}~';

  Z85 = '0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ.-:+=^!/*?&<>()[]{}@%$#';

function Dec85(const src, who: AnsiString): TPyBytes; forward;

function Enc32(const v: Variant; const abc: AnsiString): TPyBytes;
var t, r: AnsiString; i, bits, held: Integer;
begin
  t := NeedBytes(v, 'memoryview: ');
  r := '';
  bits := 0;
  held := 0;
  for i := 1 to Length(t) do
  begin
    held := ((held shl 8) or Ord(t[i])) and $FFFF;
    bits := bits + 8;
    while bits >= 5 do
    begin
      bits := bits - 5;
      r := r + abc[((held shr bits) and 31) + 1];
    end;
  end;
  if bits > 0 then r := r + abc[((held shl (5 - bits)) and 31) + 1];
  while Length(r) mod 8 <> 0 do r := r + '=';
  Result := StrToPy(r);
end;

function Dec32(const v: Variant; const abc: AnsiString; casefold: Boolean): TPyBytes;
var t, r: AnsiString; i, n, k, bits, held, pad: Integer; c: Char;
begin
  t := PyToText(v);
  n := Length(t);
  if n mod 8 <> 0 then raise BinasciiError.Create('Incorrect padding');
  while (n > 0) and (t[n] = '=') do Dec(n);
  pad := Length(t) - n;
  r := '';
  bits := 0;
  held := 0;
  for i := 1 to n do
  begin
    c := t[i];
    if casefold and (c >= 'a') and (c <= 'z') then c := Chr(Ord(c) - 32);
    k := Pos(c, abc);
    if k = 0 then raise BinasciiError.Create('Non-base32 digit found');
    held := ((held shl 5) or (k - 1)) and $FFFF;
    bits := bits + 5;
    if bits >= 8 then
    begin
      bits := bits - 8;
      r := r + Chr((held shr bits) and 255);
    end;
  end;
  if not (pad in [0, 1, 3, 4, 6]) then raise BinasciiError.Create('Incorrect padding');
  Result := StrToPy(r);
end;

function b32encode(const s: Variant): TPyBytes;
begin Result := Enc32(s, B32); end;
function b32decode(const s: Variant; casefold: Boolean): TPyBytes;
begin Result := Dec32(s, B32, casefold); end;
function b32hexencode(const s: Variant): TPyBytes;
begin Result := Enc32(s, B32HEX); end;
function b32hexdecode(const s: Variant; casefold: Boolean): TPyBytes;
begin Result := Dec32(s, B32HEX, casefold); end;

function b85encode(const b: Variant; pad: Boolean): TPyBytes;
var t, r, five: AnsiString; i, j, miss: Integer; w: Int64;
begin
  t := NeedBytes(b, 'memoryview: ');
  miss := (4 - Length(t) mod 4) mod 4;
  for i := 1 to miss do t := t + #0;
  r := '';
  i := 1;
  while i <= Length(t) do
  begin
    w := (Int64(Ord(t[i])) shl 24) or (Ord(t[i + 1]) shl 16) or (Ord(t[i + 2]) shl 8) or Ord(t[i + 3]);
    five := '';
    for j := 1 to 5 do
    begin
      five := B85[Integer(w mod 85) + 1] + five;
      w := w div 85;
    end;
    r := r + five;
    i := i + 4;
  end;
  if (miss > 0) and not pad then SetLength(r, Length(r) - miss);
  Result := StrToPy(r);
end;

function a85encode(const b: Variant; foldspaces: Boolean; wrapcol: Integer; pad, adobe: Boolean): TPyBytes;
var t, r, five, s: AnsiString; i, j, miss: Integer; w: Int64;
begin
  t := NeedBytes(b, 'memoryview: ');
  miss := (4 - Length(t) mod 4) mod 4;
  for i := 1 to miss do t := t + #0;
  r := '';
  if adobe then r := '<~';
  i := 1;
  while i <= Length(t) do
  begin
    w := (Int64(Ord(t[i])) shl 24) or (Ord(t[i + 1]) shl 16) or (Ord(t[i + 2]) shl 8) or Ord(t[i + 3]);
    i := i + 4;
    if (w = 0) and ((miss = 0) or pad or (i <= Length(t))) then five := 'z'
    else if foldspaces and (w = $20202020) then five := 'y'
    else
    begin
      five := '';
      for j := 1 to 5 do
      begin
        five := Chr(33 + Integer(w mod 85)) + five;
        w := w div 85;
      end;
      if (miss > 0) and not pad and (i > Length(t)) then SetLength(five, 5 - miss);
    end;
    r := r + five;
  end;
  if wrapcol > 0 then
  begin
    if adobe and (wrapcol < 2) then wrapcol := 2;
    s := '';
    i := 1;
    while i <= Length(r) do
    begin
      if s <> '' then s := s + #10;
      s := s + Copy(r, i, wrapcol);
      i := i + wrapcol;
    end;
    { the end mark stays in one piece }
    if adobe and (Length(r) mod wrapcol + 2 > wrapcol) then s := s + #10
    else if adobe and (Length(r) mod wrapcol = 0) then s := s + #10;
    r := s;
  end;
  if adobe then r := r + '~>';
  Result := StrToPy(r);
end;

function a85decode(const b: Variant; foldspaces, adobe: Boolean; const ignorechars: Variant): TPyBytes;
var t, r, skip: AnsiString; i, n, k: Integer; w: Int64;

  procedure Take(d: Integer);
  begin
    w := w * 85 + d;
    Inc(n);
    if n < 5 then Exit;
    if w > $FFFFFFFF then raise ValueError.Create('Ascii85 overflow');
    r := r + Chr((w shr 24) and 255) + Chr((w shr 16) and 255) + Chr((w shr 8) and 255) + Chr(w and 255);
    w := 0;
    n := 0;
  end;

begin
  t := PyToText(b);
  if pyvartag(b) in [5, 6] then
    for i := 1 to Length(t) do
      if Ord(t[i]) > 127 then raise ValueError.Create('string argument should contain only ASCII characters');
  if (pyvartag(ignorechars) = 0) or pyvar_is_inttag(ignorechars) then skip := ' '#9#10#13#11
  else skip := PyToText(ignorechars);
  if adobe then
  begin
    if Copy(t, Length(t) - 1, 2) <> '~>' then
      raise ValueError.Create('Ascii85 encoded byte sequences must end with b''~>''');
    SetLength(t, Length(t) - 2);
    if Copy(t, 1, 2) = '<~' then t := Copy(t, 3, Length(t));
  end;
  r := '';
  w := 0;
  n := 0;
  for i := 1 to Length(t) do
    if (t[i] >= '!') and (t[i] <= 'u') then Take(Ord(t[i]) - 33)
    else if (t[i] = 'z') or (foldspaces and (t[i] = 'y')) then
    begin
      if n > 0 then raise ValueError.Create(t[i] + ' inside Ascii85 5-tuple');
      if t[i] = 'z' then r := r + #0#0#0#0 else r := r + '    ';
    end
    else if Pos(t[i], skip) = 0 then raise ValueError.Create('Non-Ascii85 digit found: ' + t[i]);
  k := 0;
  if n > 0 then
  begin
    k := 5 - n;
    for i := 1 to k do Take(84);
  end;
  SetLength(r, Length(r) - k);
  Result := StrToPy(r);
end;

{ z85 is base85 with another alphabet, and strict about nothing else }
function Swap85(const t, a, b: AnsiString; const what: AnsiString): AnsiString;
var i, k: Integer;
begin
  Result := t;
  for i := 1 to Length(t) do
  begin
    k := Pos(t[i], a);
    if k = 0 then raise ValueError.Create(what + pystr_of(Int64(i - 1)));
    Result[i] := b[k];
  end;
end;

function z85encode(const s: Variant): TPyBytes;
var v: Variant;
begin
  v := b85encode(s);
  Result := StrToPy(Swap85(PyToText(v), B85, Z85, ''));
end;

function z85decode(const s: Variant): TPyBytes;
begin
  Result := Dec85(Swap85(PyToText(s), Z85, B85, 'bad z85 character at position '), 'z85');
end;

{$ifdef PXX_NILPY}
procedure encode(const input, output: Variant);
var chunk, line, more, enc: Variant; t: AnsiString;
begin
  while True do
  begin
    chunk := pydyn_meth1(input, 'read', 57);
    t := PyToText(chunk);
    if t = '' then Exit;
    while Length(t) < 57 do
    begin
      more := pydyn_meth1(input, 'read', 57 - Length(t));
      if PyToText(more) = '' then Break;
      t := t + PyToText(more);
    end;
    enc := StrToPy(t);
    line := encodebytes(enc);
    pydyn_meth1(output, 'write', line);
  end;
end;

procedure decode(const input, output: Variant);
var line, raw: Variant;
begin
  while True do
  begin
    line := pydyn_meth1(input, 'readline', -1);
    if PyToText(line) = '' then Exit;
    raw := decodebytes(line);
    pydyn_meth1(output, 'write', raw);
  end;
end;
{$endif}

function b85decode(const b: Variant): TPyBytes;
begin
  Result := Dec85(PyToText(b), 'base85');
end;

function Dec85(const src, who: AnsiString): TPyBytes;
var t, r: AnsiString; i, j, k, miss: Integer; w: Int64;
begin
  t := src;
  miss := (5 - Length(t) mod 5) mod 5;
  for i := 1 to miss do t := t + '~';
  r := '';
  i := 1;
  while i <= Length(t) do
  begin
    w := 0;
    for j := 0 to 4 do
    begin
      k := Pos(t[i + j], B85);
      if k = 0 then raise ValueError.Create('bad ' + who + ' character at position ' + pystr_of(Int64(i + j - 1)));
      w := w * 85 + (k - 1);
    end;
    if w > $FFFFFFFF then
      raise ValueError.Create(who + ' overflow in hunk starting at byte ' + pystr_of(Int64(i - 1)));
    r := r + Chr((w shr 24) and 255) + Chr((w shr 16) and 255) + Chr((w shr 8) and 255) + Chr(w and 255);
    i := i + 5;
  end;
  SetLength(r, Length(r) - miss);
  Result := StrToPy(r);
end;

const
  ALPHABET = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/';

function Base64Encode(const data: TByteArray): AnsiString;
var i, n, b0, b1, b2: Integer; enc: AnsiString;
begin
  enc := '';
  n := Length(data);
  i := 0;
  while i + 3 <= n do
  begin
    b0 := data[i]; b1 := data[i + 1]; b2 := data[i + 2];
    enc := enc + ALPHABET[(b0 shr 2) + 1]
               + ALPHABET[(((b0 and 3) shl 4) or (b1 shr 4)) + 1]
               + ALPHABET[(((b1 and 15) shl 2) or (b2 shr 6)) + 1]
               + ALPHABET[(b2 and 63) + 1];
    i := i + 3;
  end;
  if n - i = 1 then
  begin
    b0 := data[i];
    enc := enc + ALPHABET[(b0 shr 2) + 1]
               + ALPHABET[((b0 and 3) shl 4) + 1] + '==';
  end
  else if n - i = 2 then
  begin
    b0 := data[i]; b1 := data[i + 1];
    enc := enc + ALPHABET[(b0 shr 2) + 1]
               + ALPHABET[(((b0 and 3) shl 4) or (b1 shr 4)) + 1]
               + ALPHABET[((b1 and 15) shl 2) + 1] + '=';
  end;
  Result := enc;
end;

function Base64EncodeStr(const s: AnsiString): AnsiString;
var data: TByteArray; i: Integer;
begin
  SetLength(data, Length(s));
  for i := 1 to Length(s) do data[i - 1] := Byte(s[i]);
  Result := Base64Encode(data);
end;

{ Map a base64 char to its 0..63 value, -1 if invalid, -2 if skippable space. }
function B64Val(c: AnsiChar): Integer;
begin
  if (c >= 'A') and (c <= 'Z') then Result := Ord(c) - Ord('A')
  else if (c >= 'a') and (c <= 'z') then Result := Ord(c) - Ord('a') + 26
  else if (c >= '0') and (c <= '9') then Result := Ord(c) - Ord('0') + 52
  else if c = '+' then Result := 62
  else if c = '/' then Result := 63
  else if (c = ' ') or (c = #9) or (c = #10) or (c = #13) then Result := -2
  else Result := -1;
end;

{ Python's b64decode (validate=False), which is CPython 3.14's a2b_base64 in
  its non-strict mode. It is NOT Base64Decode above: that one is strict (an
  invalid character empties the result), which is what the net lib wants, and
  CPython instead DISCARDS every character outside the alphabet and decodes the
  rest. `b64decode(b"YW*Jj")` answered b'' here against CPython's b'abc'.
  The '=' rules, measured against CPython 3.14 rather than read off a spec:
  - '=' counts as padding only at the third or fourth character of a quantum,
    and padding is complete when those fill the quantum; it never stops the
    scan, and any extra '=' is ignored;
  - a data character after complete padding reopens the quantum, so
    `YQ==YWJj` is "Incorrect padding", not b'aabc';
  - a quantum left open ends in binascii.Error: one character over a multiple
    of four has its own message, anything else is "Incorrect padding". }
function PyB64DecodeText(const s: AnsiString): AnsiString;
var i, v, qp, pads, left, outLen: Integer; complete: Boolean; n: AnsiString;
begin
  Result := '';
  SetLength(Result, (Length(s) div 4 + 1) * 3);   { upper bound }
  outLen := 0; qp := 0; pads := 0; left := 0; complete := False;
  for i := 1 to Length(s) do
  begin
    if s[i] = '=' then
    begin
      if qp >= 2 then
      begin
        pads := pads + 1;
        if qp + pads >= 4 then complete := True;
      end;
      Continue;
    end;
    v := B64Val(s[i]);
    if v < 0 then Continue;          { outside the alphabet: discarded }
    pads := 0;
    complete := False;
    case qp of
      0: begin left := v; qp := 1; end;
      1: begin
           outLen := outLen + 1;
           Result[outLen] := AnsiChar(((left shl 2) or (v shr 4)) and $FF);
           left := v and $0F; qp := 2;
         end;
      2: begin
           outLen := outLen + 1;
           Result[outLen] := AnsiChar(((left shl 4) or (v shr 2)) and $FF);
           left := v and $03; qp := 3;
         end;
    else
      outLen := outLen + 1;
      Result[outLen] := AnsiChar(((left shl 6) or v) and $FF);
      left := 0; qp := 0;
    end;
  end;
  if (qp <> 0) and not complete then
  begin
    if qp = 1 then
    begin
      Str(outLen div 3 * 4 + 1, n);
      raise BinasciiError.Create('Invalid base64-encoded string: number of data characters (' +
        n + ') cannot be 1 more than a multiple of 4');
    end;
    raise BinasciiError.Create('Incorrect padding');
  end;
  SetLength(Result, outLen);
end;

function Base64Decode(const s: AnsiString; var data: TByteArray): Boolean;
var i, v, bits, acc, outLen: Integer; pad: Integer;
begin
  Result := False;
  SetLength(data, (Length(s) div 4 + 1) * 3);   { upper bound }
  outLen := 0; bits := 0; acc := 0; pad := 0;
  for i := 1 to Length(s) do
  begin
    if s[i] = '=' then
      Inc(pad)
    else
    begin
      v := B64Val(s[i]);
      if v = -1 then begin SetLength(data, 0); Exit; end;   { invalid char }
      if v >= 0 then                                        { v = -2 → skip space }
      begin
        if pad > 0 then begin SetLength(data, 0); Exit; end; { data after padding }
        acc := (acc shl 6) or v;
        bits := bits + 6;
        if bits >= 8 then
        begin
          bits := bits - 8;
          data[outLen] := Byte((acc shr bits) and $FF);
          Inc(outLen);
        end;
      end;
    end;
  end;
  if (pad > 2) then begin SetLength(data, 0); Exit; end;
  SetLength(data, outLen);
  Result := True;
end;

function Base64DecodeStr(const s: AnsiString): AnsiString;
var data: TByteArray; i: Integer;
begin
  Result := '';
  if not Base64Decode(s, data) then Exit;
  SetLength(Result, Length(data));
  for i := 0 to Length(data) - 1 do Result[i + 1] := AnsiChar(data[i]);
end;

function EncodeStringBase64(const s: AnsiString): AnsiString;
begin
  Result := Base64EncodeStr(s);
end;

function DecodeStringBase64(const s: AnsiString; strict: Boolean = False): AnsiString;
var i, v, bits, n: Integer; acc: LongWord; c: Char;
begin
  Result := '';
  SetLength(Result, Length(s));
  acc := 0; bits := 0; n := 0;
  for i := 1 to Length(s) do
  begin
    c := s[i];
    case c of
      'A'..'Z': v := Ord(c) - 65;
      'a'..'z': v := Ord(c) - 71;
      '0'..'9': v := Ord(c) + 4;
      '+': v := 62;
      '/': v := 63;
      '=': Break;
    else
      if strict then raise BinasciiError.Create('Non-valid Base64 Encoding character in input');
      Continue;
    end;
    acc := ((acc shl 6) or LongWord(v)) and $FFFFFF;
    bits := bits + 6;
    if bits >= 8 then
    begin
      bits := bits - 8;
      n := n + 1;
      Result[n] := Chr((acc shr bits) and 255);
    end;
  end;
  SetLength(Result, n);
end;

end.
