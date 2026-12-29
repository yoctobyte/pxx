{ SPDX-License-Identifier: Zlib }
unit jsonConf;
{ Settings in a JSON file, by the interface of fcl-json: the parts of a path
  before the last are objects, the last names the value.
  feature-p-xml-units }
{$mode objfpc}{$H+}
interface

uses SysUtils, Classes, fpjson, jsonscanner, jsonparser;

const
  DefaultJSONOptions = [joUTF8, joComments];

type
  EJSONConfigError = class(Exception);

  TJSONConfig = class(TComponent)
  private
    FFilename: string;
    FIndent: Integer;
    FFormatOptions: TFormatOptions;
    FFormatted: Boolean;
    FOptions: TJSONOptions;
    FKeys: array of string;        { the open keys, each from the root }
    procedure SetFilename(const AFilename: string);
    procedure OpenFile;
    procedure SetJSONOptions(AValue: TJSONOptions);
    function Absolute(const APath: string): string;
    procedure Put(const APath: string; AValue: TJSONData);
    function Get(const APath: string): TJSONData;
  protected
    FJSON: TJSONObject;
    FModified: Boolean;
    procedure LoadFromFile(const AFileName: string);
    procedure LoadFromStream(S: TStream); virtual;
    procedure Loaded; override;
    function FindPath(const APath: UnicodeString; AllowCreate: Boolean): TJSONObject;
    function FindObject(const APath: UnicodeString; AllowCreate: Boolean; out ElName: UnicodeString): TJSONObject;
  public
    constructor Create(AOwner: TComponent); override;
    destructor Destroy; override;
    procedure Reload;
    procedure Clear;
    procedure Flush;
    procedure OpenKey(const aPath: UnicodeString; AllowCreate: Boolean);
    procedure CloseKey;
    procedure ResetKey;
    procedure EnumSubKeys(const APath: UnicodeString; List: TStrings);
    procedure EnumValues(const APath: UnicodeString; List: TStrings);
    function GetValue(const APath: UnicodeString; const ADefault: UnicodeString): UnicodeString; overload;
    function GetValue(const APath: UnicodeString; ADefault: Integer): Integer; overload;
    function GetValue(const APath: UnicodeString; ADefault: Int64): Int64; overload;
    function GetValue(const APath: UnicodeString; ADefault: Boolean): Boolean; overload;
    function GetValue(const APath: UnicodeString; ADefault: Double): Double; overload;
    function GetValue(const APath: UnicodeString; AValue: TStrings; const ADefault: string): Boolean; overload;
    function GetValue(const APath: UnicodeString; AValue: TStrings; const ADefault: TStrings): Boolean; overload;
    procedure SetValue(const APath: UnicodeString; const AValue: UnicodeString); overload;
    procedure SetValue(const APath: UnicodeString; AValue: Integer); overload;
    procedure SetValue(const APath: UnicodeString; AValue: Int64); overload;
    procedure SetValue(const APath: UnicodeString; AValue: Boolean); overload;
    procedure SetValue(const APath: UnicodeString; AValue: Double); overload;
    procedure SetValue(const APath: UnicodeString; AValue: TStrings; AsObject: Boolean = False); overload;
    procedure SetDeleteValue(const APath: UnicodeString; const AValue, DefValue: UnicodeString); overload;
    procedure SetDeleteValue(const APath: UnicodeString; AValue, DefValue: Integer); overload;
    procedure SetDeleteValue(const APath: UnicodeString; AValue, DefValue: Int64); overload;
    procedure SetDeleteValue(const APath: UnicodeString; AValue, DefValue: Boolean); overload;
    procedure DeletePath(const APath: UnicodeString);
    procedure DeleteValue(const APath: UnicodeString);
    property Modified: Boolean read FModified;
  published
    property Filename: string read FFilename write SetFilename;
    property Formatted: Boolean read FFormatted write FFormatted;
    property FormatOptions: TFormatOptions read FFormatOptions write FFormatOptions;
    property FormatIndentSize: Integer read FIndent write FIndent;
    property JSONOptions: TJSONOptions read FOptions write SetJSONOptions;
  end;

implementation

resourcestring
  SErrInvalidJSONFile = '"%s" is not a valid JSON configuration file.';
  SErrCouldNotOpenKey = 'Could not open key "%s".';
  SErrCannotNotReplaceKey = 'A (sub)key with name "%s" already exists.';

constructor TJSONConfig.Create(AOwner: TComponent);
begin
  inherited Create(AOwner);
  FJSON := TJSONObject.Create;
  FFormatOptions := DefaultFormat;
  FIndent := DefaultIndentSize;
  FOptions := DefaultJSONOptions;
end;

destructor TJSONConfig.Destroy;
begin
  if FJSON <> nil then
  begin
    Flush;
    FJSON.Free;
  end;
  inherited Destroy;
end;

procedure TJSONConfig.Clear;
begin
  FJSON.Clear;
  ResetKey;
end;

procedure TJSONConfig.Flush;
var f: TFileStream; s: string;
begin
  if not FModified or (FFilename = '') then Exit;
  if FFormatted then s := FJSON.FormatJSON(FFormatOptions, FIndent) else s := FJSON.AsJSON;
  f := TFileStream.Create(FFilename, fmCreate);
  try
    if s <> '' then f.WriteBuffer(s[1], Length(s));
  finally
    f.Free;
  end;
  FModified := False;
end;

procedure TJSONConfig.LoadFromStream(S: TStream);
var p: TJSONParser; d: TJSONData;
begin
  p := TJSONParser.Create(S, FOptions);
  try
    d := p.Parse;
  finally
    p.Free;
  end;
  if not (d is TJSONObject) then
  begin
    d.Free;
    raise EJSONConfigError.CreateFmt(SErrInvalidJSONFile, [FFilename]);
  end;
  FJSON.Free;
  FJSON := TJSONObject(d);
  ResetKey;
end;

procedure TJSONConfig.LoadFromFile(const AFileName: string);
var f: TFileStream;
begin
  f := TFileStream.Create(AFileName, fmOpenRead or fmShareDenyWrite);
  try
    LoadFromStream(f);
  finally
    f.Free;
  end;
end;

procedure TJSONConfig.OpenFile;
begin
  if FileExists(FFilename) then
    LoadFromFile(FFilename)
  else
    Clear;
  FModified := False;
end;

procedure TJSONConfig.SetFilename(const AFilename: string);
begin
  if AFilename = FFilename then Exit;
  Flush;
  FFilename := AFilename;
  if not (csLoading in ComponentState) then OpenFile;
end;

procedure TJSONConfig.SetJSONOptions(AValue: TJSONOptions);
begin
  if AValue = FOptions then Exit;
  FOptions := AValue;
  if (csLoading in ComponentState) or (FFilename = '') then Exit;
  Reload;
end;

procedure TJSONConfig.Reload;
begin
  if FFilename <> '' then OpenFile;
end;

procedure TJSONConfig.Loaded;
begin
  inherited Loaded;
  Reload;
end;

{ --- paths --- }

function TJSONConfig.Absolute(const APath: string): string;
begin
  if (Copy(APath, 1, 1) = '/') or (Length(FKeys) = 0) then Result := APath
  else Result := FKeys[High(FKeys)] + '/' + APath;
end;

{ p from the root; empty parts are left out }
function Walk(root: TJSONObject; const p: string; make: Boolean): TJSONObject;
var i, st, k: Integer; n: string; c: TJSONObject;
begin
  Result := root;
  i := 1;
  while (i <= Length(p)) and (Result <> nil) do
  begin
    st := i;
    while (i <= Length(p)) and (p[i] <> '/') do Inc(i);
    n := Copy(p, st, i - st);
    Inc(i);
    if n = '' then Continue;
    k := Result.IndexOfName(n);
    if (k < 0) and not make then k := Result.IndexOfName(n, True);
    if (k >= 0) and (Result.Items[k] is TJSONObject) then
      Result := TJSONObject(Result.Items[k])
    else if make then
    begin
      { a plain value of this name gives way }
      if k >= 0 then Result.Delete(k);
      c := TJSONObject.Create;
      Result.Add(n, c);
      Result := c;
    end
    else
      Result := nil;
  end;
end;

function TJSONConfig.FindPath(const APath: UnicodeString; AllowCreate: Boolean): TJSONObject;
begin
  Result := Walk(FJSON, Absolute(APath), AllowCreate);
end;

function TJSONConfig.FindObject(const APath: UnicodeString; AllowCreate: Boolean; out ElName: UnicodeString): TJSONObject;
var p: string; k: Integer;
begin
  p := Absolute(APath);
  k := Length(p);
  while (k > 0) and (p[k] <> '/') do Dec(k);
  ElName := Copy(p, k + 1, MaxInt);
  Result := Walk(FJSON, Copy(p, 1, k), AllowCreate);
end;

function TJSONConfig.Get(const APath: string): TJSONData;
var o: TJSONObject; n: UnicodeString; k: Integer;
begin
  Result := nil;
  o := FindObject(APath, False, n);
  if o = nil then Exit;
  k := o.IndexOfName(n);
  if k < 0 then k := o.IndexOfName(n, True);
  if k >= 0 then Result := o.Items[k];
end;

procedure TJSONConfig.Put(const APath: string; AValue: TJSONData);
var o: TJSONObject; n: UnicodeString; k: Integer;
begin
  o := FindObject(APath, True, n);
  k := o.IndexOfName(n);
  if (k >= 0) and (o.Items[k] is TJSONObject) and not (AValue is TJSONObject) then
  begin
    AValue.Free;
    raise EJSONConfigError.CreateFmt(SErrCannotNotReplaceKey, [APath]);
  end;
  if k >= 0 then o.Items[k] := AValue else o.Add(n, AValue);
  FModified := True;
end;

procedure TJSONConfig.OpenKey(const aPath: UnicodeString; AllowCreate: Boolean);
var p: string;
begin
  if aPath = '' then Exit;
  p := Absolute(aPath);
  if Walk(FJSON, p, AllowCreate) = nil then
    raise EJSONConfigError.CreateFmt(SErrCouldNotOpenKey, [aPath]);
  SetLength(FKeys, Length(FKeys) + 1);
  FKeys[High(FKeys)] := p;
end;

{ back to the root, as fpc's CloseKey does }
procedure TJSONConfig.CloseKey;
begin
  ResetKey;
end;

procedure TJSONConfig.ResetKey;
begin
  SetLength(FKeys, 0);
end;

procedure TJSONConfig.EnumSubKeys(const APath: UnicodeString; List: TStrings);
var o: TJSONObject; i: Integer;
begin
  o := FindPath(APath, False);
  if o <> nil then
    for i := 0 to o.Count - 1 do
      if o.Items[i] is TJSONObject then List.Add(o.Names[i]);
end;

procedure TJSONConfig.EnumValues(const APath: UnicodeString; List: TStrings);
var o: TJSONObject; i: Integer;
begin
  o := FindPath(APath, False);
  if o <> nil then
    for i := 0 to o.Count - 1 do
      if not (o.Items[i] is TJSONObject) then List.Add(o.Names[i]);
end;

{ --- values --- }

function TJSONConfig.GetValue(const APath: UnicodeString; const ADefault: UnicodeString): UnicodeString;
var d: TJSONData;
begin
  d := Get(APath);
  if (d = nil) or not (d.JSONType in [jtString, jtNumber, jtBoolean]) then Result := ADefault
  else Result := d.AsString;
end;

function TJSONConfig.GetValue(const APath: UnicodeString; ADefault: Integer): Integer;
begin
  Result := Integer(GetValue(APath, Int64(ADefault)));
end;

function TJSONConfig.GetValue(const APath: UnicodeString; ADefault: Int64): Int64;
var d: TJSONData;
begin
  Result := ADefault;
  d := Get(APath);
  if d = nil then Exit;
  if d.JSONType = jtNumber then Result := d.AsInt64
  else if d.JSONType = jtString then Result := StrToInt64Def(d.AsString, ADefault);
end;

function TJSONConfig.GetValue(const APath: UnicodeString; ADefault: Boolean): Boolean;
var d: TJSONData;
begin
  Result := ADefault;
  d := Get(APath);
  if d = nil then Exit;
  if d.JSONType = jtBoolean then Result := d.AsBoolean
  else if d.JSONType = jtString then Result := StrToBoolDef(d.AsString, ADefault);
end;

function TJSONConfig.GetValue(const APath: UnicodeString; ADefault: Double): Double;
var d: TJSONData;
begin
  Result := ADefault;
  d := Get(APath);
  if d = nil then Exit;
  if d.JSONType = jtNumber then Result := d.AsFloat
  else if d.JSONType = jtString then Result := StrToFloatDef(d.AsString, ADefault);
end;

{ an array gives its elements, an object its name=value pairs }
function TJSONConfig.GetValue(const APath: UnicodeString; AValue: TStrings; const ADefault: string): Boolean;
var d: TJSONData; i: Integer;

  function Item(x: TJSONData): string;
  begin
    if x.JSONType in [jtArray, jtObject] then Result := x.AsJSON
    else if x.JSONType = jtNull then Result := ''
    else Result := x.AsString;
  end;

begin
  AValue.Clear;
  d := Get(APath);
  Result := d <> nil;
  if d = nil then
    AValue.Text := ADefault
  else if d is TJSONArray then
    for i := 0 to d.Count - 1 do AValue.Add(Item(d.Items[i]))
  else if d is TJSONObject then
    for i := 0 to d.Count - 1 do AValue.Add(TJSONObject(d).Names[i] + '=' + Item(d.Items[i]))
  else
    AValue.Text := Item(d);
end;

function TJSONConfig.GetValue(const APath: UnicodeString; AValue: TStrings; const ADefault: TStrings): Boolean;
begin
  Result := GetValue(APath, AValue, '');
  if not Result and (ADefault <> nil) then AValue.Assign(ADefault);
end;

procedure TJSONConfig.SetValue(const APath: UnicodeString; const AValue: UnicodeString);
begin
  Put(APath, TJSONString.Create(AValue));
end;

procedure TJSONConfig.SetValue(const APath: UnicodeString; AValue: Integer);
begin
  Put(APath, TJSONIntegerNumber.Create(AValue));
end;

procedure TJSONConfig.SetValue(const APath: UnicodeString; AValue: Int64);
begin
  Put(APath, TJSONInt64Number.Create(AValue));
end;

procedure TJSONConfig.SetValue(const APath: UnicodeString; AValue: Boolean);
begin
  Put(APath, TJSONBoolean.Create(AValue));
end;

procedure TJSONConfig.SetValue(const APath: UnicodeString; AValue: Double);
begin
  Put(APath, TJSONFloatNumber.Create(AValue));
end;

procedure TJSONConfig.SetValue(const APath: UnicodeString; AValue: TStrings; AsObject: Boolean);
var a: TJSONArray; o: TJSONObject; i: Integer; n, v: string;
begin
  if AsObject then
  begin
    o := TJSONObject.Create;
    for i := 0 to AValue.Count - 1 do
    begin
      AValue.GetNameValue(i, n, v);
      o.Add(n, v);
    end;
    Put(APath, o);
  end
  else
  begin
    a := TJSONArray.Create;
    for i := 0 to AValue.Count - 1 do a.Add(AValue[i]);
    Put(APath, a);
  end;
end;

procedure TJSONConfig.SetDeleteValue(const APath: UnicodeString; const AValue, DefValue: UnicodeString);
begin
  if AValue = DefValue then DeleteValue(APath) else SetValue(APath, AValue);
end;

procedure TJSONConfig.SetDeleteValue(const APath: UnicodeString; AValue, DefValue: Integer);
begin
  if AValue = DefValue then DeleteValue(APath) else SetValue(APath, AValue);
end;

procedure TJSONConfig.SetDeleteValue(const APath: UnicodeString; AValue, DefValue: Int64);
begin
  if AValue = DefValue then DeleteValue(APath) else SetValue(APath, AValue);
end;

procedure TJSONConfig.SetDeleteValue(const APath: UnicodeString; AValue, DefValue: Boolean);
begin
  if AValue = DefValue then DeleteValue(APath) else SetValue(APath, AValue);
end;

procedure TJSONConfig.DeletePath(const APath: UnicodeString);
var p: string; o: TJSONObject; n: UnicodeString; k: Integer;
begin
  p := APath;
  while (Length(p) > 0) and (p[Length(p)] = '/') do SetLength(p, Length(p) - 1);
  o := FindObject(p, False, n);
  if o = nil then Exit;
  k := o.IndexOfName(n);
  if k < 0 then Exit;
  o.Delete(k);
  FModified := True;
end;

procedure TJSONConfig.DeleteValue(const APath: UnicodeString);
begin
  DeletePath(APath);
end;

end.
