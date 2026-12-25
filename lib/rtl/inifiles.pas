{ IniFiles: TIniFile, TMemIniFile and TCustomIniFile, with the interface and the
  file format of fpc's unit. A file is a list of sections, each a list of
  (name, value) entries; a comment is an entry (or, ahead of the first section, a
  section) whose name is the whole line, and a line without `=` is an entry
  without a name. TMemIniFile writes on UpdateFile, TIniFile at every change
  unless CacheUpdates is set.

  Not here: the TEncoding parameters and WriteBOM. }
unit inifiles;

interface

uses SysUtils, Classes;

type
  THashedStringList = class(TStringList)
  end;

  TIniFileOption = (ifoStripComments, ifoStripInvalid, ifoEscapeLineFeeds, ifoCaseSensitive,
                    ifoStripQuotes, ifoFormatSettingsActive, ifoWriteStringBoolean);
  TIniFileOptions = set of TIniFileOption;
  TSectionValuesOption = (svoIncludeComments, svoIncludeInvalid, svoIncludeQuotes);
  TSectionValuesOptions = set of TSectionValuesOption;

  TIniFileKey = class
  private
    FIdent, FValue: string;
  public
    constructor Create(const AIdent, AValue: string);
    property Ident: string read FIdent write FIdent;
    property Value: string read FValue write FValue;
  end;

  TIniFileSection = class
  private
    FName: string;
    FKeys: TList;
    function GetKey(i: Integer): TIniFileKey;
    function GetCount: Integer;
  public
    constructor Create(const AName: string);
    destructor Destroy; override;
    function Empty: Boolean;
    function IndexOfKey(const AName: string; CaseSensitive: Boolean): Integer;
    procedure DeleteKey(i: Integer);
    property Name: string read FName;
    property Count: Integer read GetCount;
    property Keys[i: Integer]: TIniFileKey read GetKey; default;
  end;

  TCustomIniFile = class
  private
    FFileName: string;
    FOptions: TIniFileOptions;
    FSections: TList;
    FBoolTrueStrings, FBoolFalseStrings: TStringArray;
    function GetOption(AIndex: TIniFileOption): Boolean;
    procedure SetOption(AIndex: TIniFileOption; AValue: Boolean);
    procedure SetOptions(AValue: TIniFileOptions);
    procedure ClearSections;
    function IndexOfSection(const AName: string): Integer;
    function FindSection(const AName: string): TIniFileSection;
  public
    FormatSettings: TFormatSettings;
    constructor Create(const AFileName: string; AOptions: TIniFileOptions = []); overload; virtual;
    constructor Create(const AFileName: string; AEscapeLineFeeds: Boolean); overload; virtual;
    destructor Destroy; override;
    procedure SetBoolStringValues(ABoolValue: Boolean; Values: array of string);
    function SectionExists(const Section: string): Boolean; virtual;
    function ReadString(const Section, Ident, Default: string): string; virtual; abstract;
    procedure WriteString(const Section, Ident, Value: string); virtual; abstract;
    function ReadInteger(const Section, Ident: string; Default: Longint): Longint; virtual;
    procedure WriteInteger(const Section, Ident: string; Value: Longint); virtual;
    function ReadInt64(const Section, Ident: string; Default: Int64): Int64; virtual;
    procedure WriteInt64(const Section, Ident: string; Value: Int64); virtual;
    function ReadBool(const Section, Ident: string; Default: Boolean): Boolean; virtual;
    procedure WriteBool(const Section, Ident: string; Value: Boolean); virtual;
    function ReadDate(const Section, Ident: string; Default: TDateTime): TDateTime; virtual;
    function ReadDateTime(const Section, Ident: string; Default: TDateTime): TDateTime; virtual;
    function ReadFloat(const Section, Ident: string; Default: Double): Double; virtual;
    function ReadTime(const Section, Ident: string; Default: TDateTime): TDateTime; virtual;
    function ReadBinaryStream(const Section, Name: string; Value: TStream): Integer; virtual;
    procedure WriteDate(const Section, Ident: string; Value: TDateTime); virtual;
    procedure WriteDateTime(const Section, Ident: string; Value: TDateTime); virtual;
    procedure WriteFloat(const Section, Ident: string; Value: Double); virtual;
    procedure WriteTime(const Section, Ident: string; Value: TDateTime); virtual;
    procedure WriteBinaryStream(const Section, Name: string; Value: TStream); virtual;
    procedure ReadSection(const Section: string; Strings: TStrings); virtual; abstract;
    procedure ReadSections(Strings: TStrings); virtual; abstract;
    procedure ReadSectionValues(const Section: string; Strings: TStrings; AOptions: TSectionValuesOptions); overload; virtual; abstract;
    procedure ReadSectionValues(const Section: string; Strings: TStrings); overload; virtual;
    procedure EraseSection(const Section: string); virtual; abstract;
    procedure DeleteKey(const Section, Ident: string); virtual; abstract;
    procedure UpdateFile; virtual; abstract;
    function ValueExists(const Section, Ident: string): Boolean; virtual;
    property FileName: string read FFileName;
    property Options: TIniFileOptions read FOptions write SetOptions;
    property EscapeLineFeeds: Boolean index ifoEscapeLineFeeds read GetOption;
    property CaseSensitive: Boolean index ifoCaseSensitive read GetOption write SetOption;
    property StripQuotes: Boolean index ifoStripQuotes read GetOption write SetOption;
    property FormatSettingsActive: Boolean index ifoFormatSettingsActive read GetOption write SetOption;
    property BoolTrueStrings: TStringArray read FBoolTrueStrings write FBoolTrueStrings;
    property BoolFalseStrings: TStringArray read FBoolFalseStrings write FBoolFalseStrings;
  end;

  TIniFile = class(TCustomIniFile)
  private
    FStream: TStream;
    FCacheUpdates, FDirty: Boolean;
    procedure Parse(Lines: TStrings);
    procedure Render(Lines: TStrings; BlankAfterComment: Boolean);
    procedure SetCacheUpdates(const AValue: Boolean);
  protected
    procedure ReadIniValues;
    procedure MaybeUpdateFile;
    property Dirty: Boolean read FDirty;
  public
    constructor Create(const AFileName: string; AOptions: TIniFileOptions = []); overload; override;
    constructor Create(AStream: TStream; AOptions: TIniFileOptions = []); overload;
    constructor Create(AStream: TStream; AEscapeLineFeeds: Boolean); overload;
    destructor Destroy; override;
    function ReadString(const Section, Ident, Default: string): string; override;
    procedure WriteString(const Section, Ident, Value: string); override;
    procedure ReadSection(const Section: string; Strings: TStrings); override;
    procedure ReadSectionRaw(const Section: string; Strings: TStrings);
    procedure ReadSections(Strings: TStrings); override;
    procedure ReadSectionValues(const Section: string; Strings: TStrings; AOptions: TSectionValuesOptions = [svoIncludeInvalid]); overload; override;
    procedure EraseSection(const Section: string); override;
    procedure DeleteKey(const Section, Ident: string); override;
    procedure UpdateFile; override;
    property Stream: TStream read FStream;
    property CacheUpdates: Boolean read FCacheUpdates write SetCacheUpdates;
  end;

  TMemIniFile = class(TIniFile)
  public
    constructor Create(const AFileName: string; AOptions: TIniFileOptions = []); overload; override;
    constructor Create(const AFileName: string; AEscapeLineFeeds: Boolean); overload; override;
    procedure Clear;
    procedure GetStrings(List: TStrings);
    procedure Rename(const AFileName: string; Reload: Boolean);
    procedure SetStrings(List: TStrings);
  end;

implementation

function IsComment(const s: string): Boolean;
begin
  Result := (s <> '') and (s[1] = ';');
end;

function Unquoted(const s: string): string;
{ one pair of equal quotes around the whole value goes }
begin
  Result := s;
  if (Length(s) > 1) and ((s[1] = '"') or (s[1] = '''')) and (s[Length(s)] = s[1]) then
    Result := Copy(s, 2, Length(s) - 2);
end;

function SameName(const a, b: string; CaseSensitive: Boolean): Boolean;
begin
  if CaseSensitive then Result := a = b
  else Result := CompareText(a, b) = 0;
end;

function HasString(const a: TStringArray; const s: string): Boolean;
var i: Integer;
begin
  Result := False;
  for i := 0 to High(a) do
    if CompareText(a[i], s) = 0 then Result := True;
end;

{ TIniFileKey }

constructor TIniFileKey.Create(const AIdent, AValue: string);
begin
  FIdent := AIdent;
  FValue := AValue;
end;

{ TIniFileSection }

constructor TIniFileSection.Create(const AName: string);
begin
  FName := AName;
  FKeys := TList.Create;
end;

destructor TIniFileSection.Destroy;
var i: Integer;
begin
  for i := 0 to FKeys.Count - 1 do TIniFileKey(FKeys[i]).Free;
  FKeys.Free;
  inherited Destroy;
end;

function TIniFileSection.GetKey(i: Integer): TIniFileKey;
begin
  Result := TIniFileKey(FKeys[i]);
end;

function TIniFileSection.GetCount: Integer;
begin
  Result := FKeys.Count;
end;

function TIniFileSection.Empty: Boolean;
{ no entry but comments }
var i: Integer;
begin
  Result := True;
  for i := 0 to Count - 1 do
    if not IsComment(GetKey(i).Ident) then Result := False;
end;

function TIniFileSection.IndexOfKey(const AName: string; CaseSensitive: Boolean): Integer;
var i: Integer;
begin
  Result := -1;
  if (AName = '') or IsComment(AName) then Exit;
  for i := 0 to Count - 1 do
    if SameName(GetKey(i).Ident, AName, CaseSensitive) then
    begin
      Result := i;
      Exit;
    end;
end;

procedure TIniFileSection.DeleteKey(i: Integer);
begin
  GetKey(i).Free;
  FKeys.Delete(i);
end;

{ TCustomIniFile }

constructor TCustomIniFile.Create(const AFileName: string; AOptions: TIniFileOptions);
begin
  FFileName := AFileName;
  FOptions := AOptions;
  FSections := TList.Create;
  FormatSettings := DefaultFormatSettings;
  FormatSettings.DecimalSeparator := '.';
  FormatSettings.ThousandSeparator := ',';
  FormatSettings.ListSeparator := ';';
  FormatSettings.DateSeparator := '/';
  FormatSettings.TimeSeparator := ':';
  FormatSettings.ShortDateFormat := 'yyyy/mm/dd';
  FormatSettings.ShortTimeFormat := 'hh:nn';
  FormatSettings.LongTimeFormat := 'hh:nn:ss';
end;

constructor TCustomIniFile.Create(const AFileName: string; AEscapeLineFeeds: Boolean);
var o: TIniFileOptions;
begin
  o := [];
  if AEscapeLineFeeds then Include(o, ifoEscapeLineFeeds);
  Create(AFileName, o);
end;

destructor TCustomIniFile.Destroy;
begin
  if FSections <> nil then
  begin
    ClearSections;
    FSections.Free;
  end;
  inherited Destroy;
end;

procedure TCustomIniFile.ClearSections;
var i: Integer;
begin
  for i := 0 to FSections.Count - 1 do TIniFileSection(FSections[i]).Free;
  FSections.Clear;
end;

function TCustomIniFile.IndexOfSection(const AName: string): Integer;
var i: Integer;
begin
  Result := -1;
  if (AName = '') or IsComment(AName) then Exit;
  for i := 0 to FSections.Count - 1 do
    if SameName(TIniFileSection(FSections[i]).Name, AName, ifoCaseSensitive in FOptions) then
    begin
      Result := i;
      Exit;
    end;
end;

function TCustomIniFile.FindSection(const AName: string): TIniFileSection;
var i: Integer;
begin
  Result := nil;
  i := IndexOfSection(AName);
  if i >= 0 then Result := TIniFileSection(FSections[i]);
end;

function TCustomIniFile.GetOption(AIndex: TIniFileOption): Boolean;
begin
  Result := AIndex in FOptions;
end;

procedure TCustomIniFile.SetOption(AIndex: TIniFileOption; AValue: Boolean);
var o: TIniFileOptions;
begin
  o := FOptions;
  if AValue then Include(o, AIndex) else Exclude(o, AIndex);
  SetOptions(o);
end;

procedure TCustomIniFile.SetOptions(AValue: TIniFileOptions);
begin
  if ((ifoStripComments in AValue) <> (ifoStripComments in FOptions)) or
     ((ifoStripInvalid in AValue) <> (ifoStripInvalid in FOptions)) then
    raise Exception.Create('Can only change StripComments or StripInvalid in constructor');
  FOptions := AValue;
end;

procedure TCustomIniFile.SetBoolStringValues(ABoolValue: Boolean; Values: array of string);
var a: TStringArray; i: Integer;
begin
  SetLength(a, Length(Values));
  for i := 0 to High(Values) do a[i] := Values[i];
  if ABoolValue then FBoolTrueStrings := a else FBoolFalseStrings := a;
end;

function TCustomIniFile.SectionExists(const Section: string): Boolean;
var s: TIniFileSection;
begin
  s := FindSection(Section);
  Result := (s <> nil) and not s.Empty;
end;

function TCustomIniFile.ValueExists(const Section, Ident: string): Boolean;
var s: TIniFileSection;
begin
  s := FindSection(Section);
  Result := (s <> nil) and (s.IndexOfKey(Ident, ifoCaseSensitive in FOptions) >= 0);
end;

function TCustomIniFile.ReadInteger(const Section, Ident: string; Default: Longint): Longint;
begin
  Result := StrToIntDef(ReadString(Section, Ident, ''), Default);
end;

procedure TCustomIniFile.WriteInteger(const Section, Ident: string; Value: Longint);
begin
  WriteString(Section, Ident, IntToStr(Value));
end;

function TCustomIniFile.ReadInt64(const Section, Ident: string; Default: Int64): Int64;
begin
  Result := StrToInt64Def(ReadString(Section, Ident, ''), Default);
end;

procedure TCustomIniFile.WriteInt64(const Section, Ident: string; Value: Int64);
begin
  WriteString(Section, Ident, IntToStr(Value));
end;

function TCustomIniFile.ReadBool(const Section, Ident: string; Default: Boolean): Boolean;
var s: string;
begin
  Result := Default;
  s := ReadString(Section, Ident, '');
  if s = '' then Exit;
  if (Length(FBoolTrueStrings) = 0) and (Length(FBoolFalseStrings) = 0) then
    Result := s[1] = '1'
  else if HasString(FBoolTrueStrings, s) then Result := True
  else if HasString(FBoolFalseStrings, s) then Result := False;
end;

procedure TCustomIniFile.WriteBool(const Section, Ident: string; Value: Boolean);
var s: string;
begin
  if not (ifoWriteStringBoolean in FOptions) then
  begin
    if Value then s := '1' else s := '0';
  end
  else if Value then
  begin
    s := 'true';
    if Length(FBoolTrueStrings) > 0 then s := FBoolTrueStrings[0];
  end
  else
  begin
    s := 'false';
    if Length(FBoolFalseStrings) > 0 then s := FBoolFalseStrings[0];
  end;
  WriteString(Section, Ident, s);
end;

function TCustomIniFile.ReadDate(const Section, Ident: string; Default: TDateTime): TDateTime;
var s: string; ok: Boolean;
begin
  s := ReadString(Section, Ident, '');
  if ifoFormatSettingsActive in FOptions then ok := TryStrToDate(s, Result, FormatSettings)
  else ok := TryStrToDate(s, Result);
  if not ok then Result := Default;
end;

function TCustomIniFile.ReadDateTime(const Section, Ident: string; Default: TDateTime): TDateTime;
var s: string; ok: Boolean;
begin
  s := ReadString(Section, Ident, '');
  if ifoFormatSettingsActive in FOptions then ok := TryStrToDateTime(s, Result, FormatSettings)
  else ok := TryStrToDateTime(s, Result);
  if not ok then Result := Default;
end;

function TCustomIniFile.ReadTime(const Section, Ident: string; Default: TDateTime): TDateTime;
var s: string; ok: Boolean;
begin
  s := ReadString(Section, Ident, '');
  if ifoFormatSettingsActive in FOptions then ok := TryStrToTime(s, Result, FormatSettings)
  else ok := TryStrToTime(s, Result);
  if not ok then Result := Default;
end;

function TCustomIniFile.ReadFloat(const Section, Ident: string; Default: Double): Double;
var s: string;
begin
  s := ReadString(Section, Ident, '');
  if ifoFormatSettingsActive in FOptions then Result := StrToFloatDef(s, Default, FormatSettings)
  else Result := StrToFloatDef(s, Default);
end;

procedure TCustomIniFile.WriteDate(const Section, Ident: string; Value: TDateTime);
begin
  if ifoFormatSettingsActive in FOptions then WriteString(Section, Ident, DateToStr(Value, FormatSettings))
  else WriteString(Section, Ident, DateToStr(Value));
end;

procedure TCustomIniFile.WriteDateTime(const Section, Ident: string; Value: TDateTime);
begin
  if ifoFormatSettingsActive in FOptions then WriteString(Section, Ident, DateTimeToStr(Value, FormatSettings))
  else WriteString(Section, Ident, DateTimeToStr(Value));
end;

procedure TCustomIniFile.WriteTime(const Section, Ident: string; Value: TDateTime);
begin
  if ifoFormatSettingsActive in FOptions then WriteString(Section, Ident, TimeToStr(Value, FormatSettings))
  else WriteString(Section, Ident, TimeToStr(Value));
end;

procedure TCustomIniFile.WriteFloat(const Section, Ident: string; Value: Double);
begin
  if ifoFormatSettingsActive in FOptions then WriteString(Section, Ident, FloatToStr(Value, FormatSettings))
  else WriteString(Section, Ident, FloatToStr(Value));
end;

function TCustomIniFile.ReadBinaryStream(const Section, Name: string; Value: TStream): Integer;
{ two hexadecimal digits a byte }
var s: string; i: Integer; b: Byte;
begin
  s := ReadString(Section, Name, '');
  Result := Length(s) div 2;
  for i := 1 to Result do
  begin
    b := StrToIntDef('$' + Copy(s, 2 * i - 1, 2), 0);
    Value.WriteBuffer(b, 1);
  end;
end;

procedure TCustomIniFile.WriteBinaryStream(const Section, Name: string; Value: TStream);
var s: string; b: Byte; i, n: Integer;
begin
  s := '';
  Value.Position := 0;
  n := Value.Size;
  for i := 1 to n do
  begin
    Value.ReadBuffer(b, 1);
    s := s + IntToHex(b, 2);
  end;
  WriteString(Section, Name, s);
end;

procedure TCustomIniFile.ReadSectionValues(const Section: string; Strings: TStrings);
begin
  ReadSectionValues(Section, Strings, [svoIncludeInvalid]);
end;

{ TIniFile }

constructor TIniFile.Create(const AFileName: string; AOptions: TIniFileOptions);
begin
  if not (Self is TMemIniFile) then Include(AOptions, ifoStripQuotes);
  inherited Create(AFileName, AOptions);
  ReadIniValues;
end;

constructor TIniFile.Create(AStream: TStream; AOptions: TIniFileOptions);
var l: TStringList;
begin
  inherited Create('', AOptions);
  FStream := AStream;
  l := TStringList.Create;
  try
    l.LoadFromStream(AStream);
    Parse(l);
  finally
    l.Free;
  end;
end;

constructor TIniFile.Create(AStream: TStream; AEscapeLineFeeds: Boolean);
var o: TIniFileOptions;
begin
  o := [];
  if AEscapeLineFeeds then Include(o, ifoEscapeLineFeeds);
  Create(AStream, o);
end;

destructor TIniFile.Destroy;
begin
  if FDirty and FCacheUpdates then
    try
      UpdateFile;
    except
      { a file that cannot be written is no error here, as in Delphi }
    end;
  inherited Destroy;
end;

procedure TIniFile.ReadIniValues;
var l: TStringList;
begin
  ClearSections;
  if not FileExists(FFileName) then Exit;
  l := TStringList.Create;
  try
    l.LoadFromFile(FFileName);
    Parse(l);
  finally
    l.Free;
  end;
end;

procedure TIniFile.Parse(Lines: TStrings);
var i, p: Integer; s, nx: string; sec: TIniFileSection;
begin
  ClearSections;
  sec := nil;
  if ifoEscapeLineFeeds in FOptions then
    for i := Lines.Count - 2 downto 0 do
    begin
      s := Lines[i];
      if (s <> '') and (s[Length(s)] = '\') then
      begin
        nx := Lines[i + 1];
        Lines.Delete(i + 1);
        Lines[i] := Copy(s, 1, Length(s) - 1) + nx;
      end;
    end;
  for i := 0 to Lines.Count - 1 do
  begin
    s := Trim(Lines[i]);
    if s = '' then Continue;
    if IsComment(s) then
    begin
      if ifoStripComments in FOptions then Continue;
      if sec = nil then
      begin
        sec := TIniFileSection.Create(s);
        FSections.Add(sec);
      end
      else sec.FKeys.Add(TIniFileKey.Create(s, ''));
      Continue;
    end;
    if (s[1] = '[') and (s[Length(s)] = ']') then
    begin
      sec := TIniFileSection.Create(Copy(s, 2, Length(s) - 2));
      FSections.Add(sec);
      Continue;
    end;
    if sec = nil then Continue;
    p := Pos('=', s);
    if p > 0 then
      sec.FKeys.Add(TIniFileKey.Create(Trim(Copy(s, 1, p - 1)), Trim(Copy(s, p + 1, Length(s)))))
    else if not (ifoStripInvalid in FOptions) then
      sec.FKeys.Add(TIniFileKey.Create('', s));
  end;
end;

procedure TIniFile.Render(Lines: TStrings; BlankAfterComment: Boolean);
var i, j: Integer; sec: TIniFileSection;
begin
  for i := 0 to FSections.Count - 1 do
  begin
    sec := TIniFileSection(FSections[i]);
    if IsComment(sec.Name) then Lines.Add(sec.Name)
    else Lines.Add('[' + sec.Name + ']');
    for j := 0 to sec.Count - 1 do
      if IsComment(sec[j].Ident) then Lines.Add(sec[j].Ident)
      else Lines.Add(sec[j].Ident + '=' + sec[j].Value);
    if (i < FSections.Count - 1) and (BlankAfterComment or not IsComment(sec.Name)) then Lines.Add('');
  end;
end;

procedure TIniFile.UpdateFile;
var l: TStringList; d: string;
begin
  l := TStringList.Create;
  try
    Render(l, False);
    if FFileName <> '' then
    begin
      d := ExtractFilePath(FFileName);
      if (d <> '') and not ForceDirectories(d) then
        raise EInOutError.Create('Could not create path "' + d + '"');
      l.SaveToFile(FFileName);
    end
    else if FStream <> nil then
    begin
      FStream.Size := 0;
      l.SaveToStream(FStream);
    end;
    Parse(l);
    FDirty := False;
  finally
    l.Free;
  end;
end;

procedure TIniFile.MaybeUpdateFile;
begin
  if FCacheUpdates then FDirty := True else UpdateFile;
end;

procedure TIniFile.SetCacheUpdates(const AValue: Boolean);
begin
  if FCacheUpdates and FDirty and not AValue then UpdateFile;
  FCacheUpdates := AValue;
end;

function TIniFile.ReadString(const Section, Ident, Default: string): string;
var sec: TIniFileSection; i: Integer;
begin
  Result := Default;
  sec := FindSection(Section);
  if sec = nil then Exit;
  i := sec.IndexOfKey(Ident, ifoCaseSensitive in FOptions);
  if i < 0 then Exit;
  Result := sec[i].Value;
  if ifoStripQuotes in FOptions then Result := Unquoted(Result);
end;

procedure TIniFile.WriteString(const Section, Ident, Value: string);
var sec: TIniFileSection; i: Integer;
begin
  if (Section <> '') and (Ident <> '') then
  begin
    sec := FindSection(Section);
    if sec = nil then
    begin
      sec := TIniFileSection.Create(Section);
      FSections.Add(sec);
    end;
    i := sec.IndexOfKey(Ident, ifoCaseSensitive in FOptions);
    if i >= 0 then sec[i].Value := Value
    else sec.FKeys.Add(TIniFileKey.Create(Ident, Value));
  end;
  MaybeUpdateFile;
end;

procedure TIniFile.ReadSection(const Section: string; Strings: TStrings);
var sec: TIniFileSection; i: Integer;
begin
  Strings.Clear;
  sec := FindSection(Section);
  if sec = nil then Exit;
  for i := 0 to sec.Count - 1 do
    if not IsComment(sec[i].Ident) then Strings.Add(sec[i].Ident);
end;

procedure TIniFile.ReadSectionRaw(const Section: string; Strings: TStrings);
var sec: TIniFileSection; i: Integer;
begin
  Strings.Clear;
  sec := FindSection(Section);
  if sec = nil then Exit;
  for i := 0 to sec.Count - 1 do
    if sec[i].Ident <> '' then Strings.Add(sec[i].Ident + '=' + sec[i].Value)
    else Strings.Add(sec[i].Value);
end;

procedure TIniFile.ReadSections(Strings: TStrings);
var i: Integer;
begin
  Strings.Clear;
  for i := 0 to FSections.Count - 1 do
    if not IsComment(TIniFileSection(FSections[i]).Name) then
      Strings.Add(TIniFileSection(FSections[i]).Name);
end;

procedure TIniFile.ReadSectionValues(const Section: string; Strings: TStrings; AOptions: TSectionValuesOptions);
var sec: TIniFileSection; i: Integer; v: string; comments, invalid: Boolean;
begin
  comments := (svoIncludeComments in AOptions) or (ifoStripComments in FOptions);
  invalid := (svoIncludeInvalid in AOptions) or (ifoStripInvalid in FOptions);
  Strings.Clear;
  sec := FindSection(Section);
  if sec = nil then Exit;
  for i := 0 to sec.Count - 1 do
  begin
    v := sec[i].Value;
    if (ifoStripQuotes in FOptions) and not (svoIncludeQuotes in AOptions) then v := Unquoted(v);
    if IsComment(sec[i].Ident) then
    begin
      if comments then Strings.Add(sec[i].Ident);
    end
    else if sec[i].Ident <> '' then Strings.Add(sec[i].Ident + '=' + v)
    else if invalid then Strings.Add(v);
  end;
end;

procedure TIniFile.EraseSection(const Section: string);
var i: Integer;
begin
  i := IndexOfSection(Section);
  if i < 0 then Exit;
  TIniFileSection(FSections[i]).Free;
  FSections.Delete(i);
  MaybeUpdateFile;
end;

procedure TIniFile.DeleteKey(const Section, Ident: string);
var sec: TIniFileSection; i: Integer;
begin
  sec := FindSection(Section);
  if sec = nil then Exit;
  i := sec.IndexOfKey(Ident, ifoCaseSensitive in FOptions);
  if i < 0 then Exit;
  sec.DeleteKey(i);
  MaybeUpdateFile;
end;

{ TMemIniFile }

constructor TMemIniFile.Create(const AFileName: string; AOptions: TIniFileOptions);
begin
  inherited Create(AFileName, AOptions);
  FCacheUpdates := True;
end;

constructor TMemIniFile.Create(const AFileName: string; AEscapeLineFeeds: Boolean);
begin
  inherited Create(AFileName, AEscapeLineFeeds);
  FCacheUpdates := True;
end;

procedure TMemIniFile.Clear;
begin
  ClearSections;
end;

procedure TMemIniFile.GetStrings(List: TStrings);
begin
  Render(List, True);
end;

procedure TMemIniFile.Rename(const AFileName: string; Reload: Boolean);
begin
  FFileName := AFileName;
  FStream := nil;
  if Reload then ReadIniValues;
end;

procedure TMemIniFile.SetStrings(List: TStrings);
begin
  Parse(List);
end;

end.
