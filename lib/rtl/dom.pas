{ SPDX-License-Identifier: Zlib }
unit dom;
{ The document object model of fcl-xml, by its interface. Strings are UTF-8
  here (DOMString = UnicodeString, which is string), and Length of a text node
  counts bytes. A document owns every node made for it, attached or not.
  feature-p-xml-units }
{$mode objfpc}{$H+}
interface

uses SysUtils, Classes;

const
  INDEX_SIZE_ERR = 1;
  DOMSTRING_SIZE_ERR = 2;
  HIERARCHY_REQUEST_ERR = 3;
  WRONG_DOCUMENT_ERR = 4;
  INVALID_CHARACTER_ERR = 5;
  NO_DATA_ALLOWED_ERR = 6;
  NO_MODIFICATION_ALLOWED_ERR = 7;
  NOT_FOUND_ERR = 8;
  NOT_SUPPORTED_ERR = 9;
  INUSE_ATTRIBUTE_ERR = 10;
  INVALID_STATE_ERR = 11;
  SYNTAX_ERR = 12;
  INVALID_MODIFICATION_ERR = 13;
  NAMESPACE_ERR = 14;
  INVALID_ACCESS_ERR = 15;

  ELEMENT_NODE = 1;
  ATTRIBUTE_NODE = 2;
  TEXT_NODE = 3;
  CDATA_SECTION_NODE = 4;
  ENTITY_REFERENCE_NODE = 5;
  ENTITY_NODE = 6;
  PROCESSING_INSTRUCTION_NODE = 7;
  COMMENT_NODE = 8;
  DOCUMENT_NODE = 9;
  DOCUMENT_TYPE_NODE = 10;
  DOCUMENT_FRAGMENT_NODE = 11;
  NOTATION_NODE = 12;

  stduri_xml = 'http://www.w3.org/XML/1998/namespace';
  stduri_xmlns = 'http://www.w3.org/2000/xmlns/';

type
  TDOMDocument = class;
  TDOMNodeList = class;
  TDOMNamedNodeMap = class;
  TDOMAttr = class;
  TDOMElement = class;
  TDOMText = class;
  TDOMComment = class;
  TDOMCDATASection = class;
  TDOMDocumentType = class;
  TDOMEntityReference = class;
  TDOMProcessingInstruction = class;

  DOMString = UnicodeString;
  PDOMString = ^DOMString;
  XMLString = DOMString;

  EDOMError = class(Exception)
  public
    Code: Integer;
    constructor Create(ACode: Integer; const ASituation: string);
  end;
  EDOMIndexSize = class(EDOMError)
  public
    constructor Create(const ASituation: string);
  end;
  EDOMHierarchyRequest = class(EDOMError)
  public
    constructor Create(const ASituation: string);
  end;
  EDOMWrongDocument = class(EDOMError)
  public
    constructor Create(const ASituation: string);
  end;
  EDOMNotFound = class(EDOMError)
  public
    constructor Create(const ASituation: string);
  end;
  EDOMNotSupported = class(EDOMError)
  public
    constructor Create(const ASituation: string);
  end;
  EDOMInUseAttribute = class(EDOMError)
  public
    constructor Create(const ASituation: string);
  end;
  EDOMInvalidState = class(EDOMError)
  public
    constructor Create(const ASituation: string);
  end;
  EDOMSyntax = class(EDOMError)
  public
    constructor Create(const ASituation: string);
  end;
  EDOMInvalidModification = class(EDOMError)
  public
    constructor Create(const ASituation: string);
  end;
  EDOMNamespace = class(EDOMError)
  public
    constructor Create(const ASituation: string);
  end;
  EDOMInvalidAccess = class(EDOMError)
  public
    constructor Create(const ASituation: string);
  end;

  TNodeFlagEnum = (nfReadonly, nfRecycled, nfLevel2, nfIgnorableWS, nfSpecified, nfDestroying, nfFirstChild);
  TNodeFlags = set of TNodeFlagEnum;

  TDOMNode = class
  protected
    FFlags: TNodeFlags;
    FParentNode: TDOMNode;
    FPreviousSibling, FNextSibling: TDOMNode;
    FOwnerDocument: TDOMDocument;
    FAllPrev, FAllNext: TDOMNode;      { every node of the document }
    function GetNodeName: DOMString; virtual; abstract;
    function GetNodeValue: DOMString; virtual;
    function GetParentNode: TDOMNode; virtual;
    procedure SetNodeValue(const AValue: DOMString); virtual;
    function GetFirstChild: TDOMNode; virtual;
    function GetLastChild: TDOMNode; virtual;
    function GetPreviousSibling: TDOMNode; virtual;
    function GetAttributes: TDOMNamedNodeMap; virtual;
    function GetNodeType: Integer; virtual; abstract;
    function GetTextContent: DOMString; virtual;
    procedure SetTextContent(const AValue: DOMString); virtual;
    function GetLocalName: DOMString; virtual;
    function GetNamespaceURI: DOMString; virtual;
    function GetPrefix: DOMString; virtual;
    procedure SetPrefix(const Value: DOMString); virtual;
    function GetOwnerDocument: TDOMDocument; virtual;
    function GetBaseURI: DOMString;
    procedure Changing;
  public
    constructor Create(AOwner: TDOMDocument);
    destructor Destroy; override;
    function GetChildNodes: TDOMNodeList; virtual;
    property NodeName: DOMString read GetNodeName;
    property NodeValue: DOMString read GetNodeValue write SetNodeValue;
    property NodeType: Integer read GetNodeType;
    property ParentNode: TDOMNode read GetParentNode;
    property FirstChild: TDOMNode read GetFirstChild;
    property LastChild: TDOMNode read GetLastChild;
    property ChildNodes: TDOMNodeList read GetChildNodes;
    property PreviousSibling: TDOMNode read GetPreviousSibling;
    property NextSibling: TDOMNode read FNextSibling;
    property Attributes: TDOMNamedNodeMap read GetAttributes;
    property OwnerDocument: TDOMDocument read GetOwnerDocument;
    function InsertBefore(NewChild, RefChild: TDOMNode): TDOMNode; virtual;
    function ReplaceChild(NewChild, OldChild: TDOMNode): TDOMNode; virtual;
    function DetachChild(OldChild: TDOMNode): TDOMNode; virtual;
    function RemoveChild(OldChild: TDOMNode): TDOMNode;
    function AppendChild(NewChild: TDOMNode): TDOMNode;
    function HasChildNodes: Boolean; virtual;
    function CloneNode(deep: Boolean): TDOMNode; overload; virtual;
    function CloneNode(deep: Boolean; ACloneOwner: TDOMDocument): TDOMNode; overload; virtual;
    function IsSupported(const Feature, Version: DOMString): Boolean;
    function HasAttributes: Boolean; virtual;
    procedure Normalize; virtual;
    property NamespaceURI: DOMString read GetNamespaceURI;
    property LocalName: DOMString read GetLocalName;
    property Prefix: DOMString read GetPrefix write SetPrefix;
    property TextContent: DOMString read GetTextContent write SetTextContent;
    function LookupPrefix(const nsURI: DOMString): DOMString;
    function LookupNamespaceURI(const APrefix: DOMString): DOMString;
    function IsDefaultNamespace(const nsURI: DOMString): Boolean;
    property baseURI: DOMString read GetBaseURI;
    function FindNode(const ANodeName: DOMString): TDOMNode; virtual;
    function CompareName(const name: DOMString): Integer; virtual;
    procedure SetReadOnly(Value: Boolean);
    property Flags: TNodeFlags read FFlags;
  end;
  TDOMNodeClass = class of TDOMNode;
  TDOMElementClass = class of TDOMElement;

  TDOMNode_WithChildren = class(TDOMNode)
  protected
    FFirstChild, FLastChild: TDOMNode;
    FChildNodes: TDOMNodeList;
    function GetFirstChild: TDOMNode; override;
    function GetLastChild: TDOMNode; override;
    procedure CloneChildren(ACopy: TDOMNode; ACloneOwner: TDOMDocument);
    procedure FreeChildren;
    function GetTextContent: DOMString; override;
    procedure SetTextContent(const AValue: DOMString); override;
  public
    destructor Destroy; override;
    function GetChildNodes: TDOMNodeList; override;
    function InsertBefore(NewChild, RefChild: TDOMNode): TDOMNode; override;
    function ReplaceChild(NewChild, OldChild: TDOMNode): TDOMNode; override;
    function DetachChild(OldChild: TDOMNode): TDOMNode; override;
    function HasChildNodes: Boolean; override;
    function FindNode(const ANodeName: DOMString): TDOMNode; override;
    procedure InternalAppend(NewChild: TDOMNode);
  end;

  TXMLVersion = (xmlVersionUnknown, xmlVersion10, xmlVersion11);

  TDOMNode_TopLevel = class(TDOMNode_WithChildren)
  protected
    FInputEncoding, FXMLEncoding, FURI: DOMString;
    FXMLVersion: TXMLVersion;
    function GetXMLVersion: DOMString;
  public
    property InputEncoding: DOMString read FInputEncoding;
    property XMLEncoding: DOMString read FXMLEncoding;
    procedure SetHeaderData(aXmlVersion: TXMLVersion; const aXmlEncoding: DOMString);
  end;

  TFilterResult = (frFalse, frNorecurseFalse, frTrue, frNorecurseTrue);

  TDOMNodeList = class(TObject)
  protected
    FNode: TDOMNode;
    FDoc: TDOMDocument;       { the node may be gone before the list }
    FRevision: Integer;
    FList: TFPList;
    FIsChildList: Boolean;
    function GetCount: LongWord;
    function GetItem(index: LongWord): TDOMNode;
    function NodeFilter(aNode: TDOMNode): TFilterResult; virtual;
    procedure BuildList; virtual;
  public
    constructor Create(ANode: TDOMNode);
    destructor Destroy; override;
    property Item[index: LongWord]: TDOMNode read GetItem; default;
    property Count: LongWord read GetCount;
    property Length: LongWord read GetCount;
  end;

  TDOMElementList = class(TDOMNodeList)
  protected
    FFilter, FNSFilter: DOMString;
    FMatchNS, FAll: Boolean;
    function NodeFilter(aNode: TDOMNode): TFilterResult; override;
  public
    constructor Create(ANode: TDOMNode; const AFilter: DOMString); overload;
    constructor Create(ANode: TDOMNode; const nsURI, localName: DOMString); overload;
    destructor Destroy; override;
  end;

  { sorted by the length of the name, then by its characters }
  TDOMNamedNodeMap = class(TObject)
  protected
    FOwner: TDOMNode;
    FList: TFPList;
    function GetItem(index: LongWord): TDOMNode;
    function GetLength: LongWord;
    function Find(const name: DOMString; out Index: LongWord): Boolean;
    function FindNS(const nsURI, aLocal: DOMString): Integer;
    function Delete(index: LongWord): TDOMNode; virtual;
    function InternalRemove(const name: DOMString): TDOMNode;
    function ValidateInsert(arg: TDOMNode): Integer; virtual;
  public
    constructor Create(AOwner: TDOMNode);
    destructor Destroy; override;
    function GetNamedItem(const name: DOMString): TDOMNode;
    function SetNamedItem(arg: TDOMNode): TDOMNode; virtual;
    function RemoveNamedItem(const name: DOMString): TDOMNode;
    function getNamedItemNS(const namespaceURI, localName: DOMString): TDOMNode; virtual;
    function setNamedItemNS(arg: TDOMNode): TDOMNode; virtual;
    function removeNamedItemNS(const namespaceURI, localName: DOMString): TDOMNode; virtual;
    property Item[index: LongWord]: TDOMNode read GetItem; default;
    property Length: LongWord read GetLength;
  end;

  TDOMCharacterData = class(TDOMNode)
  private
    FNodeValue: DOMString;
  protected
    function GetLength: LongWord;
    function GetNodeValue: DOMString; override;
    procedure SetNodeValue(const AValue: DOMString); override;
  public
    property Data: DOMString read FNodeValue write SetNodeValue;
    property Length: LongWord read GetLength;
    function SubstringData(offset, count: LongWord): DOMString;
    procedure AppendData(const arg: DOMString);
    procedure InsertData(offset: LongWord; const arg: DOMString);
    procedure DeleteData(offset, count: LongWord);
    procedure ReplaceData(offset, count: LongWord; const arg: DOMString);
  end;

  TDOMImplementation = class
  public
    function HasFeature(const feature, version: DOMString): Boolean;
    function CreateDocumentType(const QualifiedName, PublicID, SystemID: DOMString): TDOMDocumentType;
    function CreateDocument(const NamespaceURI, QualifiedName: DOMString; doctype: TDOMDocumentType): TDOMDocument;
  end;

  TDOMDocumentFragment = class(TDOMNode_WithChildren)
  protected
    function GetNodeType: Integer; override;
    function GetNodeName: DOMString; override;
  public
    function CloneNode(deep: Boolean; ACloneOwner: TDOMDocument): TDOMNode; overload; override;
  end;

  TDOMDocument = class(TDOMNode_TopLevel)
  protected
    FRevision: Integer;
    FImplementation: TDOMImplementation;
    FXmlStandalone: Boolean;
    FAll: TDOMNode;                { the head of the nodes it owns }
    FLists: TFPList;
    function GetDocumentElement: TDOMElement;
    function GetDocType: TDOMDocumentType;
    function GetNodeType: Integer; override;
    function GetNodeName: DOMString; override;
    function GetTextContent: DOMString; override;
    function GetOwnerDocument: TDOMDocument; override;
    procedure SetTextContent(const value: DOMString); override;
    function ElementList(aNode: TDOMNode; const nsURI, aLocalName: DOMString; UseNS: Boolean): TDOMNodeList;
    procedure SetXMLVersion(const aValue: DOMString); virtual;
    procedure SetXMLStandalone(aValue: Boolean); virtual;
  public
    function InsertBefore(NewChild, RefChild: TDOMNode): TDOMNode; override;
    function ReplaceChild(NewChild, OldChild: TDOMNode): TDOMNode; override;
    property DocType: TDOMDocumentType read GetDocType;
    property Impl: TDOMImplementation read FImplementation;
    property DocumentElement: TDOMElement read GetDocumentElement;
    function CreateElement(const tagName: DOMString): TDOMElement; virtual;
    function CreateDocumentFragment: TDOMDocumentFragment;
    function CreateTextNode(const data: DOMString): TDOMText;
    function CreateComment(const data: DOMString): TDOMComment;
    function CreateCDATASection(const data: DOMString): TDOMCDATASection; virtual;
    function CreateProcessingInstruction(const target, data: DOMString): TDOMProcessingInstruction; virtual;
    function CreateAttribute(const name: DOMString): TDOMAttr;
    function CreateEntityReference(const name: DOMString): TDOMEntityReference; virtual;
    function GetElementsByTagName(const tagname: DOMString): TDOMNodeList;
    function ImportNode(ImportedNode: TDOMNode; Deep: Boolean): TDOMNode;
    function CreateElementNS(const nsURI, QualifiedName: DOMString): TDOMElement; overload;
    function CreateElementNS(const nsURI, QualifiedName: DOMString; AClass: TDOMElementClass): TDOMElement; overload;
    function CreateAttributeNS(const nsURI, QualifiedName: DOMString): TDOMAttr;
    function GetElementsByTagNameNS(const nsURI, alocalName: DOMString): TDOMNodeList;
    function GetElementById(const ElementID: DOMString): TDOMElement;
    property documentURI: DOMString read FURI write FURI;
    property XMLVersion: DOMString read GetXMLVersion write SetXMLVersion;
    property XMLStandalone: Boolean read FXmlStandalone write SetXmlStandalone;
    constructor Create; virtual;
    destructor Destroy; override;
    function CloneNode(deep: Boolean): TDOMNode; overload; override;
  end;

  TXMLDocument = class(TDOMDocument)
  protected
    procedure SetXMLVersion(const aValue: DOMString); override;
    procedure SetXMLStandalone(aValue: Boolean); override;
  public
    StylesheetType, StylesheetHRef: DOMString;
    constructor Create; override;
  end;

  TAttrDataType = (dtCdata, dtId, dtIdRef, dtIdRefs, dtEntity, dtEntities, dtNmToken, dtNmTokens, dtNotation);

  TDOMNode_NS = class(TDOMNode_WithChildren)
  protected
    FName, FNSURI: DOMString;
    function GetNodeName: DOMString; override;
    function GetLocalName: DOMString; override;
    function GetNamespaceURI: DOMString; override;
    function GetPrefix: DOMString; override;
    procedure SetPrefix(const Value: DOMString); override;
  public
    procedure SetNSI(const nsUri: DOMString; ColonPos: Integer);
    function CompareName(const AName: DOMString): Integer; override;
  end;

  TDOMAttr = class(TDOMNode_NS)
  protected
    FDataType: TAttrDataType;
    FValue: DOMString;
    FOwnerElement: TDOMElement;
    function GetNodeValue: DOMString; override;
    function GetNodeType: Integer; override;
    function GetParentNode: TDOMNode; override;
    function GetTextContent: DOMString; override;
    procedure SetTextContent(const AValue: DOMString); override;
    function GetSpecified: Boolean;
    function GetIsID: Boolean;
    procedure SetNodeValue(const AValue: DOMString); override;
  public
    destructor Destroy; override;
    function CloneNode(deep: Boolean; ACloneOwner: TDOMDocument): TDOMNode; overload; override;
    procedure MarkDefault;         { a value of the DTD, not of the text }
    property Name: DOMString read GetNodeName;
    property Specified: Boolean read GetSpecified;
    property Value: DOMString read GetNodeValue write SetNodeValue;
    property OwnerElement: TDOMElement read FOwnerElement;
    property IsID: Boolean read GetIsID;
    property DataType: TAttrDataType read FDataType write FDataType;
  end;

  TDOMElement = class(TDOMNode_NS)
  protected
    FAttributes: TDOMNamedNodeMap;
    function GetNodeType: Integer; override;
    function GetAttributes: TDOMNamedNodeMap; override;
  public
    destructor Destroy; override;
    function CloneNode(deep: Boolean; ACloneOwner: TDOMDocument): TDOMNode; overload; override;
    procedure Normalize; override;
    property TagName: DOMString read GetNodeName;
    function GetAttribute(const name: DOMString): DOMString;
    procedure SetAttribute(const name, value: DOMString);
    procedure RemoveAttribute(const name: DOMString);
    function GetAttributeNode(const name: DOMString): TDOMAttr;
    function SetAttributeNode(NewAttr: TDOMAttr): TDOMAttr;
    function RemoveAttributeNode(OldAttr: TDOMAttr): TDOMAttr;
    function GetElementsByTagName(const name: DOMString): TDOMNodeList;
    function GetAttributeNS(const nsURI, aLocalName: DOMString): DOMString;
    procedure SetAttributeNS(const nsURI, qualifiedName, value: DOMString);
    procedure RemoveAttributeNS(const nsURI, aLocalName: DOMString);
    function GetAttributeNodeNS(const nsURI, aLocalName: DOMString): TDOMAttr;
    function SetAttributeNodeNS(newAttr: TDOMAttr): TDOMAttr;
    function GetElementsByTagNameNS(const nsURI, aLocalName: DOMString): TDOMNodeList;
    function hasAttribute(const name: DOMString): Boolean;
    function hasAttributeNS(const nsURI, aLocalName: DOMString): Boolean;
    function HasAttributes: Boolean; override;
    property AttribStrings[const Name: DOMString]: DOMString read GetAttribute write SetAttribute; default;
  end;

  TDOMText = class(TDOMCharacterData)
  protected
    function GetNodeType: Integer; override;
    function GetNodeName: DOMString; override;
  public
    function CloneNode(deep: Boolean; ACloneOwner: TDOMDocument): TDOMNode; overload; override;
    function SplitText(offset: LongWord): TDOMText;
    function IsElementContentWhitespace: Boolean;
  end;

  TDOMComment = class(TDOMCharacterData)
  protected
    function GetNodeType: Integer; override;
    function GetNodeName: DOMString; override;
  public
    function CloneNode(deep: Boolean; ACloneOwner: TDOMDocument): TDOMNode; overload; override;
  end;

  TDOMCDATASection = class(TDOMText)
  protected
    function GetNodeType: Integer; override;
    function GetNodeName: DOMString; override;
  public
    function CloneNode(deep: Boolean; ACloneOwner: TDOMDocument): TDOMNode; overload; override;
  end;

  TDOMDocumentType = class(TDOMNode)
  protected
    FDTName, FPublicID, FSystemID, FInternalSubset: DOMString;
    FEntityNames: TStringList;     { name=replacement text of the internal subset }
    function GetNodeType: Integer; override;
    function GetNodeName: DOMString; override;
  public
    destructor Destroy; override;
    function CloneNode(deep: Boolean; ACloneOwner: TDOMDocument): TDOMNode; overload; override;
    procedure SetData(const aName, aPublic, aSystem, aSubset: DOMString);
    property Name: DOMString read GetNodeName;
    property PublicID: DOMString read FPublicID;
    property SystemID: DOMString read FSystemID;
    property InternalSubset: DOMString read FInternalSubset;
  end;

  TDOMEntityReference = class(TDOMNode_WithChildren)
  protected
    FName: DOMString;
    function GetNodeType: Integer; override;
    function GetNodeName: DOMString; override;
  public
    function CloneNode(deep: Boolean; ACloneOwner: TDOMDocument): TDOMNode; overload; override;
  end;

  TDOMProcessingInstruction = class(TDOMNode)
  private
    FTarget, FNodeValue: DOMString;
  protected
    function GetNodeType: Integer; override;
    function GetNodeName: DOMString; override;
    function GetNodeValue: DOMString; override;
    procedure SetNodeValue(const AValue: DOMString); override;
  public
    function CloneNode(deep: Boolean; ACloneOwner: TDOMDocument): TDOMNode; overload; override;
    property Target: DOMString read FTarget;
    property Data: DOMString read FNodeValue write SetNodeValue;
  end;

function IsXmlName(const s: DOMString): Boolean;

implementation

function IsXmlName(const s: DOMString): Boolean;
var i: Integer;
begin
  Result := (System.Length(s) > 0) and (s[1] in ['A'..'Z', 'a'..'z', '_', ':', #128..#255]);
  if Result then
    for i := 2 to System.Length(s) do
      if not (s[i] in ['A'..'Z', 'a'..'z', '0'..'9', '_', ':', '-', '.', #128..#255]) then
      begin
        Result := False;
        Exit;
      end;
end;

function CompareNames(const a, b: DOMString): Integer;
begin
  Result := System.Length(a) - System.Length(b);
  if Result = 0 then Result := CompareStr(a, b);
end;

{ a qualified name: at most one colon, a name on each side of it }
procedure CheckQName(const nsURI, q: DOMString; const where: string);
var p: Integer; pre: DOMString;
begin
  if not IsXmlName(q) then raise EDOMError.Create(INVALID_CHARACTER_ERR, where);
  p := Pos(':', q);
  if p > 0 then
  begin
    pre := Copy(q, 1, p - 1);
    if (p = 1) or not IsXmlName(Copy(q, p + 1, MaxInt)) or (Pos(':', Copy(q, p + 1, MaxInt)) > 0) or
       (nsURI = '') or ((pre = 'xml') and (nsURI <> stduri_xml)) then
      raise EDOMError.Create(NAMESPACE_ERR, where);
  end
  else
    pre := q;
  if (pre = 'xmlns') <> (nsURI = stduri_xmlns) then
    raise EDOMError.Create(NAMESPACE_ERR, where);
end;

{ --- errors --- }

constructor EDOMError.Create(ACode: Integer; const ASituation: string);
begin
  Code := ACode;
  inherited Create(ClassName + ' in ' + ASituation);
end;

constructor EDOMIndexSize.Create(const ASituation: string);
begin inherited Create(INDEX_SIZE_ERR, ASituation); end;
constructor EDOMHierarchyRequest.Create(const ASituation: string);
begin inherited Create(HIERARCHY_REQUEST_ERR, ASituation); end;
constructor EDOMWrongDocument.Create(const ASituation: string);
begin inherited Create(WRONG_DOCUMENT_ERR, ASituation); end;
constructor EDOMNotFound.Create(const ASituation: string);
begin inherited Create(NOT_FOUND_ERR, ASituation); end;
constructor EDOMNotSupported.Create(const ASituation: string);
begin inherited Create(NOT_SUPPORTED_ERR, ASituation); end;
constructor EDOMInUseAttribute.Create(const ASituation: string);
begin inherited Create(INUSE_ATTRIBUTE_ERR, ASituation); end;
constructor EDOMInvalidState.Create(const ASituation: string);
begin inherited Create(INVALID_STATE_ERR, ASituation); end;
constructor EDOMSyntax.Create(const ASituation: string);
begin inherited Create(SYNTAX_ERR, ASituation); end;
constructor EDOMInvalidModification.Create(const ASituation: string);
begin inherited Create(INVALID_MODIFICATION_ERR, ASituation); end;
constructor EDOMNamespace.Create(const ASituation: string);
begin inherited Create(NAMESPACE_ERR, ASituation); end;
constructor EDOMInvalidAccess.Create(const ASituation: string);
begin inherited Create(INVALID_ACCESS_ERR, ASituation); end;

{ --- TDOMNode --- }

constructor TDOMNode.Create(AOwner: TDOMDocument);
begin
  inherited Create;
  FOwnerDocument := AOwner;
  if (AOwner <> nil) and (AOwner <> Self) then
  begin
    FAllNext := AOwner.FAll;
    if FAllNext <> nil then FAllNext.FAllPrev := Self;
    AOwner.FAll := Self;
  end;
end;

destructor TDOMNode.Destroy;
begin
  if (FParentNode <> nil) and not (nfDestroying in FFlags) then
    FParentNode.DetachChild(Self);
  if (FOwnerDocument <> nil) and (FOwnerDocument <> Self) then
  begin
    if FAllNext <> nil then FAllNext.FAllPrev := FAllPrev;
    if FAllPrev <> nil then FAllPrev.FAllNext := FAllNext
    else if FOwnerDocument.FAll = Self then FOwnerDocument.FAll := FAllNext;
  end;
  inherited Destroy;
end;

function TDOMNode.GetNodeValue: DOMString;
begin
  Result := '';
end;

procedure TDOMNode.SetNodeValue(const AValue: DOMString);
begin
end;

function TDOMNode.GetParentNode: TDOMNode;
begin
  Result := FParentNode;
end;

function TDOMNode.GetFirstChild: TDOMNode;
begin
  Result := nil;
end;

function TDOMNode.GetLastChild: TDOMNode;
begin
  Result := nil;
end;

function TDOMNode.GetPreviousSibling: TDOMNode;
begin
  Result := FPreviousSibling;
end;

function TDOMNode.GetAttributes: TDOMNamedNodeMap;
begin
  Result := nil;
end;

function TDOMNode.GetTextContent: DOMString;
begin
  Result := NodeValue;
end;

procedure TDOMNode.SetTextContent(const AValue: DOMString);
begin
  SetNodeValue(AValue);
end;

function TDOMNode.GetLocalName: DOMString;
begin
  Result := '';
end;

function TDOMNode.GetNamespaceURI: DOMString;
begin
  Result := '';
end;

function TDOMNode.GetPrefix: DOMString;
begin
  Result := '';
end;

procedure TDOMNode.SetPrefix(const Value: DOMString);
begin
end;

function TDOMNode.GetOwnerDocument: TDOMDocument;
begin
  Result := FOwnerDocument;
end;

function TDOMNode.GetBaseURI: DOMString;
var n: TDOMNode; a: TDOMAttr;
begin
  Result := '';
  n := Self;
  while n <> nil do
  begin
    if n is TDOMElement then
    begin
      a := TDOMElement(n).GetAttributeNode('xml:base');
      if a <> nil then begin Result := a.Value; Exit; end;
    end;
    if n is TDOMDocument then begin Result := TDOMDocument(n).FURI; Exit; end;
    n := n.ParentNode;
  end;
  if FOwnerDocument <> nil then Result := FOwnerDocument.FURI;
end;

procedure TDOMNode.Changing;
begin
  if nfReadonly in FFlags then
    raise EDOMError.Create(NO_MODIFICATION_ALLOWED_ERR, 'Node.CheckReadOnly');
  if FOwnerDocument <> nil then Inc(FOwnerDocument.FRevision);
end;

function TDOMNode.GetChildNodes: TDOMNodeList;
begin
  Result := nil;
end;

function TDOMNode.InsertBefore(NewChild, RefChild: TDOMNode): TDOMNode;
begin
  Changing;
  Result := nil;
  raise EDOMHierarchyRequest.Create('Node.InsertBefore');
end;

function TDOMNode.ReplaceChild(NewChild, OldChild: TDOMNode): TDOMNode;
begin
  Changing;
  Result := nil;
  raise EDOMHierarchyRequest.Create('Node.ReplaceChild');
end;

function TDOMNode.DetachChild(OldChild: TDOMNode): TDOMNode;
begin
  Changing;
  Result := nil;
  raise EDOMNotFound.Create('Node.DetachChild');
end;

function TDOMNode.RemoveChild(OldChild: TDOMNode): TDOMNode;
begin
  Result := DetachChild(OldChild);
end;

function TDOMNode.AppendChild(NewChild: TDOMNode): TDOMNode;
begin
  Result := InsertBefore(NewChild, nil);
end;

function TDOMNode.HasChildNodes: Boolean;
begin
  Result := False;
end;

function TDOMNode.CloneNode(deep: Boolean): TDOMNode;
begin
  Result := CloneNode(deep, FOwnerDocument);
end;

function TDOMNode.CloneNode(deep: Boolean; ACloneOwner: TDOMDocument): TDOMNode;
begin
  Result := nil;
  raise EDOMNotSupported.Create(ClassName + '.CloneNode');
end;

function TDOMNode.IsSupported(const Feature, Version: DOMString): Boolean;
begin
  Result := OwnerDocument.Impl.HasFeature(Feature, Version);
end;

function TDOMNode.HasAttributes: Boolean;
begin
  Result := False;
end;

procedure TDOMNode.Normalize;
var c, t: TDOMNode; txt: TDOMText;
begin
  c := FirstChild;
  txt := nil;
  while c <> nil do
  begin
    t := c.NextSibling;
    if c.NodeType = TEXT_NODE then
    begin
      if txt <> nil then
      begin
        txt.AppendData(TDOMText(c).Data);
        c.Free;
      end
      else if TDOMText(c).Data = '' then
        c.Free
      else
        txt := TDOMText(c);
    end
    else
    begin
      c.Normalize;
      txt := nil;
    end;
    c := t;
  end;
end;

function TDOMNode.LookupPrefix(const nsURI: DOMString): DOMString;
var n: TDOMNode; i: Integer; a: TDOMAttr;
begin
  Result := '';
  if nsURI = '' then Exit;
  n := Self;
  while n <> nil do
  begin
    if n is TDOMElement then
    begin
      if (TDOMElement(n).FNSURI = nsURI) and (n.Prefix <> '') then begin Result := n.Prefix; Exit; end;
      if n.HasAttributes then
        for i := 0 to Integer(n.Attributes.Length) - 1 do
        begin
          a := TDOMAttr(n.Attributes[i]);
          if (Copy(a.Name, 1, 6) = 'xmlns:') and (a.Value = nsURI) then
          begin
            Result := Copy(a.Name, 7, MaxInt);
            Exit;
          end;
        end;
    end;
    n := n.ParentNode;
  end;
end;

function TDOMNode.LookupNamespaceURI(const APrefix: DOMString): DOMString;
var n: TDOMNode; a: TDOMAttr; q: DOMString;
begin
  Result := '';
  if APrefix = 'xml' then begin Result := stduri_xml; Exit; end;
  if APrefix = 'xmlns' then begin Result := stduri_xmlns; Exit; end;
  q := 'xmlns';
  if APrefix <> '' then q := 'xmlns:' + APrefix;
  n := Self;
  if n is TDOMAttr then n := TDOMAttr(n).OwnerElement;
  while n <> nil do
  begin
    if n is TDOMElement then
    begin
      if (TDOMElement(n).FNSURI <> '') and (n.Prefix = APrefix) then
      begin
        Result := TDOMElement(n).FNSURI;
        Exit;
      end;
      a := TDOMElement(n).GetAttributeNode(q);
      if a <> nil then begin Result := a.Value; Exit; end;
    end;
    n := n.ParentNode;
  end;
end;

function TDOMNode.IsDefaultNamespace(const nsURI: DOMString): Boolean;
begin
  Result := LookupNamespaceURI('') = nsURI;
end;

function TDOMNode.FindNode(const ANodeName: DOMString): TDOMNode;
begin
  Result := nil;
end;

function TDOMNode.CompareName(const name: DOMString): Integer;
begin
  Result := CompareNames(name, NodeName);
end;

procedure TDOMNode.SetReadOnly(Value: Boolean);
var c: TDOMNode; i: Integer;
begin
  if Value then Include(FFlags, nfReadonly) else Exclude(FFlags, nfReadonly);
  c := FirstChild;
  while c <> nil do begin c.SetReadOnly(Value); c := c.NextSibling; end;
  if HasAttributes then
    for i := 0 to Integer(Attributes.Length) - 1 do Attributes[i].SetReadOnly(Value);
end;

{ --- TDOMNode_WithChildren --- }

destructor TDOMNode_WithChildren.Destroy;
begin
  FChildNodes.Free;
  if not (nfDestroying in FFlags) then FreeChildren;
  inherited Destroy;
end;

function TDOMNode_WithChildren.GetFirstChild: TDOMNode;
begin
  Result := FFirstChild;
end;

function TDOMNode_WithChildren.GetLastChild: TDOMNode;
begin
  Result := FLastChild;
end;

function TDOMNode_WithChildren.GetChildNodes: TDOMNodeList;
begin
  if FChildNodes = nil then
  begin
    FChildNodes := TDOMNodeList.Create(Self);
    FChildNodes.FIsChildList := True;
  end;
  Result := FChildNodes;
end;

function TDOMNode_WithChildren.HasChildNodes: Boolean;
begin
  Result := FFirstChild <> nil;
end;

procedure TDOMNode_WithChildren.FreeChildren;
var c, t: TDOMNode;
begin
  c := FFirstChild;
  FFirstChild := nil;
  FLastChild := nil;
  while c <> nil do
  begin
    t := c.FNextSibling;
    c.FParentNode := nil;
    c.Free;
    c := t;
  end;
end;

procedure TDOMNode_WithChildren.CloneChildren(ACopy: TDOMNode; ACloneOwner: TDOMDocument);
var c: TDOMNode;
begin
  c := FFirstChild;
  while c <> nil do
  begin
    TDOMNode_WithChildren(ACopy).InternalAppend(c.CloneNode(True, ACloneOwner));
    c := c.FNextSibling;
  end;
end;

procedure TDOMNode_WithChildren.InternalAppend(NewChild: TDOMNode);
begin
  NewChild.FPreviousSibling := FLastChild;
  NewChild.FNextSibling := nil;
  if FLastChild = nil then FFirstChild := NewChild
  else FLastChild.FNextSibling := NewChild;
  FLastChild := NewChild;
  NewChild.FParentNode := Self;
end;

function TDOMNode_WithChildren.InsertBefore(NewChild, RefChild: TDOMNode): TDOMNode;
var t: Integer; p, c, nx: TDOMNode;
begin
  Changing;
  if NewChild = nil then raise EDOMHierarchyRequest.Create('NodeWC.InsertBefore');
  t := NewChild.NodeType;
  if NewChild.FOwnerDocument <> FOwnerDocument then
    if not ((t = DOCUMENT_TYPE_NODE) and (NewChild.FOwnerDocument = nil)) then
      raise EDOMWrongDocument.Create('NodeWC.InsertBefore');
  if (RefChild <> nil) and (RefChild.FParentNode <> Self) then
    raise EDOMNotFound.Create('NodeWC.InsertBefore');
  p := Self;
  while p <> nil do
  begin
    if p = NewChild then raise EDOMHierarchyRequest.Create('NodeWC.InsertBefore (cycle in tree)');
    p := p.FParentNode;
  end;
  if t = DOCUMENT_FRAGMENT_NODE then
  begin
    c := NewChild.FirstChild;
    while c <> nil do
    begin
      nx := c.FNextSibling;
      InsertBefore(NewChild.DetachChild(c), RefChild);
      c := nx;
    end;
    Result := NewChild;
    Exit;
  end;
  if NodeType = DOCUMENT_NODE then
  begin
    if not (t in [ELEMENT_NODE, PROCESSING_INSTRUCTION_NODE, COMMENT_NODE, DOCUMENT_TYPE_NODE]) then
      raise EDOMHierarchyRequest.Create('NodeWC.InsertBefore');
  end
  else if not (t in [ELEMENT_NODE, TEXT_NODE, CDATA_SECTION_NODE, ENTITY_REFERENCE_NODE,
                     PROCESSING_INSTRUCTION_NODE, COMMENT_NODE]) then
    raise EDOMHierarchyRequest.Create('NodeWC.InsertBefore');
  Result := NewChild;
  if NewChild = RefChild then Exit;
  if NewChild.FParentNode <> nil then NewChild.FParentNode.DetachChild(NewChild);
  if RefChild = nil then
    InternalAppend(NewChild)
  else
  begin
    NewChild.FNextSibling := RefChild;
    NewChild.FPreviousSibling := RefChild.FPreviousSibling;
    if RefChild.FPreviousSibling = nil then FFirstChild := NewChild
    else RefChild.FPreviousSibling.FNextSibling := NewChild;
    RefChild.FPreviousSibling := NewChild;
    NewChild.FParentNode := Self;
  end;
end;

function TDOMNode_WithChildren.ReplaceChild(NewChild, OldChild: TDOMNode): TDOMNode;
begin
  InsertBefore(NewChild, OldChild);
  if OldChild <> nil then RemoveChild(OldChild);
  Result := OldChild;
end;

function TDOMNode_WithChildren.DetachChild(OldChild: TDOMNode): TDOMNode;
begin
  Changing;
  if (OldChild = nil) or (OldChild.FParentNode <> Self) then raise EDOMNotFound.Create('NodeWC.RemoveChild');
  if OldChild.FPreviousSibling = nil then FFirstChild := OldChild.FNextSibling
  else OldChild.FPreviousSibling.FNextSibling := OldChild.FNextSibling;
  if OldChild.FNextSibling = nil then FLastChild := OldChild.FPreviousSibling
  else OldChild.FNextSibling.FPreviousSibling := OldChild.FPreviousSibling;
  OldChild.FPreviousSibling := nil;
  OldChild.FNextSibling := nil;
  OldChild.FParentNode := nil;
  Result := OldChild;
end;

function TDOMNode_WithChildren.FindNode(const ANodeName: DOMString): TDOMNode;
begin
  Result := FFirstChild;
  while (Result <> nil) and (Result.NodeName <> ANodeName) do Result := Result.FNextSibling;
end;

function TDOMNode_WithChildren.GetTextContent: DOMString;
var c: TDOMNode;
begin
  Result := '';
  c := FFirstChild;
  while c <> nil do
  begin
    case c.NodeType of
      TEXT_NODE:
        if not (nfIgnorableWS in c.FFlags) then Result := Result + c.TextContent;
      COMMENT_NODE, PROCESSING_INSTRUCTION_NODE: ;
    else
      Result := Result + c.TextContent;
    end;
    c := c.FNextSibling;
  end;
end;

procedure TDOMNode_WithChildren.SetTextContent(const AValue: DOMString);
begin
  Changing;
  FreeChildren;
  if AValue <> '' then AppendChild(FOwnerDocument.CreateTextNode(AValue));
end;

{ --- TDOMNode_TopLevel --- }

function TDOMNode_TopLevel.GetXMLVersion: DOMString;
begin
  case FXMLVersion of
    xmlVersion11: Result := '1.1';
    xmlVersion10: Result := '1.0';
  else
    Result := '';
  end;
end;

procedure TDOMNode_TopLevel.SetHeaderData(aXmlVersion: TXMLVersion; const aXmlEncoding: DOMString);
begin
  if aXmlVersion <> xmlVersionUnknown then FXMLVersion := aXmlVersion;
  FXMLEncoding := aXmlEncoding;
end;

{ --- node lists --- }

constructor TDOMNodeList.Create(ANode: TDOMNode);
begin
  inherited Create;
  FNode := ANode;
  FDoc := ANode.FOwnerDocument;
  FRevision := -1;
  FList := TFPList.Create;
end;

destructor TDOMNodeList.Destroy;
begin
  if FIsChildList then TDOMNode_WithChildren(FNode).FChildNodes := nil;
  FList.Free;
  inherited Destroy;
end;

function TDOMNodeList.NodeFilter(aNode: TDOMNode): TFilterResult;
begin
  Result := frNorecurseTrue;
end;

procedure TDOMNodeList.BuildList;
var cur, nx: TDOMNode; r: TFilterResult;
begin
  FList.Clear;
  cur := FNode.FirstChild;
  while cur <> nil do
  begin
    r := NodeFilter(cur);
    if r in [frTrue, frNorecurseTrue] then FList.Add(cur);
    if (r in [frTrue, frFalse]) and (cur.FirstChild <> nil) then
      nx := cur.FirstChild
    else
    begin
      while (cur <> FNode) and (cur.NextSibling = nil) do cur := cur.ParentNode;
      if cur = FNode then nx := nil else nx := cur.NextSibling;
    end;
    cur := nx;
  end;
  FRevision := FDoc.FRevision;
end;

function TDOMNodeList.GetCount: LongWord;
begin
  if FRevision <> FDoc.FRevision then BuildList;
  Result := FList.Count;
end;

function TDOMNodeList.GetItem(index: LongWord): TDOMNode;
begin
  if index < GetCount then Result := TDOMNode(FList[index]) else Result := nil;
end;

constructor TDOMElementList.Create(ANode: TDOMNode; const AFilter: DOMString);
begin
  inherited Create(ANode);
  FFilter := AFilter;
  FAll := AFilter = '*';
end;

constructor TDOMElementList.Create(ANode: TDOMNode; const nsURI, localName: DOMString);
begin
  inherited Create(ANode);
  FNSFilter := nsURI;
  FFilter := localName;
  FAll := localName = '*';
  FMatchNS := True;
end;

destructor TDOMElementList.Destroy;
begin
  if FDoc.FLists <> nil then FDoc.FLists.Remove(Self);
  inherited Destroy;
end;

function TDOMElementList.NodeFilter(aNode: TDOMNode): TFilterResult;
begin
  Result := frFalse;
  if aNode.NodeType <> ELEMENT_NODE then Exit;
  if FMatchNS then
  begin
    if ((FNSFilter = '*') or (aNode.NamespaceURI = FNSFilter)) and (FAll or (aNode.LocalName = FFilter)) then
      Result := frTrue;
  end
  else if FAll or (TDOMElement(aNode).FName = FFilter) then
    Result := frTrue;
end;

{ --- TDOMNamedNodeMap --- }

constructor TDOMNamedNodeMap.Create(AOwner: TDOMNode);
begin
  inherited Create;
  FOwner := AOwner;
  FList := TFPList.Create;
end;

destructor TDOMNamedNodeMap.Destroy;
var i: Integer; a: TDOMNode;
begin
  if not (nfDestroying in FOwner.FFlags) then
    for i := FList.Count - 1 downto 0 do
    begin
      a := TDOMNode(FList[i]);
      if a is TDOMAttr then TDOMAttr(a).FOwnerElement := nil;
      a.Free;
    end;
  FList.Free;
  inherited Destroy;
end;

function TDOMNamedNodeMap.GetItem(index: LongWord): TDOMNode;
begin
  if index < LongWord(FList.Count) then Result := TDOMNode(FList[index]) else Result := nil;
end;

function TDOMNamedNodeMap.GetLength: LongWord;
begin
  Result := FList.Count;
end;

function TDOMNamedNodeMap.Find(const name: DOMString; out Index: LongWord): Boolean;
var l, h, m, c: Integer;
begin
  Result := False;
  l := 0;
  h := FList.Count - 1;
  while l <= h do
  begin
    m := (l + h) div 2;
    c := TDOMNode(FList[m]).CompareName(name);
    if c > 0 then l := m + 1
    else
    begin
      h := m - 1;
      if c = 0 then begin Result := True; l := m; h := m - 1; Break; end;
    end;
  end;
  Index := l;
end;

function TDOMNamedNodeMap.FindNS(const nsURI, aLocal: DOMString): Integer;
var n: TDOMNode;
begin
  for Result := 0 to FList.Count - 1 do
  begin
    n := TDOMNode(FList[Result]);
    if (n.NamespaceURI = nsURI) and (n.LocalName = aLocal) then Exit;
  end;
  Result := -1;
end;

function TDOMNamedNodeMap.Delete(index: LongWord): TDOMNode;
begin
  Result := TDOMNode(FList[index]);
  FList.Delete(index);
  if Result is TDOMAttr then TDOMAttr(Result).FOwnerElement := nil;
end;

function TDOMNamedNodeMap.InternalRemove(const name: DOMString): TDOMNode;
var i: LongWord;
begin
  if Find(name, i) then
  begin
    FOwner.Changing;
    Result := Delete(i);
  end
  else
    Result := nil;
end;

function TDOMNamedNodeMap.ValidateInsert(arg: TDOMNode): Integer;
begin
  Result := 0;
  FOwner.Changing;
  if arg.FOwnerDocument <> FOwner.FOwnerDocument then Result := WRONG_DOCUMENT_ERR
  else if arg.NodeType <> ATTRIBUTE_NODE then Result := HIERARCHY_REQUEST_ERR
  else if (TDOMAttr(arg).FOwnerElement <> nil) and (TDOMAttr(arg).FOwnerElement <> FOwner) then
    Result := INUSE_ATTRIBUTE_ERR;
end;

function TDOMNamedNodeMap.GetNamedItem(const name: DOMString): TDOMNode;
var i: LongWord;
begin
  if Find(name, i) then Result := TDOMNode(FList[i]) else Result := nil;
end;

function TDOMNamedNodeMap.SetNamedItem(arg: TDOMNode): TDOMNode;
var i: LongWord; r: Integer;
begin
  r := ValidateInsert(arg);
  if r <> 0 then raise EDOMError.Create(r, 'NamedNodeMap.SetNamedItem');
  Result := nil;
  if Find(arg.NodeName, i) then
  begin
    if TDOMNode(FList[i]) = arg then begin Result := arg; Exit; end;
    Result := Delete(i);
  end;
  FList.Insert(i, arg);
  if arg is TDOMAttr then TDOMAttr(arg).FOwnerElement := TDOMElement(FOwner);
end;

function TDOMNamedNodeMap.RemoveNamedItem(const name: DOMString): TDOMNode;
begin
  Result := InternalRemove(name);
  if Result = nil then raise EDOMNotFound.Create('NamedNodeMap.RemoveNamedItem');
end;

function TDOMNamedNodeMap.getNamedItemNS(const namespaceURI, localName: DOMString): TDOMNode;
var i: Integer;
begin
  i := FindNS(namespaceURI, localName);
  if i >= 0 then Result := TDOMNode(FList[i]) else Result := nil;
end;

function TDOMNamedNodeMap.setNamedItemNS(arg: TDOMNode): TDOMNode;
var i, r: Integer; k: LongWord;
begin
  r := ValidateInsert(arg);
  if r <> 0 then raise EDOMError.Create(r, 'NamedNodeMap.SetNamedItemNS');
  Result := nil;
  i := FindNS(arg.NamespaceURI, arg.LocalName);
  if i >= 0 then
  begin
    Result := TDOMNode(FList[i]);
    if Result = arg then Exit;
    Delete(i);
  end;
  Find(arg.NodeName, k);
  FList.Insert(k, arg);
  if arg is TDOMAttr then TDOMAttr(arg).FOwnerElement := TDOMElement(FOwner);
end;

function TDOMNamedNodeMap.removeNamedItemNS(const namespaceURI, localName: DOMString): TDOMNode;
var i: Integer;
begin
  i := FindNS(namespaceURI, localName);
  if i < 0 then raise EDOMNotFound.Create('NamedNodeMap.RemoveNamedItemNS');
  FOwner.Changing;
  Result := Delete(i);
end;

{ --- TDOMCharacterData --- }

function TDOMCharacterData.GetLength: LongWord;
begin
  Result := System.Length(FNodeValue);
end;

function TDOMCharacterData.GetNodeValue: DOMString;
begin
  Result := FNodeValue;
end;

procedure TDOMCharacterData.SetNodeValue(const AValue: DOMString);
begin
  Changing;
  FNodeValue := AValue;
end;

function TDOMCharacterData.SubstringData(offset, count: LongWord): DOMString;
begin
  if offset > Length then raise EDOMIndexSize.Create('CharacterData.SubstringData');
  Result := Copy(FNodeValue, Int64(offset) + 1, count);
end;

procedure TDOMCharacterData.AppendData(const arg: DOMString);
begin
  Changing;
  FNodeValue := FNodeValue + arg;
end;

procedure TDOMCharacterData.InsertData(offset: LongWord; const arg: DOMString);
begin
  Changing;
  if offset > Length then raise EDOMIndexSize.Create('CharacterData.InsertData');
  Insert(arg, FNodeValue, offset + 1);
end;

procedure TDOMCharacterData.DeleteData(offset, count: LongWord);
begin
  Changing;
  if offset > Length then raise EDOMIndexSize.Create('CharacterData.DeleteData');
  Delete(FNodeValue, offset + 1, count);
end;

procedure TDOMCharacterData.ReplaceData(offset, count: LongWord; const arg: DOMString);
begin
  DeleteData(offset, count);
  InsertData(offset, arg);
end;

{ --- TDOMImplementation --- }

function TDOMImplementation.HasFeature(const feature, version: DOMString): Boolean;
var f: string;
begin
  f := LowerCase(feature);
  Result := ((f = 'xml') and ((version = '') or (version = '1.0') or (version = '2.0'))) or
            ((f = 'core') and ((version = '') or (version = '2.0')));
end;

function TDOMImplementation.CreateDocumentType(const QualifiedName, PublicID, SystemID: DOMString): TDOMDocumentType;
begin
  if not IsXmlName(QualifiedName) then
    raise EDOMError.Create(INVALID_CHARACTER_ERR, 'Implementation.CreateDocumentType');
  Result := TDOMDocumentType.Create(nil);
  Result.SetData(QualifiedName, PublicID, SystemID, '');
end;

function TDOMImplementation.CreateDocument(const NamespaceURI, QualifiedName: DOMString; doctype: TDOMDocumentType): TDOMDocument;
begin
  if (doctype <> nil) and (doctype.FOwnerDocument <> nil) then
    raise EDOMWrongDocument.Create('Implementation.CreateDocument');
  Result := TXMLDocument.Create;
  try
    if doctype <> nil then
    begin
      doctype.FOwnerDocument := Result;
      doctype.FAllNext := Result.FAll;
      if Result.FAll <> nil then Result.FAll.FAllPrev := doctype;
      Result.FAll := doctype;
      Result.AppendChild(doctype);
    end;
    Result.AppendChild(Result.CreateElementNS(NamespaceURI, QualifiedName));
  except
    Result.Free;
    raise;
  end;
end;

{ --- fragments --- }

function TDOMDocumentFragment.GetNodeType: Integer;
begin
  Result := DOCUMENT_FRAGMENT_NODE;
end;

function TDOMDocumentFragment.GetNodeName: DOMString;
begin
  Result := '#document-fragment';
end;

function TDOMDocumentFragment.CloneNode(deep: Boolean; ACloneOwner: TDOMDocument): TDOMNode;
begin
  Result := TDOMDocumentFragment.Create(ACloneOwner);
  if deep then CloneChildren(Result, ACloneOwner);
end;

{ --- TDOMDocument --- }

constructor TDOMDocument.Create;
begin
  inherited Create(nil);
  FOwnerDocument := Self;
  FImplementation := TDOMImplementation.Create;
  FLists := TFPList.Create;
end;

destructor TDOMDocument.Destroy;
var i: Integer; n: TDOMNode; l: TFPList;
begin
  l := FLists;
  FLists := nil;
  for i := l.Count - 1 downto 0 do TObject(l[i]).Free;
  l.Free;
  { all nodes, in the tree or not, without walking it }
  n := FAll;
  while n <> nil do begin Include(n.FFlags, nfDestroying); n := n.FAllNext; end;
  while FAll <> nil do FAll.Free;
  FFirstChild := nil;
  FLastChild := nil;
  FImplementation.Free;
  FOwnerDocument := nil;
  inherited Destroy;
end;

function TDOMDocument.GetOwnerDocument: TDOMDocument;
begin
  Result := nil;
end;

function TDOMDocument.GetNodeType: Integer;
begin
  Result := DOCUMENT_NODE;
end;

function TDOMDocument.GetNodeName: DOMString;
begin
  Result := '#document';
end;

function TDOMDocument.GetTextContent: DOMString;
begin
  Result := '';
end;

procedure TDOMDocument.SetTextContent(const value: DOMString);
begin
end;

function TDOMDocument.GetDocumentElement: TDOMElement;
var n: TDOMNode;
begin
  n := FFirstChild;
  while (n <> nil) and (n.NodeType <> ELEMENT_NODE) do n := n.FNextSibling;
  Result := TDOMElement(n);
end;

function TDOMDocument.GetDocType: TDOMDocumentType;
var n: TDOMNode;
begin
  n := FFirstChild;
  while (n <> nil) and (n.NodeType <> DOCUMENT_TYPE_NODE) do n := n.FNextSibling;
  Result := TDOMDocumentType(n);
end;

function TDOMDocument.InsertBefore(NewChild, RefChild: TDOMNode): TDOMNode;
var t: Integer;
begin
  t := NewChild.NodeType;
  if ((t = ELEMENT_NODE) and (DocumentElement <> nil) and (DocumentElement <> NewChild)) or
     ((t = DOCUMENT_TYPE_NODE) and (DocType <> nil) and (DocType <> NewChild)) then
    raise EDOMHierarchyRequest.Create('Document.InsertBefore');
  Result := inherited InsertBefore(NewChild, RefChild);
end;

function TDOMDocument.ReplaceChild(NewChild, OldChild: TDOMNode): TDOMNode;
var nx: TDOMNode;
begin
  { the new root may only come once the old one is away }
  if (OldChild <> nil) and (OldChild.FParentNode = Self) and (NewChild.NodeType = OldChild.NodeType) then
  begin
    nx := OldChild.FNextSibling;
    if nx = NewChild then nx := NewChild.FNextSibling;
    DetachChild(OldChild);
    InsertBefore(NewChild, nx);
    Result := OldChild;
  end
  else
    Result := inherited ReplaceChild(NewChild, OldChild);
end;

function TDOMDocument.ElementList(aNode: TDOMNode; const nsURI, aLocalName: DOMString; UseNS: Boolean): TDOMNodeList;
var i: Integer; l: TDOMElementList;
begin
  for i := 0 to FLists.Count - 1 do
  begin
    l := TDOMElementList(FLists[i]);
    if (l.FNode = aNode) and (l.FMatchNS = UseNS) and (l.FFilter = aLocalName) and (l.FNSFilter = nsURI) then
    begin
      Result := l;
      Exit;
    end;
  end;
  if UseNS then l := TDOMElementList.Create(aNode, nsURI, aLocalName)
  else l := TDOMElementList.Create(aNode, aLocalName);
  FLists.Add(l);
  Result := l;
end;

procedure TDOMDocument.SetXMLVersion(const aValue: DOMString);
begin
  raise EDOMNotSupported.Create('DOMDocument.SetXMLVersion');
end;

procedure TDOMDocument.SetXMLStandalone(aValue: Boolean);
begin
  raise EDOMNotSupported.Create('DOMDocument.SetXMLStandalone');
end;

function TDOMDocument.CreateElement(const tagName: DOMString): TDOMElement;
begin
  if not IsXmlName(tagName) then raise EDOMError.Create(INVALID_CHARACTER_ERR, 'DOMDocument.CreateElement');
  Result := TDOMElement.Create(Self);
  Result.FName := tagName;
end;

function TDOMDocument.CreateDocumentFragment: TDOMDocumentFragment;
begin
  Result := TDOMDocumentFragment.Create(Self);
end;

function TDOMDocument.CreateTextNode(const data: DOMString): TDOMText;
begin
  Result := TDOMText.Create(Self);
  Result.FNodeValue := data;
end;

function TDOMDocument.CreateComment(const data: DOMString): TDOMComment;
begin
  Result := TDOMComment.Create(Self);
  Result.FNodeValue := data;
end;

function TDOMDocument.CreateCDATASection(const data: DOMString): TDOMCDATASection;
begin
  Result := TDOMCDATASection.Create(Self);
  Result.FNodeValue := data;
end;

function TDOMDocument.CreateProcessingInstruction(const target, data: DOMString): TDOMProcessingInstruction;
begin
  if not IsXmlName(target) then
    raise EDOMError.Create(INVALID_CHARACTER_ERR, 'XMLDocument.CreateProcessingInstruction');
  Result := TDOMProcessingInstruction.Create(Self);
  Result.FTarget := target;
  Result.FNodeValue := data;
end;

function TDOMDocument.CreateAttribute(const name: DOMString): TDOMAttr;
begin
  if not IsXmlName(name) then raise EDOMError.Create(INVALID_CHARACTER_ERR, 'DOMDocument.CreateAttribute');
  Result := TDOMAttr.Create(Self);
  Result.FName := name;
  Include(Result.FFlags, nfSpecified);
end;

function TDOMDocument.CreateEntityReference(const name: DOMString): TDOMEntityReference;
begin
  if not IsXmlName(name) then
    raise EDOMError.Create(INVALID_CHARACTER_ERR, 'XMLDocument.CreateEntityReference');
  Result := TDOMEntityReference.Create(Self);
  Result.FName := name;
end;

function TDOMDocument.GetElementsByTagName(const tagname: DOMString): TDOMNodeList;
begin
  Result := ElementList(Self, '', tagname, False);
end;

function TDOMDocument.GetElementsByTagNameNS(const nsURI, alocalName: DOMString): TDOMNodeList;
begin
  Result := ElementList(Self, nsURI, alocalName, True);
end;

function TDOMDocument.ImportNode(ImportedNode: TDOMNode; Deep: Boolean): TDOMNode;
begin
  Result := ImportedNode.CloneNode(Deep, Self);
end;

function TDOMDocument.CreateElementNS(const nsURI, QualifiedName: DOMString): TDOMElement;
begin
  Result := CreateElementNS(nsURI, QualifiedName, TDOMElement);
end;

function TDOMDocument.CreateElementNS(const nsURI, QualifiedName: DOMString; AClass: TDOMElementClass): TDOMElement;
begin
  CheckQName(nsURI, QualifiedName, 'Document.CreateElementNS');
  Result := AClass.Create(Self);
  Result.FName := QualifiedName;
  Result.FNSURI := nsURI;
  Include(Result.FFlags, nfLevel2);
end;

function TDOMDocument.CreateAttributeNS(const nsURI, QualifiedName: DOMString): TDOMAttr;
begin
  CheckQName(nsURI, QualifiedName, 'Document.CreateAttributeNS');
  Result := TDOMAttr.Create(Self);
  Result.FName := QualifiedName;
  Result.FNSURI := nsURI;
  Include(Result.FFlags, nfLevel2);
  Include(Result.FFlags, nfSpecified);
end;

function TDOMDocument.GetElementById(const ElementID: DOMString): TDOMElement;
var l: TDOMNodeList; i, k: Integer; e: TDOMElement; a: TDOMAttr;
begin
  { an attribute of type ID, as the DTD declares it }
  Result := nil;
  if ElementID = '' then Exit;
  l := GetElementsByTagName('*');
  for i := 0 to Integer(l.Count) - 1 do
  begin
    e := TDOMElement(l[i]);
    if e.FAttributes <> nil then
      for k := 0 to e.FAttributes.FList.Count - 1 do
      begin
        a := TDOMAttr(e.FAttributes.FList[k]);
        if (a.FDataType = dtId) and (a.FValue = ElementID) then begin Result := e; Exit; end;
      end;
  end;
end;

function TDOMDocument.CloneNode(deep: Boolean): TDOMNode;
var d: TDOMDocument;
begin
  if Self is TXMLDocument then d := TXMLDocument.Create else d := TDOMDocument.Create;
  d.FXMLVersion := FXMLVersion;
  d.FXMLEncoding := FXMLEncoding;
  d.FXmlStandalone := FXmlStandalone;
  if deep then CloneChildren(d, d);
  Result := d;
end;

{ --- TXMLDocument --- }

constructor TXMLDocument.Create;
begin
  inherited Create;
  FXMLVersion := xmlVersion10;
end;

procedure TXMLDocument.SetXMLVersion(const aValue: DOMString);
begin
  if aValue = '1.0' then FXMLVersion := xmlVersion10
  else if aValue = '1.1' then FXMLVersion := xmlVersion11
  else raise EDOMNotSupported.Create('XMLDocument.SetXMLVersion');
end;

procedure TXMLDocument.SetXMLStandalone(aValue: Boolean);
begin
  FXmlStandalone := aValue;
end;

{ --- names with a namespace --- }

function TDOMNode_NS.GetNodeName: DOMString;
begin
  Result := FName;
end;

function TDOMNode_NS.GetLocalName: DOMString;
begin
  if nfLevel2 in FFlags then Result := Copy(FName, Pos(':', FName) + 1, MaxInt)
  else Result := '';
end;

function TDOMNode_NS.GetNamespaceURI: DOMString;
begin
  Result := FNSURI;
end;

function TDOMNode_NS.GetPrefix: DOMString;
var p: Integer;
begin
  Result := '';
  if not (nfLevel2 in FFlags) then Exit;
  p := Pos(':', FName);
  if p > 0 then Result := Copy(FName, 1, p - 1);
end;

procedure TDOMNode_NS.SetPrefix(const Value: DOMString);
var q: DOMString;
begin
  Changing;
  q := LocalName;
  if q = '' then q := FName;
  if Value <> '' then q := Value + ':' + q;
  CheckQName(FNSURI, q, 'Node.SetPrefix');
  FName := q;
end;

procedure TDOMNode_NS.SetNSI(const nsUri: DOMString; ColonPos: Integer);
begin
  FNSURI := nsUri;
  Include(FFlags, nfLevel2);
end;

function TDOMNode_NS.CompareName(const AName: DOMString): Integer;
begin
  Result := CompareNames(AName, FName);
end;

{ --- TDOMAttr --- }

destructor TDOMAttr.Destroy;
var i: LongWord;
begin
  if (FOwnerElement <> nil) and not (nfDestroying in FFlags) and (FOwnerElement.FAttributes <> nil) and
     FOwnerElement.FAttributes.Find(FName, i) then
    FOwnerElement.FAttributes.Delete(i);
  inherited Destroy;
end;

function TDOMAttr.GetNodeType: Integer;
begin
  Result := ATTRIBUTE_NODE;
end;

function TDOMAttr.GetParentNode: TDOMNode;
begin
  Result := nil;
end;

function TDOMAttr.GetNodeValue: DOMString;
begin
  Result := FValue;
end;

function TDOMAttr.GetTextContent: DOMString;
begin
  Result := FValue;
end;

procedure TDOMAttr.SetTextContent(const AValue: DOMString);
begin
  SetNodeValue(AValue);
end;

procedure TDOMAttr.SetNodeValue(const AValue: DOMString);
begin
  Changing;
  Include(FFlags, nfSpecified);
  FValue := AValue;
end;

procedure TDOMAttr.MarkDefault;
begin
  Exclude(FFlags, nfSpecified);
end;

function TDOMAttr.GetSpecified: Boolean;
begin
  Result := nfSpecified in FFlags;
end;

function TDOMAttr.GetIsID: Boolean;
begin
  Result := FDataType = dtId;
end;

function TDOMAttr.CloneNode(deep: Boolean; ACloneOwner: TDOMDocument): TDOMNode;
var a: TDOMAttr;
begin
  a := TDOMAttr.Create(ACloneOwner);
  a.FName := FName;
  a.FNSURI := FNSURI;
  a.FValue := FValue;
  a.FDataType := FDataType;
  if nfLevel2 in FFlags then Include(a.FFlags, nfLevel2);
  Include(a.FFlags, nfSpecified);
  Result := a;
end;

{ --- TDOMElement --- }

destructor TDOMElement.Destroy;
begin
  FAttributes.Free;
  FAttributes := nil;
  inherited Destroy;
end;

function TDOMElement.GetNodeType: Integer;
begin
  Result := ELEMENT_NODE;
end;

function TDOMElement.GetAttributes: TDOMNamedNodeMap;
begin
  if FAttributes = nil then FAttributes := TDOMNamedNodeMap.Create(Self);
  Result := FAttributes;
end;

function TDOMElement.HasAttributes: Boolean;
begin
  Result := (FAttributes <> nil) and (FAttributes.FList.Count > 0);
end;

function TDOMElement.CloneNode(deep: Boolean; ACloneOwner: TDOMDocument): TDOMNode;
var e: TDOMElement; i: Integer; a: TDOMAttr;
begin
  e := TDOMElement.Create(ACloneOwner);
  e.FName := FName;
  e.FNSURI := FNSURI;
  if nfLevel2 in FFlags then Include(e.FFlags, nfLevel2);
  if FAttributes <> nil then
    for i := 0 to FAttributes.FList.Count - 1 do
    begin
      a := TDOMAttr(TDOMAttr(FAttributes.FList[i]).CloneNode(True, ACloneOwner));
      if not TDOMAttr(FAttributes.FList[i]).Specified then a.MarkDefault;
      e.GetAttributes.FList.Add(a);
      a.FOwnerElement := e;
    end;
  if deep then CloneChildren(e, ACloneOwner);
  Result := e;
end;

procedure TDOMElement.Normalize;
begin
  inherited Normalize;
end;

function TDOMElement.GetAttribute(const name: DOMString): DOMString;
var a: TDOMAttr;
begin
  a := GetAttributeNode(name);
  if a <> nil then Result := a.FValue else Result := '';
end;

procedure TDOMElement.SetAttribute(const name, value: DOMString);
var i: LongWord; a: TDOMAttr;
begin
  Changing;
  if GetAttributes.Find(name, i) then
    a := TDOMAttr(FAttributes.FList[i])
  else
  begin
    a := FOwnerDocument.CreateAttribute(name);
    a.FOwnerElement := Self;
    FAttributes.FList.Insert(i, a);
  end;
  a.SetNodeValue(value);
end;

procedure TDOMElement.RemoveAttribute(const name: DOMString);
begin
  Changing;
  if FAttributes <> nil then FAttributes.InternalRemove(name).Free;
end;

function TDOMElement.GetAttributeNode(const name: DOMString): TDOMAttr;
var i: LongWord;
begin
  if (FAttributes <> nil) and FAttributes.Find(name, i) then Result := TDOMAttr(FAttributes.FList[i])
  else Result := nil;
end;

function TDOMElement.SetAttributeNode(NewAttr: TDOMAttr): TDOMAttr;
begin
  Result := TDOMAttr(GetAttributes.SetNamedItem(NewAttr));
end;

function TDOMElement.RemoveAttributeNode(OldAttr: TDOMAttr): TDOMAttr;
var i: LongWord;
begin
  Changing;
  if (OldAttr = nil) or (FAttributes = nil) or not FAttributes.Find(OldAttr.FName, i) or
     (TDOMAttr(FAttributes.FList[i]) <> OldAttr) then
    raise EDOMNotFound.Create('Element.RemoveAttributeNode');
  Result := TDOMAttr(FAttributes.Delete(i));
end;

function TDOMElement.GetElementsByTagName(const name: DOMString): TDOMNodeList;
begin
  Result := FOwnerDocument.ElementList(Self, '', name, False);
end;

function TDOMElement.GetElementsByTagNameNS(const nsURI, aLocalName: DOMString): TDOMNodeList;
begin
  Result := FOwnerDocument.ElementList(Self, nsURI, aLocalName, True);
end;

function TDOMElement.GetAttributeNodeNS(const nsURI, aLocalName: DOMString): TDOMAttr;
begin
  if FAttributes = nil then Result := nil
  else Result := TDOMAttr(FAttributes.getNamedItemNS(nsURI, aLocalName));
end;

function TDOMElement.GetAttributeNS(const nsURI, aLocalName: DOMString): DOMString;
var a: TDOMAttr;
begin
  a := GetAttributeNodeNS(nsURI, aLocalName);
  if a <> nil then Result := a.FValue else Result := '';
end;

procedure TDOMElement.SetAttributeNS(const nsURI, qualifiedName, value: DOMString);
var a: TDOMAttr; k: LongWord;
begin
  Changing;
  CheckQName(nsURI, qualifiedName, 'Element.SetAttributeNS');
  a := GetAttributeNodeNS(nsURI, Copy(qualifiedName, Pos(':', qualifiedName) + 1, MaxInt));
  if a = nil then
    a := FOwnerDocument.CreateAttributeNS(nsURI, qualifiedName)
  else
  begin
    { the prefix may change, and with it the place }
    FAttributes.FList.Remove(a);
    a.FName := qualifiedName;
  end;
  GetAttributes.Find(qualifiedName, k);
  FAttributes.FList.Insert(k, a);
  a.FOwnerElement := Self;
  a.SetNodeValue(value);
end;

procedure TDOMElement.RemoveAttributeNS(const nsURI, aLocalName: DOMString);
var a: TDOMAttr;
begin
  Changing;
  a := GetAttributeNodeNS(nsURI, aLocalName);
  a.Free;
end;

function TDOMElement.SetAttributeNodeNS(newAttr: TDOMAttr): TDOMAttr;
begin
  Result := TDOMAttr(GetAttributes.setNamedItemNS(newAttr));
end;

function TDOMElement.hasAttribute(const name: DOMString): Boolean;
begin
  Result := GetAttributeNode(name) <> nil;
end;

function TDOMElement.hasAttributeNS(const nsURI, aLocalName: DOMString): Boolean;
begin
  Result := GetAttributeNodeNS(nsURI, aLocalName) <> nil;
end;

{ --- text, comments, CDATA --- }

function TDOMText.GetNodeType: Integer;
begin
  Result := TEXT_NODE;
end;

function TDOMText.GetNodeName: DOMString;
begin
  Result := '#text';
end;

function TDOMText.CloneNode(deep: Boolean; ACloneOwner: TDOMDocument): TDOMNode;
begin
  Result := ACloneOwner.CreateTextNode(FNodeValue);
end;

function TDOMText.SplitText(offset: LongWord): TDOMText;
begin
  Changing;
  if offset > Length then raise EDOMIndexSize.Create('Text.SplitText');
  Result := TDOMText(FOwnerDocument.CreateTextNode(Copy(FNodeValue, Int64(offset) + 1, MaxInt)));
  FNodeValue := Copy(FNodeValue, 1, offset);
  if FParentNode <> nil then FParentNode.InsertBefore(Result, FNextSibling);
end;

function TDOMText.IsElementContentWhitespace: Boolean;
begin
  Result := nfIgnorableWS in FFlags;
end;

function TDOMComment.GetNodeType: Integer;
begin
  Result := COMMENT_NODE;
end;

function TDOMComment.GetNodeName: DOMString;
begin
  Result := '#comment';
end;

function TDOMComment.CloneNode(deep: Boolean; ACloneOwner: TDOMDocument): TDOMNode;
begin
  Result := ACloneOwner.CreateComment(FNodeValue);
end;

function TDOMCDATASection.GetNodeType: Integer;
begin
  Result := CDATA_SECTION_NODE;
end;

function TDOMCDATASection.GetNodeName: DOMString;
begin
  Result := '#cdata-section';
end;

function TDOMCDATASection.CloneNode(deep: Boolean; ACloneOwner: TDOMDocument): TDOMNode;
begin
  Result := ACloneOwner.CreateCDATASection(FNodeValue);
end;

{ --- document type, entity references, instructions --- }

destructor TDOMDocumentType.Destroy;
begin
  FEntityNames.Free;
  inherited Destroy;
end;

procedure TDOMDocumentType.SetData(const aName, aPublic, aSystem, aSubset: DOMString);
begin
  FDTName := aName;
  FPublicID := aPublic;
  FSystemID := aSystem;
  FInternalSubset := aSubset;
end;

function TDOMDocumentType.GetNodeType: Integer;
begin
  Result := DOCUMENT_TYPE_NODE;
end;

function TDOMDocumentType.GetNodeName: DOMString;
begin
  Result := FDTName;
end;

function TDOMDocumentType.CloneNode(deep: Boolean; ACloneOwner: TDOMDocument): TDOMNode;
begin
  Result := TDOMDocumentType.Create(ACloneOwner);
  TDOMDocumentType(Result).SetData(FDTName, FPublicID, FSystemID, FInternalSubset);
end;

function TDOMEntityReference.GetNodeType: Integer;
begin
  Result := ENTITY_REFERENCE_NODE;
end;

function TDOMEntityReference.GetNodeName: DOMString;
begin
  Result := FName;
end;

function TDOMEntityReference.CloneNode(deep: Boolean; ACloneOwner: TDOMDocument): TDOMNode;
begin
  Result := ACloneOwner.CreateEntityReference(FName);
  CloneChildren(Result, ACloneOwner);
end;

function TDOMProcessingInstruction.GetNodeType: Integer;
begin
  Result := PROCESSING_INSTRUCTION_NODE;
end;

function TDOMProcessingInstruction.GetNodeName: DOMString;
begin
  Result := FTarget;
end;

function TDOMProcessingInstruction.GetNodeValue: DOMString;
begin
  Result := FNodeValue;
end;

procedure TDOMProcessingInstruction.SetNodeValue(const AValue: DOMString);
begin
  Changing;
  FNodeValue := AValue;
end;

function TDOMProcessingInstruction.CloneNode(deep: Boolean; ACloneOwner: TDOMDocument): TDOMNode;
begin
  Result := ACloneOwner.CreateProcessingInstruction(FTarget, FNodeValue);
end;

end.
