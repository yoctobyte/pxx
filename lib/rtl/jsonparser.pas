{ SPDX-License-Identifier: Zlib }
unit jsonparser;
{ JSON text to the objects of fpjson, FPC's unit; using it makes GetJSON work.
  feature-p-json-units }
{$mode objfpc}{$H+}
interface

uses Classes, SysUtils, fpjson, jsonscanner, jsonreader;

type
  TJSONParser = class(TBaseJSONReader)
  private
    FStack: array of TJSONData;   { the arrays and objects that are open }
    FStray: array of Boolean;     { a repeated member that is left out: freed at its end }
    FDepth: Integer;
    FRoot: TJSONData;
    FKey: TJSONStringType;
    function Put(AValue: TJSONData): Boolean;
    procedure PutValue(AValue: TJSONData);
    procedure Open(AValue: TJSONData);
    procedure Close(AType: TJSONType);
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
    { nil for an empty text. The caller owns the result. }
    function Parse: TJSONData;
  end;
  EJSONParser = jsonreader.EJSONParser;

implementation

const
  SErrStructure = 'Structural error';

function TJSONParser.Put(AValue: TJSONData): Boolean;
{ False: AValue has no place, the caller still has it }
var d: TJSONData;
begin
  Result := True;
  if FDepth = 0 then
  begin
    FRoot := AValue;
    Exit;
  end;
  d := FStack[FDepth - 1];
  if d is TJSONArray then TJSONArray(d).Add(AValue)
  else if (joIgnoreDuplicates in Options) and (TJSONObject(d).IndexOfName(FKey) >= 0) then
    Result := False   { the first one counts }
  else TJSONObject(d).Add(FKey, AValue);
end;

procedure TJSONParser.Open(AValue: TJSONData);
var stray: Boolean;
begin
  stray := not Put(AValue);
  if FDepth = Length(FStack) then
  begin
    SetLength(FStack, FDepth * 2 + 8);
    SetLength(FStray, FDepth * 2 + 8);
  end;
  FStack[FDepth] := AValue;
  FStray[FDepth] := stray;
  Inc(FDepth);
end;

procedure TJSONParser.Close(AType: TJSONType);
begin
  if (FDepth = 0) or (FStack[FDepth - 1].JSONType <> AType) then DoError(SErrStructure);
  Dec(FDepth);
  if FStray[FDepth] then FStack[FDepth].Free;
end;

procedure TJSONParser.PutValue(AValue: TJSONData);
begin
  if not Put(AValue) then AValue.Free;
end;

procedure TJSONParser.KeyValue(const AKey: TJSONStringType);
begin
  FKey := AKey;
end;

procedure TJSONParser.StringValue(const AValue: TJSONStringType);
begin
  PutValue(CreateJSON(AValue));
end;

procedure TJSONParser.NullValue;
begin
  PutValue(CreateJSON);
end;

procedure TJSONParser.FloatValue(const AValue: Double);
begin
  PutValue(CreateJSON(AValue));
end;

procedure TJSONParser.BooleanValue(const AValue: Boolean);
begin
  PutValue(CreateJSON(AValue));
end;

procedure TJSONParser.NumberValue(const AValue: TJSONStringType);
begin
end;

procedure TJSONParser.IntegerValue(const AValue: Integer);
begin
  PutValue(CreateJSON(AValue));
end;

procedure TJSONParser.Int64Value(const AValue: Int64);
begin
  PutValue(CreateJSON(AValue));
end;

procedure TJSONParser.QWordValue(const AValue: QWord);
begin
  PutValue(CreateJSON(AValue));
end;

procedure TJSONParser.StartArray;
begin
  Open(CreateJSONArray([]));
end;

procedure TJSONParser.StartObject;
begin
  Open(CreateJSONObject([]));
end;

procedure TJSONParser.EndArray;
begin
  Close(jtArray);
end;

procedure TJSONParser.EndObject;
begin
  Close(jtObject);
end;

function TJSONParser.Parse: TJSONData;
begin
  FRoot := nil;
  FDepth := 0;
  try
    DoExecute;
  except
    while FDepth > 0 do
    begin
      Dec(FDepth);
      if FStray[FDepth] then FStack[FDepth].Free;
    end;
    FreeAndNil(FRoot);
    raise;
  end;
  Result := FRoot;
  FRoot := nil;
end;

procedure ParseStream(AStream: TStream; const AUseUTF8: Boolean; out Data: TJSONData);
var p: TJSONParser;
begin
  Data := nil;
  p := TJSONParser.Create(AStream, AUseUTF8);
  try
    Data := p.Parse;
  finally
    p.Free;
  end;
end;

procedure ParseText(const aJSON: TJSONStringType; const AUseUTF8: Boolean; out Data: TJSONData);
var p: TJSONParser;
begin
  Data := nil;
  p := TJSONParser.Create(aJSON, AUseUTF8);
  try
    Data := p.Parse;
  finally
    p.Free;
  end;
end;

initialization
  if not Assigned(GetJSONParserHandler()) then SetJSONParserHandler(@ParseStream);
  if not Assigned(GetJSONStringParserHandler()) then SetJSONStringParserHandler(@ParseText);
end.
