{ SPDX-License-Identifier: Zlib }
unit csvreadwrite;
{ Comma-separated values, cell by cell, by the interface of fcl-base. Quotes may
  begin and end anywhere in a cell; a line end inside them becomes LineEnding.
  feature-p-xml-units }
{$mode objfpc}{$H+}
interface

uses Classes, SysUtils;

type
  TCSVChar = Char;
  TCSVByteOrderMark = (bomNone, bomUTF8, bomUTF16LE, bomUTF16BE);

  TCSVHandler = class(TPersistent)
  protected
    FDelimiter, FQuoteChar: TCSVChar;
    FLineEnding: string;
    FIgnoreOuterWhitespace, FQuoteOuterWhitespace, FEqualColCountPerRow: Boolean;
  public
    constructor Create; virtual;
    procedure Assign(ASource: TPersistent); override;
    procedure AssignCSVProperties(ASource: TCSVHandler);
    property Delimiter: TCSVChar read FDelimiter write FDelimiter;
    property QuoteChar: TCSVChar read FQuoteChar write FQuoteChar;
    property LineEnding: string read FLineEnding write FLineEnding;
    property IgnoreOuterWhitespace: Boolean read FIgnoreOuterWhitespace write FIgnoreOuterWhitespace;
    property QuoteOuterWhitespace: Boolean read FQuoteOuterWhitespace write FQuoteOuterWhitespace;
    property EqualColCountPerRow: Boolean read FEqualColCountPerRow write FEqualColCountPerRow;
  end;

  TCSVParser = class(TCSVHandler)
  private
    FFreeStream, FDetectBOM: Boolean;
    FSource: TStream;
    FOwnSource: TStringStream;
    FBOM: TCSVByteOrderMark;
    FBuf: string;                  { what is read ahead of the source }
    FPos, FLen: Integer;
    FStarted, FAfterDelim: Boolean;
    FRow, FCol, FMaxCol: Integer;
    FCell: string;
    function Peek(out c: Char): Boolean;
    function SkipLineEnd: Boolean;
    procedure ReadCell;
  public
    destructor Destroy; override;
    procedure SetSource(AStream: TStream); overload;
    procedure SetSource(const AString: string); overload;
    procedure ResetParser;
    function ParseNextCell: Boolean;
    property CurrentRow: Integer read FRow;
    property CurrentCol: Integer read FCol;
    property CurrentCellText: string read FCell;
    property MaxColCount: Integer read FMaxCol;
    property FreeStream: Boolean read FFreeStream write FFreeStream;
    property BOM: TCSVByteOrderMark read FBOM;
    property DetectBOM: Boolean read FDetectBOM write FDetectBOM default False;
  end;

  TCSVBuilder = class(TCSVHandler)
  private
    FOutput: TStream;
    FDefaultOutput: TMemoryStream;
    FInRow: Boolean;
    function GetDefaultOutputAsString: string;
  protected
    procedure AppendStringToStream(const AString: string; AStream: TStream);
    function QuoteCSVString(const AValue: string): string;
  public
    constructor Create; override;
    destructor Destroy; override;
    procedure SetOutput(AStream: TStream);
    procedure ResetBuilder;
    procedure AppendCell(const AValue: string);
    procedure AppendRow;
    property DefaultOutput: TMemoryStream read FDefaultOutput;
    property DefaultOutputAsString: string read GetDefaultOutputAsString;
  end;

function ChangeLineEndings(const AString, ALineEnding: string): string;

implementation

const
  White = [' ', #9];

function ChangeLineEndings(const AString, ALineEnding: string): string;
var i, st: Integer;
begin
  Result := '';
  st := 1;
  i := 1;
  while i <= Length(AString) do
  begin
    if AString[i] in [#10, #13] then
    begin
      Result := Result + Copy(AString, st, i - st) + ALineEnding;
      if (AString[i] = #13) and (i < Length(AString)) and (AString[i + 1] = #10) then Inc(i);
      st := i + 1;
    end;
    Inc(i);
  end;
  Result := Result + Copy(AString, st, MaxInt);
end;

constructor TCSVHandler.Create;
begin
  inherited Create;
  FDelimiter := ',';
  FQuoteChar := '"';
  FLineEnding := System.LineEnding;
  FEqualColCountPerRow := True;
end;

procedure TCSVHandler.Assign(ASource: TPersistent);
begin
  if ASource is TCSVHandler then AssignCSVProperties(TCSVHandler(ASource))
  else inherited Assign(ASource);
end;

procedure TCSVHandler.AssignCSVProperties(ASource: TCSVHandler);
begin
  FDelimiter := ASource.FDelimiter;
  FQuoteChar := ASource.FQuoteChar;
  FLineEnding := ASource.FLineEnding;
  FIgnoreOuterWhitespace := ASource.FIgnoreOuterWhitespace;
  FQuoteOuterWhitespace := ASource.FQuoteOuterWhitespace;
  FEqualColCountPerRow := ASource.FEqualColCountPerRow;
end;

{ --- the parser --- }

destructor TCSVParser.Destroy;
begin
  if FFreeStream and (FSource <> FOwnSource) then FSource.Free;
  FOwnSource.Free;
  inherited Destroy;
end;

procedure TCSVParser.SetSource(AStream: TStream);
begin
  if FFreeStream and (FSource <> FOwnSource) and (FSource <> AStream) then FSource.Free;
  FSource := AStream;
  ResetParser;
end;

procedure TCSVParser.SetSource(const AString: string);
var s: TStringStream;
begin
  s := TStringStream.Create(AString);
  SetSource(s);
  FOwnSource.Free;
  FOwnSource := s;
end;

procedure TCSVParser.ResetParser;
var n: Integer; b: string;
begin
  FCell := '';
  FRow := 0;
  FCol := -1;
  FMaxCol := 0;
  FStarted := False;
  FAfterDelim := False;
  FPos := 1;
  FLen := 0;
  FBOM := bomNone;
  if FSource = nil then Exit;
  FSource.Seek(Int64(0), soBeginning);
  if not FDetectBOM then Exit;
  SetLength(b, 3);
  n := FSource.Read(b[1], 3);
  if (n = 3) and (b = #$EF#$BB#$BF) then begin FBOM := bomUTF8; Exit; end;
  if (n >= 2) and (b[1] = #$FF) and (b[2] = #$FE) then FBOM := bomUTF16LE
  else if (n >= 2) and (b[1] = #$FE) and (b[2] = #$FF) then FBOM := bomUTF16BE;
  if FBOM <> bomNone then FSource.Position := 2 else FSource.Position := 0;
end;

function TCSVParser.Peek(out c: Char): Boolean;
begin
  if (FPos > FLen) and (FSource <> nil) then
  begin
    if FBuf = '' then SetLength(FBuf, 4096);
    FLen := FSource.Read(FBuf[1], 4096);
    FPos := 1;
  end;
  Result := FPos <= FLen;
  if Result then c := FBuf[FPos] else c := #0;
end;

function TCSVParser.SkipLineEnd: Boolean;
var c: Char;
begin
  Result := Peek(c) and (c in [#10, #13]);
  if not Result then Exit;
  Inc(FPos);
  if (c = #13) and Peek(c) and (c = #10) then Inc(FPos);
end;

procedure TCSVParser.ReadCell;
var c: Char; inQ: Boolean; blanks: string;
begin
  FCell := '';
  blanks := '';
  if FIgnoreOuterWhitespace then
    while Peek(c) and (c in White) and (c <> FDelimiter) do Inc(FPos);
  inQ := False;
  while Peek(c) do
  begin
    if inQ then
    begin
      if c = FQuoteChar then
      begin
        Inc(FPos);
        if Peek(c) and (c = FQuoteChar) then begin FCell := FCell + c; Inc(FPos); end
        else inQ := False;
      end
      else if c in [#10, #13] then
      begin
        SkipLineEnd;
        FCell := FCell + FLineEnding;
      end
      else
      begin
        FCell := FCell + c;
        Inc(FPos);
      end;
      Continue;
    end;
    if (c = FDelimiter) or (c in [#10, #13]) then Break;
    Inc(FPos);
    { blanks count once something follows them }
    if (c in White) and FIgnoreOuterWhitespace then
      blanks := blanks + c
    else
    begin
      FCell := FCell + blanks;
      blanks := '';
      if c = FQuoteChar then inQ := True else FCell := FCell + c;
    end;
  end;
end;

function TCSVParser.ParseNextCell: Boolean;
var c: Char;
begin
  Result := False;
  if not FAfterDelim then
  begin
    { at the start, or where a row ends }
    if FStarted then
    begin
      if not SkipLineEnd then Exit;
      if not Peek(c) then Exit;
      Inc(FRow);
      FCol := -1;
    end
    else if not Peek(c) then
      Exit
    else if c in [#10, #13] then
    begin
      { a first line without anything: a row, if another follows }
      SkipLineEnd;
      if not Peek(c) then begin FPos := FLen + 1; FStarted := True; Exit; end;
      FStarted := True;
      Dec(FPos);
      FBuf[FPos] := #10;
      FCell := '';
      FCol := 0;
      if FMaxCol < 1 then FMaxCol := 1;
      Result := True;
      Exit;
    end;
  end;
  FStarted := True;
  FAfterDelim := False;
  ReadCell;
  if Peek(c) and (c = FDelimiter) then
  begin
    Inc(FPos);
    FAfterDelim := True;
  end;
  Inc(FCol);
  if FCol + 1 > FMaxCol then FMaxCol := FCol + 1;
  Result := True;
end;

{ --- the builder --- }

constructor TCSVBuilder.Create;
begin
  inherited Create;
  FDefaultOutput := TMemoryStream.Create;
  FOutput := FDefaultOutput;
end;

destructor TCSVBuilder.Destroy;
begin
  FDefaultOutput.Free;
  inherited Destroy;
end;

procedure TCSVBuilder.SetOutput(AStream: TStream);
begin
  if AStream <> nil then FOutput := AStream else FOutput := FDefaultOutput;
  ResetBuilder;
end;

procedure TCSVBuilder.ResetBuilder;
begin
  FInRow := False;
  if FOutput = FDefaultOutput then FDefaultOutput.Clear;
end;

function TCSVBuilder.GetDefaultOutputAsString: string;
begin
  SetLength(Result, FDefaultOutput.Size);
  if Result <> '' then Move(FDefaultOutput.Memory^, Result[1], Length(Result));
end;

procedure TCSVBuilder.AppendStringToStream(const AString: string; AStream: TStream);
begin
  if AString <> '' then AStream.WriteBuffer(AString[1], Length(AString));
end;

function TCSVBuilder.QuoteCSVString(const AValue: string): string;
var i: Integer; need: Boolean; q: string;
begin
  Result := AValue;
  if Result = '' then Exit;
  need := FQuoteOuterWhitespace and ((Result[1] in White) or (Result[Length(Result)] in White));
  for i := 1 to Length(Result) do
    if (Result[i] = FDelimiter) or (Result[i] = FQuoteChar) or (Result[i] in [#10, #13]) then need := True;
  if not need then Exit;
  q := FQuoteChar;
  Result := q + StringReplace(ChangeLineEndings(Result, FLineEnding), q, q + q, [rfReplaceAll]) + q;
end;

procedure TCSVBuilder.AppendCell(const AValue: string);
begin
  if FInRow then AppendStringToStream(FDelimiter, FOutput);
  FInRow := True;
  AppendStringToStream(QuoteCSVString(AValue), FOutput);
end;

procedure TCSVBuilder.AppendRow;
begin
  AppendStringToStream(FLineEnding, FOutput);
  FInRow := False;
end;

end.
