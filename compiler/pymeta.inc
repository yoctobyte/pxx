{ Metaclasses, as far as they are fixed when the program is compiled.

      class M(type):                      class M:
          def __call__(cls, *a): ..           @classmethod
                                              def _pxxm_call(cls, *a): ..
      class C(B, metaclass=M): ..         class C(B, M): ..
                                          C._pxxm_hook()

  A metaclass is a class of class methods, one more base of the classes that
  name it: what is under them inherits it, in another module as well.
  _pxxm_hook runs behind each of these class statements; it calls what was
  M.__new__ and M.__init__ with the name, the bases and a dict of the
  attributes. A construction goes through _pxxm_call when there is one, as it
  does through a __new__ (PySubNew). type.__call__ and type.__new__ are in
  lib/rtl/mimic__pxxmeta.py. }

var
  PyMetaNames: AnsiString = ':';     { the metaclasses, `:M:` }
  PyMetaDefs: AnsiString = ':';      { what they define or inherit, `:M.__call__:` }
  PyMetaHooked: AnsiString = ':';    { the classes that have one }

function PyMetaIn(const list, w: AnsiString): Boolean;
begin
  PyMetaIn := Pos(':' + w + ':', list) > 0;
end;

function PyMetaNamed(const w: AnsiString): Boolean;
begin
  if w = '' then Result := Length(PyMetaNames) > 1      { any? }
  else Result := PyMetaIn(PyMetaNames, w);
end;

{ Does the module at lo have a metaclass of its own, or name one? }
function PyMetaAny(lo: Integer): Boolean;
var i: Integer;
begin
  Result := True;
  for i := lo to TokCount - 4 do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkAssign) and PyNcIs(i, 'metaclass') then Exit
    else if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkLParen) and PyNcIs(i, 'with_metaclass') then Exit
    else if (Tokens[i].Kind = tkClass) and (Tokens[i + 2].Kind = tkLParen) then
      if (PyNcIs(i + 3, 'type') or PyNcIs(i + 3, 'ABCMeta')) and (Tokens[i + 4].Kind in [tkRParen, tkComma]) or
         PyNcIs(i + 3, 'abc') and PyNcIs(i + 5, 'ABCMeta') then Exit;
  Result := False;
end;

{ `type`, or one of the library's own metaclasses, as a base or by its name? }
function PyMetaPlain(k: Integer): Boolean;
begin
  PyMetaPlain := PyNcIs(k, 'type') or PyNcIs(k, 'ABCMeta') or PyNcIs(k, 'EnumMeta') or PyNcIs(k, 'EnumType');
end;

{ the def at f in the metaclass nm: its calls of what `type` does }
procedure PyMetaBody(f: Integer; const nm: AnsiString; hasBase: Boolean; lo: Integer);
var k, z, c, q, e, g: Integer; w, me: AnsiString; b: TPyTokBuf; sup: Boolean;
begin
  me := '';
  if Tokens[f + 3].Kind = tkIdent then me := PyLexTokText(f + 3);
  k := PySubBody(f);
  if k < 0 then Exit;
  while k < PyNcEnd(f) do
  begin
    z := -1;
    sup := False;
    if (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind <> tkDot) then
      if PyNcIs(k, 'super') and (Tokens[k + 1].Kind = tkLParen) then
      begin
        z := PySubClose(k + 1);
        sup := True;
      end
      else if PyMetaPlain(k) or PyMetaIn(PyMetaNames, PyLexTokText(k)) and (PyLexTokText(k) <> nm) then z := k;
    if (z < 0) or (Tokens[z + 1].Kind <> tkDot) or (Tokens[z + 2].Kind <> tkIdent) or (Tokens[z + 3].Kind <> tkLParen) then
    begin
      Inc(k);
      Continue;
    end;
    w := PyLexTokText(z + 2);
    if not ((Length(w) > 4) and (Copy(w, 1, 2) = '__') and (Copy(w, Length(w) - 1, 2) = '__')) then begin Inc(k); Continue; end;
    c := PySubClose(z + 3);
    if (sup and hasBase or not sup and not PyMetaPlain(k)) and (PyMetaIn(PyMetaDefs, nm + '.super.' + w) or not sup) then
    begin
      { the metaclass above has its own }
      if (w = '__new__') or not sup then
      begin
        { without the first argument: these are class methods }
        q := PySubTop(z + 4, c, tkComma, '');
        if q < 0 then RemoveTokens(z + 4, c - z - 4) else RemoveTokens(z + 4, q - z - 3);
      end;
      PyNcSetName(z + 2, '_pxxm_' + Copy(w, 3, Length(w) - 4));
      if sup then
      begin
        if z > k + 2 then RemoveTokens(k + 2, z - k - 2);
      end
      else
      begin
        PySubSnippet('super()' + #10, Tokens[k].Line, b);
        b.N := 3;
        RemoveTokens(k, 1);
        PyTbInsert(k, b);
      end;
      Inc(k, 3);
      Continue;
    end;
    if w = '__new__' then
    begin
      { (mcs, name, bases, d, **k) -> type_new(cls, d) }
      q := z + 4;
      g := 0;
      while (q >= 0) and (g < 3) do
      begin
        q := PySubTop(q, c, tkComma, '');
        if q >= 0 then Inc(q);
        Inc(g);
      end;
      PyTbInit(b);
      PyTbAdd(b, tkIdent, '_pxxm_tnew', Tokens[k].Line);
      PyTbAdd(b, tkLParen, '', Tokens[k].Line);
      PyTbAdd(b, tkIdent, me, Tokens[k].Line);
      PyTbAdd(b, tkComma, '', Tokens[k].Line);
      if q < 0 then
      begin
        { `*args` }
        PySubSnippet('_pxxm_tnew(' + me + ', {})' + #10, Tokens[k].Line, b);
        while b.T[b.N - 1].Kind in [tkNewline, tkEOF] do Dec(b.N);
      end
      else
      begin
        e := PySubTop(q, c, tkComma, '');
        if e < 0 then e := c;
        while q < e do begin PyTbTok(b, Tokens[q]); Inc(q); end;
        PyTbAdd(b, tkRParen, '', Tokens[k].Line);
      end;
      RemoveTokens(k, c - k + 1);
      PyTbInsert(k, b);
      Inc(k, b.N);
      Continue;
    end;
    if w = '__init__' then
    begin
      RemoveTokens(k + 1, c - k);
      Tokens[k].Kind := tkNil;
      Inc(k);
      Continue;
    end;
    if w = '__call__' then
    begin
      PyTbInit(b);
      PyTbAdd(b, tkIdent, '_pxxm_tcall', Tokens[k].Line);
      PyTbAdd(b, tkLParen, '', Tokens[k].Line);
      if sup then
      begin
        PyTbAdd(b, tkIdent, me, Tokens[k].Line);
        if c > z + 4 then PyTbAdd(b, tkComma, '', Tokens[k].Line);
      end;
      RemoveTokens(k, z + 4 - k);
      PyTbInsert(k, b);
      Inc(k, b.N);
      Continue;
    end;
    { type.__setattr__(cls, n, v) and its like }
    w := Copy(w, 3, Length(w) - 4);
    if (w = 'setattr') or (w = 'getattribute') or (w = 'delattr') or (w = 'repr') or (w = 'hash') or (w = 'dir') then
    begin
      if w = 'getattribute' then w := 'getattr';
      PyTbInit(b);
      PyTbAdd(b, tkIdent, w, Tokens[k].Line);
      PyTbAdd(b, tkLParen, '', Tokens[k].Line);
      if sup then
      begin
        PyTbAdd(b, tkIdent, me, Tokens[k].Line);
        if c > z + 4 then PyTbAdd(b, tkComma, '', Tokens[k].Line);
      end;
      RemoveTokens(k, z + 4 - k);
      PyTbInsert(k, b);
      Inc(k, b.N);
      Continue;
    end;
    Inc(k);
  end;
end;

{ The metaclass at i, bases and all. }
procedure PyMetaClass(i, lo: Integer);
var k, z, d, f, p, line: Integer; nm, w, up: AnsiString; hasBase, new, init: Boolean; b: TPyTokBuf;
begin
  nm := PyLexTokText(i + 1);
  line := Tokens[i].Line;
  hasBase := False;
  { of the bases only metaclasses of the program stay }
  z := PySubClose(i + 2);
  k := i + 3;
  while k < z do
  begin
    if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind in [tkComma, tkRParen]) then
      if PyMetaPlain(k) then
      begin
        p := k;
        while Tokens[p - 1].Kind = tkDot do Dec(p, 2);
        d := k - p + 1;
        if Tokens[k + 1].Kind = tkComma then Inc(d)
        else if Tokens[p - 1].Kind = tkComma then begin Dec(p); Inc(d); end;
        RemoveTokens(p, d);
        z := z - d;
        k := p;
        Continue;
      end
      else
      begin
        hasBase := True;
        up := PyLexTokText(k);
        { what it defines this one inherits }
        p := 1;
        while p <= Length(PyMetaDefs) do
        begin
          if Copy(PyMetaDefs, p, Length(up) + 2) = ':' + up + '.' then
          begin
            d := p + Length(up) + 2;
            w := '';
            while PyMetaDefs[d] <> ':' do begin w := w + PyMetaDefs[d]; Inc(d); end;
            if Copy(w, 1, 6) <> 'super.' then
              PyMetaDefs := PyMetaDefs + nm + '.super.' + w + ':' + nm + '.' + w + ':';
          end;
          Inc(p);
        end;
      end;
    Inc(k);
  end;
  if z = i + 3 then RemoveTokens(i + 2, 2);
  PyMetaNames := PyMetaNames + nm + ':';
  new := PyMetaIn(PyMetaDefs, nm + '.__new__');
  init := PyMetaIn(PyMetaDefs, nm + '.__init__');
  k := PySubBody(i);
  d := 1;
  while k < PyNcEnd(i) do
  begin
    if Tokens[k].Kind = tkIndent then Inc(d)
    else if Tokens[k].Kind = tkDedent then Dec(d)
    else if (d = 1) and (Tokens[k].Kind = tkFunction) and (Tokens[k + 1].Kind = tkIdent) and PyNcLineStart(k, lo) then
    begin
      f := k;
      w := PyLexTokText(f + 1);
      PyMetaBody(f, nm, hasBase, lo);
      if (Length(w) > 4) and (Copy(w, 1, 2) = '__') and (Copy(w, Length(w) - 1, 2) = '__') then
      begin
        if not PyMetaIn(PyMetaDefs, nm + '.' + w) then PyMetaDefs := PyMetaDefs + nm + '.' + w + ':';
        if w = '__new__' then new := True;
        if w = '__init__' then init := True;
        PyNcSetName(f + 1, '_pxxm_' + Copy(w, 3, Length(w) - 4));
      end;
      p := PySubDecorated(f, lo);
      w := '';
      for z := p to f - 1 do
        if PyNcIs(z, 'staticmethod') or PyNcIs(z, 'classmethod') then w := 'x';
      if w = '' then
      begin
        PyTbInit(b);
        PyTbAdd(b, tkAt, '', line);
        PyTbAdd(b, tkIdent, 'classmethod', line);
        PyTbAdd(b, tkNewline, '', line);
        PyTbInsert(p, b);
        k := k + 3;
      end;
      Inc(k);      { past the def token }
    end;
    Inc(k);
  end;
  w := 'class X:' + #10 + '    _pxxm_is = "' + nm + '"' + #10;
  if new or init then
  begin
    w := w + '    @classmethod' + #10 + '    def _pxxm_hook(cls, b, **k):' + #10 +
         '        n, d = _pxxm_args(cls)' + #10;
    if new then w := w + '        cls._pxxm_new(n, b, d, **k)' + #10;
    if init then w := w + '        cls._pxxm_init(n, b, d, **k)' + #10;
  end;
  if PyMetaIn(PyMetaDefs, nm + '.__call__') and not (hasBase and PyMetaIn(PyMetaDefs, nm + '.super.__call__')) then
  begin
    w := w + '    @staticmethod' + #10 + '    def _pxx_make(cls, *a, **k) -> Any:' + #10 +
         '        return cls._pxxm_call(*a, **k)' + #10;
    PyMadeNames := PyMadeNames + nm + ':';
  end;
  PySubSnippet(w, line, b);
  PySubSuiteOnly(b);
  PyTbInsert(PyNcEnd(i) - 1, b);
end;

{ six: what `class C(with_metaclass(M, B))` says is read off the class statement,
  so the def of that name, which makes a class of its own, only raises.
  `@add_metaclass(M)` above a class is `metaclass=M` in its header. }
procedure PyMetaSix(lo: Integer);
var i, k, e, z, line: Integer; b, m: TPyTokBuf; found: Boolean;
begin
  i := lo;
  while i < TokCount - 6 do
  begin
    if (Tokens[i].Kind = tkFunction) and PyNcIs(i + 1, 'with_metaclass') and (Tokens[i + 2].Kind = tkLParen) and (PyNcEnd(i) > i) then
    begin
      found := False;
      e := PyNcEnd(i);
      for k := i + 3 to e - 5 do
        if (Tokens[k].Kind = tkClass) and (Tokens[k + 2].Kind = tkLParen) and PyNcIs(k + 3, 'type') then found := True;
      k := PySubBody(i);
      if found and (k > 0) then
      begin
        line := Tokens[k].Line;
        PySubSnippet('raise NotImplementedError("with_metaclass() outside the header of a class")' + #10, line, b);
        while b.T[b.N - 1].Kind = tkEOF do Dec(b.N);
        RemoveTokens(k, e - 1 - k);
        PyTbInsert(k, b);
      end;
    end
    else if (Tokens[i].Kind = tkAt) and PyNcLineStart(i, lo) then
    begin
      k := i + 1;
      if PyNcIs(k, 'six') and (Tokens[k + 1].Kind = tkDot) then k := k + 2;
      if PyNcIs(k, 'add_metaclass') and (Tokens[k + 1].Kind = tkLParen) then
      begin
        z := PySubClose(k + 1);
        { the class, behind other decorators }
        e := z + 2;
        while Tokens[e].Kind = tkAt do e := PySubLineEnd(e) + 1;
        if (Tokens[z + 1].Kind = tkNewline) and (Tokens[e].Kind = tkClass) then
        begin
          line := Tokens[e].Line;
          PyTbInit(m);
          PyTbInit(b);
          PyTbAdd(m, tkIdent, 'metaclass', line);
          PyTbAdd(m, tkAssign, '', line);
          for e := k + 2 to z - 1 do PyTbTok(m, Tokens[e]);
          RemoveTokens(i, z + 2 - i);
          e := i;
          while Tokens[e].Kind = tkAt do e := PySubLineEnd(e) + 1;
          if Tokens[e + 2].Kind = tkLParen then
          begin
            z := PySubClose(e + 2);
            if (z > e + 3) and (Tokens[z - 1].Kind <> tkComma) then PyTbAdd(b, tkComma, '', line);
            PyTbCat(b, m);
            PyTbInsert(z, b);
          end
          else
          begin
            PyTbAdd(b, tkLParen, '', line);
            PyTbCat(b, m);
            PyTbAdd(b, tkRParen, '', line);
            PyTbInsert(e + 2, b);
          end;
          Continue;
        end;
      end;
    end;
    Inc(i);
  end;
end;

{ `from .fac import Single` in this file: has the class Single there a __call__?
  The main file is read before its modules, so PyMetaDefs may not say. }
function PyMetaFarCall(const w: AnsiString; lo: Integer): Boolean;
var i, k, lev, p, e: Integer; path, t, ln: AnsiString; inside: Boolean;
begin
  Result := False;
  for i := lo to TokCount - 5 do
    if PyNcIs(i, 'from') and PyNcLineStart(i, lo) then
    begin
      k := i + 1;
      lev := 0;
      while Tokens[k].Kind = tkDot do begin Inc(lev); Inc(k); end;
      path := '';
      while Tokens[k].Kind in [tkIdent, tkDot] do
      begin
        if Tokens[k].Kind = tkDot then path := path + '/' else path := path + PyLexTokText(k);
        Inc(k);
      end;
      if (path = '') or (Tokens[k].Kind <> tkUses) or not PySubNamedOnImport(k, w) then Continue;
      if not PySubFindModule(path, lev) or PyMvPas then Exit;
      t := PyMvText;
      inside := False;
      p := 1;
      while p <= Length(t) do
      begin
        e := p;
        while (e <= Length(t)) and (t[e] <> #10) do Inc(e);
        ln := Copy(t, p, e - p);
        if Copy(ln, 1, 6 + Length(w)) = 'class ' + w then
          inside := (Length(ln) > 6 + Length(w)) and (ln[7 + Length(w)] in ['(', ':', ' '])
        else if (ln <> '') and not (ln[1] in [' ', #9, #13, '#', ')']) then inside := False
        else if inside and (Pos('def __call__(', ln) > 0) then begin Result := True; Exit; end;
        p := e + 1;
      end;
      Exit;
    end;
end;

procedure PySubMeta(lo: Integer);
var i, k, z, q, p, line: Integer; nm, w: AnsiString; isMeta, hooked, called, any: Boolean; b, kw, bases: TPyTokBuf;
begin
  if lo < 0 then lo := 0;
  PyMetaSix(lo);
  any := PyMetaAny(lo);
  i := lo;
  while i < TokCount - 5 do
  begin
    if (Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkLParen) and PyNcLineStart(i, lo) then
    begin
      nm := PyLexTokText(i + 1);
      line := Tokens[i].Line;
      z := PySubClose(i + 2);
      isMeta := False;
      hooked := False;
      called := False;
      { `with_metaclass(M, B)` of six }
      k := i + 3;
      if PyNcIs(k, 'six') and (Tokens[k + 1].Kind = tkDot) then k := k + 2;
      if PyNcIs(k, 'with_metaclass') and (Tokens[k + 1].Kind = tkLParen) and (PySubClose(k + 1) = z - 1) then
      begin
        q := PySubTop(k + 2, z - 1, tkComma, '');
        PyTbInit(b);
        if q > 0 then
        begin
          for p := q + 1 to z - 2 do PyTbTok(b, Tokens[p]);
          PyTbAdd(b, tkComma, '', line);
        end
        else q := z - 1;
        PyTbAdd(b, tkIdent, 'metaclass', line);
        PyTbAdd(b, tkAssign, '', line);
        for p := k + 2 to q - 1 do PyTbTok(b, Tokens[p]);
        RemoveTokens(i + 3, z - i - 3);
        PyTbInsert(i + 3, b);
        z := PySubClose(i + 2);
        any := True;
      end;
      PyTbInit(kw);
      { the bases as the program names them, each with a comma }
      PyTbInit(bases);
      k := i + 3;
      while k < z do
      begin
        q := PySubTop(k, z, tkComma, '');
        if q < 0 then q := z;
        if (q > k) and (Tokens[k].Kind = tkIdent) and (PySubTop(k, q, tkAssign, '') < 0) then
        begin
          p := k;
          { typing's are no values here }
          if (PyNcIs(k, 'Generic') or PyNcIs(k, 'Protocol')) and (Tokens[k + 1].Kind in [tkLBrack, tkComma, tkRParen]) then
            PyTbAdd(bases, tkIdent, 'object', line)
          else
          while (p < q) and (Tokens[p].Kind <> tkLBrack) do begin PyTbTok(bases, Tokens[p]); Inc(p); end;
          PyTbAdd(bases, tkComma, '', line);
        end;
        k := q + 1;
      end;
      for k := i + 3 to z - 1 do
        if (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind in [tkLParen, tkComma, tkDot]) and
           (Tokens[k + 1].Kind in [tkRParen, tkComma]) then
        begin
          w := PyLexTokText(k);
          if any and (PyNcIs(k, 'type') or PyMetaIn(PyMetaNames, w) or
                      { a base, and no `metaclass=abc.ABCMeta` }
                      PyNcIs(k, 'ABCMeta') and ((Tokens[k - 1].Kind <> tkDot) or (Tokens[k - 3].Kind in [tkLParen, tkComma]))) then isMeta := True;
          if PyMetaIn(PyMetaHooked, w) then hooked := True;
          if PyMetaIn(PyMetaCalled, w) then called := True;
          if PyMetaIn(PyMetaInst, w) and not PyMetaIn(PyMetaInst, nm) then PyMetaInst := PyMetaInst + nm + ':';
          if not hooked and not isMeta then
            if PySubForeignBase(k, lo) and not PySubInClassBody(i, lo) then hooked := True;
        end;
      { `metaclass=M`: one more base }
      k := i + 3;
      while (k < z) and not (PyNcIs(k, 'metaclass') and (Tokens[k + 1].Kind = tkAssign)) do Inc(k);
      if k < z then
      begin
        q := PySubTop(k, z, tkComma, '');
        if q < 0 then q := z;
        if (Tokens[q - 1].Kind = tkIdent) and not PyMetaPlain(q - 1) and ((q = k + 3) or (Tokens[q - 2].Kind = tkDot)) then
        begin
          w := PyLexTokText(q - 1);
          isMeta := False;
          hooked := True;
          if PyMetaIn(PyMetaDefs, w + '.__call__') or PyMetaFarCall(w, lo) then called := True;
          if PyMetaIn(PyMetaDefs, w + '.__instancecheck__') then PyMetaInst := PyMetaInst + nm + ':';
          PyTbInit(b);
          for p := k + 2 to q - 1 do PyTbTok(b, Tokens[p]);
          { the keywords behind it are the metaclass's }
          for p := q to z - 1 do PyTbTok(kw, Tokens[p]);
          for p := i + 3 to k - 1 do
            if PyNcIs(p, w) and (Tokens[p + 1].Kind = tkComma) then b.N := 0;    { a base as well }
          p := k;
          if b.N = 0 then Dec(p);      { and the comma }
          RemoveTokens(p, z - p);
          PyTbInsert(p, b);
          any := True;
        end;
      end;
      if isMeta then PyMetaClass(i, lo)
      else if hooked then
      begin
        PyMetaHooked := PyMetaHooked + nm + ':';
        if called then
        begin
          PyMetaCalled := PyMetaCalled + nm + ':';
          { a construction answers what that __call__ does, whatever the bases are }
          PyMadeNames := PyMadeNames + nm + ':';
        end;
        PyTbInit(b);
        PyTbAdd(b, tkIdent, nm, line);
        PyTbAdd(b, tkDot, '', line);
        PyTbAdd(b, tkIdent, '_pxxm_hook', line);
        PyTbAdd(b, tkLParen, '', line);
        PyTbAdd(b, tkLParen, '', line);
        PyTbCat(b, bases);
        PyTbAdd(b, tkRParen, '', line);
        PyTbCat(b, kw);
        PyTbAdd(b, tkRParen, '', line);
        PyTbAdd(b, tkNewline, '', line);
        PyTbInsert(PyNcEnd(i), b);
      end;
    end;
    Inc(i);
  end;
  if not any then Exit;
  { `def f(cls: M)`: what comes is a class }
  if PyMetaNames <> ':' then
    for i := lo to TokCount - 5 do
      if (Tokens[i].Kind = tkFunction) and (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkLParen) then
      begin
        z := PySubClose(i + 2);
        for k := i + 4 to z - 2 do
          if (Tokens[k].Kind = tkColon) and (Tokens[k + 1].Kind = tkIdent) and (Tokens[k - 1].Kind = tkIdent) and
             (Tokens[k + 2].Kind in [tkComma, tkRParen, tkAssign, tkNewline]) then
            if PyMetaIn(PyMetaNames, PyLexTokText(k + 1)) then PyNcSetName(k + 1, 'Any');
        if (Tokens[z + 1].Kind = tkMinus) and (Tokens[z + 2].Kind = tkGt) and (Tokens[z + 3].Kind = tkIdent) and
           (Tokens[z + 4].Kind = tkColon) then
          if PyMetaIn(PyMetaNames, PyLexTokText(z + 3)) then PyNcSetName(z + 3, 'Any');
      end;
  { the parser answers isinstance(x, C) by the class: ask when it runs }
  if PyMetaInst <> ':' then
    for i := lo to TokCount - 5 do
      if PyNcIs(i, 'isinstance') and (Tokens[i + 1].Kind = tkLParen) then
      begin
        z := PySubClose(i + 1);
        if (Tokens[z - 1].Kind = tkIdent) and (Tokens[z - 2].Kind = tkComma) then
          if PyMetaIn(PyMetaInst, PyLexTokText(z - 1)) then PyNcSetName(i, 'pyisinstance_v');
      end;
  k := PySubImportSpot(lo);
  PySubSnippet('from _pxxmeta import type_call as _pxxm_tcall, type_new as _pxxm_tnew, meta_args as _pxxm_args' + #10, Tokens[k].Line, b);
  while b.T[b.N - 1].Kind = tkEOF do Dec(b.N);
  PySubInsertTop(k, lo, b);
end;
