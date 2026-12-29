{ SPDX-License-Identifier: Zlib }
unit XMLConf;
{ Settings in an XML file, by the interface of fcl-xml: the last part of a path
  is an attribute, the parts before it are elements. A document that cannot be
  read leaves the settings as they were. feature-p-xml-units }
{$mode objfpc}{$H+}
interface

uses SysUtils, Classes, dom, xmlread, xmlwrite;

resourcestring
  SWrongRootName = 'XML file has wrong root element name: expected "%s" but was "%s"';

type
  EXMLConfigError = class(Exception);

  TXMLConfig = class(TComponent)
  private
    FFilename: string;
    FStartEmpty: Boolean;
    FRootName: DOMString;
    FKeys: array of DOMString;     { the open keys, outermost first }
    procedure OpenFile(const AFilename: string);
    procedure SetFilename(const AFilename: string);
    procedure SetStartEmpty(AValue: Boolean);
    procedure SetRootName(const AValue: DOMString);
    procedure NewDoc;
    procedure TakeDoc(d: TXMLDocument; check: Boolean);
    function Descend(from: TDOMElement; const path: DOMString; make: Boolean): TDOMElement;
    function KeyNode(make: Boolean): TDOMElement;
    function Locate(const APath: DOMString; out Ident: DOMString; make: Boolean): TDOMElement;
  protected
    Doc: TXMLDocument;
    FModified: Boolean;
    FReadOnly: Boolean;
    procedure Loaded; override;
  public
    constructor Create(AOwner: TComponent); override;
    destructor Destroy; override;
    procedure Clear;
    procedure Flush;
    procedure OpenKey(const aPath: DOMString);
    procedure CloseKey;
    procedure ResetKey;
    procedure SaveToFile(const AFileName: string);
    procedure SaveToStream(S: TStream);
    procedure LoadFromFile(const AFileName: string);
    procedure LoadFromStream(S: TStream);
    function GetValue(const APath: DOMString; const ADefault: DOMString): DOMString; overload;
    function GetValue(const APath: DOMString; ADefault: Integer): Integer; overload;
    function GetValue(const APath: DOMString; ADefault: Boolean): Boolean; overload;
    procedure SetValue(const APath: DOMString; const AValue: DOMString); overload;
    procedure SetValue(const APath: DOMString; AValue: Integer); overload;
    procedure SetValue(const APath: DOMString; AValue: Boolean); overload;
    procedure SetDeleteValue(const APath: DOMString; const AValue, DefValue: DOMString); overload;
    procedure SetDeleteValue(const APath: DOMString; AValue, DefValue: Integer); overload;
    procedure SetDeleteValue(const APath: DOMString; AValue, DefValue: Boolean); overload;
    procedure DeletePath(const APath: DOMString);
    procedure DeleteValue(const APath: DOMString);
    property Modified: Boolean read FModified;
  published
    property Filename: string read FFilename write SetFilename;
    property StartEmpty: Boolean read FStartEmpty write SetStartEmpty;
    property RootName: DOMString read FRootName write SetRootName;
    property ReadOnly: Boolean read FReadOnly write FReadOnly;
  end;

implementation

const BoolText: array[Boolean] of string = ('False', 'True');

constructor TXMLConfig.Create(AOwner: TComponent);
begin
  inherited Create(AOwner);
  FRootName := 'CONFIG';
  NewDoc;
end;

destructor TXMLConfig.Destroy;
begin
  if Doc <> nil then
  begin
    Flush;
    Doc.Free;
  end;
  inherited Destroy;
end;

procedure TXMLConfig.NewDoc;
var d: TXMLDocument;
begin
  d := TXMLDocument.Create;
  d.AppendChild(d.CreateElement(FRootName));
  Doc.Free;
  Doc := d;
end;

{ d becomes the settings. A stream must have the right root; a file may have any,
  as in fpc. }
procedure TXMLConfig.TakeDoc(d: TXMLDocument; check: Boolean);
var n: string;
begin
  n := d.DocumentElement.NodeName;
  if check and (n <> FRootName) then
  begin
    d.Free;
    raise EXMLConfigError.CreateFmt(SWrongRootName, [FRootName, n]);
  end;
  Doc.Free;
  Doc := d;
  FModified := False;
end;

procedure TXMLConfig.Loaded;
begin
  inherited Loaded;
  if FFilename <> '' then OpenFile(FFilename);
end;

procedure TXMLConfig.Clear;
begin
  Doc.ReplaceChild(Doc.CreateElement(FRootName), Doc.DocumentElement).Free;
end;

procedure TXMLConfig.Flush;
begin
  if FModified and not FReadOnly and (FFilename <> '') then SaveToFile(FFilename);
end;

procedure TXMLConfig.SaveToFile(const AFileName: string);
var f: TFileStream;
begin
  f := TFileStream.Create(AFileName, fmCreate);
  try
    SaveToStream(f);
    FFilename := AFileName;
  finally
    f.Free;
  end;
end;

procedure TXMLConfig.SaveToStream(S: TStream);
begin
  WriteXMLFile(Doc, S);
  FModified := False;
end;

procedure TXMLConfig.LoadFromFile(const AFileName: string);
var d: TXMLDocument;
begin
  ReadXMLFile(d, AFileName);
  TakeDoc(d, False);
  FFilename := AFileName;
end;

procedure TXMLConfig.LoadFromStream(S: TStream);
var d: TXMLDocument;
begin
  ReadXMLFile(d, S);
  TakeDoc(d, True);
end;

procedure TXMLConfig.OpenFile(const AFilename: string);
begin
  if FileExists(AFilename) and not FStartEmpty then
    LoadFromFile(AFilename)
  else
  begin
    FFilename := AFilename;
    NewDoc;
  end;
end;

procedure TXMLConfig.SetFilename(const AFilename: string);
begin
  if AFilename = FFilename then Exit;
  Flush;
  if csLoading in ComponentState then FFilename := AFilename
  else OpenFile(AFilename);
end;

procedure TXMLConfig.SetStartEmpty(AValue: Boolean);
begin
  if AValue = FStartEmpty then Exit;
  FStartEmpty := AValue;
  if not AValue and not FModified then OpenFile(FFilename);
end;

procedure TXMLConfig.SetRootName(const AValue: DOMString);
var old, root: TDOMElement;
begin
  if AValue = FRootName then Exit;
  FRootName := AValue;
  if (csLoading in ComponentState) or (csDesigning in ComponentState) then Exit;
  old := Doc.DocumentElement;
  root := Doc.CreateElement(AValue);
  while old.FirstChild <> nil do root.AppendChild(old.FirstChild);
  Doc.ReplaceChild(root, old).Free;
  FModified := True;
end;

{ --- paths --- }

{ the element at path; nil when a part is missing or empty }
function TXMLConfig.Descend(from: TDOMElement; const path: DOMString; make: Boolean): TDOMElement;
var i, st: Integer; n: DOMString; c: TDOMNode;
begin
  Result := from;
  i := 1;
  if Copy(path, 1, 1) = '/' then i := 2;
  while (Result <> nil) and (i <= Length(path)) do
  begin
    st := i;
    while (i <= Length(path)) and (path[i] <> '/') do Inc(i);
    n := Copy(path, st, i - st);
    Inc(i);
    if n = '' then begin Result := nil; Exit; end;
    c := Result.FirstChild;
    while (c <> nil) and ((c.NodeType <> ELEMENT_NODE) or (c.NodeName <> n)) do c := c.NextSibling;
    if (c = nil) and make then
    begin
      c := Doc.CreateElement(n);
      Result.AppendChild(c);
    end;
    Result := TDOMElement(c);
  end;
end;

function TXMLConfig.KeyNode(make: Boolean): TDOMElement;
var i: Integer;
begin
  Result := Doc.DocumentElement;
  for i := 0 to High(FKeys) do
  begin
    if Copy(FKeys[i], 1, 1) = '/' then Result := Doc.DocumentElement;
    if Result <> nil then Result := Descend(Result, FKeys[i], make);
  end;
end;

function TXMLConfig.Locate(const APath: DOMString; out Ident: DOMString; make: Boolean): TDOMElement;
var p: Integer; from: TDOMElement;
begin
  p := Length(APath);
  while (p > 0) and (APath[p] <> '/') do Dec(p);
  Ident := Copy(APath, p + 1, MaxInt);
  if Copy(APath, 1, 1) = '/' then from := Doc.DocumentElement else from := KeyNode(make);
  if from = nil then Result := nil
  else Result := Descend(from, Copy(APath, 1, p - 1), make);
  if make and ((Result = nil) or (APath = '')) then
    raise EXMLConfigError.CreateFmt('Invalid path "%s"', [APath]);
end;

procedure TXMLConfig.OpenKey(const aPath: DOMString);
begin
  if aPath = '' then Exit;
  SetLength(FKeys, Length(FKeys) + 1);
  FKeys[High(FKeys)] := aPath;
end;

procedure TXMLConfig.CloseKey;
begin
  if Length(FKeys) > 0 then SetLength(FKeys, Length(FKeys) - 1);
end;

procedure TXMLConfig.ResetKey;
begin
  SetLength(FKeys, 0);
end;

{ --- values --- }

function TXMLConfig.GetValue(const APath: DOMString; const ADefault: DOMString): DOMString;
var e: TDOMElement; id: DOMString;
begin
  Result := ADefault;
  e := Locate(APath, id, False);
  if (e <> nil) and e.hasAttribute(id) then Result := e.GetAttribute(id);
end;

function TXMLConfig.GetValue(const APath: DOMString; ADefault: Integer): Integer;
begin
  Result := StrToIntDef(GetValue(APath, DOMString('')), ADefault);
end;

function TXMLConfig.GetValue(const APath: DOMString; ADefault: Boolean): Boolean;
var s: string;
begin
  s := GetValue(APath, DOMString(''));
  if SameText(s, 'TRUE') then Result := True
  else if SameText(s, 'FALSE') then Result := False
  else Result := ADefault;
end;

procedure TXMLConfig.SetValue(const APath: DOMString; const AValue: DOMString);
var e: TDOMElement; id: DOMString;
begin
  e := Locate(APath, id, True);
  if not e.hasAttribute(id) or (e.GetAttribute(id) <> AValue) then
  begin
    e.SetAttribute(id, AValue);
    FModified := True;
  end;
end;

procedure TXMLConfig.SetValue(const APath: DOMString; AValue: Integer);
begin
  SetValue(APath, DOMString(IntToStr(AValue)));
end;

procedure TXMLConfig.SetValue(const APath: DOMString; AValue: Boolean);
begin
  SetValue(APath, DOMString(BoolText[AValue]));
end;

procedure TXMLConfig.SetDeleteValue(const APath: DOMString; const AValue, DefValue: DOMString);
begin
  if AValue = DefValue then DeleteValue(APath) else SetValue(APath, AValue);
end;

procedure TXMLConfig.SetDeleteValue(const APath: DOMString; AValue, DefValue: Integer);
begin
  if AValue = DefValue then DeleteValue(APath) else SetValue(APath, AValue);
end;

procedure TXMLConfig.SetDeleteValue(const APath: DOMString; AValue, DefValue: Boolean);
begin
  if AValue = DefValue then DeleteValue(APath) else SetValue(APath, AValue);
end;

procedure TXMLConfig.DeletePath(const APath: DOMString);
var e: TDOMElement;
begin
  if Copy(APath, 1, 1) = '/' then e := Doc.DocumentElement else e := KeyNode(False);
  if e <> nil then e := Descend(e, APath, False);
  if (e = nil) or (e.ParentNode = nil) or (e = Doc.DocumentElement) then Exit;
  e.ParentNode.RemoveChild(e).Free;
  FModified := True;
end;

{ elements that end up empty go with the value }
procedure TXMLConfig.DeleteValue(const APath: DOMString);
var e, p: TDOMNode; id: DOMString;
begin
  e := Locate(APath, id, False);
  if (e = nil) or not TDOMElement(e).hasAttribute(id) then Exit;
  TDOMElement(e).RemoveAttribute(id);
  FModified := True;
  while (e.FirstChild = nil) and (e.ParentNode <> nil) and (e.ParentNode.ParentNode <> nil) and
        not e.HasAttributes do
  begin
    p := e.ParentNode;
    e.Free;
    e := p;
  end;
end;

end.
