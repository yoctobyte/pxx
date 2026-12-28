{ SPDX-License-Identifier: Zlib }
unit zstream;
{ Compressed streams, FPC's unit, over our own zlib. A compression stream keeps
  what it is given and writes it compressed when it is freed (Flush writes
  nothing); a decompression stream reads its source on the first Read and leaves
  it standing after the compressed data. feature-p-zstream-unit }
{$mode objfpc}{$H+}
interface

uses SysUtils, Classes;

type
  TCompressionLevel = (clNone, clFastest, clDefault, clMax);
  TGZOpenMode = (gzOpenRead, gzOpenWrite);

  Ezliberror = class(EStreamError);
  Egzfileerror = class(Ezliberror);
  Ecompressionerror = class(Ezliberror);
  Edecompressionerror = class(Ezliberror);

  TCustomZlibStream = class(TOwnerStream)
  protected
    FData: array of Byte;    { the plain bytes }
    FLen, FPos: LongInt;
    FCompressed: Int64;
    FOnProgress: TNotifyEvent;
    procedure Progress(Sender: TObject);
    property OnProgress: TNotifyEvent read FOnProgress write FOnProgress;
  public
    constructor Create(Stream: TStream);
  end;

  TCompressionStream = class(TCustomZlibStream)
  private
    FLevel: TCompressionLevel;
    FSkipHeader: Boolean;
  public
    constructor Create(Level: TCompressionLevel; Dest: TStream; ASkipHeader: Boolean = False);
    destructor Destroy; override;
    function Write(const Buffer; Count: LongInt): LongInt; override;
    procedure Flush;
    { compressed size in percent of the plain size; 0 before it is known }
    function Get_CompressionRate: Single;
    property OnProgress;
  end;

  TDecompressionStream = class(TCustomZlibStream)
  private
    FSkipHeader, FLoaded: Boolean;
    procedure Load;
  protected
    function GetPosition: Int64; override;
  public
    { ASkipHeader: bare deflate data, without the zlib header and checksum }
    constructor Create(ASource: TStream; ASkipHeader: Boolean = False);
    function Read(var Buffer; Count: LongInt): LongInt; override;
    function Seek(const Offset: Int64; Origin: TSeekOrigin): Int64; override;
    function Get_CompressionRate: Single;
    property OnProgress;
  end;

  { a .gz file; one that is not compressed is read as it is }
  TGZFileStream = class(TStream)
  private
    FFile: TFileStream;
    FMode: TGZOpenMode;
    FData: array of Byte;
    FLen, FPos: LongInt;
    procedure Load;
  public
    constructor Create(FileName: AnsiString; FileMode: TGZOpenMode);
    destructor Destroy; override;
    function Read(var Buffer; Count: LongInt): LongInt; override;
    function Write(const Buffer; Count: LongInt): LongInt; override;
    function Seek(Offset: LongInt; Origin: Word): LongInt; override;
  end;

implementation

uses hashing, zlib;

const
  Levels: array[TCompressionLevel] of Integer = (0, 1, 6, 9);

type
  TBuf = hashing.TByteArray;

function ReadAll(s: TStream): TBuf;
var n, got: LongInt;
begin
  Result := nil;
  n := 0;
  repeat
    if n = Length(Result) then SetLength(Result, n * 2 + 4096);
    got := s.Read(Result[n], Length(Result) - n);
    if got > 0 then n := n + got;
  until got <= 0;
  SetLength(Result, n);
end;

function BigEnd(const b: TBuf; at: Integer): LongWord;
begin
  Result := (LongWord(b[at]) shl 24) or (LongWord(b[at + 1]) shl 16) or (LongWord(b[at + 2]) shl 8) or b[at + 3];
end;

function LittleEnd(const b: TBuf; at: Integer): LongWord;
begin
  Result := (LongWord(b[at + 3]) shl 24) or (LongWord(b[at + 2]) shl 16) or (LongWord(b[at + 1]) shl 8) or b[at];
end;

constructor TCustomZlibStream.Create(Stream: TStream);
begin
  inherited Create(Stream);
end;

procedure TCustomZlibStream.Progress(Sender: TObject);
begin
  if Assigned(FOnProgress) then FOnProgress(Sender);
end;

constructor TCompressionStream.Create(Level: TCompressionLevel; Dest: TStream; ASkipHeader: Boolean);
begin
  inherited Create(Dest);
  FLevel := Level;
  FSkipHeader := ASkipHeader;
end;

destructor TCompressionStream.Destroy;
var src, dst: TBuf; from, n: LongInt;
begin
  if FSource <> nil then
  begin
    SetLength(src, FLen);
    if FLen > 0 then Move(FData[0], src[0], FLen);
    DeflateZlib(src, dst, Levels[FLevel]);
    from := 0;
    n := Length(dst);
    if FSkipHeader then
    begin
      from := 2;     { without the header and the checksum }
      n := n - 6;
    end;
    FSource.WriteBuffer(dst[from], n);
    FCompressed := n;
    Progress(Self);
  end;
  inherited Destroy;
end;

function TCompressionStream.Write(const Buffer; Count: LongInt): LongInt;
begin
  if FLen + Count > Length(FData) then SetLength(FData, (FLen + Count) * 2);
  if Count > 0 then Move(Buffer, FData[FLen], Count);
  FLen := FLen + Count;
  Result := Count;
end;

procedure TCompressionStream.Flush;
begin
end;

function TCompressionStream.Get_CompressionRate: Single;
begin
  if FLen = 0 then Result := 0 else Result := 100 * FCompressed / FLen;
end;

constructor TDecompressionStream.Create(ASource: TStream; ASkipHeader: Boolean);
begin
  inherited Create(ASource);
  FSkipHeader := ASkipHeader;
end;

procedure TDecompressionStream.Load;
var src, dst: TBuf; from, used: Integer; err: AnsiString;
begin
  if FLoaded then Exit;
  FLoaded := True;
  src := ReadAll(FSource);
  from := 0;
  if not FSkipHeader then
  begin
    if (Length(src) < 6) or ((src[0] * 256 + src[1]) mod 31 <> 0) or ((src[0] and 15) <> 8) or ((src[1] and $20) <> 0) then
      raise Edecompressionerror.Create('data error');
    from := 2;
  end;
  used := 0;
  if not InflateFrom(src, from, dst, used, err) then raise Edecompressionerror.Create('data error');
  if not FSkipHeader then
  begin
    if (used + 4 > Length(src)) or (BigEnd(src, used) <> hashing.Adler32(dst)) then
      raise Edecompressionerror.Create('data error');
    used := used + 4;
  end;
  if used < Length(src) then FSource.Seek(Int64(used) - Length(src), soCurrent);
  FCompressed := used;
  FLen := Length(dst);
  SetLength(FData, FLen);
  if FLen > 0 then Move(dst[0], FData[0], FLen);
  Progress(Self);
end;

function TDecompressionStream.Read(var Buffer; Count: LongInt): LongInt;
begin
  Load;
  Result := FLen - FPos;
  if Result > Count then Result := Count;
  if Result > 0 then Move(FData[FPos], Buffer, Result);
  FPos := FPos + Result;
end;

function TDecompressionStream.GetPosition: Int64;
begin
  Result := FPos;
end;

function TDecompressionStream.Seek(const Offset: Int64; Origin: TSeekOrigin): Int64;
begin
  Load;
  case Origin of
    soBeginning: Result := Offset;
    soCurrent: Result := FPos + Offset;
  else
    Result := FLen + Offset;
  end;
  if (Result < 0) or (Result > FLen) then raise Edecompressionerror.Create('Seek in deflate compressed stream failed.');
  FPos := Result;
end;

function TDecompressionStream.Get_CompressionRate: Single;
begin
  if FLen = 0 then Result := 0 else Result := 100 * FCompressed / FLen;
end;

constructor TGZFileStream.Create(FileName: AnsiString; FileMode: TGZOpenMode);
begin
  inherited Create;
  FMode := FileMode;
  try
    if FileMode = gzOpenRead then FFile := TFileStream.Create(FileName, fmOpenRead or fmShareDenyNone)
    else FFile := TFileStream.Create(FileName, fmCreate);
  except
    raise Egzfileerror.CreateFmt('Could not open gzip compressed file %s.', [FileName]);
  end;
  if FileMode = gzOpenRead then Load;
end;

procedure TGZFileStream.Load;
{ all members of the file, one after the other }
var src, dst: TBuf; at, used: Integer; flg: Byte; err: AnsiString;

  procedure SkipName;
  begin
    while (at < Length(src)) and (src[at] <> 0) do Inc(at);
    Inc(at);
  end;

begin
  src := ReadAll(FFile);
  at := 0;
  while (at + 18 <= Length(src)) and (src[at] = $1F) and (src[at + 1] = $8B) and (src[at + 2] = 8) do
  begin
    flg := src[at + 3];
    at := at + 10;
    if (flg and 4) <> 0 then at := at + 2 + src[at] + src[at + 1] * 256;
    if (flg and 8) <> 0 then SkipName;
    if (flg and 16) <> 0 then SkipName;
    if (flg and 2) <> 0 then at := at + 2;
    used := 0;
    if not InflateFrom(src, at, dst, used, err) or (used + 8 > Length(src)) or
       (LittleEnd(src, used) <> CRC32Bytes(dst)) then raise Egzfileerror.Create('data error');
    at := used + 8;
    SetLength(FData, FLen + Length(dst));
    if Length(dst) > 0 then Move(dst[0], FData[FLen], Length(dst));
    FLen := FLen + Length(dst);
  end;
  if at > 0 then Exit;
  FLen := Length(src);
  SetLength(FData, FLen);
  if FLen > 0 then Move(src[0], FData[0], FLen);
end;

destructor TGZFileStream.Destroy;
const Head: array[0..9] of Byte = ($1F, $8B, 8, 0, 0, 0, 0, 0, 0, 3);
var src, dst: TBuf;
begin
  if (FFile <> nil) and (FMode = gzOpenWrite) then
  begin
    SetLength(src, FLen);
    if FLen > 0 then Move(FData[0], src[0], FLen);
    DeflateZlib(src, dst, 6);
    FFile.WriteBuffer(Head, SizeOf(Head));
    FFile.WriteBuffer(dst[2], Length(dst) - 6);
    FFile.WriteDWord(NtoLE(CRC32Bytes(src)));
    FFile.WriteDWord(NtoLE(LongWord(FLen)));
  end;
  FFile.Free;
  inherited Destroy;
end;

function TGZFileStream.Read(var Buffer; Count: LongInt): LongInt;
begin
  if FMode = gzOpenWrite then raise Egzfileerror.Create('Gzip compressed file was opened for writing.');
  Result := FLen - FPos;
  if Result > Count then Result := Count;
  if Result > 0 then Move(FData[FPos], Buffer, Result);
  FPos := FPos + Result;
end;

function TGZFileStream.Write(const Buffer; Count: LongInt): LongInt;
begin
  if FMode = gzOpenRead then raise Egzfileerror.Create('Gzip compressed file was opened for reading.');
  if FLen + Count > Length(FData) then SetLength(FData, (FLen + Count) * 2);
  if Count > 0 then Move(Buffer, FData[FLen], Count);
  FLen := FLen + Count;
  FPos := FLen;
  Result := Count;
end;

function TGZFileStream.Seek(Offset: LongInt; Origin: Word): LongInt;
begin
  case Origin of
    soFromBeginning: Result := Offset;
    soFromCurrent: Result := FPos + Offset;
  else
    Result := FLen + Offset;
  end;
  if (Result < 0) or (Result > FLen) or ((FMode = gzOpenWrite) and (Result <> FPos)) then
    raise Egzfileerror.Create('Seek in deflate compressed stream failed.');
  FPos := Result;
end;

end.
