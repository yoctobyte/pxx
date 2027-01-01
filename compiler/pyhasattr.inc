{ Which attributes has an object been given? A field of a class always exists
  here and starts as zero, so for `if not hasattr(self, "_c"): self._c = f()`
  the answer was always True and `_c` stayed 0.

  A pass over the tokens of the whole program, before anything is parsed. It
  takes the names the program asks about, by `hasattr(o, "n")`, by
  `getattr(o, "n", d)` or by reading `o.n` in a try that catches
  AttributeError, and of those the ones some class does not always set in its
  __init__. Every store to such a name, `o.n = v`, is followed by
  `o._pxx_has_n = True`, and the question asks that flag as well. Programs that
  do not ask pay nothing.
  decide-nilpy-hasattr-per-instance-semantics

  A program that reads an object as a dict itself, by vars() or __dict__, asks
  for every name it stores, as does `hasattr(o, name)`.

  `del o.n` clears the flag and drops the value. Of a name that is deleted
  somewhere every read is checked, not only those in a try.

  A name is left alone when a class binds it in its body (it is there without a
  store), and when not every store to it can be followed: one through a call, a
  `for` or `with` target, or a setattr of that very name; one
  with a computed name keeps the mark at run time (PyDeclaredAttrSet), as
  pylib does for __dict__. The mark of an object with a __setattr__ is set by the
  store which that makes in the end. Of a class with a __getattr__ every such name is marked and
  its reads are checked: without the mark the method makes the value,
  `if name == "db": self.db = connect(); return self.db`. }

const
  PYHA_FLAG = '_pxx_has_';
var
  PyHaAt: array of Integer;            { edits, in the order of the text }
  PyHaText: array of AnsiString;
  PyHaCopyLo, PyHaCopyHi: array of Integer;
  PyHaKind: array of Integer;          { 0: behind a statement, 1: in front of
                                         one, 2: the first token of `(x)`, 3: what
                                         follows `(x`; there __v__ stands for
                                         the tokens CopyLo..CopyHi; 4: what
                                         follows `x`, 5: takes the place of the
                                         token before, 6: `f(.., x)` up to x }
  PyHaN: Integer = 0;

function PyHaStart(j: Integer): Integer; forward;
function PyHaIsSelf(j: Integer; out c: Integer; out always: Boolean): Boolean; forward;

procedure PyHaEdit(where, kind: Integer; const t: AnsiString; copyLo, copyHi: Integer);
var q: Integer;
begin
  if PyHaN > High(PyHaAt) then
  begin
    SetLength(PyHaAt, PyHaN * 2 + 64);
    SetLength(PyHaText, PyHaN * 2 + 64);
    SetLength(PyHaKind, PyHaN * 2 + 64);
    SetLength(PyHaCopyLo, PyHaN * 2 + 64);
    SetLength(PyHaCopyHi, PyHaN * 2 + 64);
  end;
  q := PyHaN;
  while (q > 0) and (PyHaAt[q - 1] > where) do
  begin
    PyHaAt[q] := PyHaAt[q - 1];
    PyHaText[q] := PyHaText[q - 1];
    PyHaKind[q] := PyHaKind[q - 1];
    PyHaCopyLo[q] := PyHaCopyLo[q - 1];
    PyHaCopyHi[q] := PyHaCopyHi[q - 1];
    Dec(q);
  end;
  PyHaAt[q] := where;
  PyHaText[q] := t;
  PyHaKind[q] := kind;
  PyHaCopyLo[q] := copyLo;
  PyHaCopyHi[q] := copyHi;
  Inc(PyHaN);
end;

{ `a.b.c` in front of the attribute name at j, or '' for anything else }
function PyHaRecv(j: Integer): AnsiString;
var k: Integer;
begin
  Result := '';
  k := j - 2;
  if (k < 1) or (Tokens[j - 1].Kind <> tkDot) or (Tokens[k].Kind <> tkIdent) then Exit;
  while (Tokens[k - 1].Kind = tkDot) and (Tokens[k - 2].Kind = tkIdent) do k := k - 2;
  if Tokens[k - 1].Kind = tkDot then Exit;
  if PyNcIs(k, 'from') and (Tokens[k - 1].Kind in [tkNewline, tkIndent, tkDedent, tkColon, tkSemicolon]) then Exit;   { from ._x import y }
  Result := PyOwnRecv(j);
end;

{ Is the name at token k one an import statement of its module binds? }
function PyHaImported(k: Integer): Boolean;
var i, lo: Integer; inImport: Boolean;
begin
  Result := False;
  lo := PyOwnModOf(k);
  if lo < 0 then Exit;
  inImport := False;
  for i := lo to k - 1 do
    if Tokens[i].Kind = tkNewline then inImport := False
    else if (Tokens[i].Kind = tkUses) or (PyNcIs(i, 'from') and PyNcLineStart(i, lo)) then inImport := True
    else if inImport and (Tokens[i].Kind = tkIdent) and PyOwnSame(i, k) then
    begin
      Result := True;
      Exit;
    end;
end;

{ Token i starts `hasattr(a.b, "n"` or `getattr(a[0], "n"`: then at is the name
  and recv the receiver. }
function PyHaAsk(i: Integer; out at: Integer; out recv: AnsiString; out isGet: Boolean): Boolean;
var k: Integer;
begin
  Result := False;
  isGet := PyNcIs(i, 'getattr');
  if not isGet and not PyNcIs(i, 'hasattr') then Exit;
  if (Tokens[i + 1].Kind <> tkLParen) or (Tokens[i + 2].Kind <> tkIdent) or
     (Tokens[i - 1].Kind in [tkDot, tkFunction]) then Exit;
  k := i + 2;
  recv := PyLexTokText(k);
  while ((Tokens[k + 1].Kind = tkDot) and (Tokens[k + 2].Kind = tkIdent)) or
        ((Tokens[k + 1].Kind = tkLBrack) and (Tokens[k + 2].Kind in [tkIdent, tkInteger]) and
         (Tokens[k + 3].Kind = tkRBrack)) do
    if Tokens[k + 1].Kind = tkDot then
    begin
      recv := recv + '.' + PyLexTokText(k + 2);
      k := k + 2;
    end
    else
    begin
      if Tokens[k + 2].Kind = tkInteger then recv := recv + '[' + AIntToStr(Tokens[k + 2].IVal) + ']'
      else recv := recv + '[' + PyLexTokText(k + 2) + ']';
      k := k + 3;
    end;
  if (Tokens[k + 1].Kind <> tkComma) or (Tokens[k + 2].Kind <> tkString) then Exit;
  if isGet then
  begin
    if Tokens[k + 3].Kind <> tkComma then Exit;
  end
  else if Tokens[k + 3].Kind <> tkRParen then Exit;
  at := k + 2;
  Result := True;
end;

{ Token i starts `hasattr(x, n` or `getattr(x, n`, the name computed }
function PyHaAskAny(i: Integer): Boolean;
var k, d: Integer;
begin
  Result := False;
  if not PyNcIs(i, 'getattr') and not PyNcIs(i, 'hasattr') then Exit;
  if (Tokens[i + 1].Kind <> tkLParen) or (Tokens[i - 1].Kind in [tkDot, tkFunction]) then Exit;
  d := 0;
  k := i + 2;
  while (d >= 0) and not (Tokens[k].Kind in [tkNewline, tkEOF]) do
  begin
    if (d = 0) and (Tokens[k].Kind = tkComma) then
    begin
      Result := Tokens[k + 1].Kind <> tkString;
      Exit;
    end;
    if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
    else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d);
    Inc(k);
  end;
end;

{ The token of the bracket that closes the one open at i }
function PyHaClose(i: Integer): Integer;
var br: Integer;
begin
  br := 1;
  Result := i;
  while (br > 0) and (Result < TokCount) and (Tokens[Result].Kind <> tkEOF) do
  begin
    if Tokens[Result].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
    else if Tokens[Result].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br);
    if br > 0 then Inc(Result);
  end;
end;

{ The innermost def around token j inside class c: its token, or -1, with the
  indentation of j below that of its body. }
function PyHaDefOf(j, c: Integer; out depth: Integer): Integer;
var k, d: Integer;
begin
  Result := -1;
  depth := 0;
  d := 0;
  k := j;
  while (k > PyOwnLo[c]) and not (Tokens[k - 1].Kind in [tkNewline, tkIndent, tkDedent, tkEOF]) do Dec(k);
  if (k < j) and (Tokens[k].Kind = tkFunction) then
  begin
    Result := k;                         { `def f(self): self.n = 0` }
    Exit;
  end;
  for k := j downto PyOwnLo[c] do
    if Tokens[k].Kind = tkDedent then Inc(d)
    else if Tokens[k].Kind = tkIndent then
    begin
      if d > 0 then Dec(d) else Dec(depth);
    end
    else if (d = 0) and (Tokens[k].Kind = tkFunction) and PyNcLineStart(k, PyOwnLo[c]) and
            (depth < 0) then
    begin
      Result := k;
      depth := -depth - 1;
      Exit;
    end;
end;

function PyHaClassOf(j: Integer): Integer;
var c: Integer;
begin
  Result := -1;
  for c := 0 to PyOwnN - 1 do
    if (PyOwnLo[c] <= j) and (PyOwnHi[c] > j) then
      if (Result < 0) or (PyOwnLo[c] > PyOwnLo[Result]) then Result := c;
end;

{ Is the token at j on the line of its suite's header, `if x: del o.n`? The
  statements put beside it stay on that line; the lexer ends a line at `;`. }
function PyHaInline(j: Integer): Boolean;
var k: Integer;
begin
  k := j;
  while (k > 0) and not (Tokens[k - 1].Kind in [tkNewline, tkIndent, tkDedent, tkEOF]) do Dec(k);
  Result := (k < j) and ((Tokens[k].Kind in [tkIf, tkElse, tkWhile, tkFor, tkTry, tkExcept, tkFinally, tkFunction, tkClass]) or
            PyNcIs(k, 'if') or PyNcIs(k, 'elif') or PyNcIs(k, 'while') or PyNcIs(k, 'for') or PyNcIs(k, 'try') or
            PyNcIs(k, 'except') or PyNcIs(k, 'finally') or PyNcIs(k, 'with') or PyNcIs(k, 'async') or
            (PyNcIs(k, 'case') and not (Tokens[k + 1].Kind in [tkDot, tkAssign])));
end;

{ `self.n: int` alone: neither a store nor a read }
function PyHaBare(j: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  if Tokens[j + 1].Kind <> tkColon then Exit;
  k := j - 2;
  while (k > 1) and (Tokens[k - 1].Kind = tkDot) do k := k - 2;
  if not (Tokens[k - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon, tkColon]) then Exit;
  k := j + 2;
  while not (Tokens[k].Kind in [tkNewline, tkSemicolon, tkDedent, tkEOF, tkAssign]) do Inc(k);
  Result := Tokens[k].Kind <> tkAssign;
end;

{ Does class c, or a base of it, have a `def __setattr__`? That one sees the
  object at the first store, without any name. }
function PyHaHooked(c: Integer): Boolean;
var i, k: Integer;
begin
  Result := True;
  for i := 0 to PyOwnN - 1 do
    if (i = c) or PyOwnIsBelow(c, i, 0) then
      for k := PyOwnLo[i] + 1 to PyOwnHi[i] - 1 do
        if PyNcIs(k, '__setattr__') then if Tokens[k - 1].Kind = tkFunction then Exit;
  Result := False;
end;

{ The object of `del o.n`, n at k: is it of a class with a __setattr__? Where o
  is not self, that is so when every class that stores the name has one. }
function PyHaHookStores(k: Integer): Boolean;
var i, c: Integer; always: Boolean;
begin
  if PyHaIsSelf(k, c, always) then begin Result := PyHaHooked(c); Exit; end;
  Result := False;
  for i := 0 to PyAttrStoreCount - 1 do
    if PyOwnSame(PyAttrStoreTok[i], k) then
      if PyHaIsSelf(PyAttrStoreTok[i], c, always) then
      begin
        Result := PyHaHooked(c);
        if not Result then Exit;
      end;
end;

{ Is the receiver of the attribute at j the first parameter of the method
  around it? Then c is the class, and always says that the store stands
  directly in the body of __init__. }
function PyHaIsSelf(j: Integer; out c: Integer; out always: Boolean): Boolean;
var d, depth, k: Integer;
begin
  Result := False;
  always := False;
  c := PyHaClassOf(j);
  if (c < 0) or (Tokens[j - 2].Kind <> tkIdent) or (Tokens[j - 3].Kind = tkDot) then Exit;
  d := PyHaDefOf(j, c, depth);
  if (d < 0) or (Tokens[d + 2].Kind <> tkLParen) or (Tokens[d + 3].Kind <> tkIdent) then Exit;
  Result := PyOwnSame(d + 3, j - 2);
  { `self.n += 1` reads it first }
  always := Result and (depth = 0) and PyNcIs(d + 1, '__init__') and not PyHaBare(j) and
            not (Tokens[j + 1].Kind in [tkPlusEq, tkMinusEq, tkStarEq, tkSlashEq, tkModEq, tkTrueDivEq, tkAmpEq,
                                        tkPipeEq, tkXorEq, tkShlEq, tkShrEq, tkAtEq, tkPowEq]);
  { a method that __init__ calls above the store sees the object without it }
  if always then
    for k := PyHaClose(d + 3) + 1 to PyHaStart(j) - 1 do
      if PyOwnSame(k, j - 2) and (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind <> tkDot) then
        if (Tokens[k + 1].Kind = tkDot) and (Tokens[k + 3].Kind = tkLParen) or
           (Tokens[k + 1].Kind in [tkComma, tkRParen]) and (Tokens[k - 1].Kind in [tkComma, tkLParen]) and
           not (PyNcIs(k - 2, '__init__') or PyNcIs(k - 4, 'super')) then always := False;
  if always and PyHaHooked(c) then always := False;
  { `if x: self.n = 0` }
  if always and PyHaInline(j) then
  begin
    while not (Tokens[j - 1].Kind in [tkNewline, tkIndent, tkDedent, tkEOF]) do Dec(j);
    always := j = d;
  end;
  { `if x: return` in front of it }
  k := d;
  while always and (k < j) do
  begin
    if Tokens[k].Kind = tkExit then always := False;
    Inc(k);
  end;
end;

{ Do c or its bases always set the name at k? }
function PyHaAlways(c, k: Integer): Boolean;
var i, c2: Integer; always: Boolean;
begin
  Result := False;
  for i := 0 to PyAttrStoreCount - 1 do
    if PyOwnSame(PyAttrStoreTok[i], k) and PyHaIsSelf(PyAttrStoreTok[i], c2, always) then
      if always and ((c2 = c) or PyOwnIsBelow(c, c2, 0)) then
      begin
        Result := True;
        Exit;
      end;
end;

{ Does the attribute name at k (that of some store) need the flag? }
function PyHaNeeds(k: Integer; deleted: Boolean): Boolean;
var i, j, c, e: Integer; always, isAttr, some: Boolean;
begin
  Result := False;
  some := deleted;
  for c := 0 to PyOwnN - 1 do
  begin
    j := PyOwnBinds(c, k, isAttr);
    { `n: int` alone binds nothing, but in a dataclass or a NamedTuple }
    if (j >= 0) and (isAttr or (Tokens[j + 1].Kind <> tkColon) or
                     (Tokens[j - 1].Kind in [tkFunction, tkClass]) or PyOwnIsData(c) or
                     ((Tokens[PyOwnTok[c] + 2].Kind = tkLParen) and
                      (PyOwnClassAt(PyOwnTok[c] + 3, PyOwnMod[c]) < 0))) then Exit;
  end;
  for i := 0 to PyAttrStoreCount - 1 do
  begin
    j := PyAttrStoreTok[i];
    if not PyOwnSame(j, k) then Continue;
    if (PyHaRecv(j) = '') or not PyOwnStatement(j, e) then Exit;
    if PyHaIsSelf(j, c, always) then
    begin
      if not some then some := not PyHaAlways(c, k);
    end
    else if (Tokens[j - 3].Kind <> tkDot) and
            (PyNcIs(j - 2, 'cls') or PyHaImported(j - 2) or (PyOwnClassAt(j - 2, PyOwnModOf(j)) >= 0)) then Exit;
  end;
  Result := some;
end;

{ Token i starts the statement `del a.b.n`: then at is the name. }
function PyHaDel(i: Integer; out at: Integer): Boolean;
begin
  Result := False;
  if not PyNcIs(i, 'del') or (Tokens[i + 1].Kind <> tkIdent) or
     not (Tokens[i - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon, tkColon, tkEOF]) then Exit;
  at := i + 1;
  while (Tokens[at + 1].Kind = tkDot) and (Tokens[at + 2].Kind = tkIdent) do at := at + 2;
  Result := (at > i + 1) and (Tokens[at + 1].Kind in [tkNewline, tkSemicolon]);
end;

{ The first token of the statement around j }
function PyHaStart(j: Integer): Integer;
begin
  Result := j;
  while (Result > 0) and
        not (Tokens[Result - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon, tkEOF]) do
    Dec(Result);
end;

{ Can a check of the read at j stand in front of its statement, which starts at
  s? Not when the read may not happen. }
function PyHaPlain(s, j: Integer): Boolean;
var k, br: Integer;
begin
  Result := False;
  br := 0;
  if PyNcIs(s, 'elif') or PyNcIs(s, 'with') or PyNcIs(s, 'except') or
     (Tokens[s].Kind in [tkElse, tkWhile, tkFunction, tkClass, tkAt]) or
     (Tokens[s - 1].Kind = tkSemicolon) then Exit;
  k := s + 1;
  while not (Tokens[k].Kind in [tkNewline, tkSemicolon, tkEOF]) do
  begin
    if Tokens[k].Kind in [tkAnd, tkOr, tkIf, tkElse] then Exit;
    if PyNcIs(k, 'lambda') or PyNcIs(k, 'hasattr') or PyNcIs(k, 'getattr') then Exit;
    if PyNcIs(k, 'for') then Exit;
    if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
    else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
    else if (Tokens[k].Kind = tkColon) and (br = 0) and (k < j) then Exit;   { `if c: x = o.n` }
    Inc(k);
  end;
  Result := True;
end;

{ hasattr(o, "p") and getattr(o, "p", d) of a name that is a @property
  somewhere run the getter; an AttributeError it raises is the answer. }
procedure PyHasProps;
var idx, lo, hi, i, k, d, e, q, n: Integer; props: array of Integer;
begin
  n := 0;
  idx := 0;
  while PyPyRangeAt(idx, lo, hi) do
  begin
    for i := lo to hi - 5 do
      if (Tokens[i].Kind = tkAt) and PyNcIs(i + 1, 'property') and (Tokens[i + 2].Kind = tkNewline) then
      begin
        k := i + 3;
        while (Tokens[k].Kind = tkAt) do
        begin
          while not (Tokens[k].Kind in [tkNewline, tkEOF]) do Inc(k);
          Inc(k);
        end;
        if Tokens[k].Kind <> tkFunction then Continue;
        SetLength(props, n + 1);
        props[n] := k + 1;
        Inc(n);
      end;
    Inc(idx);
  end;
  if n = 0 then Exit;
  idx := 0;
  while PyPyRangeAt(idx, lo, hi) do
  begin
    for i := lo + 1 to hi - 5 do
      if (Tokens[i].Kind = tkIdent) and (Tokens[i].SLen = 7) and (Tokens[i + 1].Kind = tkLParen) and
         (PyNcIs(i, 'hasattr') or PyNcIs(i, 'getattr')) and not (Tokens[i - 1].Kind in [tkDot, tkFunction]) then
      begin
        e := PyHaClose(i + 2);
        d := 0;
        k := i + 2;
        while (k < e) and not ((d = 0) and (Tokens[k].Kind = tkComma)) do
        begin
          if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
          else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d);
          Inc(k);
        end;
        if (k >= e) or (Tokens[k + 1].Kind <> tkString) then Continue;
        { of a class it is the property itself }
        if (k = i + 3) and (Tokens[i + 2].Kind = tkIdent) then
        begin
          d := lo;
          while (d < hi) and not ((Tokens[d].Kind = tkClass) and PyOwnSame(d + 1, i + 2)) do Inc(d);
          if d < hi then Continue;
        end;
        for q := 0 to n - 1 do
          if PyOwnSame(props[q], k + 1) then
          begin
            if PyNcIs(i, 'hasattr') and (k + 2 = e) then PyNcSetName(i, 'pyhas_try')
            else if PyNcIs(i, 'getattr') and (Tokens[k + 2].Kind = tkComma) then PyNcSetName(i, 'pyget_try');
            Break;
          end;
      end;
    Inc(idx);
  end;
end;

{ `getattr(o, "n")` at x }
function PyHaIsGet(x: Integer): Boolean;
begin
  Result := False;
  if not PyNcIs(x, 'getattr') or (Tokens[x + 1].Kind <> tkLParen) or (Tokens[x + 2].Kind <> tkIdent) or
     (Tokens[x + 3].Kind <> tkComma) or (Tokens[x + 4].Kind <> tkString) or (Tokens[x + 5].Kind <> tkRParen) then Exit;
  if Tokens[x - 1].Kind in [tkDot, tkFunction] then Exit;
  if Tokens[x + 4].SLen = 0 then Exit;
  Result := True;
end;

{ check `getattr(o, "n")`, "n" at j }
procedure PyHaCheckGet(j: Integer; hooks, lazy: Boolean);
var ask: AnsiString;
begin
  if PyHaImported(j - 2) or (PyOwnClassAt(j - 2, PyOwnModOf(j - 2)) >= 0) then Exit;
  ask := PyLexTokText(j - 2) + ', "' + PyLexTokText(j) + '", ';
  if hooks then ask := ask + 'pyhas_flag(' + PyLexTokText(j - 2) + ', "' + PYHA_FLAG + PyLexTokText(j) + '")'
  else ask := ask + 'getattr(' + PyLexTokText(j - 2) + ', "' + PYHA_FLAG + PyLexTokText(j) + '", True)';
  if lazy then PyHaEdit(j - 4, 6, 'pyattr_lazy(' + PyLexTokText(j - 2) + ', "' + PyLexTokText(j) + '", x)', 0, -1)
  else PyHaEdit(j - 4, 6, 'pyattr_checked(' + ask + ', x)', 0, -1);
  PyHaEdit(j + 2, 3, '(x)', 0, -1);
end;

procedure PyHasLower;
var
  names, reads: array of Integer;       { a store of each name; the reads in a try }
  hooks: array of Integer;              { the classes with a __getattr__ and such: tokens, then classes; -1 any }
  nHooks: Integer;
  asDict: Boolean;                      { some object is read as a dict: __dict__, vars() }
  ownDict: Boolean;                     { ...outside the library }
  dels: array of Boolean;               { names[] is deleted somewhere, or lazy }
  lazy: array of Boolean;               { a __getattr__ may make it }
  hookGet: array of Boolean;            { hooks[] is a `def __getattr__` }
  nNames, nReads, i, j, k, q, e, idx, lo, hi, at, mainEnd, c, first, last: Integer;
  recv, nm: AnsiString; isGet, always: Boolean; b, v: TPyTokBuf;

  { the store of the name at token k (an attribute or a string), or -1 }
  function StoreOf(k: Integer): Integer;
  var q: Integer;
  begin
    Result := -1;
    for q := 0 to PyAttrStoreCount - 1 do
      if PyOwnSame(PyAttrStoreTok[q], k) then begin Result := PyAttrStoreTok[q]; Exit; end;
  end;

  { `setattr(o, "n", v)` as a statement: a store like o.n = v }
  function PlainSetattr(i: Integer): Boolean;
  begin
    Result := (Tokens[i - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon]) and
              (Tokens[i + 1].Kind = tkLParen) and (Tokens[i + 2].Kind = tkIdent) and (Tokens[i + 3].Kind = tkComma) and
              (Tokens[i + 4].Kind = tkString) and (Tokens[i + 5].Kind = tkComma) and
              (Tokens[PyHaClose(i + 2) + 1].Kind in [tkNewline, tkSemicolon]);
  end;

  { Can every store of a name be followed by a mark? PyUserSet2Call leaves the
    mark of an object with a __setattr__ to the store that this makes in the
    end. Not beside an object of argparse, which has hooks that are none of the
    program's. }
  function Apart: Boolean;
  var h: Integer;
  begin
    Result := True;
    for h := 0 to nHooks - 1 do
      if hooks[h] = -2 then Result := False;
  end;

  { For a name that is deleted, where the class may have a __delattr__ as well.
    Is every store and del of the name at k one of `self.n` in a class without a hook: one that
    has none, nor a base or a subclass that has }
  function ApartSelf(k: Integer): Boolean;
  var x, i, lo, hi, c, h: Integer; always: Boolean;
  begin
    { a __getattr__ is not in the way of a mark }
    Result := True;
    for h := 0 to nHooks - 1 do Result := Result and hookGet[h];
    if Result then Exit;
    x := 0;
    while PyPyRangeAt(x, lo, hi) do
    begin
      for i := lo + 1 to hi - 2 do
        if (Tokens[i].Kind = tkIdent) and PyOwnSame(i, k) then
        begin
          if Tokens[i - 1].Kind <> tkDot then Continue;   { `A(n=3)` }
          if not PyAttrStoredAt(i) and not (PyHaDel(PyHaStart(i), h) and (h = i)) then Continue;
          if not PyHaIsSelf(i, c, always) then Exit;
          for h := 0 to nHooks - 1 do
            if hookGet[h] then
            else if (hooks[h] = -1) or (hooks[h] = c) or PyOwnIsBelow(c, hooks[h], 0) or
               PyOwnIsBelow(hooks[h], c, 0) then Exit;
        end;
      Inc(x);
    end;
    Result := True;
  end;

  function Listed(k: Integer): Boolean;
  var q: Integer;
  begin
    Result := False;
    for q := 0 to nNames - 1 do
      if PyOwnSame(names[q], k) then begin Result := True; Exit; end;
  end;

  function Deleted(k: Integer): Boolean;
  var q: Integer;
  begin
    Result := False;
    for q := 0 to nNames - 1 do
      if PyOwnSame(names[q], k) then begin Result := dels[q]; Exit; end;
  end;

  function IsLazy(k: Integer): Boolean;
  var q: Integer;
  begin
    Result := False;
    for q := 0 to nNames - 1 do
      if PyOwnSame(names[q], k) then begin Result := lazy[q]; Exit; end;
  end;

  { `hasattr(f(x), "n")`: the receiver is to be evaluated once, so pylib looks }
  procedure AskOther(i: Integer);
  var e, k, d: Integer;
  begin
    if (Tokens[i + 1].Kind <> tkLParen) or (Tokens[i - 1].Kind in [tkDot, tkFunction]) then Exit;
    e := PyHaClose(i + 2);
    d := 0;
    for k := i + 2 to e - 2 do
      if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
      else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
      else if (d = 0) and (Tokens[k].Kind = tkComma) then
      begin
        if Tokens[k + 1].Kind <> tkString then Exit;
        if not Listed(k + 1) then Exit;
        if PyNcIs(i, 'hasattr') and (k + 2 = e) then PyNcSetName(i, 'pyhas_marked')
        else if PyNcIs(i, 'getattr') and (Tokens[k + 2].Kind = tkComma) then PyNcSetName(i, 'pyget_marked');
        Exit;
      end;
  end;

  { Is the name at k deleted from an object that is read as a dict, where the order
    shows, or kept on a def? del itself does those. }
  function Elsewhere(k: Integer): Boolean;
  var x, y, i, j, lo, hi, l2, h2, at, c: Integer; always: Boolean;
  begin
    Result := False;
    x := 0;
    while PyPyRangeAt(x, lo, hi) do
    begin
      for i := lo + 1 to hi - 2 do
        if (Tokens[i].Kind = tkIdent) and (Tokens[i - 1].Kind = tkDot) and PyOwnSame(i, k) and
           (Tokens[i + 1].Kind in [tkNewline, tkSemicolon]) then
          if PyHaDel(PyHaStart(i), at) and (at = i) then
          begin
            Result := asDict and not PyHaIsSelf(i, c, always);
            { a field of a class: del has no way to take that out }
            if Result then
              for j := 0 to PyAttrStoreCount - 1 do
                if PyOwnSame(PyAttrStoreTok[j], k) then
                  if PyHaIsSelf(PyAttrStoreTok[j], c, always) then Result := False;
            y := 0;
            if (Tokens[i - 2].Kind = tkIdent) and (Tokens[i - 3].Kind <> tkDot) then
              while not Result and PyPyRangeAt(y, l2, h2) do
              begin
                for j := l2 to h2 - 2 do
                  if (Tokens[j].Kind = tkFunction) and PyOwnSame(j + 1, i - 2) then Result := True;
                Inc(y);
              end;
            if Result then Exit;
          end;
      Inc(x);
    end;
  end;

  procedure Ask(k: Integer; deleted: Boolean);
  var s: Integer;
  begin
    if Listed(k) then Exit;
    if Elsewhere(k) then Exit;
    s := StoreOf(k);
    if s < 0 then Exit;
    if not PyHaNeeds(s, deleted) then Exit;
    if nHooks > 0 then
    begin
      if not Apart then Exit;
      if deleted then
        if not ApartSelf(s) then Exit;
    end;
    if nNames > High(names) then
    begin
      SetLength(names, nNames * 2 + 16);
      SetLength(dels, nNames * 2 + 16);
      SetLength(lazy, nNames * 2 + 16);
    end;
    names[nNames] := s;
    dels[nNames] := deleted;
    lazy[nNames] := False;
    Inc(nNames);
  end;

  { the store at j: does a __getattr__ of its class, or of one below, answer
    where it has not happened? }
  procedure AskLazy(j: Integer);
  var c, h, q: Integer; always: Boolean;
  begin
    if not PyHaIsSelf(j, c, always) or always then Exit;
    for h := 0 to nHooks - 1 do
      if hookGet[h] and (hooks[h] >= 0) then
        if (hooks[h] = c) or PyOwnIsBelow(c, hooks[h], 0) or PyOwnIsBelow(hooks[h], c, 0) then
        begin
          Ask(j, False);
          for q := 0 to nNames - 1 do
            if PyOwnSame(names[q], j) then
            begin
              dels[q] := True;
              lazy[q] := True;
            end;
          Exit;
        end;
  end;

  { the reads `o.n` in the try suite at t }
  procedure TryReads(t: Integer);
  var x, e: Integer; caught: Boolean;
  begin
    e := PyNcEnd(t);
    if e < 0 then Exit;
    caught := False;
    x := e;
    while PyNcIs(x, 'except') or (Tokens[x].Kind = tkExcept) do
    begin
      while not (Tokens[x].Kind in [tkColon, tkNewline, tkEOF]) do
      begin
        if PyNcIs(x, 'AttributeError') then caught := True;
        Inc(x);
      end;
      while (x > e) and not (PyNcIs(x, 'except') or (Tokens[x].Kind = tkExcept)) do Dec(x);
      x := PyNcEnd(x);
      if x < 0 then Break;
    end;
    if not caught then Exit;
    for x := t + 1 to e - 1 do
      if (Tokens[x].Kind = tkIdent) and (Tokens[x - 1].Kind = tkDot) and
         not PyAttrStoredAt(x) and (PyHaRecv(x) <> '') and (StoreOf(x) >= 0) then
      begin
        if nReads > High(reads) then SetLength(reads, nReads * 2 + 16);
        reads[nReads] := x;
        Inc(nReads);
      end
      else if PyHaIsGet(x) and (StoreOf(x + 4) >= 0) then
      begin
        if nReads > High(reads) then SetLength(reads, nReads * 2 + 16);
        reads[nReads] := x + 4;
        Inc(nReads);
      end;
  end;

  { check the read of the attribute at j }
  procedure CheckRead(j: Integer);
  var q, k: Integer; recv, ask: AnsiString;
  begin
    recv := PyHaRecv(j);
    if (recv = '') or PyHaBare(j) then Exit;
    q := j - 2;
    while Tokens[q - 1].Kind = tkDot do q := q - 2;
    if PyHaImported(q) or (PyOwnClassAt(q, PyOwnModOf(q)) >= 0) then Exit;
    { past the hook of an object that has one }
    if nHooks > 0 then ask := '", pyhas_flag(' + recv + ', "' + PYHA_FLAG + PyLexTokText(j) + '")'
    else ask := '", getattr(' + recv + ', "' + PYHA_FLAG + PyLexTokText(j) + '", True)';
    ask := '(' + recv + ', "' + PyLexTokText(j) + ask;
    k := PyHaStart(j);
    if IsLazy(j) then
    begin
      PyHaEdit(q, 6, 'pyattr_lazy(' + recv + ', "' + PyLexTokText(j) + '", x)', 0, -1);
      PyHaEdit(j + 1, 3, '(x)', 0, -1);
    end
    else if PyHaPlain(k, j) then PyHaEdit(k, 1, 'pyattr_check' + ask + ')', 0, -1)
    else
    begin
      PyHaEdit(q, 6, 'pyattr_checked' + ask + ', x)', 0, -1);
      PyHaEdit(j + 1, 3, '(x)', 0, -1);
    end;
  end;

  { `o.n += v` at i reads it first }
  procedure CheckAug(i: Integer);
  var recv, nm: AnsiString; q: Integer;
  begin
    if not (Tokens[i + 1].Kind in [tkPlusEq, tkMinusEq, tkStarEq, tkSlashEq, tkModEq, tkTrueDivEq, tkAmpEq,
                                   tkPipeEq, tkXorEq, tkShlEq, tkShrEq, tkAtEq, tkPowEq]) then Exit;
    recv := PyHaRecv(i);
    if recv = '' then Exit;
    q := i - 2;
    while Tokens[q - 1].Kind = tkDot do q := q - 2;
    if PyHaImported(q) or (PyOwnClassAt(q, PyOwnModOf(q)) >= 0) then Exit;
    nm := PyLexTokText(i);
    if IsLazy(i) then
      PyHaEdit(q, 1, recv + '.' + nm + ' = pyattr_lazy(' + recv + ', "' + nm + '", ' + recv + '.' + nm + '); ' +
               recv + '.' + PYHA_FLAG + nm + ' = True', 0, -1)
    else
      PyHaEdit(q, 1, 'pyattr_check(' + recv + ', "' + nm + '", pyhas_flag(' + recv + ', "' + PYHA_FLAG + nm + '"))', 0, -1);
  end;

begin
  PyHasProps;
  PyIndexAttrStores;
  if PyAttrStoreCount = 0 then Exit;
  nNames := 0;
  nReads := 0;
  nHooks := 0;
  asDict := False;
  ownDict := False;
  PyHaN := 0;
  { does anything ask? }
  idx := 0;
  q := 0;
  while PyPyRangeAt(idx, lo, hi) do
  begin
    for i := lo to hi - 4 do
      if (Tokens[i].Kind = tkIdent) and (Tokens[i].SLen = 7) then
      begin
        if PyHaAsk(i, at, recv, isGet) then Inc(q)
        else if not ownDict then
        begin
          if PyHaAskAny(i) and (Pos('/mimic_', PasSrcOfTok(i)) = 0) then
          begin
            ownDict := True;
            Inc(q);
          end;
        end;
      end
      { `super().__getattr__(name)` only asks }
      else if PyNcIs(i, '__getattr__') and (Tokens[i - 1].Kind = tkDot) and (Tokens[i + 1].Kind = tkLParen) and
              (Tokens[i - 2].Kind = tkRParen) and (Tokens[i - 3].Kind = tkLParen) and PyNcIs(i - 4, 'super') then
      else if PyNcIs(i, '__setattr__') or PyNcIs(i, '__getattr__') then
      begin
        SetLength(hooks, nHooks + 1);
        SetLength(hookGet, nHooks + 1);
        hookGet[nHooks] := False;
        hooks[nHooks] := i;
        if (Tokens[i - 1].Kind = tkFunction) and PyNcIs(i, '__getattr__') then
        begin
          hookGet[nHooks] := True;
          Inc(q);
        end;
        Inc(nHooks);
      end
      else if PyNcIs(i, 'parse_args') or PyNcIs(i, 'parse_known_args') or PyNcIs(i, 'Namespace') then
      begin
        { an object of argparse has hooks, and is of no class here }
        SetLength(hooks, nHooks + 1);
        SetLength(hookGet, nHooks + 1);
        hookGet[nHooks] := False;
        hooks[nHooks] := -2;
        Inc(nHooks);
      end
      else if PyNcIs(i, '__dict__') or (PyNcIs(i, 'vars') and (Tokens[i + 1].Kind = tkLParen)) then
      begin
        asDict := True;
        if not ownDict and (Pos('/mimic_', PasSrcOfTok(i)) = 0) then
        begin
          ownDict := True;
          Inc(q);
        end;
      end
      else if PyHaDel(i, at) or
              ((PyNcIs(i, 'try') or (Tokens[i].Kind = tkTry)) and (Tokens[i + 1].Kind = tkColon)) then Inc(q);
    Inc(idx);
  end;
  if q = 0 then Exit;
  PyOwnScan;
  for i := 0 to nHooks - 1 do
  begin
    j := hooks[i];
    if j < 0 then Continue;
    c := PyHaClassOf(j);
    { `object.__setattr__(self, k, v)` and `super().__setattr__(k, v)` are about self too }
    if (PyNcIs(j - 2, 'object') and PyNcIs(j + 2, 'self') and (Tokens[j + 3].Kind = tkComma)) or
       ((Tokens[j - 1].Kind = tkDot) and (Tokens[j - 2].Kind = tkRParen) and (Tokens[j - 3].Kind = tkLParen) and
        PyNcIs(j - 4, 'super')) then
    else if (Tokens[j - 1].Kind <> tkFunction) and not PyHaIsSelf(j, c, always) then c := -1;
    hooks[i] := c;
  end;
  idx := 0;
  while PyPyRangeAt(idx, lo, hi) do
  begin
    for i := lo to hi - 4 do
      if PyHaDel(i, at) then Ask(at, True);
    Inc(idx);
  end;
  idx := 0;
  while PyPyRangeAt(idx, lo, hi) do
  begin
    for i := lo to hi - 4 do
      if PyHaAsk(i, at, recv, isGet) then Ask(at, False)
      else if (PyNcIs(i, 'try') or (Tokens[i].Kind = tkTry)) and (Tokens[i + 1].Kind = tkColon) then
        TryReads(i);
    Inc(idx);
  end;
  for i := 0 to nReads - 1 do Ask(reads[i], False);
  if nHooks > 0 then
    for i := 0 to PyAttrStoreCount - 1 do AskLazy(PyAttrStoreTok[i]);
  if ownDict then
    for i := 0 to PyAttrStoreCount - 1 do
    begin
      j := PyAttrStoreTok[i];
      if (StoreOf(j) = j) and (Pos('/mimic_', PasSrcOfTok(j)) = 0) then Ask(j, False);
    end;
  if nNames = 0 then Exit;
  if PyAttrStoreSetattr then
  begin
    idx := 0;
    while PyPyRangeAt(idx, lo, hi) do
    begin
      for i := lo to hi - 4 do
        if PyNcIs(i, 'setattr') then
          for j := i + 2 to PyHaClose(i + 2) do
            if (Tokens[j].Kind = tkString) and (Tokens[j - 1].Kind = tkComma) and (Tokens[j + 1].Kind = tkComma) and
               not PlainSetattr(i) then
              for q := nNames - 1 downto 0 do
                if PyOwnSame(names[q], j) then
                begin
                  names[q] := names[nNames - 1];
                  dels[q] := dels[nNames - 1];
                  lazy[q] := lazy[nNames - 1];
                  Dec(nNames);
                end;
      Inc(idx);
    end;
  end;
  { the edits; at one place the check of a read comes first, a mark last }
  for i := 0 to nReads - 1 do
    if Listed(reads[i]) and not Deleted(reads[i]) then
      if Tokens[reads[i]].Kind <> tkString then CheckRead(reads[i])
      else PyHaCheckGet(reads[i], nHooks > 0, IsLazy(reads[i]));
  idx := 0;
  while PyPyRangeAt(idx, lo, hi) do
  begin
    for i := lo + 1 to hi - 2 do
      if PyHaDel(i, at) then
      begin
        if Listed(at) then
        begin
          recv := PyHaRecv(at);
          nm := PyLexTokText(at);
          PyHaEdit(i + 1, 5, 'pyattr_check(' + recv + ', "' + nm + '", getattr(' + recv + ', "' +
                   PYHA_FLAG + nm + '", True)); x', 0, -1);
          { a `del` does not go by __setattr__ }
          if PyHaHookStores(at) then
            PyHaEdit(at + 1, 4, 'x; object.__setattr__(' + recv + ', "' + nm + '", None); ' + recv + '.' + PYHA_FLAG + nm + ' = False', 0, -1)
          else
            PyHaEdit(at + 1, 4, 'x = None; ' + recv + '.' + PYHA_FLAG + nm + ' = False', 0, -1);
        end;
      end
      else if (Tokens[i].Kind = tkIdent) and (Tokens[i - 1].Kind = tkDot) then
        if Deleted(i) and PyAttrStoredAt(i) then CheckAug(i)
        else if Deleted(i) then
        begin
          q := i;
          while Tokens[q - 1].Kind = tkDot do q := q - 2;
          if not (PyHaDel(q - 1, at) and (at = i)) then CheckRead(i);
        end
        else
      else if PyHaIsGet(i) and Deleted(i + 4) then PyHaCheckGet(i + 4, nHooks > 0, IsLazy(i + 4));
    Inc(idx);
  end;
  idx := 0;
  while PyPyRangeAt(idx, lo, hi) do
  begin
    for i := lo to hi - 4 do
      if PyHaAsk(i, at, recv, isGet) then
        if Listed(at) and not PyHaImported(i + 2) then
        begin
          { past the hook of an object that has one }
          if nHooks > 0 then nm := 'pyhas_flag(' + recv + ', "' + PYHA_FLAG + GetTokenStr(at) + '")'
          else nm := 'getattr(' + recv + ', "' + PYHA_FLAG + GetTokenStr(at) + '", True)';
          e := PyHaClose(i + 2);
          if IsLazy(at) then
          begin
            if isGet then PyNcSetName(i, 'pyget_lazy') else PyNcSetName(i, 'pyhas_lazy');
            Continue;
          end;
          PyHaEdit(i, 2, '(x)', 0, -1);
          if isGet then PyHaEdit(e + 1, 3, '(x if ' + nm + ' else (__v__))', at + 2, e - 1)
          else PyHaEdit(e + 1, 3, '(x and not not ' + nm + ')', 0, -1);   { an unset mark is None on an untyped value }
        end
        else
      else if (Tokens[i].Kind = tkIdent) and (Tokens[i].SLen = 7) and (PyNcIs(i, 'hasattr') or PyNcIs(i, 'getattr')) then
        AskOther(i);
    Inc(idx);
  end;
  for i := 0 to PyAttrStoreCount - 1 do
  begin
    j := PyAttrStoreTok[i];
    if Listed(j) and (Tokens[j + 1].Kind in [tkAssign, tkComma, tkRParen, tkColon]) and not PyHaBare(j) then
      if PyOwnStatement(j, e) then
        PyHaEdit(e, 0, PyHaRecv(j) + '.' + PYHA_FLAG + PyLexTokText(j) + ' = True', 0, -1);
  end;
  if PyAttrStoreSetattr then
  begin
    idx := 0;
    while PyPyRangeAt(idx, lo, hi) do
    begin
      for i := lo + 1 to hi - 6 do
        if PyNcIs(i, 'setattr') and PlainSetattr(i) then
          if Listed(i + 4) then
            PyHaEdit(PyHaClose(i + 2) + 1, 0, PyLexTokText(i + 2) + '.' + PYHA_FLAG + PyLexTokText(i + 4) + ' = True', 0, -1);
      Inc(idx);
    end;
  end;
  mainEnd := PyLexedRangeEnd(0);
  for i := PyHaN - 1 downto 0 do
  begin
    c := Tokens[PyHaAt[i]].Line;
    if PyHaKind[i] = 0 then nm := 'x; ' + PyHaText[i]
    else if PyHaKind[i] = 1 then nm := PyHaText[i] + '; x'
    else nm := PyHaText[i];
    PyLexSnippet(nm + #10, c, b);
    while (b.N > 0) and (b.T[b.N - 1].Kind in [tkNewline, tkIndent, tkDedent]) do Dec(b.N);
    first := 0;
    last := b.N - 1;
    case PyHaKind[i] of
      0, 4: first := 1;
      5:
        begin
          first := 1;
          Dec(last);
          Tokens[PyHaAt[i] - 1] := b.T[0];
        end;
      6: last := b.N - 3;
      1: Dec(last);
      2: last := 0;
      3: first := 2;
    end;
    PyTbInit(v);
    if PyHaInline(PyHaAt[i]) then
      for j := first to last do
        if b.T[j].Kind = tkNewline then b.T[j].Kind := tkSemicolon;
    for j := first to last do
      if (PyHaCopyHi[i] >= PyHaCopyLo[i]) and (b.T[j].Kind = tkIdent) and
              (b.T[j].SLen = 5) and (TokChars[b.T[j].SOffset + 2] = 'v') and
              (TokChars[b.T[j].SOffset] = '_') and (TokChars[b.T[j].SOffset + 4] = '_') then
        for q := PyHaCopyLo[i] to PyHaCopyHi[i] do PyTbTok(v, Tokens[q])
      else PyTbTok(v, b.T[j]);
    PyTbInsert(PyHaAt[i], v);
  end;
  { a read whose name is known at run time only looks for the mark as well }
  PyHasMarks := True;
  Inc(MainProgramTokCount, PyLexedRangeEnd(0) - mainEnd);
  if PxxDbgEnabled('n.hasattr') then
    for i := 0 to nNames - 1 do WriteLn('PXXDBG n.hasattr ', PyLexTokText(names[i]), ' hooks=', nHooks, ' edits=', PyHaN);
end;
