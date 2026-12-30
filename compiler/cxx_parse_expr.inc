{ ============================================================================
  cxx_parse_expr.inc -- the C++17 parser, part 2: expressions and statements.
  See cxx_parse.inc.
  ============================================================================ }

function CpParseCompound(newScope: Boolean): Integer; forward;
function CpParseStatement: Integer; forward;
function CpParseSimpleDecl(asStmt: Boolean): Integer; forward;
function CpParseInitializer(d: Integer; var style: Int64): Integer; forward;
function CpParseLambda: Integer; forward;
function CpParseBraced: Integer; forward;
function CpCannotStartOperand(const t: AnsiString): Boolean; forward;
function CpStmtIsDecl: Boolean; forward;

function CpBin(const op: AnsiString; a, b, tok: Integer): Integer;
begin
  Result := CtNode(cnkBinary, tok);
  CtNOp[Result] := op; CtNA[Result] := a; CtNB[Result] := b;
end;

{ ---------------------------------------------------------------- literals }

function CpHexVal(c: Char): Integer;
begin
  if (c >= '0') and (c <= '9') then Result := Ord(c) - Ord('0')
  else if (c >= 'a') and (c <= 'f') then Result := Ord(c) - Ord('a') + 10
  else if (c >= 'A') and (c <= 'F') then Result := Ord(c) - Ord('A') + 10
  else Result := -1;
end;

{ a numeric literal with a ud-suffix ([lex.ext]): s split into the
  literal (body) and its suffix (suf), and whether it is a floating one.
  False when s is a plain literal (no suffix, or only u/l/ll/f/... ) }
function CpNumUdl(const s: AnsiString; var body, suf: AnsiString; var isFl: Boolean): Boolean;
var i, n: Integer; hex: Boolean; r: AnsiString;
begin
  Result := False;
  n := Length(s);
  isFl := False;
  hex := (n > 1) and (s[1] = '0') and ((s[2] = 'x') or (s[2] = 'X') or (s[2] = 'b') or (s[2] = 'B'));
  i := 1;
  if hex then begin
    i := 3;
    while (i <= n) and ((s[i] in ['0'..'9', 'a'..'f', 'A'..'F', '''']) or (s[i] = '.')) do begin
      if s[i] = '.' then isFl := True;
      Inc(i);
    end;
    if (i <= n) and ((s[i] = 'p') or (s[i] = 'P')) then begin
      isFl := True; Inc(i);
      if (i <= n) and ((s[i] = '+') or (s[i] = '-')) then Inc(i);
      while (i <= n) and (s[i] in ['0'..'9']) do Inc(i);
    end;
  end else begin
    while (i <= n) and ((s[i] in ['0'..'9', '''']) or (s[i] = '.')) do begin
      if s[i] = '.' then isFl := True;
      Inc(i);
    end;
    if (i < n) and ((s[i] = 'e') or (s[i] = 'E')) and
       ((s[i + 1] in ['0'..'9']) or ((i + 1 < n) and ((s[i + 1] = '+') or (s[i + 1] = '-')) and (s[i + 2] in ['0'..'9']))) then begin
      isFl := True; Inc(i);
      if (s[i] = '+') or (s[i] = '-') then Inc(i);
      while (i <= n) and (s[i] in ['0'..'9']) do Inc(i);
    end;
  end;
  r := Copy(s, i, n - i + 1);
  if r = '' then Exit;
  { the literal's own suffixes }
  if isFl then begin
    if (r = 'f') or (r = 'F') or (r = 'l') or (r = 'L') then Exit;
    if (Length(r) > 1) and ((r[1] = 'f') or (r[1] = 'F')) and (r[2] in ['0'..'9']) then Exit;   { f16, f32 }
  end else
    if (Length(r) <= 3) and (r[1] in ['u', 'U', 'l', 'L', 'z', 'Z']) and
       (r[Length(r)] in ['u', 'U', 'l', 'L', 'z', 'Z']) then Exit;
  if not ((r[1] = '_') or (r[1] in ['a'..'z', 'A'..'Z'])) then Exit;
  body := Copy(s, 1, i - 1);
  suf := r;
  Result := True;
end;

function CpIntLit(const s: AnsiString; tok: Integer): Integer;
var i, base, dv, nL: Integer; v: QWord; isU, isFloat: Boolean; digits: AnsiString;
begin
  { a float? }
  isFloat := False;
  if (Length(s) > 1) and ((s[2] = 'x') or (s[2] = 'X')) then
  begin
    for i := 1 to Length(s) do if (s[i] = '.') or (s[i] = 'p') or (s[i] = 'P') then isFloat := True;
  end
  else
    for i := 1 to Length(s) do if (s[i] = '.') or (s[i] = 'e') or (s[i] = 'E') then isFloat := True;
  if isFloat then
  begin
    Result := CtNode(cnkFloatLit, tok);
    { without digit separators: the C it becomes has none }
    digits := '';
    for i := 1 to Length(s) do if s[i] <> '''' then digits := digits + s[i];
    CtNStr[Result] := digits;
    i := Length(s);
    if (s[i] = 'f') or (s[i] = 'F') then CtNType[Result] := CtTBuiltin[ctbFloat]
    else if (s[i] = 'l') or (s[i] = 'L') then CtNType[Result] := CtTBuiltin[ctbLDouble]
    else CtNType[Result] := CtTBuiltin[ctbDouble];
    Exit;
  end;
  digits := '';
  for i := 1 to Length(s) do if s[i] <> '''' then digits := digits + s[i];
  base := 10; i := 1;
  if (Length(digits) > 1) and (digits[1] = '0') and ((digits[2] = 'x') or (digits[2] = 'X')) then begin base := 16; i := 3; end
  else if (Length(digits) > 1) and (digits[1] = '0') and ((digits[2] = 'b') or (digits[2] = 'B')) then begin base := 2; i := 3; end
  else if (Length(digits) > 1) and (digits[1] = '0') then begin base := 8; i := 2; end;
  v := 0;
  while i <= Length(digits) do
  begin
    dv := CpHexVal(digits[i]);
    if (dv < 0) or (dv >= base) then Break;
    v := v * QWord(base) + QWord(dv);
    Inc(i);
  end;
  isU := False; nL := 0;
  while i <= Length(digits) do
  begin
    if (digits[i] = 'u') or (digits[i] = 'U') then isU := True
    else if (digits[i] = 'l') or (digits[i] = 'L') then Inc(nL);
    Inc(i);
  end;
  Result := CtNode(cnkIntLit, tok);
  CtNIVal[Result] := Int64(v);
  { [lex.icon]: the first type that holds the value; a non-decimal literal
    may also take the unsigned type of each rank }
  if (nL = 0) and not isU and (v <= $7FFFFFFF) then CtNType[Result] := CtTBuiltin[ctbInt]
  else if (nL = 0) and (isU or (base <> 10)) and (v <= $FFFFFFFF) then CtNType[Result] := CtTBuiltin[ctbUInt]
  else if (nL <= 1) and not isU and (v <= QWord($7FFFFFFFFFFFFFFF)) then CtNType[Result] := CtTBuiltin[ctbLong]
  else if (nL <= 1) and (isU or (base <> 10)) then CtNType[Result] := CtTBuiltin[ctbULong]
  else if not isU and (v <= QWord($7FFFFFFFFFFFFFFF)) then CtNType[Result] := CtTBuiltin[ctbLLong]
  else CtNType[Result] := CtTBuiltin[ctbULLong];
end;

{ one (possibly escaped) character of a literal body at s[i]; advances i }
function CpUnescape(const s: AnsiString; var i: Integer): Int64;
var c: Char; v: Int64; n: Integer;
begin
  c := s[i];
  if c <> '\' then begin Result := Ord(c); Inc(i); Exit; end;
  Inc(i);
  c := s[i];
  Inc(i);
  case c of
    'n': Result := 10; 't': Result := 9; 'r': Result := 13; 'a': Result := 7;
    'b': Result := 8; 'f': Result := 12; 'v': Result := 11; 'e': Result := 27;
    '0'..'7':
      begin
        v := Ord(c) - Ord('0'); n := 1;
        while (n < 3) and (i <= Length(s)) and (s[i] >= '0') and (s[i] <= '7') do
        begin
          v := v * 8 + Ord(s[i]) - Ord('0'); Inc(i); Inc(n);
        end;
        Result := v;
      end;
    'x':
      begin
        v := 0;
        while (i <= Length(s)) and (CpHexVal(s[i]) >= 0) do begin v := v * 16 + CpHexVal(s[i]); Inc(i); end;
        Result := v;
      end;
    'u', 'U':
      begin
        v := 0;
        if c = 'u' then n := 4 else n := 8;
        while (n > 0) and (i <= Length(s)) and (CpHexVal(s[i]) >= 0) do
        begin
          v := v * 16 + CpHexVal(s[i]); Inc(i); Dec(n);
        end;
        Result := v;
      end;
  else
    Result := Ord(c);
  end;
end;

{ UTF-8 bytes of a code point (for u8 / plain strings with \u escapes) }
function CpUtf8(cp: Int64): AnsiString;
begin
  if cp < $80 then Result := Chr(cp)
  else if cp < $800 then Result := Chr($C0 or (cp shr 6)) + Chr($80 or (cp and $3F))
  else if cp < $10000 then
    Result := Chr($E0 or (cp shr 12)) + Chr($80 or ((cp shr 6) and $3F)) + Chr($80 or (cp and $3F))
  else
    Result := Chr($F0 or (cp shr 18)) + Chr($80 or ((cp shr 12) and $3F)) +
              Chr($80 or ((cp shr 6) and $3F)) + Chr($80 or (cp and $3F));
end;

{ one source character of a wide literal at s[i]: a UTF-8 sequence is one
  code point (L"понедельник" is 11 wchar_t, not 22: fmt xchar-test
  escape_string), an escape is CpUnescape's }
function CpWideUnit(const s: AnsiString; var i: Integer): Int64;
var c, n, k: Integer;
begin
  c := Ord(s[i]);
  if (c < $C0) or (c > $F7) then begin Result := CpUnescape(s, i); Exit; end;
  if c >= $F0 then begin n := 3; Result := c and $07; end
  else if c >= $E0 then begin n := 2; Result := c and $0F; end
  else begin n := 1; Result := c and $1F; end;
  if i + n > Length(s) then begin Result := CpUnescape(s, i); Exit; end;
  for k := 1 to n do
    if (Ord(s[i + k]) and $C0) <> $80 then begin Result := CpUnescape(s, i); Exit; end;
  for k := 1 to n do Result := (Result shl 6) or (Ord(s[i + k]) and $3F);
  i := i + n + 1;
end;

function CpCharLit(const s: AnsiString; tok: Integer): Integer;
var i: Integer; v: Int64; pre: AnsiString;
begin
  i := 1; pre := '';
  while s[i] <> '''' do begin pre := pre + s[i]; Inc(i); end;
  Inc(i);
  if (pre = 'L') or (pre = 'u') or (pre = 'U') then v := CpWideUnit(s, i)
  else v := CpUnescape(s, i);
  Result := CtNode(cnkCharLit, tok);
  CtNIVal[Result] := v;
  if pre = 'L' then CtNType[Result] := CtTBuiltin[ctbWChar]
  else if pre = 'u' then CtNType[Result] := CtTBuiltin[ctbChar16]
  else if pre = 'U' then CtNType[Result] := CtTBuiltin[ctbChar32]
  else if pre = 'u8' then CtNType[Result] := CtTBuiltin[ctbChar8]
  else
  begin
    if v > 127 then v := v - 256;   { plain char is signed on x86-64 }
    CtNIVal[Result] := v;
    CtNType[Result] := CtTBuiltin[ctbChar];
  end;
end;

{ adjacent string literals concatenate; the widest prefix wins. The node
  stores the BYTES for narrow strings, and code units as 4-byte little-endian
  groups for wide ones (CtNIVal = unit width) }
function CpStrLit: Integer;
var s, body, pre, outS: AnsiString; i, width, tok: Integer; v: Int64; units: array of Int64; n, k: Integer;
    u32: Boolean;
begin
  tok := CpP;
  n := 0; SetLength(units, 64);
  width := 1;
  u32 := False;
  while CpKind = CXK_STR do
  begin
    s := CpTok;
    i := 1; pre := '';
    while s[i] <> '"' do begin pre := pre + s[i]; Inc(i); end;
    { U"..." is an array of char32_t, L"..." of wchar_t: both 4 bytes, but
      U"x" typed wchar_t made no std::u32string (fmt / nlohmann's
      U"\"" + std::u32string (n, U'a'): no viable operator+) }
    if pre = 'U' then u32 := True else if pre = 'L' then u32 := False;
    if pre = 'L' then width := 4 else if pre = 'U' then width := 4
    else if (pre = 'u') and (width < 2) then width := 2;
    body := Copy(s, i + 1, Length(s) - i - 1);
    i := 1;
    while i <= Length(body) do
    begin
      if (pre = 'L') or (pre = 'u') or (pre = 'U') then v := CpWideUnit(body, i)
      else v := CpUnescape(body, i);
      if n + 1 >= Length(units) then SetLength(units, n * 2 + 2);
      { u"...": a code point past the BMP is a surrogate pair }
      if (pre = 'u') and (v > $FFFF) and (v <= $10FFFF) then
      begin
        units[n] := $D800 + ((v - $10000) shr 10);
        Inc(n);
        v := $DC00 + ((v - $10000) and $3FF);
      end;
      units[n] := v;
      Inc(n);
    end;
    CpNext;
  end;
  Result := CtNode(cnkStrLit, tok);
  CtNIVal[Result] := width;
  outS := '';
  if width = 1 then
  begin
    for k := 0 to n - 1 do
      if units[k] > 255 then outS := outS + CpUtf8(units[k]) else outS := outS + Chr(units[k]);
    CtNType[Result] := CtTyArray(CtTyCv(CtTBuiltin[ctbChar], CtCvConst), Length(outS) + 1);
  end
  else
  begin
    for k := 0 to n - 1 do
      outS := outS + Chr(units[k] and $FF) + Chr((units[k] shr 8) and $FF) +
              Chr((units[k] shr 16) and $FF) + Chr((units[k] shr 24) and $FF);
    if width = 2 then CtNType[Result] := CtTyArray(CtTyCv(CtTBuiltin[ctbChar16], CtCvConst), n + 1)
    else if u32 then CtNType[Result] := CtTyArray(CtTyCv(CtTBuiltin[ctbChar32], CtCvConst), n + 1)
    else CtNType[Result] := CtTyArray(CtTyCv(CtTBuiltin[ctbWChar], CtCvConst), n + 1);
  end;
  CtNStr[Result] := outS;
end;

{ ---------------------------------------------------------------- template args }

{ a template argument that starts like a type but is a functional cast:
  `bool(_Bn::value)`, `T{}`. A type has parameters or a pointer
  declarator in its parentheses (`void(int)`, `int(*)()`, `void()`). }
function CpTypeArgIsExpr: Boolean;
var save, dep: Integer; sp: TCpSpec; s: AnsiString;
begin
  save := CpP;
  CpParseDeclSpecs(sp);
  Result := False;
  if CpIs('{') then Result := True
  else if CpIs('(') and (CpPeek(1) = ')') and ((CpPeek(2) = '(') or (CpPeek(2) = '.') or
          (CpPeek(2) = '->') or (CpPeek(2) = '[')) then
    Result := True   { `less<T>()(a, b)`: a function type cannot be called }
  else if CpIs('(') then
  begin
    s := CpPeek(1);
    if not ((s = ')') or (s = '*') or (s = '&') or (s = '&&') or (s = '...') or (s = '[')) then
    begin
      CpNext;
      Result := not CpStartsType;
      { `R (C::*)(A)`: a pointer to member }
      if Result and (CpIsIdent or CpIs('::')) then
      begin
        CpParseQualifier(dep);
        if CpIs('*') then Result := False;
      end;
    end;
  end;
  CpRestore(save);
end;

{ after `<`: type or expression arguments up to the closing `>` }
function CpParseTemplateArgs: Integer;
var items: array of Integer; n, a, e, t, save, sc, dep, k: Integer; isPack, saveQ: Boolean;
begin
  { the arguments are ordinary types and expressions, even in a declarator's qualifier }
  saveQ := CpDeclQual;
  CpDeclQual := False;
  n := 0;
  SetLength(items, 4);
  Inc(CpNoGt);
  while not (CpIs('>') or CpIs('>>') or CpIs('>=') or CpIs('>>=')) do
  begin
    { a template template argument: a name of a template with no <...> }
    save := CpP;
    a := -1;
    if CpIsIdent or CpIs('::') then
    begin
      sc := CpParseQualifier(dep);
      if CpIsIdent and (sc <> -2) then
      begin
        if sc >= 0 then t := CpLookupIn(sc, CpTok) else t := CpLookup(CpTok);
        t := CpTemplateOf(t);
        { inside its own class, the template's name is the injected class
          name, a type (`__normal_iterator<pointer, vector>`) }
        if (t >= 0) and (sc = -1) then
        begin
          k := CpScope;
          while k >= 0 do
          begin
            if (CtSKind[k] = cskClass) and (CtSOwner[k] >= 0) and
               ((CtDPattern[t] = CtSOwner[k]) or (CtDPattern[CtSOwner[k]] = t)) then
            begin
              t := -1;
              Break;
            end;
            k := CtSParent[k];
          end;
        end;
        if (t >= 0) and ((CpPeek(1) = ',') or (CpPeek(1) = '>') or (CpPeek(1) = '>>') or
           (CpPeek(1) = '...')) then
        begin
          CpNext;
          isPack := CpAccept('...');
          a := CtArg(3, -1, -1, t, 0);
          { a member template of a concrete specialization (`B<of<double>
            ::type>`): found in the primary's scope, it names the class's
            parameters, which only the instance binds. The qualifier goes
            with it, and substitution names the instance's member }
          if (sc >= 0) and (dep >= 0) and (CtTKind[dep] = ctkSpecial) and not CtIsDependent(dep) and
             not CpArgsDependent(CtTList[dep]) and CpNestedInPattern(t) then
            a := CtArg(3, dep, -1, t, 0);
          if isPack then a := CtArg(4, CtListFrom([a], 1), -1, t, 0);
        end;
      end;
      if a < 0 then CpRestore(save);
    end;
    if a >= 0 then
    begin
      { already made }
    end
    else if CpStartsType and not CpTypeArgIsExpr then
    begin
      save := CpP;
      t := CpParseTypeId;
      { `T...` and `Ts&...` }
      isPack := CpAccept('...');
      if isPack then t := CtTyPack(t);
      a := CtArg(1, t, -1, -1, 0);
      { a type that turned out to be followed by an operator was an expression }
      if not (CpIs(',') or CpIs('>') or CpIs('>>') or CpIs('>=') or CpIs('>>=')) then
      begin
        CpRestore(save);
        e := CpParseAssignExpr;
        if CpAccept('...') then
        begin
          t := CtNode(cnkPackExpand, CtNTok[e]); CtNA[t] := e; e := t;
        end;
        a := CtArg(2, -1, e, -1, 0);
      end;
    end
    else
    begin
      e := CpParseAssignExpr;
      if CpAccept('...') then
      begin
        t := CtNode(cnkPackExpand, CtNTok[e]); CtNA[t] := e; e := t;
      end;
      a := CtArg(2, -1, e, -1, 0);
      if CtNKind[e] = cnkIntLit then CtAVal[a] := CtNIVal[e];
      { where its names are looked up: sema resolves them where the
        template-id is used, which may be elsewhere (a typedef in a
        namespace naming et<QP>, QP in that namespace) }
      if CtNScope[e] < 0 then CtNScope[e] := CpScope;
      { a lone name of an enumerator or variable of namespace scope is
        resolved here, so the template-id means one specialization from
        the start: instantiated while parsing (a class member typedef
        hash_set<int_hash<machine_mode, E_VOIDmode, E_BLKmode>>), it was
        otherwise keyed by the unresolved names, and again by their values
        once sema resolved them: two hash_sets (gcc tree-vect-stmts.cc) }
      if (CtNKind[e] = cnkName) and (CtNDecl[e] < 0) and (CtNQual[e] = -1) and (CtNTArgs[e] < 0) then
      begin
        t := CpLookup(CtNStr[e]);
        if (t >= 0) and ((CtDKind[t] = cdkEnumerator) or (CtDKind[t] = cdkVar)) and (CtDScope[t] >= 0) and
           ((CtSKind[CtDScope[t]] = cskNamespace) or
            ((CtSKind[CtDScope[t]] = cskEnum) and (CtSParent[CtDScope[t]] >= 0) and
             (CtSKind[CtSParent[CtDScope[t]]] = cskNamespace))) then
        begin
          CtNDecl[e] := t;
          if CtNType[e] < 0 then CtNType[e] := CtDType[t];
        end;
      end;
    end;
    if n >= Length(items) then SetLength(items, n * 2);
    items[n] := a;
    Inc(n);
    if not CpAccept(',') then Break;
  end;
  Dec(CpNoGt);
  CpExpectGt;
  CpDeclQual := saveQ;
  Result := CtListFrom(items, n);
end;

{ ---------------------------------------------------------------- primary }

{ does unqualified name s, found as d (a function), also name a function
  template: an overload of d's, or one a using-directive of an enclosing
  namespace brings in? Unqualified lookup takes both ([namespace.udir]/2):
  llvm Core.cpp's own global `unwrap (LLVMBasicBlockRef *)` overloads,
  with llvm's `template <T> T *unwrap (LLVMTypeRef)` under `using
  namespace llvm`, made `unwrap<FunctionType> (Ty)` a comparison }
function CpFuncNameHasTemplate(d: Integer; const s: AnsiString): Boolean;
var k, sc, steps: Integer;
begin
  Result := False;
  k := d; steps := 0;
  while (k >= 0) and (steps < 10000) do
  begin
    if (CtDName[k] = s) and CpDeclIsTemplate(k) then begin Result := True; Exit; end;
    k := CtDShadow[k]; Inc(steps);
  end;
  sc := CpScope;
  while sc >= 0 do
  begin
    if CtSKind[sc] = cskNamespace then
    begin
      k := CpLookupUsing(sc, s, 0); steps := 0;
      while (k >= 0) and (steps < 10000) do
      begin
        if (CtDName[k] = s) and CpDeclIsTemplate(k) then begin Result := True; Exit; end;
        k := CtDShadow[k]; Inc(steps);
      end;
    end;
    sc := CtSParent[sc];
  end;
end;

{ an id-expression: qualified names, template-ids, operator names, ~X }
function CpParseIdExpr: Integer;
var n, sc, dep, d: Integer; nm: TCpName; s: AnsiString;
begin
  n := CtNode(cnkName, CpP);
  sc := CpParseQualifier(dep);
  if sc = -2 then
  begin
    CtNType2[n] := dep;     { dependent qualifier: resolved at instantiation }
    CtNQual[n] := -2;
  end
  else
  begin
    CtNQual[n] := sc;
    { `O<char>::count`: sc is the primary template's scope; sema looks the
      name up again in the instance }
    if (sc >= 0) and (dep >= 0) and (CtTKind[dep] = ctkSpecial) then CtNType2[n] := dep;
  end;
  CpAccept('template');
  if CpIs('operator') or CpIs('~') then
  begin
    CpParseDeclName(nm);
    CtNStr[n] := nm.Ident;
    if nm.IsConv then CtNType[n] := nm.ConvTy
    { an operator function template named with its arguments:
      `operator()<bool> (value)` (fmt printf.h's arg_converter). By shape,
      as the template may be declared further down the class }
    else if CpIs('<') and CpLooksLikeTArgs then begin
      CpNext;
      CtNTArgs[n] := CpParseTemplateArgs;
    end;
    Result := n;
    Exit;
  end;
  if not CpIsIdent then CpError('expected a name');
  s := CpTok;
  CtNStr[n] := s;
  CtNTok[n] := CpP;
  CpNext;
  if CpIs('<') then
  begin
    if sc >= 0 then d := CpLookupIn(sc, s)
    else if sc = -2 then begin
      { a dependent qualifier whose primary template declares s a member
        template: `G<decltype (y)>::inv<3> (4)` in plain code, a decltype
        argument only looking dependent while parsing }
      d := -1;
      if (dep >= 0) and (CtTKind[dep] = ctkSpecial) and (CtTDecl[dep] >= 0) and
         (CpInnerOf(CtTDecl[dep]) >= 0) then begin
        d := CpLookupIn(CpInnerOf(CtTDecl[dep]), s);
        if not CpDeclIsTemplate(d) then d := -1;
      end;
    end
    else d := CpLookup(s);
    { after `.` / `->` what the enclosing scope calls s says nothing: the
      member is looked up in the object's class first, and the shape below
      decides. llvm's DataLayout.cpp `LHS.BitWidth < RHSBitWidth` with a
      variable template llvm::BitWidth in scope read `BitWidth <` as a
      template-id }
    if CpMemberCtx and (sc < 0) and (sc <> -2) then d := -1;
    if CpDeclIsTemplate(d) or
       ((sc = -1) and not CpMemberCtx and (d >= 0) and (CtDKind[d] = cdkFunc) and CpFuncNameHasTemplate(d, s)) or
       { a function template's own name inside its body: its pattern sits in
         the template scope, whose template is made after the body
         (f<T>(n - 1); gcc machmode.h's dyn_cast <T> (m) in another dyn_cast) }
       ((d >= 0) and (CtDKind[d] = cdkFunc) and (CtDScope[d] >= 0) and
        (CtSKind[CtDScope[d]] = cskTemplate) and (CtSOwner[CtDScope[d]] < 0)) or
       ((sc = -2) and (CtNKind[n] = cnkName) and
       (CxTokS[CpP - 2] = 'template')) or
       { `obj.f<T>()`: the member is looked up in obj's class, which only
         sema knows; take it as a template-id when the shape says so. What
         the enclosing scope calls f does not matter ([basic.lookup.classref]):
         inside llvm's ErrorList, derived from ErrorInfoBase with its own
         non-template isA, `E1.isA<ErrorList>()` (Error's member template)
         was read as `E1.isA < ErrorList > ()`, the error in ~55 of
         LLVMSupport's units. `obj.template f<T>` is a template-id outright. }
       (CpMemberCtx and (sc < 0) and (sc <> -2) and
        ((CxTokS[CpP - 2] = 'template') or CpLooksLikeTArgs)) then
    begin
      CpNext;
      CtNTArgs[n] := CpParseTemplateArgs;
    end;
  end;
  Result := n;
end;

{ at `<`: does a balanced `<...>` follow, closed before any semicolon,
  brace, `&&` or `||` at the top, and followed by `(` or `::`? }
function CpLooksLikeTArgs: Boolean;
var i, angle, par, steps: Integer; t: AnsiString;
begin
  Result := False;
  i := CpP + 1; angle := 1; par := 0; steps := 0;
  while (i < CxTokN) and (steps < 400) do
  begin
    t := CxTokS[i];
    Inc(steps);
    if (t = '(') or (t = '[') then Inc(par)
    else if (t = ')') or (t = ']') then begin Dec(par); if par < 0 then Exit; end
    else if (t = ';') or (t = '{') or (t = '}') then Exit
    else if par = 0 then
    begin
      if (t = '&&') or (t = '||') then Exit;
      if t = '<' then Inc(angle)
      else if t = '>' then Dec(angle)
      else if t = '>>' then Dec(angle, 2);
      if angle <= 0 then
      begin
        if (angle = 0) and (i + 1 < CxTokN) then
          Result := (CxTokS[i + 1] = '(') or (CxTokS[i + 1] = '::') or
            { `obj.f<T>` named, not called (`members_if (DFG.IsRef<Use>,
              DFG)`, llvm RDFLiveness.cpp): `a.f < b >` cannot end an
              operand, so a closer after it makes it a template-id. Not
              inside template arguments, whose own `>` this could be }
            (CpMemberCtx and (CpNoGt = 0) and
             ((CxTokS[i + 1] = ',') or (CxTokS[i + 1] = ')') or (CxTokS[i + 1] = ';') or (CxTokS[i + 1] = ']')));
        Exit;
      end;
    end;
    Inc(i);
  end;
end;

{ `(` ... `)` already past `(`: call or init arguments; pack expansions allowed }
procedure CpParseArgs(n: Integer; const closer: AnsiString);
var last, e, t, saveGt: Integer;
begin
  last := -1;
  saveGt := CpNoGt;
  CpNoGt := 0;     { inside parentheses `>` is an operator again }
  while not CpIs(closer) do
  begin
    { a designator, `.multi = x` or `.multi {x}`: the list keeps the names
      in CtNOp (`.a.b` for `{.a = 1, .b = 2}`), its elements stay plain }
    if (closer = '}') and CpIs('.') and (CtNKind[n] = cnkInitList) and (CpPeekKind(1) = CXK_IDENT) and
       ((CpPeek(2) = '=') or (CpPeek(2) = '{')) and ((last < 0) or (CtNOp[n] <> '')) then
    begin
      CpNext;
      CtNOp[n] := CtNOp[n] + '.' + CpTok;
      CpNext;
      if CpAccept('=') then ;
    end;
    if CpIs('{') then e := CpParseBraced
    else e := CpParseAssignExpr;
    if CpAccept('...') then
    begin
      t := CtNode(cnkPackExpand, CtNTok[e]); CtNA[t] := e; e := t;
    end;
    CtAddKid(n, e, last);
    if not CpAccept(',') then Break;
  end;
  CpNoGt := saveGt;
  CpExpect(closer);
end;

function CpParseBraced: Integer;
var n: Integer; st: Int64;
begin
  n := CtNode(cnkInitList, CpP);
  CpExpect('{');
  st := 0;
  CpParseArgs(n, '}');
  Result := n;
end;

function CpParseCastLike(kind: Integer): Integer;
var n: Integer;
begin
  n := CtNode(cnkCast, CpP);
  CtNIVal[n] := kind;
  CpNext;
  CpExpect('<');
  Inc(CpNoGt);
  CtNType[n] := CpParseTypeId;
  Dec(CpNoGt);
  CpExpectGt;
  CpExpect('(');
  CtNA[n] := CpParseExpr;
  CpExpect(')');
  Result := n;
end;

function CpParsePrimary: Integer;
var s, body, suf: AnsiString; n, t, save, k, last, d, cooked, tmplOp: Integer; isFold, isFl: Boolean;
    chars: array of Integer;
begin
  s := CpTok;
  case CpKind of
    CXK_NUM: begin
      { a user-defined numeric literal ([lex.ext]/3,4): `10ms` is
        operator""ms (10ULL) when a literal operator taking unsigned long
        long (long double, for a floating literal) is visible, else the
        literal operator template's operator""ms<'1', '0'> () (libstdc++'s
        chrono_literals; it was read as the plain int 10, and llvm's
        ExponentialBackoff (MaxSeconds, 10ms, 500ms) had no viable
        constructor) }
      if CpNumUdl(s, body, suf, isFl) then begin
        k := CpLookup('operator""' + suf);
        cooked := -1; tmplOp := -1;
        d := k;
        while d >= 0 do begin
          if (CtDKind[d] = cdkFunc) and (CtDType[d] >= 0) and (CtListLen(CtTList[CtDType[d]]) = 1) and
             (((not isFl) and (CtUnqual(CtListAt(CtTList[CtDType[d]], 0)) = CtTBuiltin[ctbULLong])) or
              (isFl and (CtUnqual(CtListAt(CtTList[CtDType[d]], 0)) = CtTBuiltin[ctbLDouble]))) then cooked := d;
          if CtDKind[d] = cdkTemplate then tmplOp := d;
          d := CtDShadow[d];
        end;
        k := CtNode(cnkName, CpP);
        CtNQual[k] := -1;
        CtNStr[k] := 'operator""' + suf;
        n := CtNode(cnkCall, CpP);
        CtNA[n] := k;
        last := -1;
        if (cooked < 0) and (tmplOp >= 0) then begin
          SetLength(chars, Length(body));
          for t := 1 to Length(body) do begin
            if body[t] = '''' then save := CpCharLit('''\''''', CpP)
            else save := CpCharLit('''' + body[t] + '''', CpP);
            chars[t - 1] := CtArg(2, -1, save, -1, Ord(body[t]));
          end;
          CtNTArgs[k] := CtListFrom(chars, Length(body));
        end
        else if isFl then CtAddKid(n, CpIntLit(body + 'L', CpP), last)
        else CtAddKid(n, CpIntLit(body + 'ULL', CpP), last);
        Result := n;
        CpNext;
        Exit;
      end;
      Result := CpIntLit(s, CpP); CpNext; Exit;
    end;
    CXK_CHR: begin Result := CpCharLit(s, CpP); CpNext; Exit; end;
    CXK_STR:
      begin
        Result := CpStrLit;
        { a user-defined string literal: `"abc"_s` is operator""_s("abc", 3)
          (cmake's cm::static_string_view). The suffix touches the
          literal; a separate identifier would not parse anyway }
        if (CpKind = CXK_IDENT) and (CpP > 0) and (CxTokKind[CpP - 1] = CXK_STR) and
           (CxTokOff[CpP] = CxTokEnd[CpP - 1] + 1) and
           ((Copy(CpTok, 1, 1) = '_') or (CpTok = 's') or (CpTok = 'sv')) then   { std::string_literals, string_view_literals }
        begin
          k := CtNode(cnkName, CpP);
          CtNQual[k] := -1;
          CtNStr[k] := 'operator""' + CpTok;
          CtNTok[k] := CpP;
          n := CtNode(cnkCall, CpP);
          CtNA[n] := k;
          last := -1;
          CtAddKid(n, Result, last);
          if CtNIVal[Result] = 1 then t := Length(CtNStr[Result])
          else t := Length(CtNStr[Result]) div 4;
          CtAddKid(n, CpIntLit(AIntToStr(t) + 'UL', CpP), last);
          CpNext;
          Result := n;
        end;
        Exit;
      end;
  end;
  if CpKind = CXK_PUNCT then
  begin
    if s = '(' then
    begin
      { GNU statement expression }
      if CpPeek(1) = '{' then
      begin
        n := CtNode(cnkStmtExpr, CpP);
        CpNext;
        CtNB[n] := CpParseCompound(True);
        CpExpect(')');
        Result := n;
        Exit;
      end;
      { a fold expression: ( ... op e ) }
      if CpPeek(1) = '...' then
      begin
        n := CtNode(cnkFold, CpP);
        CpNext; CpNext;
        CtNOp[n] := CpTok; CpNext;
        CtNA[n] := CpParseExpr;   { cast-expression, close enough }
        CtNIVal[n] := 1;
        CpExpect(')');
        Result := n;
        Exit;
      end;
      CpNext;
      save := CpNoGt;
      CpNoGt := 0;
      t := CpParseAssignExpr;
      { `(e, ...)`: a comma fold; otherwise the comma operator continues }
      while CpIs(',') and (CpPeek(1) <> '...') do
      begin
        n := CtNode(cnkComma, CpP);
        CpNext;
        CtNA[n] := t;
        CtNB[n] := CpParseAssignExpr;
        t := n;
      end;
      { ( e op ... ) and ( e op ... op init ) }
      isFold := False;
      if (CpKind = CXK_PUNCT) and (CpPeek(1) = '...') and not CpIs(')') then
      begin
        n := CtNode(cnkFold, CpP);
        CtNOp[n] := CpTok;
        CpNext; CpNext;
        CtNA[n] := t;
        if not CpIs(')') then
        begin
          CpNext;   { the repeated operator }
          CtNB[n] := CpParseExpr;
        end;
        t := n;
        isFold := True;
      end;
      CpNoGt := save;
      CpExpect(')');
      if not isFold then
      begin
        { keep a parenthesized marker only where it matters (decltype((x))) }
        n := CtNode(cnkComma, CtNTok[t]);
        CtNKind[n] := cnkComma;
        CtNA[n] := -1; CtNB[n] := t;
        CtNIVal[n] := 1;   { 1 = parentheses, not a comma }
        Result := n;
      end
      else
        Result := t;
      Exit;
    end;
    if s = '[' then begin Result := CpParseLambda; Exit; end;
    if s = '{' then begin Result := CpParseBraced; Exit; end;
    if (s = '::') then
    begin
      if (CpPeek(1) = 'new') or (CpPeek(1) = 'delete') then begin CpNext; Result := CpParsePrimary(); Exit; end;
      if CpStartsType then
      begin
        t := CpParseTypeName;
        n := CtNode(cnkCast, CpP);
        CtNIVal[n] := 5; CtNType[n] := t;
        { the braced list is the cast's first kid: a stale `last` chained
          it after some other node, and ::T{a, b} was T{} }
        last := -1;
        if CpIs('{') then CtAddKid(n, CpParseBraced, last)
        else begin CpExpect('('); CtNOp[n] := '('; last := -1; CpParseArgs(n, ')'); end;
        Result := n;
        Exit;
      end;
      Result := CpParseIdExpr;
      Exit;
    end;
    CpError('expected an expression');
  end;
  { keywords }
  if (s = 'true') or (s = 'false') then
  begin
    n := CtNode(cnkBoolLit, CpP);
    if s = 'true' then CtNIVal[n] := 1;
    CtNType[n] := CtTBuiltin[ctbBool];
    CpNext;
    Result := n;
    Exit;
  end;
  if (s = 'nullptr') then begin Result := CtNode(cnkNullptr, CpP); CtNType[Result] := CtTBuiltin[ctbNullptr]; CpNext; Exit; end;
  if (s = '__null') and (CpLookup(s) < 0) then
  begin
    { GNU __null (<stddef.h>'s NULL in C++): an integral null pointer
      constant of type long, as g++ gives it on LP64 }
    Result := CtNode(cnkIntLit, CpP);
    CtNIVal[Result] := 0;
    CtNType[Result] := CtTBuiltin[ctbLong];
    CpNext;
    Exit;
  end;
  if s = 'this' then begin Result := CtNode(cnkThis, CpP); CpNext; Exit; end;
  if s = 'static_cast' then begin Result := CpParseCastLike(1); Exit; end;
  if s = 'const_cast' then begin Result := CpParseCastLike(2); Exit; end;
  if s = 'reinterpret_cast' then begin Result := CpParseCastLike(3); Exit; end;
  if s = 'dynamic_cast' then begin Result := CpParseCastLike(4); Exit; end;
  if (s = 'typeid') then
  begin
    n := CtNode(cnkTypeid, CpP);
    CpNext; CpExpect('(');
    if CpStartsType then CtNType2[n] := CpParseTypeId else CtNA[n] := CpParseExpr;
    CpExpect(')');
    Result := n;
    Exit;
  end;
  if s = 'noexcept' then
  begin
    n := CtNode(cnkNoexcept, CpP);
    CpNext; CpExpect('(');
    CtNA[n] := CpParseExpr;
    CpExpect(')');
    Result := n;
    Exit;
  end;
  if (Copy(s, 1, 2) = '__') and (CpPeek(1) = '(') and
     ((Copy(s, 1, 5) = '__is_') or (Copy(s, 1, 6) = '__has_') or (s = '__underlying_type') or
      (s = '__reference_binds_to_temporary') or (s = '__reference_constructs_from_temporary') or
      (s = '__reference_converts_from_temporary')) and
     (s <> '__has_include') and (s <> '__has_builtin') and
     { a function or variable of that name is called, not a trait
       (libstdc++'s __is_valid_cmpexch_failure_order(__m2) became a trait
       that folded to 0, failing std::atomic's compare_exchange assert);
       a class template of the name does not count (std::__is_pointer
       beside the builtin __is_pointer(T)) }
     ((CpLookup(s) < 0) or CpDeclIsType(CpLookup(s))) then
  begin
    { a type trait: its operands are types (or, rarely, expressions) }
    n := CtNode(cnkTypeTrait, CpP);
    CtNStr[n] := s;
    CpNext; CpNext;
    k := 0;
    last := -1;
    while not CpIs(')') do
    begin
      if CpStartsType then
      begin
        t := CtNode(cnkTypeExpr, CpP);
        CtNType2[t] := CpParseTypeId;
        if CpAccept('...') then CtNType2[t] := CtTyPack(CtNType2[t]);
      end
      else
        t := CpParseAssignExpr;
      CtAddKid(n, t, last);
      Inc(k);
      if not CpAccept(',') then Break;
    end;
    CpExpect(')');
    Result := n;
    Exit;
  end;
  { GCC's __atomic_* and __sync_* builtins too (libstdc++'s <atomic> and
    shared_ptr's lock policy): the C stage knows them }
  { ...unless the program declares the name: libstdc++'s
    __gnu_cxx::__atomic_add_single (ext/atomicity.h, an inline function)
    was called as a builtin and never emitted, "call to undeclared
    function: __atomic_add_single" (cmake cmGeneratedFileStream.cxx) }
  if ((Copy(s, 1, 10) = '__builtin_') or
      (((Copy(s, 1, 9) = '__atomic_') or (Copy(s, 1, 7) = '__sync_')) and (CpLookup(s) < 0))) and
     (CpPeek(1) = '(') then
  begin
    n := CtNode(cnkBuiltinCall, CpP);
    CtNStr[n] := s;
    CpNext; CpNext;
    last := -1;
    while not CpIs(')') do
    begin
      { a few builtins take a type: __builtin_offsetof(T, m), __builtin_va_arg(ap, T),
        __builtin_bit_cast(T, x), __builtin_types_compatible_p }
      if CpStartsType and ((s = '__builtin_offsetof') or (s = '__builtin_va_arg') or
         (s = '__builtin_bit_cast') or (s = '__builtin_types_compatible_p') or
         (s = '__builtin_convertvector')) then
      begin
        t := CtNode(cnkTypeExpr, CpP);
        CtNType2[t] := CpParseTypeId;
      end
      else if (s = '__builtin_offsetof') and (k = 1) then
      begin
        t := CtNode(cnkName, CpP);   { the member designator: keep as raw text }
        CtNStr[t] := '';
        while not (CpIs(')') and True) do
        begin
          CtNStr[t] := CtNStr[t] + CpTok;
          CpNext;
        end;
      end
      else
        t := CpParseAssignExpr;
      CtAddKid(n, t, last);
      if not CpAccept(',') then Break;
      k := 1;
    end;
    CpExpect(')');
    Result := n;
    Exit;
  end;
  { `decltype(f(0))::value`: a qualified name, not a type }
  if CpDecltypeQualAhead then
  begin
    Result := CpParseIdExpr;
    Exit;
  end;
  { a type in expression position: T(args), T{args} }
  if CpStartsType and not ((s = 'sizeof') or (s = 'alignof')) then
  begin
    save := CpP;
    n := CtNode(cnkCast, CpP);
    CtNIVal[n] := 5;
    { `T(x)` / `T{x}`: a simple type specifier, never a declarator --
      `bool(_Bn::value)` is a cast of a value, not a nested declarator }
    CtNType[n] := CpParseSimpleType;
    last := -1;
    if CpIs('{') then CtAddKid(n, CpParseBraced, last)
    { CtNOp '(' marks T(args): T ({}) is T made from a value-initialised
      argument, not T{} (fmt's parse_context<Char> ({})) }
    else if CpIs('(') then begin CpNext; CtNOp[n] := '('; CpParseArgs(n, ')'); end
    else
    begin
      { a bare type (template argument context handles this before us) }
      CtNKind[n] := cnkTypeExpr;
      CtNType2[n] := CtNType[n];
      CtNType[n] := -1;
    end;
    Result := n;
    Exit;
  end;
  if CpIsIdent or CpIs('operator') then
  begin
    Result := CpParseIdExpr;
    Exit;
  end;
  CpError('expected an expression');
  Result := -1;
end;

function CpParsePostfix: Integer;
var e, n, last: Integer;
begin
  e := CpParsePrimary;
  while True do
  begin
    if CpIs('(') then
    begin
      n := CtNode(cnkCall, CpP);
      CtNA[n] := e;
      CpNext;
      CpParseArgs(n, ')');
      e := n;
    end
    else if CpIs('[') and (CpPeek(1) <> '[') then
    begin
      n := CtNode(cnkIndex, CpP);
      CpNext;
      CtNA[n] := e;
      if CpIs('{') then CtNB[n] := CpParseBraced else CtNB[n] := CpParseExpr;
      CpExpect(']');
      e := n;
    end
    else if CpIs('.') or CpIs('->') then
    begin
      n := CtNode(cnkMember, CpP);
      if CpIs('->') then CtNIVal[n] := 1;
      CpNext;
      CtNA[n] := e;
      { `TLI.ReciprocalEstimate::Disabled` (llvm DAGCombiner): a qualifier
        not visible from here, a member enum of the object's class, whose
        enumerators are members of that class too: the name alone. Not
        before a call, `::` or `<`, where a base named this way would
        choose the function non-virtually }
      if CpIsIdent and (CpPeek(1) = '::') and (CpPeekKind(2) = CXK_IDENT) and
         (CpPeek(3) <> '::') and (CpPeek(3) <> '<') and (CpPeek(3) <> '(') and
         (CpLookup(CpTok) < 0) then
      begin
        CpNext;
        CpNext;
      end;
      CpMemberCtx := True;
      last := CpParseIdExpr;   { member names may be qualified (`p->Base::f`) or templates }
      CpMemberCtx := False;
      CtNStr[n] := CtNStr[last];
      CtNTArgs[n] := CtNTArgs[last];
      CtNQual[n] := CtNQual[last];
      CtNType2[n] := CtNType2[last];   { a dependent or specialization qualifier }
      CtNType[n] := CtNType[last];
      e := n;
    end
    else if CpIs('++') or CpIs('--') then
    begin
      n := CtNode(cnkUnary, CpP);
      CtNOp[n] := CpTok; CtNIVal[n] := 1; CtNA[n] := e;
      CpNext;
      e := n;
    end
    else
      Break;
  end;
  Result := e;
end;

function CpParseUnary: Integer;
var s: AnsiString; n, save, last, t, k: Integer; isParen, isPl, glob: Boolean;
begin
  { ::new / ::delete: the global allocation functions (sema notes the `::`) }
  glob := CpIs('::') and ((CpPeek(1) = 'new') or (CpPeek(1) = 'delete'));
  if glob then CpNext;
  s := CpTok;
  if (CpKind = CXK_PUNCT) and ((s = '-') or (s = '+') or (s = '!') or (s = '~') or (s = '*') or
     (s = '&') or (s = '++') or (s = '--')) then
  begin
    n := CtNode(cnkUnary, CpP);
    CtNOp[n] := s;
    CpNext;
    CtNA[n] := CpParseUnary();
    Result := n;
    Exit;
  end;
  if (CpKind = CXK_PUNCT) and (s = '&&') then
  begin
    { GNU label address &&label }
    n := CtNode(cnkUnary, CpP);
    CtNOp[n] := '&&';
    CpNext;
    CtNStr[n] := CpTok;
    CpNext;
    Result := n;
    Exit;
  end;
  if (s = 'sizeof') or (s = 'alignof') or (s = '__alignof__') or (s = '_Alignof') or (s = '__alignof') then
  begin
    if s = 'sizeof' then n := CtNode(cnkSizeof, CpP) else n := CtNode(cnkAlignof, CpP);
    CpNext;
    if CpIs('...') then
    begin
      CpNext;
      CtNKind[n] := cnkSizeofPack;
      CpExpect('(');
      CtNStr[n] := CpTok;
      CpNext;
      CpExpect(')');
      Result := n;
      Exit;
    end;
    if CpIs('(') then
    begin
      save := CpP;
      CpNext;
      if CpStartsType and not CpFunctionalCastAhead then
      begin
        CtNType2[n] := CpParseTypeId;
        { `sizeof (ELF_Dyn ().d_un.d_val)` (cmake cmELF.cxx): `ELF_Dyn ()`
          reads as a function type-id, and only what follows shows it
          is an expression ([dcl.ambig.res]: a type-id when it can be one,
          and it cannot here) }
        if CpIs(')') then
        begin
          CpNext;
          Result := n;
          Exit;
        end;
        CtNType2[n] := -1;
      end;
      CpRestore(save);
    end;
    CtNA[n] := CpParseUnary();
    Result := n;
    Exit;
  end;
  if (s = '__extension__') then begin CpNext; Result := CpParseUnary(); Exit; end;
  if (s = '__real__') or (s = '__imag__') then
  begin
    { gcc's complex parts: a unary operator (an lvalue of the part) }
    n := CtNode(cnkUnary, CpP);
    CtNOp[n] := s;
    CpNext;
    CtNA[n] := CpParseUnary();
    Result := n;
    Exit;
  end;
  if (s = 'new') then
  begin
    n := CtNode(cnkNew, CpP);
    { ::new: bit 8, the class's own allocation functions are not looked up }
    if glob then CtNIVal[n] := 8;
    CpNext;
    if CpIs('(') then
    begin
      { placement new: new (args) T, or new (T) }
      save := CpP;
      { `new (Alloc (8)) T (...)`: a parenthesis that starts with a type
        but is followed by a type is a placement whose argument is a class
        object (llvm MemoryBuffer.cpp, `new (NamedBufferAlloc (BufferName))
        MemoryBufferMem<MemoryBuffer> (...)`), not `new (type-id)` }
      CpSkipGroup;
      isPl := CpStartsType or CpIs('::');
      CpRestore(save);
      CpNext;
      if CpStartsType and not isPl then
      begin
        CtNType2[n] := CpParseTypeId;
        CpExpect(')');
      end
      else
      begin
        CpRestore(save);
        last := CtNode(cnkCall, CpP);
        CpNext;
        CpParseArgs(last, ')');
        CtNList[n] := last;
        CtNIVal[n] := CtNIVal[n] or 4;
      end;
    end;
    if CtNType2[n] < 0 then
    begin
      if CpIs('(') then
      begin
        CpNext;
        CtNType2[n] := CpParseTypeId;
        CpExpect(')');
      end
      else
      begin
        { a new-type-id: specifiers, ptr-operators, then [count][N]...: the
          first bound may be any expression (the element count), the rest
          are constants of the element type; parentheses that follow are
          the initializer, never a parameter list }
        CtNType2[n] := CpParseConvTypeId;
        if CpIs('[') then
        begin
          CpNext;
          CtNA[n] := CpParseExpr;
          CpExpect(']');
          while CpIs('[') do
          begin
            CpNext;
            t := CpParseConstExpr;
            CpExpect(']');
            if CtNKind[t] = cnkIntLit then CtNType2[n] := CtTyArray(CtNType2[n], CtNIVal[t])
            else CtNType2[n] := CtTyArray(CtNType2[n], -2 - t);
          end;
        end;
      end;
    end;
    if CpIs('(') then
    begin
      CtNIVal[n] := CtNIVal[n] or 1;
      CpNext;
      CpParseArgs(n, ')');
    end
    else if CpIs('{') then
    begin
      CtNIVal[n] := CtNIVal[n] or 2;
      last := -1;
      CtAddKid(n, CpParseBraced, last);
    end;
    Result := n;
    Exit;
  end;
  if s = 'delete' then
  begin
    n := CtNode(cnkDelete, CpP);
    { ::delete: the global deallocation functions, not the class's }
    if glob then CtNStr[n] := '::';
    CpNext;
    if CpIs('[') then begin CpNext; CpExpect(']'); CtNIVal[n] := 1; end;
    CtNA[n] := CpParseUnary();
    Result := n;
    Exit;
  end;
  if s = 'throw' then
  begin
    n := CtNode(cnkThrow, CpP);
    CpNext;
    if not (CpIs(')') or CpIs(';') or CpIs(',') or CpIs(':') or CpIs(']') or CpIs('}')) then
      CtNA[n] := CpParseAssignExpr;
    Result := n;
    Exit;
  end;
  if s = 'co_await' then CpError('coroutines are C++20');
  { a C-style cast: ( type ) cast-expression }
  if (s = '(') and (CpKind = CXK_PUNCT) then
  begin
    save := CpP;
    { what follows the matching ) cannot begin a cast operand: a
      parenthesized expression, never a cast, whatever it holds (gcc
      machmode.h NARROWEST_INT_MODE: (scalar_int_mode
      (scalar_int_mode::from_int (class_narrowest_mode[MODE_INT]))), which
      also reads as a function type taking an array `tab[1]`) }
    k := 0;
    repeat
      if CpIs('(') then Inc(k) else if CpIs(')') then Dec(k);
      CpNext;
    until (k = 0) or (CpKind = CXK_EOF);
    isParen := CpCannotStartOperand(CpTok) and not CpIs('{');
    CpRestore(save);
    CpNext;
    { `(std::size_t(-1) / n)`, `(E())`: a functional cast in parentheses }
    if not isParen and CpStartsType and not CpTypeArgIsExpr then
    begin
      n := CtNode(cnkCast, save);
      CtNType[n] := CpParseTypeId;
      if CpIs(')') and not CpCannotStartOperand(CpPeek(1)) then
      begin
        CpNext;
        if CpIs('{') then
        begin
          { a compound literal (GNU in C++): (T){...} }
          CtNIVal[n] := 5;
          last := -1;
          CtAddKid(n, CpParseBraced, last);
          Result := n;
          Exit;
        end;
        CtNIVal[n] := 0;
        CtNA[n] := CpParseUnary();
        Result := n;
        Exit;
      end;
    end;
    CpRestore(save);
  end;
  Result := CpParsePostfix;
end;

{ a token after `(T)` that cannot begin a cast operand: then `(T)` was a
  parenthesized expression (`(E())` constructs an E) }
function CpCannotStartOperand(const t: AnsiString): Boolean;
begin
  Result := (t = ')') or (t = ';') or (t = ',') or (t = ']') or (t = '}') or (t = ':') or
            (t = '?') or (t = '/') or (t = '%') or (t = '==') or (t = '!=') or (t = '<') or
            (t = '>') or (t = '<=') or (t = '>=') or (t = '||') or (t = '|') or (t = '^') or
            (t = '=') or (t = '.') or (t = '->') or (t = '+=') or (t = '-=') or (t = '*=') or
            (t = '/=') or (t = '>>') or (t = '<<') or (t = '...');
end;

function CpPrec(const op: AnsiString): Integer;
begin
  if (op = '.*') or (op = '->*') then Result := 14
  else if (op = '*') or (op = '/') or (op = '%') then Result := 13
  else if (op = '+') or (op = '-') then Result := 12
  else if (op = '<<') or (op = '>>') then Result := 11
  else if (op = '<') or (op = '>') or (op = '<=') or (op = '>=') then Result := 10
  else if (op = '==') or (op = '!=') then Result := 9
  else if op = '&' then Result := 8
  else if op = '^' then Result := 7
  else if op = '|' then Result := 6
  else if op = '&&' then Result := 5
  else if op = '||' then Result := 4
  else Result := -1;
end;

function CpParseBinary(minPrec: Integer): Integer;
var lhs, rhs, p, tok: Integer; op: AnsiString;
begin
  lhs := CpParseUnary;
  while True do
  begin
    if CpKind <> CXK_PUNCT then Break;
    op := CpTok;
    { [temp.names]/3: only a `>` (or `>>`, as two) closes the list;
      `>=` is the operator (gcc's poly_int_fullness<sizeof... (Cs) >= N>) }
    if (CpNoGt > 0) and ((op = '>') or (op = '>>') or (op = '>>=')) then Break;
    p := CpPrec(op);
    if (p < 0) or (p < minPrec) then Break;
    { `e op ...` is a fold, the caller's business }
    if CpPeek(1) = '...' then Break;
    tok := CpP;
    CpNext;
    rhs := CpParseBinary(p + 1);
    lhs := CpBin(op, lhs, rhs, tok);
  end;
  Result := lhs;
end;

function CpIsAssignOp(const s: AnsiString): Boolean;
begin
  Result := (s = '=') or (s = '+=') or (s = '-=') or (s = '*=') or (s = '/=') or (s = '%=') or
            (s = '<<=') or (s = '>>=') or (s = '&=') or (s = '|=') or (s = '^=');
end;

function CpParseAssignExpr: Integer;
var c, n: Integer; op: AnsiString;
begin
  if CpIs('throw') then begin Result := CpParseUnary; Exit; end;
  c := CpParseBinary(4);
  if CpIs('?') then
  begin
    n := CtNode(cnkCond, CpP);
    CpNext;
    CtNA[n] := c;
    if CpIs(':') then CtNB[n] := -1   { GNU a ?: b }
    else CtNB[n] := CpParseExpr;
    CpExpect(':');
    CtNC[n] := CpParseAssignExpr();
    Result := n;
    Exit;
  end;
  op := CpTok;
  if (CpKind = CXK_PUNCT) and CpIsAssignOp(op) and not ((CpNoGt > 0) and (op = '>>=')) then
  begin
    n := CtNode(cnkAssign, CpP);
    CtNOp[n] := op;
    CpNext;
    CtNA[n] := c;
    if CpIs('{') then CtNB[n] := CpParseBraced else CtNB[n] := CpParseAssignExpr();
    Result := n;
    Exit;
  end;
  Result := c;
end;

function CpParseExpr: Integer;
var e, n: Integer;
begin
  e := CpParseAssignExpr;
  while CpIs(',') and (CpNoGt = 0) do
  begin
    n := CtNode(cnkComma, CpP);
    CpNext;
    CtNA[n] := e;
    CtNB[n] := CpParseAssignExpr;
    e := n;
  end;
  Result := e;
end;

{ a conditional-expression: no assignment, no comma (enumerator values,
  bit-field widths, case labels, default template arguments) }
function CpParseConstExpr: Integer;
var c, n: Integer;
begin
  c := CpParseBinary(4);
  if CpIs('?') then
  begin
    n := CtNode(cnkCond, CpP);
    CpNext;
    CtNA[n] := c;
    CtNB[n] := CpParseExpr;
    CpExpect(':');
    CtNC[n] := CpParseAssignExpr;
    c := n;
  end;
  Result := c;
end;

{ ---------------------------------------------------------------- lambdas }

{ a generic lambda's parameter type with each `auto` replaced by an invented
  type parameter of the template scope ts (auto -> T, auto& -> T&,
  auto&& -> T&& (a forwarding reference), const auto& -> const T&) }
function CpInventAuto(t, ts: Integer; var count: Integer): Integer;
var d: Integer;
begin
  Result := t;
  if t < 0 then Exit;
  case CtTKind[t] of
    ctkAuto:
      begin
        { named as g++ prints them; no identifier can spell it }
        d := CtDecl(cdkTTypeParm, ts, 'auto:' + CtIntS(count + 1), CpP);
        CtDDepth[d] := CpTDepth;
        CtDIndex[d] := count;
        Inc(count);
        Result := CtTyTParam(d);
        if CtTCv[t] <> 0 then Result := CtTyCv(Result, CtTCv[t]);
      end;
    ctkLRef: Result := CtTyLRef(CpInventAuto(CtTSub[t], ts, count));
    ctkRRef: Result := CtTyRRef(CpInventAuto(CtTSub[t], ts, count));
    ctkPtr: Result := CtTyCv(CtTyPtr(CpInventAuto(CtTSub[t], ts, count)), CtTCv[t]);
    { `auto &&... args`: the invented parameter is a pack. It was not
      invented at all, so `[] (auto &&F, auto &&... Args)` took one
      argument after F (std::apply of llvm::thread's GenericThreadProxy,
      "no viable function for a call to __invoke"), and sizeof... (A) or a
      fold over `auto... A` was an unsupported expression }
    ctkPack:
      begin
        d := count;
        Result := CtTyPack(CpInventAuto(CtTSub[t], ts, count));
        if count > d then begin
          d := CtSFirst[ts];
          while (d >= 0) and not ((CtDKind[d] = cdkTTypeParm) and (CtDIndex[d] = count - 1)) do d := CtDNextInScope[d];
          if d >= 0 then CtDFlags[d] := CtDFlags[d] or cdfPack;
        end;
      end;
  end;
end;

function CpParseLambda: Integer;
var dummyCv: Integer;
    n, cap, last, cls, ps, saveScope, d: Integer; variadic: Boolean; params, cv, refq, flags, trailing: Integer;
    ts, nInvented, i, p, tmpl: Integer; items: array of Integer;
begin
  n := CtNode(cnkLambda, CpP);
  CpExpect('[');
  last := -1;
  while not CpIs(']') do
  begin
    if CpIs('=') and ((CpPeek(1) = ',') or (CpPeek(1) = ']')) then begin CpNext; CtNIVal[n] := 1; end
    else if CpIs('&') and ((CpPeek(1) = ',') or (CpPeek(1) = ']')) then begin CpNext; CtNIVal[n] := 2; end
    else
    begin
      cap := CtNode(cnkCapture, CpP);
      if CpAccept('&') then CtNIVal[cap] := 1;
      if CpIs('*') then begin CpNext; CtNStr[cap] := '*this'; CpExpect('this'); end
      else if CpIs('this') then begin CpNext; CtNStr[cap] := 'this'; end
      else
      begin
        CtNStr[cap] := CpTok;
        CpNext;
        CpAccept('...');
        if CpIs('=') then begin CpNext; CtNA[cap] := CpParseAssignExpr; end
        else if CpIs('(') or CpIs('{') then
        begin
          if CpIs('{') then CtNA[cap] := CpParseBraced
          else begin CpNext; CtNA[cap] := CpParseExpr; CpExpect(')'); end;
        end;
      end;
      CtAddKid(n, cap, last);
    end;
    if not CpAccept(',') then Break;
  end;
  CpExpect(']');
  { the closure class; sema fills in its members }
  cls := CtDeclScoped(cdkClass, CpScope, '', CtNTok[n], cskClass);
  CtDFlags[cls] := CtDFlags[cls] or cdfClosure;
  CtNDecl[n] := cls;
  params := CtList(0);
  ps := CtScope(cskFunc, CpScope, -1);
  flags := 0; cv := CtCvConst; refq := 0; trailing := -1;
  if CpIs('<') then CpError('template lambdas are C++20');
  if CpIs('(') then
  begin
    CpNext;
    params := CpParseParams(variadic);
    ps := CpLastParams;
    if variadic then flags := ctfVariadic;
    { specifiers: mutable, constexpr; then the function tail }
    while CpIs('mutable') or CpIs('constexpr') do
    begin
      if CpIs('mutable') then cv := 0;
      CpNext;
    end;
    CpParseFuncTail(dummyCv, refq, flags, trailing);
    refq := 0;
  end;
  { a generic lambda: operator() is a member function template with one
    invented type parameter per `auto` in its parameters }
  nInvented := 0;
  ts := CtScope(cskTemplate, CtDInner[cls], -1);
  SetLength(items, CtListLen(params));
  for i := 0 to CtListLen(params) - 1 do
    items[i] := CpInventAuto(CtListAt(params, i), ts, nInvented);
  if nInvented > 0 then
  begin
    params := CtListFrom(items, Length(items));
    p := CtSFirst[ps];
    while p >= 0 do
    begin
      if (CtDKind[p] = cdkParam) and (CtDIndex[p] < Length(items)) then CtDType[p] := items[CtDIndex[p]];
      p := CtDNextInScope[p];
    end;
    d := CtDecl(cdkFunc, ts, 'operator()', CtNTok[n]);
    tmpl := CtDecl(cdkTemplate, CtDInner[cls], 'operator()', CtNTok[n]);
    CtDPattern[tmpl] := d;
    p := CtSFirst[ts];
    SetLength(items, nInvented);
    i := 0;
    while p >= 0 do
    begin
      if CtDKind[p] = cdkTTypeParm then begin items[i] := p; Inc(i); end;
      p := CtDNextInScope[p];
    end;
    CtDTParams[tmpl] := CtListFrom(items, i);
    CtDTParams[d] := CtDTParams[tmpl];
    CtDInner[tmpl] := ts;
    CtSOwner[ts] := tmpl;
  end
  else
    d := CtDecl(cdkFunc, CtDInner[cls], 'operator()', CtNTok[n]);
  CtDFlags[d] := CtDFlags[d] or cdfOperator or cdfInline;
  if trailing < 0 then trailing := CtTyAuto(False);
  CtDType[d] := CtTyFunc(trailing, params, flags, cv, 0);
  CtDInner[d] := ps;
  saveScope := CpScope;
  CpScope := ps;
  { a generic lambda's body is a template's: one level deeper, or a value
    argument over its `auto` parameters (T2<decltype (idx)::value>, a
    constexpr local of one) is taken for a concrete one at namespace scope }
  if nInvented > 0 then Inc(CpTDepth);
  CtNB[n] := CpParseCompound(False);
  if nInvented > 0 then Dec(CpTDepth);
  CpScope := saveScope;
  CtDBody[d] := CtNB[n];
  CtDFlags[d] := CtDFlags[d] or cdfDefined;
  Result := n;
end;

{ ---------------------------------------------------------------- statements }

function CpParseCompound(newScope: Boolean): Integer;
var n, last, saveScope: Integer;
begin
  n := CtNode(cnkCompound, CpP);
  CpExpect('{');
  saveScope := CpScope;
  if newScope then CpScope := CtScope(cskBlock, CpScope, -1);
  CtNScope[n] := CpScope;
  last := -1;
  while not CpIs('}') do
  begin
    if CpKind = CXK_EOF then CpError('unterminated block');
    CtAddKid(n, CpParseStatement, last);
  end;
  CpNext;
  CpScope := saveScope;
  Result := n;
end;

{ a condition: an expression, or a declaration with an initializer (if (T x = e)) }
function CpParseCondition: Integer;
var k: Integer; isCast, st: Boolean;
begin
  { a condition that declares needs `T x = e` or `T x {e}`: a type followed
    by `(` is a functional cast (llvm YAMLParser.cpp,
    `switch (uint8_t (Input[0]))` declared an array Input of 0 bytes) }
  { (a token scan, not CpParseDeclSpecs, and CpStartsType called once:
    neither is free of side effects on template lookup, and a second call
    broke libstdc++'s chrono and ptr_traits in cpp17 rows) }
  isCast := False;
  { attributes before the declaration (`if ([[maybe_unused]] auto *CI =
    dyn_cast<...> (&Inst))`, llvm EarlyCSE.cpp): no expression starts
    with `[[` }
  if (CpPeek(0) = '[') and (CpPeek(1) = '[') then CpSkipAttributes;
  st := CpStartsType;
  if st then
  begin
    k := 0;
    if CpPeek(0) = '::' then k := 1;
    while (CpPeekKind(k) = CXK_IDENT) and (CpPeek(k + 1) = '::') do k := k + 2;
    isCast := (CpPeekKind(k) = CXK_IDENT) and (CpPeek(k + 1) = '(');
  end;
  if st and not isCast and CpStmtIsDecl then Result := CpParseSimpleDecl(False)
  else Result := CpParseExpr;
end;

{ a statement starting with a type: a declaration, unless what follows the
  type can only be an expression -- `T(x).f();`, `T{}.g();`, `T::m(x);`.
  [stmt.ambig]: anything that CAN be a declaration is one (`T(x);` declares x). }
function CpStmtIsDecl0: Boolean;
var save, k: Integer; sp: TCpSpec; s: AnsiString;
begin
  Result := True;
  s := CpTok;
  if (s = 'static') or (s = 'extern') or (s = 'const') or (s = 'volatile') or (s = 'typedef') or
     (s = 'constexpr') or (s = 'inline') or (s = 'thread_local') or (s = 'auto') or (s = 'register') then Exit;
  save := CpP;
  if CpDecltypeQualAhead then
  begin
    { decltype(e)::name: a declaration when the name is followed by a
      declarator (an identifier, *, &), else an expression }
    CpNext;
    k := 0;
    repeat
      if CpIs('(') then Inc(k) else if CpIs(')') then Dec(k);
      CpNext;
    until (k = 0) or (CpKind = CXK_EOF);
    CpNext;
    while (CpPeek(1) = '::') and CpIsIdent do begin CpNext; CpNext; end;
    CpNext;
    Result := CpIsIdent or CpIs('*') or CpIs('&') or CpIs('&&');
    CpRestore(save);
    Exit;
  end;
  CpParseDeclSpecs(sp);
  if CpIs('{') or CpIs('.') or CpIs('->') or CpIs('::') then Result := False
  else if CpIs('(') then
  begin
    s := CpPeek(1);
    if (s = '*') or (s = '&') or (s = '&&') then
    begin
      { T (*p) / T (&r)[3] / T (*fp) (int) declare; T (&x).walk () and
        T (&x)->f () are a functional cast and a call (gcc ipa-prop.cc:
        analysis_dom_walker (&fbi).walk (...)) }
      k := 0;
      repeat
        if CpIs('(') then Inc(k) else if CpIs(')') then Dec(k);
        CpNext;
      until (k = 0) or (CpKind = CXK_EOF);
      Result := CpIs(';') or CpIs('=') or CpIs(',') or CpIs('(') or CpIs('[') or CpIs('{') or CpIs(')');
    end
    else if CpPeekKind(1) = CXK_IDENT then
    begin
      CpNext;
      { T (C::*pm) / T (C::*pmf) (int): a pointer to member }
      k := 0;
      while (CpPeekKind(k) = CXK_IDENT) and (CpPeek(k + 1) = '::') do k := k + 2;
      if (k > 0) and (CpPeek(k) = '*') then Result := True
      { T (n::sv ("x", 1)): a type whose parentheses hold a literal is a
        functional cast, never a parameter list, so the statement is an
        expression (fmt format-test's EXPECT_THROW_MSG (utf8_to_utf16
        (fmt::string_view ("л", 1)), ...): "expected a declarator") }
      else if (CpPeekKind(k) = CXK_IDENT) and (CpPeek(k + 1) = '(') and
              (CpPeekKind(k + 2) in [CXK_NUM, CXK_STR, CXK_CHR]) then Result := False
      else if CpStartsType then Result := True   { T(U) ... a function declaration }
      else
      begin
        CpNext;
        Result := CpIs(')') or CpIs('[') or CpIs('(');
        { `T(f(a.b()))`: a declaration of f only if its parentheses hold
          parameters (a type, `)`, or `...`) }
        if Result and CpIs('(') then
        begin
          CpNext;
          Result := CpIs(')') or CpIs('...') or CpStartsType;
        end
        else if Result and CpIs(')') then
        begin
          { T(x) followed by . or -> or an operator is an expression }
          CpNext;
          Result := CpIs(';') or CpIs('=') or CpIs(',') or CpIs('(') or CpIs('[') or CpIs('{');
        end;
      end;
    end
    else
      Result := False;
    { a declarator's parentheses are never followed by `.` or `->`:
      `K (BC ()).Sep (&r)` is a functional cast and a call, though
      `K (BC ())` alone declares a function BC (leveldb's dbformat_test,
      InternalKeyComparator (BytewiseComparator ()).FindShortestSeparator) }
    { ...and they hold no comma of their own, only a parameter list's,
      nested deeper: `WithColor (errs (), Warn ? a : b) << s;` is a
      functional cast (llvm MarkupFilter.cpp), not a function errs }
    if Result then
    begin
      CpRestore(save);
      CpParseDeclSpecs(sp);
      k := 0;
      repeat
        if CpIs('(') then Inc(k) else if CpIs(')') then Dec(k)
        else if (k = 1) and CpIs(',') then Result := False;
        CpNext;
      until (k = 0) or (CpKind = CXK_EOF);
      if CpIs('.') or CpIs('->') then Result := False;
    end;
  end;
  CpRestore(save);
end;

{ a look ahead only: an alignas the statement began with stays for the
  declaration (`alignas (16) char b[3];` in a block lost it to the
  tentative specifiers) }
function CpStmtIsDecl: Boolean;
var sa: Integer;
begin
  sa := CpLastAlign;
  Result := CpStmtIsDecl0;
  CpLastAlign := sa;
end;

function CpParseStatement: Integer;
var csp: TCpSpec; cnm: TCpName; csave, cty: Integer;
    n, saveScope, last, init: Integer; s: AnsiString; d: Integer;
    asmGoto, asmPend: Boolean; asmText: AnsiString; asmSec: Integer;
begin
  CpSkipAttributes;
  s := CpTok;
  if CpIs('{') then begin Result := CpParseCompound(True); Exit; end;
  if CpIs(';') then begin Result := CtNode(cnkExprStmt, CpP); CpNext; Exit; end;
  { `::size_t idx = get_idx (coord);` (gcc's text-art/types.h): a
    statement that starts with a ::-qualified type declares }
  if CpIs('::') and CpStartsType and CpStmtIsDecl then
  begin
    Result := CpParseSimpleDecl(True);
    Exit;
  end;
  if CpKind = CXK_IDENT then
  begin
    if (CpPeek(1) = ':') and (s <> 'default') and not CpStartsType then
    begin
      n := CtNode(cnkLabeled, CpP);
      d := CtLookupHere(CpScope, s);
      CtNStr[n] := s;
      CpNext; CpNext;
      CpSkipAttributes;
      if CpIs('}') then CtNB[n] := CtNode(cnkExprStmt, CpP)
      else CtNB[n] := CpParseStatement();
      Result := n;
      Exit;
    end;
    if s = 'if' then
    begin
      n := CtNode(cnkIf, CpP);
      CpNext;
      if CpAccept('constexpr') then CtNIVal[n] := 1;
      CpExpect('(');
      saveScope := CpScope;
      CpScope := CtScope(cskBlock, CpScope, -1);
      CtNScope[n] := CpScope;
      { C++17 init-statement: if (init; cond) }
      init := CpP;
      CtNA[n] := CpParseCondition;
      if CpIs(';') then
      begin
        CpNext;
        last := -1;
        if CtNKind[CtNA[n]] = cnkDeclStmt then CtAddKid(n, CtNA[n], last)
        else
        begin
          d := CtNode(cnkExprStmt, init); CtNA[d] := CtNA[n]; CtAddKid(n, d, last);
        end;
        CtNA[n] := CpParseCondition;
      end;
      CpExpect(')');
      CtNB[n] := CpParseStatement();
      if CpAccept('else') then CtNC[n] := CpParseStatement();
      CpScope := saveScope;
      Result := n;
      Exit;
    end;
    if s = 'switch' then
    begin
      n := CtNode(cnkSwitch, CpP);
      CpNext;
      CpExpect('(');
      saveScope := CpScope;
      CpScope := CtScope(cskBlock, CpScope, -1);
      CtNScope[n] := CpScope;
      init := CpP;
      CtNA[n] := CpParseCondition;
      if CpIs(';') then
      begin
        CpNext;
        last := -1;
        if CtNKind[CtNA[n]] = cnkDeclStmt then CtAddKid(n, CtNA[n], last)
        else begin d := CtNode(cnkExprStmt, init); CtNA[d] := CtNA[n]; CtAddKid(n, d, last); end;
        CtNA[n] := CpParseCondition;
      end;
      CpExpect(')');
      CtNB[n] := CpParseStatement();
      CpScope := saveScope;
      Result := n;
      Exit;
    end;
    if s = 'case' then
    begin
      n := CtNode(cnkCase, CpP);
      CpNext;
      CtNA[n] := CpParseConstExpr;
      if CpIs('...') then
      begin
        CpNext;   { GNU case range }
        CtNC[n] := CpParseConstExpr;
      end;
      CpExpect(':');
      if CpIs('}') then CtNB[n] := CtNode(cnkExprStmt, CpP) else CtNB[n] := CpParseStatement();
      Result := n;
      Exit;
    end;
    if s = 'default' then
    begin
      n := CtNode(cnkDefault, CpP);
      CpNext;
      CpExpect(':');
      if CpIs('}') then CtNB[n] := CtNode(cnkExprStmt, CpP) else CtNB[n] := CpParseStatement();
      Result := n;
      Exit;
    end;
    if s = 'while' then
    begin
      n := CtNode(cnkWhile, CpP);
      CpNext;
      CpExpect('(');
      saveScope := CpScope;
      CpScope := CtScope(cskBlock, CpScope, -1);
      CtNScope[n] := CpScope;
      CtNA[n] := CpParseCondition;
      CpExpect(')');
      CtNB[n] := CpParseStatement();
      CpScope := saveScope;
      Result := n;
      Exit;
    end;
    if s = 'do' then
    begin
      n := CtNode(cnkDo, CpP);
      CpNext;
      CtNB[n] := CpParseStatement();
      CpExpect('while');
      CpExpect('(');
      CtNA[n] := CpParseExpr;
      CpExpect(')');
      CpExpect(';');
      Result := n;
      Exit;
    end;
    if s = 'for' then
    begin
      n := CtNode(cnkFor, CpP);
      CpNext;
      CpExpect('(');
      saveScope := CpScope;
      CpScope := CtScope(cskBlock, CpScope, -1);
      CtNScope[n] := CpScope;
      last := -1;
      { an attribute on the declaration (`for ([[maybe_unused]] auto [K, V]
        : SectionTable)`, llvm XCOFFLinkGraphBuilder) }
      if CpIs('[') and (CpPeek(1) = '[') then CpSkipAttributes;
      if CpIs(';') then CpNext
      else if CpStartsType then
      begin
        init := CpParseSimpleDecl(False);
        if CpIs(':') then
        begin
          { range-for: the declaration has one variable, no initializer }
          CpNext;
          CtNKind[n] := cnkRangeFor;
          CtNDecl[n] := CtNDecl[CtNKid[init]];
          CtNList[n] := init;
          if CpIs('{') then CtNA[n] := CpParseBraced else CtNA[n] := CpParseExpr;
          CpExpect(')');
          CtNB[n] := CpParseStatement();
          CpScope := saveScope;
          Result := n;
          Exit;
        end;
        CtAddKid(n, init, last);
        CpExpect(';');
      end
      else
      begin
        d := CtNode(cnkExprStmt, CpP);
        CtNA[d] := CpParseExpr;
        CtAddKid(n, d, last);
        CpExpect(';');
      end;
      if not CpIs(';') then CtNA[n] := CpParseCondition;
      CpExpect(';');
      if not CpIs(')') then CtNC[n] := CpParseExpr;
      CpExpect(')');
      CtNB[n] := CpParseStatement();
      CpScope := saveScope;
      Result := n;
      Exit;
    end;
    if (s = 'break') or (s = 'continue') then
    begin
      if s = 'break' then n := CtNode(cnkBreak, CpP) else n := CtNode(cnkContinue, CpP);
      CpNext;
      CpExpect(';');
      Result := n;
      Exit;
    end;
    if s = 'return' then
    begin
      n := CtNode(cnkReturn, CpP);
      CpNext;
      if not CpIs(';') then
      begin
        if CpIs('{') then CtNA[n] := CpParseBraced else CtNA[n] := CpParseExpr;
      end;
      CpExpect(';');
      Result := n;
      Exit;
    end;
    if s = 'goto' then
    begin
      n := CtNode(cnkGoto, CpP);
      CpNext;
      if CpIs('*') then begin CpNext; CtNA[n] := CpParseExpr; end   { GNU computed goto }
      else begin CtNStr[n] := CpTok; CpNext; end;
      CpExpect(';');
      Result := n;
      Exit;
    end;
    if s = 'try' then
    begin
      n := CtNode(cnkTry, CpP);
      CpNext;
      CtNB[n] := CpParseCompound(True);
      last := -1;
      while CpIs('catch') do
      begin
        d := CtNode(cnkHandler, CpP);
        CpNext;
        CpExpect('(');
        saveScope := CpScope;
        CpScope := CtScope(cskBlock, CpScope, -1);
        if CpIs('...') then CpNext
        else
        begin
          { `catch (const std::bad_alloc&)`: the name is optional }
          csave := CpP;
          CpParseDeclSpecs(csp);
          CpDeclarator(CtTyCv(csp.Ty, csp.Cv), cnm, cty, True);
          if cnm.Ident = '' then
            CtNType[d] := cty
          else
          begin
            CpRestore(csave);
            init := CpParseSimpleDecl(False);
            CtNDecl[d] := CtNDecl[CtNKid[init]];
            if CtNDecl[d] >= 0 then CtNType[d] := CtDType[CtNDecl[d]];
          end;
        end;
        CpExpect(')');
        CtNB[d] := CpParseCompound(False);
        CpScope := saveScope;
        CtAddKid(n, d, last);
      end;
      Result := n;
      Exit;
    end;
    if (s = 'asm') or (s = '__asm__') or (s = '__asm') then
    begin
      n := CtNode(cnkAsm, CpP);
      CpNext;
      asmGoto := False;
      CtNC[n] := 0;
      while CpIs('volatile') or CpIs('__volatile__') or CpIs('goto') or CpIs('inline') do
      begin
        if CpIs('goto') then asmGoto := True else if not CpIs('inline') then CtNC[n] := 1;
        CpNext;
      end;
      init := CpP;
      if not asmGoto and CpIs('(') and (CpPeekKind(1) = CXK_STR) then
      begin
        { `asm [volatile] ("tmpl" : outputs : inputs : clobbers)`: the
          operands are expressions of this function and are emitted as C
          (CtNIVal 1); kids are the operands, CtNIVal 1 output, 2 input, 3
          the clobber list (its text in CtNStr), the constraint (with an
          optional `[name]`) in CtNStr and the expression in CtNA. gcc's
          driver-i386.cc reads cpuid this way. }
        CtNIVal[n] := 1;
        CpNext;
        asmText := '';
        while CpKind = CXK_STR do
        begin
          if asmText <> '' then asmText := asmText + ' ';
          asmText := asmText + CpTok;
          CpNext;
        end;
        CtNStr[n] := asmText;
        asmSec := 0;
        last := -1;
        { C++ lexes `::` as one token: `"sfence" ::: "memory"` is an empty
          section and then a third colon (crtl's <xmmintrin.h>, pulled for
          nlohmann json's SIMD path: "expected `)` (at `::`)") }
        asmPend := False;
        while CpIs(':') or CpIs('::') or asmPend do
        begin
          if asmPend then asmPend := False
          else begin
            asmPend := CpIs('::');
            CpNext;
          end;
          Inc(asmSec);
          if asmSec >= 4 then CpError('asm goto labels are not supported');
          asmText := '';
          while not asmPend and not CpIs(':') and not CpIs('::') and not CpIs(')') do
          begin
            if asmSec = 3 then
            begin
              if asmText <> '' then asmText := asmText + ', ';
              asmText := asmText + CpTok;
              CpNext;
            end
            else
            begin
              d := CtNode(cnkExprStmt, CpP);
              CtNIVal[d] := asmSec;
              CtNStr[d] := '';
              if CpIs('[') then
              begin
                CpNext;
                CtNStr[d] := '[' + CpTok + '] ';
                CpNext;
                CpExpect(']');
              end;
              CtNStr[d] := CtNStr[d] + CpTok;
              CpNext;
              CpExpect('(');
              CtNA[d] := CpParseExpr;
              CpExpect(')');
              CtAddKid(n, d, last);
            end;
            if CpIs(',') then CpNext;
          end;
          if (asmSec = 3) and (asmText <> '') then
          begin
            d := CtNode(cnkExprStmt, CpP);
            CtNIVal[d] := 3;
            CtNStr[d] := asmText;
            CtNA[d] := -1;
            CtAddKid(n, d, last);
          end;
        end;
        CpExpect(')');
      end
      else
      begin
        CtNIVal[n] := 0;
        CpSkipGroup;
        CtNStr[n] := Copy(CxSrc, CxTokOff[init], CxTokEnd[CpP - 1] - CxTokOff[init] + 1);
      end;
      CpExpect(';');
      Result := n;
      Exit;
    end;
    if (s = 'static_assert') or (s = '_Static_assert') or (s = 'using') or (s = 'typedef') or
       (s = 'namespace') or ((s = 'enum') or (s = 'struct') or (s = 'class') or (s = 'union')) or
       (CpStartsType and CpStmtIsDecl) then
    begin
      Result := CpParseSimpleDecl(True);
      Exit;
    end;
  end;
  n := CtNode(cnkExprStmt, CpP);
  CtNA[n] := CpParseExpr;
  CpExpect(';');
  Result := n;
end;
