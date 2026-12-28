{ SPDX-License-Identifier: Zlib }
unit streamex;
{ Text lines out of streams, a window on a stream, numbers of a given byte
  order; of fpc by its interface. The readers and writers of components
  (TDelphiReader and its like) wait for the streaming system.
  feature-p-buffered-text-and-null-streams }
{$mode objfpc}{$H+}
interface

uses Classes, SysUtils;

const
  MIN_BUFFER_SIZE = 128;
  BUFFER_SIZE = 4096;
  FILE_RIGHTS = 438;

type
  TTextReader = class(TObject)
  protected
    function IsEof: Boolean; virtual; abstract;
  public
    constructor Create; virtual;
    procedure Reset; virtual; abstract;
    procedure Close; virtual; abstract;
    procedure ReadLine(out AString: string); overload; virtual; abstract;
    function ReadLine: string; overload;
    property Eof: Boolean read IsEof;
  end;

  { a line ends with #10, #13 or both }
  TStreamReader = class(TTextReader)
  private
    FStream: TStream;
    FOwnsStream, FClosed: Boolean;
    FBuf: string;
    FAt, FHave: Integer;
    procedure Fill;
  protected
    function IsEof: Boolean; override;
  public
    constructor Create(AStream: TStream; ABufferSize: Integer; AOwnsStream: Boolean); virtual;
    constructor Create(AStream: TStream); virtual;
    destructor Destroy; override;
    procedure Reset; override;
    procedure Close; override;
    procedure ReadLine(out AString: string); overload; override;
    property BaseStream: TStream read FStream;
    property OwnsStream: Boolean read FOwnsStream write FOwnsStream;
  end;

  TStringReader = class(TTextReader)
  private
    FReader: TTextReader;
  protected
    function IsEof: Boolean; override;
  public
    constructor Create(const AString: string; ABufferSize: Integer); virtual;
    constructor Create(const AString: string); virtual;
    destructor Destroy; override;
    procedure Reset; override;
    procedure Close; override;
    procedure ReadLine(out AString: string); overload; override;
  end;

  TFileReader = class(TTextReader)
  private
    FReader: TTextReader;
  protected
    function IsEof: Boolean; override;
  public
    constructor Create(const AFileName: TFileName; AMode: Word; ARights: Cardinal; ABufferSize: Integer); virtual;
    constructor Create(const AFileName: TFileName; AMode: Word; ABufferSize: Integer); virtual;
    constructor Create(const AFileName: TFileName; ABufferSize: Integer); virtual;
    constructor Create(const AFileName: TFileName); virtual;
    destructor Destroy; override;
    procedure Reset; override;
    procedure Close; override;
    procedure ReadLine(out AString: string); overload; override;
  end;

  { aSize bytes of aStream from where it stands; the first of them has the
    position aPositionHere }
  TWindowedStream = class(TOwnerStream)
  private
    FFrom, FCount, FFirst, FHere: Int64;
    function Room(ACount: LongInt): Int64;
  protected
    function GetSize: Int64; override;
    procedure SetSize(const NewSize: Int64); overload; override;
  public
    constructor Create(aStream: TStream; const aSize: Int64; const aPositionHere: Int64 = 0);
    function Read(var aBuffer; aCount: LongInt): LongInt; override;
    function Write(const aBuffer; aCount: LongInt): LongInt; override;
    function Seek(const aOffset: Int64; aOrigin: TSeekOrigin): Int64; override;
  end;

  TStreamHelper = class helper for TStream
    function ReadWordLE: Word;
    function ReadDWordLE: DWord;
    function ReadQWordLE: QWord;
    procedure WriteWordLE(w: Word);
    procedure WriteDWordLE(dw: DWord);
    procedure WriteQWordLE(dq: QWord);
    function ReadWordBE: Word;
    function ReadDWordBE: DWord;
    function ReadQWordBE: QWord;
    procedure WriteWordBE(w: Word);
    procedure WriteDWordBE(dw: DWord);
    procedure WriteQWordBE(dq: QWord);
    function ReadSingle: Single;
    function ReadDouble: Double;
    procedure WriteSingle(s: Single);
    procedure WriteDouble(d: Double);
  end;

implementation

{ --- the readers --- }

constructor TTextReader.Create;
begin
  inherited Create;
end;

function TTextReader.ReadLine: string;
begin
  ReadLine(Result);
end;

constructor TStreamReader.Create(AStream: TStream; ABufferSize: Integer; AOwnsStream: Boolean);
begin
  inherited Create;
  if AStream = nil then
    raise EArgumentException.Create('The stream is not initialized');
  if ABufferSize < MIN_BUFFER_SIZE then ABufferSize := MIN_BUFFER_SIZE;
  FStream := AStream;
  FOwnsStream := AOwnsStream;
  SetLength(FBuf, ABufferSize);
  FAt := 1;
end;

constructor TStreamReader.Create(AStream: TStream);
begin
  Create(AStream, BUFFER_SIZE, False);
end;

destructor TStreamReader.Destroy;
begin
  Close;
  inherited Destroy;
end;

procedure TStreamReader.Fill;
begin
  FAt := 1;
  FHave := 0;
  if FClosed then
    raise EReadError.Create('The reader is closed');
  FHave := FStream.Read(FBuf[1], Length(FBuf));
  if FHave < 0 then FHave := 0;
end;

function TStreamReader.IsEof: Boolean;
begin
  if FClosed then Exit(True);
  if FAt > FHave then Fill;
  Result := FHave = 0;
end;

procedure TStreamReader.Reset;
begin
  if FClosed then
    raise EReadError.Create('The reader is closed');
  FAt := 1;
  FHave := 0;
  FStream.Position := 0;
end;

procedure TStreamReader.Close;
begin
  if FClosed then Exit;
  FClosed := True;
  if FOwnsStream then FStream.Free;
  FStream := nil;
end;

procedure TStreamReader.ReadLine(out AString: string);
var e: Integer; c: Char;
begin
  AString := '';
  while not IsEof do
  begin
    e := FAt;
    while (e <= FHave) and (FBuf[e] <> #10) and (FBuf[e] <> #13) do Inc(e);
    AString := AString + Copy(FBuf, FAt, e - FAt);
    FAt := e;
    if e <= FHave then
    begin
      c := FBuf[e];
      Inc(FAt);
      if (c = #13) and not IsEof and (FBuf[FAt] = #10) then Inc(FAt);
      Exit;
    end;
  end;
end;

constructor TStringReader.Create(const AString: string; ABufferSize: Integer);
begin
  inherited Create;
  FReader := TStreamReader.Create(TStringStream.Create(AString), ABufferSize, True);
end;

constructor TStringReader.Create(const AString: string);
begin
  Create(AString, BUFFER_SIZE);
end;

destructor TStringReader.Destroy;
begin
  FReader.Free;
  inherited Destroy;
end;

function TStringReader.IsEof: Boolean;
begin
  Result := FReader.Eof;
end;

procedure TStringReader.Reset;
begin
  FReader.Reset;
end;

procedure TStringReader.Close;
begin
  FReader.Close;
end;

procedure TStringReader.ReadLine(out AString: string);
begin
  FReader.ReadLine(AString);
end;

constructor TFileReader.Create(const AFileName: TFileName; AMode: Word; ARights: Cardinal; ABufferSize: Integer);
begin
  inherited Create;
  FReader := TStreamReader.Create(TFileStream.Create(AFileName, AMode, ARights), ABufferSize, True);
end;

constructor TFileReader.Create(const AFileName: TFileName; AMode: Word; ABufferSize: Integer);
begin
  Create(AFileName, AMode, FILE_RIGHTS, ABufferSize);
end;

constructor TFileReader.Create(const AFileName: TFileName; ABufferSize: Integer);
begin
  Create(AFileName, fmOpenRead or fmShareDenyWrite, FILE_RIGHTS, ABufferSize);
end;

constructor TFileReader.Create(const AFileName: TFileName);
begin
  Create(AFileName, fmOpenRead or fmShareDenyWrite, FILE_RIGHTS, BUFFER_SIZE);
end;

destructor TFileReader.Destroy;
begin
  FReader.Free;
  inherited Destroy;
end;

function TFileReader.IsEof: Boolean;
begin
  Result := FReader.Eof;
end;

procedure TFileReader.Reset;
begin
  FReader.Reset;
end;

procedure TFileReader.Close;
begin
  FReader.Close;
end;

procedure TFileReader.ReadLine(out AString: string);
begin
  FReader.ReadLine(AString);
end;

{ --- TWindowedStream --- }

constructor TWindowedStream.Create(aStream: TStream; const aSize: Int64; const aPositionHere: Int64 = 0);
begin
  inherited Create(aStream);
  FFrom := aStream.Position;
  FCount := aSize;
  FFirst := aPositionHere;
  FHere := aPositionHere;
end;

function TWindowedStream.Room(ACount: LongInt): Int64;
{ puts the source at our place; the bytes from there to the end of the window }
var p: Int64;
begin
  p := FFrom + FHere - FFirst;
  if Source.Position <> p then Source.Position := p;
  Result := FFrom + FCount - p;
end;

function TWindowedStream.Read(var aBuffer; aCount: LongInt): LongInt;
var n: Int64;
begin
  n := Room(aCount);
  if aCount > n then aCount := n;
  if aCount <= 0 then Exit(0);
  Result := Source.Read(aBuffer, aCount);
  Inc(FHere, Result);
end;

function TWindowedStream.Write(const aBuffer; aCount: LongInt): LongInt;
begin
  if aCount > Room(aCount) then
    raise EWriteError.Create('Cannot write outside allocated window.');
  Result := Source.Write(aBuffer, aCount);
  Inc(FHere, Result);
end;

function TWindowedStream.Seek(const aOffset: Int64; aOrigin: TSeekOrigin): Int64;
begin
  if (aOrigin = soCurrent) and (aOffset = 0) then Exit(FHere);
  case aOrigin of
    soBeginning: Result := aOffset;
    soCurrent: Result := FHere + aOffset;
  else
    Result := FFirst + FCount + aOffset;
  end;
  if (Result < FFirst) or (Result > FFirst + FCount) then
    raise EReadError.Create('Cannot seek outside allocated window.');
  FHere := Result;
end;

function TWindowedStream.GetSize: Int64;
begin
  Result := FCount;
end;

procedure TWindowedStream.SetSize(const NewSize: Int64);
begin
  if NewSize <> FCount then
    raise EWriteError.Create('Cannot resize a windowed stream.');
end;

{ --- TStreamHelper --- }

function TStreamHelper.ReadWordLE: Word;
begin
  Result := LEtoN(ReadWord);
end;

function TStreamHelper.ReadDWordLE: DWord;
begin
  Result := LEtoN(ReadDWord);
end;

function TStreamHelper.ReadQWordLE: QWord;
begin
  Result := LEtoN(ReadQWord);
end;

procedure TStreamHelper.WriteWordLE(w: Word);
begin
  WriteWord(NtoLE(w));
end;

procedure TStreamHelper.WriteDWordLE(dw: DWord);
begin
  WriteDWord(NtoLE(dw));
end;

procedure TStreamHelper.WriteQWordLE(dq: QWord);
begin
  WriteQWord(NtoLE(dq));
end;

function TStreamHelper.ReadWordBE: Word;
begin
  Result := BEtoN(ReadWord);
end;

function TStreamHelper.ReadDWordBE: DWord;
begin
  Result := BEtoN(ReadDWord);
end;

function TStreamHelper.ReadQWordBE: QWord;
begin
  Result := BEtoN(ReadQWord);
end;

procedure TStreamHelper.WriteWordBE(w: Word);
begin
  WriteWord(NtoBE(w));
end;

procedure TStreamHelper.WriteDWordBE(dw: DWord);
begin
  WriteDWord(NtoBE(dw));
end;

procedure TStreamHelper.WriteQWordBE(dq: QWord);
begin
  WriteQWord(NtoBE(dq));
end;

function TStreamHelper.ReadSingle: Single;
begin
  ReadBuffer(Result, SizeOf(Result));
end;

function TStreamHelper.ReadDouble: Double;
begin
  ReadBuffer(Result, SizeOf(Result));
end;

procedure TStreamHelper.WriteSingle(s: Single);
begin
  WriteBuffer(s, SizeOf(s));
end;

procedure TStreamHelper.WriteDouble(d: Double);
begin
  WriteBuffer(d, SizeOf(d));
end;

end.
