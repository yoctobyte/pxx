{ SPDX-License-Identifier: 0BSD }
unit xz;
{ LZMA data, both ways and a piece at a time: the .xz container with LZMA2, the
  older .lzma files, and either codec bare.

  Written from the .xz file format specification and the published description
  of LZMA. The only filter is LZMA2: a file that went through a branch or delta
  filter first is refused, not misread. }

{$mode objfpc}{$H+}

interface

const
  XZ_AUTO = 0; XZ_XZ = 1; XZ_ALONE = 2; XZ_RAW = 3;
  XZ_CHECK_NONE = 0; XZ_CHECK_CRC32 = 1; XZ_CHECK_CRC64 = 4; XZ_CHECK_SHA256 = 10;

  { what went wrong }
  XZE_NONE = 0; XZE_FORMAT = 1; XZE_DATA = 2; XZE_OPTIONS = 3; XZE_MEMORY = 4;

  { where the probabilities of each decision stand }
  P_MATCH = 0;                  { 12 states * 16 }
  P_REP = 192;
  P_REPG0 = 204;
  P_REPG1 = 216;
  P_REPG2 = 228;
  P_REP0L = 240;                { 12 * 16 }
  P_SLOT = 432;                 { 4 * 64 }
  P_SPEC = 688;                 { 115 }
  P_ALIGN = 804;                { 16 }
  P_LEN = 820;                  { choice, choice2, low 16*8, mid 16*8, high 256 }
  P_RLEN = 1334;
  P_LIT = 1848;

type
  PXzWord = ^Word;
  PXzInt = ^LongInt;
  TXzBytes = array of Byte;

  TXzSha = record
    h: array[0..7] of LongWord;
    buf: array[0..63] of Byte;
    n: Integer;
    total: Int64;
  end;

  { the checksums a block can carry }
  TXzCheck = class
    Kind: Integer;
    C32: LongWord;
    C64: QWord;
    Sha: TXzSha;
    procedure Start(k: Integer);
    procedure Add(p: PByte; n: Integer);
    procedure Done(out sum: array of Byte);
  end;

  TXzDecoder = class
  private
    FFormat: Integer;
    FIn: TXzBytes;
    FInLen, FPos, FLim: Integer;
    FState: Integer;
    { the range coder and the decoder's state }
    FRange, FCode: LongWord;
    FP: array of Word;
    FLc, FLp, FPb: Integer;
    FSt: Integer;
    FRep: array[0..3] of LongWord;
    FWin: PByte;
    FDict, FWinSize, FWinPos: Integer;
    FFilled: Int64;              { bytes since the dictionary was emptied }
    FCopy: Integer;              { what is left of a match }
    FOver: Boolean;              { the coder read past FLim }
    FLogOn: Boolean;
    FLogN: Integer;
    FLogI: array[0..79] of Integer;
    FLogV: array[0..79] of Word;
    FNeedProps, FNeedDict, FStored, FLzma1, FEnding: Boolean;
    FChunk: Int64;               { bytes of data the chunk still gives; -1 unknown }
    FChunkEnd: Integer;          { where in FIn its input ends }
    FStart: Boolean;             { the coder's first five bytes come next }
    FCheck: TXzCheck;
    FBlockIn, FBlockOut, FSayIn, FSayOut: Int64;
    FHead: Integer;              { size of the block's header }
    FBlocks: array of Int64;     { unpadded size and data size of each }
    FNBlocks: Integer;
    FIndexSize: Int64;
    function Bit(i: Integer): Integer;
    function Tree(base, bits: Integer): Integer;
    function Back(base, bits: Integer): LongWord;
    function Direct(bits: Integer): LongWord;
    function Len(base, ps: Integer): Integer;
    procedure Normal;
    procedure Put(b: Byte);
    procedure ResetState;
    procedure Props(b: Integer);
    procedure NewDict(size: LongWord);
    function Symbols(maxOut: Integer): Integer;
    function StreamHead: Boolean;
    function BlockHead: Boolean;
    function BlockTail: Boolean;
    function Index: Boolean;
    function Foot: Boolean;
    function AloneHead: Boolean;
    function Chunk: Boolean;
    procedure Fail(e: Integer);
  public
    Output: TXzBytes;
    OutLen: Integer;
    Eof: Boolean;
    Error: Integer;
    CheckKind: Integer;          { -1: not known yet }
    MemLimit: Int64;             { 0: none }
    { raw: props is lc + 9 * (lp + 5 * pb), below zero for LZMA2 }
    constructor Create(format: Integer; props: Integer; dict: LongWord);
    destructor Destroy; override;
    procedure Feed(p: Pointer; count: Integer);
    { decode until Output holds maxOut bytes (below zero: no bound) or the input
      is used up; True when it can go on without more input }
    function Run(maxOut: Integer): Boolean;
    function RestLen: Integer;
    function RestByte(i: Integer): Byte;
  end;

  TXzEncoder = class
  private
    FFormat, FCheckKind: Integer;
    FLc, FLp, FPb: Integer;
    FDict, FNice, FDepth: Integer;
    FLazy: Boolean;
    FBuf: PByte;
    FCap, FLen, FAt: Integer;    { the window: held, coded }
    FHead2, FHead3, FHead4: array of LongInt;
    FPrev: array of LongInt;
    FHashed: Integer;            { FBuf up to here is in the tables }
    FPc: array of Word;
    FSt: Integer;
    FRep: array[0..3] of LongInt;
    FLow: QWord;
    FRange: LongWord;
    FCache: Byte;
    FCacheN: Int64;
    FC: TXzBytes;                { the chunk being made }
    FCN: Integer;
    FFirst, FNeedState, FNeedProps: Boolean;
    FFrom: Integer;              { where in FBuf the chunk begins }
    FPosn: Int64;                { bytes coded }
    FCapMax: Integer;
    FML, FMD: array[0..300] of LongInt;   { the matches found, longer and further }
    FMN: Integer;
    FFound: Integer;             { the place in FBuf they are for, or -1 }
    FCheck: TXzCheck;
    FBlockIn, FBlockOut: Int64;
    FBegun, FEnded: Boolean;
    procedure Emit(b: Integer);
    procedure Shift;
    procedure Bit(i, v: Integer);
    procedure Tree(base, bits, v: Integer);
    procedure Back(base, bits, v: Integer);
    procedure Direct(v: LongWord; bits: Integer);
    procedure Len(base, n, ps: Integer);
    procedure InitCoder;
    procedure FlushCoder;
    procedure ResetState;
    procedure Insert(upto: Integer);
    procedure Find;
    procedure Literal;
    procedure Match(dist, n: Integer);
    procedure RepMatch(which, n: Integer);
    procedure Step;
    function Common(a, b, most: Integer): Integer;
    procedure Begin_;
    procedure EndChunk;
    procedure Run(all: Boolean);
    procedure Room(n: Integer);
  public
    Output: TXzBytes;
    OutLen: Integer;
    { level 0 to 9; dict, props below zero: those of the level; raw1: bare LZMA1 }
    constructor Create(format, check, level: Integer; extreme, raw1: Boolean; dict, props: Integer);
    destructor Destroy; override;
    procedure Add(p: Pointer; count: Integer);
    procedure Finish;
  private
    FRaw1: Boolean;
  end;

implementation

const
  ONE = 2048;
  K256: array[0..63] of LongWord = (
    $428a2f98,$71374491,$b5c0fbcf,$e9b5dba5,$3956c25b,$59f111f1,$923f82a4,$ab1c5ed5,
    $d807aa98,$12835b01,$243185be,$550c7dc3,$72be5d74,$80deb1fe,$9bdc06a7,$c19bf174,
    $e49b69c1,$efbe4786,$0fc19dc6,$240ca1cc,$2de92c6f,$4a7484aa,$5cb0a9dc,$76f988da,
    $983e5152,$a831c66d,$b00327c8,$bf597fc7,$c6e00bf3,$d5a79147,$06ca6351,$14292967,
    $27b70a85,$2e1b2138,$4d2c6dfc,$53380d13,$650a7354,$766a0abb,$81c2c92e,$92722c85,
    $a2bfe8a1,$a81a664b,$c24b8b70,$c76c51a3,$d192e819,$d6990624,$f40e3585,$106aa070,
    $19a4c116,$1e376c08,$2748774c,$34b0bcb5,$391c0cb3,$4ed8aa4a,$5b9cca4f,$682e6ff3,
    $748f82ee,$78a5636f,$84c87814,$8cc70208,$90befffa,$a4506ceb,$bef9a3f7,$c67178f2);

var
  Tab32: array[0..255] of LongWord;
  Tab64: array[0..255] of QWord;
  TabsReady: Boolean;

procedure MakeTabs;
var i, k: Integer; a: LongWord; b, poly: QWord;
begin
  poly := (QWord($C96C5795) shl 32) or QWord($D7870F42);
  for i := 0 to 255 do
  begin
    a := i; b := i;
    for k := 1 to 8 do
    begin
      if (a and 1) <> 0 then a := (a shr 1) xor $EDB88320 else a := a shr 1;
      if (b and 1) <> 0 then b := (b shr 1) xor poly else b := b shr 1;
    end;
    Tab32[i] := a; Tab64[i] := b;
  end;
  TabsReady := True;
end;

function Crc32Of(p: PByte; n: Integer): LongWord;
var i: Integer; c: LongWord;
begin
  c := $FFFFFFFF;
  for i := 0 to n - 1 do c := Tab32[(c xor p[i]) and 255] xor (c shr 8);
  Result := not c;
end;

{ ---- checksums ---- }

procedure ShaBlock(var s: TXzSha);
var w: array[0..63] of LongWord; i: Integer; a, b, c, d, e, f, g, h, t1, t2: LongWord;
begin
  for i := 0 to 15 do
    w[i] := (LongWord(s.buf[i * 4]) shl 24) or (LongWord(s.buf[i * 4 + 1]) shl 16) or
            (LongWord(s.buf[i * 4 + 2]) shl 8) or s.buf[i * 4 + 3];
  for i := 16 to 63 do
  begin
    t1 := w[i - 15];
    t1 := ((t1 shr 7) or (t1 shl 25)) xor ((t1 shr 18) or (t1 shl 14)) xor (t1 shr 3);
    t2 := w[i - 2];
    t2 := ((t2 shr 17) or (t2 shl 15)) xor ((t2 shr 19) or (t2 shl 13)) xor (t2 shr 10);
    w[i] := w[i - 16] + t1 + w[i - 7] + t2;
  end;
  a := s.h[0]; b := s.h[1]; c := s.h[2]; d := s.h[3];
  e := s.h[4]; f := s.h[5]; g := s.h[6]; h := s.h[7];
  for i := 0 to 63 do
  begin
    t1 := h + (((e shr 6) or (e shl 26)) xor ((e shr 11) or (e shl 21)) xor ((e shr 25) or (e shl 7))) +
          ((e and f) xor ((not e) and g)) + K256[i] + w[i];
    t2 := (((a shr 2) or (a shl 30)) xor ((a shr 13) or (a shl 19)) xor ((a shr 22) or (a shl 10))) +
          ((a and b) xor (a and c) xor (b and c));
    h := g; g := f; f := e; e := d + t1; d := c; c := b; b := a; a := t1 + t2;
  end;
  s.h[0] := s.h[0] + a; s.h[1] := s.h[1] + b; s.h[2] := s.h[2] + c; s.h[3] := s.h[3] + d;
  s.h[4] := s.h[4] + e; s.h[5] := s.h[5] + f; s.h[6] := s.h[6] + g; s.h[7] := s.h[7] + h;
end;

procedure TXzCheck.Start(k: Integer);
begin
  if not TabsReady then MakeTabs;
  Kind := k;
  C32 := $FFFFFFFF;
  C64 := not QWord(0);
  Sha.n := 0; Sha.total := 0;
  Sha.h[0] := $6a09e667; Sha.h[1] := $bb67ae85; Sha.h[2] := $3c6ef372; Sha.h[3] := $a54ff53a;
  Sha.h[4] := $510e527f; Sha.h[5] := $9b05688c; Sha.h[6] := $1f83d9ab; Sha.h[7] := $5be0cd19;
end;

procedure TXzCheck.Add(p: PByte; n: Integer);
var i: Integer; a: LongWord; b: QWord;
begin
  case Kind of
    XZ_CHECK_CRC32:
      begin
        a := C32;
        for i := 0 to n - 1 do a := Tab32[(a xor p[i]) and 255] xor (a shr 8);
        C32 := a;
      end;
    XZ_CHECK_CRC64:
      begin
        b := C64;
        for i := 0 to n - 1 do b := Tab64[(b xor p[i]) and 255] xor (b shr 8);
        C64 := b;
      end;
    XZ_CHECK_SHA256:
      begin
        Sha.total := Sha.total + n;
        for i := 0 to n - 1 do
        begin
          Sha.buf[Sha.n] := p[i];
          Inc(Sha.n);
          if Sha.n = 64 then begin ShaBlock(Sha); Sha.n := 0; end;
        end;
      end;
  end;
end;

function CheckSize(k: Integer): Integer;
begin
  if k = 0 then Result := 0
  else if k <= 3 then Result := 4
  else if k <= 6 then Result := 8
  else if k <= 9 then Result := 16
  else if k <= 12 then Result := 32
  else Result := 64;
end;

procedure TXzCheck.Done(out sum: array of Byte);
var i: Integer; bits: Int64;
begin
  case Kind of
    XZ_CHECK_CRC32: for i := 0 to 3 do sum[i] := ((not C32) shr (8 * i)) and 255;
    XZ_CHECK_CRC64: for i := 0 to 7 do sum[i] := ((not C64) shr (8 * i)) and 255;
    XZ_CHECK_SHA256:
      begin
        bits := Sha.total * 8;
        Sha.buf[Sha.n] := 128;
        Inc(Sha.n);
        if Sha.n > 56 then
        begin
          while Sha.n < 64 do begin Sha.buf[Sha.n] := 0; Inc(Sha.n); end;
          ShaBlock(Sha);
          Sha.n := 0;
        end;
        while Sha.n < 56 do begin Sha.buf[Sha.n] := 0; Inc(Sha.n); end;
        for i := 0 to 7 do Sha.buf[56 + i] := (bits shr (56 - 8 * i)) and 255;
        ShaBlock(Sha);
        for i := 0 to 31 do sum[i] := (Sha.h[i div 4] shr (24 - 8 * (i mod 4))) and 255;
      end;
  end;
end;

{ ---- decoding ---- }

constructor TXzDecoder.Create(format: Integer; props: Integer; dict: LongWord);
begin
  if not TabsReady then MakeTabs;
  FFormat := format;
  FCheck := TXzCheck.Create;
  CheckKind := -1;
  FChunk := 0;
  if format = XZ_RAW then
  begin
    CheckKind := XZ_CHECK_NONE;
    FCheck.Start(XZ_CHECK_NONE);
    FNeedDict := True; FNeedProps := True;
    NewDict(dict);
    if props >= 0 then
    begin
      FLzma1 := True;
      Self.Props(props);
      ResetState;
      FChunk := -1;
      FStart := True;
      FState := 5;
    end
    else FState := 4;
  end;
end;

destructor TXzDecoder.Destroy;
begin
  if FWin <> nil then FreeMem(FWin);
  FCheck.Free;
  inherited Destroy;
end;

procedure TXzDecoder.Fail(e: Integer);
begin
  if Error = 0 then Error := e;
end;

procedure TXzDecoder.Feed(p: Pointer; count: Integer);
var n: Integer;
begin
  if (FPos > 0) and (FPos >= FInLen div 2) then
  begin
    n := FInLen - FPos;
    if n > 0 then Move(FIn[FPos], FIn[0], n);
    FChunkEnd := FChunkEnd - FPos;
    FInLen := n;
    FPos := 0;
  end;
  if FInLen + count > Length(FIn) then SetLength(FIn, FInLen + count + FInLen div 2);
  if count > 0 then Move(PByte(p)^, FIn[FInLen], count);
  FInLen := FInLen + count;
end;

function TXzDecoder.RestLen: Integer;
begin
  Result := FInLen - FPos;
end;

function TXzDecoder.RestByte(i: Integer): Byte;
begin
  Result := FIn[FPos + i];
end;

procedure TXzDecoder.NewDict(size: LongWord);
var n: Int64;
begin
  n := size;
  if n < 4096 then n := 4096;
  if n > $7FFFFF00 then n := $7FFFFF00;
  if (MemLimit > 0) and (n > MemLimit) then begin Fail(XZE_MEMORY); Exit; end;
  FDict := Integer(n);
  if n > FWinSize then
  begin
    if FWin <> nil then FreeMem(FWin);
    GetMem(FWin, n);
    FWinSize := Integer(n);
  end;
  FWinPos := 0;
  FFilled := 0;
end;

procedure TXzDecoder.Props(b: Integer);
begin
  if b >= 225 then begin Fail(XZE_DATA); Exit; end;
  FLc := b mod 9;
  b := b div 9;
  FLp := b mod 5;
  FPb := b div 5;
  if (not FLzma1) and (FLc + FLp > 4) then begin Fail(XZE_DATA); Exit; end;
  SetLength(FP, P_LIT + ($300 shl (FLc + FLp)));
end;

procedure TXzDecoder.ResetState;
var i: Integer;
begin
  for i := 0 to Length(FP) - 1 do FP[i] := 1024;
  FSt := 0;
  for i := 0 to 3 do FRep[i] := 0;
end;

procedure TXzDecoder.Normal;
begin
  if FRange < $1000000 then
  begin
    FRange := FRange shl 8;
    if FPos < FLim then FCode := (FCode shl 8) or FIn[FPos]
    else begin FCode := FCode shl 8; FOver := True; end;
    Inc(FPos);
  end;
end;

function TXzDecoder.Bit(i: Integer): Integer;
var p, b: LongWord;
begin
  if FRange < $1000000 then
  begin
    FRange := FRange shl 8;
    if FPos < FLim then FCode := (FCode shl 8) or FIn[FPos]
    else begin FCode := FCode shl 8; FOver := True; end;
    Inc(FPos);
  end;
  p := FP[i];
  if FLogOn then begin FLogI[FLogN] := i; FLogV[FLogN] := p; Inc(FLogN); end;
  b := (FRange shr 11) * p;
  if FCode < b then
  begin
    FRange := b;
    FP[i] := p + (2048 - p) shr 5;
    Result := 0;
  end
  else
  begin
    FRange := FRange - b;
    FCode := FCode - b;
    FP[i] := p - p shr 5;
    Result := 1;
  end;
end;

function TXzDecoder.Tree(base, bits: Integer): Integer;
var m, i: Integer;
begin
  m := 1;
  for i := 1 to bits do m := m * 2 + Bit(base + m);
  Result := m - 1 shl bits;
end;

function TXzDecoder.Back(base, bits: Integer): LongWord;
var m, i, b: Integer;
begin
  m := 1;
  Result := 0;
  for i := 0 to bits - 1 do
  begin
    b := Bit(base + m);
    m := m * 2 + b;
    Result := Result or (LongWord(b) shl i);
  end;
end;

function TXzDecoder.Direct(bits: Integer): LongWord;
begin
  Result := 0;
  while bits > 0 do
  begin
    Normal;
    FRange := FRange shr 1;
    if FCode >= FRange then begin FCode := FCode - FRange; Result := Result * 2 + 1; end
    else Result := Result * 2;
    Dec(bits);
  end;
end;

function TXzDecoder.Len(base, ps: Integer): Integer;
begin
  if Bit(base) = 0 then Result := 2 + Tree(base + 2 + ps * 8, 3)
  else if Bit(base + 1) = 0 then Result := 10 + Tree(base + 130 + ps * 8, 3)
  else Result := 18 + Tree(base + 258, 8);
end;

procedure TXzDecoder.Put(b: Byte);
begin
  FWin[FWinPos] := b;
  Inc(FWinPos);
  if FWinPos = FDict then FWinPos := 0;
  Inc(FFilled);
  Output[OutLen] := b;
  Inc(OutLen);
end;

{ What the coder holds, up to maxOut bytes in Output. 0: the chunk is done,
  1: Output is full, 2: more input is needed. }
function TXzDecoder.Symbols(maxOut: Integer): Integer;
var ps, m, i, at, sym, n, slot, b, oldSt, oldPos: Integer; d, r0, r1, r2, r3, oldR, oldC: LongWord; mark: Boolean; cap: Integer;

  function Undo: Boolean;
  var k: Integer;
  begin
    { not all of the symbol was there: as if it had not been begun }
    Result := FOver;
    if not FOver then Exit;
    FOver := False;
    for k := FLogN - 1 downto 0 do FP[FLogI[k]] := FLogV[k];
    FRange := oldR; FCode := oldC; FPos := oldPos; FSt := oldSt;
    FRep[0] := r0; FRep[1] := r1; FRep[2] := r2; FRep[3] := r3;
  end;

begin
  if FStart then
  begin
    if FLim - FPos < 5 then begin Result := 2; Exit; end;
    if FIn[FPos] <> 0 then begin Fail(XZE_DATA); Result := 0; Exit; end;
    FRange := $FFFFFFFF;
    FCode := 0;
    for i := 1 to 4 do FCode := (FCode shl 8) or FIn[FPos + i];
    FPos := FPos + 5;
    FStart := False;
  end;
  while True do
  begin
    { the rest of a match }
    if FCopy > 0 then
    begin
      n := FCopy;
      if (maxOut >= 0) and (n > maxOut - OutLen) then n := maxOut - OutLen;
      if OutLen + n > Length(Output) then SetLength(Output, (OutLen + n) * 2 + 4096);
      i := FWinPos - Integer(FRep[0]) - 1;
      if i < 0 then i := i + FDict;
      FCopy := FCopy - n;
      if FChunk > 0 then FChunk := FChunk - n;
      while n > 0 do
      begin
        Put(FWin[i]);
        Inc(i);
        if i = FDict then i := 0;
        Dec(n);
      end;
      if FCopy > 0 then begin Result := 1; Exit; end;
    end;
    if FEnding then
    begin
      if (FRange < $1000000) and (FPos >= FLim) then begin Result := 2; Exit; end;
      Normal;
      if FCode <> 0 then Fail(XZE_DATA);
      Result := 0;
      Exit;
    end;
    mark := False;
    if FChunk = 0 then
    begin
      if not FLzma1 then begin Result := 0; Exit; end;
      { the size was given; an end mark may follow all the same }
      oldR := FRange; oldC := FCode; oldPos := FPos;
      Normal;
      if FOver then
      begin
        FOver := False;
        FRange := oldR; FCode := oldC; FPos := oldPos;
        Result := 2;
        Exit;
      end;
      if FCode = 0 then begin Result := 0; Exit; end;
      mark := True;
    end
    else if (maxOut >= 0) and (OutLen >= maxOut) then begin Result := 1; Exit; end;
    if OutLen >= Length(Output) then SetLength(Output, OutLen * 2 + 4096);

    FLogOn := FLim - FPos < 24;
    if FLogOn then
    begin
      FLogN := 0;
      oldR := FRange; oldC := FCode; oldPos := FPos; oldSt := FSt;
      r0 := FRep[0]; r1 := FRep[1]; r2 := FRep[2]; r3 := FRep[3];
    end;
    ps := Integer(FFilled) and ((1 shl FPb) - 1);
    if Bit(P_MATCH + FSt * 16 + ps) = 0 then
    begin
      if mark then begin Fail(XZE_DATA); Result := 0; Exit; end;
      b := 0;
      if FFilled > 0 then
        if FWinPos > 0 then b := FWin[FWinPos - 1] else b := FWin[FDict - 1];
      at := P_LIT + $300 * (((Integer(FFilled) and ((1 shl FLp) - 1)) shl FLc) + b shr (8 - FLc));
      sym := 1;
      if FSt >= 7 then
      begin
        i := FWinPos - Integer(FRep[0]) - 1;
        if i < 0 then i := i + FDict;
        m := FWin[i];
        while sym < 256 do
        begin
          m := m shl 1;
          b := Bit(at + 256 + (m and 256) + sym);
          sym := sym * 2 + b;
          if ((m shr 8) and 1) <> b then Break;
        end;
      end;
      while sym < 256 do sym := sym * 2 + Bit(at + sym);
      if FLogOn and Undo then begin Result := 2; Exit; end;
      if FSt < 4 then FSt := 0 else if FSt < 10 then FSt := FSt - 3 else FSt := FSt - 6;
      Put(sym and 255);
      if FChunk > 0 then Dec(FChunk);
      Continue;
    end;
    if Bit(P_REP + FSt) = 0 then
    begin
      if FSt < 7 then i := 7 else i := 10;
      n := Len(P_LEN, ps);
      FSt := i;
      i := n - 2;
      if i > 3 then i := 3;
      slot := Tree(P_SLOT + i * 64, 6);
      if slot < 4 then d := slot
      else
      begin
        b := slot shr 1 - 1;
        d := LongWord(2 or (slot and 1)) shl b;
        if slot < 14 then d := d + Back(P_SPEC + Integer(d) - slot, b)
        else
        begin
          d := d + Direct(b - 4) shl 4;
          d := d + Back(P_ALIGN, 4);
        end;
      end;
      if FLogOn and Undo then begin Result := 2; Exit; end;
      if d = $FFFFFFFF then
      begin
        { the end mark }
        if (not FLzma1) or (FChunk > 0) then begin Fail(XZE_DATA); Result := 0; Exit; end;
        FEnding := True;
        Continue;
      end;
      FRep[3] := FRep[2]; FRep[2] := FRep[1]; FRep[1] := FRep[0]; FRep[0] := d;
    end
    else
    begin
      if Bit(P_REPG0 + FSt) = 0 then
      begin
        if Bit(P_REP0L + FSt * 16 + ps) = 0 then
        begin
          if FLogOn and Undo then begin Result := 2; Exit; end;
          if FSt < 7 then FSt := 9 else FSt := 11;
          n := 1;
          sym := 0;
        end
        else sym := 1;
      end
      else
      begin
        if Bit(P_REPG1 + FSt) = 0 then d := FRep[1]
        else
        begin
          if Bit(P_REPG2 + FSt) = 0 then d := FRep[2]
          else begin d := FRep[3]; FRep[3] := FRep[2]; end;
          FRep[2] := FRep[1];
        end;
        FRep[1] := FRep[0];
        FRep[0] := d;
        sym := 1;
      end;
      if sym = 1 then
      begin
        if FSt < 7 then i := 8 else i := 11;
        n := Len(P_RLEN, ps);
        FSt := i;
        if FLogOn and Undo then begin Result := 2; Exit; end;
      end;
    end;
    if mark or (Int64(FRep[0]) >= FFilled) or (FRep[0] >= LongWord(FDict)) or ((FChunk >= 0) and (n > FChunk)) then
    begin
      Fail(XZE_DATA);
      Result := 0;
      Exit;
    end;
    FCopy := n;
  end;
end;

{ ---- the .xz container, taken apart ---- }

{ a number in groups of seven bits, the lowest first; False: cut off or wrong }
function GetNum(const b: TXzBytes; var at: Integer; stop: Integer; out v: Int64; out bad: Boolean): Boolean;
var sh: Integer; c: Byte;
begin
  v := 0;
  sh := 0;
  bad := False;
  Result := False;
  while at < stop do
  begin
    c := b[at];
    Inc(at);
    v := v or (Int64(c and 127) shl sh);
    if c < 128 then
    begin
      if (c = 0) and (sh > 0) then bad := True;
      Result := True;
      Exit;
    end;
    sh := sh + 7;
    if sh > 56 then begin bad := True; Result := True; Exit; end;
  end;
end;

function Le32(const b: TXzBytes; at: Integer): LongWord;
begin
  Result := LongWord(b[at]) or (LongWord(b[at + 1]) shl 8) or (LongWord(b[at + 2]) shl 16) or (LongWord(b[at + 3]) shl 24);
end;

const
  MAGIC: array[0..5] of Byte = ($FD, $37, $7A, $58, $5A, 0);

function TXzDecoder.StreamHead: Boolean;
var i, n: Integer;
begin
  Result := False;
  n := FInLen - FPos;
  for i := 0 to 5 do
    if (i < n) and (FIn[FPos + i] <> MAGIC[i]) then begin Fail(XZE_FORMAT); Exit; end;
  if n < 12 then Exit;
  if Crc32Of(@FIn[FPos + 6], 2) <> Le32(FIn, FPos + 8) then begin Fail(XZE_DATA); Exit; end;
  if (FIn[FPos + 6] <> 0) or (FIn[FPos + 7] > 15) then begin Fail(XZE_OPTIONS); Exit; end;
  CheckKind := FIn[FPos + 7];
  FPos := FPos + 12;
  Result := True;
end;

function TXzDecoder.BlockHead: Boolean;
var n, at, stop, flags, i: Integer; v: Int64; bad: Boolean; dict: LongWord;
begin
  Result := False;
  n := (FIn[FPos] + 1) * 4;
  if FInLen - FPos < n then Exit;
  stop := FPos + n - 4;
  if Crc32Of(@FIn[FPos], n - 4) <> Le32(FIn, stop) then begin Fail(XZE_DATA); Exit; end;
  flags := FIn[FPos + 1];
  at := FPos + 2;
  if (flags and $3C) <> 0 then begin Fail(XZE_OPTIONS); Exit; end;
  FSayIn := -1; FSayOut := -1;
  if (flags and $40) <> 0 then
    if not GetNum(FIn, at, stop, FSayIn, bad) or bad then begin Fail(XZE_DATA); Exit; end;
  if (flags and $80) <> 0 then
    if not GetNum(FIn, at, stop, FSayOut, bad) or bad then begin Fail(XZE_DATA); Exit; end;
  { one filter, LZMA2, with one byte of properties }
  if not GetNum(FIn, at, stop, v, bad) or bad then begin Fail(XZE_DATA); Exit; end;
  if ((flags and 3) <> 0) or (v <> $21) or (at + 2 > stop) or (FIn[at] <> 1) or (FIn[at + 1] > 40) then
  begin
    Fail(XZE_OPTIONS);
    Exit;
  end;
  i := FIn[at + 1];
  if i = 40 then dict := $FFFFFFFF else dict := LongWord(2 or (i and 1)) shl (i div 2 + 11);
  for i := at + 2 to stop - 1 do
    if FIn[i] <> 0 then begin Fail(XZE_OPTIONS); Exit; end;
  FHead := n;
  FPos := FPos + n;
  FBlockIn := 0; FBlockOut := 0;
  FNeedDict := True; FNeedProps := True;
  FCheck.Start(CheckKind);
  NewDict(dict);
  Result := Error = 0;
end;

function TXzDecoder.BlockTail: Boolean;
var pad, n, i: Integer; sum: array[0..63] of Byte;
begin
  Result := False;
  pad := Integer((4 - FBlockIn mod 4) mod 4);
  n := CheckSize(CheckKind);
  if FInLen - FPos < pad + n then Exit;
  for i := 0 to pad - 1 do
    if FIn[FPos + i] <> 0 then begin Fail(XZE_DATA); Exit; end;
  FPos := FPos + pad;
  if CheckKind in [XZ_CHECK_CRC32, XZ_CHECK_CRC64, XZ_CHECK_SHA256] then
  begin
    FCheck.Done(sum);
    for i := 0 to n - 1 do
      if FIn[FPos + i] <> sum[i] then begin Fail(XZE_DATA); Exit; end;
  end;
  FPos := FPos + n;
  if ((FSayIn >= 0) and (FSayIn <> FBlockIn)) or ((FSayOut >= 0) and (FSayOut <> FBlockOut)) then
  begin
    Fail(XZE_DATA);
    Exit;
  end;
  if FNBlocks * 2 + 2 > Length(FBlocks) then SetLength(FBlocks, FNBlocks * 4 + 8);
  FBlocks[FNBlocks * 2] := FHead + FBlockIn + n;
  FBlocks[FNBlocks * 2 + 1] := FBlockOut;
  Inc(FNBlocks);
  Result := True;
end;

function TXzDecoder.Index: Boolean;
var at, i: Integer; v: Int64; bad: Boolean;
begin
  Result := False;
  at := FPos + 1;
  if not GetNum(FIn, at, FInLen, v, bad) then Exit;
  if bad or (v <> FNBlocks) then begin Fail(XZE_DATA); Exit; end;
  for i := 0 to FNBlocks * 2 - 1 do
  begin
    if not GetNum(FIn, at, FInLen, v, bad) then Exit;
    if bad or (v <> FBlocks[i]) then begin Fail(XZE_DATA); Exit; end;
  end;
  while (at - FPos) mod 4 <> 0 do
  begin
    if at >= FInLen then Exit;
    if FIn[at] <> 0 then begin Fail(XZE_DATA); Exit; end;
    Inc(at);
  end;
  if FInLen - at < 4 then Exit;
  if Crc32Of(@FIn[FPos], at - FPos) <> Le32(FIn, at) then begin Fail(XZE_DATA); Exit; end;
  FIndexSize := at + 4 - FPos;
  FPos := at + 4;
  Result := True;
end;

function TXzDecoder.Foot: Boolean;
begin
  Result := False;
  if FInLen - FPos < 12 then Exit;
  if (FIn[FPos + 10] <> 89) or (FIn[FPos + 11] <> 90) or
     (Crc32Of(@FIn[FPos + 4], 6) <> Le32(FIn, FPos)) or
     ((Int64(Le32(FIn, FPos + 4)) + 1) * 4 <> FIndexSize) or
     (FIn[FPos + 8] <> 0) or (FIn[FPos + 9] <> CheckKind) then
  begin
    Fail(XZE_DATA);
    Exit;
  end;
  FPos := FPos + 12;
  Result := True;
end;

function TXzDecoder.AloneHead: Boolean;
var dict, d: LongWord; i: Integer; size: Int64; pr: Integer;
begin
  Result := False;
  if FInLen - FPos < 1 then Exit;
  pr := FIn[FPos];
  if pr >= 225 then begin Fail(XZE_FORMAT); Exit; end;
  if FInLen - FPos < 5 then Exit;
  dict := Le32(FIn, FPos + 1);
  if FFormat = XZ_AUTO then
  begin
    { anything may begin like this: only sizes that a writer would choose }
    d := dict;
    if d <> $FFFFFFFF then
    begin
      if d <> 0 then d := d - 1;
      d := d or (d shr 2); d := d or (d shr 3); d := d or (d shr 4);
      d := d or (d shr 8); d := d or (d shr 16);
      d := d + 1;
    end;
    if d <> dict then begin Fail(XZE_FORMAT); Exit; end;
  end;
  if FInLen - FPos < 13 then Exit;
  size := 0;
  for i := 7 downto 0 do size := (size shl 8) or FIn[FPos + 5 + i];
  if (size < -1) or ((FFormat = XZ_AUTO) and (size >= Int64(1) shl 38)) then begin Fail(XZE_FORMAT); Exit; end;
  FPos := FPos + 13;
  CheckKind := XZ_CHECK_NONE;
  FCheck.Start(XZ_CHECK_NONE);
  FLzma1 := True;
  Props(pr);
  if (size >= 0) and (size < dict) then dict := LongWord(size);
  NewDict(dict);
  ResetState;
  FChunk := size;
  FStart := True;
  Result := Error = 0;
end;

{ What stands before a piece of LZMA2 data }
function TXzDecoder.Chunk: Boolean;
var c, n, size, packed_: Integer;
begin
  Result := False;
  if FInLen <= FPos then Exit;
  c := FIn[FPos];
  if c = 0 then
  begin
    Inc(FPos);
    Inc(FBlockIn);
    if FFormat = XZ_RAW then Eof := True else FState := 7;
    Result := True;
    Exit;
  end;
  if c < 3 then n := 3
  else if c < 128 then begin Fail(XZE_DATA); Exit; end
  else if c >= $C0 then n := 6
  else n := 5;
  if FInLen - FPos < n then Exit;
  if (c = 1) or (c >= $E0) then
  begin
    FNeedDict := False;
    FNeedProps := True;
    FWinPos := 0;
    FFilled := 0;
  end;
  if FNeedDict then begin Fail(XZE_DATA); Exit; end;
  size := FIn[FPos + 1] * 256 + FIn[FPos + 2] + 1;
  if c < 3 then
  begin
    FPos := FPos + 3;
    FBlockIn := FBlockIn + 3 + size;
    FChunk := size;
    FState := 6;
    Result := True;
    Exit;
  end;
  size := size + (c and 31) shl 16;
  packed_ := FIn[FPos + 3] * 256 + FIn[FPos + 4] + 1;
  if c >= $C0 then
  begin
    Props(FIn[FPos + 5]);
    if Error <> 0 then Exit;
    FNeedProps := False;
  end;
  if FNeedProps then begin Fail(XZE_DATA); Exit; end;
  if c >= $A0 then ResetState;
  FPos := FPos + n;
  FBlockIn := FBlockIn + n + packed_;
  FChunk := size;
  FChunkEnd := FPos + packed_;
  FStart := True;
  FState := 5;
  Result := True;
end;

function TXzDecoder.Run(maxOut: Integer): Boolean;
var k, n, from: Integer;
begin
  Result := False;
  while (Error = 0) and not Eof do
    case FState of
      0:
        begin
          if FInLen <= FPos then Exit;
          if (FFormat = XZ_ALONE) or ((FFormat = XZ_AUTO) and (FIn[FPos] <> $FD)) then
          begin
            if not AloneHead then Exit;
            FState := 5;
          end
          else
          begin
            if not StreamHead then Exit;
            FState := 2;
          end;
        end;
      2:
        begin
          if FInLen <= FPos then Exit;
          if FIn[FPos] = 0 then FState := 8
          else
          begin
            if not BlockHead then Exit;
            FState := 4;
          end;
        end;
      4: if not Chunk then Exit;
      5:
        begin
          FLim := FInLen;
          if (not FLzma1) and (FChunkEnd < FLim) then FLim := FChunkEnd;
          from := OutLen;
          k := Symbols(maxOut);
          if OutLen > from then
          begin
            FCheck.Add(@Self.Output[from], OutLen - from);
            FBlockOut := FBlockOut + OutLen - from;
          end;
          if Error <> 0 then Exit;
          if k = 1 then begin Result := True; Exit; end;
          if k = 2 then
          begin
            if (not FLzma1) and (FInLen >= FChunkEnd) then Fail(XZE_DATA);
            Exit;
          end;
          if FLzma1 then Eof := True
          else
          begin
            if (FRange < $1000000) and (FPos >= FLim) then
            begin
              if FInLen >= FChunkEnd then Fail(XZE_DATA);
              Exit;
            end;
            Normal;
            if (FCode <> 0) or (FPos <> FChunkEnd) then begin Fail(XZE_DATA); Exit; end;
            FState := 4;
          end;
        end;
      6:
        begin
          n := FInLen - FPos;
          if n > FChunk then n := Integer(FChunk);
          if (maxOut >= 0) and (n > maxOut - OutLen) then n := maxOut - OutLen;
          if n <= 0 then
          begin
            Result := FInLen > FPos;
            Exit;
          end;
          if OutLen + n > Length(Output) then SetLength(Output, (OutLen + n) * 2 + 4096);
          from := OutLen;
          for k := FPos to FPos + n - 1 do Put(FIn[k]);
          FPos := FPos + n;
          FChunk := FChunk - n;
          FCheck.Add(@Self.Output[from], n);
          FBlockOut := FBlockOut + n;
          if FChunk = 0 then FState := 4;
        end;
      7:
        begin
          if not BlockTail then Exit;
          FState := 2;
        end;
      8:
        begin
          if not Index then Exit;
          FState := 9;
        end;
      9:
        begin
          if not Foot then Exit;
          Eof := True;
        end;
    end;
end;

{ ---- encoding ---- }

const
  MAX_MATCH = 273;
  CHUNK_MAX = 2097152;
  DEPTHS: array[0..9] of Integer = (4, 8, 16, 12, 24, 48, 64, 96, 128, 192);
  DICTS: array[0..9] of Integer = (18, 20, 21, 22, 22, 23, 23, 24, 25, 26);

constructor TXzEncoder.Create(format, check, level: Integer; extreme, raw1: Boolean; dict, props: Integer);
var i: Integer;
begin
  if not TabsReady then MakeTabs;
  FFormat := format;
  FCheckKind := check;
  FRaw1 := raw1 or (format = XZ_ALONE);
  FDict := 1 shl DICTS[level];
  if dict >= 4096 then FDict := dict;
  FLc := 3; FLp := 0; FPb := 2;
  if props >= 0 then
  begin
    FLc := props mod 9;
    FLp := (props div 9) mod 5;
    FPb := props div 45;
  end;
  FDepth := DEPTHS[level];
  FNice := 64;
  if level = 0 then FNice := 32
  else if level = 1 then FNice := 48
  else if level >= 7 then FNice := 128;
  FLazy := level >= 2;
  if extreme then begin FDepth := 384; FNice := MAX_MATCH; FLazy := True; end;
  FCapMax := FDict + CHUNK_MAX + 1 shl 17;
  SetLength(FHead2, 65536);
  SetLength(FHead3, 65536);
  if level < 3 then i := 65536 else i := 1 shl 18;
  SetLength(FHead4, i);
  SetLength(FPc, P_LIT + ($300 shl (FLc + FLp)));
  SetLength(FC, 1 shl 16 + 1024);
  FFirst := True;
  FNeedState := True;
  FNeedProps := True;
  FFound := -1;
  FCheck := TXzCheck.Create;
  FCheck.Start(check);
end;

destructor TXzEncoder.Destroy;
begin
  if FBuf <> nil then FreeMem(FBuf);
  FCheck.Free;
  inherited Destroy;
end;

procedure TXzEncoder.Emit(b: Integer);
begin
  if OutLen >= Length(Output) then SetLength(Output, OutLen * 2 + 1024);
  Output[OutLen] := b;
  Inc(OutLen);
end;

{ Room for n bytes more: what no match can reach any more goes, or the buffer grows }
procedure TXzEncoder.Room(n: Integer);
var keep, d, i, cap: Integer; q: PByte;
begin
  if FLen + n <= FCap then Exit;
  if FCap >= FCapMax then
  begin
    keep := FAt - FDict - 1;
    if FFrom < keep then keep := FFrom;
    d := keep;
    if d > 0 then
    begin
      Move(FBuf[d], FBuf[0], FLen - d);
      Move(FPrev[d], FPrev[0], (FHashed - d) * 4);
      for i := 0 to FHashed - d - 1 do
        if FPrev[i] > d then FPrev[i] := FPrev[i] - d else FPrev[i] := 0;
      for i := 0 to Length(FHead2) - 1 do if FHead2[i] > d then FHead2[i] := FHead2[i] - d else FHead2[i] := 0;
      for i := 0 to Length(FHead3) - 1 do if FHead3[i] > d then FHead3[i] := FHead3[i] - d else FHead3[i] := 0;
      for i := 0 to Length(FHead4) - 1 do if FHead4[i] > d then FHead4[i] := FHead4[i] - d else FHead4[i] := 0;
      FLen := FLen - d;
      FAt := FAt - d;
      FFrom := FFrom - d;
      FHashed := FHashed - d;
      if FFound >= 0 then FFound := FFound - d;
    end;
    if FLen + n <= FCap then Exit;
  end;
  cap := FLen + n + 65536;
  if cap < FCap * 2 then cap := FCap * 2;
  if (cap > FCapMax) and (FLen + n <= FCapMax) then cap := FCapMax;
  GetMem(q, cap);
  if FBuf <> nil then
  begin
    Move(FBuf^, q^, FLen);
    FreeMem(FBuf);
  end;
  FBuf := q;
  FCap := cap;
  SetLength(FPrev, cap);
end;

procedure TXzEncoder.Shift;
var carry: Integer;
begin
  if (FLow < QWord($FF000000)) or (FLow >= QWord($100000000)) then
  begin
    carry := Integer(FLow shr 32);
    if FCN + FCacheN > Length(FC) then SetLength(FC, (FCN + FCacheN) * 2);
    while FCacheN > 0 do
    begin
      FC[FCN] := (FCache + carry) and 255;
      Inc(FCN);
      FCache := 255;
      Dec(FCacheN);
    end;
    FCache := (LongWord(FLow) shr 24) and 255;
  end;
  Inc(FCacheN);
  FLow := QWord(LongWord(FLow) and $00FFFFFF) shl 8;
end;

procedure TXzEncoder.Bit(i, v: Integer);
var p, b: LongWord;
begin
  p := FPc[i];
  b := (FRange shr 11) * p;
  if v = 0 then
  begin
    FRange := b;
    FPc[i] := p + (2048 - p) shr 5;
  end
  else
  begin
    FLow := FLow + b;
    FRange := FRange - b;
    FPc[i] := p - p shr 5;
  end;
  if FRange < $1000000 then
  begin
    FRange := FRange shl 8;
    Shift;
  end;
end;

procedure TXzEncoder.Tree(base, bits, v: Integer);
var m, b, i: Integer;
begin
  m := 1;
  for i := bits - 1 downto 0 do
  begin
    b := (v shr i) and 1;
    Bit(base + m, b);
    m := m * 2 + b;
  end;
end;

procedure TXzEncoder.Back(base, bits, v: Integer);
var m, b, i: Integer;
begin
  m := 1;
  for i := 0 to bits - 1 do
  begin
    b := (v shr i) and 1;
    Bit(base + m, b);
    m := m * 2 + b;
  end;
end;

procedure TXzEncoder.Direct(v: LongWord; bits: Integer);
var i: Integer;
begin
  for i := bits - 1 downto 0 do
  begin
    FRange := FRange shr 1;
    if ((v shr i) and 1) <> 0 then FLow := FLow + FRange;
    if FRange < $1000000 then begin FRange := FRange shl 8; Shift; end;
  end;
end;

procedure TXzEncoder.Len(base, n, ps: Integer);
begin
  n := n - 2;
  if n < 8 then
  begin
    Bit(base, 0);
    Tree(base + 2 + ps * 8, 3, n);
  end
  else if n < 16 then
  begin
    Bit(base, 1); Bit(base + 1, 0);
    Tree(base + 130 + ps * 8, 3, n - 8);
  end
  else
  begin
    Bit(base, 1); Bit(base + 1, 1);
    Tree(base + 258, 8, n - 16);
  end;
end;

procedure TXzEncoder.InitCoder;
begin
  FLow := 0;
  FRange := $FFFFFFFF;
  FCache := 0;
  FCacheN := 1;
  FCN := 0;
end;

procedure TXzEncoder.FlushCoder;
var i: Integer;
begin
  for i := 1 to 5 do Shift;
end;

procedure TXzEncoder.ResetState;
var i: Integer;
begin
  for i := 0 to Length(FPc) - 1 do FPc[i] := 1024;
  FSt := 0;
  for i := 0 to 3 do FRep[i] := 0;
end;

function TXzEncoder.Common(a, b, most: Integer): Integer;
var p, q: PByte; n: Integer;
begin
  p := @FBuf[a];
  q := @FBuf[b];
  n := 0;
  while (n < most) and (p[n] = q[n]) do Inc(n);
  Result := n;
end;

function Hash4(q: PByte): Integer; inline;
var v: Int64;
begin
  v := q[0] or (q[1] shl 8) or (q[2] shl 16) or (Int64(q[3]) shl 24);
  Result := Integer(((v * 2654435761) and $FFFFFFFF) shr 14);
end;

{ the places up to here become known to the tables; each needs four bytes }
procedure TXzEncoder.Insert(upto: Integer);
var h: Integer; q: PByte; i, mask: Integer;
begin
  if upto > FLen - 4 then upto := FLen - 4;
  mask := Length(FHead4) - 1;
  for i := FHashed to upto do
  begin
    q := @FBuf[i];
    h := q[0] or (q[1] shl 8);
    FHead2[h] := i + 1;
    h := h or (q[2] shl 16);
    FHead3[LongWord(Int64(h) * 2654435761) shr 16] := i + 1;
    h := Hash4(q) and mask;
    FPrev[i] := FHead4[h];
    FHead4[h] := i + 1;
  end;
  if upto >= FHashed then FHashed := upto + 1;
end;

{ The matches at FFound: each longer than the one before, and further away }
procedure TXzEncoder.Find;
var at, avail, most, c, n, depth, h, low, mask: Integer; q: PByte;

  procedure Take(len, dist: Integer);
  begin
    FML[FMN] := len;
    FMD[FMN] := dist;
    Inc(FMN);
  end;

begin
  at := FFound;
  FMN := 0;
  avail := FLen - at;
  if avail < 4 then Exit;
  Insert(at - 1);
  most := avail;
  if most > MAX_MATCH then most := MAX_MATCH;
  low := at - FDict + 1;               { + 1: the tables hold places + 1 }
  if low < 1 then low := 1;
  q := @FBuf[at];
  n := 1;
  h := q[0] or (q[1] shl 8);
  c := FHead2[h];
  if c >= low then
  begin
    n := Common(c - 1, at, most);
    if n >= 2 then Take(n, at - c) else n := 1;
  end;
  h := h or (q[2] shl 16);
  c := FHead3[LongWord(Int64(h) * 2654435761) shr 16];
  if (c >= low) and (n < most) then
  begin
    depth := Common(c - 1, at, most);
    if (depth > n) and (depth >= 3) then begin n := depth; Take(n, at - c); end;
  end;
  if n < 3 then n := 3;
  mask := Length(FHead4) - 1;
  c := FHead4[Hash4(q) and mask];
  depth := FDepth;
  while (c >= low) and (depth > 0) and (n < most) and (n < FNice) do
  begin
    if (FBuf[c - 1 + n] = q[n]) and (FBuf[c - 1] = q[0]) then
    begin
      h := Common(c - 1, at, most);
      if h > n then begin n := h; Take(n, at - c); end;
    end;
    c := FPrev[c - 1];
    Dec(depth);
  end;
  Insert(at);
end;

procedure TXzEncoder.Literal;
var ps, at, sym, b, m, v, i: Integer;
begin
  ps := Integer(FPosn) and ((1 shl FPb) - 1);
  Bit(P_MATCH + FSt * 16 + ps, 0);
  b := 0;
  if FPosn > 0 then b := FBuf[FAt - 1];
  at := P_LIT + $300 * (((Integer(FPosn) and ((1 shl FLp) - 1)) shl FLc) + b shr (8 - FLc));
  v := FBuf[FAt];
  sym := 1;
  i := 7;
  if FSt >= 7 then
  begin
    m := FBuf[FAt - FRep[0] - 1];
    while i >= 0 do
    begin
      m := m shl 1;
      b := (v shr i) and 1;
      Bit(at + 256 + (m and 256) + sym, b);
      sym := sym * 2 + b;
      Dec(i);
      if ((m shr 8) and 1) <> b then Break;
    end;
  end;
  while i >= 0 do
  begin
    b := (v shr i) and 1;
    Bit(at + sym, b);
    sym := sym * 2 + b;
    Dec(i);
  end;
  if FSt < 4 then FSt := 0 else if FSt < 10 then FSt := FSt - 3 else FSt := FSt - 6;
  Inc(FAt);
  Inc(FPosn);
end;

{ dist counts from 0; below zero: the end mark }
procedure TXzEncoder.Match(dist, n: Integer);
var ps, slot, bits, i: Integer; d, low: LongWord;
begin
  ps := Integer(FPosn) and ((1 shl FPb) - 1);
  Bit(P_MATCH + FSt * 16 + ps, 1);
  Bit(P_REP + FSt, 0);
  Len(P_LEN, n, ps);
  if FSt < 7 then FSt := 7 else FSt := 10;
  d := LongWord(dist);
  if d < 4 then slot := d
  else
  begin
    bits := 31;
    while (d shr bits) = 0 do Dec(bits);
    slot := bits * 2 + Integer((d shr (bits - 1)) and 1);
  end;
  i := n - 2;
  if i > 3 then i := 3;
  Tree(P_SLOT + i * 64, 6, slot);
  if slot >= 4 then
  begin
    bits := slot shr 1 - 1;
    low := d - LongWord(2 or (slot and 1)) shl bits;
    if slot < 14 then Back(P_SPEC + Integer(d - low) - slot, bits, low)
    else
    begin
      Direct(low shr 4, bits - 4);
      Back(P_ALIGN, 4, low and 15);
    end;
  end;
  if dist < 0 then Exit;
  FRep[3] := FRep[2]; FRep[2] := FRep[1]; FRep[1] := FRep[0]; FRep[0] := dist;
  FAt := FAt + n;
  FPosn := FPosn + n;
end;

{ one of the last four distances again; n = 1, the short one, for the last only }
procedure TXzEncoder.RepMatch(which, n: Integer);
var ps, d, i: Integer;
begin
  ps := Integer(FPosn) and ((1 shl FPb) - 1);
  Bit(P_MATCH + FSt * 16 + ps, 1);
  Bit(P_REP + FSt, 1);
  if which = 0 then
  begin
    Bit(P_REPG0 + FSt, 0);
    Bit(P_REP0L + FSt * 16 + ps, Ord(n > 1));
  end
  else
  begin
    Bit(P_REPG0 + FSt, 1);
    Bit(P_REPG1 + FSt, Ord(which > 1));
    if which > 1 then Bit(P_REPG2 + FSt, which - 2);
    d := FRep[which];
    for i := which downto 1 do FRep[i] := FRep[i - 1];
    FRep[0] := d;
  end;
  if n = 1 then
  begin
    if FSt < 7 then FSt := 9 else FSt := 11;
  end
  else
  begin
    Len(P_RLEN, n, ps);
    if FSt < 7 then FSt := 8 else FSt := 11;
  end;
  FAt := FAt + n;
  FPosn := FPosn + n;
end;

{ Code what stands at FAt: a match, one at an old distance, or the byte itself
  when the next place promises more. }
procedure TXzEncoder.Step;
var avail, most, i, n, repN, repI, mainN, mainD, nextN, nextD: Integer; wait: Boolean;
begin
  avail := FLen - FAt;
  most := avail;
  if most > MAX_MATCH then most := MAX_MATCH;
  if FFound <> FAt then begin FFound := FAt; Find; end;
  mainN := 0; mainD := 0;
  if FMN > 0 then
  begin
    { a byte longer is not worth a far greater distance }
    i := FMN - 1;
    while (i > 0) and (FML[i] = FML[i - 1] + 1) and (FMD[i] shr 7 > FMD[i - 1]) do Dec(i);
    mainN := FML[i];
    mainD := FMD[i];
    if (mainN = 2) and (mainD >= 128) or (mainN = 3) and (mainD >= 1 shl 19) then mainN := 0;
  end;
  repN := 0; repI := 0;
  if (FPosn > 0) and (most >= 2) then
    for i := 0 to 3 do
      if FRep[i] < FPosn then
      begin
        n := Common(FAt - FRep[i] - 1, FAt, most);
        if n > repN then begin repN := n; repI := i; end;
      end;
  if (repN >= 2) and ((repN >= FNice) or (repN + 1 >= mainN) or ((repN + 2 >= mainN) and (mainD >= 512)) or
                      ((repN + 3 >= mainN) and (mainD >= 32768))) then
  begin
    RepMatch(repI, repN);
    Exit;
  end;
  wait := mainN < 2;
  if not wait and FLazy and (mainN < FNice) and (avail > mainN + 1) then
  begin
    FFound := FAt + 1;
    Find;
    if FMN > 0 then
    begin
      nextN := FML[FMN - 1];
      nextD := FMD[FMN - 1];
      if ((nextN >= mainN) and (nextD < mainD)) or ((nextN = mainN + 1) and not (nextD shr 7 > mainD)) or
         (nextN > mainN + 1) or ((nextN + 1 >= mainN) and (mainN >= 3) and (mainD shr 7 > nextD)) then
        wait := True;
    end;
    if not wait then
    begin
      n := mainN - 1;
      if n < 2 then n := 2;
      for i := 0 to 3 do
        if not wait and (FRep[i] < FPosn) and (Common(FAt - FRep[i], FAt + 1, n) >= n) then wait := True;
    end;
  end;
  if not wait then Match(mainD, mainN)
  else if (FSt >= 7) and (FRep[0] < FPosn) and (FBuf[FAt] = FBuf[FAt - FRep[0] - 1]) then RepMatch(0, 1)
  else Literal;
end;

{ What is coded so far becomes a chunk, unless as it is it is shorter }
procedure TXzEncoder.EndChunk;
var size, n, at, i, c: Integer; was: Integer;
begin
  size := FAt - FFrom;
  if size = 0 then Exit;
  FlushCoder;
  was := OutLen;
  if FCN + 6 < size then
  begin
    if FFirst then c := $E0
    else if FNeedProps then c := $C0
    else if FNeedState then c := $A0
    else c := $80;
    Emit(c or ((size - 1) shr 16));
    Emit(((size - 1) shr 8) and 255); Emit((size - 1) and 255);
    Emit(((FCN - 1) shr 8) and 255); Emit((FCN - 1) and 255);
    if c >= $C0 then Emit((FPb * 5 + FLp) * 9 + FLc);
    for i := 0 to FCN - 1 do Emit(FC[i]);
    FNeedState := False;
    FNeedProps := False;
    FFirst := False;
  end
  else
  begin
    at := FFrom;
    while at < FAt do
    begin
      n := FAt - at;
      if n > 65536 then n := 65536;
      if FFirst then Emit(1) else Emit(2);
      FFirst := False;
      Emit((n - 1) shr 8); Emit((n - 1) and 255);
      for i := at to at + n - 1 do Emit(FBuf[i]);
      at := at + n;
    end;
    { the other side has not seen what was tried here }
    FNeedState := True;
    ResetState;
  end;
  FBlockOut := FBlockOut + OutLen - was;
  FFrom := FAt;
  InitCoder;
end;

procedure TXzEncoder.Begin_;
var i, was: Integer; d, c: LongWord; k: Integer;

  procedure Put32(v: LongWord);
  begin
    Emit(v and 255); Emit((v shr 8) and 255); Emit((v shr 16) and 255); Emit(v shr 24);
  end;

begin
  if FFormat = XZ_XZ then
  begin
    if not FBegun then
    begin
      for i := 0 to 5 do Emit(MAGIC[i]);
      was := OutLen;
      Emit(0); Emit(FCheckKind);
      c := Crc32Of(@Self.Output[was], 2);
      Put32(c);
    end;
    if FLen > 0 then
    begin
      { the block's header: LZMA2, with the size of the dictionary }
      was := OutLen;
      Emit(2); Emit(0); Emit($21); Emit(1);
      k := 0;
      d := LongWord(2) shl 11;
      while (k < 40) and (d < LongWord(FDict)) do
      begin
        Inc(k);
        d := LongWord(2 or (k and 1)) shl (k div 2 + 11);
      end;
      Emit(k); Emit(0); Emit(0); Emit(0);
      c := Crc32Of(@Self.Output[was], 8);
      Put32(c);
    end;
  end
  else if (FFormat = XZ_ALONE) and not FBegun then
  begin
    Emit((FPb * 5 + FLp) * 9 + FLc);
    Put32(FDict);
    for i := 1 to 8 do Emit(255);
  end;
  if not FBegun then
  begin
    ResetState;
    InitCoder;
  end;
  FBegun := True;
end;

{ Code what is there; not the end of it, which may go on, unless all is given }
procedure TXzEncoder.Run(all: Boolean);
var stop, i: Integer;
begin
  if all then stop := FLen else stop := FLen - MAX_MATCH - 8;
  while FAt < stop do
  begin
    Step;
    if FRaw1 then
    begin
      if FCN > 0 then
      begin
        for i := 0 to FCN - 1 do Emit(FC[i]);
        FCN := 0;
      end;
      FFrom := FAt;
    end
    else if (FCN + FCacheN > 65400) or (FAt - FFrom > CHUNK_MAX - MAX_MATCH) then EndChunk;
  end;
end;

procedure TXzEncoder.Add(p: Pointer; count: Integer);
var n: Integer; q: PByte;
begin
  if count <= 0 then
  begin
    if not FBegun then Begin_;
    Exit;
  end;
  FCheck.Add(PByte(p), count);
  FBlockIn := FBlockIn + count;
  q := PByte(p);
  while count > 0 do
  begin
    n := count;
    if n > 65536 then n := 65536;
    Room(n);
    Move(q^, FBuf[FLen], n);
    if (FLen = 0) and (FPosn = 0) then begin FLen := n; Begin_; end
    else FLen := FLen + n;
    q := @q[n];
    count := count - n;
    Run(False);
  end;
end;

procedure TXzEncoder.Finish;
var sum: array[0..63] of Byte; i, was, n: Integer; c: LongWord; k: Int64;

  procedure Num(v: Int64);
  begin
    while v >= 128 do begin Emit(Integer(v and 127) or 128); v := v shr 7; end;
    Emit(Integer(v));
  end;

  procedure Put32(v: LongWord);
  begin
    Emit(v and 255); Emit((v shr 8) and 255); Emit((v shr 16) and 255); Emit(v shr 24);
  end;

begin
  if not FBegun then Begin_;
  Run(True);
  if FRaw1 then
  begin
    Match(-1, 2);
    FlushCoder;
    for i := 0 to FCN - 1 do Emit(FC[i]);
    FCN := 0;
    Exit;
  end;
  EndChunk;
  if FFormat = XZ_RAW then begin Emit(0); Exit; end;
  n := 0;
  if FBlockIn > 0 then
  begin
    Emit(0);
    Inc(FBlockOut);
    i := Integer(FBlockOut and 3);
    if i > 0 then
      for i := i to 3 do Emit(0);
    n := CheckSize(FCheckKind);
    FCheck.Done(sum);
    for i := 0 to n - 1 do Emit(sum[i]);
  end;
  was := OutLen;
  Emit(0);
  if FBlockIn > 0 then
  begin
    Num(1);
    Num(12 + FBlockOut + n);
    Num(FBlockIn);
  end
  else Num(0);
  while (OutLen - was) mod 4 <> 0 do Emit(0);
  c := Crc32Of(@Self.Output[was], OutLen - was);
  Put32(c);
  k := (OutLen - was) div 4 - 1;
  was := OutLen;
  Put32(LongWord(k)); Emit(0); Emit(FCheckKind);
  c := Crc32Of(@Self.Output[was], 6);
  OutLen := was;
  Put32(c);
  Put32(LongWord(k)); Emit(0); Emit(FCheckKind); Emit(89); Emit(90);
end;

end.
