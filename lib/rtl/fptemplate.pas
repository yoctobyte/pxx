{ SPDX-License-Identifier: Zlib }
unit fptemplate;
{ Text with tags to fill in, by the interface of fcl-base. feature-p-xml-units }
{$mode objfpc}{$H+}
interface

uses SysUtils, Classes;

const
  DefaultParseDepth = 100;
  MaxDelimLength = 5;

type
  TParseDelimiter = string[MaxDelimLength];

var
  DefaultStartDelimiter: TParseDelimiter = '{';
  DefaultEndDelimiter: TParseDelimiter = '}';
  DefaultParamStartDelimiter: TParseDelimiter = '[-';
  DefaultParamEndDelimiter: TParseDelimiter = '-]';
  DefaultParamValueSeparator: TParseDelimiter = '=';

type
  TGetParamEvent = procedure(Sender: TObject; const ParamName: string; out AValue: string) of object;
  TReplaceTagEvent = procedure(Sender: TObject; const TagString: string; TagParams: TStringList; out ReplaceText: string) of object;

  ETemplateParser = class(Exception);

  TTemplateParser = class(TObject)
  private
    FLevel: Integer;
    FDelim: array[1..5] of TParseDelimiter;
    FAllowTagParams, FRecursive: Boolean;
    FValues: TStringList;
    FOnGetParam: TGetParamEvent;
    FOnReplaceTag: TReplaceTagEvent;
    function GetDelimiter(Index: Integer): TParseDelimiter;
    procedure SetDelimiter(Index: Integer; const AValue: TParseDelimiter);
    function GetNameByIndex(index: Integer): string;
    function GetValue(Key: string): string;
    function GetValueByIndex(index: Integer): string;
    function GetValueCount: Integer;
    procedure SetValue(Key: string; const AValue: string);
    function Expand(const Src: string): string;
  public
    constructor Create;
    destructor Destroy; override;
    procedure Clear;
    function ReplaceTag(const Key: string; TagParams: TStringList; out ReplaceWith: string): Boolean;
    function GetParam(const Key: string; out AValue: string): Boolean;
    procedure GetTagParams(var TagName: string; var TagParams: TStringList);
    function ParseString(Src: string): string;
    function ParseStream(Src: TStream; Dest: TStream): Integer;
    procedure ParseStrings(Src: TStrings; Dest: TStrings);
    procedure ParseFiles(const Src, Dest: string);
    property OnGetParam: TGetParamEvent read FOnGetParam write FOnGetParam;
    property OnReplaceTag: TReplaceTagEvent read FOnReplaceTag write FOnReplaceTag;
    property StartDelimiter: TParseDelimiter index 1 read GetDelimiter write SetDelimiter;
    property EndDelimiter: TParseDelimiter index 2 read GetDelimiter write SetDelimiter;
    property ParamStartDelimiter: TParseDelimiter index 3 read GetDelimiter write SetDelimiter;
    property ParamEndDelimiter: TParseDelimiter index 4 read GetDelimiter write SetDelimiter;
    property ParamValueSeparator: TParseDelimiter index 5 read GetDelimiter write SetDelimiter;
    property Values[Key: string]: string read GetValue write SetValue;
    property ValuesByIndex[index: Integer]: string read GetValueByIndex;
    property NamesByIndex[index: Integer]: string read GetNameByIndex;
    property ValueCount: Integer read GetValueCount;
    property Recursive: Boolean read FRecursive write FRecursive;
    property AllowTagParams: Boolean read FAllowTagParams write FAllowTagParams;
  end;

  TFPCustomTemplate = class(TPersistent)
  private
    FEndDelimiter, FStartDelimiter: TParseDelimiter;
    FParamStartDelimiter, FParamEndDelimiter, FParamValueSeparator: TParseDelimiter;
    FFileName, FTemplate: string;
    FOnGetParam: TGetParamEvent;
    FOnReplaceTag: TReplaceTagEvent;
    FAllowTagParams: Boolean;
  protected
    procedure GetParam(Sender: TObject; const ParamName: string; out AValue: string); virtual;
    procedure ReplaceTag(Sender: TObject; const TagName: string; TagParams: TStringList; out AValue: string); virtual;
    function CreateParser: TTemplateParser; virtual;
  public
    function HasContent: Boolean;
    function GetContent: string;
    procedure Assign(Source: TPersistent); override;
    property StartDelimiter: TParseDelimiter read FStartDelimiter write FStartDelimiter;
    property EndDelimiter: TParseDelimiter read FEndDelimiter write FEndDelimiter;
    property ParamStartDelimiter: TParseDelimiter read FParamStartDelimiter write FParamStartDelimiter;
    property ParamEndDelimiter: TParseDelimiter read FParamEndDelimiter write FParamEndDelimiter;
    property ParamValueSeparator: TParseDelimiter read FParamValueSeparator write FParamValueSeparator;
    property FileName: string read FFileName write FFileName;
    property Template: string read FTemplate write FTemplate;
    property OnGetParam: TGetParamEvent read FOnGetParam write FOnGetParam;
    property OnReplaceTag: TReplaceTagEvent read FOnReplaceTag write FOnReplaceTag;
    property AllowTagParams: Boolean read FAllowTagParams write FAllowTagParams;
  end;

  TFPTemplate = class(TFPCustomTemplate)
  published
    property FileName;
    property Template;
    property AllowTagParams;
    property OnReplaceTag;
    property StartDelimiter;
    property EndDelimiter;
    property ParamStartDelimiter;
    property ParamEndDelimiter;
    property ParamValueSeparator;
    property OnGetParam;
  end;

var
  MaxParseDepth: Integer = DefaultParseDepth;

implementation

resourcestring
  SErrParseDepthExceeded = 'Maximum parse level (%d) exceeded.';
  SErrNoEmptyDelimiters = 'Delimiters cannot be empty';

{ the first place of d in s from i on, 0 without one }
function Find(const d, s: string; i: Integer): Integer;
var k: Integer;
begin
  while i + Length(d) - 1 <= Length(s) do
  begin
    k := 1;
    while (k <= Length(d)) and (s[i + k - 1] = d[k]) do Inc(k);
    if k > Length(d) then begin Result := i; Exit; end;
    Inc(i);
  end;
  Result := 0;
end;

constructor TTemplateParser.Create;
begin
  inherited Create;
  FDelim[1] := DefaultStartDelimiter;
  FDelim[2] := DefaultEndDelimiter;
  FDelim[3] := DefaultParamStartDelimiter;
  FDelim[4] := DefaultParamEndDelimiter;
  FDelim[5] := DefaultParamValueSeparator;
  FValues := TStringList.Create;
  FValues.Sorted := True;
end;

destructor TTemplateParser.Destroy;
begin
  FValues.Free;
  inherited Destroy;
end;

procedure TTemplateParser.Clear;
begin
  FValues.Clear;
end;

function TTemplateParser.GetDelimiter(Index: Integer): TParseDelimiter;
begin
  Result := FDelim[Index];
end;

procedure TTemplateParser.SetDelimiter(Index: Integer; const AValue: TParseDelimiter);
begin
  if AValue = '' then raise ETemplateParser.Create(SErrNoEmptyDelimiters);
  FDelim[Index] := AValue;
end;

function TTemplateParser.GetValueCount: Integer;
begin
  Result := FValues.Count;
end;

function TTemplateParser.GetNameByIndex(index: Integer): string;
begin
  Result := FValues.Names[index];
end;

function TTemplateParser.GetValueByIndex(index: Integer): string;
begin
  Result := FValues.ValueFromIndex[index];
end;

function TTemplateParser.GetValue(Key: string): string;
begin
  Result := FValues.Values[Key];
end;

procedure TTemplateParser.SetValue(Key: string; const AValue: string);
var i: Integer;
begin
  i := FValues.IndexOfName(Key);
  if i >= 0 then FValues.Delete(i);
  if AValue <> '' then FValues.Add(Key + '=' + AValue);
end;

function TTemplateParser.GetParam(const Key: string; out AValue: string): Boolean;
var i: Integer;
begin
  AValue := '';
  i := FValues.IndexOfName(Key);
  Result := i >= 0;
  if Result then
    AValue := FValues.ValueFromIndex[i]
  else if Assigned(FOnGetParam) then
  begin
    FOnGetParam(Self, Key, AValue);
    Result := True;
  end;
  if Result and FRecursive then AValue := Expand(AValue);
end;

function TTemplateParser.ReplaceTag(const Key: string; TagParams: TStringList; out ReplaceWith: string): Boolean;
begin
  ReplaceWith := '';
  Result := Assigned(FOnReplaceTag);
  if Result then FOnReplaceTag(Self, Key, TagParams, ReplaceWith);
end;

{ the name before the first parameter; each parameter as name=value }
procedure TTemplateParser.GetTagParams(var TagName: string; var TagParams: TStringList);
var s, x: string; a, b, k: Integer;
begin
  s := Trim(TagName);
  a := Find(FDelim[3], s, 1);
  if a = 0 then begin TagName := s; Exit; end;
  TagName := Trim(Copy(s, 1, a - 1));
  while a > 0 do
  begin
    a := a + Length(FDelim[3]);
    { the end is looked for behind the separator, which may hold a part of it }
    k := Find(FDelim[5], s, a);
    b := Find(FDelim[4], s, a);
    if (k > 0) and (b >= k) then b := Find(FDelim[4], s, k + Length(FDelim[5]));
    if b = 0 then Exit;
    if (k > 0) and (k < b) then
      x := Trim(Copy(s, a, k - a)) + '=' + Copy(s, k + Length(FDelim[5]), b - k - Length(FDelim[5]))
    else
      x := Trim(Copy(s, a, b - a));
    TagParams.Add(x);
    a := Find(FDelim[3], s, b + Length(FDelim[4]));
  end;
end;

function TTemplateParser.Expand(const Src: string): string;
var i, a, b: Integer; n, v: string; p: TStringList;
begin
  Inc(FLevel);
  try
    if FLevel > MaxParseDepth then
      raise ETemplateParser.CreateFmt(SErrParseDepthExceeded, [MaxParseDepth]);
    Result := '';
    i := 1;
    while True do
    begin
      a := Find(FDelim[1], Src, i);
      if a > 0 then b := Find(FDelim[2], Src, a + Length(FDelim[1])) else b := 0;
      if b = 0 then Break;
      Result := Result + Copy(Src, i, a - i);
      n := Copy(Src, a + Length(FDelim[1]), b - a - Length(FDelim[1]));
      if FAllowTagParams then
      begin
        p := TStringList.Create;
        try
          GetTagParams(n, p);
          ReplaceTag(n, p, v);
        finally
          p.Free;
        end;
      end
      else
        GetParam(n, v);
      Result := Result + v;
      i := b + Length(FDelim[2]);
    end;
    Result := Result + Copy(Src, i, MaxInt);
  finally
    Dec(FLevel);
  end;
end;

function TTemplateParser.ParseString(Src: string): string;
begin
  FLevel := 0;
  Result := Expand(Src);
end;

function TTemplateParser.ParseStream(Src: TStream; Dest: TStream): Integer;
var s: string; n: Int64;
begin
  n := Src.Size - Src.Position;
  SetLength(s, n);
  if n > 0 then Src.ReadBuffer(s[1], n);
  s := ParseString(s);
  Result := Length(s);
  if Result > 0 then Dest.WriteBuffer(s[1], Result);
end;

procedure TTemplateParser.ParseStrings(Src: TStrings; Dest: TStrings);
var i: Integer;
begin
  for i := 0 to Src.Count - 1 do Dest.Add(ParseString(Src[i]));
end;

procedure TTemplateParser.ParseFiles(const Src, Dest: string);
var a, b: TFileStream;
begin
  a := TFileStream.Create(Src, fmOpenRead or fmShareDenyWrite);
  try
    b := TFileStream.Create(Dest, fmCreate);
    try
      ParseStream(a, b);
    finally
      b.Free;
    end;
  finally
    a.Free;
  end;
end;

{ --- TFPCustomTemplate --- }

procedure TFPCustomTemplate.GetParam(Sender: TObject; const ParamName: string; out AValue: string);
begin
  AValue := '';
  if Assigned(FOnGetParam) then FOnGetParam(Self, ParamName, AValue);
end;

procedure TFPCustomTemplate.ReplaceTag(Sender: TObject; const TagName: string; TagParams: TStringList; out AValue: string);
begin
  AValue := '';
  if Assigned(FOnReplaceTag) then FOnReplaceTag(Self, TagName, TagParams, AValue);
end;

function TFPCustomTemplate.CreateParser: TTemplateParser;
begin
  Result := TTemplateParser.Create;
  if FStartDelimiter <> '' then Result.StartDelimiter := FStartDelimiter;
  if FEndDelimiter <> '' then Result.EndDelimiter := FEndDelimiter;
  if FParamStartDelimiter <> '' then Result.ParamStartDelimiter := FParamStartDelimiter;
  if FParamEndDelimiter <> '' then Result.ParamEndDelimiter := FParamEndDelimiter;
  if FParamValueSeparator <> '' then Result.ParamValueSeparator := FParamValueSeparator;
  Result.OnGetParam := @GetParam;
  Result.OnReplaceTag := @ReplaceTag;
  Result.AllowTagParams := FAllowTagParams;
end;

function TFPCustomTemplate.HasContent: Boolean;
begin
  Result := (FTemplate <> '') or (FFileName <> '');
end;

function TFPCustomTemplate.GetContent: string;
var p: TTemplateParser; f: TFileStream; s: string;
begin
  s := FTemplate;
  if s = '' then
  begin
    if FFileName = '' then begin Result := ''; Exit; end;
    f := TFileStream.Create(FFileName, fmOpenRead or fmShareDenyWrite);
    try
      SetLength(s, f.Size);
      if s <> '' then f.ReadBuffer(s[1], Length(s));
    finally
      f.Free;
    end;
  end;
  p := CreateParser;
  try
    Result := p.ParseString(s);
  finally
    p.Free;
  end;
end;

procedure TFPCustomTemplate.Assign(Source: TPersistent);
var t: TFPCustomTemplate;
begin
  if not (Source is TFPCustomTemplate) then begin inherited Assign(Source); Exit; end;
  t := TFPCustomTemplate(Source);
  FEndDelimiter := t.FEndDelimiter;
  FStartDelimiter := t.FStartDelimiter;
  FParamStartDelimiter := t.FParamStartDelimiter;
  FParamEndDelimiter := t.FParamEndDelimiter;
  FParamValueSeparator := t.FParamValueSeparator;
  FFileName := t.FFileName;
  FTemplate := t.FTemplate;
  FOnGetParam := t.FOnGetParam;
  FOnReplaceTag := t.FOnReplaceTag;
  FAllowTagParams := t.FAllowTagParams;
end;

end.
