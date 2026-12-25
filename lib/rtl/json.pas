{ SPDX-License-Identifier: Zlib }
unit json;

{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ A small, self-contained JSON value tree with a recursive-descent parser and a
  canonical serializer. Our own implementation (no fpjson port), FPC-ish naming.

  Design notes / dialect:
  - The value tree is a class hierarchy of one node type `TJSONValue` tagged by
    `TJSONKind`. Class instances give us reference semantics for the tree and
    zero-initialised fields on Create, which sidesteps the proc-local
    managed-record-uninit pitfall.
  - Numbers are stored as their *raw lexeme* (the exact source text) and
    re-emitted verbatim. This keeps re-emission byte-identical across targets
    (no float formatting in the hot path) while still allowing AsInteger.
  - The parser is a class (`TJSONReader`) holding the source + cursor as fields,
    again for guaranteed zero-init. Malformed input raises `EJSONError`.
  - Object members are kept as parallel key/value arrays with linear lookup:
    correctness over speed, and order-preserving so canonical re-emit is stable.

  Acceptance (see examples/json/): Parse -> ToString -> Parse yields an equal
  tree, and a fixed document set re-emits byte-identically. }

interface

{ pylib BEFORE sysutils, and that order is load-bearing. Both units declare
  `Exception`, and the name is deliberately shared program-wide
  (ClassNameIsDeliberatelyShared), so the FIRST unit to register it owns the
  row. pylib's own method bodies are written against pylib's Exception — whose
  message storage is the field `msg`, with FMessage/Message as properties over
  it — so with sysutils first, pylib's `constructor Exception.Create` bound to
  sysutils' class and died with "undefined variable (msg)". That took down
  every program reaching this unit, including examples/net/httpdemo.pas on all
  targets. The underlying order-dependence is decide-class-namespace-scoping. }
uses pylib, sysutils;   { the Python surface below speaks TPyDict/TPyList/Variant }

type
  TJSONKind = (jkNull, jkBool, jkInt, jkString, jkArray, jkObject);

  EJSONError = class(Exception) end;

  TJSONValue = class
    FKind: TJSONKind;
    FBool: Boolean;
    FNum:  AnsiString;             { raw numeric lexeme (jkInt) }
    FStr:  AnsiString;             { decoded string value (jkString) }
    FItems: array of TJSONValue;   { array elements (jkArray) }
    FKeys:  array of AnsiString;   { object member keys (jkObject) }
    FVals:  array of TJSONValue;   { object member values (jkObject) }

    function Kind: TJSONKind;
    function IsNull: Boolean;
    function AsBoolean: Boolean;
    function AsInteger: Int64;
    function AsString: AnsiString;

    function Count: Integer;                       { array/object child count }
    function GetItem(i: Integer): TJSONValue;      { array element i }
    function GetValue(const key: AnsiString): TJSONValue;  { object member, nil if absent }
    function HasKey(const key: AnsiString): Boolean;

    procedure Add(v: TJSONValue);                  { append to array }
    procedure AddPair(const key: AnsiString; v: TJSONValue);  { add/replace object member }

    function ToString(pretty: Boolean): AnsiString;
    procedure FreeTree;                            { recursively free children then self }
  end;

{ Constructors -- standalone so call sites read as values. }
function JSONNull: TJSONValue;
function JSONBool(b: Boolean): TJSONValue;
function JSONInt(n: Int64): TJSONValue;
function JSONStr(const s: AnsiString): TJSONValue;
function JSONArray: TJSONValue;
function JSONObject: TJSONValue;

{ Parse a complete JSON document; raises EJSONError on malformed input. }
function JSONParse(const src: AnsiString): TJSONValue;

{ ---- Python's `json` module surface --------------------------------------

  `import json` resolves to this unit: dumps, dump, loads, load, JSONEncoder,
  JSONDecoder and JSONDecodeError, with CPython's options, messages and error
  positions. The VALUES are Python's (TPyDict, TPyList, tagged variants) and
  are read and written directly, not through the value tree above.

  A callback (`default=`, `object_hook=`, ...) goes through pylib's call hook,
  so a program that has none does not pay for the callable dispatch.

  An option left out is False, 0.5 or None here: none of these is a value
  for any of them. }

type
  JSONDecodeError = class(ValueError)
  public
    msg: AnsiString;       { the text without the position }
    doc: AnsiString;
    pos, lineno, colno: Int64;
    constructor Create(const amsg, adoc: AnsiString; apos: Int64);
  end;

  JSONEncoder = class
  public
    skipkeys, ensure_ascii, check_circular, allow_nan, sort_keys: Boolean;
    indent: Variant;
    item_separator, key_separator: AnsiString;
  private
    FDefault: Variant;
    FBuf: AnsiString;
    FLen: Integer;
    FPad: AnsiString;        { one level of indentation }
    FLines: Boolean;         { indent given: each item on its own line }
    FOpen: TPyList;          { the containers being written, for the cycle check }
    procedure Setup(const aindent, separators, adefault: Variant);
    procedure Put(const s: AnsiString);
    procedure PutStr(const s: AnsiString);
    procedure NewLine(depth: Integer);
    procedure Enter(const v: Variant);
    procedure Leave;
    function KeyText(const k: Variant; var ok: Boolean): AnsiString;
    procedure Value(const v: Variant; depth: Integer);
    procedure ListValue(l: TPyList; depth: Integer);
    procedure DictValue(d: TPyDict; depth: Integer);
  public
    { Variants all: a class handed over as a value (`cls=`) is made that way }
    constructor Create(const skipkeys: Variant = False; const ensure_ascii: Variant = True;
                       const check_circular: Variant = True; const allow_nan: Variant = True;
                       const sort_keys: Variant = False; const indent: Variant = 0.5;
                       const separators: Variant = False; const &default: Variant = False);
    { what to write in place of an object json does not know }
    function &default(const o: Variant): Variant; virtual;
    function encode(const o: Variant): AnsiString; virtual;
    function iterencode(const o: Variant): TPyList;
  end;

  JSONDecoder = class
  public
    strict: Boolean;
  private
    FObjHook, FFloat, FInt, FConst, FPairs: Variant;
    FSrc: AnsiString;
    FAt, FEnd: Integer;      { 1-based byte cursor, and the length }
    procedure Fail(const m: AnsiString; at: Integer);
    procedure SkipWs;
    function Text: AnsiString;
    function Hex4(at: Integer): Integer;
    procedure Value(var res: Variant);
    procedure Number(var res: Variant);
    procedure ObjectValue(var res: Variant);
    procedure ArrayValue(var res: Variant);
    function Lit(const w: AnsiString): Boolean;
  public
    constructor Create(const object_hook: Variant = False; const parse_float: Variant = False;
                       const parse_int: Variant = False; const parse_constant: Variant = False;
                       const strict: Variant = True; const object_pairs_hook: Variant = False);
    function decode(const s: AnsiString): Variant; virtual;
    function raw_decode(const s: AnsiString; idx: Integer = 0): TPyList;
  end;

function dumps(const obj: Variant; skipkeys: Boolean = False; ensure_ascii: Boolean = True;
               check_circular: Boolean = True; allow_nan: Boolean = True;
               const cls: Variant = False; const indent: Variant = False;
               const separators: Variant = False; const &default: Variant = False;
               sort_keys: Boolean = False): AnsiString;
procedure dump(const obj: Variant; const fp: Variant; skipkeys: Boolean = False;
               ensure_ascii: Boolean = True; check_circular: Boolean = True;
               allow_nan: Boolean = True; const cls: Variant = False;
               const indent: Variant = False; const separators: Variant = False;
               const &default: Variant = False; sort_keys: Boolean = False);
{ a str, or bytes and bytearray, which are decoded first }
function loads(const s: Variant; const cls: Variant = False; const object_hook: Variant = False;
               const parse_float: Variant = False; const parse_int: Variant = False;
               const parse_constant: Variant = False;
               const object_pairs_hook: Variant = False; strict: Boolean = True): Variant;
function load(const fp: Variant; const cls: Variant = False; const object_hook: Variant = False;
              const parse_float: Variant = False; const parse_int: Variant = False;
              const parse_constant: Variant = False;
              const object_pairs_hook: Variant = False; strict: Boolean = True): Variant;

implementation

type
  TJSONReader = class
    FSrc: AnsiString;
    FPos: Integer;          { 1-based cursor }
    FLen: Integer;
    function ParseValue: TJSONValue;
    procedure SkipWS;
    function Peek: Char;
    procedure Fail(const msg: AnsiString);
    function ParseString: AnsiString;
    function ParseNumber: TJSONValue;
    function ParseArray: TJSONValue;
    function ParseObject: TJSONValue;
    function ExpectLit(const lit: AnsiString): Boolean;
  end;

{ ---------- TJSONValue ---------- }

function TJSONValue.Kind: TJSONKind;
begin
  Result := Self.FKind;
end;

function TJSONValue.IsNull: Boolean;
begin
  Result := Self.FKind = jkNull;
end;

function TJSONValue.AsBoolean: Boolean;
begin
  Result := (Self.FKind = jkBool) and Self.FBool;
end;

function TJSONValue.AsInteger: Int64;
begin
  if Self.FKind = jkInt then
    Result := StrToInt(Self.FNum)
  else
    Result := 0;
end;

function TJSONValue.AsString: AnsiString;
begin
  if Self.FKind = jkString then
    Result := Self.FStr
  else
    Result := '';
end;

function TJSONValue.Count: Integer;
begin
  if Self.FKind = jkArray then
    Result := Length(Self.FItems)
  else if Self.FKind = jkObject then
    Result := Length(Self.FKeys)
  else
    Result := 0;
end;

function TJSONValue.GetItem(i: Integer): TJSONValue;
begin
  if (Self.FKind = jkArray) and (i >= 0) and (i < Length(Self.FItems)) then
    Result := Self.FItems[i]
  else
    Result := nil;
end;

function TJSONValue.GetValue(const key: AnsiString): TJSONValue;
var i: Integer;
begin
  Result := nil;
  if Self.FKind <> jkObject then Exit;
  for i := 0 to Length(Self.FKeys) - 1 do
    if Self.FKeys[i] = key then
    begin
      Result := Self.FVals[i];
      Exit;
    end;
end;

function TJSONValue.HasKey(const key: AnsiString): Boolean;
var v: TJSONValue;
begin
  v := Self.GetValue(key);
  Result := v <> nil;
end;

procedure TJSONValue.Add(v: TJSONValue);
var n: Integer;
begin
  n := Length(Self.FItems);
  SetLength(Self.FItems, n + 1);
  Self.FItems[n] := v;
end;

procedure TJSONValue.AddPair(const key: AnsiString; v: TJSONValue);
var i, n: Integer;
begin
  for i := 0 to Length(Self.FKeys) - 1 do
    if Self.FKeys[i] = key then
    begin
      Self.FVals[i] := v;       { replace existing }
      Exit;
    end;
  n := Length(Self.FKeys);
  SetLength(Self.FKeys, n + 1);
  SetLength(Self.FVals, n + 1);
  Self.FKeys[n] := key;
  Self.FVals[n] := v;
end;

function HexDigit(n: Integer): Char;
begin
  if n < 10 then Result := Chr(Ord('0') + n)
  else Result := Chr(Ord('a') + (n - 10));
end;

{ Escape a string per JSON rules. Only ASCII control chars, '"' and '\' are
  escaped; bytes >= 0x20 (including UTF-8 continuation bytes) pass through. }
function EscapeStr(const s: AnsiString): AnsiString;
var i: Integer; c: Char; r: AnsiString;
begin
  r := '"';
  for i := 1 to Length(s) do
  begin
    c := s[i];
    if c = '"' then r := r + '\"'
    else if c = '\' then r := r + '\\'
    else if c = #8 then r := r + '\b'
    else if c = #9 then r := r + '\t'
    else if c = #10 then r := r + '\n'
    else if c = #12 then r := r + '\f'
    else if c = #13 then r := r + '\r'
    else if c < ' ' then
    begin
      { \u00XX for remaining control chars }
      r := r + '\u00';
      r := r + HexDigit(Ord(c) div 16);
      r := r + HexDigit(Ord(c) mod 16);
    end
    else r := r + c;
  end;
  Result := r + '"';
end;

function IndentStr(depth: Integer): AnsiString;
var i: Integer; r: AnsiString;
begin
  r := '';
  for i := 1 to depth do r := r + '  ';
  Result := r;
end;

function EmitValue(v: TJSONValue; pretty: Boolean; depth: Integer): AnsiString;
var r, inner, pad, pad1, nl, sep, item: AnsiString; i: Integer;
begin
  if v = nil then begin Result := 'null'; Exit; end;
  case v.FKind of
    jkNull: Result := 'null';
    jkBool: if v.FBool then Result := 'true' else Result := 'false';
    jkInt:  Result := v.FNum;
    jkString: Result := EscapeStr(v.FStr);
    jkArray:
      begin
        if Length(v.FItems) = 0 then begin Result := '[]'; Exit; end;
        if pretty then begin nl := #10; pad := IndentStr(depth + 1); pad1 := IndentStr(depth); end
        else begin nl := ''; pad := ''; pad1 := ''; end;
        r := '[' + nl;
        for i := 0 to Length(v.FItems) - 1 do
        begin
          item := EmitValue(v.FItems[i], pretty, depth + 1);   { temp before concat }
          if i > 0 then begin if pretty then sep := ',' + nl else sep := ','; r := r + sep; end;
          r := r + pad + item;
        end;
        Result := r + nl + pad1 + ']';
      end;
    jkObject:
      begin
        if Length(v.FKeys) = 0 then begin Result := '{}'; Exit; end;
        if pretty then begin nl := #10; pad := IndentStr(depth + 1); pad1 := IndentStr(depth); end
        else begin nl := ''; pad := ''; pad1 := ''; end;
        r := '{' + nl;
        for i := 0 to Length(v.FKeys) - 1 do
        begin
          inner := EscapeStr(v.FKeys[i]);
          item := EmitValue(v.FVals[i], pretty, depth + 1);     { temp before concat }
          if i > 0 then begin if pretty then sep := ',' + nl else sep := ','; r := r + sep; end;
          if pretty then r := r + pad + inner + ': ' + item
          else r := r + pad + inner + ':' + item;
        end;
        Result := r + nl + pad1 + '}';
      end;
  else
    Result := 'null';
  end;
end;

function TJSONValue.ToString(pretty: Boolean): AnsiString;
begin
  Result := EmitValue(Self, pretty, 0);
end;

procedure TJSONValue.FreeTree;
var i: Integer;
begin
  for i := 0 to Length(Self.FItems) - 1 do
    if Self.FItems[i] <> nil then Self.FItems[i].FreeTree;
  for i := 0 to Length(Self.FVals) - 1 do
    if Self.FVals[i] <> nil then Self.FVals[i].FreeTree;
  Self.Free;
end;

{ ---------- constructors ---------- }

function JSONNull: TJSONValue;
begin
  Result := TJSONValue.Create;
  Result.FKind := jkNull;
end;

function JSONBool(b: Boolean): TJSONValue;
begin
  Result := TJSONValue.Create;
  Result.FKind := jkBool;
  Result.FBool := b;
end;

function JSONInt(n: Int64): TJSONValue;
begin
  Result := TJSONValue.Create;
  Result.FKind := jkInt;
  Result.FNum := IntToStr(n);
end;

function JSONStr(const s: AnsiString): TJSONValue;
begin
  Result := TJSONValue.Create;
  Result.FKind := jkString;
  Result.FStr := s;
end;

function JSONArray: TJSONValue;
begin
  Result := TJSONValue.Create;
  Result.FKind := jkArray;
end;

function JSONObject: TJSONValue;
begin
  Result := TJSONValue.Create;
  Result.FKind := jkObject;
end;

{ ---------- TJSONReader ---------- }

procedure TJSONReader.Fail(const msg: AnsiString);
begin
  raise EJSONError.Create('JSON: ' + msg + ' at offset ' + IntToStr(Self.FPos));
end;

function TJSONReader.Peek: Char;
begin
  if Self.FPos <= Self.FLen then Result := Self.FSrc[Self.FPos]
  else Result := #0;
end;

procedure TJSONReader.SkipWS;
var c: Char;
begin
  while Self.FPos <= Self.FLen do
  begin
    c := Self.FSrc[Self.FPos];
    if (c = ' ') or (c = #9) or (c = #10) or (c = #13) then
      Self.FPos := Self.FPos + 1
    else
      Break;
  end;
end;

function TJSONReader.ExpectLit(const lit: AnsiString): Boolean;
var i: Integer;
begin
  for i := 1 to Length(lit) do
  begin
    if (Self.FPos > Self.FLen) or (Self.FSrc[Self.FPos] <> lit[i]) then
    begin
      Result := False;
      Exit;
    end;
    Self.FPos := Self.FPos + 1;
  end;
  Result := True;
end;

function HexVal(c: Char): Integer;
begin
  if (c >= '0') and (c <= '9') then Result := Ord(c) - Ord('0')
  else if (c >= 'a') and (c <= 'f') then Result := Ord(c) - Ord('a') + 10
  else if (c >= 'A') and (c <= 'F') then Result := Ord(c) - Ord('A') + 10
  else Result := -1;
end;

{ Encode a Unicode code point (BMP only, from \uXXXX) as UTF-8 bytes. }
function Utf8Encode(cp: Integer): AnsiString;
begin
  if cp < $80 then
    Result := Chr(cp)
  else if cp < $800 then
    Result := Chr($C0 or (cp shr 6)) + Chr($80 or (cp and $3F))
  else
    Result := Chr($E0 or (cp shr 12)) + Chr($80 or ((cp shr 6) and $3F)) + Chr($80 or (cp and $3F));
end;

function TJSONReader.ParseString: AnsiString;
var r: AnsiString; c: Char; cp, h, k: Integer;
begin
  { assumes current char is the opening quote }
  Self.FPos := Self.FPos + 1;
  r := '';
  while True do
  begin
    if Self.FPos > Self.FLen then Self.Fail('unterminated string');
    c := Self.FSrc[Self.FPos];
    if c = '"' then
    begin
      Self.FPos := Self.FPos + 1;
      Break;
    end
    else if c = '\' then
    begin
      Self.FPos := Self.FPos + 1;
      if Self.FPos > Self.FLen then Self.Fail('unterminated escape');
      c := Self.FSrc[Self.FPos];
      if c = '"' then r := r + '"'
      else if c = '\' then r := r + '\'
      else if c = '/' then r := r + '/'
      else if c = 'b' then r := r + #8
      else if c = 'f' then r := r + #12
      else if c = 'n' then r := r + #10
      else if c = 'r' then r := r + #13
      else if c = 't' then r := r + #9
      else if c = 'u' then
      begin
        cp := 0;
        for k := 1 to 4 do
        begin
          Self.FPos := Self.FPos + 1;
          if Self.FPos > Self.FLen then Self.Fail('bad \u escape');
          h := HexVal(Self.FSrc[Self.FPos]);
          if h < 0 then Self.Fail('bad \u hex digit');
          cp := cp * 16 + h;
        end;
        r := r + Utf8Encode(cp);
      end
      else Self.Fail('bad escape char');
      Self.FPos := Self.FPos + 1;
    end
    else
    begin
      r := r + c;
      Self.FPos := Self.FPos + 1;
    end;
  end;
  Result := r;
end;

function TJSONReader.ParseNumber: TJSONValue;
var start: Integer; c: Char; raw: AnsiString;
begin
  start := Self.FPos;
  if Self.Peek = '-' then Self.FPos := Self.FPos + 1;
  while Self.FPos <= Self.FLen do
  begin
    c := Self.FSrc[Self.FPos];
    if ((c >= '0') and (c <= '9')) or (c = '.') or (c = 'e') or (c = 'E')
       or (c = '+') or (c = '-') then
      Self.FPos := Self.FPos + 1
    else
      Break;
  end;
  if Self.FPos = start then Self.Fail('invalid number');
  raw := Copy(Self.FSrc, start, Self.FPos - start);
  Result := TJSONValue.Create;
  Result.FKind := jkInt;
  Result.FNum := raw;
end;

function TJSONReader.ParseArray: TJSONValue;
var arr, child: TJSONValue;
begin
  arr := JSONArray;
  Self.FPos := Self.FPos + 1;          { consume '[' }
  Self.SkipWS;
  if Self.Peek = ']' then
  begin
    Self.FPos := Self.FPos + 1;
    Result := arr;
    Exit;
  end;
  { A parse error raises out of the loop; the array built so far is freed
    on the way, or every rejected document leaked its partial tree. }
  try
    while True do
    begin
      Self.SkipWS;
      child := Self.ParseValue;           { temp before Add }
      arr.Add(child);
      Self.SkipWS;
      if Self.Peek = ',' then Self.FPos := Self.FPos + 1
      else if Self.Peek = ']' then
      begin
        Self.FPos := Self.FPos + 1;
        Break;
      end
      else Self.Fail('expected , or ]');
    end;
  except
    arr.FreeTree;
    raise;
  end;
  Result := arr;
end;

function TJSONReader.ParseObject: TJSONValue;
var obj, child: TJSONValue; key: AnsiString;
begin
  obj := JSONObject;
  Self.FPos := Self.FPos + 1;          { consume the opening brace }
  Self.SkipWS;
  if Self.Peek = '}' then
  begin
    Self.FPos := Self.FPos + 1;
    Result := obj;
    Exit;
  end;
  { as ParseArray: a parse error frees the object built so far }
  try
    while True do
    begin
      Self.SkipWS;
      if Self.Peek <> '"' then Self.Fail('expected string key');
      key := Self.ParseString;
      Self.SkipWS;
      if Self.Peek <> ':' then Self.Fail('expected :');
      Self.FPos := Self.FPos + 1;
      Self.SkipWS;
      child := Self.ParseValue;           { temp before AddPair }
      obj.AddPair(key, child);
      Self.SkipWS;
      if Self.Peek = ',' then Self.FPos := Self.FPos + 1
      else if Self.Peek = '}' then
      begin
        Self.FPos := Self.FPos + 1;
        Break;
      end
      else Self.Fail('expected , or }');
    end;
  except
    obj.FreeTree;
    raise;
  end;
  Result := obj;
end;

function TJSONReader.ParseValue: TJSONValue;
var c: Char;
begin
  Self.SkipWS;
  c := Self.Peek;
  if c = '{' then Result := Self.ParseObject
  else if c = '[' then Result := Self.ParseArray
  else if c = '"' then Result := JSONStr(Self.ParseString)
  else if c = 't' then
  begin
    if Self.ExpectLit('true') then Result := JSONBool(True)
    else begin Self.Fail('invalid literal'); Result := nil; end;
  end
  else if c = 'f' then
  begin
    if Self.ExpectLit('false') then Result := JSONBool(False)
    else begin Self.Fail('invalid literal'); Result := nil; end;
  end
  else if c = 'n' then
  begin
    if Self.ExpectLit('null') then Result := JSONNull
    else begin Self.Fail('invalid literal'); Result := nil; end;
  end
  else if (c = '-') or ((c >= '0') and (c <= '9')) then
    Result := Self.ParseNumber
  else
  begin
    Self.Fail('unexpected character');
    Result := nil;
  end;
end;

function JSONParse(const src: AnsiString): TJSONValue;
var rd: TJSONReader; v: TJSONValue;
begin
  rd := TJSONReader.Create;
  rd.FSrc := src;
  rd.FLen := Length(src);
  rd.FPos := 1;
  try
    v := rd.ParseValue;
  except
    rd.Free;                      { a rejected document frees its reader }
    raise;
  end;
  rd.SkipWS;
  if rd.FPos <= rd.FLen then
  begin
    rd.Free;
    v.FreeTree;                   { ...and a trailing-junk one its tree }
    raise EJSONError.Create('JSON: trailing data');
  end;
  rd.Free;
  Result := v;
end;


{ ---- the Python surface ---------------------------------------------------- }

function JsGiven(const v: Variant): Boolean;
begin
  JsGiven := not (pyvartag(v) in [0, 3, 4]) and
             not (pyvar_is_objtag(v) and (pyvarobj(v) = nil));
end;

function JsHook(const v: Variant): Boolean;
{ ...of an option that is no number either (a default read from a signature
  record has False as 0) }
begin
  JsHook := JsGiven(v) and not (pyvartag(v) in [1, 2]);
end;

procedure JsPut(var res: Variant; o: Pointer);
{ res takes over the one reference a fresh object has }
begin
  res := pynone;
  PPyVarRec(@res)^.VType := 7;
  PPyVarRec(@res)^.Payload := Int64(NativeInt(o));
end;

function JsCall(const cb, a: Variant): Variant;
begin
  JsCall := PyIterCallHook(pyvar_callable_ptr(cb, 'hook'), a);
end;

constructor JSONDecodeError.Create(const amsg, adoc: AnsiString; apos: Int64);
var i, c, ln, col: Int64;
begin
  { positions count characters, and the text is UTF-8 }
  ln := 1; col := 1; c := 0; i := 1;
  while (i <= Length(adoc)) and (c < apos) do
  begin
    if adoc[i] = #10 then begin Inc(ln); col := 1; end else Inc(col);
    Inc(i);
    while (i <= Length(adoc)) and ((Ord(adoc[i]) and $C0) = $80) do Inc(i);
    Inc(c);
  end;
  inherited Create(amsg + ': line ' + IntToStr(ln) + ' column ' + IntToStr(col) +
                   ' (char ' + IntToStr(apos) + ')');
  msg := amsg;
  doc := adoc;
  pos := apos;
  lineno := ln;
  colno := col;
end;

{ ---- writing ---- }

constructor JSONEncoder.Create(const skipkeys: Variant; const ensure_ascii: Variant;
                               const check_circular: Variant; const allow_nan: Variant;
                               const sort_keys: Variant; const indent: Variant;
                               const separators: Variant; const &default: Variant);
begin
  Self.skipkeys := pyvar_to_bool(skipkeys);
  Self.ensure_ascii := pyvar_to_bool(ensure_ascii);
  Self.check_circular := pyvar_to_bool(check_circular);
  Self.allow_nan := pyvar_to_bool(allow_nan);
  Self.sort_keys := pyvar_to_bool(sort_keys);
  Setup(indent, separators, &default);
end;

procedure JSONEncoder.Setup(const aindent, separators, adefault: Variant);
var l: TPyList;
begin
  if JsGiven(aindent) then Self.indent := aindent else Self.indent := pynone;
  if JsHook(adefault) then FDefault := adefault else FDefault := pynone;
  item_separator := ', ';
  key_separator := ': ';
  if JsHook(separators) then
  begin
    l := TPyList(pyvarobj(separators));
    item_separator := pystr_of(l.at(0));
    key_separator := pystr_of(l.at(1));
  end
  else if JsGiven(aindent) then item_separator := ',';
end;

procedure JSONEncoder.Put(const s: AnsiString);
var k, cap: Integer;
begin
  k := Length(s);
  if k = 0 then Exit;
  cap := Length(FBuf);
  if FLen + k > cap then
  begin
    if cap < 64 then cap := 64;
    while FLen + k > cap do cap := cap * 2;
    SetLength(FBuf, cap);
  end;
  Move(s[1], FBuf[FLen + 1], k);
  FLen := FLen + k;
end;

procedure JSONEncoder.PutStr(const s: AnsiString);
var i, st, n, cp, b: Integer; q: AnsiString;

  procedure U(c: Integer);
  var h: AnsiString;
  begin
    h := '0123456789abcdef';
    Put('\u' + h[(c shr 12) + 1] + h[((c shr 8) and 15) + 1] +
        h[((c shr 4) and 15) + 1] + h[(c and 15) + 1]);
  end;

begin
  Put('"');
  n := Length(s);
  i := 1;
  st := 1;                         { what is plain goes out in runs }
  while i <= n do
  begin
    b := Ord(s[i]);
    if (b >= 32) and (b <> 34) and (b <> 92) and ((b < 127) or not ensure_ascii) then
    begin
      Inc(i);
      Continue;
    end;
    if i > st then Put(Copy(s, st, i - st));
    if b < 128 then
    begin
      q := '';
      case b of
        34: q := '\"';
        92: q := '\\';
        10: q := '\n';
        13: q := '\r';
        9: q := '\t';
        12: q := '\f';
        8: q := '\b';
      end;
      if q <> '' then Put(q) else U(b);
      Inc(i);
    end
    else
    begin
      if (b >= $F0) and (i + 3 <= n) then
      begin
        cp := ((b and 7) shl 18) or ((Ord(s[i + 1]) and 63) shl 12) or
              ((Ord(s[i + 2]) and 63) shl 6) or (Ord(s[i + 3]) and 63);
        i := i + 4;
        cp := cp - $10000;
        U($D800 or (cp shr 10));
        U($DC00 or (cp and $3FF));
      end
      else if (b >= $E0) and (i + 2 <= n) then
      begin
        U(((b and 15) shl 12) or ((Ord(s[i + 1]) and 63) shl 6) or (Ord(s[i + 2]) and 63));
        i := i + 3;
      end
      else if (b >= $C0) and (i + 1 <= n) then
      begin
        U(((b and 31) shl 6) or (Ord(s[i + 1]) and 63));
        i := i + 2;
      end
      else
      begin
        U(b);
        Inc(i);
      end;
    end;
    st := i;
  end;
  if n >= st then Put(Copy(s, st, n - st + 1));
  Put('"');
end;

procedure JSONEncoder.NewLine(depth: Integer);
var i: Integer;
begin
  Put(#10);
  for i := 1 to depth do Put(FPad);
end;

procedure JSONEncoder.Enter(const v: Variant);
var i: Integer; x: Variant;
begin
  if not check_circular then Exit;
  for i := 0 to FOpen.count - 1 do
  begin
    x := FOpen.at(i);
    if PPyVarRec(@x)^.Payload = PPyVarRec(@v)^.Payload then
      raise ValueError.Create('Circular reference detected');
  end;
  FOpen.append(v);
end;

procedure JSONEncoder.Leave;
begin
  if check_circular then FOpen.pop;
end;

function JsFloat(d: Double; allow: Boolean): AnsiString;
var r: AnsiString;
begin
  { float.__repr__, the shortest text that reads back to the same double }
  if d <> d then r := 'NaN'
  else if d > 1.7976931348623157e308 then r := 'Infinity'
  else if d < -1.7976931348623157e308 then r := '-Infinity'
  else begin JsFloat := pyrepr_of(d); Exit; end;
  if not allow then
    raise ValueError.Create('Out of range float values are not JSON compliant: ' + pyrepr_of(d));
  JsFloat := r;
end;

{ a member of an IntEnum or a StrEnum is written as its value }
function JsMixed(const v: Variant): Boolean;
begin
  { not pyis_mix: the pinned compiler's pylib has none }
  Result := (pyvartag(v) = 7) and (pyvarobj(v) <> nil) and
            not (TObject(pyvarobj(v)) is TPyList) and not (TObject(pyvarobj(v)) is TPyDict) and
            (pydynattr_has_any_v(v, '__pxx_is_int__') or pydynattr_has_any_v(v, '__pxx_is_str__') or
             pydynattr_has_any_v(v, '__pxx_is_float__'));
end;

{ The value of a mixed enum's member. pydynattr_look is newer than the runtime
  of the pinned compiler, which builds this unit too. }
function JsMember(const v: Variant): Variant;
begin
{$if declared(pydynattr_look)}
  JsMember := pydynattr_look(v, '_value_');
{$else}
  JsMember := pydynattr_get(pyvarobj(v), '_value_');
{$endif}
end;

function JSONEncoder.KeyText(const k: Variant; var ok: Boolean): AnsiString;
begin
  if JsMixed(k) then begin KeyText := KeyText(JsMember(k), ok); Exit; end;
  ok := True;
  case pyvartag(k) of
    5, 6: KeyText := pystr_of(k);
    0: KeyText := 'null';
    4: if pyvar_to_bool(k) then KeyText := 'true' else KeyText := 'false';
    3: KeyText := JsFloat(pyvar_to_float(k), allow_nan);
  else
    if pytype_name_v(k) = 'int' then begin KeyText := pystr_of(k); Exit; end;
    ok := False;
    KeyText := '';
    if not skipkeys then
      raise TypeError.Create('keys must be str, int, float, bool or None, not ' + pytype_name_v(k));
  end;
end;

procedure JSONEncoder.ListValue(l: TPyList; depth: Integer);
var i: Integer;
begin
  if l.count = 0 then begin Put('[]'); Exit; end;
  Put('[');
  i := 0;
  while i < l.count do
  begin
    if i > 0 then Put(item_separator);
    if FLines then NewLine(depth + 1);
    Value(l.at(i), depth + 1);
    Inc(i);
  end;
  if FLines then NewLine(depth);
  Put(']');
end;

procedure JSONEncoder.DictValue(d: TPyDict; depth: Integer);
var i: Integer; ks: TPyList; ok, first: Boolean; t: AnsiString;
begin
  if d.count = 0 then begin Put('{}'); Exit; end;
  ks := d.keylist;                 { a fresh list, ours to release }
  try
    if sort_keys then ks.sort;
    Put('{');
    first := True;
    for i := 0 to ks.count - 1 do
    begin
      t := KeyText(ks.at(i), ok);
      if not ok then Continue;
      if not first then Put(item_separator);
      first := False;
      if FLines then NewLine(depth + 1);
      PutStr(t);
      Put(key_separator);
      Value(d.fetch(ks.at(i)), depth + 1);
    end;
    if FLines and not first then NewLine(depth);
    Put('}');
  finally
    PXXObjRelease(Pointer(ks));
  end;
end;

procedure JSONEncoder.Value(const v: Variant; depth: Integer);
var o: TObject;
begin
  if JsMixed(v) then begin Value(JsMember(v), depth); Exit; end;
  case pyvartag(v) of
    0: Put('null');
    4: if pyvar_to_bool(v) then Put('true') else Put('false');
    1, 2: Put(IntToStr(pyvar_to_int(v)));
    3: Put(JsFloat(pyvar_to_float(v), allow_nan));
    5, 6: PutStr(pystr_of(v));
  else
    o := nil;
    if pyvar_is_objtag(v) then
    begin
      o := TObject(pyvarobj(v));
      if o = nil then begin Put('null'); Exit; end;
    end
    else if pytype_name_v(v) = 'int' then begin Put(pystr_of(v)); Exit; end;
    Enter(v);
    if (o is TPyList) and (TPyList(o).FKind in [PYSEQ_LIST, PYSEQ_TUPLE]) then
      ListValue(TPyList(o), depth)
    else if o is TPyDict then DictValue(TPyDict(o), depth)
    else Value(&default(v), depth);
    Leave;
  end;
end;

function JSONEncoder.&default(const o: Variant): Variant;
begin
  if JsGiven(FDefault) then
    Result := JsCall(FDefault, o)
  else
    raise TypeError.Create('Object of type ' + pytype_name_v(o) + ' is not JSON serializable');
end;

function JSONEncoder.encode(const o: Variant): AnsiString;
var i: Integer; keep: TPyList;
begin
  FBuf := '';
  FLen := 0;
  FPad := '';
  FLines := JsGiven(indent);
  if FLines then
    if pyvartag(indent) in [5, 6] then FPad := pystr_of(indent)
    else for i := 1 to pyvar_to_int(indent) do FPad := FPad + ' ';
  keep := FOpen;                   { a default() may encode with this one too }
  FOpen := TPyList.Create;
  try
    Value(o, 0);
  finally
    PXXObjRelease(Pointer(FOpen));
    FOpen := keep;
  end;
  SetLength(FBuf, FLen);
  Result := FBuf;
  FBuf := '';
end;

function JSONEncoder.iterencode(const o: Variant): TPyList;
begin
  Result := TPyList.Create;
  Result.append(encode(o));
end;

function dumps(const obj: Variant; skipkeys: Boolean; ensure_ascii: Boolean;
               check_circular: Boolean; allow_nan: Boolean; const cls: Variant;
               const indent: Variant; const separators: Variant;
               const &default: Variant; sort_keys: Boolean): AnsiString;
var e: JSONEncoder; made: Variant;
begin
  if JsHook(cls) then
  begin
    made := PyCall0Hook(cls);
    e := JSONEncoder(pyvarobj(made));
    e.skipkeys := skipkeys;
    e.ensure_ascii := ensure_ascii;
    e.check_circular := check_circular;
    e.allow_nan := allow_nan;
    e.sort_keys := sort_keys;
    e.Setup(indent, separators, &default);
    dumps := e.encode(obj);
    Exit;
  end;
  e := JSONEncoder.Create(skipkeys, ensure_ascii, check_circular, allow_nan,
                          sort_keys, indent, separators, &default);
  try
    dumps := e.encode(obj);
  finally
    PXXObjRelease(Pointer(e));
  end;
end;

procedure dump(const obj: Variant; const fp: Variant; skipkeys: Boolean;
               ensure_ascii: Boolean; check_circular: Boolean; allow_nan: Boolean;
               const cls: Variant; const indent: Variant; const separators: Variant;
               const &default: Variant; sort_keys: Boolean);
var t: AnsiString; o: TObject; args: TPyList;
begin
  t := dumps(obj, skipkeys, ensure_ascii, check_circular, allow_nan, cls, indent,
             separators, &default, sort_keys);
  o := nil;
  if pyvar_is_objtag(fp) then o := TObject(pyvarobj(fp));
  if o = nil then
    raise AttributeError.Create('''' + pytype_name_v(fp) + ''' object has no attribute ''write''');
  if o is TPyFile then begin TPyFile(o).write(t); Exit; end;
  args := TPyList.Create;
  try
    args.append(t);
    { the pinned compiler's pylib has no call by name yet }
    {$if declared(PyMethCallHook)}
    PyMethCallHook(Pointer(o), 'write', Pointer(args));
    {$else}
    raise TypeError.Create('json.dump needs a file here');
    {$endif}
  finally
    PXXObjRelease(Pointer(args));
  end;
end;

{ ---- reading ---- }

constructor JSONDecoder.Create(const object_hook: Variant; const parse_float: Variant;
                               const parse_int: Variant; const parse_constant: Variant;
                               const strict: Variant; const object_pairs_hook: Variant);
begin
  FObjHook := pynone; FFloat := pynone; FInt := pynone; FConst := pynone; FPairs := pynone;
  if JsHook(object_hook) then FObjHook := object_hook;
  if JsHook(parse_float) then FFloat := parse_float;
  if JsHook(parse_int) then FInt := parse_int;
  if JsHook(parse_constant) then FConst := parse_constant;
  if JsHook(object_pairs_hook) then FPairs := object_pairs_hook;
  Self.strict := pyvar_to_bool(strict);
end;

function JsCharsBefore(const s: AnsiString; at: Integer): Integer;
var i, n: Integer;
begin
  n := 0;
  for i := 1 to at - 1 do
    if (i > Length(s)) or ((Ord(s[i]) and $C0) <> $80) then Inc(n);
  JsCharsBefore := n;
end;

procedure JSONDecoder.Fail(const m: AnsiString; at: Integer);
begin
  raise JSONDecodeError.Create(m, FSrc, JsCharsBefore(FSrc, at));
end;

procedure JSONDecoder.SkipWs;
begin
  while (FAt <= FEnd) and (FSrc[FAt] in [' ', #9, #10, #13]) do Inc(FAt);
end;

function JSONDecoder.Hex4(at: Integer): Integer;
var i, d, r: Integer; c: Char;
begin
  Hex4 := -1;
  if at + 3 > FEnd then Exit;
  r := 0;
  for i := at to at + 3 do
  begin
    c := FSrc[i];
    if (c >= '0') and (c <= '9') then d := Ord(c) - 48
    else if (c >= 'a') and (c <= 'f') then d := Ord(c) - 87
    else if (c >= 'A') and (c <= 'F') then d := Ord(c) - 55
    else Exit;
    r := r * 16 + d;
  end;
  Hex4 := r;
end;

function JsUtf8(cp: Integer): AnsiString;
begin
  if cp < $80 then JsUtf8 := Chr(cp)
  else if cp < $800 then JsUtf8 := Chr($C0 or (cp shr 6)) + Chr($80 or (cp and 63))
  else if cp < $10000 then
    JsUtf8 := Chr($E0 or (cp shr 12)) + Chr($80 or ((cp shr 6) and 63)) + Chr($80 or (cp and 63))
  else
    JsUtf8 := Chr($F0 or (cp shr 18)) + Chr($80 or ((cp shr 12) and 63)) +
              Chr($80 or ((cp shr 6) and 63)) + Chr($80 or (cp and 63));
end;

function JSONDecoder.Text: AnsiString;
{ the string whose opening quote is at FAt }
var start, st, cp, lo: Integer; c: Char; r: AnsiString;
begin
  start := FAt;
  Inc(FAt);
  r := '';
  st := FAt;
  while True do
  begin
    if FAt > FEnd then Fail('Unterminated string starting at', start);
    c := FSrc[FAt];
    if c = '"' then
    begin
      if r = '' then r := Copy(FSrc, st, FAt - st)
      else r := r + Copy(FSrc, st, FAt - st);
      Inc(FAt);
      Text := r;
      Exit;
    end;
    if (c < ' ') and strict then Fail('Invalid control character at', FAt);
    if c <> '\' then begin Inc(FAt); Continue; end;
    r := r + Copy(FSrc, st, FAt - st);
    if FAt >= FEnd then Fail('Unterminated string starting at', start);
    c := FSrc[FAt + 1];
    case c of
      '"', '\', '/': begin r := r + c; FAt := FAt + 2; end;
      'b': begin r := r + #8; FAt := FAt + 2; end;
      'f': begin r := r + #12; FAt := FAt + 2; end;
      'n': begin r := r + #10; FAt := FAt + 2; end;
      'r': begin r := r + #13; FAt := FAt + 2; end;
      't': begin r := r + #9; FAt := FAt + 2; end;
      'u':
        begin
          cp := Hex4(FAt + 2);
          if cp < 0 then Fail('Invalid \uXXXX escape', FAt + 1);
          FAt := FAt + 6;
          if (cp >= $D800) and (cp <= $DBFF) and (FAt + 5 <= FEnd) and
             (FSrc[FAt] = '\') and (FSrc[FAt + 1] = 'u') then
          begin
            lo := Hex4(FAt + 2);
            if (lo >= $DC00) and (lo <= $DFFF) then
            begin
              cp := $10000 + ((cp - $D800) shl 10) + (lo - $DC00);
              FAt := FAt + 6;
            end;
          end;
          r := r + JsUtf8(cp);
        end;
    else
      Fail('Invalid \escape', FAt);
    end;
    st := FAt;
  end;
end;

function JSONDecoder.Lit(const w: AnsiString): Boolean;
begin
  Result := Copy(FSrc, FAt, Length(w)) = w;
  if Result then FAt := FAt + Length(w);
end;

procedure JSONDecoder.Number(var res: Variant);
var p, st, i: Integer; whole: Boolean; t: AnsiString; n: Int64;

  function DigitAt(q: Integer): Boolean;
  begin
    DigitAt := (q <= FEnd) and (FSrc[q] >= '0') and (FSrc[q] <= '9');
  end;

begin
  st := FAt;
  p := FAt;
  if FSrc[p] = '-' then Inc(p);
  if not DigitAt(p) then Fail('Expecting value', st);
  if FSrc[p] = '0' then Inc(p) else while DigitAt(p) do Inc(p);
  whole := True;
  if (p <= FEnd) and (FSrc[p] = '.') and DigitAt(p + 1) then
  begin
    whole := False;
    Inc(p);
    while DigitAt(p) do Inc(p);
  end;
  if (p <= FEnd) and (FSrc[p] in ['e', 'E']) and
     (DigitAt(p + 1) or ((p < FEnd) and (FSrc[p + 1] in ['+', '-']) and DigitAt(p + 2))) then
  begin
    whole := False;
    p := p + 2;
    while DigitAt(p) do Inc(p);
  end;
  t := Copy(FSrc, st, p - st);
  FAt := p;
  if whole then
  begin
    if JsGiven(FInt) then begin res := JsCall(FInt, t); Exit; end;
    if Length(t) > 18 then begin res := pyint_v(t); Exit; end;
    n := 0;
    for i := 1 to Length(t) do
      if t[i] <> '-' then n := n * 10 + (Ord(t[i]) - 48);
    if t[1] = '-' then n := -n;
    res := n;
  end
  else if JsGiven(FFloat) then res := JsCall(FFloat, t)
  else res := pyfloat_parse(t);
end;

procedure JSONDecoder.ArrayValue(var res: Variant);
var l: TPyList; v: Variant; comma: Integer;
begin
  l := TPyList.Create;
  try
    Inc(FAt);
    SkipWs;
    if (FAt <= FEnd) and (FSrc[FAt] = ']') then Inc(FAt)
    else
      while True do
      begin
        Value(v);
        l.append(v);
        SkipWs;
        if (FAt <= FEnd) and (FSrc[FAt] = ']') then begin Inc(FAt); Break; end;
        if (FAt > FEnd) or (FSrc[FAt] <> ',') then Fail('Expecting '','' delimiter', FAt);
        comma := FAt;
        Inc(FAt);
        SkipWs;
        if (FAt <= FEnd) and (FSrc[FAt] = ']') then
          Fail('Illegal trailing comma before end of array', comma);
      end;
  except
    PXXObjRelease(Pointer(l));
    raise;
  end;
  JsPut(res, Pointer(l));
end;

procedure JSONDecoder.ObjectValue(var res: Variant);
var d: TPyDict; pairs, pair: TPyList; v, k, whole: Variant; comma: Integer; key: AnsiString;
begin
  { either the dict or the list of pairs is built, not both }
  d := nil;
  pairs := nil;
  if JsGiven(FPairs) then
  begin
    pairs := TPyList.Create;
    JsPut(whole, Pointer(pairs));
  end
  else
  begin
    d := TPyDict.Create;
    JsPut(whole, Pointer(d));
  end;
  Inc(FAt);
  SkipWs;
  if (FAt <= FEnd) and (FSrc[FAt] = '}') then Inc(FAt)
  else
    while True do
    begin
      if (FAt > FEnd) or (FSrc[FAt] <> '"') then
        Fail('Expecting property name enclosed in double quotes', FAt);
      key := Text;
      SkipWs;
      if (FAt > FEnd) or (FSrc[FAt] <> ':') then Fail('Expecting '':'' delimiter', FAt);
      Inc(FAt);
      SkipWs;
      Value(v);
      k := key;
      if d <> nil then d.store(k, v)
      else
      begin
        pair := TPyList.Create;
        pair.append(k);
        pair.append(v);
        pair.FKind := PYSEQ_TUPLE;
        pairs.append(pair);
        PXXObjRelease(Pointer(pair));
      end;
      SkipWs;
      if (FAt <= FEnd) and (FSrc[FAt] = '}') then begin Inc(FAt); Break; end;
      if (FAt > FEnd) or (FSrc[FAt] <> ',') then Fail('Expecting '','' delimiter', FAt);
      comma := FAt;
      Inc(FAt);
      SkipWs;
      if (FAt <= FEnd) and (FSrc[FAt] = '}') then
        Fail('Illegal trailing comma before end of object', comma);
    end;
  if pairs <> nil then res := JsCall(FPairs, whole)
  else if JsGiven(FObjHook) then res := JsCall(FObjHook, whole)
  else res := whole;
end;

procedure JSONDecoder.Value(var res: Variant);
var c: Char; name: AnsiString;
begin
  if FAt > FEnd then Fail('Expecting value', FAt);
  c := FSrc[FAt];
  name := '';
  case c of
    '"': res := Text;
    '{': ObjectValue(res);
    '[': ArrayValue(res);
    'n': if Lit('null') then res := pynone else Fail('Expecting value', FAt);
    't': if Lit('true') then res := True else Fail('Expecting value', FAt);
    'f': if Lit('false') then res := False else Fail('Expecting value', FAt);
    'N': if Lit('NaN') then name := 'NaN' else Fail('Expecting value', FAt);
    'I': if Lit('Infinity') then name := 'Infinity' else Fail('Expecting value', FAt);
    '-': if Lit('-Infinity') then name := '-Infinity' else Number(res);
    '0'..'9': Number(res);
  else
    Fail('Expecting value', FAt);
  end;
  if name = '' then Exit;
  if JsGiven(FConst) then res := JsCall(FConst, name)
  else if name = 'NaN' then res := pyfloat_parse('nan')
  else if name = 'Infinity' then res := pyfloat_parse('inf')
  else res := pyfloat_parse('-inf');
end;

function JSONDecoder.decode(const s: AnsiString): Variant;
begin
  FSrc := s;
  FEnd := Length(s);
  FAt := 1;
  SkipWs;
  Value(Result);
  SkipWs;
  if FAt <= FEnd then Fail('Extra data', FAt);
end;

function JSONDecoder.raw_decode(const s: AnsiString; idx: Integer): TPyList;
var v: Variant; i: Integer;
begin
  FSrc := s;
  FEnd := Length(s);
  FAt := 1;
  for i := 1 to idx do
  begin
    Inc(FAt);
    while (FAt <= FEnd) and ((Ord(s[FAt]) and $C0) = $80) do Inc(FAt);
  end;
  Value(v);
  Result := TPyList.Create;
  Result.append(v);
  Result.append(Int64(JsCharsBefore(s, FAt)));
  Result.FKind := PYSEQ_TUPLE;
end;

function JsBytesText(b: TPyBytes): AnsiString;
{ UTF-8, or UTF-16 and UTF-32 as their zero bytes give them away }
var n: Integer; e: AnsiString;

  function Z(i: Integer): Boolean;
  begin
    Z := (i < n) and (b.at(i) = 0);
  end;

  function Is2(x, y: Integer): Boolean;
  begin
    Is2 := (n >= 2) and (b.at(0) = x) and (b.at(1) = y);
  end;

begin
  n := b.count;
  e := 'utf-8';
  if Is2($FF, $FE) then
  begin
    if (n >= 4) and Z(2) and Z(3) then e := 'utf-32' else e := 'utf-16';
  end
  else if Is2($FE, $FF) then e := 'utf-16'
  else if (n >= 4) and Z(0) and Z(1) and (b.at(2) = $FE) and (b.at(3) = $FF) then e := 'utf-32'
  else if (n >= 3) and (b.at(0) = $EF) and (b.at(1) = $BB) and (b.at(2) = $BF) then
  begin
    e := b.decode('utf-8', 'surrogatepass');
    JsBytesText := Copy(e, 4, Length(e) - 3);
    Exit;
  end
  else if n >= 4 then
  begin
    if Z(0) then
    begin
      if Z(1) then e := 'utf-32-be' else e := 'utf-16-be';
    end
    else if Z(1) then
    begin
      if Z(2) or Z(3) then
      begin
        if Z(2) and Z(3) then e := 'utf-32-le' else e := 'utf-16-le';
      end
      else e := 'utf-16-le';
    end;
  end
  else if n = 2 then
  begin
    if Z(0) then e := 'utf-16-be' else if Z(1) then e := 'utf-16-le';
  end;
  JsBytesText := b.decode(e, 'surrogatepass');
end;

function loads(const s: Variant; const cls: Variant; const object_hook: Variant;
               const parse_float: Variant; const parse_int: Variant;
               const parse_constant: Variant; const object_pairs_hook: Variant;
               strict: Boolean): Variant;
var t: AnsiString; d: JSONDecoder; made: Variant; o: TObject;
begin
  o := nil;
  if pyvar_is_objtag(s) then o := TObject(pyvarobj(s));
  if pyvartag(s) in [5, 6] then
  begin
    t := pystr_of(s);
    if Copy(t, 1, 3) = #$EF#$BB#$BF then
      raise JSONDecodeError.Create('Unexpected UTF-8 BOM (decode using utf-8-sig)', t, 0);
  end
  else if o is TPyBytes then t := JsBytesText(TPyBytes(o))
  else
    raise TypeError.Create('the JSON object must be str, bytes or bytearray, not ' + pytype_name_v(s));
  if JsHook(cls) then
  begin
    made := PyCall0Hook(cls);
    d := JSONDecoder(pyvarobj(made));
    if JsHook(object_hook) then d.FObjHook := object_hook;
    if JsHook(parse_float) then d.FFloat := parse_float;
    if JsHook(parse_int) then d.FInt := parse_int;
    if JsHook(parse_constant) then d.FConst := parse_constant;
    if JsHook(object_pairs_hook) then d.FPairs := object_pairs_hook;
    loads := d.decode(t);
    Exit;
  end;
  d := JSONDecoder.Create(object_hook, parse_float, parse_int, parse_constant,
                          strict, object_pairs_hook);
  try
    loads := d.decode(t);
  finally
    PXXObjRelease(Pointer(d));
  end;
end;

function load(const fp: Variant; const cls: Variant; const object_hook: Variant;
              const parse_float: Variant; const parse_int: Variant;
              const parse_constant: Variant; const object_pairs_hook: Variant;
              strict: Boolean): Variant;
var o: TObject; args: TPyList; t: Variant;
begin
  o := nil;
  if pyvar_is_objtag(fp) then o := TObject(pyvarobj(fp));
  if o = nil then
    raise AttributeError.Create('''' + pytype_name_v(fp) + ''' object has no attribute ''read''');
  if o is TPyFile then t := TPyFile(o).read
  else
  begin
    args := TPyList.Create;
    try
      {$if declared(PyMethCallHook)}
      t := PyMethCallHook(Pointer(o), 'read', Pointer(args));
      {$else}
      raise TypeError.Create('json.load needs a file here');
      {$endif}
    finally
      PXXObjRelease(Pointer(args));
    end;
  end;
  load := loads(t, cls, object_hook, parse_float, parse_int, parse_constant,
                object_pairs_hook, strict);
end;

end.
