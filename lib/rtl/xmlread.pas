{ SPDX-License-Identifier: Zlib }
unit xmlread;
{ Reads XML into the DOM, with the interface, the defaults and the error texts
  of fcl-xml. Not validating: of a DTD the internal subset is read for its
  entities and attribute defaults, an external one is not fetched. Encodings:
  UTF-8, UTF-16, ISO-8859-1 and US-ASCII. feature-p-xml-units }
{$mode objfpc}{$H+}
interface

uses SysUtils, Classes, dom;

type
  TErrorSeverity = (esWarning, esError, esFatal);

  EXMLReadError = class(Exception)
  private
    FSeverity: TErrorSeverity;
    FErrorMessage: string;
    FLine, FLinePos: Integer;
  public
    property Severity: TErrorSeverity read FSeverity;
    property ErrorMessage: string read FErrorMessage;
    property Line: Integer read FLine;
    property LinePos: Integer read FLinePos;
  end;

  TXMLErrorEvent = procedure(Error: EXMLReadError) of object;

  TXMLInputSource = class(TObject)
  private
    FStream: TStream;
    FStringData: string;
    FBaseURI, FSystemID, FPublicID: DOMString;
  public
    constructor Create(AStream: TStream); overload;
    constructor Create(const AStringData: string); overload;
    property Stream: TStream read FStream;
    property StringData: string read FStringData;
    property BaseURI: DOMString read FBaseURI write FBaseURI;
    property SystemID: DOMString read FSystemID write FSystemID;
    property PublicID: DOMString read FPublicID write FPublicID;
  end;

  TDOMParseOptions = class(TObject)
  private
    FValidate, FPreserveWhitespace, FExpandEntities, FIgnoreComments: Boolean;
    FCDSectionsAsText, FNamespaces, FDisallowDoctype: Boolean;
    FMaxChars: Cardinal;
    FOnError: TXMLErrorEvent;
  public
    property Validate: Boolean read FValidate write FValidate;
    property PreserveWhitespace: Boolean read FPreserveWhitespace write FPreserveWhitespace;
    property ExpandEntities: Boolean read FExpandEntities write FExpandEntities;
    property IgnoreComments: Boolean read FIgnoreComments write FIgnoreComments;
    property CDSectionsAsText: Boolean read FCDSectionsAsText write FCDSectionsAsText;
    property Namespaces: Boolean read FNamespaces write FNamespaces;
    property DisallowDoctype: Boolean read FDisallowDoctype write FDisallowDoctype;
    property MaxChars: Cardinal read FMaxChars write FMaxChars;
    property OnError: TXMLErrorEvent read FOnError write FOnError;
  end;

  TXMLContextAction = (xaAppendAsChildren = 1, xaReplaceChildren, xaInsertBefore, xaInsertAfter, xaReplace);

  TDOMParser = class(TObject)
  private
    FOptions: TDOMParseOptions;
    function GetOnError: TXMLErrorEvent;
    procedure SetOnError(value: TXMLErrorEvent);
  public
    constructor Create;
    destructor Destroy; override;
    procedure Parse(Src: TXMLInputSource; out ADoc: TXMLDocument);
    procedure ParseUri(const URI: DOMString; out ADoc: TXMLDocument);
    function ParseWithContext(Src: TXMLInputSource; Context: TDOMNode; Action: TXMLContextAction): TDOMNode;
    property Options: TDOMParseOptions read FOptions;
    property OnError: TXMLErrorEvent read GetOnError write SetOnError;
  end;

procedure ReadXMLFile(out ADoc: TXMLDocument; const AFilename: string); overload;
procedure ReadXMLFile(out ADoc: TXMLDocument; var f: Text); overload;
procedure ReadXMLFile(out ADoc: TXMLDocument; f: TStream); overload;
procedure ReadXMLFile(out ADoc: TXMLDocument; f: TStream; const ABaseURI: string); overload;

procedure ReadXMLFragment(AParentNode: TDOMNode; const AFilename: string); overload;
procedure ReadXMLFragment(AParentNode: TDOMNode; var f: Text); overload;
procedure ReadXMLFragment(AParentNode: TDOMNode; f: TStream); overload;
procedure ReadXMLFragment(AParentNode: TDOMNode; f: TStream; const ABaseURI: string); overload;

implementation

type
  TEntity = class
    Name, Text: string;
    External, Busy: Boolean;
  end;
  TAttDef = class
    Element, Name, Value: string;
    HasValue: Boolean;
    DataType: TAttrDataType;
  end;

  { one text being read: the document, or the value of an entity }
  TReader = class
    S: string;
    P: Integer;                    { the next character }
    SysID: string;
    Opt: TDOMParseOptions;
    Doc: TDOMDocument;
    Ents, Atts: TList;
    Text: string;                  { character data not yet a node }
    TextIsBlank: Boolean;
    AfterStart: Boolean;           { nothing but a start tag before it }
    Standalone, HasDecl: Boolean;
    constructor Create(const aText, aSys: string; aOpt: TDOMParseOptions; aDoc: TDOMDocument);
    destructor Destroy; override;
    procedure Fail(const m: string; at: Integer = 0);
    function Has(const t: string): Boolean;
    function Blanks: Boolean;
    procedure NeedBlanks;
    function Name: string;
    function Quoted(const unterminated: string): string;
    function CharRef: string;
    function Ent(const n: string): TEntity;
    function AttrValue(const raw: string; base, depth: Integer): string;
    procedure Decl;
    procedure DocTypeDecl;
    procedure Subset(const t: string);
    procedure FlushText(parent: TDOMNode);
    procedure Comment(parent: TDOMNode);
    procedure Instruction(parent: TDOMNode; first: Boolean);
    procedure CData(parent: TDOMNode);
    procedure Reference(parent: TDOMNode);
    procedure Element(parent: TDOMNode);
    procedure Attributes(e: TDOMElement);
    procedure Bind(e: TDOMElement);
    procedure Content(parent: TDOMNode; const closing: string);
    procedure Document;
  end;

const
  Blank = [#9, #10, #13, ' '];

{ --- sources --- }

constructor TXMLInputSource.Create(AStream: TStream);
begin
  inherited Create;
  FStream := AStream;
end;

constructor TXMLInputSource.Create(const AStringData: string);
begin
  inherited Create;
  FStringData := AStringData;
end;

function Utf8Of(c: LongWord): string;
begin
  if c < $80 then Result := Chr(c)
  else if c < $800 then Result := Chr($C0 or (c shr 6)) + Chr($80 or (c and $3F))
  else if c < $10000 then
    Result := Chr($E0 or (c shr 12)) + Chr($80 or ((c shr 6) and $3F)) + Chr($80 or (c and $3F))
  else
    Result := Chr($F0 or (c shr 18)) + Chr($80 or ((c shr 12) and $3F)) +
              Chr($80 or ((c shr 6) and $3F)) + Chr($80 or (c and $3F));
end;

function Wide16(const s: string; big: Boolean): string;
var i: Integer; w, w2: LongWord; b: TStringStream;

  function Unit16(k: Integer): LongWord;
  begin
    if big then Result := Ord(s[k]) * 256 + Ord(s[k + 1]) else Result := Ord(s[k + 1]) * 256 + Ord(s[k]);
  end;

begin
  b := TStringStream.Create('');
  i := 3;
  while i < Length(s) do
  begin
    w := Unit16(i);
    Inc(i, 2);
    if (w >= $D800) and (w < $DC00) and (i < Length(s)) then
    begin
      w2 := Unit16(i);
      Inc(i, 2);
      w := $10000 + ((w - $D800) shl 10) + (w2 - $DC00);
    end;
    b.WriteString(Utf8Of(w));
  end;
  Result := b.DataString;
  b.Free;
end;

function Latin1ToUtf8(const s: string; from: Integer): string;
var i, st: Integer;
begin
  Result := Copy(s, 1, from - 1);
  st := from;
  for i := from to Length(s) do
    if s[i] >= #$80 then
    begin
      Result := Result + Copy(s, st, i - st) + Utf8Of(Ord(s[i]));
      st := i + 1;
    end;
  Result := Result + Copy(s, st, MaxInt);
end;

{ --- TReader --- }

constructor TReader.Create(const aText, aSys: string; aOpt: TDOMParseOptions; aDoc: TDOMDocument);
begin
  inherited Create;
  S := aText;
  { an end of line is #10, however it is written }
  if Pos(#13, S) > 0 then
    S := StringReplace(StringReplace(S, #13#10, #10, [rfReplaceAll]), #13, #10, [rfReplaceAll]);
  P := 1;
  SysID := aSys;
  Opt := aOpt;
  Doc := aDoc;
  Ents := TList.Create;
  Atts := TList.Create;
  TextIsBlank := True;
end;

destructor TReader.Destroy;
var i: Integer;
begin
  for i := 0 to Ents.Count - 1 do TObject(Ents[i]).Free;
  for i := 0 to Atts.Count - 1 do TObject(Atts[i]).Free;
  Ents.Free;
  Atts.Free;
  inherited Destroy;
end;

procedure TReader.Fail(const m: string; at: Integer);
var i, l, c: Integer; e: EXMLReadError;
begin
  if at = 0 then at := P;
  l := 1;
  c := 1;
  for i := 1 to at - 1 do
    if i <= Length(S) then
      if S[i] = #10 then begin Inc(l); c := 1; end
      else if (Ord(S[i]) and $C0) <> $80 then Inc(c);
  e := EXMLReadError.CreateFmt('In ''%s'' (line %d pos %d): %s', [SysID, l, c, m]);
  e.FSeverity := esFatal;
  e.FErrorMessage := m;
  e.FLine := l;
  e.FLinePos := c;
  if Assigned(Opt.OnError) then
  try
    Opt.OnError(e);
  except
    e.Free;
    raise;
  end;
  raise e;
end;

function TReader.Has(const t: string): Boolean;
var i: Integer;
begin
  Result := False;
  if P + Length(t) - 1 > Length(S) then Exit;
  for i := 1 to Length(t) do
    if S[P + i - 1] <> t[i] then Exit;
  Result := True;
end;

function TReader.Blanks: Boolean;
begin
  Result := False;
  while (P <= Length(S)) and (S[P] in Blank) do begin Inc(P); Result := True; end;
end;

procedure TReader.NeedBlanks;
begin
  if not Blanks then Fail('Expected whitespace');
end;

function TReader.Name: string;
var st: Integer;
begin
  if (P > Length(S)) or not (S[P] in ['A'..'Z', 'a'..'z', '_', ':', #128..#255]) then
  begin
    if (P <= Length(S)) and (S[P] in Blank) then Fail('Whitespace is not allowed here')
    else Fail('Name starts with invalid character');
  end;
  st := P;
  while (P <= Length(S)) and (S[P] in ['A'..'Z', 'a'..'z', '0'..'9', '_', ':', '-', '.', #128..#255]) do Inc(P);
  Result := Copy(S, st, P - st);
end;

function TReader.Quoted(const unterminated: string): string;
var q: Char; st: Integer;
begin
  if (P > Length(S)) or not (S[P] in ['"', '''']) then Fail('Expected single or double quote');
  q := S[P];
  Inc(P);
  st := P;
  while (P <= Length(S)) and (S[P] <> q) do Inc(P);
  if P > Length(S) then Fail(unterminated, st);
  Result := Copy(S, st, P - st);
  Inc(P);
end;

{ behind '&#' }
function TReader.CharRef: string;
var v: Int64; hex: Boolean; n: Integer;
begin
  v := 0;
  n := 0;
  hex := Has('x');
  if hex then Inc(P);
  while P <= Length(S) do
  begin
    case S[P] of
      '0'..'9': if hex then v := v * 16 + Ord(S[P]) - 48 else v := v * 10 + Ord(S[P]) - 48;
      'a'..'f': if hex then v := v * 16 + Ord(S[P]) - 87 else Break;
      'A'..'F': if hex then v := v * 16 + Ord(S[P]) - 55 else Break;
    else
      Break;
    end;
    if v > $10FFFF then Fail('Invalid character reference');
    Inc(P);
    Inc(n);
  end;
  if (n = 0) or ((v < 32) and not (v in [9, 10, 13])) or ((v >= $D800) and (v < $E000)) or
     (v = $FFFE) or (v = $FFFF) then
    Fail('Invalid character reference');
  if not Has(';') then Fail('Expected ";"');
  Inc(P);
  Result := Utf8Of(v);
end;

function TReader.Ent(const n: string): TEntity;
var i: Integer;
begin
  for i := 0 to Ents.Count - 1 do
  begin
    Result := TEntity(Ents[i]);
    if Result.Name = n then Exit;
  end;
  Result := nil;
end;

function Predefined(const n: string): string;
begin
  if n = 'lt' then Result := '<'
  else if n = 'gt' then Result := '>'
  else if n = 'amp' then Result := '&'
  else if n = 'quot' then Result := '"'
  else if n = 'apos' then Result := ''''
  else Result := '';
end;

{ An attribute's text: references replaced, blanks to spaces. base is where raw
  stands in S (for the place of an error), 0 for the text of an entity. }
function TReader.AttrValue(const raw: string; base, depth: Integer): string;
var i, st, q: Integer; n, r: string; e: TEntity;
begin
  Result := '';
  i := 1;
  st := 1;
  while i <= Length(raw) do
  begin
    case raw[i] of
      #9, #10, #13:
        begin
          Result := Result + Copy(raw, st, i - st) + ' ';
          st := i + 1;
        end;
      '<': Fail('Character ''<'' is not allowed in attribute value', base + i - 1);
      #0..#8, #11, #12, #14..#31: Fail('Invalid character', base + i - 1);
      '&':
        begin
          Result := Result + Copy(raw, st, i - st);
          if base > 0 then
          begin
            q := P;
            P := base + i;
            if Has('#') then
            begin
              Inc(P);
              r := CharRef;
            end
            else
            begin
              n := Name;
              if not Has(';') then Fail('Expected ";"');
              Inc(P);
              r := Predefined(n);
              if r = '' then
              begin
                e := Ent(n);
                if e = nil then Fail('Reference to undefined entity ''' + n + '''', base + i - 1);
                if e.External then
                  Fail('External entity reference is not allowed in attribute value', base + i - 1);
                if e.Busy or (depth > 40) then
                  Fail('Entity ''' + n + ''' recursively references itself', base + i - 1);
                e.Busy := True;
                r := AttrValue(e.Text, 0, depth + 1);
                e.Busy := False;
              end;
            end;
            i := P - base;
            P := q;
          end
          else
          begin
            q := i;
            while (i < Length(raw)) and (raw[i] <> ';') do Inc(i);
            n := Copy(raw, q + 1, i - q - 1);
            if Copy(n, 1, 2) = '#x' then r := Utf8Of(StrToIntDef('$' + Copy(n, 3, 8), 32))
            else if Copy(n, 1, 1) = '#' then r := Utf8Of(StrToIntDef(Copy(n, 2, 8), 32))
            else
            begin
              r := Predefined(n);
              if r = '' then
              begin
                e := Ent(n);
                if e = nil then Fail('Reference to undefined entity ''' + n + '''');
                if e.Busy or (depth > 40) then Fail('Entity ''' + n + ''' recursively references itself');
                e.Busy := True;
                r := AttrValue(e.Text, 0, depth + 1);
                e.Busy := False;
              end;
            end;
          end;
          Result := Result + r;
          st := i + 1;
        end;
    end;
    Inc(i);
  end;
  Result := Result + Copy(raw, st, MaxInt);
end;

{ the XML declaration, at the very start }
procedure TReader.Decl;
var v, enc: string; at: Integer; ver: TXMLVersion;

  procedure Eq;
  begin
    Blanks;
    if not Has('=') then Fail('Expected "="');
    Inc(P);
    Blanks;
  end;

begin
  Inc(P, 5);
  NeedBlanks;
  if not Has('version') then Fail('Expected "version"');
  Inc(P, 7);
  Eq;
  at := P + 1;
  v := Quoted('Literal has no closing quote');
  if v = '1.0' then ver := xmlVersion10
  else if v = '1.1' then ver := xmlVersion11
  else if (Copy(v, 1, 2) = '1.') and (Length(v) > 2) then ver := xmlVersion10
  else Fail('Illegal version number', at);
  enc := '';
  if Blanks and Has('encoding') then
  begin
    Inc(P, 8);
    Eq;
    at := P + 1;
    enc := Quoted('Literal has no closing quote');
    v := LowerCase(enc);
    if (v = 'iso-8859-1') or (v = 'latin1') or (v = 'iso_8859-1') then
      S := Latin1ToUtf8(S, P)
    else if (v <> 'utf-8') and (v <> 'us-ascii') and (v <> 'ascii') and (v <> 'utf-16') and (v <> 'utf8') then
      Fail('Encoding ''' + enc + ''' is not supported', at);
    Blanks;
  end;
  if Has('standalone') then
  begin
    Inc(P, 10);
    Eq;
    at := P + 1;
    v := Quoted('Literal has no closing quote');
    if v = 'yes' then Standalone := True
    else if v <> 'no' then Fail('Only "yes" or "no" are permitted as values of "standalone"', at);
    Blanks;
  end;
  if not Has('?>') then Fail('Expected "?>"');
  Inc(P, 2);
  if Doc is TDOMDocument then Doc.SetHeaderData(ver, enc);
end;

{ entities and attribute defaults of the internal subset }
procedure TReader.Subset(const t: string);
var r: TReader; e: TEntity; a: TAttDef; n, el, v, ty: string; pe: Boolean; i: Integer;

  procedure SkipDecl;
  begin
    while (r.P <= Length(r.S)) and (r.S[r.P] <> '>') do
      if r.S[r.P] in ['"', ''''] then r.Quoted('Literal has no closing quote') else Inc(r.P);
    Inc(r.P);
  end;

  { character references are replaced where the entity is declared }
  function Literal(const x: string): string;
  var c, q: Integer; m: string;
  begin
    Result := x;
    c := 1;
    while c < Length(Result) do
    begin
      if (Result[c] = '&') and (Result[c + 1] = '#') then
      begin
        q := c;
        while (q < Length(Result)) and (Result[q] <> ';') do Inc(q);
        m := Copy(Result, c + 2, q - c - 2);
        if Copy(m, 1, 1) = 'x' then m := Utf8Of(StrToIntDef('$' + Copy(m, 2, 8), 32))
        else m := Utf8Of(StrToIntDef(m, 32));
        Delete(Result, c, q - c + 1);
        Insert(m, Result, c);
        Inc(c, Length(m) - 1);
      end;
      Inc(c);
    end;
  end;

begin
  r := TReader.Create(t, SysID, Opt, nil);
  try
    while r.P <= Length(r.S) do
    begin
      r.Blanks;
      if r.P > Length(r.S) then Break;
      if r.Has('<!--') then
      begin
        i := Pos('-->', Copy(r.S, r.P + 4, MaxInt));
        if i = 0 then Fail('Unterminated comment');
        Inc(r.P, i + 6);
      end
      else if r.Has('<!ENTITY') then
      begin
        Inc(r.P, 8);
        r.NeedBlanks;
        pe := r.Has('%');
        if pe then begin Inc(r.P); r.NeedBlanks; end;
        n := r.Name;
        r.NeedBlanks;
        e := TEntity.Create;
        e.Name := n;
        if r.Has('"') or r.Has('''') then
          e.Text := Literal(r.Quoted('Literal has no closing quote'))
        else
          e.External := True;
        if pe or (Ent(n) <> nil) then e.Free else Ents.Add(e);
        SkipDecl;
      end
      else if r.Has('<!ATTLIST') then
      begin
        Inc(r.P, 9);
        r.NeedBlanks;
        el := r.Name;
        r.Blanks;
        while (r.P <= Length(r.S)) and not r.Has('>') do
        begin
          a := TAttDef.Create;
          Atts.Add(a);
          a.Element := el;
          a.Name := r.Name;
          r.NeedBlanks;
          if r.Has('(') then
            while (r.P <= Length(r.S)) and (r.S[r.P - 1] <> ')') do Inc(r.P)
          else
          begin
            ty := r.Name;
            case ty of
              'ID': a.DataType := dtId;
              'IDREF': a.DataType := dtIdRef;
              'IDREFS': a.DataType := dtIdRefs;
              'ENTITY': a.DataType := dtEntity;
              'ENTITIES': a.DataType := dtEntities;
              'NMTOKEN': a.DataType := dtNmToken;
              'NMTOKENS': a.DataType := dtNmTokens;
              'NOTATION':
                begin
                  a.DataType := dtNotation;
                  while (r.P <= Length(r.S)) and (r.S[r.P - 1] <> ')') do Inc(r.P);
                end;
            end;
          end;
          r.NeedBlanks;
          if r.Has('#') then
          begin
            Inc(r.P);
            ty := r.Name;
            r.Blanks;
          end
          else
            ty := 'FIXED';
          if ty = 'FIXED' then
          begin
            v := r.Quoted('Literal has no closing quote');
            a.HasValue := True;
            a.Value := AttrValue(v, 0, 0);
            r.Blanks;
          end;
        end;
        Inc(r.P);
      end
      else if r.Has('<?') then
      begin
        i := Pos('?>', Copy(r.S, r.P, MaxInt));
        if i = 0 then Fail('Unterminated processing instruction');
        Inc(r.P, i + 1);
      end
      else if r.Has('%') then
      begin
        while (r.P <= Length(r.S)) and (r.S[r.P] <> ';') do Inc(r.P);
        Inc(r.P);
      end
      else if r.Has('<!') then
        SkipDecl
      else
        Fail('Illegal at document level');
    end;
  finally
    r.Free;
  end;
end;

procedure TReader.DocTypeDecl;
var n, pub, sys, sub: string; st, at: Integer; q: Char; t: TDOMDocumentType;
begin
  at := P;
  if Opt.DisallowDoctype then Fail('Document type is prohibited by parser settings');
  if Doc.DocumentElement <> nil then Fail('Markup declaration is not allowed here');
  if Doc.DocType <> nil then Fail('Markup declaration is not allowed here');
  Inc(P, 9);
  NeedBlanks;
  n := Name;
  pub := '';
  sys := '';
  sub := '';
  if Blanks then
  begin
    if Has('PUBLIC') then
    begin
      Inc(P, 6);
      NeedBlanks;
      pub := Quoted('Literal has no closing quote');
      NeedBlanks;
      sys := Quoted('Literal has no closing quote');
    end
    else if Has('SYSTEM') then
    begin
      Inc(P, 6);
      NeedBlanks;
      sys := Quoted('Literal has no closing quote');
    end;
    Blanks;
  end;
  if Has('[') then
  begin
    Inc(P);
    st := P;
    while (P <= Length(S)) and (S[P] <> ']') do
      if Has('<!--') then
      begin
        while (P <= Length(S)) and not Has('-->') do Inc(P);
        Inc(P, 3);
      end
      else if S[P] in ['"', ''''] then
      begin
        q := S[P];
        repeat Inc(P) until (P > Length(S)) or (S[P] = q);
        Inc(P);
      end
      else
        Inc(P);
    if P > Length(S) then Fail('Internal subset is not terminated', at);
    sub := Copy(S, st, P - st);
    Subset(sub);
    Inc(P);
    Blanks;
  end;
  if not Has('>') then Fail('Expected ">"');
  Inc(P);
  t := TDOMDocumentType.Create(Doc);
  t.SetData(n, pub, sys, sub);
  Doc.AppendChild(t);
end;

procedure TReader.FlushText(parent: TDOMNode);
begin
  if Text <> '' then
    if Opt.PreserveWhitespace or not TextIsBlank then
      TDOMNode_WithChildren(parent).InternalAppend(Doc.CreateTextNode(Text));
  Text := '';
  TextIsBlank := True;
end;

procedure TReader.Comment(parent: TDOMNode);
var st: Integer;
begin
  Inc(P, 4);
  st := P;
  while (P <= Length(S)) and not Has('--') do
  begin
    if S[P] in [#0..#8, #11, #12, #14..#31] then Fail('Invalid character');
    Inc(P);
  end;
  if P > Length(S) then Fail('Unterminated comment', st);
  if not Opt.IgnoreComments then
  begin
    if parent <> Doc then FlushText(parent);
    TDOMNode_WithChildren(parent).InternalAppend(Doc.CreateComment(Copy(S, st, P - st)));
  end;
  Inc(P, 2);
  if not Has('>') then Fail('Expected ">"');
  Inc(P);
end;

procedure TReader.Instruction(parent: TDOMNode; first: Boolean);
var n: string; st, at: Integer;
begin
  Inc(P, 2);
  at := P;
  n := Name;
  if n = 'xml' then Fail('XML declaration is not allowed here', at);
  if LowerCase(n) = 'xml' then Fail('''xml'' is a reserved word; it must be lowercase', at);
  if not Has('?>') then NeedBlanks;
  st := P;
  while (P <= Length(S)) and not Has('?>') do Inc(P);
  if P > Length(S) then Fail('Unterminated processing instruction', st);
  if parent <> Doc then FlushText(parent);
  TDOMNode_WithChildren(parent).InternalAppend(Doc.CreateProcessingInstruction(n, Copy(S, st, P - st)));
  Inc(P, 2);
end;

procedure TReader.CData(parent: TDOMNode);
var st: Integer; t: string;
begin
  Inc(P, 9);
  st := P;
  while (P <= Length(S)) and not Has(']]>') do
  begin
    if S[P] in [#0..#8, #11, #12, #14..#31] then Fail('Invalid character');
    Inc(P);
  end;
  if P > Length(S) then Fail('Unterminated CDATA section', st);
  t := Copy(S, st, P - st);
  Inc(P, 3);
  if Opt.CDSectionsAsText then
  begin
    Text := Text + t;
    if t <> '' then TextIsBlank := False;
  end
  else
  begin
    FlushText(parent);
    TDOMNode_WithChildren(parent).InternalAppend(Doc.CreateCDATASection(t));
  end;
end;

procedure TReader.Reference(parent: TDOMNode);
var at, sp: Integer; n, r, ss: string; e: TEntity; x: TDOMEntityReference;
begin
  at := P;
  Inc(P);
  if Has('#') then
  begin
    Inc(P);
    Text := Text + CharRef;
    TextIsBlank := False;
    Exit;
  end;
  n := Name;
  if not Has(';') then Fail('Expected ";"');
  Inc(P);
  r := Predefined(n);
  if r <> '' then
  begin
    Text := Text + r;
    TextIsBlank := False;
    Exit;
  end;
  e := Ent(n);
  if e = nil then Fail('Reference to undefined entity ''' + n + '''', at);
  if e.Busy then Fail('Entity ''' + n + ''' recursively references itself', at);
  x := nil;
  if not Opt.ExpandEntities then
  begin
    FlushText(parent);
    x := Doc.CreateEntityReference(n);
    TDOMNode_WithChildren(parent).InternalAppend(x);
    parent := x;
  end;
  if e.External then Exit;
  e.Busy := True;
  sp := P;
  ss := S;
  S := e.Text;
  P := 1;
  AfterStart := False;
  Content(parent, '');
  if x <> nil then FlushText(x);
  S := ss;
  P := sp;
  e.Busy := False;
end;

procedure TReader.Attributes(e: TDOMElement);
var n, v: string; at, vp, i: Integer; a: TDOMAttr; sp: Boolean; d: TAttDef;
begin
  while True do
  begin
    sp := Blanks;
    if P > Length(S) then
      if sp then Fail('Expected ">"') else Fail('Expected whitespace');
    if S[P] in ['>', '/'] then Break;
    if not sp then Fail('Expected whitespace');
    at := P;
    n := Name;
    if e.HasAttribute(n) then Fail('Duplicate attribute', at);
    Blanks;
    if not Has('=') then Fail('Expected "="');
    Inc(P);
    Blanks;
    vp := P + 1;
    v := Quoted('Literal has no closing quote');
    v := AttrValue(v, vp, 0);
    a := Doc.CreateAttribute(n);
    a.Value := v;
    e.SetAttributeNode(a);
  end;
  { the defaults of the DTD, and the types }
  for i := 0 to Atts.Count - 1 do
  begin
    d := TAttDef(Atts[i]);
    if d.Element = e.TagName then
    begin
      a := e.GetAttributeNode(d.Name);
      if (a = nil) and d.HasValue then
      begin
        a := Doc.CreateAttribute(d.Name);
        a.Value := d.Value;
        e.SetAttributeNode(a);
        a.MarkDefault;
      end;
      if a <> nil then
      begin
        a.DataType := d.DataType;
        if d.DataType <> dtCdata then
        begin
          v := Trim(a.Value);
          while Pos('  ', v) > 0 do v := StringReplace(v, '  ', ' ', [rfReplaceAll]);
          if v <> a.Value then a.Value := v;
        end;
      end;
    end;
  end;
end;

{ the namespaces of an element and its attributes }
procedure TReader.Bind(e: TDOMElement);
var i, c: Integer; a: TDOMAttr; u: DOMString;

  function Of_(const q: DOMString; attr: Boolean): DOMString;
  begin
    c := Pos(':', q);
    Result := '';
    if c > 0 then
    begin
      Result := e.LookupNamespaceURI(Copy(q, 1, c - 1));
      if Result = '' then Fail('Unbound prefix "' + Copy(q, 1, c - 1) + '"');
    end
    else if not attr then
      Result := e.LookupNamespaceURI('');
  end;

begin
  u := Of_(e.TagName, False);
  e.SetNSI(u, c);
  if e.HasAttributes then
    for i := 0 to Integer(e.Attributes.Length) - 1 do
    begin
      a := TDOMAttr(e.Attributes[i]);
      if (a.Name = 'xmlns') or (Copy(a.Name, 1, 6) = 'xmlns:') then a.SetNSI(stduri_xmlns, Pos(':', a.Name))
      else
      begin
        u := Of_(a.Name, True);
        a.SetNSI(u, c);
      end;
    end;
end;

procedure TReader.Element(parent: TDOMNode);
var e: TDOMElement; n: string;
begin
  Inc(P);
  n := Name;
  e := Doc.CreateElement(n);
  Attributes(e);
  TDOMNode_WithChildren(parent).InternalAppend(e);
  if Opt.Namespaces then Bind(e);
  if Has('/>') then
  begin
    Inc(P, 2);
    Exit;
  end;
  if Has('/') then begin Inc(P); Fail('Expected ">"'); end;
  Inc(P);
  AfterStart := True;
  Content(e, n);
end;

{ closing = '': the text of an entity or a fragment, to its end }
procedure TReader.Content(parent: TDOMNode; const closing: string);
var st, at: Integer; t: string; blankOnly: Boolean;
begin
  while P <= Length(S) do
  begin
    if S[P] = '<' then
    begin
      if Has('</') then
      begin
        FlushText(parent);
        Inc(P, 2);
        at := P;
        if closing = '' then Fail('End-tag is not allowed here');
        t := '';
        if (P <= Length(S)) then t := Name;
        if t <> closing then Fail('Unmatching element end tag (expected "</' + closing + '>")', at);
        Blanks;
        if not Has('>') then Fail('Expected ">"');
        Inc(P);
        AfterStart := False;
        Exit;
      end;
      AfterStart := False;
      if Has('<!--') then Comment(parent)
      else if Has('<![CDATA[') then CData(parent)
      else if Has('<?') then Instruction(parent, False)
      else if Has('<!') then Fail('Markup declaration is not allowed here')
      else
      begin
        FlushText(parent);
        Element(parent);
        AfterStart := False;
      end;
    end
    else if S[P] = '&' then
    begin
      Reference(parent);
      AfterStart := False;
    end
    else
    begin
      if AfterStart and not Opt.PreserveWhitespace then
      begin
        Blanks;
        AfterStart := False;
        if P > Length(S) then Break;
        if S[P] in ['<', '&'] then Continue;
      end;
      AfterStart := False;
      st := P;
      blankOnly := True;
      while (P <= Length(S)) and not (S[P] in ['<', '&']) do
      begin
        case S[P] of
          #9, #10, #13, ' ': ;
          #0..#8, #11, #12, #14..#31: Fail('Invalid character');
          ']':
            begin
              if Has(']]>') then Fail('Literal '']]>'' is not allowed in text');
              blankOnly := False;
            end;
        else
          blankOnly := False;
        end;
        Inc(P);
      end;
      Text := Text + Copy(S, st, P - st);
      if not blankOnly then TextIsBlank := False;
    end;
  end;
  if closing <> '' then Fail('End-tag is missing for ''' + closing + '''');
end;

procedure TReader.Document;
begin
  if Has('<?xml') and (Length(S) > 5) and (S[P + 5] in Blank) then Decl;
  while True do
  begin
    Blanks;
    if P > Length(S) then Break;
    if Has('<!--') then Comment(Doc)
    else if Has('<!DOCTYPE') then DocTypeDecl
    else if Has('<?') then Instruction(Doc, True)
    else if Has('<!') then Fail('Markup declaration is not allowed here')
    else if Has('<') then
    begin
      if Doc.DocumentElement <> nil then Fail('Only one top-level element allowed', P + 1);
      Element(Doc);
    end
    else
      Fail('Illegal at document level');
  end;
  if Doc.DocumentElement = nil then Fail('Root element is missing');
  if Standalone and (Doc is TXMLDocument) then Doc.XMLStandalone := True;
end;

{ --- the parser --- }

function Load(Src: TXMLInputSource; out sys: string): string;
var n: Int64; b: string; got: Integer;
begin
  sys := Src.SystemID;
  if Src.Stream <> nil then
  begin
    Result := '';
    n := Src.Stream.Size - Src.Stream.Position;
    if n > 0 then
    begin
      SetLength(Result, n);
      Src.Stream.ReadBuffer(Result[1], n);
    end
    else
    begin
      { a stream of unknown size }
      SetLength(b, 4096);
      repeat
        got := Src.Stream.Read(b[1], 4096);
        if got > 0 then Result := Result + Copy(b, 1, got);
      until got <= 0;
    end;
    if sys = '' then sys := 'stream:';
  end
  else
    Result := Src.StringData;
  if Copy(Result, 1, 3) = #$EF#$BB#$BF then Delete(Result, 1, 3)
  else if Copy(Result, 1, 2) = #$FF#$FE then Result := Wide16(Result, False)
  else if Copy(Result, 1, 2) = #$FE#$FF then Result := Wide16(Result, True);
end;

constructor TDOMParser.Create;
begin
  inherited Create;
  FOptions := TDOMParseOptions.Create;
end;

destructor TDOMParser.Destroy;
begin
  FOptions.Free;
  inherited Destroy;
end;

function TDOMParser.GetOnError: TXMLErrorEvent;
begin
  Result := FOptions.OnError;
end;

procedure TDOMParser.SetOnError(value: TXMLErrorEvent);
begin
  FOptions.OnError := value;
end;

procedure TDOMParser.Parse(Src: TXMLInputSource; out ADoc: TXMLDocument);
var r: TReader; sys, t: string; d: TXMLDocument;
begin
  ADoc := nil;
  t := Load(Src, sys);
  d := TXMLDocument.Create;
  d.documentURI := sys;
  r := TReader.Create(t, sys, FOptions, d);
  try
    try
      if (FOptions.MaxChars > 0) and (Length(t) > FOptions.MaxChars) then
        r.Fail('Exceeded character count limit', FOptions.MaxChars + 1);
      r.Document;
    finally
      r.Free;
    end;
  except
    d.Free;
    raise;
  end;
  ADoc := d;
end;

procedure TDOMParser.ParseUri(const URI: DOMString; out ADoc: TXMLDocument);
var f: TFileStream; src: TXMLInputSource; n: string;
begin
  ADoc := nil;
  n := URI;
  if Copy(n, 1, 7) = 'file://' then n := Copy(n, 8, MaxInt);
  f := TFileStream.Create(n, fmOpenRead or fmShareDenyWrite);
  try
    src := TXMLInputSource.Create(f);
    try
      src.SystemID := 'file://' + ExpandFileName(n);
      Parse(src, ADoc);
    finally
      src.Free;
    end;
  finally
    f.Free;
  end;
end;

function TDOMParser.ParseWithContext(Src: TXMLInputSource; Context: TDOMNode; Action: TXMLContextAction): TDOMNode;
var r: TReader; sys, t: string; d: TDOMDocument; f: TDOMDocumentFragment; par: TDOMNode;
begin
  par := Context;
  if Action in [xaInsertBefore, xaInsertAfter, xaReplace] then par := Context.ParentNode;
  if (par = nil) or not (par.NodeType in [ELEMENT_NODE, DOCUMENT_FRAGMENT_NODE]) then
    raise EDOMHierarchyRequest.Create('DOMParser.ParseWithContext');
  d := Context.OwnerDocument;
  t := Load(Src, sys);
  f := d.CreateDocumentFragment;
  r := TReader.Create(t, sys, FOptions, d);
  try
    if r.Has('<?xml ') then r.Decl;
    r.Content(f, '');
    r.FlushText(f);
    Result := f.FirstChild;
    case Action of
      xaAppendAsChildren: Context.AppendChild(f);
      xaReplaceChildren:
        begin
          Context.TextContent := '';
          Context.AppendChild(f);
        end;
      xaInsertBefore: par.InsertBefore(f, Context);
      xaInsertAfter: par.InsertBefore(f, Context.NextSibling);
      xaReplace: par.ReplaceChild(f, Context).Free;
    end;
  finally
    r.Free;
    f.Free;
  end;
end;

{ --- the plain calls --- }

function TextOf(var f: Text): string;
var l: string; b: TStringStream;
begin
  b := TStringStream.Create('');
  while not Eof(f) do
  begin
    ReadLn(f, l);
    b.WriteString(l);
    b.WriteString(#10);
  end;
  Result := b.DataString;
  b.Free;
end;

procedure ReadXMLFile(out ADoc: TXMLDocument; f: TStream; const ABaseURI: string);
var p: TDOMParser; src: TXMLInputSource;
begin
  ADoc := nil;
  p := TDOMParser.Create;
  src := TXMLInputSource.Create(f);
  try
    src.SystemID := ABaseURI;
    p.Parse(src, ADoc);
  finally
    src.Free;
    p.Free;
  end;
end;

procedure ReadXMLFile(out ADoc: TXMLDocument; f: TStream);
begin
  ReadXMLFile(ADoc, f, 'stream:');
end;

procedure ReadXMLFile(out ADoc: TXMLDocument; const AFilename: string);
var f: TFileStream;
begin
  ADoc := nil;
  f := TFileStream.Create(AFilename, fmOpenRead or fmShareDenyWrite);
  try
    ReadXMLFile(ADoc, f, 'file://' + ExpandFileName(AFilename));
  finally
    f.Free;
  end;
end;

procedure ReadXMLFile(out ADoc: TXMLDocument; var f: Text);
var s: TStringStream;
begin
  ADoc := nil;
  s := TStringStream.Create(TextOf(f));
  try
    ReadXMLFile(ADoc, s, 'file:');
  finally
    s.Free;
  end;
end;

procedure ReadXMLFragment(AParentNode: TDOMNode; f: TStream; const ABaseURI: string);
var p: TDOMParser; src: TXMLInputSource;
begin
  p := TDOMParser.Create;
  src := TXMLInputSource.Create(f);
  try
    src.SystemID := ABaseURI;
    p.ParseWithContext(src, AParentNode, xaAppendAsChildren);
  finally
    src.Free;
    p.Free;
  end;
end;

procedure ReadXMLFragment(AParentNode: TDOMNode; f: TStream);
begin
  ReadXMLFragment(AParentNode, f, 'stream:');
end;

procedure ReadXMLFragment(AParentNode: TDOMNode; const AFilename: string);
var f: TFileStream;
begin
  f := TFileStream.Create(AFilename, fmOpenRead or fmShareDenyWrite);
  try
    ReadXMLFragment(AParentNode, f, 'file://' + ExpandFileName(AFilename));
  finally
    f.Free;
  end;
end;

procedure ReadXMLFragment(AParentNode: TDOMNode; var f: Text);
var s: TStringStream;
begin
  s := TStringStream.Create(TextOf(f));
  try
    ReadXMLFragment(AParentNode, s, 'file:');
  finally
    s.Free;
  end;
end;

end.
