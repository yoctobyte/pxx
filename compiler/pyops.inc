{ `cls.__eq__ = f`, `setattr(cls, "__init__", f)` in a def that is given a class
  of the program: a decorator `@f`, a call `patch(K, ..)`. An operator that K has
  itself, and its constructor, are bound when compiling, so the store changed
  nothing. K's def becomes `_pxxown_K__eq__` and its place is taken by one that
  asks what was stored on K (pyop_slot). One that K has not is found when the
  program runs (PyDynDunderHook). Before anything is parsed, over all files. }

const
  MAX_PYOPS = 256;
var
  PyOpsFn, PyOpsNames: array[0..MAX_PYOPS - 1] of AnsiString;   { a def, the names it stores on a class it is given }
  PyOpsN: Integer = 0;

function PyOpsAdd(const fn, w: AnsiString): Boolean;
var i: Integer;
begin
  Result := False;
  if (fn = '') or (w <> '__init__') and (PySubOpParams(w) = '-') then Exit;
  i := 0;
  while (i < PyOpsN) and (PyOpsFn[i] <> fn) do Inc(i);
  if i = PyOpsN then
  begin
    if i = MAX_PYOPS then Exit;
    PyOpsFn[i] := fn;
    PyOpsNames[i] := ':';
    Inc(PyOpsN);
  end;
  if Pos(':' + w + ':', PyOpsNames[i]) > 0 then Exit;
  PyOpsNames[i] := PyOpsNames[i] + w + ':';
  { its answer is the value of the comparison }
  if Pos(':' + w + ':', ':__eq__:__ne__:__lt__:__le__:__gt__:__ge__:') > 0 then PyCmpObjSeen := True;
  Result := True;
end;

function PyOpsOf(const fn: AnsiString): AnsiString;
var i: Integer;
begin
  Result := '';
  for i := 0 to PyOpsN - 1 do if PyOpsFn[i] = fn then Result := PyOpsNames[i];
end;

{ The def whose parameter p the token at i is in, from inside outwards; -1. }
function PyOpsParamDef(i, lo: Integer; const p: AnsiString): Integer;
begin
  Result := PySubDefAround(i, lo);
  while (Result >= 0) and not PySubHasParam(Result, p) do Result := PySubDefAround(Result, lo);
end;

{ names to the def at f, and to the one around it: `def deco(..): def w(cls): ..` }
function PyOpsGive(f, lo: Integer; names: AnsiString): Boolean;
var w: AnsiString; g: Integer;
begin
  Result := False;
  g := PySubDefAround(f, lo);
  names := Copy(names, 2, Length(names));
  while Pos(':', names) > 0 do
  begin
    w := Copy(names, 1, Pos(':', names) - 1);
    names := Copy(names, Pos(':', names) + 1, Length(names));
    if PyOpsAdd(PyLexTokText(f + 1), w) then Result := True;
    if g >= 0 then if PyOpsAdd(PyLexTokText(g + 1), w) then Result := True;
  end;
end;

procedure PyOpsStores;
var idx, lo, hi, i, k, f, round: Integer; w, p: AnsiString; more: Boolean;
begin
  PyOpsN := 0;
  idx := 0;
  while PyPyRangeAt(idx, lo, hi) do
  begin
    if Pos('lib/rtl', PyPyRangeFile(idx)) = 0 then
      for i := lo + 1 to hi - 6 do
        if Tokens[i].Kind = tkIdent then
          if (Tokens[i + 1].Kind = tkDot) and (Tokens[i + 2].Kind = tkIdent) and (Tokens[i + 3].Kind = tkAssign) and
             (Tokens[i - 1].Kind <> tkDot) then
          begin
            w := PyLexTokText(i + 2);
            if (Copy(w, 1, 2) <> '__') or PyNcIs(i, 'self') then Continue;
            f := PyOpsParamDef(i, lo, PyLexTokText(i));
            if f >= 0 then PyOpsGive(f, lo, ':' + w + ':');
          end
          else if (Tokens[i + 1].Kind = tkLParen) and PyNcIs(i, 'setattr') and (Tokens[i + 2].Kind = tkIdent) and
                  (Tokens[i + 3].Kind = tkComma) and (Tokens[i - 1].Kind <> tkDot) and not PyNcIs(i + 2, 'self') then
          begin
            f := PyOpsParamDef(i, lo, PyLexTokText(i + 2));
            if f < 0 then Continue;
            if (Tokens[i + 4].Kind = tkString) and (Tokens[i + 5].Kind = tkComma) then
              PyOpsGive(f, lo, ':' + PyLexTokText(i + 4) + ':')
            else
              { a computed name: any that the def spells }
              for k := f to PyNcEnd(f) - 1 do
                if Tokens[k].Kind = tkString then
                begin
                  w := PyLexTokText(k);
                  if Copy(w, 1, 2) = '__' then PyOpsGive(f, lo, ':' + w + ':');
                end;
          end;
    Inc(idx);
  end;
  if PyOpsN = 0 then Exit;
  { a def that hands its parameter on to one of those }
  round := 0;
  repeat
    more := False;
    Inc(round);
    idx := 0;
    while PyPyRangeAt(idx, lo, hi) do
    begin
      if Pos('lib/rtl', PyPyRangeFile(idx)) = 0 then
        for i := lo + 1 to hi - 4 do
          if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkLParen) and (Tokens[i + 2].Kind = tkIdent) and
             (Tokens[i + 3].Kind in [tkComma, tkRParen]) and (Tokens[i - 1].Kind <> tkFunction) then
          begin
            p := PyOpsOf(PyLexTokText(i));
            if p = '' then Continue;
            f := PyOpsParamDef(i, lo, PyLexTokText(i + 2));
            if f >= 0 then if PyOpsGive(f, lo, p) then more := True;
          end;
      Inc(idx);
    end;
  until not more or (round > 5);
end;

{ The method w of the class at token c (named cn, in the file at lo) asks what is
  stored. False: nothing done. }
function PyOpsIndirect(c, lo: Integer; const cn, w: AnsiString): Boolean;
var own, e, q, hi, idx, a, first: Integer; par, pass, t: AnsiString; b: TPyTokBuf; far: Boolean;
begin
  Result := False;
  if PySubBody(c) < 0 then Exit;
  e := PyNcEnd(c);
  if (e <= 0) or (Tokens[e - 1].Kind <> tkDedent) then Exit;
  own := -1;
  for q := c to e - 2 do
  begin
    if PyNcIs(q, '_pxxown_' + cn + w) or PyNcIs(q, 'pyop_slot') and PyNcIs(q + 2, cn) and (PyLexTokText(q + 4) = w) then Exit;
    if PyNcIs(q, w) and ((Tokens[q - 1].Kind = tkFunction) or (Tokens[q + 1].Kind = tkAssign) and (Tokens[q - 1].Kind <> tkDot)) then
      if (own < 0) and (Tokens[q - 1].Kind = tkFunction) and (PySubOwnDef(c, w, lo) = q - 1) then own := q
      else Exit;
  end;
  if (own < 0) and (w <> '__init__') then
  begin
    { the run time finds the others that the class has not (PyDynDunderHook) }
    if Pos(':' + w + ':', ':__iter__:__next__:__contains__:__getitem__:__setitem__:__delitem__:__enter__:__exit__:' +
                          '__reversed__:__neg__:__pos__:__invert__:__hash__:__getattr__:__setattr__:') = 0 then Exit;
    far := False;
    if PySubChainDef(c, w, lo, 0, far) or far then Exit;
  end;
  par := PySubOpParams(w);
  pass := Copy(par, 3, Length(par));
  t := 'def ' + w + '(self' + par + '):' + #10 + '    _pxxf = pyop_slot(' + cn + ', "' + w + '")' + #10;
  if w = '__init__' then
  begin
    t := t + '    if _pxxf is not None:' + #10 + '        _pxxf(self' + par + ')' + #10 + '    else:' + #10;
    if own >= 0 then t := t + '        self._pxxown_' + cn + w + '(' + pass + ')' + #10
    else if Tokens[c + 2].Kind = tkLParen then t := t + '        super().__init__(' + pass + ')' + #10
    else t := t + '        if a or k: raise TypeError("' + cn + '() takes no arguments")' + #10;
  end
  else
  begin
    if own < 0 then t := t + '    if _pxxf is None: ' + PySubOpNone(cn, w) + #10
    else t := t + '    if _pxxf is None: return self._pxxown_' + cn + w + '(' + pass + ')' + #10;
    if par = ', a' then
      t := t + '    r = _pxxf(self, a)' + #10 + '    if r is NotImplemented: return NotImplemented' + #10 + '    return r' + #10
    else t := t + '    return _pxxf(self' + par + ')' + #10;
  end;
  if own >= 0 then PyNcSetName(own, '_pxxown_' + cn + w);
  PySubSnippet(t, Tokens[c].Line, b);
  while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
  PyTbInsert(e - 1, b);
  { `old = K.__init__` in the file: what it is at that time }
  hi := lo;
  idx := 0;
  while PyPyRangeAt(idx, a, q) do
  begin
    if a = lo then hi := q;
    Inc(idx);
  end;
  { ..and the variable PySubLateOps made for `K.__init__ = f`: a store on K now }
  e := PyNcEnd(c);
  first := -1;
  for q := c to e do if PyNcIs(q, '_pxxwas_' + cn + w) then first := e;
  while (first >= 0) and (first < hi) and not (PyNcIs(first, '_pxxlo_' + cn + w) and (Tokens[first + 1].Kind = tkAssign)) do Inc(first);
  for q := hi - 2 downto lo + 1 do
    if ((q < c) or (q >= e)) and PyNcIs(q, '_pxxlo_' + cn + w) then
      if (Tokens[q + 1].Kind = tkAssign) and PyNcLineStart(q, lo) then
      begin
        { the first one holds the class's own }
        if q = first then Continue;
        PyTbInit(b);
        PyTbAdd(b, tkDot, '', Tokens[q].Line);
        PyTbAdd(b, tkIdent, w, Tokens[q].Line);
        PyNcSetName(q, cn);
        PyTbInsert(q + 1, b);
        hi := hi + 2;
      end
      else
      begin
        PyLexSnippet('x = pydynattr_get_v(' + cn + ', "' + w + '")' + #10, Tokens[q].Line, b);
        for a := 0 to 5 do b.T[a] := b.T[a + 2];
        b.N := 6;
        RemoveTokens(q, 1);
        PyTbInsert(q, b);
        hi := hi + 5;
      end;
  for q := hi - 4 downto lo + 1 do
    if PyNcIs(q, cn) and (Tokens[q - 1].Kind <> tkDot) and (Tokens[q + 1].Kind = tkDot) and PyNcIs(q + 2, w) and
       not (Tokens[q + 3].Kind in [tkLParen, tkAssign]) then
    begin
      PyLexSnippet('x = pydynattr_get_v(' + cn + ', "' + w + '")' + #10, Tokens[q].Line, b);
      for a := 0 to 5 do b.T[a] := b.T[a + 2];
      b.N := 6;
      RemoveTokens(q, 3);
      PyTbInsert(q, b);
    end;
  Result := True;
end;

procedure PyOpsLower;
var idx, lo, hi, i, k, d, c, mainEnd, rounds: Integer; names, w: AnsiString; done: Boolean;

  { give the class that token k names the names }
  function Give(k: Integer; names: AnsiString): Boolean;
  var c, m, n: Integer; w: AnsiString;
  begin
    Result := False;
    n := PyOwnClassAt(k, lo);
    if n < 0 then Exit;
    c := PyOwnTok[n];
    m := PyOwnMod[n];
    if PySubOuter(c, m) >= 0 then Exit;
    names := Copy(names, 2, Length(names));
    while (Pos(':', names) > 0) and not Result do
    begin
      w := Copy(names, 1, Pos(':', names) - 1);
      names := Copy(names, Pos(':', names) + 1, Length(names));
      Result := PyOpsIndirect(c, m, PyLexTokText(c + 1), w);
    end;
  end;

begin
  PyOpsStores;
  if PyOpsN = 0 then Exit;
  mainEnd := PyLexedRangeEnd(0);
  rounds := 0;
  repeat
    done := True;
    PyOwnScan;
    idx := 0;
    while done and PyPyRangeAt(idx, lo, hi) do
    begin
      i := lo + 1;
      while done and (i < hi - 3) do
      begin
        if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkLParen) and (Tokens[i - 1].Kind <> tkFunction) then
        begin
          names := PyOpsOf(PyLexTokText(i));
          k := i + 1;
          while (names <> '') and done and (Tokens[k].Kind = tkLParen) do
          begin
            c := PySubClose(k);
            if c < 0 then Break;
            d := k + 1;
            while done and (d < c) do
            begin
              if (Tokens[d].Kind = tkIdent) and (Tokens[d - 1].Kind in [tkLParen, tkComma]) and
                 (Tokens[d + 1].Kind in [tkComma, tkRParen]) then
                if Give(d, names) then done := False;
              Inc(d);
            end;
            k := c + 1;                    { `deco(..)(K)` }
          end;
        end;
        Inc(i);
      end;
      Inc(idx);
    end;
    Inc(rounds);
  until done or (rounds > 2000);
  Inc(MainProgramTokCount, PyLexedRangeEnd(0) - mainEnd);
end;
