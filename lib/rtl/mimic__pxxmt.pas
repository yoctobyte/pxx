{ SPDX-License-Identifier: 0BSD }
unit mimic__pxxmt;
{$MODE PXX}
{ The generator under lib/rtl/mimic_random.py: MT19937 of Matsumoto and
  Nishimura (1998, with the 2002 initialisation), which CPython's random uses
  too, so a seed gives the same numbers here. }

interface

uses pylib, platform;

type
  MTState = class
  public
    mt: array[0..623] of LongWord;
    at: Integer;
{$ifdef PXX_THREADSAFE}
    lock: LongInt;
{$endif}
    function next32: LongWord;
    { seeds with the 32-bit words of a key }
    procedure seed_words(key: TPyList);
    { ...of a text, by its SHA-512 as CPython does }
    procedure seed_bytes(b: TPyBytes);
    procedure seed_system;
    function random: Double;
    { k bits, at most 62 }
    function bits(k: Integer): Int64;
    { 0 <= r < n, by drawing again what is too large }
    function below(n: Int64): Int64;
    function save: TPyList;
    procedure load(words: TPyList);
  end;

function new_state: MTState;
{ n bytes of the system's own randomness }
function system_bytes(n: Int64): TPyBytes;

implementation

uses sha512;

procedure Refill(s: MTState);
var i: Integer; y: LongWord;
begin
  for i := 0 to 623 do
  begin
    y := (s.mt[i] and $80000000) or (s.mt[(i + 1) mod 624] and $7FFFFFFF);
    s.mt[i] := s.mt[(i + 397) mod 624] xor (y shr 1);
    if (y and 1) <> 0 then s.mt[i] := s.mt[i] xor $9908B0DF;
  end;
  s.at := 0;
end;

procedure Enter(s: MTState);
begin
{$ifdef PXX_THREADSAFE}
  while __pxxatomic_xchg(@s.lock, 1) <> 0 do ;
{$endif}
end;

procedure Leave(s: MTState);
{$ifdef PXX_THREADSAFE}
var was: LongInt;
begin
  was := __pxxatomic_xchg(@s.lock, 0);
  if was = 0 then ;
end;
{$else}
begin
end;
{$endif}

function Draw(s: MTState): LongWord;
var y: LongWord;
begin
  if s.at >= 624 then Refill(s);
  y := s.mt[s.at];
  Inc(s.at);
  y := y xor (y shr 11);
  y := y xor ((y shl 7) and $9D2C5680);
  y := y xor ((y shl 15) and $EFC60000);
  Result := y xor (y shr 18);
end;

function MTState.next32: LongWord;
begin
  Enter(Self);
  Result := Draw(Self);
  Leave(Self);
end;

procedure InitOne(s: MTState; v: LongWord);
var i: Integer; p: LongWord;
begin
  s.mt[0] := v;
  for i := 1 to 623 do
  begin
    p := s.mt[i - 1];
    p := p xor (p shr 30);
    s.mt[i] := LongWord((Int64(p) * 1812433253 + i) and $FFFFFFFF);
  end;
  s.at := 624;
end;

procedure MTState.seed_words(key: TPyList);
var i, j, k, n: Integer; p, w: LongWord;
begin
  Enter(Self);
  InitOne(Self, 19650218);
  n := key.count;
  i := 1;
  j := 0;
  k := 624;
  if n > k then k := n;
  while k > 0 do
  begin
    p := mt[i - 1];
    p := p xor (p shr 30);
    w := LongWord(pyvar_to_int(key.at(j)) and $FFFFFFFF);
    mt[i] := (mt[i] xor LongWord((Int64(p) * 1664525) and $FFFFFFFF)) + w + LongWord(j);
    Inc(i);
    Inc(j);
    if i >= 624 then begin mt[0] := mt[623]; i := 1; end;
    if j >= n then j := 0;
    Dec(k);
  end;
  for k := 1 to 623 do
  begin
    p := mt[i - 1];
    p := p xor (p shr 30);
    mt[i] := (mt[i] xor LongWord((Int64(p) * 1566083941) and $FFFFFFFF)) - LongWord(i);
    Inc(i);
    if i >= 624 then begin mt[0] := mt[623]; i := 1; end;
  end;
  mt[0] := $80000000;
  at := 624;
  Leave(Self);
end;

procedure MTState.seed_bytes(b: TPyBytes);
{ the number is the text and its digest, most significant byte first }
var s: AnsiString; l: TPyList; i, sh: Integer; w: Int64;
begin
  SetLength(s, b.FLen);
  for i := 1 to b.FLen do s[i] := Chr(PByte(NativeInt(b.FData) + i - 1)^);
  s := s + Sha512(s);
  i := 1;
  while (i < Length(s)) and (s[i] = #0) do Inc(i);
  s := Copy(s, i, Length(s) - i + 1);
  l := TPyList.Create;
  w := 0;
  sh := 0;
  for i := Length(s) downto 1 do
  begin
    w := w or (Int64(Ord(s[i])) shl sh);
    Inc(sh, 8);
    if (sh = 32) or (i = 1) then
    begin
      l.append(w);
      w := 0;
      sh := 0;
    end;
  end;
  seed_words(l);
  PXXObjRelease(Pointer(l));
end;

function system_bytes(n: Int64): TPyBytes;
begin
  Result := TPyBytes.Create(n);
  if (n > 0) and (PalRandomBytes(Result.FData, n) <> 0) then
    raise NotImplementedError.Create('no source of randomness on this platform');
end;

procedure MTState.seed_system;
var b: array[0..7] of Int64; l: TPyList; i: Integer; sec, ns: Int64;
begin
  l := TPyList.Create;
  if PalRandomBytes(@b[0], 64) <> 0 then
  begin
    { a platform without a source of randomness: the clock }
    PalClockGetTime(0, sec, ns);
    for i := 0 to 7 do b[i] := sec * 1000003 + ns * (i + 1);
  end;
  for i := 0 to 7 do
  begin
    l.append(b[i] and $FFFFFFFF);
    l.append((b[i] shr 32) and $FFFFFFFF);
  end;
  seed_words(l);
  PXXObjRelease(Pointer(l));
end;

function MTState.random: Double;
var a, b: Int64;
begin
  Enter(Self);
  a := Draw(Self) shr 5;
  b := Draw(Self) shr 6;
  Leave(Self);
  Result := (a * 67108864.0 + b) * (1.0 / 9007199254740992.0);
end;

function DrawBits(s: MTState; k: Integer): Int64;
var lo: Int64;
begin
  if k <= 32 then
    Result := Int64(Draw(s) shr (32 - k))
  else
  begin
    lo := Int64(Draw(s));
    Result := (Int64(Draw(s) shr (64 - k)) shl 32) or lo;
  end;
end;

function MTState.bits(k: Integer): Int64;
begin
  if k <= 0 then begin Result := 0; Exit; end;
  Enter(Self);
  Result := DrawBits(Self, k);
  Leave(Self);
end;

function MTState.below(n: Int64): Int64;
var k: Integer; t: Int64;
begin
  k := 0;
  t := n;
  while t > 0 do begin Inc(k); t := t shr 1; end;
  if k = 0 then begin Result := 0; Exit; end;
  Enter(Self);
  repeat
    Result := DrawBits(Self, k);
  until Result < n;
  Leave(Self);
end;

function MTState.save: TPyList;
var i: Integer;
begin
  Result := TPyList.Create;
  for i := 0 to 623 do Result.append(Int64(mt[i]));
  Result.append(Int64(at));
end;

procedure MTState.load(words: TPyList);
var i: Integer; p: Int64;
begin
  if words.count <> 625 then raise ValueError.Create('state vector is the wrong size');
  p := pyvar_to_int(words.at(624));
  if (p < 0) or (p > 624) then raise ValueError.Create('invalid state');
  Enter(Self);
  for i := 0 to 623 do mt[i] := LongWord(pyvar_to_int(words.at(i)) and $FFFFFFFF);
  at := p;
  Leave(Self);
end;

function new_state: MTState;
begin
  Result := MTState.Create;
  Result.at := 624;
end;

end.
