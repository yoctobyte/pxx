{ A store to an inherited class attribute through a SUBCLASS: `V.b = 1` where b
  is U's. In Python V gets an attribute of its own and U keeps its value. Here a
  class attribute is one slot of the class that declares it, so the store went to
  U's, silently.

  A pass over the tokens of the whole program, before anything is parsed: V is
  given the declaration, `b = <the value U starts with>`. While V has made no
  store of its own, a store to U.b has to show through V, so each one (by name)
  is followed by `V.b = V.b if V._pxx_own_b else U.b`.

  `cls.b = ..` in a method of U is a store to U or to any class below it, so each
  of those in U's module gets its own, and `cls._pxx_own_b = True` behind the
  store says whose it was.

  `type(self).b = ..` and `self.__class__.b = ..` are the same store.

  Not covered: a store through another variable that holds a class, and a class
  in another module than the store. }

const
  MAX_PYOWN = 512;
var
  { the class statements of the program: `class` token, body, bases }
  PyOwnTok, PyOwnLo, PyOwnHi, PyOwnMod: array[0..MAX_PYOWN - 1] of Integer;
  PyOwnN: Integer = 0;

procedure PyOwnScan;
var idx, lo, hi, i, j, br: Integer;
begin
  PyOwnN := 0;
  idx := 0;
  while PyPyRangeAt(idx, lo, hi) do
  begin
    for i := lo to hi - 4 do
      if (Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) and
         PyNcLineStart(i, lo) and (PyOwnN < MAX_PYOWN) then
      begin
        br := 0;
        j := i + 2;
        while (j < hi) and not ((br = 0) and (Tokens[j].Kind = tkColon)) do
        begin
          if Tokens[j].Kind in [tkLParen, tkLBrack] then Inc(br)
          else if Tokens[j].Kind in [tkRParen, tkRBrack] then Dec(br);
          Inc(j);
        end;
        PyOwnTok[PyOwnN] := i;
        PyOwnLo[PyOwnN] := j + 1;
        PyOwnHi[PyOwnN] := PyNcEnd(i);
        PyOwnMod[PyOwnN] := lo;
        if PyOwnHi[PyOwnN] < 0 then
        begin
          { `class V(U): pass` }
          while (j < hi) and not (Tokens[j].Kind in [tkNewline, tkEOF]) do Inc(j);
          PyOwnHi[PyOwnN] := j;
        end;
        Inc(PyOwnN);
      end;
    Inc(idx);
  end;
end;

function PyOwnSame(a, b: Integer): Boolean;
var k, p, q: Integer;
begin
  Result := False;
  if Tokens[a].SLen <> Tokens[b].SLen then Exit;
  p := Tokens[a].SOffset;
  q := Tokens[b].SOffset;
  if p <> q then
    for k := 0 to Tokens[a].SLen - 1 do
      if TokChars[p + k] <> TokChars[q + k] then Exit;
  Result := True;
end;

{ The class the name at token k means, seen from the module starting at m: that
  module's, else the only one of the name. -1 when unknown. }
function PyOwnClassAt(k, m: Integer): Integer;
var c, any, n: Integer;
begin
  Result := -1;
  any := -1;
  n := 0;
  for c := 0 to PyOwnN - 1 do
    if PyOwnSame(PyOwnTok[c] + 1, k) then
    begin
      if PyOwnMod[c] = m then
      begin
        if Result >= 0 then begin Result := -1; Exit; end;   { defined twice }
        Result := c;
      end;
      any := c;
      Inc(n);
    end;
  if (Result < 0) and (n = 1) then Result := any;
end;

{ Where class c binds the name at token k in its body: the name's token, or -1.
  isAttr: by `k = value`, not a def or a class. }
function PyOwnBinds(c, k: Integer; out isAttr: Boolean): Integer;
var i, d: Integer;
begin
  Result := -1;
  isAttr := False;
  d := 0;
  if (Tokens[PyOwnLo[c]].Kind = tkNewline) and (Tokens[PyOwnLo[c] + 1].Kind = tkIndent) then d := -1;
  for i := PyOwnLo[c] to PyOwnHi[c] - 1 do
    if Tokens[i].Kind = tkIndent then Inc(d)
    else if Tokens[i].Kind = tkDedent then Dec(d)
    else if (d = 0) and (Tokens[i].Kind = tkIdent) and PyOwnSame(i, k) then
      if (Tokens[i - 1].Kind in [tkFunction, tkClass]) or PyNcIs(i - 1, 'def') then
      begin
        Result := i;
        Exit;
      end
      else if (Tokens[i + 1].Kind in [tkAssign, tkColon]) and
              ((i = PyOwnLo[c]) or
               (Tokens[i - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon])) then
      begin
        isAttr := (Tokens[i + 1].Kind = tkAssign) or (PyClsAttrEqIdx(i, PyOwnHi[c]) > 0);
        Result := i;
        Exit;
      end;
end;

{ The nearest base of c, at any distance, that binds the name at k; via = the
  token range of the direct base it comes through. }
function PyOwnBase(c, k, depth: Integer; out at, viaLo, viaHi: Integer; out isAttr: Boolean): Integer;
var i, e, b, l, h: Integer;
begin
  Result := -1;
  if (depth > 40) or (Tokens[PyOwnTok[c] + 2].Kind <> tkLParen) then Exit;
  i := PyOwnTok[c] + 3;
  while Tokens[i].Kind = tkIdent do
  begin
    e := i;
    while (Tokens[e + 1].Kind = tkDot) and (Tokens[e + 2].Kind = tkIdent) do e := e + 2;
    if not (Tokens[e + 1].Kind in [tkComma, tkRParen]) then Exit;
    b := PyOwnClassAt(e, PyOwnMod[c]);
    if b >= 0 then
    begin
      at := PyOwnBinds(b, k, isAttr);
      Result := b;
      if at < 0 then Result := PyOwnBase(b, k, depth + 1, at, l, h, isAttr);
      viaLo := i;
      viaHi := e;
      if Result >= 0 then Exit;
    end;
    if Tokens[e + 1].Kind <> tkComma then Exit;
    i := e + 2;
  end;
end;

{ Does c descend from a? }
function PyOwnIsBelow(c, a, depth: Integer): Boolean;
var i, e, b: Integer;
begin
  Result := False;
  if (depth > 40) or (Tokens[PyOwnTok[c] + 2].Kind <> tkLParen) then Exit;
  i := PyOwnTok[c] + 3;
  while Tokens[i].Kind = tkIdent do
  begin
    e := i;
    while (Tokens[e + 1].Kind = tkDot) and (Tokens[e + 2].Kind = tkIdent) do e := e + 2;
    b := PyOwnClassAt(e, PyOwnMod[c]);
    if b >= 0 then
      if (b = a) or PyOwnIsBelow(b, a, depth + 1) then begin Result := True; Exit; end;
    if Tokens[e + 1].Kind <> tkComma then Exit;
    i := e + 2;
  end;
end;

{ Is the attribute name at j stored by a simple statement, so that another can
  follow it on its line? Then e is the token that ends it. }
function PyOwnStatement(j: Integer; out e: Integer): Boolean;
var k, q, br: Integer;
begin
  Result := False;
  k := j;
  while (k > 0) and not (Tokens[k - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon, tkEOF]) do Dec(k);
  { `for q in r: self.b = q`: what follows the header is a statement }
  br := 0;
  for q := k + 1 to j - 1 do
    if Tokens[q].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
    else if Tokens[q].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
    else if (Tokens[q].Kind = tkColon) and (br = 0) then begin k := q + 1; br := -999; end;
  if PyNcIs(k, 'for') or PyNcIs(k, 'with') or
     PyNcIs(k, 'async') then Exit;
  br := 0;
  e := j;
  while e < TokCount do
  begin
    if Tokens[e].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
    else if Tokens[e].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
    else if Tokens[e].Kind = tkEOF then Exit
    else if (Tokens[e].Kind = tkNewline) or ((br <= 0) and (Tokens[e].Kind = tkSemicolon)) then
    begin
      Result := True;
      Exit;
    end;
    Inc(e);
  end;
end;

{ Is the attribute at j one of type(self), as PySubTypeAttr wrote it? }
function PyOwnTypeSelf(j: Integer): Boolean;
begin
  Result := (j > 6) and (Tokens[j - 2].Kind = tkRParen) and PyNcIs(j - 3, 'self') and
            (Tokens[j - 4].Kind = tkLParen) and PyNcIs(j - 5, 'pytype_of_v');
end;

{ `V.b` with whatever names V in front of the attribute at j: `mod.V` too. }
function PyOwnRecv(j: Integer): AnsiString;
var k, i: Integer;
begin
  if PyOwnTypeSelf(j) then
  begin
    Result := 'pytype_of_v(self)';
    Exit;
  end;
  k := j - 2;
  while (Tokens[k - 1].Kind = tkDot) and (Tokens[k - 2].Kind = tkIdent) do k := k - 2;
  Result := '';
  for i := k to j - 2 do
    if Tokens[i].Kind = tkDot then Result := Result + '.' else Result := Result + PyLexTokText(i);
end;

{ Is the class made by @dataclass? Its attributes are fields. }
function PyOwnIsData(c: Integer): Boolean;
var i: Integer;
begin
  Result := False;
  i := PyOwnTok[c] - 1;
  while (i > 1) and (Tokens[i].Kind = tkNewline) do
  begin
    Dec(i);
    while (i > 0) and not (Tokens[i].Kind in [tkNewline, tkIndent, tkDedent]) do
    begin
      if PyNcIs(i, 'dataclass') then Result := True;
      Dec(i);
    end;
    if Tokens[i + 1].Kind <> tkAt then Exit;
  end;
end;

{ The module (by its first token) the token j is in. }
function PyOwnModOf(j: Integer): Integer;
var idx, lo, hi: Integer;
begin
  Result := -1;
  idx := 0;
  while PyPyRangeAt(idx, lo, hi) do
  begin
    if (j >= lo) and (j < hi) then begin Result := lo; Exit; end;
    Inc(idx);
  end;
end;

{ Without the layout tokens PyLexAll closes a text with. }
procedure PyOwnPlain(var b: TPyTokBuf);
begin
  while (b.N > 1) and (b.T[b.N - 1].Kind in [tkDedent, tkIndent, tkNewline]) and
        (b.T[b.N - 2].Kind = tkNewline) do Dec(b.N);
end;

{ __v__ becomes the token of val. }
procedure PyOwnFill(var b: TPyTokBuf; const val: TPyTokBuf);
var i, line: Integer;
begin
  if val.N = 0 then Exit;
  for i := 0 to b.N - 1 do
    if (b.T[i].Kind = tkIdent) and (b.T[i].SLen = 5) and (TokChars[b.T[i].SOffset] = '_') and
       (TokChars[b.T[i].SOffset + 2] = 'v') and (TokChars[b.T[i].SOffset + 4] = '_') then
    begin
      line := b.T[i].Line;
      b.T[i] := val.T[0];
      b.T[i].Line := line;
    end;
end;

{ `class V(U): pass`: the body becomes a suite with decl in front. }
procedure PyOwnSuite(c: Integer; const decl: AnsiString; const val: TPyTokBuf);
var b, s: TPyTokBuf; i, line, inAt, outAt: Integer;
begin
  line := Tokens[PyOwnTok[c]].Line;
  { the layout tokens as the lexer makes them }
  PyLexSnippet('if x:'#10'    pass'#10'y'#10, line, s);
  inAt := 0;
  while s.T[inAt].Kind <> tkIndent do Inc(inAt);
  outAt := inAt;
  while s.T[outAt].Kind <> tkDedent do Inc(outAt);
  PyTbInit(b);
  PyTbTok(b, s.T[outAt]);
  PyTbInsert(PyOwnHi[c] + 1, b);         { behind the newline }
  PyLexSnippet(decl, line, b);
  PyOwnPlain(b);
  PyOwnFill(b, val);
  PyTbInsert(PyOwnLo[c], b);
  PyTbInit(b);
  for i := inAt - 1 to inAt do PyTbTok(b, s.T[i]);
  PyTbInsert(PyOwnLo[c], b);
end;

{ The class the attribute store at j names: `V.b`, or `cls.b` for the class
  around it (then byCls). -1 when it is some other receiver. }
function PyOwnStoreClass(j: Integer; out byCls: Boolean): Integer;
var c: Integer;
begin
  Result := -1;
  byCls := False;
  if (j < 3) or ((Tokens[j - 2].Kind <> tkIdent) and not PyOwnTypeSelf(j)) then Exit;
  if PyOwnTypeSelf(j) or (PyNcIs(j - 2, 'cls') and (Tokens[j - 3].Kind <> tkDot)) then
  begin
    byCls := True;
    for c := 0 to PyOwnN - 1 do
      if (PyOwnLo[c] <= j) and (PyOwnHi[c] > j) then
        if (Result < 0) or (PyOwnLo[c] > PyOwnLo[Result]) then Result := c;
  end
  else Result := PyOwnClassAt(j - 2, PyOwnModOf(j));
end;

procedure PyOwnAttr(c, k, ab, at, viaLo, viaHi: Integer);
{ Give class c its own attribute of the name at k, which its base ab binds at
  token `at`. }
var
  edAt: array of Integer; edText: array of AnsiString; n: Integer;
  nm, cls, via, own, decl, mark: AnsiString;
  i, j, e, r, m, eq: Integer; follow, above, oneLine, byCls, isFlag: Boolean; b, val: TPyTokBuf;

  procedure Edit(where: Integer; const t: AnsiString);
  var q: Integer;
  begin
    SetLength(edAt, n + 1);
    SetLength(edText, n + 1);
    q := n;
    while (q > 0) and (edAt[q - 1] > where) do
    begin
      edAt[q] := edAt[q - 1];
      edText[q] := edText[q - 1];
      Dec(q);
    end;
    edAt[q] := where;
    edText[q] := t;
    Inc(n);
  end;

  { does `; <receiver>._pxx_own_b = True` follow the statement that ends at e? }
  function Marked(e: Integer): Boolean;
  begin
    while (Tokens[e].Kind in [tkSemicolon, tkIdent, tkDot, tkLParen, tkRParen]) and (Tokens[e + 1].Kind <> tkAssign) do Inc(e);
    Result := PyNcIs(e, own);
  end;

  { does class q have the flag, or is it about to? }
  function Declares(q: Integer): Boolean;
  var t: Integer;
  begin
    Result := False;
    for t := PyOwnLo[q] to PyOwnHi[q] - 1 do
      if PyNcIs(t, own) and (Tokens[t - 1].Kind <> tkDot) then Result := True;
    for t := 0 to n - 1 do
      if (edText[t] = '#') and (edAt[t] = PyOwnLo[q] + 2) then Result := True;
  end;

begin
  nm := PyLexTokText(k);
  cls := PyLexTokText(PyOwnTok[c] + 1);
  own := '_pxx_own_' + nm;
  via := '';
  for i := viaLo to viaHi do
    if Tokens[i].Kind = tkDot then via := via + '.' else via := via + PyLexTokText(i);
  n := 0;
  follow := False;
  above := False;
  { a flag of ours: c binds the attribute itself, so it is its own, and a flag
    needs none in turn }
  isFlag := Copy(nm, 1, 9) = '_pxx_own_';
  if not isFlag then
  for i := 0 to PyAttrStoreCount - 1 do
  begin
    j := PyAttrStoreTok[i];
    if not PyOwnSame(j, k) or ((Tokens[j - 2].Kind <> tkIdent) and not PyOwnTypeSelf(j)) then Continue;
    m := PyOwnModOf(j);
    r := PyOwnStoreClass(j, byCls);
    if (r < 0) or (r = c) or not PyOwnIsBelow(c, r, 0) then Continue;
    above := True;
    { V can be named where it is defined; a store elsewhere is not followed }
    if (m = PyOwnMod[c]) and PyOwnStatement(j, e) then
    begin
      follow := True;
      mark := '';
      if byCls then
        if Marked(e) then
        begin
          { behind the mark: until then it is not known whose store it was }
          Inc(e);
          while not (Tokens[e].Kind in [tkSemicolon, tkNewline]) do Inc(e);
        end
        else
        begin
          mark := PyOwnRecv(j) + '.' + own + ' = True; ';
          if not Declares(r) then Edit(PyOwnLo[r] + 2, '#');
        end;
      Edit(e, mark + cls + '.' + nm + ' = ' + cls + '.' + nm + ' if ' + cls + '.' + own +
              ' else ' + via + '.' + nm);
    end;
  end;
  if follow then
    for i := 0 to PyAttrStoreCount - 1 do
    begin
      j := PyAttrStoreTok[i];
      if PyOwnSame(j, k) and (PyOwnStoreClass(j, byCls) = c) and PyOwnStatement(j, e) and
         not Marked(e) then
        Edit(e, PyOwnRecv(j) + '.' + own + ' = True');
    end;
  { the declaration: the literal itself, for the type of the slot, or whatever
    the base holds by then }
  eq := PyClsAttrEqIdx(at, PyOwnHi[ab]);
  PyTbInit(val);
  if isFlag then decl := nm + ' = True'#10
  else if (not above) and (eq > 0) and
     (Tokens[eq + 1].Kind in [tkInteger, tkFloat, tkString, tkTrue, tkFalse, tkNil]) and
     (Tokens[eq + 2].Kind in [tkNewline, tkSemicolon]) then
  begin
    PyTbTok(val, Tokens[eq + 1]);
    decl := nm + ' = __v__'#10;
  end
  else
    decl := nm + ' = ' + via + '.' + nm + #10;
  if follow then decl := decl + own + ' = False'#10;
  { from the back: what is in front keeps its place. A store's edit is at or
    behind the end of the class, or inside it; the class body starts first. }
  oneLine := Tokens[PyOwnLo[c]].Kind <> tkNewline;
  if oneLine then Edit(PyOwnHi[c], '')
  else Edit(PyOwnLo[c] + 2, '');
  for i := n - 1 downto 0 do
    if edText[i] = '#' then
    begin
      PyLexSnippet(own + ' = False'#10, Tokens[edAt[i]].Line, b);
      PyOwnPlain(b);
      PyTbInsert(edAt[i], b);
    end
    else if edText[i] <> '' then
    begin
      PyLexSnippet('x; ' + edText[i] + #10, Tokens[edAt[i]].Line, b);
      { from the `;` to the end of the statement }
      while (b.N > 0) and (b.T[b.N - 1].Kind in [tkNewline, tkIndent, tkDedent]) do Dec(b.N);
      for j := 1 to b.N - 1 do b.T[j - 1] := b.T[j];
      Dec(b.N);
      if PyHaInline(edAt[i]) then
        for j := 0 to b.N - 1 do
          if b.T[j].Kind = tkNewline then b.T[j].Kind := tkSemicolon;
      PyTbInsert(edAt[i], b);
    end
    else if oneLine then
      PyOwnSuite(c, decl, val)
    else
    begin
      PyLexSnippet(decl, Tokens[edAt[i]].Line, b);
      PyOwnPlain(b);
      PyOwnFill(b, val);
      PyTbInsert(edAt[i], b);
    end;
end;

{ Class c has no attribute of the name at j of its own, a base has, and there is
  a store that gives it one. True when it was given one now. }
function PyOwnGive(c, j: Integer): Boolean;
var ab, at, viaLo, viaHi, i, j2, c2: Integer; isAttr, byCls: Boolean;
begin
  Result := False;
  if (Tokens[PyOwnTok[c] + 2].Kind <> tkLParen) or (PyOwnBinds(c, j, isAttr) >= 0) then Exit;
  ab := PyOwnBase(c, j, 0, at, viaLo, viaHi, isAttr);
  if (ab < 0) or not isAttr or PyOwnIsData(ab) or PyOwnIsData(c) then Exit;
  { a class between the two that needs one as well goes first }
  for i := 0 to PyAttrStoreCount - 1 do
  begin
    j2 := PyAttrStoreTok[i];
    if not PyOwnSame(j2, j) then Continue;
    c2 := PyOwnStoreClass(j2, byCls);
    if (c2 >= 0) and (c2 <> c) and PyOwnIsBelow(c, c2, 0) and PyOwnIsBelow(c2, ab, 0) then
      if PyOwnBinds(c2, j2, isAttr) < 0 then Exit;
  end;
  PyOwnAttr(c, j, ab, at, viaLo, viaHi);
  Result := True;
end;

{ The same for every class below c in the module of the store at j, those
  nearest to c first. }
function PyOwnGiveBelow(c, j: Integer): Boolean;
var q, w: Integer; isAttr, first: Boolean;
begin
  Result := False;
  for q := 0 to PyOwnN - 1 do
    if (PyOwnMod[q] = PyOwnModOf(j)) and PyOwnIsBelow(q, c, 0) and
       (PyOwnBinds(q, j, isAttr) < 0) then
    begin
      first := True;
      for w := 0 to PyOwnN - 1 do
        if (w <> q) and PyOwnIsBelow(q, w, 0) and PyOwnIsBelow(w, c, 0) and
           (PyOwnBinds(w, j, isAttr) < 0) then first := False;
      if first and PyOwnGive(q, j) then
      begin
        Result := True;
        Exit;
      end;
    end;
end;

function PyHdrTokText(i: Integer): AnsiString;
begin
  Result := '';
  case Tokens[i].Kind of
    tkString: Result := '''' + GetTokenStr(i) + '''';
    tkNil: Result := 'None';
    tkTrue: Result := 'True';
    tkFalse: Result := 'False';
    tkInteger: if Tokens[i].SLen > 0 then Result := GetTokenStr(i) else Result := AIntToStr(Tokens[i].IVal);
    tkLParen: Result := '(';
    tkRParen: Result := ')';
    tkLBrack: Result := '[';
    tkRBrack: Result := ']';
    tkComma: Result := ', ';
    tkDot: Result := '.';
    tkPipe: Result := ' | ';
    tkMinus: Result := '-';
    tkFloat: Result := '#' + AIntToStr(Tokens[i].IVal);      { its bits }
  else
    if Tokens[i].SLen > 0 then Result := GetTokenStr(i);
  end;
end;

{ `x: int = 3` in a class body, for `C.__annotations__`: the body gets
  `_pxx_ann_C = "x<tab>int<newline>.."`, by its name no base's. c is the class
  token. }
procedure PyOwnAnnotations(c: Integer);
var i, d, q, at: Integer; t, ann: AnsiString; b: TPyTokBuf;
begin
  i := c;
  while (i < TokCount) and not (Tokens[i].Kind in [tkNewline, tkIndent, tkEOF]) do Inc(i);
  while (i < TokCount) and (Tokens[i].Kind = tkNewline) do Inc(i);
  if Tokens[i].Kind <> tkIndent then Exit;
  Inc(i);
  at := i;
  d := 1;
  t := '';
  while (i + 2 < TokCount) and (d > 0) do
  begin
    if Tokens[i].Kind = tkIndent then Inc(d)
    else if Tokens[i].Kind = tkDedent then Dec(d)
    else if (d = 1) and (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkColon) and
            (Tokens[i - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon]) then
    begin
      ann := '';
      q := 0;
      t := t + PyLexTokText(i) + #9;
      i := i + 2;
      while not (Tokens[i].Kind in [tkNewline, tkSemicolon, tkEOF]) and not ((q = 0) and (Tokens[i].Kind = tkAssign)) do
      begin
        if Tokens[i].Kind in [tkLBrack, tkLParen] then Inc(q)
        else if Tokens[i].Kind in [tkRBrack, tkRParen] then Dec(q);
        ann := ann + PyHdrTokText(i);
        Inc(i);
      end;
      t := t + ann + #10;
      Continue;
    end;
    Inc(i);
  end;
  if t = '' then Exit;
  { behind a docstring }
  if Tokens[at].Kind = tkString then
  begin
    while Tokens[at].Kind <> tkNewline do Inc(at);
    Inc(at);
  end;
  { a nested class is called P.B here: one token }
  PyTbInit(b);
  PyTbAdd(b, tkIdent, '_pxx_ann_' + PyLexTokText(c + 1), Tokens[c].Line);
  PyTbAdd(b, tkAssign, '', Tokens[c].Line);
  PyTbAdd(b, tkString, t, Tokens[c].Line);
  PyTbAdd(b, tkNewline, '', Tokens[c].Line);
  PyTbInsert(at, b);
end;

{ `X.__subclasses__()` is `pysubclasses(X)`. Every class with a base says so
  where it is made, `pysubclass_new(C)` behind its suite. }
procedure PyOwnSubclasses;
var i, c, e: Integer; any, ann, wanted: Boolean; b: TPyTokBuf; held: AnsiString;
begin
  any := False;
  ann := False;
  for i := TokCount - 3 downto 2 do
    if (PyNcIs(i, '__annotations__') or PyNcIs(i, '__pxxsig__')) and (Tokens[i - 1].Kind = tkDot) then ann := True
    else if (Tokens[i].Kind = tkString) and (Tokens[i - 1].Kind = tkComma) and (Tokens[i].SLen = 15) and
            (PyLexTokText(i) = '__annotations__') then ann := True        { getattr(c, "__annotations__", {}) }
    else if PyNcIs(i, '__subclasses__') and (Tokens[i - 1].Kind = tkDot) and (Tokens[i - 2].Kind = tkIdent) and
       (Tokens[i + 1].Kind = tkLParen) and (Tokens[i + 2].Kind = tkRParen) then
    begin
      any := True;
      c := i - 2;
      while (Tokens[c - 1].Kind = tkDot) and (Tokens[c - 2].Kind = tkIdent) do Dec(c, 2);
      { pysubclasses(X) }
      RemoveTokens(i, 2);
      RemoveTokens(i - 1, 1);
      PyLexSnippet('pysubclasses(x)'#10, Tokens[c].Line, b);
      b.N := 2;
      PyTbInsert(c, b);
    end;
  if not (any or ann) then Exit;
  { an annotation is text at run time: a class one names has to be findable }
  held := ' ';
  if ann then
    for i := 2 to TokCount - 1 do
      if (Tokens[i].Kind in [tkIdent, tkString]) and
         ((Tokens[i - 1].Kind = tkColon) or ((Tokens[i - 1].Kind = tkGt) and (Tokens[i - 2].Kind = tkMinus))) then
        held := held + PyLexTokText(i) + ' ';
  PyOwnScan;
  { from the back: a class inside another ends first }
  for c := PyOwnN - 1 downto 0 do
  begin
    wanted := any and (Tokens[PyOwnTok[c] + 2].Kind = tkLParen);
    if ann and (Pos(' ' + PyLexTokText(PyOwnTok[c] + 1) + ' ', held) > 0) then wanted := True;
    if wanted then
    begin
      e := PyNcEnd(PyOwnTok[c]);
      if e < 0 then e := PyOwnHi[c] + 1;
      PyLexSnippet('pysubclass_new(' + PyLexTokText(PyOwnTok[c] + 1) + ')'#10, Tokens[PyOwnTok[c]].Line, b);
      PyOwnPlain(b);
      PyTbInsert(e, b);
    end;
    if ann then PyOwnAnnotations(PyOwnTok[c]);
  end;
end;

procedure PyOwnLower;
var i, c, mainEnd, rounds: Integer; byCls, done: Boolean;
begin
  mainEnd := PyLexedRangeEnd(0);
  PyOwnSubclasses;
  rounds := 0;
  repeat
    done := True;
    PyIndexAttrStores;
    if PyAttrStoreCount = 0 then Break;
    PyOwnScan;
    for i := 0 to PyAttrStoreCount - 1 do
    begin
      c := PyOwnStoreClass(PyAttrStoreTok[i], byCls);
      if c < 0 then Continue;
      if byCls then done := not PyOwnGiveBelow(c, PyAttrStoreTok[i]);
      if done then done := not PyOwnGive(c, PyAttrStoreTok[i]);
      if not done then Break;
    end;
    Inc(rounds);
  until done or (rounds > 2000);
  Inc(MainProgramTokCount, PyLexedRangeEnd(0) - mainEnd);
  if PxxDbgEnabled('n.clsown') then
    for i := 0 to TokCount - 1 do
      if Tokens[i].Kind = tkNewline then WriteLn('PXXDBG n.clsown ', i, ' ', Tokens[i].Line, ' NEWLINE')
      else WriteLn('PXXDBG n.clsown ', i, ' ', Tokens[i].Line, ' ', Ord(Tokens[i].Kind), ' ', PyLexTokText(i));
end;

{ --- an annotation that a call contradicts ----------------------------------- }

{ May the int expression [s, e) not fit 64 bits: a power, a shift by what is no
  small number, int.from_bytes()? Not when it is cut off, `.. & m`, `.. % m`.
  A plain product is not counted: it is checked when it is stored. }
function PyAnnMayBig(s, e: Integer): Boolean;
var k, d, x: Integer;
begin
  Result := False;
  d := 0;
  for k := s to e - 1 do
    if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
    else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
    else if (d = 0) and ((Tokens[k].Kind = tkAmp) or (Tokens[k].Kind = tkMod)) and (k > s) then Exit;
  for k := s + 1 to e - 2 do
  begin
    x := -1;
    if Tokens[k].Kind = tkPow then x := k + 1
    else if (Tokens[k].Kind = tkStar) and (Tokens[k + 1].Kind = tkStar) then x := k + 2;
    if x > 0 then
    begin
      if not (Tokens[k - 1].Kind in [tkFloat, tkComma, tkLParen]) and not (Tokens[x].Kind in [tkFloat, tkMinus]) then
        if (Tokens[x].Kind <> tkInteger) or
           (Tokens[x].IVal > 3) and not ((Tokens[k - 1].Kind = tkInteger) and (Tokens[k - 1].IVal <= 10) and (Tokens[x].IVal <= 18)) then
        begin Result := True; Exit; end;
    end
    else if Tokens[k].Kind = tkShl then
    begin
      if (Tokens[k + 1].Kind <> tkInteger) or (Tokens[k + 1].IVal > 32) then begin Result := True; Exit; end;
    end
    else if (Tokens[k].Kind = tkDot) and PyNcIs(k + 1, 'from_bytes') then begin Result := True; Exit; end;
  end;
end;

{ Is the name at token n bound, in the def (or the module, from lo to hi) that it
  stands in, to what may not fit 64 bits: PyAnnMayBig, `n *= k`, `n = n * k`? }
function PyAnnBigName(n, lo, hi: Integer): Boolean;
var d, k, a, e, x, j: Integer; w: AnsiString; own, mul: Boolean;
begin
  Result := False;
  w := PyLexTokText(n);
  d := PySubDefOf(n, lo);
  a := lo + 1;
  e := hi;
  if d >= 0 then begin a := d + 3; e := PyNcEnd(d); end;
  for k := a to e - 3 do
    if (Tokens[k].Kind = tkIdent) and (Tokens[k].SLen = Length(w)) then
      if PyNcIs(k, w) and (Tokens[k - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon, tkColon]) then
        if (d >= 0) or (PySubDefOf(k, lo) < 0) then
        begin
          if Tokens[k + 1].Kind in [tkStarEq, tkShlEq, tkPowEq] then begin Result := True; Exit; end;
          x := k + 1;
          if (Tokens[x].Kind = tkColon) and (Tokens[x + 1].Kind = tkIdent) then x := x + 2;
          if Tokens[x].Kind <> tkAssign then Continue;
          a := x + 1;
          x := PySubLineEnd(a);
          if PyAnnMayBig(a, x) then begin Result := True; Exit; end;
          own := False;
          mul := False;
          j := 0;
          while a < x do
          begin
            if Tokens[a].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(j)
            else if Tokens[a].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(j)
            else if PyNcIs(a, w) and (Tokens[a - 1].Kind <> tkDot) then own := True
            else if Tokens[a].Kind = tkStar then mul := True
            else if (j = 0) and (Tokens[a].Kind in [tkAmp, tkMod]) then begin mul := False; Break; end;
            Inc(a);
          end;
          if own and mul then begin Result := True; Exit; end;
        end;
end;

{ An int that may outgrow 64 bits is no 64-bit slot, whatever its annotation
  says: `r: int = 1` with `r *= i` below, `def f() -> int:` that returns it. }
procedure PyAnnBigInts;
var idx, lo, hi, k, e, x, c: Integer; big, seen: Boolean;

  function PyNcSameTok(a, b: Integer): Boolean;
  begin
    Result := (Tokens[a].Kind = tkIdent) and (Tokens[a].SLen = Tokens[b].SLen);
    if Result then Result := PyNcIs(a, PyLexTokText(b));
  end;

  procedure Drop(i: Integer);
  begin
    if PxxDbgEnabled('n.annstrike') then
      WriteLn('PXXDBG n.annstrike line ', Tokens[i].Line, ' an int that may be large');
    PyNcSetName(i, 'object');
  end;

  { `M64 = 0xFFFFFFFFFFFFFFFF` or `M64 = (1 << 64) - 1` at the top }
  function BigMask(n: Integer): Boolean;
  var x: Integer;
  begin
    Result := False;
    for x := lo to hi - 6 do
      if (Tokens[x + 1].Kind = tkAssign) and PyNcSameTok(x, n) and PyNcLineStart(x, lo) then
        if Tokens[x + 2].Kind = tkInteger then
          Result := (Tokens[x + 2].IVal < 0) or (Tokens[x + 2].IVal > $FFFFFFFF) or (Length(PyLexTokText(x + 2)) > 18)
        else
          Result := (Tokens[x + 2].Kind = tkLParen) and (Tokens[x + 3].Kind = tkInteger) and (Tokens[x + 4].Kind = tkShl) and
                    (Tokens[x + 5].Kind = tkInteger) and (Tokens[x + 5].IVal > 32);
  end;

  { `(old - lim) & 0xFFFFFFFFFFFFFFFF`, `n &= 0xFF..FF` in the def at c, of its
    parameter at p: it cuts to 64 bits itself what does not fit them }
  function CutTo64(c, p: Integer): Boolean;
  var x, j, a: Integer;
  begin
    Result := False;
    for x := PySubClose(c + 2) + 2 to PyNcEnd(c) - 2 do
      if (Tokens[x].Kind in [tkAmp, tkAmpEq]) and (Tokens[x + 1].Kind = tkIdent) and BigMask(x + 1) or
         (Tokens[x].Kind in [tkAmp, tkAmpEq]) and (Tokens[x + 1].Kind = tkInteger) then
        if (Tokens[x + 1].Kind = tkIdent) or (Tokens[x + 1].IVal < 0) or (Tokens[x + 1].IVal > $FFFFFFFF) or (Length(PyLexTokText(x + 1)) > 18) then
        begin
          a := x - 1;
          if Tokens[a].Kind = tkRParen then a := PyNcOpenOf(a);
          if a < 0 then Continue;
          for j := a to x - 1 do
            if PyNcSameTok(j, p) and (Tokens[j - 1].Kind <> tkDot) then begin Result := True; Exit; end;
        end;
  end;

begin
  if NilPyNativeInt then Exit;
  idx := 0;
  while PyPyRangeAt(idx, lo, hi) do
  begin
    for k := lo + 1 to hi - 5 do
      if Tokens[k].Kind = tkIdent then
        if PyNcIs(k, 'int') then
        begin
          if (Tokens[k - 1].Kind = tkColon) and (Tokens[k - 2].Kind = tkIdent) and (Tokens[k + 1].Kind = tkAssign) and
             (Tokens[k - 3].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon]) then
          begin
            if PySubInClassBody(k - 2, lo) then Continue;
            if PyAnnBigName(k - 2, lo, hi) then Drop(k)
            else if (Tokens[k + 2].Kind = tkIdent) and (Tokens[k + 3].Kind = tkNewline) then
              if PyAnnBigName(k + 2, lo, hi) then Drop(k);
          end
          else if (Tokens[k - 1].Kind = tkGt) and (Tokens[k - 2].Kind = tkMinus) and (Tokens[k + 1].Kind = tkColon) then
          begin
            { the returns of the def }
            c := PyNcLineOf(k);
            if (Tokens[c].Kind <> tkFunction) then Continue;
            e := PyNcEnd(c);
            big := False;
            x := k + 2;
            while (x < e) and not big do
            begin
              if (Tokens[x].Kind = tkExit) and (Tokens[x + 1].Kind <> tkNewline) then
                if PySubDefOf(x, lo) = c then
                  if PyAnnMayBig(x + 1, PySubLineEnd(x + 1)) then big := True
                  else if (Tokens[x + 1].Kind = tkIdent) and (Tokens[x + 2].Kind = tkNewline) then
                    if PyAnnBigName(x + 1, lo, hi) then big := True;
              Inc(x);
            end;
            if big then Drop(k);
          end
          { `def digits(n: int)` with `while n: n, d = divmod(n, base)` in it:
            it takes numbers of any length apart }
          else if (Tokens[k - 1].Kind = tkColon) and (Tokens[k - 2].Kind = tkIdent) and
                  (Tokens[k - 3].Kind in [tkLParen, tkComma]) and (Tokens[k + 1].Kind in [tkComma, tkRParen, tkAssign]) then
          begin
            c := PyNcLineOf(k);
            if Tokens[c].Kind <> tkFunction then Continue;
            e := PyNcEnd(c);
            big := False;
            seen := False;
            for x := k + 2 to e - 4 do
              if Tokens[x].Kind = tkWhile then
              begin
                if PyNcSameTok(x + 1, k - 2) then seen := True;
              end
              else if seen and (Tokens[x].Kind = tkIdent) then
                if PyNcSameTok(x, k - 2) then
                  if (Tokens[x + 1].Kind = tkSlashEq) or (Tokens[x + 1].Kind = tkShrEq) or
                     (Tokens[x + 1].Kind = tkDiv) and (Tokens[x + 2].Kind = tkAssign) or
                     PyNcIs(x - 2, 'divmod') and (Tokens[x - 1].Kind = tkLParen) or
                     (Tokens[x - 1].Kind = tkAssign) and PyNcSameTok(x - 2, k - 2) and (Tokens[x + 1].Kind in [tkDiv, tkShr]) then big := True;
            if not big then big := CutTo64(c, k - 2);
            if big then Drop(k);
          end;
        end;
    Inc(idx);
  end;
end;

{ `int` says nothing of a size: in Python any number fits. `b: int = a * c` is
  `b = a * c`, and the same goes for a parameter, a result and an attribute: the
  name gets the type it has without the annotation, which is a 64-bit slot only
  where the value surely fits one.  (decide-nilpy-int-promotion-default) }
procedure PyAnnIntsAway;
var idx, lo, hi, k, o, d, mainEnd: Integer;
begin
  if NilPyNativeInt then Exit;
  if PxxDbgEnabled('n.intkeep') then Exit;
  mainEnd := PyLexedRangeEnd(0);
  idx := 0;
  while PyPyRangeAt(idx, lo, hi) do
  begin
    d := TokCount;
    for k := hi - 2 downto lo + 2 do
      if Tokens[k].Kind = tkIdent then
        if PyNcIs(k, 'int') then
          if (Tokens[k - 1].Kind = tkGt) and (Tokens[k - 2].Kind = tkMinus) and (Tokens[k + 1].Kind = tkColon) then
          begin
            if Tokens[PyNcLineOf(k)].Kind = tkFunction then
            begin
              Tokens[k - 3].IVal := PY_INT_SAID;
              RemoveTokens(k - 2, 3);
            end;
          end
          else if (Tokens[k - 1].Kind = tkColon) and (Tokens[k - 2].Kind = tkIdent) then
          begin
            o := PyNcLineOf(k);
            if Tokens[o].Kind = tkFunction then
            begin
              if (Tokens[k + 1].Kind in [tkComma, tkRParen, tkAssign]) and (PySubOpenBefore(k, o) = o + 2) then
              begin
                Tokens[k - 2].IVal := PY_INT_SAID;
                RemoveTokens(k - 1, 2);
              end;
            end
            else if (k - 2 = o) or (Tokens[k - 3].Kind = tkDot) and (Tokens[o].Kind = tkIdent) and (PySubOpenBefore(k, o) < 0) then
              if (k - 2 = o) and PySubInClassBody(o, lo) then PyNcSetName(k, 'object')
              else if Tokens[k + 1].Kind = tkAssign then RemoveTokens(k - 1, 2)
              else if Tokens[k + 1].Kind in [tkNewline, tkSemicolon] then PyNcSetName(k, 'object');
          end;
    if PxxDbgEnabled('n.annstrike') then WriteLn('PXXDBG n.annstrike ints of range ', idx, ': ', d - TokCount, ' tokens');
    Inc(idx);
  end;
  Inc(MainProgramTokCount, PyLexedRangeEnd(0) - mainEnd);
end;

{ What a call passes at [s, e), told by the tokens alone: 'i' an int, 'f' a
  float, 's' a str, 'b' a bool, 'n' None, 'c' a list, dict or tuple, 'B' an int that
  may not fit 64 bits; ' ' anything else. }
function PyAnnArgKind(s, e: Integer): Char;
var d, k: Integer; comma: Boolean;
begin
  Result := ' ';
  if (e = s + 2) and (Tokens[s].Kind = tkMinus) and (Tokens[s + 1].Kind in [tkInteger, tkFloat]) then Inc(s);
  if e = s + 1 then
    case Tokens[s].Kind of
      tkInteger: Result := 'i';
      tkFloat: Result := 'f';
      tkString: Result := 's';
      tkTrue, tkFalse: Result := 'b';
      tkNil: Result := 'n';
    end
  else if (e > s + 1) and (Tokens[s].Kind in [tkLBrack, tkBegin, tkLParen]) then
  begin
    d := 0;
    comma := False;
    for k := s to e - 1 do
    begin
      if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
      else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then
      begin
        Dec(d);
        if (d = 0) and (k < e - 1) then Exit;
      end
      else if (d = 1) and (Tokens[k].Kind = tkComma) then comma := True;
    end;
    if (Tokens[s].Kind <> tkLParen) or comma then Result := 'c';
  end;
end;

{ `P("x")` where __init__ says `v: int`: Python pays no heed to an annotation,
  and a slot that was laid out by one took the text's address for a number. An
  int, float, str or bool that some call of the program contradicts by a literal
  is struck out here: that parameter holds anything. An int for a float is no
  contradiction. Annotations that no call contradicts keep their meaning, see
  nilpy-an-annotation-is-a-declaration-not-a-hint. }
procedure PyAnnLower;
const BUCKETS = 1024;
var head: array[0..BUCKETS - 1] of Integer;
    dDef, dNext, dName: array of Integer; dSkip: array of Integer;   { Skip: 1 behind self }
    n, idx, lo, hi, k, d, c, s, e, z, a, h, posn, kw, line: Integer; ch: Char; star: Boolean;

  function Bucket(t: Integer): Integer;
  begin
    Result := (Tokens[t].SLen * 131 + Ord(TokChars[Tokens[t].SOffset]) * 17 +
               Ord(TokChars[Tokens[t].SOffset + Tokens[t].SLen - 1])) mod BUCKETS;
  end;

  function Same(a, b: Integer): Boolean;
  var i: Integer;
  begin
    Result := Tokens[a].SLen = Tokens[b].SLen;
    i := 0;
    while Result and (i < Tokens[a].SLen) do
    begin
      if TokChars[Tokens[a].SOffset + i] <> TokChars[Tokens[b].SOffset + i] then Result := False;
      Inc(i);
    end;
  end;

  { a parameter of the def at p that says `: int`, `: float`, `: str`, `: bool` }
  function Says(p: Integer): Boolean;
  begin
    Result := (Tokens[p].Kind = tkColon) and (Tokens[p + 1].Kind = tkIdent) and
              (Tokens[p + 2].Kind in [tkComma, tkRParen, tkAssign]) and
              (PyNcIs(p + 1, 'int') or PyNcIs(p + 1, 'float') or PyNcIs(p + 1, 'str') or PyNcIs(p + 1, 'bool'));
  end;

  procedure Add(def, nmTok, skip: Integer);
  var p, q, b: Integer; any: Boolean;
  begin
    any := Tokens[def].Kind = tkClass;
    if any then q := 0 else q := PySubClose(def + 2);
    for p := def + 3 to q - 1 do if Says(p) then any := True;
    if not any then Exit;
    if n > High(dDef) then
    begin
      SetLength(dDef, 2 * n + 64);
      SetLength(dNext, 2 * n + 64);
      SetLength(dName, 2 * n + 64);
      SetLength(dSkip, 2 * n + 64);
    end;
    b := Bucket(nmTok);
    dDef[n] := def;
    dName[n] := nmTok;
    dSkip[n] := skip;
    dNext[n] := head[b];
    head[b] := n;
    Inc(n);
  end;

  { the annotation at i, given a ch }
  procedure Judge(i: Integer; ch: Char);
  var bad: Boolean;
  begin
    if PyNcIs(i, 'int') then bad := ch in ['f', 's', 'n', 'c', 'B']
    else if PyNcIs(i, 'float') then bad := ch in ['s', 'n', 'c']
    else if PyNcIs(i, 'str') then bad := ch in ['i', 'f', 'b', 'n', 'c']
    else if PyNcIs(i, 'bool') then bad := ch in ['i', 'f', 's', 'n', 'c']
    else bad := False;
    if not bad then Exit;
    if PxxDbgEnabled('n.annstrike') then
      WriteLn('PXXDBG n.annstrike line ', Tokens[i].Line, ' ', PyLexTokText(i - 2), ': ', PyLexTokText(i), ' given ', ch);
    PyNcSetName(i, 'object');
  end;

  { ..of the generated constructor of the dataclass at c: its fields. The
    calls of its own module are PyFJJoinDataclassCtorCalls's. }
  procedure StrikeField(c, posn, kw: Integer; ch: Char);
  var p, e, nth, d: Integer;
  begin
    if (Tokens[c + 2].Kind = tkLParen) and (kw < 0) then Exit;
    p := PySubBody(c);
    e := PyNcEnd(c);
    if p < 0 then Exit;
    nth := 0;
    d := 0;
    while p < e - 3 do
    begin
      if Tokens[p].Kind = tkIndent then Inc(d)
      else if Tokens[p].Kind = tkDedent then Dec(d)
      else if (d = 0) and (Tokens[p].Kind = tkIdent) and (Tokens[p + 1].Kind = tkColon) and
              (Tokens[p - 1].Kind in [tkNewline, tkIndent, tkDedent]) and not PyNcIs(p + 2, 'ClassVar') then
      begin
        if (kw >= 0) and Same(p, kw) or (kw < 0) and (nth = posn) then
        begin
          if Tokens[p + 3].Kind in [tkNewline, tkAssign] then Judge(p + 2, ch);
          Exit;
        end;
        Inc(nth);
      end;
      Inc(p);
    end;
  end;

  { the argument number posn, or the one named at kw, of the def at def }
  procedure Strike(def, skip, posn, kw: Integer; ch: Char);
  var p, q, i, nth: Integer;
  begin
    q := PySubClose(def + 2);
    p := def + 3;
    nth := 0;
    while p < q do
    begin
      if Tokens[p].Kind <> tkIdent then
      begin
        { `*`, `/`: what is behind goes by name }
        if Tokens[p].Kind in [tkStar, tkPow] then begin if kw < 0 then Exit; end
        else Dec(nth);
      end
      else if (kw >= 0) and Same(p, kw) or (kw < 0) and (nth = posn + skip) then
      begin
        if not Says(p + 1) then Exit;
        i := p + 2;
        Judge(i, ch);
        Exit;
      end;
      Inc(nth);
      p := PySubTop(p, q, tkComma, '');
      if p < 0 then Exit;
      Inc(p);
    end;
  end;

begin
  PyAnnIntsAway;
  PyAnnBigInts;
  n := 0;
  for k := 0 to BUCKETS - 1 do head[k] := -1;
  SetLength(dDef, 64);
  SetLength(dNext, 64);
  SetLength(dName, 64);
  SetLength(dSkip, 64);
  idx := 0;
  while PyPyRangeAt(idx, lo, hi) do
  begin
    k := lo;
    while k < hi - 4 do
    begin
      if (Tokens[k].Kind = tkFunction) and (Tokens[k + 1].Kind = tkIdent) and (Tokens[k + 2].Kind = tkLParen) then
        if PySubInClassBody(k, lo) then
        begin
          s := Ord((k < 2) or not PyNcIs(k - 2, 'staticmethod'));
          if PyNcIs(k + 1, '__init__') then
          begin
            c := PySubOuter(k, lo);
            if c >= 0 then if Tokens[c].Kind = tkClass then Add(k, c + 1, 1);
          end
          else Add(k, k + 1, s);
        end
        else Add(k, k + 1, 0);
      if (Tokens[k].Kind = tkClass) and (Tokens[k + 1].Kind = tkIdent) then
      begin
        z := PySubDecorated(k, lo);
        if z < k then
        begin
          while (z < k) and not (PyNcIs(z, 'dataclass') and (Tokens[z - 1].Kind in [tkAt, tkDot])) do Inc(z);
          if z < k then if PySubOwnDef(k, '__init__', lo) < 0 then Add(k, k + 1, 1);
        end;
      end;
      Inc(k);
    end;
    Inc(idx);
  end;
  if n = 0 then Exit;
  { a class with no __init__ of its own is constructed by its base's }
  for d := 1 to 4 do
  begin
    a := n;
    idx := 0;
    while PyPyRangeAt(idx, lo, hi) do
    begin
      for k := lo to hi - 5 do
        if (Tokens[k].Kind = tkClass) and (Tokens[k + 2].Kind = tkLParen) and (Tokens[k + 3].Kind = tkIdent) then
        begin
          h := head[Bucket(k + 1)];
          while h >= 0 do
          begin
            if Same(dName[h], k + 1) then Break;     { has one already }
            h := dNext[h];
          end;
          if h >= 0 then Continue;
          if PySubOwnDef(k, '__init__', lo) >= 0 then Continue;
          s := k + 3;
          while (Tokens[s + 1].Kind = tkDot) and (Tokens[s + 2].Kind = tkIdent) do s := s + 2;
          h := head[Bucket(s)];
          while h >= 0 do
          begin
            if Same(dName[h], s) and (Tokens[dName[h] - 1].Kind = tkClass) and (Tokens[dDef[h]].Kind <> tkClass) then
            begin
              Add(dDef[h], k + 1, 1);
              Break;
            end;
            h := dNext[h];
          end;
        end;
      Inc(idx);
    end;
    if n = a then Break;
  end;
  idx := 0;
  while PyPyRangeAt(idx, lo, hi) do
  begin
    for k := lo + 1 to hi - 3 do
      if (Tokens[k + 1].Kind = tkLParen) and (Tokens[k].Kind = tkIdent) and not (Tokens[k - 1].Kind in [tkFunction, tkClass]) then
      begin
        h := head[Bucket(k)];
        while h >= 0 do
        begin
          if Same(dName[h], k) then
            { a method is called on something, a plain def is not, but as `mod.f` }
            if (dSkip[h] = 0) or (Tokens[k - 1].Kind = tkDot) or (Tokens[dName[h] - 1].Kind = tkClass) then
            begin
              e := PySubClose(k + 1);
              s := k + 2;
              posn := 0;
              star := False;
              while s < e do
              begin
                z := PySubTop(s, e, tkComma, '');
                if z < 0 then z := e;
                kw := -1;
                a := s;
                if (Tokens[s].Kind = tkIdent) and (Tokens[s + 1].Kind = tkAssign) then begin kw := s; a := s + 2; end;
                if Tokens[s].Kind in [tkStar, tkPow] then star := True
                else if (kw >= 0) or not star then
                begin
                  ch := PyAnnArgKind(a, z);
                  if ch = ' ' then
                    if PyAnnMayBig(a, z) then ch := 'B'
                    else if (z = a + 1) and (Tokens[a].Kind = tkIdent) then
                      if PyAnnBigName(a, lo, hi) then ch := 'B';
                  if ch = ' ' then
                  else if Tokens[dDef[h]].Kind <> tkClass then Strike(dDef[h], dSkip[h], posn, kw, ch)
                  else if (dDef[h] < lo) or (dDef[h] >= hi) then StrikeField(dDef[h], posn, kw, ch);
                end;
                Inc(posn);
                s := z + 1;
              end;
            end;
          h := dNext[h];
        end;
      end;
    Inc(idx);
  end;
end;
