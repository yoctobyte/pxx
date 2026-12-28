{ SPDX-License-Identifier: Zlib }
unit jsonreader;
{ Reads JSON and calls a method for each part, FPC's unit. feature-p-json-units }
{$mode objfpc}{$H+}
interface

uses Classes, SysUtils, fpjson, jsonscanner;

type
  TBaseJSONReader = class(TObject)
  private
    FScanner: TJSONScanner;
    function GetOptions: TJSONOptions;
    procedure SetOptions(AValue: TJSONOptions);
    function GetO(AIndex: TJSONOption): Boolean;
    procedure SetO(AIndex: TJSONOption; AValue: Boolean);
  protected
    procedure DoError(const Msg: string);
    { one value; AtCurrent: the token at hand begins it }
    procedure DoParse(AtCurrent, AllowEOF: Boolean);
    function GetNextToken: TJSONToken;
    function CurrentTokenString: RawByteString;
    function CurrentToken: TJSONToken;
    procedure KeyValue(const AKey: TJSONStringType); virtual; abstract;
    procedure StringValue(const AValue: TJSONStringType); virtual; abstract;
    procedure NullValue; virtual; abstract;
    procedure FloatValue(const AValue: Double); virtual; abstract;
    procedure BooleanValue(const AValue: Boolean); virtual; abstract;
    procedure NumberValue(const AValue: TJSONStringType); virtual; abstract;
    procedure IntegerValue(const AValue: Integer); virtual; abstract;
    procedure Int64Value(const AValue: Int64); virtual; abstract;
    procedure QWordValue(const AValue: QWord); virtual; abstract;
    procedure StartArray; virtual; abstract;
    procedure StartObject; virtual; abstract;
    procedure EndArray; virtual; abstract;
    procedure EndObject; virtual; abstract;
    procedure ParseArray;
    procedure ParseObject;
    procedure ParseNumber;
    procedure DoExecute;
    property Scanner: TJSONScanner read FScanner;
  public
    constructor Create(Source: TStream; AUseUTF8: Boolean = True); overload;
    constructor Create(const Source: RawByteString; AUseUTF8: Boolean = True); overload;
    constructor Create(Source: TStream; AOptions: TJSONOptions); overload;
    constructor Create(const Source: RawByteString; AOptions: TJSONOptions); overload;
    destructor Destroy; override;
    property Options: TJSONOptions read GetOptions write SetOptions;
    property Strict: Boolean index joStrict read GetO write SetO;
    property UseUTF8: Boolean index joUTF8 read GetO write SetO;
  end;

  TOnJSONBoolean = procedure(Sender: TObject; const AValue: Boolean) of object;
  TOnJSONFloat = procedure(Sender: TObject; const AValue: TJSONFloat) of object;
  TOnJSONInt64 = procedure(Sender: TObject; const AValue: Int64) of object;
  TOnJSONQWord = procedure(Sender: TObject; const AValue: QWord) of object;
  TOnJSONInteger = procedure(Sender: TObject; const AValue: Integer) of object;
  TOnJSONString = procedure(Sender: TObject; const AValue: TJSONStringType) of object;
  TOnJSONKey = procedure(Sender: TObject; const AKey: TJSONStringType) of object;

  TJSONEventReader = class(TBaseJSONReader)
  private
    FOnKeyName: TOnJSONKey;
    FOnStringValue: TOnJSONString;
    FOnNullValue: TNotifyEvent;
    FOnFloatValue: TOnJSONFloat;
    FOnBooleanValue: TOnJSONBoolean;
    FOnNumberValue: TOnJSONString;
    FOnIntegerValue: TOnJSONInteger;
    FOnInt64Value: TOnJSONInt64;
    FOnQWordValue: TOnJSONQWord;
    FOnStartArray: TNotifyEvent;
    FOnStartObject: TNotifyEvent;
    FOnEndArray: TNotifyEvent;
    FOnEndObject: TNotifyEvent;
  protected
    procedure KeyValue(const AKey: TJSONStringType); override;
    procedure StringValue(const AValue: TJSONStringType); override;
    procedure NullValue; override;
    procedure FloatValue(const AValue: Double); override;
    procedure BooleanValue(const AValue: Boolean); override;
    procedure NumberValue(const AValue: TJSONStringType); override;
    procedure IntegerValue(const AValue: Integer); override;
    procedure Int64Value(const AValue: Int64); override;
    procedure QWordValue(const AValue: QWord); override;
    procedure StartArray; override;
    procedure StartObject; override;
    procedure EndArray; override;
    procedure EndObject; override;
  public
    procedure Execute;
    property OnKeyName: TOnJSONKey read FOnKeyName write FOnKeyName;
    property OnStringValue: TOnJSONString read FOnStringValue write FOnStringValue;
    property OnNullValue: TNotifyEvent read FOnNullValue write FOnNullValue;
    property OnFloatValue: TOnJSONFloat read FOnFloatValue write FOnFloatValue;
    property OnBooleanValue: TOnJSONBoolean read FOnBooleanValue write FOnBooleanValue;
    property OnNumberValue: TOnJSONString read FOnNumberValue write FOnNumberValue;
    property OnIntegerValue: TOnJSONInteger read FOnIntegerValue write FOnIntegerValue;
    property OnInt64Value: TOnJSONInt64 read FOnInt64Value write FOnInt64Value;
    property OnQWordValue: TOnJSONQWord read FOnQWordValue write FOnQWordValue;
    property OnStartArray: TNotifyEvent read FOnStartArray write FOnStartArray;
    property OnStartObject: TNotifyEvent read FOnStartObject write FOnStartObject;
    property OnEndArray: TNotifyEvent read FOnEndArray write FOnEndArray;
    property OnEndObject: TNotifyEvent read FOnEndObject write FOnEndObject;
  end;

  IJSONConsumer = interface ['{60F9D640-2A69-4AAB-8EE1-0DB6DC614D27}']
    procedure KeyName(const AKey: TJSONStringType);
    procedure StringValue(const AValue: TJSONStringType);
    procedure NullValue;
    procedure FloatValue(const AValue: Double);
    procedure BooleanValue(const AValue: Boolean);
    procedure NumberValue(const AValue: TJSONStringType);
    procedure IntegerValue(const AValue: Integer);
    procedure Int64Value(const AValue: Int64);
    procedure QWordValue(const AValue: QWord);
    procedure StartArray;
    procedure StartObject;
    procedure EndArray;
    procedure EndObject;
  end;

  TJSONConsumerReader = class(TBaseJSONReader)
  private
    FConsumer: IJSONConsumer;
  protected
    procedure KeyValue(const AKey: TJSONStringType); override;
    procedure StringValue(const AValue: TJSONStringType); override;
    procedure NullValue; override;
    procedure FloatValue(const AValue: Double); override;
    procedure BooleanValue(const AValue: Boolean); override;
    procedure NumberValue(const AValue: TJSONStringType); override;
    procedure IntegerValue(const AValue: Integer); override;
    procedure Int64Value(const AValue: Int64); override;
    procedure QWordValue(const AValue: QWord); override;
    procedure StartArray; override;
    procedure StartObject; override;
    procedure EndArray; override;
    procedure EndObject; override;
  public
    procedure Execute;
    property Consumer: IJSONConsumer read FConsumer write FConsumer;
  end;

  EJSONParser = class(EParserError);

implementation

const
  SErrUnexpectedEOF = 'Unexpected EOF encountered.';
  SErrUnexpectedToken = 'Unexpected token (%s) encountered.';
  SErrExpectedColon = 'Expected colon (:), got token "%s".';
  SErrExpectedElementName = 'Expected element name, got token "%s"';
  SExpectedCommaorBraceClose = 'Expected comma (,) or square bracket (]), got token "%s".';
  SErrInvalidNumber = 'Number is not an integer or real number: %s';
  SErrNoScanner = 'No scanner. No source specified ?';
  SErrorAt = 'Error at line %d, Pos %d: ';
  SErrGarbageFound = 'Expected EOF, but got %s';

constructor TBaseJSONReader.Create(Source: TStream; AUseUTF8: Boolean);
begin
  inherited Create;
  FScanner := TJSONScanner.Create(Source, AUseUTF8);
end;

constructor TBaseJSONReader.Create(const Source: RawByteString; AUseUTF8: Boolean);
begin
  inherited Create;
  FScanner := TJSONScanner.Create(Source, AUseUTF8);
end;

constructor TBaseJSONReader.Create(Source: TStream; AOptions: TJSONOptions);
begin
  inherited Create;
  FScanner := TJSONScanner.Create(Source, AOptions);
end;

constructor TBaseJSONReader.Create(const Source: RawByteString; AOptions: TJSONOptions);
begin
  inherited Create;
  FScanner := TJSONScanner.Create(Source, AOptions);
end;

destructor TBaseJSONReader.Destroy;
begin
  FScanner.Free;
  inherited Destroy;
end;

function TBaseJSONReader.GetOptions: TJSONOptions;
begin
  Result := FScanner.Options;
end;

procedure TBaseJSONReader.SetOptions(AValue: TJSONOptions);
begin
  FScanner.Options := AValue;
end;

function TBaseJSONReader.GetO(AIndex: TJSONOption): Boolean;
begin
  Result := AIndex in Options;
end;

procedure TBaseJSONReader.SetO(AIndex: TJSONOption; AValue: Boolean);
begin
  if AValue then Options := Options + [AIndex] else Options := Options - [AIndex];
end;

procedure TBaseJSONReader.DoError(const Msg: string);
begin
  raise EJSONParser.Create(Format(SErrorAt, [FScanner.CurRow, FScanner.CurColumn]) + Msg);
end;

function TBaseJSONReader.CurrentToken: TJSONToken;
begin
  Result := FScanner.CurToken;
end;

function TBaseJSONReader.CurrentTokenString: RawByteString;
begin
  if FScanner.CurToken in [tkString, tkNumber, tkIdentifier] then Result := FScanner.CurTokenString
  else Result := TokenInfos[FScanner.CurToken];
end;

function TBaseJSONReader.GetNextToken: TJSONToken;
begin
  repeat
    Result := FScanner.FetchToken;
  until not (Result in [tkWhitespace, tkComment]);
end;

procedure TBaseJSONReader.DoParse(AtCurrent, AllowEOF: Boolean);
var t: TJSONToken;
begin
  if AtCurrent then t := CurrentToken else t := GetNextToken;
  case t of
    tkEOF: if not AllowEOF then DoError(SErrUnexpectedEOF);
    tkNull: NullValue;
    tkTrue, tkFalse: BooleanValue(t = tkTrue);
    tkString: StringValue(FScanner.CurTokenString);
    tkNumber: ParseNumber;
    tkCurlyBraceOpen: ParseObject;
    tkSquaredBraceOpen: ParseArray;
  else
    DoError(Format(SErrUnexpectedToken, [CurrentTokenString]));
  end;
end;

procedure TBaseJSONReader.ParseNumber;
{ the smallest of Integer, Int64, QWord and a float that holds it }
var s: string; e, i: Integer; n: Int64; q: QWord; f: Double; whole: Boolean;
begin
  s := FScanner.CurTokenString;
  NumberValue(s);
  whole := True;
  for i := 1 to Length(s) do
    if s[i] in ['.', 'e', 'E'] then whole := False;
  if whole then
  begin
    if TryStrToInt64(s, n) then
    begin
      if (n >= Low(Integer)) and (n <= High(Integer)) then IntegerValue(n) else Int64Value(n);
      Exit;
    end;
    if (s[1] <> '-') and TryStrToQWord(s, q) then
    begin
      QWordValue(q);
      Exit;
    end;
  end;
  Val(s, f, e);
  if e <> 0 then DoError(Format(SErrInvalidNumber, [s]));
  FloatValue(f);
end;

procedure TBaseJSONReader.ParseObject;
var t: TJSONToken;
begin
  StartObject;
  t := GetNextToken;
  while t <> tkCurlyBraceClose do
  begin
    if not (t in [tkString, tkIdentifier]) then DoError(Format(SErrExpectedElementName, [CurrentTokenString]));
    KeyValue(FScanner.CurTokenString);
    if GetNextToken <> tkColon then DoError(Format(SErrExpectedColon, [CurrentTokenString]));
    DoParse(False, False);
    t := GetNextToken;
    if t = tkCurlyBraceClose then Break;
    if t <> tkComma then DoError(Format(SExpectedCommaorBraceClose, [CurrentTokenString]));
    t := GetNextToken;
    if (t = tkCurlyBraceClose) and not (joIgnoreTrailingComma in Options) then
      DoError(Format(SErrUnexpectedToken, [CurrentTokenString]));
  end;
  EndObject;
end;

procedure TBaseJSONReader.ParseArray;
var t: TJSONToken;
begin
  StartArray;
  t := GetNextToken;
  while t <> tkSquaredBraceClose do
  begin
    DoParse(True, False);
    t := GetNextToken;
    if t = tkSquaredBraceClose then Break;
    if t <> tkComma then DoError(Format(SExpectedCommaorBraceClose, [CurrentTokenString]));
    t := GetNextToken;
    if (t = tkSquaredBraceClose) and not (joIgnoreTrailingComma in Options) then
      DoError(Format(SErrUnexpectedToken, [CurrentTokenString]));
  end;
  EndArray;
end;

procedure TBaseJSONReader.DoExecute;
begin
  if FScanner = nil then DoError(SErrNoScanner);
  DoParse(False, True);
  { FPC looks at what follows only when it is asked to be strict }
  if (joStrict in Options) and (CurrentToken <> tkEOF) then
    if GetNextToken <> tkEOF then DoError(Format(SErrGarbageFound, [CurrentTokenString]));
end;

procedure TJSONEventReader.KeyValue(const AKey: TJSONStringType);
begin
  if Assigned(FOnKeyName) then FOnKeyName(Self, AKey);
end;

procedure TJSONEventReader.StringValue(const AValue: TJSONStringType);
begin
  if Assigned(FOnStringValue) then FOnStringValue(Self, AValue);
end;

procedure TJSONEventReader.NullValue;
begin
  if Assigned(FOnNullValue) then FOnNullValue(Self);
end;

procedure TJSONEventReader.FloatValue(const AValue: Double);
begin
  if Assigned(FOnFloatValue) then FOnFloatValue(Self, AValue);
end;

procedure TJSONEventReader.BooleanValue(const AValue: Boolean);
begin
  if Assigned(FOnBooleanValue) then FOnBooleanValue(Self, AValue);
end;

procedure TJSONEventReader.NumberValue(const AValue: TJSONStringType);
begin
  if Assigned(FOnNumberValue) then FOnNumberValue(Self, AValue);
end;

procedure TJSONEventReader.IntegerValue(const AValue: Integer);
begin
  if Assigned(FOnIntegerValue) then FOnIntegerValue(Self, AValue);
end;

procedure TJSONEventReader.Int64Value(const AValue: Int64);
begin
  if Assigned(FOnInt64Value) then FOnInt64Value(Self, AValue);
end;

procedure TJSONEventReader.QWordValue(const AValue: QWord);
begin
  if Assigned(FOnQWordValue) then FOnQWordValue(Self, AValue);
end;

procedure TJSONEventReader.StartArray;
begin
  if Assigned(FOnStartArray) then FOnStartArray(Self);
end;

procedure TJSONEventReader.StartObject;
begin
  if Assigned(FOnStartObject) then FOnStartObject(Self);
end;

procedure TJSONEventReader.EndArray;
begin
  if Assigned(FOnEndArray) then FOnEndArray(Self);
end;

procedure TJSONEventReader.EndObject;
begin
  if Assigned(FOnEndObject) then FOnEndObject(Self);
end;

procedure TJSONEventReader.Execute;
begin
  DoExecute;
end;

procedure TJSONConsumerReader.KeyValue(const AKey: TJSONStringType);
begin
  FConsumer.KeyName(AKey);
end;

procedure TJSONConsumerReader.StringValue(const AValue: TJSONStringType);
begin
  FConsumer.StringValue(AValue);
end;

procedure TJSONConsumerReader.NullValue;
begin
  FConsumer.NullValue;
end;

procedure TJSONConsumerReader.FloatValue(const AValue: Double);
begin
  FConsumer.FloatValue(AValue);
end;

procedure TJSONConsumerReader.BooleanValue(const AValue: Boolean);
begin
  FConsumer.BooleanValue(AValue);
end;

procedure TJSONConsumerReader.NumberValue(const AValue: TJSONStringType);
begin
  FConsumer.NumberValue(AValue);
end;

procedure TJSONConsumerReader.IntegerValue(const AValue: Integer);
begin
  FConsumer.IntegerValue(AValue);
end;

procedure TJSONConsumerReader.Int64Value(const AValue: Int64);
begin
  FConsumer.Int64Value(AValue);
end;

procedure TJSONConsumerReader.QWordValue(const AValue: QWord);
begin
  FConsumer.QWordValue(AValue);
end;

procedure TJSONConsumerReader.StartArray;
begin
  FConsumer.StartArray;
end;

procedure TJSONConsumerReader.StartObject;
begin
  FConsumer.StartObject;
end;

procedure TJSONConsumerReader.EndArray;
begin
  FConsumer.EndArray;
end;

procedure TJSONConsumerReader.EndObject;
begin
  FConsumer.EndObject;
end;

procedure TJSONConsumerReader.Execute;
begin
  DoExecute;
end;

end.
