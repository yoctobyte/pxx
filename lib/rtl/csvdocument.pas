{ SPDX-License-Identifier: Zlib }
unit csvdocument;
{ A table of comma-separated values in memory, by the interface of fcl-base.
  A cell that is not there reads as '', and writing one makes it.
  feature-p-xml-units }
{$mode objfpc}{$H+}
interface

uses Classes, SysUtils, csvreadwrite;

type
  TCSVChar = csvreadwrite.TCSVChar;
  TCSVParser = csvreadwrite.TCSVParser;
  TCSVBuilder = csvreadwrite.TCSVBuilder;

  TCSVDocument = class(TCSVHandler)
  private
    FRows: array of array of string;
    FCount: Integer;
    procedure Grow(ACount: Integer);
    procedure NeedRow(ARow: Integer);
    function GetCell(ACol, ARow: Integer): string;
    procedure SetCell(ACol, ARow: Integer; const AValue: string);
    function GetCSVText: string;
    procedure SetCSVText(const AValue: string);
    function GetColCount(ARow: Integer): Integer;
    function GetMaxColCount: Integer;
    procedure Load(p: TCSVParser);
  public
    procedure LoadFromFile(const AFilename: string); overload;
    procedure LoadFromFile(const AFilename: string; ABufferSize: Integer); overload;
    procedure LoadFromStream(AStream: TStream);
    procedure SaveToFile(const AFilename: string);
    procedure SaveToStream(AStream: TStream);
    procedure AddRow(const AFirstCell: string = '');
    procedure AddCell(ARow: Integer; const AValue: string = '');
    procedure InsertRow(ARow: Integer; const AFirstCell: string = '');
    procedure InsertCell(ACol, ARow: Integer; const AValue: string = '');
    procedure RemoveRow(ARow: Integer);
    procedure RemoveCell(ACol, ARow: Integer);
    function HasRow(ARow: Integer): Boolean;
    function HasCell(ACol, ARow: Integer): Boolean;
    function IndexOfCol(const AString: string; ARow: Integer): Integer;
    function IndexOfRow(const AString: string; ACol: Integer): Integer;
    procedure Clear;
    procedure CloneRow(ARow, AInsertPos: Integer);
    procedure ExchangeRows(ARow1, ARow2: Integer);
    procedure UnifyEmbeddedLineEndings;
    procedure RemoveTrailingEmptyCells;
    property Cells[ACol, ARow: Integer]: string read GetCell write SetCell; default;
    property RowCount: Integer read FCount;
    property ColCount[ARow: Integer]: Integer read GetColCount;
    property MaxColCount: Integer read GetMaxColCount;
    property CSVText: string read GetCSVText write SetCSVText;
  end;

implementation

procedure TCSVDocument.Grow(ACount: Integer);
begin
  if ACount > Length(FRows) then SetLength(FRows, ACount + ACount div 2 + 8);
end;

procedure TCSVDocument.NeedRow(ARow: Integer);
begin
  if ARow < 0 then raise EListError.CreateFmt('List index (%d) out of bounds', [ARow]);
  Grow(ARow + 1);
  if FCount <= ARow then FCount := ARow + 1;
end;

function TCSVDocument.HasRow(ARow: Integer): Boolean;
begin
  Result := (ARow >= 0) and (ARow < FCount);
end;

function TCSVDocument.HasCell(ACol, ARow: Integer): Boolean;
begin
  Result := HasRow(ARow) and (ACol >= 0) and (ACol < Length(FRows[ARow]));
end;

function TCSVDocument.GetCell(ACol, ARow: Integer): string;
begin
  if HasCell(ACol, ARow) then Result := FRows[ARow][ACol] else Result := '';
end;

procedure TCSVDocument.SetCell(ACol, ARow: Integer; const AValue: string);
begin
  NeedRow(ARow);
  if ACol < 0 then raise EListError.CreateFmt('List index (%d) out of bounds', [ACol]);
  if ACol >= Length(FRows[ARow]) then SetLength(FRows[ARow], ACol + 1);
  FRows[ARow][ACol] := AValue;
end;

function TCSVDocument.GetColCount(ARow: Integer): Integer;
begin
  if HasRow(ARow) then Result := Length(FRows[ARow]) else Result := 0;
end;

function TCSVDocument.GetMaxColCount: Integer;
var i: Integer;
begin
  Result := 0;
  for i := 0 to FCount - 1 do
    if Length(FRows[i]) > Result then Result := Length(FRows[i]);
end;

procedure TCSVDocument.Clear;
begin
  SetLength(FRows, 0);
  FCount := 0;
end;

procedure TCSVDocument.Load(p: TCSVParser);
var i, m: Integer;
begin
  Clear;
  while p.ParseNextCell do SetCell(p.CurrentCol, p.CurrentRow, p.CurrentCellText);
  if FEqualColCountPerRow then
  begin
    m := MaxColCount;
    for i := 0 to FCount - 1 do SetLength(FRows[i], m);
  end;
end;

procedure TCSVDocument.LoadFromStream(AStream: TStream);
var p: TCSVParser;
begin
  p := TCSVParser.Create;
  try
    p.AssignCSVProperties(Self);
    p.SetSource(AStream);
    Load(p);
  finally
    p.Free;
  end;
end;

procedure TCSVDocument.LoadFromFile(const AFilename: string);
var f: TFileStream;
begin
  f := TFileStream.Create(AFilename, fmOpenRead or fmShareDenyWrite);
  try
    LoadFromStream(f);
  finally
    f.Free;
  end;
end;

procedure TCSVDocument.LoadFromFile(const AFilename: string; ABufferSize: Integer);
begin
  LoadFromFile(AFilename);         { the parser reads in blocks anyway }
end;

procedure TCSVDocument.SetCSVText(const AValue: string);
var p: TCSVParser;
begin
  p := TCSVParser.Create;
  try
    p.AssignCSVProperties(Self);
    p.SetSource(AValue);
    Load(p);
  finally
    p.Free;
  end;
end;

procedure TCSVDocument.SaveToStream(AStream: TStream);
var b: TCSVBuilder; r, c, m: Integer;
begin
  b := TCSVBuilder.Create;
  try
    b.AssignCSVProperties(Self);
    b.SetOutput(AStream);
    m := MaxColCount;
    for r := 0 to FCount - 1 do
    begin
      for c := 0 to High(FRows[r]) do b.AppendCell(FRows[r][c]);
      if FEqualColCountPerRow then
        for c := Length(FRows[r]) to m - 1 do b.AppendCell('');
      b.AppendRow;
    end;
  finally
    b.Free;
  end;
end;

procedure TCSVDocument.SaveToFile(const AFilename: string);
var f: TFileStream;
begin
  f := TFileStream.Create(AFilename, fmCreate);
  try
    SaveToStream(f);
  finally
    f.Free;
  end;
end;

function TCSVDocument.GetCSVText: string;
var s: TStringStream;
begin
  s := TStringStream.Create('');
  try
    SaveToStream(s);
    Result := s.DataString;
  finally
    s.Free;
  end;
end;

{ --- rows and cells --- }

procedure TCSVDocument.InsertRow(ARow: Integer; const AFirstCell: string);
var i: Integer;
begin
  if not HasRow(ARow) then
    NeedRow(ARow)
  else
  begin
    Grow(FCount + 1);
    for i := FCount downto ARow + 1 do FRows[i] := FRows[i - 1];
    Inc(FCount);
    FRows[ARow] := nil;
  end;
  if AFirstCell <> '' then SetCell(0, ARow, AFirstCell);
end;

procedure TCSVDocument.AddRow(const AFirstCell: string);
begin
  InsertRow(FCount, AFirstCell);
end;

procedure TCSVDocument.AddCell(ARow: Integer; const AValue: string);
begin
  SetCell(ColCount[ARow], ARow, AValue);
end;

procedure TCSVDocument.InsertCell(ACol, ARow: Integer; const AValue: string);
var i: Integer;
begin
  if HasCell(ACol, ARow) then
  begin
    SetLength(FRows[ARow], Length(FRows[ARow]) + 1);
    for i := High(FRows[ARow]) downto ACol + 1 do FRows[ARow][i] := FRows[ARow][i - 1];
  end;
  SetCell(ACol, ARow, AValue);
end;

procedure TCSVDocument.RemoveRow(ARow: Integer);
var i: Integer;
begin
  if not HasRow(ARow) then Exit;
  for i := ARow to FCount - 2 do FRows[i] := FRows[i + 1];
  Dec(FCount);
  FRows[FCount] := nil;
end;

procedure TCSVDocument.RemoveCell(ACol, ARow: Integer);
var i: Integer;
begin
  if not HasCell(ACol, ARow) then Exit;
  for i := ACol to High(FRows[ARow]) - 1 do FRows[ARow][i] := FRows[ARow][i + 1];
  SetLength(FRows[ARow], Length(FRows[ARow]) - 1);
end;

function TCSVDocument.IndexOfCol(const AString: string; ARow: Integer): Integer;
begin
  for Result := 0 to ColCount[ARow] - 1 do
    if FRows[ARow][Result] = AString then Exit;
  Result := -1;
end;

function TCSVDocument.IndexOfRow(const AString: string; ACol: Integer): Integer;
begin
  for Result := 0 to FCount - 1 do
    if HasCell(ACol, Result) and (FRows[Result][ACol] = AString) then Exit;
  Result := -1;
end;

procedure TCSVDocument.CloneRow(ARow, AInsertPos: Integer);
var i, n: Integer; t: array of string;
begin
  if not HasRow(ARow) then Exit;
  n := Length(FRows[ARow]);
  SetLength(t, n);
  for i := 0 to n - 1 do t[i] := FRows[ARow][i];
  InsertRow(AInsertPos);
  for i := 0 to n - 1 do SetCell(i, AInsertPos, t[i]);
end;

procedure TCSVDocument.ExchangeRows(ARow1, ARow2: Integer);
var t: array of string; i: Integer;
begin
  if not HasRow(ARow1) or not HasRow(ARow2) or (ARow1 = ARow2) then Exit;
  SetLength(t, Length(FRows[ARow1]));
  for i := 0 to High(t) do t[i] := FRows[ARow1][i];
  FRows[ARow1] := FRows[ARow2];
  FRows[ARow2] := nil;
  SetLength(FRows[ARow2], Length(t));
  for i := 0 to High(t) do FRows[ARow2][i] := t[i];
end;

procedure TCSVDocument.UnifyEmbeddedLineEndings;
var r, c: Integer;
begin
  for r := 0 to FCount - 1 do
    for c := 0 to High(FRows[r]) do FRows[r][c] := ChangeLineEndings(FRows[r][c], FLineEnding);
end;

procedure TCSVDocument.RemoveTrailingEmptyCells;
var r, n: Integer;
begin
  for r := 0 to FCount - 1 do
  begin
    n := Length(FRows[r]);
    while (n > 1) and (FRows[r][n - 1] = '') do Dec(n);   { one stays }
    SetLength(FRows[r], n);
  end;
end;

end.
