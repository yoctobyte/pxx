{ SPDX-License-Identifier: Zlib }
unit xmlwrite;
{ Writes a DOM tree as XML text in UTF-8, with the layout of fcl-xml: two spaces
  a level, and nothing added inside an element that begins with text.
  feature-p-xml-units }
{$mode objfpc}{$H+}
interface

uses Classes, SysUtils, dom;

type
  TXMLWriter = class(TObject)
  private
    FStream: TStream;
    FBuf: string;
    FUsed: Integer;
    FNesting: Integer;
    FInsideTextNode: Boolean;
    FNames: array of DOMString;
    FIndentSize: Integer;
    FUseTab: Boolean;
    FLineBreak: DOMString;
    procedure Put(const s: string);
    procedure PutIndent(n: Integer);
    procedure PutEscaped(const s: string; attr: Boolean);
    procedure PutLines(const s: string);
  public
    constructor Create(AStream: TStream);
    destructor Destroy; override;
    procedure Flush;
    procedure WriteXMLDecl(const aVersion, aEncoding: XMLString; aStandalone: Integer); virtual;
    procedure WriteStartElement(const Name: XMLString); virtual;
    procedure WriteEndElement(shortForm: Boolean); virtual;
    procedure WriteProcessingInstruction(const Target, Data: XMLString); virtual;
    procedure WriteEntityRef(const Name: XMLString); virtual;
    procedure WriteAttributeString(const Name, Value: XMLString); virtual;
    procedure WriteDocType(const Name, PubId, SysId, Subset: XMLString); virtual;
    procedure WriteString(const Text: XMLString); virtual;
    procedure WriteCDATA(const Text: XMLString); virtual;
    procedure WriteComment(const Text: XMLString); virtual;
    property UseTab: Boolean read FUseTab write FUseTab;
    property IndentSize: Integer read FIndentSize write FIndentSize;
    property LineBreak: XMLString read FLineBreak write FLineBreak;
  end;

  TDOMWriter = class(TXMLWriter)
  private
    procedure StartTag(e: TDOMElement);
    procedure WriteElement(e: TDOMElement);
  public
    constructor Create(AStream: TStream; aNode: TDOMNode);
    procedure WriteNode(Node: TDOMNode);
  end;

procedure WriteXMLFile(doc: TXMLDocument; const AFileName: string); overload;
procedure WriteXMLFile(doc: TXMLDocument; var AFile: Text); overload;
procedure WriteXMLFile(doc: TXMLDocument; AStream: TStream); overload;
procedure WriteXML(Element: TDOMNode; const AFileName: string); overload;
procedure WriteXML(Element: TDOMNode; var AFile: Text); overload;
procedure WriteXML(Element: TDOMNode; AStream: TStream); overload;

implementation

const BufSize = 8192;

constructor TXMLWriter.Create(AStream: TStream);
begin
  inherited Create;
  FStream := AStream;
  SetLength(FBuf, BufSize);
  FIndentSize := 2;
  FLineBreak := LineEnding;
end;

destructor TXMLWriter.Destroy;
begin
  Flush;
  inherited Destroy;
end;

procedure TXMLWriter.Flush;
begin
  if FUsed > 0 then FStream.WriteBuffer(FBuf[1], FUsed);
  FUsed := 0;
end;

procedure TXMLWriter.Put(const s: string);
begin
  if s = '' then Exit;
  if FUsed + Length(s) > BufSize then Flush;
  if Length(s) > BufSize then
    FStream.WriteBuffer(s[1], Length(s))
  else
  begin
    Move(s[1], FBuf[FUsed + 1], Length(s));
    Inc(FUsed, Length(s));
  end;
end;

procedure TXMLWriter.PutIndent(n: Integer);
begin
  if FUseTab then Put(FLineBreak + StringOfChar(#9, n * FIndentSize))
  else Put(FLineBreak + StringOfChar(' ', n * FIndentSize));
end;

{ a line end of the text is written as one of the system }
procedure TXMLWriter.PutLines(const s: string);
var i, st: Integer;
begin
  st := 1;
  i := 1;
  while i <= Length(s) do
  begin
    if s[i] in [#10, #13] then
    begin
      Put(Copy(s, st, i - st));
      Put(FLineBreak);
      if (s[i] = #13) and (i < Length(s)) and (s[i + 1] = #10) then Inc(i);
      st := i + 1;
    end;
    Inc(i);
  end;
  Put(Copy(s, st, MaxInt));
end;

procedure TXMLWriter.PutEscaped(const s: string; attr: Boolean);
var i, st: Integer; r: string;
begin
  st := 1;
  i := 1;
  while i <= Length(s) do
  begin
    r := '';
    case s[i] of
      '<': r := '&lt;';
      '>': r := '&gt;';
      '&': r := '&amp;';
      '"': if attr then r := '&quot;';
      #9: if attr then r := '&#x9;';
      #10: if attr then r := '&#xA;' else r := FLineBreak;
      #13: if attr then r := '&#xD;'
           else
           begin
             r := FLineBreak;
             if (i < Length(s)) and (s[i + 1] = #10) then
             begin
               Put(Copy(s, st, i - st));
               st := i + 1;
               Inc(i);
             end;
           end;
      #0..#8, #11, #12, #14..#31: raise EConvertError.Create('Illegal character');
    end;
    if r <> '' then
    begin
      Put(Copy(s, st, i - st));
      Put(r);
      st := i + 1;
    end;
    Inc(i);
  end;
  Put(Copy(s, st, MaxInt));
end;

procedure TXMLWriter.WriteXMLDecl(const aVersion, aEncoding: XMLString; aStandalone: Integer);
begin
  Put('<?xml version="' + aVersion + '" encoding="' + aEncoding + '"');
  if aStandalone > 0 then Put(' standalone="yes"')
  else if aStandalone = 0 then Put(' standalone="no"');
  Put('?>');
end;

procedure TXMLWriter.WriteStartElement(const Name: XMLString);
begin
  if not FInsideTextNode then PutIndent(FNesting);
  Inc(FNesting);
  if FNesting >= Length(FNames) then SetLength(FNames, FNesting * 2 + 8);
  FNames[FNesting] := Name;
  Put('<' + Name);
end;

procedure TXMLWriter.WriteEndElement(shortForm: Boolean);
begin
  if shortForm then Put('/>') else Put('</' + FNames[FNesting] + '>');
  FNames[FNesting] := '';
  Dec(FNesting);
end;

procedure TXMLWriter.WriteProcessingInstruction(const Target, Data: XMLString);
begin
  if not FInsideTextNode then PutIndent(FNesting);
  Put('<?' + Target);
  if Data <> '' then
  begin
    Put(' ');
    PutLines(Data);
  end;
  Put('?>');
end;

procedure TXMLWriter.WriteEntityRef(const Name: XMLString);
begin
  Put('&' + Name + ';');
end;

procedure TXMLWriter.WriteAttributeString(const Name, Value: XMLString);
begin
  Put(' ' + Name + '="');
  PutEscaped(Value, True);
  Put('"');
end;

procedure TXMLWriter.WriteDocType(const Name, PubId, SysId, Subset: XMLString);

  procedure Quoted(const s: string);
  begin
    if Pos('"', s) > 0 then Put('''' + s + '''') else Put('"' + s + '"');
  end;

begin
  PutIndent(0);
  Put('<!DOCTYPE ' + Name);
  if PubId <> '' then
  begin
    Put(' PUBLIC ');
    Quoted(PubId);
    Put(' ');
    Quoted(SysId);
  end
  else if SysId <> '' then
  begin
    Put(' SYSTEM ');
    Quoted(SysId);
  end;
  if Subset <> '' then
  begin
    Put(' [');
    PutLines(Subset);
    Put(']');
  end;
  Put('>');
end;

procedure TXMLWriter.WriteString(const Text: XMLString);
begin
  PutEscaped(Text, False);
end;

procedure TXMLWriter.WriteCDATA(const Text: XMLString);
begin
  if not FInsideTextNode then PutIndent(FNesting);
  Put('<![CDATA[');
  PutLines(StringReplace(Text, ']]>', ']]]]><![CDATA[>', [rfReplaceAll]));
  Put(']]>');
end;

procedure TXMLWriter.WriteComment(const Text: XMLString);
begin
  if not FInsideTextNode then PutIndent(FNesting);
  Put('<!--');
  PutLines(Text);
  Put('-->');
end;

{ --- TDOMWriter --- }

constructor TDOMWriter.Create(AStream: TStream; aNode: TDOMNode);
begin
  inherited Create(AStream);
end;

{ the tag with its attributes; an element made with a namespace gets the
  declarations its text needs }
procedure TDOMWriter.StartTag(e: TDOMElement);
var i, k: Integer; a: TDOMAttr; pre, uri, q: DOMString; done: TStringList;

  function InScope(const p: DOMString): DOMString;
  var n: TDOMNode; x: TDOMAttr;
  begin
    Result := '';
    n := e.ParentNode;
    while n is TDOMElement do
    begin
      if p = '' then x := TDOMElement(n).GetAttributeNode('xmlns')
      else x := TDOMElement(n).GetAttributeNode('xmlns:' + p);
      if x <> nil then begin Result := x.Value; Exit; end;
      if (nfLevel2 in n.Flags) and (n.Prefix = p) then begin Result := n.NamespaceURI; Exit; end;
      if (p <> '') and n.HasAttributes then
        for k := 0 to Integer(n.Attributes.Length) - 1 do
          if n.Attributes[k].Prefix = p then begin Result := n.Attributes[k].NamespaceURI; Exit; end;
      n := n.ParentNode;
    end;
  end;

  procedure Declare(const p, u: DOMString);
  begin
    if (p = 'xml') or (p = 'xmlns') or (done.IndexOf(p) >= 0) then Exit;
    done.Add(p);
    if p = '' then q := 'xmlns' else q := 'xmlns:' + p;
    if e.GetAttributeNode(q) <> nil then Exit;    { it says so itself }
    if InScope(p) <> u then WriteAttributeString(q, u);
  end;

begin
  WriteStartElement(e.TagName);
  if nfLevel2 in e.Flags then
  begin
    done := TStringList.Create;
    try
      done.CaseSensitive := True;
      Declare(e.Prefix, e.NamespaceURI);
      if e.HasAttributes then
        for i := 0 to Integer(e.Attributes.Length) - 1 do
        begin
          a := TDOMAttr(e.Attributes[i]);
          pre := a.Prefix;
          uri := a.NamespaceURI;
          if (pre <> '') and (uri <> '') then Declare(pre, uri);
        end;
    finally
      done.Free;
    end;
  end;
  if e.HasAttributes then
    for i := 0 to Integer(e.Attributes.Length) - 1 do
    begin
      a := TDOMAttr(e.Attributes[i]);
      if a.Specified then WriteAttributeString(a.Name, a.Value);
    end;
end;

procedure TDOMWriter.WriteElement(e: TDOMElement);
var c: TDOMNode; saved: Boolean;
begin
  StartTag(e);
  c := e.FirstChild;
  if c = nil then
  begin
    WriteEndElement(True);
    Exit;
  end;
  saved := FInsideTextNode;
  Put('>');
  FInsideTextNode := c.NodeType in [TEXT_NODE, CDATA_SECTION_NODE];
  while c <> nil do
  begin
    WriteNode(c);
    c := c.NextSibling;
  end;
  if not (e.LastChild.NodeType in [TEXT_NODE, CDATA_SECTION_NODE]) then PutIndent(FNesting - 1);
  FInsideTextNode := saved;
  WriteEndElement(False);
end;

procedure TDOMWriter.WriteNode(Node: TDOMNode);
var c: TDOMNode; d: TDOMDocument; t: TDOMDocumentType;
begin
  case Node.NodeType of
    ELEMENT_NODE: WriteElement(TDOMElement(Node));
    ATTRIBUTE_NODE: WriteAttributeString(Node.NodeName, Node.NodeValue);
    TEXT_NODE: WriteString(TDOMText(Node).Data);
    CDATA_SECTION_NODE: WriteCDATA(TDOMText(Node).Data);
    ENTITY_REFERENCE_NODE: WriteEntityRef(Node.NodeName);
    PROCESSING_INSTRUCTION_NODE: WriteProcessingInstruction(Node.NodeName, Node.NodeValue);
    COMMENT_NODE: WriteComment(Node.NodeValue);
    DOCUMENT_TYPE_NODE:
      begin
        t := TDOMDocumentType(Node);
        WriteDocType(t.Name, t.PublicID, t.SystemID, t.InternalSubset);
      end;
    DOCUMENT_FRAGMENT_NODE:
      begin
        c := Node.FirstChild;
        while c <> nil do begin WriteNode(c); c := c.NextSibling; end;
      end;
    DOCUMENT_NODE:
      begin
        d := TDOMDocument(Node);
        if d.XMLStandalone then WriteXMLDecl(d.XMLVersion, 'utf-8', 1)
        else WriteXMLDecl(d.XMLVersion, 'utf-8', -1);
        c := Node.FirstChild;
        while c <> nil do begin WriteNode(c); c := c.NextSibling; end;
        Put(FLineBreak);
      end;
  end;
end;

{ --- the six ways to call it --- }

procedure WriteXML(Element: TDOMNode; AStream: TStream);
var w: TDOMWriter;
begin
  w := TDOMWriter.Create(AStream, Element);
  try
    w.WriteNode(Element);
  finally
    w.Free;
  end;
end;

procedure WriteXML(Element: TDOMNode; const AFileName: string);
var f: TFileStream;
begin
  f := TFileStream.Create(AFileName, fmCreate);
  try
    WriteXML(Element, f);
  finally
    f.Free;
  end;
end;

procedure WriteXML(Element: TDOMNode; var AFile: Text);
var s: TStringStream;
begin
  s := TStringStream.Create('');
  try
    WriteXML(Element, s);
    Write(AFile, s.DataString);
  finally
    s.Free;
  end;
end;

procedure WriteXMLFile(doc: TXMLDocument; AStream: TStream);
begin
  WriteXML(doc, AStream);
end;

procedure WriteXMLFile(doc: TXMLDocument; const AFileName: string);
begin
  WriteXML(doc, AFileName);
end;

procedure WriteXMLFile(doc: TXMLDocument; var AFile: Text);
begin
  WriteXML(doc, AFile);
end;

end.
