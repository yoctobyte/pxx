{ async def, await, async for and async with, written as the generators they are.

      async def f(a, b=1):          def f(a, b=1):
          x = await g(a)                return _pxxcr_new(_pxxad_7_f(a, b), "f", "f")
          return x            ->    def _pxxad_7_f(a, b):
                                        if False: yield
                                        x = (yield from _pxxcr_aw(g(a)))
                                        return x

  The names _pxxcr_* are lib/rtl/mimic__pxxcoro.py's: the coroutine object, the
  async generator, and what an `async for` and an `async with` hold. A
  comprehension with an await or an `async for` in it is a def of its own. }

{ The first token at or behind k that is in no group and is the word w; -1 }
function PySubBareWord(k, stop: Integer; const w: AnsiString): Integer;
var d: Integer;
begin
  Result := -1;
  d := 0;
  while k < stop do
  begin
    if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
    else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
    else if (d = 0) and PyNcIs(k, w) then begin Result := k; Exit; end;
    Inc(k);
  end;
end;

{ The colon that ends the head at p }
function PySubHeadColon(p: Integer): Integer;
begin
  Result := PySubItemEnd(p + 1, TokCount);
  while (Tokens[Result].Kind in [tkComma, tkAssign]) do Result := PySubItemEnd(Result + 1, TokCount);
  if Tokens[Result].Kind <> tkColon then Result := -1;
end;

{ `async def`: the marks _pxxad_ and _pxxag_ (it yields) in the name tell the
  rest of the pass what the def was. }
procedure PyAsyncMark(lo: Integer);
var i, k: Integer; w: AnsiString;
begin
  i := TokCount - 3;
  while i > lo do
  begin
    Dec(i);
    if not PyNcIs(i, 'async') or (Tokens[i + 1].Kind <> tkFunction) then Continue;
    RemoveTokens(i, 1);
    if PySubOpenSuite(i) >= 0 then ;
    w := PyLexTokText(i + 1);
    Inc(PySubTmpNo);
    if PySubIsGen(i) then w := '_pxxag_' + AIntToStr(PySubTmpNo) + '_' + w
    else w := '_pxxad_' + AIntToStr(PySubTmpNo) + '_' + w;
    PyNcSetName(i + 1, w);
    { the result annotation is the coroutine's }
    k := PySubClose(i + 2) + 1;
    if Tokens[k].Kind <> tkColon then RemoveTokens(k, PySubHeadColon(i) - k);
  end;
end;

function PyAsyncIn(i, lo: Integer; const mark: AnsiString): Boolean;
var d: Integer;
begin
  d := PySubDefAround(i, lo);
  Result := (d >= 0) and (Copy(PyLexTokText(d + 1), 1, 7) = mark);
end;

function PyAsyncAround(i, lo: Integer): Boolean;
var d: Integer; w: AnsiString;
begin
  Result := False;
  d := PySubDefAround(i, lo);
  if d < 0 then Exit;
  w := Copy(PyLexTokText(d + 1), 1, 7);
  Result := (w = '_pxxad_') or (w = '_pxxag_') or (w = '_pxxac_') or (w = '_pxxaq_');
end;

procedure PyTbRange(var b: TPyTokBuf; x, y: Integer);
begin
  while x < y do begin PyTbTok(b, Tokens[x]); Inc(x); end;
end;

{ The bracket of the outermost comprehension around i, in its statement; -1.
  An inner one may use the names of the outer. }
function PyAsyncComp(i: Integer): Integer;
var k, d: Integer;
begin
  Result := -1;
  d := 0;
  k := i - 1;
  while (k > 0) and not (Tokens[k].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon]) do
  begin
    if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(d)
    else if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then
      if d > 0 then Dec(d)
      else if PySubBareWord(k + 1, PySubClose(k), 'for') >= 0 then Result := k;
    Dec(k);
  end;
end;

{ The comprehension in the bracket at o becomes a def at the head of the def
  around it, called with its first iterable; the number of tokens put before o }
function PyAsyncCompDef(o, lo: Integer): Integer;
var c, k, z, f, line, deep, at, n, a, m: Integer; b, v: TPyTokBuf; w: AnsiString; first, gen, dict: Boolean;

begin
  line := Tokens[o].Line;
  c := PySubClose(o);
  f := PySubBareWord(o + 1, c, 'for');
  gen := Tokens[o].Kind = tkLParen;
  k := f;
  if PyNcIs(f - 1, 'async') then Dec(k);
  m := PySubItemEnd(o + 1, k);
  dict := (Tokens[o].Kind = tkBegin) and (m < k) and (Tokens[m].Kind = tkColon);
  Inc(PySubTmpNo);
  if gen then w := '_pxxaq_' else w := '_pxxac_';
  w := w + AIntToStr(PySubTmpNo) + '_c';
  if gen then PySubSnippet('def ' + w + '(_pxxci):' + #10 + '    pass' + #10, line, b)
  else if dict then PySubSnippet('def ' + w + '(_pxxci):' + #10 + '    _pxxcl = {}' + #10, line, b)
  else if Tokens[o].Kind = tkBegin then PySubSnippet('def ' + w + '(_pxxci):' + #10 + '    _pxxcl = set()' + #10, line, b)
  else PySubSnippet('def ' + w + '(_pxxci):' + #10 + '    _pxxcl = []' + #10, line, b);
  while (b.N > 0) and (b.T[b.N - 1].Kind in [tkDedent, tkEOF]) do Dec(b.N);
  deep := 0;
  first := True;
  a := -1;
  z := -1;
  { the clauses }
  while k < c do
  begin
    if PyNcIs(k, 'async') then begin PyTbTok(b, Tokens[k]); Inc(k); end;
    { up to the next clause }
    n := k + 1;
    if PySubIsFor(k) then
    begin
      while Tokens[n].Kind <> tkIn do if Tokens[n].Kind in [tkLParen, tkLBrack] then n := PySubClose(n) + 1 else Inc(n);
      PyTbRange(b, k, n + 1);
      Inc(n);
      at := n;
    end
    else at := k;
    while (n < c) and not PySubIsFor(n) and not PyNcIs(n, 'async') and
          not ((Tokens[n].Kind = tkIf) or PyNcIs(n, 'if')) do
      if Tokens[n].Kind in [tkLParen, tkLBrack, tkBegin] then n := PySubClose(n) + 1 else Inc(n);
    { `for x in (a if c else b)` has its brackets; an else here is a condition's }
    if PySubIsFor(k) and first then
    begin
      PyTbAdd(b, tkIdent, '_pxxci', line);
      a := at;
      z := n;
      first := False;
    end
    else PyTbRange(b, at, n);
    PyTbAdd(b, tkColon, '', line);
    PyTbAdd(b, tkNewline, '', line);
    PyTbAdd(b, tkIndent, '', line);
    Inc(deep);
    k := n;
  end;
  { what each turn adds }
  k := f;
  if PyNcIs(f - 1, 'async') then Dec(k);
  PySubLo[0] := o + 1;
  PySubHi[0] := k;
  if gen then PySubSnippet('yield _pxxcr_yv(__a0__)' + #10, line, v)
  else if dict then
  begin
    PySubHi[0] := m;
    PySubLo[2] := m + 1;
    PySubHi[2] := k;
    PySubSnippet('_pxxcl[__a0__] = __a1__' + #10, line, v);
  end
  else if Tokens[o].Kind = tkBegin then PySubSnippet('_pxxcl.add(__a0__)' + #10, line, v)
  else PySubSnippet('_pxxcl.append(__a0__)' + #10, line, v);
  while (v.N > 0) and (v.T[v.N - 1].Kind = tkEOF) do Dec(v.N);
  PyTbCat(b, v);
  while deep > 0 do begin PyTbAdd(b, tkDedent, '', line); Dec(deep); end;
  if not gen then
  begin
    PyTbAdd(b, tkExit, 'return', line);
    PyTbAdd(b, tkIdent, '_pxxcl', line);
    PyTbAdd(b, tkNewline, '', line);
  end;
  PyTbAdd(b, tkDedent, '', line);
  { the expression }
  PyTbInit(v);
  if gen then
  begin
    PyTbAdd(v, tkIdent, '_pxxcr_ag', line);
    PyTbAdd(v, tkLParen, '', line);
  end
  else
  begin
    PyTbAdd(v, tkIdent, 'await', line);
    PyTbAdd(v, tkIdent, '_pxxcr_new', line);
    PyTbAdd(v, tkLParen, '', line);
  end;
  PyTbAdd(v, tkIdent, w, line);
  PyTbAdd(v, tkLParen, '', line);
  while a < z do begin PyTbTok(v, Tokens[a]); Inc(a); end;
  PyTbAdd(v, tkRParen, '', line);
  PyTbAdd(v, tkRParen, '', line);
  at := PySubBody(PySubDefAround(o, lo));
  { its brackets become the yield's }
  Tokens[o].Kind := tkLParen;
  Tokens[c].Kind := tkRParen;
  RemoveTokens(o + 1, c - o - 1);
  PyTbInsert(o + 1, v);
  PyTbInsert(at, b);
  Result := b.N;
end;

{ `async with` at i }
procedure PyAsyncWith(i: Integer);
var c, k, e, asAt, line: Integer; b: TPyTokBuf; n, t: AnsiString;
begin
  line := Tokens[i].Line;
  c := PySubHeadColon(i + 1);
  if c < 0 then Exit;
  Inc(PySubTmpNo);
  n := AIntToStr(PySubTmpNo);
  asAt := PySubBareWord(i + 2, c, 'as');
  PySubLo[0] := i + 2;
  if asAt < 0 then PySubHi[0] := c else PySubHi[0] := asAt;
  PySubLo[2] := asAt + 1;
  PySubHi[2] := c;
  { the body, without its indent and dedent }
  e := PyNcEnd(i + 1);
  k := c + 1;
  while Tokens[k].Kind <> tkIndent do Inc(k);
  PySubLo[4] := k + 1;
  PySubHi[4] := e - 1;
  t := '_pxxaw_' + n + ' = _pxxcr_with(__a0__)' + #10;
  if asAt >= 0 then t := t + '__a1__ = (yield from _pxxaw_' + n + '.enter())' + #10
  else t := t + 'yield from _pxxaw_' + n + '.enter()' + #10;
  t := t + 'try:' + #10 +
    '    try:' + #10 +
    '        __a2__' + #10 +
    '    except BaseException as _pxxae_' + n + ':' + #10 +
    '        if not (yield from _pxxaw_' + n + '.leave(_pxxae_' + n + ')):' + #10 +
    '            raise' + #10 +
    'finally:' + #10 +
    '    yield from _pxxaw_' + n + '.done()' + #10;
  PySubSnippet(t, line, b);
  while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
  RemoveTokens(i, e - i);
  PyTbInsert(i, b);
end;

{ `async for` at i: a while that asks for the next one }
procedure PyAsyncFor(i: Integer);
var c, k, k0, e, line: Integer; b: TPyTokBuf; n: AnsiString;
begin
  line := Tokens[i].Line;
  c := PySubHeadColon(i + 1);
  k := i + 2;
  while (k < c) and (Tokens[k].Kind <> tkIn) do
    if Tokens[k].Kind in [tkLParen, tkLBrack] then k := PySubClose(k) + 1 else Inc(k);
  if (c < 0) or (k >= c) then Exit;
  Inc(PySubTmpNo);
  n := '_pxxaf_' + AIntToStr(PySubTmpNo);
  e := PyNcEnd(i + 1);
  { the iterator goes with the loop: a generator left by a break is closed then }
  k0 := e;
  if Tokens[e].Kind = tkElse then
  begin
    if PySubOpenSuite(e) >= 0 then ;
    k0 := PyNcEnd(e);
  end;
  if k0 > 0 then
  begin
    PySubSnippet(n + ' = None' + #10, line, b);
    while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
    PyTbInsert(k0, b);
  end;
  { left by a break, the loop is not over }
  if Tokens[e].Kind = tkElse then
  begin
    PySubSnippet('if ' + n + '.over', line, b);
    while (b.N > 0) and (b.T[b.N - 1].Kind in [tkEOF, tkNewline]) do Dec(b.N);
    RemoveTokens(e, 1);
    PyTbInsert(e, b);
  end;
  PySubLo[0] := i + 2;
  PySubHi[0] := k;
  PySubLo[2] := k + 1;
  PySubHi[2] := c;
  PySubSnippet('__a0__ = ' + n + '.v' + #10, line, b);
  while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
  e := c + 1;
  while Tokens[e].Kind <> tkIndent do Inc(e);
  PyTbInsert(e + 1, b);
  PySubSnippet(n + ' = _pxxcr_iter(__a1__)' + #10 + 'while (yield from ' + n + '.step())', line, b);
  while (b.N > 0) and (b.T[b.N - 1].Kind in [tkEOF, tkNewline]) do Dec(b.N);
  RemoveTokens(i, c - i);
  PyTbInsert(i, b);
end;

{ The def of the coroutine object, beside the marked def at i }
var AsyncPars: TPyTokBuf;

procedure PyAsyncWrap(i, lo: Integer);
var p, e, z, k, line: Integer; w, nm, args, self_, t, qual, shown: AnsiString; b: TPyTokBuf; meth, kwOnly, none_, stat, cls: Boolean;
begin
  line := Tokens[i].Line;
  w := PyLexTokText(i + 1);
  k := 8;
  while w[k] <> '_' do Inc(k);
  nm := Copy(w, k + 1, Length(w));
  meth := PySubInClassBody(i, lo);
  qual := nm;
  if Copy(nm, 1, 8) = '__pxxdec' then
  begin
    { a decorated one (PyDecBindDef) }
    k := 9;
    while nm[k] <> '_' do Inc(k);
    qual := Copy(nm, k + 1, Length(nm));
  end;
  shown := qual;
  stat := False;
  cls := False;
  self_ := '';
  if meth then
  begin
    k := PySubDecorated(i, lo);
    while k < i do
    begin
      if (Tokens[k].Kind = tkAt) and PyNcIs(k + 1, 'staticmethod') then stat := True;
      if (Tokens[k].Kind = tkAt) and PyNcIs(k + 1, 'classmethod') then cls := True;
      Inc(k);
    end;
    { the class }
    k := i;
    z := 1;
    while (k > lo) and (z > 0) do
    begin
      Dec(k);
      if Tokens[k].Kind = tkDedent then Inc(z) else if Tokens[k].Kind = tkIndent then Dec(z);
    end;
    while (k > lo) and (Tokens[k].Kind <> tkClass) do Dec(k);
    self_ := PyLexTokText(k + 1);
    shown := qual;
    qual := self_ + '.' + shown;
  end;
  { the parameters as they are for the def in front; without defaults here }
  p := i + 3;
  e := PySubClose(i + 2);
  PyTbInit(b);
  k := p;
  while k < e do begin PyTbTok(b, Tokens[k]); Inc(k); end;
  args := '';
  kwOnly := False;
  while (p < e) and (Tokens[p].Kind <> tkRParen) do
  begin
    z := p;
    while not (Tokens[z].Kind in [tkComma, tkRParen]) do
      if Tokens[z].Kind in [tkLParen, tkLBrack, tkBegin] then z := PySubClose(z) + 1
      else if PyNcIs(z, 'lambda') then z := PySubItemEnd(z, e)
      else Inc(z);
    if Tokens[p].Kind = tkSlash then
    begin
      { `/` }
      if Tokens[z].Kind = tkComma then Inc(z);
      RemoveTokens(p, z - p);
      e := e - (z - p);
      Continue;
    end;
    t := '';
    if (Tokens[p].Kind = tkPow) or (Tokens[p].Kind = tkStar) and (Tokens[p + 1].Kind = tkStar) then t := '**'
    else if Tokens[p].Kind = tkStar then begin t := '*'; kwOnly := True; end;
    k := p;
    while Tokens[k].Kind in [tkStar, tkPow] do Inc(k);
    if Tokens[k].Kind = tkIdent then
    begin
      if (self_ <> '') and not stat and (args = '') and (t = '') and (p = i + 3) then self_ := PyLexTokText(k)
      else
      begin
        if args <> '' then args := args + ', ';
        if (t = '') and kwOnly then args := args + PyLexTokText(k) + '=' + PyLexTokText(k)
        else args := args + t + PyLexTokText(k);
      end;
      { the default, and the annotation it widens }
      Inc(k);
      p := k;
      while (p < z) and (Tokens[p].Kind <> tkAssign) do
        if Tokens[p].Kind in [tkLParen, tkLBrack, tkBegin] then p := PySubClose(p) + 1 else Inc(p);
      if p < z then
      begin
        none_ := Tokens[p + 1].Kind = tkNil;
        if none_ then p := k;
        RemoveTokens(p, z - p);
        e := e - (z - p);
        z := p;
      end;
    end;
    p := z;
    if Tokens[p].Kind = tkComma then Inc(p);
  end;
  if self_ <> '' then self_ := self_ + '.';
  if Copy(w, 1, 7) = '_pxxag_' then t := '_pxxcr_ag(' else t := '_pxxcr_new(';
  { left in the middle it cleans up when it is let go, not when the program ends }
  if Copy(w, 1, 7) = '_pxxag_' then
    for k := i to PyNcEnd(i) - 1 do
      if (Tokens[k].Kind = tkFinally) or PyNcIs(k, 'with') then PyHasDel := True;
  t := 'def ' + nm + '():' + #10 + '    return ' + t + self_ + w + '(' + args + '), "' + shown + '", "' + qual + '")' + #10;
  { it yields in any case, and the docstring is the other's }
  k := PySubBody(i);
  z := i;
  while Tokens[z].Kind <> tkIndent do Inc(z);
  Inc(z);
  if k > z then
  begin
    PySubLo[0] := z;
    PySubHi[0] := z + 1;
    t := 'def ' + nm + '():' + #10 + '    __a0__' + #10 + Copy(t, Pos(#10, t) + 1, Length(t));
  end;
  AsyncPars := b;
  PySubSnippet(t, line, b);
  while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
  if stat or cls then
  begin
    PyTbAdd(b, tkAt, '', line);
    if stat then PyTbAdd(b, tkIdent, 'staticmethod', line) else PyTbAdd(b, tkIdent, 'classmethod', line);
    PyTbAdd(b, tkNewline, '', line);
  end;
  { behind the body, whose closure it needs; a method, and what still has its
    decorators above it, in front }
  if not meth and (PySubDecorated(i, lo) = i) and (PyNcEnd(i) > i) then i := PyNcEnd(i);
  PyTbInsert(i, b);
  PyTbInsert(i + 3, AsyncPars);
end;

{ The builtins anext and aiter, unless the file has its own. }
procedure PyAsyncBuiltins(lo: Integer);
var i, k: Integer; asks: Boolean; b: TPyTokBuf;
begin
  asks := False;
  for i := lo + 1 to TokCount - 2 do
    if (i > 0) and (PyNcIs(i, 'anext') or PyNcIs(i, 'aiter')) then
    begin
      if (Tokens[i - 1].Kind in [tkFunction, tkClass, tkUses, tkFor]) or PyNcIs(i - 1, 'as') or PyNcIs(i - 1, 'for') or
         PyNcIs(PyNcLineOf(i), 'from') or
         (Tokens[i + 1].Kind = tkAssign) and PyNcLineStart(i, lo) then Exit;
      if Tokens[i - 1].Kind <> tkDot then asks := True;
    end;
  if not asks then Exit;
  for i := lo + 1 to TokCount - 2 do
    if (i > 0) and (PyNcIs(i, 'anext') or PyNcIs(i, 'aiter')) then
      if (Tokens[i - 1].Kind <> tkDot) and
         not ((Tokens[i + 1].Kind = tkAssign) and (Tokens[i - 1].Kind in [tkLParen, tkComma])) then
        PyNcSetName(i, '_pxxcr_' + PyLexTokText(i));
  k := lo;
  if k < 0 then k := 0;
  PySubSnippet('from _pxxcoro import anext_ as _pxxcr_anext, aiter_ as _pxxcr_aiter' + #10, Tokens[k].Line, b);
  while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
  PySubInsertTop(PySubImportSpot(k), k, b);
end;

procedure PySubAsync(lo: Integer);
var i, k, c, e, line: Integer; b: TPyTokBuf; w: AnsiString; any: Boolean;
begin
  PyAsyncBuiltins(lo);
  any := False;
  for i := lo + 1 to TokCount - 3 do
    if PyNcIs(i, 'async') and (Tokens[i + 1].Kind = tkFunction) then begin any := True; Break; end;
  if (lo <= 0) and not any then any := PyNcIs(0, 'async') and (Tokens[1].Kind = tkFunction);
  if not any then Exit;
  k := lo;
  if k < 0 then k := 0;
  { a first token of its own, so that no token looked at is the file's first }
  PySubSnippet('from _pxxcoro import coroutine as _pxxcr_new, async_generator as _pxxcr_ag, awaitable as _pxxcr_aw, ' +
    'Wrapped as _pxxcr_yv, AsyncIter as _pxxcr_iter, AsyncWith as _pxxcr_with' + #10, Tokens[k].Line, b);
  while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
  PySubInsertTop(PySubImportSpot(k), k, b);
  PyAsyncMark(lo);
  i := TokCount - 2;
  while i > k do
  begin
    Dec(i);
    if (Tokens[i].Kind = tkFunction) and PyNcLineStart(i, lo) then
    begin
      w := Copy(PyLexTokText(i + 1), 1, 7);
      if (w = '_pxxad_') or (w = '_pxxag_') or (w = '_pxxac_') then
      begin
        PySubSnippet('if False:' + #10 + '    yield None' + #10, Tokens[i].Line, b);
        while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
        if w <> '_pxxag_' then PyTbInsert(PySubBody(i), b);
        if w <> '_pxxac_' then PyAsyncWrap(i, lo);
      end;
      Continue;
    end;
    if Tokens[i].Kind <> tkIdent then Continue;
    line := Tokens[i].Line;
    if PyNcIs(i, 'yield') and not PyNcIs(i + 1, 'from') and PyAsyncIn(i, lo, '_pxxag_') then
    begin
      { what the async generator gives out, told from what an await passes on }
      e := i + 1;
      while not (Tokens[e].Kind in [tkRParen, tkRBrack, tkEnd, tkNewline, tkSemicolon, tkEOF]) do
        if Tokens[e].Kind in [tkLParen, tkLBrack, tkBegin] then e := PySubClose(e) + 1 else Inc(e);
      PySubLo[0] := i + 1;
      PySubHi[0] := e;
      if e = i + 1 then PySubSnippet('_pxxcr_yv(None)', line, b)
      else PySubSnippet('_pxxcr_yv((__a0__))', line, b);
      while (b.N > 0) and (b.T[b.N - 1].Kind in [tkEOF, tkNewline]) do Dec(b.N);
      RemoveTokens(i + 1, e - i - 1);
      PyTbInsert(i + 1, b);
      Continue;
    end;
    if not (PyNcIs(i, 'await') or PyNcIs(i, 'async')) or (Tokens[i - 1].Kind = tkDot) or not PyAsyncAround(i, lo) then Continue;
    { in a comprehension: a def for that first }
    c := PyAsyncComp(i);
    if c >= 0 then
    begin
      e := PySubClose(c);
      { everything of it is looked at again }
      e := TokCount - e;
      if PyAsyncCompDef(c, lo) > 0 then ;
      i := TokCount - e + 1;
      Continue;
    end;
    if PyNcIs(i, 'await') then
    begin
      { the operand: an atom and what is called on it }
      e := i + 1;
      if Tokens[e].Kind in [tkLParen, tkLBrack, tkBegin] then e := PySubClose(e) + 1 else Inc(e);
      while Tokens[e].Kind in [tkDot, tkLParen, tkLBrack] do
        if Tokens[e].Kind = tkDot then e := e + 2 else e := PySubClose(e) + 1;
      PySubLo[0] := i + 1;
      PySubHi[0] := e;
      if (Tokens[i - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon]) and (Tokens[e].Kind in [tkNewline, tkSemicolon]) then
        PySubSnippet('yield from _pxxcr_aw(__a0__)', line, b)
      else PySubSnippet('(yield from _pxxcr_aw(__a0__))', line, b);
      while (b.N > 0) and (b.T[b.N - 1].Kind in [tkEOF, tkNewline]) do Dec(b.N);
      RemoveTokens(i, e - i);
      PyTbInsert(i, b);
      Continue;
    end;
    if not PyNcLineStart(i, lo) then Continue;
    if PySubOpenSuite(i + 1) >= 0 then ;
    if PySubIsFor(i + 1) then PyAsyncFor(i)
    else if PyNcIs(i + 1, 'with') then
    begin
      c := PySubHeadColon(i + 1);
      if (Tokens[i + 2].Kind = tkLParen) and (PySubClose(i + 2) = c - 1) and
         ((PySubBareWord(i + 3, c - 1, 'as') >= 0) or (Tokens[PySubItemEnd(i + 3, c - 1)].Kind = tkComma)) then
      begin
        RemoveTokens(c - 1, 1);
        RemoveTokens(i + 2, 1);
        c := c - 2;
        if Tokens[c - 1].Kind = tkComma then begin RemoveTokens(c - 1, 1); Dec(c); end;
      end;
      { `async with a, b:` is one in the other }
      e := PySubItemEnd(i + 2, c);
      if e < c then
      begin
        PyTbInit(b);
        PyTbAdd(b, tkDedent, '', line);
        PyTbInsert(PyNcEnd(i + 1), b);
        PyTbInit(b);
        PyTbAdd(b, tkColon, '', line);
        PyTbAdd(b, tkNewline, '', line);
        PyTbAdd(b, tkIndent, '', line);
        PyTbTok(b, Tokens[i]);
        PyTbTok(b, Tokens[i + 1]);
        RemoveTokens(e, 1);
        PyTbInsert(e, b);
        i := e + 4;      { the inner one next }
        Continue;
      end;
      PyAsyncWith(i);
    end;
  end;
end;
