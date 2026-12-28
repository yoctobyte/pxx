{ SPDX-License-Identifier: Zlib }
unit bufstream;
{ Buffers in front of another stream, and a file stream with a page cache; of
  fpc by its interface. feature-p-buffered-text-and-null-streams }
{$mode objfpc}{$H+}
interface

uses Classes, SysUtils;

const
  DefaultBufferCapacity: Integer = 16;     { in KB }

type
  TBufStream = class(TOwnerStream)
  private
    FTotalPos: Int64;
    FBuffer: Pointer;
    FBufPos, FBufSize, FCapacity: Integer;
    procedure SetCapacity(const AValue: Integer);
  protected
    function GetPosition: Int64; override;
    function GetSize: Int64; override;
    procedure BufferError(const Msg: string);
    procedure FillBuffer; virtual;
    procedure FlushBuffer; virtual;
  public
    constructor Create(ASource: TStream; ACapacity: Integer);
    constructor Create(ASource: TStream);
    destructor Destroy; override;
    property Buffer: Pointer read FBuffer;
    property Capacity: Integer read FCapacity write SetCapacity;
    property BufferPos: Integer read FBufPos;
    property BufferSize: Integer read FBufSize;
  end;

  { forward only: Seek goes ahead by reading }
  TReadBufStream = class(TBufStream)
  public
    function Seek(const Offset: Int64; Origin: TSeekOrigin): Int64; override;
    function Read(var ABuffer; ACount: LongInt): Integer; override;
    function Write(const ABuffer; ACount: LongInt): Integer; override;
  end;

  TWriteBufStream = class(TBufStream)
  public
    destructor Destroy; override;
    function Seek(const Offset: Int64; Origin: TSeekOrigin): Int64; override;
    function Read(var ABuffer; ACount: LongInt): Integer; override;
    function Write(const ABuffer; ACount: LongInt): Integer; override;
  end;

  { A file with some of its pages in memory, for access here and there. It
    reads the pages it writes to, so it needs a file open for both. }
  TBufferedFileStream = class(TFileStream)
  private
  type
    TPage = record
      Start: Int64;          { its place in the file, -1 for a free one }
      Used: Integer;         { the bytes of it that count }
      Dirty: Boolean;
      Tick: QWord;
      Data: TBytes;
    end;
  var
    FPages: array of TPage;
    FPageSize: Integer;
    FLast: Integer;
    FTicks: QWord;
    FHere, FLen: Int64;
    procedure Drop;
    procedure Save(i: Integer);
    function PageAt(Pos: Int64): Integer;
  protected
    function GetPosition: Int64; override;
    procedure SetPosition(const Pos: Int64); override;
    function GetSize: Int64; override;
    procedure SetSize64(const NewSize: Int64); override;
    procedure SetSize(NewSize: LongInt); overload; override;
    procedure SetSize(const NewSize: Int64); overload; override;
  public
    constructor Create(const AFileName: string; Mode: Word);
    constructor Create(const AFileName: string; Mode: Word; Rights: Cardinal);
    destructor Destroy; override;
    function Seek(Offset: LongInt; Origin: Word): LongInt; overload; override;
    function Seek(const Offset: Int64; Origin: TSeekOrigin): Int64; overload; override;
    function Read(var Buffer; Count: LongInt): LongInt; override;
    function Write(const Buffer; Count: LongInt): LongInt; override;
    procedure Flush;
    procedure InitializeCache(const aCacheBlockSize: Integer; const aCacheBlockCount: Integer);
  end;

implementation

{ --- TBufStream --- }

constructor TBufStream.Create(ASource: TStream; ACapacity: Integer);
begin
  inherited Create(ASource);
  SetCapacity(ACapacity);
end;

constructor TBufStream.Create(ASource: TStream);
begin
  Create(ASource, DefaultBufferCapacity * 1024);
end;

destructor TBufStream.Destroy;
begin
  FBufSize := 0;
  SetCapacity(0);
  inherited Destroy;
end;

procedure TBufStream.SetCapacity(const AValue: Integer);
begin
  if AValue = FCapacity then Exit;
  if AValue < FBufSize then
    BufferError('Invalid buffer capacity: ' + IntToStr(AValue));
  ReallocMem(FBuffer, AValue);
  FCapacity := AValue;
end;

procedure TBufStream.BufferError(const Msg: string);
begin
  raise EStreamError.Create(Msg);
end;

function TBufStream.GetPosition: Int64;
begin
  Result := FTotalPos;
end;

function TBufStream.GetSize: Int64;
begin
  Result := Source.Size;
end;

procedure TBufStream.FillBuffer;
{ what is left moves to the front, then the source fills the rest }
var n: Integer; p: PByte;
begin
  p := PByte(FBuffer);
  if FBufPos > 0 then
  begin
    if FBufSize > FBufPos then Move(p[FBufPos], p[0], FBufSize - FBufPos);
    Dec(FBufSize, FBufPos);
    FBufPos := 0;
  end;
  while FBufSize < FCapacity do
  begin
    n := Source.Read(p[FBufSize], FCapacity - FBufSize);
    if n <= 0 then Break;
    Inc(FBufSize, n);
  end;
end;

procedure TBufStream.FlushBuffer;
var n: Integer; p: PByte;
begin
  p := PByte(FBuffer);
  while FBufPos < FBufSize do
  begin
    n := Source.Write(p[FBufPos], FBufSize - FBufPos);
    if n <= 0 then BufferError('Stream write error');
    Inc(FBufPos, n);
  end;
  FBufPos := 0;
  FBufSize := 0;
end;

{ --- TReadBufStream --- }

function TReadBufStream.Seek(const Offset: Int64; Origin: TSeekOrigin): Int64;
begin
  { skips by reading; a stream only knows what it has passed }
  if (Origin = soEnd) or ((Origin = soBeginning) and (Offset < FTotalPos)) or
     ((Origin = soCurrent) and (Offset < 0)) then
    raise EStreamError.CreateFmt('Invalid stream operation %s.Seek', [ClassName]);
  FakeSeekForward(Offset, Origin, FTotalPos);
  Result := FTotalPos;
end;

function TReadBufStream.Read(var ABuffer; ACount: LongInt): Integer;
var n: Integer; p, q: PByte;
begin
  Result := 0;
  q := PByte(@ABuffer);
  while Result < ACount do
  begin
    if FBufPos >= FBufSize then
    begin
      FillBuffer;
      if FBufSize = 0 then Break;
    end;
    n := FBufSize - FBufPos;
    if n > ACount - Result then n := ACount - Result;
    p := PByte(FBuffer);
    Move(p[FBufPos], q[Result], n);
    Inc(FBufPos, n);
    Inc(FTotalPos, n);
    Inc(Result, n);
  end;
end;

function TReadBufStream.Write(const ABuffer; ACount: LongInt): Integer;
begin
  WriteNotImplemented;
  Result := 0;
end;

{ --- TWriteBufStream --- }

destructor TWriteBufStream.Destroy;
begin
  FlushBuffer;
  inherited Destroy;
end;

function TWriteBufStream.Seek(const Offset: Int64; Origin: TSeekOrigin): Int64;
begin
  if not (((Origin = soCurrent) and (Offset = 0)) or
          ((Origin = soBeginning) and (Offset = FTotalPos))) then
    BufferError('Invalid buffer seek operation');
  Result := FTotalPos;
end;

function TWriteBufStream.Read(var ABuffer; ACount: LongInt): Integer;
begin
  ReadNotImplemented;
  Result := 0;
end;

function TWriteBufStream.Write(const ABuffer; ACount: LongInt): Integer;
var n: Integer; p, q: PByte;
begin
  Result := 0;
  q := PByte(@ABuffer);
  while Result < ACount do
  begin
    if FBufSize = FCapacity then FlushBuffer;
    n := FCapacity - FBufSize;
    if n > ACount - Result then n := ACount - Result;
    if n <= 0 then BufferError('Invalid buffer capacity: ' + IntToStr(FCapacity));
    p := PByte(FBuffer);
    Move(q[Result], p[FBufSize], n);
    Inc(FBufSize, n);
    Inc(FTotalPos, n);
    Inc(Result, n);
  end;
end;

{ --- TBufferedFileStream --- }

constructor TBufferedFileStream.Create(const AFileName: string; Mode: Word);
begin
  Create(AFileName, Mode, 438);
end;

constructor TBufferedFileStream.Create(const AFileName: string; Mode: Word; Rights: Cardinal);
begin
  inherited Create(AFileName, Mode, Rights);
  FHere := 0;
  FLen := inherited GetSize;
  InitializeCache(4096, 8);
end;

destructor TBufferedFileStream.Destroy;
begin
  if Length(FPages) > 0 then Flush;
  inherited Destroy;
end;

procedure TBufferedFileStream.Drop;
var i: Integer;
begin
  for i := 0 to High(FPages) do
  begin
    FPages[i].Start := -1;
    FPages[i].Used := 0;
    FPages[i].Dirty := False;
    FPages[i].Tick := 0;
  end;
  FLast := 0;
end;

procedure TBufferedFileStream.InitializeCache(const aCacheBlockSize: Integer; const aCacheBlockCount: Integer);
begin
  Flush;
  if (aCacheBlockSize < 1) or (aCacheBlockCount < 1) then
    raise EStreamError.Create('Invalid cache size');
  FPages := nil;
  SetLength(FPages, aCacheBlockCount);
  FPageSize := aCacheBlockSize;
  Drop;
end;

procedure TBufferedFileStream.Save(i: Integer);
var done, n: Integer;
begin
  if not FPages[i].Dirty then Exit;
  inherited Seek(FPages[i].Start, soBeginning);
  done := 0;
  while done < FPages[i].Used do
  begin
    n := inherited Write(FPages[i].Data[done], FPages[i].Used - done);
    if n <= 0 then raise EWriteError.Create('Stream write error');
    Inc(done, n);
  end;
  FPages[i].Dirty := False;
end;

procedure TBufferedFileStream.Flush;
var i: Integer;
begin
  for i := 0 to High(FPages) do Save(i);
end;

function TBufferedFileStream.PageAt(Pos: Int64): Integer;
{ the page of place Pos, read in over the one used longest ago }
var i, n, got: Integer; at: Int64;
begin
  at := Pos - Pos mod FPageSize;
  Inc(FTicks);
  if FPages[FLast].Start <> at then
  begin
    i := 0;
    while (i <= High(FPages)) and (FPages[i].Start <> at) do Inc(i);
    if i > High(FPages) then
    begin
      i := 0;
      for n := 1 to High(FPages) do
        if FPages[n].Tick < FPages[i].Tick then i := n;
      Save(i);
      if Length(FPages[i].Data) <> FPageSize then SetLength(FPages[i].Data, FPageSize);
      FillChar(FPages[i].Data[0], FPageSize, 0);
      FPages[i].Start := -1;
      got := 0;
      if at < inherited GetSize then
      begin
        inherited Seek(at, soBeginning);
        while got < FPageSize do
        begin
          n := inherited Read(FPages[i].Data[got], FPageSize - got);
          if n <= 0 then Break;
          Inc(got, n);
        end;
      end;
      FPages[i].Used := got;
      FPages[i].Start := at;
    end;
    FLast := i;
  end;
  FPages[FLast].Tick := FTicks;
  Result := FLast;
end;

function TBufferedFileStream.Read(var Buffer; Count: LongInt): LongInt;
var i, ofs, n: Integer; q: PByte;
begin
  Result := 0;
  if Count > FLen - FHere then Count := FLen - FHere;
  q := PByte(@Buffer);
  while Result < Count do
  begin
    i := PageAt(FHere);
    ofs := FHere mod FPageSize;
    n := FPageSize - ofs;
    if n > Count - Result then n := Count - Result;
    Move(FPages[i].Data[ofs], q[Result], n);
    Inc(FHere, n);
    Inc(Result, n);
  end;
end;

function TBufferedFileStream.Write(const Buffer; Count: LongInt): LongInt;
var i, ofs, n: Integer; q: PByte;
begin
  Result := 0;
  q := PByte(@Buffer);
  while Result < Count do
  begin
    i := PageAt(FHere);
    ofs := FHere mod FPageSize;
    n := FPageSize - ofs;
    if n > Count - Result then n := Count - Result;
    Move(q[Result], FPages[i].Data[ofs], n);
    if ofs + n > FPages[i].Used then FPages[i].Used := ofs + n;
    FPages[i].Dirty := True;
    Inc(FHere, n);
    Inc(Result, n);
  end;
  if FHere > FLen then FLen := FHere;
end;

function TBufferedFileStream.Seek(const Offset: Int64; Origin: TSeekOrigin): Int64;
begin
  case Origin of
    soBeginning: Result := Offset;
    soCurrent: Result := FHere + Offset;
  else
    Result := FLen + Offset;
  end;
  if Result < 0 then Exit(-1);
  FHere := Result;
end;

function TBufferedFileStream.Seek(Offset: LongInt; Origin: Word): LongInt;
begin
  Result := Seek(Int64(Offset), TSeekOrigin(Origin));
end;

function TBufferedFileStream.GetPosition: Int64;
begin
  Result := FHere;
end;

procedure TBufferedFileStream.SetPosition(const Pos: Int64);
begin
  Seek(Pos, soBeginning);
end;

function TBufferedFileStream.GetSize: Int64;
begin
  Result := FLen;
end;

procedure TBufferedFileStream.SetSize64(const NewSize: Int64);
begin
  Flush;
  Drop;
  inherited SetSize(NewSize);
  FLen := NewSize;
  if FHere > FLen then FHere := FLen;
end;

procedure TBufferedFileStream.SetSize(NewSize: LongInt);
begin
  SetSize64(NewSize);
end;

procedure TBufferedFileStream.SetSize(const NewSize: Int64);
begin
  SetSize64(NewSize);
end;

end.
