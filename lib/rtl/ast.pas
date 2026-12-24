{ SPDX-License-Identifier: Zlib }
unit ast;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ Python's `ast` module for the Nil-Python frontend — the `literal_eval` slice.

  Named `ast` so `import ast` needs no frontend change: NilPy turns `import X`
  into the unit resolver's `uses X`, so `ast.literal_eval(s)` resolves through
  ordinary unit scoping (same construction as lib/rtl/re.pas).

  WHAT THIS IS. `literal_eval` only — the safe evaluator for a string holding a
  Python LITERAL, which is what real programs reach for `ast` for (settings
  files, config values, a repr() round-trip). songformatter's driver is a colour
  written back as `str([0.7, 0.7, 0.5])` and read as a list of floats.

  The grammar is CPython's for literal_eval: numbers of every spelling and size,
  complex as `1+2j`, strings and bytes with prefixes, escapes and implicit
  joining, True / False / None / `...`, tuples, lists, dicts, sets and `set()`,
  comments, and line ends inside brackets. The rest of the `ast` module --
  parse(), NodeVisitor, the node classes -- is not here.

  What is no expression raises SyntaxError, and an expression that is no literal
  ValueError. }

interface

uses pylib, sysutils;

{ `ast.literal_eval(s)` — the value the literal denotes. A list or tuple comes
  back as a TPyList and a dict as a TPyDict, boxed in the variant, which is what
  the rest of NilPy already uses for those. }
function literal_eval(const s: AnsiString): Variant;

implementation

var
  gSrc: AnsiString;
  gPos: Integer;
  gDepth: Integer;     { open brackets }
  gEnded: Boolean;     { the expression's line has ended }

{ Box a container into the variant the caller receives (VT_OBJECT = tag 7,
  payload = the instance pointer). Every caller hands over a FRESH list or
  dict, so the variant takes Create's reference and must not retain: a retain
  here leaked every container literal_eval built (pin v451: 9 live per call of
  a three-container literal). }
function BoxObj(o: TObject): Variant;
begin
  PPyVarRec(@Result)^.VType := 7;
  PPyVarRec(@Result)^.Payload := Int64(NativeInt(Pointer(o)));
end;

procedure LitError(const what: AnsiString);
begin
  raise SyntaxError.Create(what);
end;

procedure LitMalformed;
begin
  raise ValueError.Create('malformed node or string');
end;

function At(ofs: Integer): Char;
begin
  if gPos + ofs <= Length(gSrc) then At := gSrc[gPos + ofs] else At := #0;
end;

{ Blanks and comments; a newline only inside brackets, or at the end }
procedure SkipWs;
begin
  while gPos <= Length(gSrc) do
    case gSrc[gPos] of
      ' ', #9, #12, #13: Inc(gPos);
      #10:
        begin
          if gDepth = 0 then gEnded := True;
          Inc(gPos);
        end;
      '\': if At(1) = #10 then Inc(gPos, 2) else Exit;
      '#': while (gPos <= Length(gSrc)) and (gSrc[gPos] <> #10) do Inc(gPos);
    else
      Exit;
    end;
end;

function ParseExpr: Variant; forward;

function HexVal(c: Char): Integer;
begin
  case c of
    '0'..'9': HexVal := Ord(c) - Ord('0');
    'a'..'f': HexVal := Ord(c) - Ord('a') + 10;
    'A'..'F': HexVal := Ord(c) - Ord('A') + 10;
  else
    HexVal := -1;
  end;
end;

procedure AddCode(var s: AnsiString; c: Integer);
begin
  if c < $80 then s := s + Chr(c)
  else if c < $800 then s := s + Chr($C0 or (c shr 6)) + Chr($80 or (c and $3F))
  else if c < $10000 then
    s := s + Chr($E0 or (c shr 12)) + Chr($80 or ((c shr 6) and $3F)) + Chr($80 or (c and $3F))
  else
    s := s + Chr($F0 or (c shr 18)) + Chr($80 or ((c shr 12) and $3F)) +
         Chr($80 or ((c shr 6) and $3F)) + Chr($80 or (c and $3F));
end;

{ One string token at gPos, its prefix included, as UTF-8, or as bytes }
function ParseStrTok(var isBytes: Boolean): AnsiString;
var q, c: Char; raw, triple: Boolean; n, k, v: Integer;
begin
  Result := '';
  raw := False;
  isBytes := False;
  while not (gSrc[gPos] in ['''', '"']) do
  begin
    if gSrc[gPos] in ['r', 'R'] then raw := True
    else if gSrc[gPos] in ['b', 'B'] then isBytes := True
    else if gSrc[gPos] in ['f', 'F', 't', 'T'] then LitMalformed;
    Inc(gPos);
  end;
  q := gSrc[gPos];
  triple := (At(1) = q) and (At(2) = q);
  if triple then Inc(gPos, 3) else Inc(gPos);
  while True do
  begin
    if (gPos > Length(gSrc)) or ((not triple) and (gSrc[gPos] = #10)) then
    begin
      if triple then LitError('unterminated triple-quoted string literal (detected at line 1) (<unknown>, line 1)')
      else LitError('unterminated string literal (detected at line 1) (<unknown>, line 1)');
    end;
    c := gSrc[gPos];
    if (c = q) and ((not triple) or ((At(1) = q) and (At(2) = q))) then Break;
    if isBytes and (Ord(c) > 127) then
      LitError('bytes can only contain ASCII literal characters (<unknown>, line 1)');
    if (c <> '\') or (gPos = Length(gSrc)) then
    begin
      Result := Result + c;
      Inc(gPos);
      continue;
    end;
    Inc(gPos);
    c := gSrc[gPos];
    if raw then
    begin
      Result := Result + '\' + c;
      Inc(gPos);
      continue;
    end;
    Inc(gPos);
    n := 0;
    case c of
      #10: ;
      'n': Result := Result + #10;
      't': Result := Result + #9;
      'r': Result := Result + #13;
      'a': Result := Result + #7;
      'b': Result := Result + #8;
      'f': Result := Result + #12;
      'v': Result := Result + #11;
      '\', '''', '"': Result := Result + c;
      '0'..'7':
        begin
          v := Ord(c) - Ord('0');
          k := 1;
          while (k < 3) and (gPos <= Length(gSrc)) and (gSrc[gPos] in ['0'..'7']) do
          begin
            v := v * 8 + Ord(gSrc[gPos]) - Ord('0');
            Inc(gPos);
            Inc(k);
          end;
          if isBytes then Result := Result + Chr(v and 255) else AddCode(Result, v);
        end;
      'x': n := 2;
      'u': if isBytes then Result := Result + '\u' else n := 4;
      'U': if isBytes then Result := Result + '\U' else n := 8;
    else
      Result := Result + '\' + c;
    end;
    if n > 0 then
    begin
      v := 0;
      for k := 1 to n do
      begin
        if (gPos > Length(gSrc)) or (HexVal(gSrc[gPos]) < 0) then
        begin
          if isBytes then raise ValueError.Create('invalid \x escape at position 0');
          LitError('(unicode error) ''unicodeescape'' codec can''t decode bytes: truncated escape');
        end;
        v := v * 16 + HexVal(gSrc[gPos]);
        Inc(gPos);
      end;
      if v > $10FFFF then
        LitError('(unicode error) ''unicodeescape'' codec can''t decode bytes: illegal Unicode character');
      if isBytes then Result := Result + Chr(v) else AddCode(Result, v);
    end;
  end;
  if triple then Inc(gPos, 3) else Inc(gPos);
end;

function AtString: Boolean;
var k: Integer;
begin
  k := 0;
  while (k < 3) and (At(k) in ['r', 'R', 'b', 'B', 'u', 'U', 'f', 'F', 't', 'T']) do Inc(k);
  AtString := At(k) in ['''', '"'];
end;

{ Adjacent strings are one }
function ParseStr: Variant;
var s: AnsiString; b, b2: Boolean; l: TPyList; i: Integer;
begin
  s := ParseStrTok(b);
  SkipWs;
  while (not gEnded) and AtString do
  begin
    s := s + ParseStrTok(b2);
    if b <> b2 then LitError('cannot mix bytes and nonbytes literals (<unknown>, line 1)');
    SkipWs;
  end;
  if not b then
  begin
    Result := s;
    Exit;
  end;
  l := TPyList.Create;
  for i := 1 to Length(s) do l.append(Ord(s[i]));
  Result := BoxObj(pybytes_from_list(l));
  PXXObjRelease(Pointer(l));
end;

{ 0x, 0o and 0b of any size: the digits as bits, the bits as bytes }
function BasedInt(const digits: AnsiString; bitsPer: Integer): Variant;
var l: TPyList; i, k, v, acc, n: Integer; b: TPyBytes; rev: array of Integer;
begin
  SetLength(rev, Length(digits) * bitsPer div 8 + 1);
  n := 0; acc := 0; k := 0;
  for i := Length(digits) downto 1 do
  begin
    v := HexVal(digits[i]);
    acc := acc or (v shl k);
    k := k + bitsPer;
    while k >= 8 do
    begin
      rev[n] := acc and 255;
      Inc(n);
      acc := acc shr 8;
      k := k - 8;
    end;
  end;
  if k > 0 then begin rev[n] := acc; Inc(n); end;
  l := TPyList.Create;
  for i := 0 to n - 1 do l.append(rev[i]);          { the low byte first }
  b := pybytes_from_list(l);
  Result := pyint_from_bytes_v(b, False);
  PXXObjRelease(Pointer(b));
  PXXObjRelease(Pointer(l));
end;

function ParseNum: Variant;
var txt: AnsiString; isFloat, any: Boolean; per, top: Integer; c: Char;

  procedure Digits(limit: Integer);
  begin
    while gPos <= Length(gSrc) do
    begin
      c := gSrc[gPos];
      if (c = '_') and any and (HexVal(At(1)) >= 0) and (HexVal(At(1)) < limit) then Inc(gPos)
      else if (HexVal(c) >= 0) and (HexVal(c) < limit) then
      begin
        txt := txt + c;
        any := True;
        Inc(gPos);
      end
      else Exit;
    end;
  end;

begin
  txt := '';
  any := False;
  isFloat := False;
  if (gSrc[gPos] = '0') and (At(1) in ['x', 'X', 'o', 'O', 'b', 'B']) then
  begin
    case At(1) of
      'x', 'X': begin per := 4; top := 16; end;
      'o', 'O': begin per := 3; top := 8; end;
    else
      per := 1; top := 2;
    end;
    Inc(gPos, 2);
    any := True;
    Digits(top);
    if txt = '' then LitError('invalid number literal (<unknown>, line 1)');
    Result := BasedInt(txt, per);
    Exit;
  end;
  Digits(10);
  if At(0) = '.' then
  begin
    isFloat := True;
    txt := txt + '.';
    Inc(gPos);
    any := False;
    Digits(10);
    if txt = '.' then LitError('invalid syntax (<unknown>, line 1)');
  end;
  if (At(0) in ['e', 'E']) and
     ((At(1) in ['0'..'9']) or ((At(1) in ['+', '-']) and (At(2) in ['0'..'9']))) then
  begin
    isFloat := True;
    txt := txt + 'e' + At(1);
    Inc(gPos, 2);
    any := True;
    Digits(10);
  end;
  if At(0) in ['j', 'J'] then
  begin
    Inc(gPos);
    Result := BoxObj(pycomplex_make(0.0, pyfloat_parse(txt)));
    Exit;
  end;
  if At(0) in ['a'..'z', 'A'..'Z', '_', '0'..'9'] then
    LitError('invalid decimal literal (<unknown>, line 1)');
  if isFloat then Result := pyfloat_parse(txt)
  else
  begin
    per := 1;
    while (per <= Length(txt)) and (txt[per] = '0') do Inc(per);
    if (per > 1) and (per <= Length(txt)) then
      LitError('leading zeros in decimal integer literals are not permitted; ' +
               'use an 0o prefix for octal integers (<unknown>, line 1)');
    if Length(txt) <= 18 then Result := StrToInt64(txt)
    else Result := pyint_v(txt);
  end;
end;

{ What follows an opening bracket, up to its closer. comma: whether there was one }
function ParseSeq(closer: Char; var comma: Boolean): TPyList;
var v: Variant;
begin
  Result := TPyList.Create;
  comma := False;
  Inc(gPos);
  Inc(gDepth);
  SkipWs;
  while (gPos <= Length(gSrc)) and (gSrc[gPos] <> closer) do
  begin
    v := ParseExpr;
    Result.append(v);
    SkipWs;
    if At(0) = ',' then
    begin
      comma := True;
      Inc(gPos);
      SkipWs;
    end
    else if At(0) <> closer then Break;
  end;
  if gPos > Length(gSrc) then LitError('''' + gSrc[1] + ''' was never closed (<unknown>, line 1)');
  if gSrc[gPos] <> closer then LitError('invalid syntax (<unknown>, line 1)');
  Inc(gPos);
  Dec(gDepth);
end;

function ParseBrace: Variant;
var k, v: Variant; d: TPyDict; l: TPyList;
begin
  Inc(gPos);
  Inc(gDepth);
  SkipWs;
  d := nil;
  l := nil;
  if At(0) = '}' then d := TPyDict.Create;
  while (gPos <= Length(gSrc)) and (gSrc[gPos] <> '}') do
  begin
    k := ParseExpr;
    SkipWs;
    if (d = nil) and (l = nil) then
      if At(0) = ':' then d := TPyDict.Create else l := TPyList.Create;
    if d <> nil then
    begin
      if At(0) <> ':' then LitError('invalid syntax (<unknown>, line 1)');
      Inc(gPos);
      SkipWs;
      v := ParseExpr;
      d.setitem(k, v);
      SkipWs;
    end
    else l.append(k);
    if At(0) = ',' then
    begin
      Inc(gPos);
      SkipWs;
    end
    else if At(0) <> '}' then Break;
  end;
  if gPos > Length(gSrc) then LitError('''{'' was never closed (<unknown>, line 1)');
  if gSrc[gPos] <> '}' then LitError('invalid syntax (<unknown>, line 1)');
  Inc(gPos);
  Dec(gDepth);
  if d <> nil then Result := BoxObj(d)
  else
  begin
    v := BoxObj(l);
    Result := BoxObj(pyset_of(v));
  end;
end;

function ParseName: Variant;
var st: Integer; w: AnsiString;
begin
  st := gPos;
  while (gPos <= Length(gSrc)) and
        ((gSrc[gPos] in ['a'..'z', 'A'..'Z', '0'..'9', '_']) or (Ord(gSrc[gPos]) > 127)) do Inc(gPos);
  w := Copy(gSrc, st, gPos - st);
  Result := pynone;
  if w = 'True' then Result := True
  else if w = 'False' then Result := False
  else if w = 'None' then Exit
  else if (w = 'set') and (At(0) = '(') and (At(1) = ')') then
  begin
    Inc(gPos, 2);
    Result := BoxObj(pylist_mark_set(TPyList.Create));
  end
  else LitMalformed;
end;

function ParseAtom: Variant;
var l: TPyList; comma: Boolean; c: Char;
begin
  if gPos > Length(gSrc) then LitError('invalid syntax (<unknown>, line 0)');
  c := gSrc[gPos];
  if AtString then Result := ParseStr
  else if c = '[' then Result := BoxObj(ParseSeq(']', comma))
  else if c = '(' then
  begin
    l := ParseSeq(')', comma);
    if (l.count = 1) and not comma then
    begin
      Result := l.at(0);                        { only parentheses }
      PXXObjRelease(Pointer(l));
    end
    else Result := BoxObj(pylist_mark_tuple(l));
  end
  else if c = '{' then Result := ParseBrace
  else if (c in ['0'..'9']) or ((c = '.') and (At(1) in ['0'..'9'])) then Result := ParseNum
  else if (c = '.') and (At(1) = '.') and (At(2) = '.') then
  begin
    Inc(gPos, 3);
    Result := pyellipsis;
  end
  else if (c in ['a'..'z', 'A'..'Z', '_']) or (Ord(c) > 127) then Result := ParseName
  else
  begin
    LitError('invalid syntax (<unknown>, line 1)');
    Result := pynone;
  end;
end;

function IsNumber(const v: Variant): Boolean;
begin
  IsNumber := pyvar_is_inttag(v) or (pyvartag(v) = 8193) or pyvar_is_floattag(v) or pycomplex_is(v);
end;

{ A sign applies to a number only }
function ParseSigned: Variant;
var neg: Boolean; v: Variant;
begin
  if not (At(0) in ['+', '-']) then begin Result := ParseAtom; Exit; end;
  neg := gSrc[gPos] = '-';
  Inc(gPos);
  SkipWs;
  if At(0) in ['+', '-', '~'] then LitMalformed;
  v := ParseAtom;
  if not IsNumber(v) then LitMalformed;
  if neg then
  begin
    if pycomplex_is(v) then Result := BoxObj(pycomplex_neg(TPyComplex(pyvarobj(v))))
    else if pyvar_is_floattag(v) then Result := -pyvar_to_float(v)
    else Result := pyint_v('-' + pystr_of(v));
  end
  else Result := v;
end;

function ParseExpr: Variant;
const OPS: array[1..6] of AnsiString = ('if ', 'and ', 'or ', 'in ', 'is ', 'not ');
var i: Integer; v, w: Variant; neg: Boolean; c: TPyComplex; re, im: Double;
begin
  v := ParseSigned;
  SkipWs;
  { `1+2j` }
  if (not gEnded) and (At(0) in ['+', '-']) then
  begin
    neg := gSrc[gPos] = '-';
    Inc(gPos);
    SkipWs;
    w := ParseAtom;
    if pycomplex_is(v) or not IsNumber(v) or not pycomplex_is(w) then LitMalformed;
    c := TPyComplex(pyvarobj(w));
    re := pyfloat_any(v);
    im := c.FIm;
    if neg then im := -im;
    v := BoxObj(pycomplex_make(re, im));
    SkipWs;
  end;
  if (not gEnded) and (gPos <= Length(gSrc)) and not (gSrc[gPos] in [',', ')', ']', '}', ':']) then
  begin
    for i := 1 to 6 do
      if Copy(gSrc, gPos, Length(OPS[i])) = OPS[i] then LitMalformed;
    if gSrc[gPos] in ['+', '-', '*', '/', '%', '.', '(', '[', '<', '>', '|', '&', '^', '@'] then LitMalformed;
    LitError('invalid syntax (<unknown>, line 1)');
  end;
  Result := v;
end;

function literal_eval(const s: AnsiString): Variant;
var l: TPyList; v: Variant;
begin
  gSrc := s;
  gPos := 1;
  gDepth := 0;
  gEnded := False;
  while At(0) in [' ', #9] do Inc(gPos);
  { blank and comment lines ahead of the expression }
  SkipWs;
  gEnded := False;
  v := ParseExpr;
  if (not gEnded) and (At(0) = ',') then
  begin
    { a tuple without its parentheses }
    l := TPyList.Create;
    l.append(v);
    while (not gEnded) and (At(0) = ',') do
    begin
      Inc(gPos);
      SkipWs;
      if gEnded or (gPos > Length(gSrc)) then Break;
      v := ParseExpr;
      l.append(v);
    end;
    v := BoxObj(pylist_mark_tuple(l));
  end;
  SkipWs;
  if gPos <= Length(gSrc) then LitError('invalid syntax (<unknown>, line 1)');
  Result := v;
end;

end.
