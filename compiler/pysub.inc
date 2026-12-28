{ Classes over the builtin containers, and named tuples.

  A pass over the tokens of one Python module, right after it is lexed.

      class Row(list): ..            its constructor takes what list() takes
      super().__init__(ARGS)         pysub_take(self, list(ARGS))
      list.__init__(self, ARGS)      the same
      class P(tuple): ..             a list whose kind is tuple
      def __new__(cls, a): ..        in such a class: its __init__

      P = namedtuple("P", "x y")     class P(tuple): <PySubTupleText>
      class P(namedtuple(..)): ..    the same in front of it, as its base
      class P(NamedTuple): ..        the same inside it

  In the runtime a list, a tuple and a set are one class, TPyList, with a kind,
  so an instance of a subclass is indexed, unpacked, compared, hashed and
  formatted by the code that does it for the plain ones. }

const
  PYSUB_MAX = 128;
var
  PyMvText: AnsiString;       { the source of the module that is looked at }
  PyMvPas: Boolean;           { ...a Pascal unit of the library }
  PyMvOwn: Boolean;           { ...a file of the program or of a package, no shim }
  PyUnboundSaid: AnsiString = '';     { tokens that name nothing, warned about }
  PyInhProps: AnsiString;       { `:Sub.f:`, a property from `@Base.f.getter` }
  PyBareNames: AnsiString;      { ':URIMixin:', imported, with no __new__ and no __init__ }
  PySubBusy: Boolean = False;                     { PyLexSnippet lexes as well }
  PySubN: Integer;                                { the fields }
  PySubField: array[0..PYSUB_MAX - 1] of AnsiString;
  { token ranges: the annotation of field k at 2k, its default at 2k+1 }
  PySubWithSeq: Integer = 0;
  PySubLo, PySubHi: array[0..2 * PYSUB_MAX - 1] of Integer;

procedure PySubError(at: Integer; const msg: AnsiString);
begin
  CurTok.Line := Tokens[at].Line;
  TokPos := at;
  Error('Nil Python: namedtuple: ' + msg);
end;

{ The bracket that closes the one at i }
function PySubClose(i: Integer): Integer;
var br: Integer;
begin
  br := 0;
  Result := i;
  while Result < TokCount do
  begin
    if Tokens[Result].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
    else if Tokens[Result].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br);
    if (br = 0) or (Tokens[Result].Kind = tkEOF) then Exit;
    Inc(Result);
  end;
end;

{ The end of the expression at i: a comma, a closer or the end of the line }
function PySubExprEnd(i: Integer): Integer;
begin
  Result := i;
  while (Result < TokCount) and
        not (Tokens[Result].Kind in [tkComma, tkRParen, tkRBrack, tkEnd, tkNewline, tkSemicolon,
                                     tkAssign, tkEOF]) do
    if Tokens[Result].Kind in [tkLParen, tkLBrack, tkBegin] then Result := PySubClose(Result) + 1
    else Inc(Result);
end;

{ Python source to tokens; __a3__ and __d3__ stand for the ranges of field 3 }
procedure PySubSnippet(const text: AnsiString; line: Integer; var v: TPyTokBuf);
var b: TPyTokBuf; i, j, k, o: Integer;
begin
  PyLexSnippet(text, line, b);
  PyTbInit(v);
  for i := 0 to b.N - 1 do
  begin
    k := -1;
    o := b.T[i].SOffset;
    if (b.T[i].Kind = tkIdent) and (b.T[i].SLen > 5) then
      if (TokChars[o] = '_') and (TokChars[o + 1] = '_') and (TokChars[o + 2] in ['a', 'd']) and
         (TokChars[o + 3] in ['0'..'9']) then
      begin
        k := 0;
        for j := o + 3 to o + b.T[i].SLen - 3 do k := k * 10 + Ord(TokChars[j]) - Ord('0');
        k := 2 * k + Ord(TokChars[o + 2] = 'd');
      end;
    if k >= 0 then
      for j := PySubLo[k] to PySubHi[k] - 1 do PyTbTok(v, Tokens[j])
    else PyTbTok(v, b.T[i]);
  end;
end;

procedure PySubAddField(at: Integer; const nm: AnsiString);
var i: Integer;
begin
  if PySubN >= PYSUB_MAX then PySubError(at, 'too many fields');
  for i := 0 to PySubN - 1 do
    if PySubField[i] = nm then PySubError(at, 'duplicate field name: ' + nm);
  PySubField[PySubN] := nm;
  PySubLo[2 * PySubN] := 0; PySubHi[2 * PySubN] := 0;
  PySubLo[2 * PySubN + 1] := 0; PySubHi[2 * PySubN + 1] := 0;
  Inc(PySubN);
end;

var PySubTupleIn: AnsiString = '';    { `P.` for a named tuple in the class P }

{ PySubTupleIn for the class or assignment at i }
procedure PySubTupleAt(i, lo: Integer);
var c: Integer;
begin
  PySubTupleIn := '';
  c := PySubOuter(i, lo);
  while c >= 0 do
  begin
    if Tokens[c].Kind <> tkClass then Exit;
    PySubTupleIn := PyLexTokText(c + 1) + '.' + PySubTupleIn;
    c := PySubOuter(c, lo);
  end;
end;

{ The body of a named tuple: the members Python gives it. cls is the class that
  _make and _replace build, shown what repr writes. }
function PySubTupleText(const cls, shown: AnsiString): AnsiString;
var i: Integer; pars, vals, sets, names, reps, dict, news, dflts, f, q: AnsiString;
begin
  PyNtFrozen := True;
  if PyNtNames = '' then PyNtNames := ':';
  PyNtNames := PyNtNames + cls + ':';
  PyAnyFrozen := True;
  pars := ''; vals := ''; sets := ''; names := ''; reps := ''; dict := ''; news := ''; dflts := '';
  for i := 0 to PySubN - 1 do
  begin
    f := PySubField[i];
    q := AIntToStr(i) + '__';
    pars := pars + ', ' + f;
    if PySubHi[2 * i] > PySubLo[2 * i] then pars := pars + ': __a' + q;
    if PySubHi[2 * i + 1] > PySubLo[2 * i + 1] then pars := pars + '=__d' + q;
    if PySubHi[2 * i + 1] > PySubLo[2 * i + 1] then dflts := dflts + '"' + f + '": __d' + q + ', ';
    vals := vals + f + ', ';
    sets := sets + '        self.' + f + ' = ' + f + #10;
    names := names + '"' + f + '", ';
    if i > 0 then reps := reps + ' + ", " + ' else reps := reps + ' + ';
    reps := reps + '"' + f + '=" + repr(self.' + f + ')';
    dict := dict + '"' + f + '": self.' + f + ', ';
    news := news + 'kw.pop("' + f + '", self.' + f + '), ';
  end;
  Result :=
    '    _fields = (' + names + ')' + #10 +
    '    __match_args__ = (' + names + ')' + #10;
  { worked out again, so only for a program that reads it }
  f := '';
  for i := 0 to TokCount - 1 do
    if PyNcIs(i, '_field_defaults') then f := '    _field_defaults = {' + dflts + '}' + #10;
  Result := Result + f +
    '    def __init__(self' + pars + '):' + #10 +
    '        pysub_take(self, (' + vals + '))' + #10 + sets +
    '    def __repr__(self):' + #10 +
    '        n = type(self).__name__' + #10 +
    '        if n == "' + cls + '":' + #10 +
    '            n = "' + shown + '"' + #10 +
    '        return n + "("' + reps + ' + ")"' + #10 +
    '    def __pxxfrozen__(self):' + #10 +
    '        pass' + #10 +
    '    def _asdict(self):' + #10 +
    '        return {' + dict + '}' + #10 +
    '    def _replace(self, **kw):' + #10 +
    '        r = ' + PySubTupleIn + cls + '(' + news + ')' + #10 +
    '        if kw:' + #10 +
    '            raise ValueError("Got unexpected field names: " + repr(list(kw)))' + #10 +
    '        return r' + #10 +
    '    @staticmethod' + #10 +
    '    def _make(it):' + #10 +
    '        v = list(it)' + #10 +
    '        if len(v) != ' + AIntToStr(PySubN) + ':' + #10 +
    '            raise TypeError("Expected ' + AIntToStr(PySubN) + ' arguments, got " + str(len(v)))' + #10 +
    '        return ' + PySubTupleIn + cls + '(';
  for i := 0 to PySubN - 1 do Result := Result + 'v[' + AIntToStr(i) + '], ';
  Result := Result + ')' + #10;
end;

{ Does the module that starts at lo import nm from `from`? }
function PySubImports(lo: Integer; const from, nm: AnsiString): Boolean;
var i: Integer;
begin
  Result := False;
  i := lo;
  while i + 3 < TokCount do
  begin
    if PyNcIs(i, 'from') and PyNcIs(i + 1, from) and (Tokens[i + 2].Kind = tkUses) then
      while not (Tokens[i].Kind in [tkNewline, tkEOF]) do
      begin
        if PyNcIs(i, nm) or (Tokens[i].Kind = tkStar) then begin Result := True; Exit; end;
        Inc(i);
      end;
    Inc(i);
  end;
end;

{ `namedtuple(` or `collections.namedtuple(` at i, or typing's NamedTuple:
  the token of the '(', or -1. }
function PySubCallAt(i, lo: Integer; const nm, module: AnsiString): Integer;
begin
  Result := -1;
  if PyNcIs(i, module) and (Tokens[i + 1].Kind = tkDot) and PyNcIs(i + 2, nm) then Result := i + 3
  else if PyNcIs(i, nm) and (Tokens[i - 1].Kind <> tkDot) and PySubImports(lo, module, nm) then Result := i + 1;
end;

{ The arguments of the call whose '(' is at p; answers the type name }
function PySubArgs(p: Integer; typed: Boolean): AnsiString;
var i, e, k, c, nDef: Integer; s, f: AnsiString; at: array[0..PYSUB_MAX - 1] of Integer;
begin
  PySubN := 0;
  c := PySubClose(p);
  if Tokens[p + 1].Kind <> tkString then PySubError(p, 'the type name must be a string');
  Result := PyLexTokText(p + 1);
  i := p + 2;
  if Tokens[i].Kind = tkComma then Inc(i);
  if PyNcIs(i, 'field_names') and (Tokens[i + 1].Kind = tkAssign) then i := i + 2;
  if Tokens[i].Kind = tkString then
  begin
    s := PyLexTokText(i) + ' ';
    f := '';
    for k := 1 to Length(s) do
      if s[k] in [' ', ',', #9, #10] then
      begin
        if f <> '' then PySubAddField(i, f);
        f := '';
      end
      else f := f + s[k];
    Inc(i);
  end
  else if Tokens[i].Kind in [tkLParen, tkLBrack] then
  begin
    e := PySubClose(i);
    Inc(i);
    while i < e do
      if typed and (Tokens[i].Kind = tkLParen) and (Tokens[i + 1].Kind = tkString) and
         (Tokens[i + 2].Kind = tkComma) then
      begin
        PySubAddField(i, PyLexTokText(i + 1));
        PySubLo[2 * PySubN - 2] := i + 3;
        PySubHi[2 * PySubN - 2] := PySubExprEnd(i + 3);
        i := PySubClose(i) + 1;
        if Tokens[i].Kind = tkComma then Inc(i);
      end
      else if not typed and (Tokens[i].Kind = tkString) and (Tokens[i + 1].Kind in [tkComma, tkRParen, tkRBrack]) then
      begin
        PySubAddField(i, PyLexTokText(i));
        Inc(i);
        if Tokens[i].Kind = tkComma then Inc(i);
      end
      else PySubError(i, 'the field names must be written out');
    Inc(i);
  end
  else PySubError(p, 'the field names must be written out');
  while i < c do
  begin
    if Tokens[i].Kind <> tkComma then PySubError(i, 'the field names must be written out');
    Inc(i);
    if i = c then Break;
    if Tokens[i + 1].Kind <> tkAssign then PySubError(i, 'takes keywords after the field names');
    if PyNcIs(i, 'defaults') then
    begin
      i := i + 2;
      e := PySubClose(i);
      if not (Tokens[i].Kind in [tkLParen, tkLBrack]) or not (Tokens[e + 1].Kind in [tkComma, tkRParen]) then
        PySubError(i, 'the defaults must be written out');
      nDef := 0;
      Inc(i);
      while i < e do
      begin
        if nDef >= PySubN then PySubError(i, 'Got more default values than field names');
        at[nDef] := i;
        Inc(nDef);
        i := PySubExprEnd(i);
        if Tokens[i].Kind = tkComma then Inc(i)
        else if i < e then PySubError(i, 'the defaults must be written out');
      end;
      for k := 0 to nDef - 1 do
      begin
        PySubLo[2 * (PySubN - nDef + k) + 1] := at[k];
        PySubHi[2 * (PySubN - nDef + k) + 1] := PySubExprEnd(at[k]);
      end;
      i := e + 1;
    end
    else i := PySubExprEnd(i + 2);
  end;
end;

{ The first token of the body of the class at i, past a docstring, or -1 }
function PySubBody(i: Integer): Integer;
begin
  Result := -1;
  if PyNcEnd(i) < 0 then Exit;
  while Tokens[i].Kind <> tkIndent do Inc(i);
  Result := i + 1;
  if (Tokens[Result].Kind = tkString) and (Tokens[Result + 1].Kind = tkNewline) then Result := Result + 2;
end;

{ The statement that starts at i, with the decorators above it }
function PySubDecorated(i, lo: Integer): Integer;
var k: Integer;
begin
  Result := i;
  while (Result > lo) and (Tokens[Result - 1].Kind = tkNewline) do
  begin
    k := Result - 1;
    while (k > lo) and not (Tokens[k - 1].Kind in [tkNewline, tkIndent, tkDedent]) do Dec(k);
    if Tokens[k].Kind <> tkAt then Exit;
    Result := k;
  end;
end;

{ `{(1, 2): 3}[1, 2]` and `f()[1:2, 3]`: a tuple key after what is no name gets
  its parentheses, and a slice in it is written as the call. }
procedure PySubDisplayKeys(lo: Integer);
var i, j, c, k, from, parts: Integer; comma, plain, colon: Boolean; b: TPyTokBuf;

  { the item from..j-1 of the key }
  procedure Item;
  var m, a: Integer;
  begin
    if colon then
    begin
      PyUsesSliceObj := True;
      PyTbAdd(b, tkIdent, 'slice', Tokens[i].Line);
      PyTbAdd(b, tkLParen, '', Tokens[i].Line);
      a := from;
      m := from;
      parts := 0;
      while m <= j do
      begin
        if (m < j) and (Tokens[m].Kind in [tkLParen, tkLBrack, tkBegin]) then m := PySubClose(m)
        else if (m = j) or (Tokens[m].Kind = tkColon) then
        begin
          if parts > 0 then PyTbAdd(b, tkComma, '', Tokens[i].Line);
          if m > a then PyTbPool(b, a, m)
          else PyTbAdd(b, tkNil, 'None', Tokens[i].Line);
          Inc(parts);
          a := m + 1;
        end;
        Inc(m);
      end;
      PyTbAdd(b, tkRParen, '', Tokens[i].Line);
    end
    else if (j = from + 3) and (Tokens[from].Kind = tkDot) then 
    begin
      PyTbAdd(b, tkIdent, 'pyellipsis', Tokens[i].Line);
      PyTbAdd(b, tkLParen, '', Tokens[i].Line);
      PyTbAdd(b, tkRParen, '', Tokens[i].Line);
    end
    else PyTbPool(b, from, j);
    colon := False;
  end;

begin
  for i := TokCount - 4 downto lo + 1 do
    if (Tokens[i].Kind = tkLBrack) and (Tokens[i - 1].Kind in [tkEnd, tkRParen, tkRBrack]) then
    begin
      c := PySubClose(i);
      comma := False;
      plain := True;
      k := i + 1;
      while k < c do
      begin
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then k := PySubClose(k)
        else if Tokens[k].Kind = tkComma then comma := True
        else if PyNcIs(k, 'lambda') then plain := False;
        Inc(k);
      end;
      if (c = i + 4) and (Tokens[i + 1].Kind = tkDot) and (Tokens[i + 3].Kind = tkDot) then comma := True;
      if not (comma and plain) then Continue;
      PyTbInit(b);
      PyTbAdd(b, tkLParen, '', Tokens[i].Line);
      colon := False;
      from := i + 1;
      j := from;
      while j < c do
      begin
        if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then j := PySubClose(j)
        else if Tokens[j].Kind = tkColon then colon := True
        else if Tokens[j].Kind = tkComma then
        begin
          Item;
          PyTbAdd(b, tkComma, '', Tokens[i].Line);
          from := j + 1;
        end;
        Inc(j);
      end;
      if from < c then Item;
      PyTbAdd(b, tkRParen, '', Tokens[c].Line);
      RemoveTokens(i + 1, c - i - 1);
      PyTbInsert(i + 1, b);
    end;
end;

{ Does the call whose '(' is at p write its type and field names out, as
  PySubArgs needs them? }
function PySubNamesWritten(p: Integer): Boolean;
var i, k, e: Integer;
begin
  Result := False;
  if (Tokens[p + 1].Kind <> tkString) or (Tokens[p + 2].Kind <> tkComma) then Exit;
  i := p + 3;
  if PyNcIs(i, 'field_names') and (Tokens[i + 1].Kind = tkAssign) then i := i + 2;
  e := i;
  if Tokens[i].Kind in [tkLParen, tkLBrack] then
  begin
    e := PySubClose(i);
    for k := i + 1 to e - 1 do
      if not (Tokens[k].Kind in [tkString, tkComma]) then Exit;
  end
  else if Tokens[i].Kind <> tkString then Exit;
  if not (Tokens[e + 1].Kind in [tkComma, tkRParen]) then Exit;
  for k := e + 1 to PySubClose(p) - 3 do
    if PyNcIs(k, 'defaults') and (Tokens[k + 1].Kind = tkAssign) then
      if not (Tokens[k + 2].Kind in [tkLParen, tkLBrack]) or
         not (Tokens[PySubClose(k + 2) + 1].Kind in [tkComma, tkRParen]) then Exit;
  Result := True;
end;

{ The namedtuple() calls that are left: `namedtuple("Row", header)`, or one that
  is not the whole right side of an assignment. _pxxcollections makes a type of
  them as the program runs. }
procedure PySubLateTuples(lo: Integer);
var i, p, n, at, j: Integer; b: TPyTokBuf;
begin
  n := 0;
  i := lo + 1;
  while i < TokCount - 3 do
  begin
    p := PySubCallAt(i, lo, 'namedtuple', 'collections');
    if (p >= 0) and (Tokens[p].Kind = tkLParen) then
    begin
      if p = i + 3 then RemoveTokens(i, 2);
      PyNcSetName(i, '_pxxnamedtuple');
      Inc(n);
    end;
    Inc(i);
  end;
  if n = 0 then Exit;
  at := -1;
  i := lo;
  while (i < TokCount - 2) and (at < 0) do
  begin
    if (PyNcIs(i, 'from') or (Tokens[i].Kind = tkUses)) and PyNcLineStart(i, lo) then
    begin
      j := i + 1;
      while not (Tokens[j].Kind in [tkNewline, tkEOF]) do
      begin
        if PyNcIs(j, 'collections') then at := i;
        Inc(j);
      end;
    end;
    Inc(i);
  end;
  if at < 0 then Exit;
  PySubSnippet('from _pxxcollections import _pxxnamedtuple' + #10, Tokens[at].Line, b);
  PyTbInsert(at, b);
end;

procedure PySubNamedTuples(lo: Integer);
var i, j, k, p, c, e, d: Integer; nm, shown: AnsiString; b: TPyTokBuf; typed: Boolean;
begin
  i := TokCount - 5;
  while i >= lo do
  begin
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkAssign) and PyNcLineStart(i, lo) then
    begin
      p := PySubCallAt(i + 2, lo, 'namedtuple', 'collections');
      if p >= 0 then if Tokens[p].Kind = tkLParen then PySubSpellNames(p, lo);
      typed := p < 0;
      if typed then p := PySubCallAt(i + 2, lo, 'NamedTuple', 'typing')
      else if (Tokens[p].Kind = tkLParen) and not PySubNamesWritten(p) then p := -1;
      if (p >= 0) and (Tokens[p].Kind = tkLParen) then
      begin
        c := PySubClose(p);
        if Tokens[c + 1].Kind = tkNewline then
        begin
          nm := PyLexTokText(i);
          shown := PySubArgs(p, typed);
          PySubTupleAt(i, lo);
          PySubSnippet('class ' + nm + '(tuple):' + #10 + PySubTupleText(nm, shown), Tokens[i].Line, b);
          RemoveTokens(i, c + 2 - i);
          PyTbInsert(i, b);
        end;
      end;
    end
    else if (Tokens[i].Kind = tkClass) and PyNcLineStart(i, lo) and (Tokens[i + 2].Kind = tkLParen) then
    begin
      nm := PyLexTokText(i + 1);
      { `class C(Mixin, namedtuple(..))`: the call goes above the class }
      k := PySubTop(i + 3, PySubClose(i + 2), tkComma, '');
      while k > 0 do
      begin
        p := PySubCallAt(k + 1, lo, 'namedtuple', 'collections');
        if p >= 0 then
          if Tokens[p].Kind = tkLParen then
          begin
            c := PySubClose(p);
            PyTbInit(b);
            PyTbAdd(b, tkIdent, '_nt_' + nm, Tokens[i].Line);
            PyTbAdd(b, tkAssign, '', Tokens[i].Line);
            for j := k + 1 to c do PyTbTok(b, Tokens[j]);
            PyTbAdd(b, tkNewline, '', Tokens[i].Line);
            RemoveTokens(k + 2, c - k - 1);
            PyNcSetName(k + 1, '_nt_' + nm);
            p := PySubDecorated(i, lo);
            PyTbInsert(p, b);
            i := p + 1;
            nm := '';
            Break;
          end;
        k := PySubTop(k + 1, PySubClose(i + 2), tkComma, '');
      end;
      if nm = '' then begin Dec(i); Continue; end;
      p := PySubCallAt(i + 3, lo, 'namedtuple', 'collections');
      if (p >= 0) and (Tokens[p].Kind = tkLParen) then
      begin
        PySubSpellNames(p, lo);
        c := PySubClose(p);
        shown := PySubArgs(p, False);
        PySubTupleAt(i, lo);
        PySubSnippet('class _nt_' + nm + '(tuple):' + #10 + PySubTupleText(nm, nm), Tokens[i].Line, b);
        RemoveTokens(i + 4, c - i - 3);
        PyNcSetName(i + 3, '_nt_' + nm);
        PyTbInsert(PySubDecorated(i, lo), b);
      end
      else
      begin
        p := PySubCallAt(i + 3, lo, 'NamedTuple', 'typing');
        j := PySubBody(i);
        if (p >= 0) and (Tokens[p].Kind = tkRParen) and (j >= 0) then
        begin
          e := PyNcEnd(i);
          PySubN := 0;
          d := 1;
          for c := j to e - 2 do
            if Tokens[c].Kind = tkIndent then Inc(d)
            else if Tokens[c].Kind = tkDedent then Dec(d)
            else if (d = 1) and (Tokens[c].Kind = tkIdent) and (Tokens[c + 1].Kind = tkColon) and
                    PyNcLineStart(c, lo) then
            begin
              PySubAddField(c, PyLexTokText(c));
              PySubLo[2 * PySubN - 2] := c + 2;
              PySubHi[2 * PySubN - 2] := PySubExprEnd(c + 2);
              p := PySubHi[2 * PySubN - 2];
              if Tokens[p].Kind = tkAssign then
              begin
                PySubLo[2 * PySubN - 1] := p + 1;
                PySubHi[2 * PySubN - 1] := p + 1;
                while not (Tokens[PySubHi[2 * PySubN - 1]].Kind in [tkNewline, tkSemicolon]) do
                  Inc(PySubHi[2 * PySubN - 1]);
              end;
            end;
          PySubTupleAt(i, lo);
          PySubSnippet('class X:' + #10 + PySubTupleText(nm, nm), Tokens[i].Line, b);
          { without `class X : NEWLINE INDENT` and the DEDENT }
          p := 0;
          while b.T[p].Kind <> tkIndent do Inc(p);
          Inc(p);
          for c := p to b.N - 1 do b.T[c - p] := b.T[c];
          b.N := b.N - p;
          while b.T[b.N - 1].Kind <> tkDedent do Dec(b.N);
          Dec(b.N);
          PyTbInsert(j, b);
          if Tokens[i + 4].Kind = tkDot then RemoveTokens(i + 4, 2);
          PyNcSetName(i + 3, 'tuple');
        end;
      end;
    end;
    Dec(i);
  end;
end;

{ In [a, e): what builds the container part of self, `super().how(ARGS)`,
  `super(C, self).how(ARGS)` or `base.how(self, ARGS)`, at k: the '(' of ARGS
  and where ARGS begins, or False. }
function PySubIsInit(k: Integer; const base, how: AnsiString; out p, first: Integer): Boolean;
begin
  Result := False;
  if Tokens[k - 1].Kind = tkDot then Exit;
  if PyNcIs(k, 'super') and (Tokens[k + 1].Kind = tkLParen) then
  begin
    p := PySubClose(k + 1) + 1;
    if (Tokens[p].Kind <> tkDot) or not PyNcIs(p + 1, how) or (Tokens[p + 2].Kind <> tkLParen) then Exit;
    p := p + 2;
    first := p + 1;
    { super().__new__ is a static method: the class is its first argument }
    if how = '__new__' then
    begin
      if Tokens[first].Kind <> tkIdent then Exit;
      Inc(first);
      if Tokens[first].Kind = tkComma then Inc(first);
    end;
    Result := True;
  end
  else if PyNcIs(k, base) and (Tokens[k + 1].Kind = tkDot) and PyNcIs(k + 2, how) and
          (Tokens[k + 3].Kind = tkLParen) and (Tokens[k + 4].Kind = tkIdent) and
          (Tokens[k + 5].Kind in [tkComma, tkRParen]) then
  begin
    p := k + 3;
    first := k + 5;
    if Tokens[first].Kind = tkComma then Inc(first);
    Result := True;
  end;
end;

{ what makes a base's value: Counter by its pylib name, for a file with only
  `import collections` }
function PySubBaseFn(const base: AnsiString): AnsiString;
begin
  if base = 'Counter' then Result := 'pycounter_new' else Result := base;
end;

{ `pysub_take(self, base(ARGS))` for the tokens [k .. the ')' of p]; a base that
  is no builtin gets `super().__init__(ARGS)`. }
procedure PySubPutInit(k, p, first: Integer; const base: AnsiString; builtin: Boolean; line: Integer);
var c, j: Integer; b: TPyTokBuf; star: Boolean;
begin
  c := PySubClose(p);
  PyTbInit(b);
  if builtin then
  begin
    PyTbAdd(b, tkIdent, 'pysub_take', line);
    PyTbAdd(b, tkLParen, '', line);
    PyTbAdd(b, tkIdent, 'self', line);
    PyTbAdd(b, tkComma, '', line);
    if PySubTop(first, c, tkAssign, '') < 0 then PyTbAdd(b, tkIdent, PySubBaseFn(base), line)
    else PyTbAdd(b, tkIdent, base, line);
  end
  else
  begin
    PyTbAdd(b, tkIdent, 'super', line);
    PyTbAdd(b, tkLParen, '', line);
    PyTbAdd(b, tkRParen, '', line);
    PyTbAdd(b, tkDot, '', line);
    PyTbAdd(b, tkIdent, '__init__', line);
  end;
  PyTbAdd(b, tkLParen, '', line);
  { `*a` and `*a, **k`: the tuple holds one argument at most }
  star := builtin and (Tokens[first].Kind = tkStar) and (Tokens[first + 1].Kind = tkIdent) and
          (Tokens[first + 2].Kind in [tkComma, tkRParen]);
  if star then
  begin
    PyTbAdd(b, tkIdent, 'pysub_first', line);
    PyTbAdd(b, tkLParen, '', line);
    PyTbTok(b, Tokens[first + 1]);
    PyTbAdd(b, tkRParen, '', line);
  end
  else
    for j := first to c - 1 do PyTbTok(b, Tokens[j]);
  PyTbAdd(b, tkRParen, '', line);
  if builtin then PyTbAdd(b, tkRParen, '', line);
  if star and (first + 5 < c) and (Tokens[first + 3].Kind = tkStar) and (Tokens[first + 4].Kind = tkStar) then
  begin
    PyTbAdd(b, tkSemicolon, '', line);
    PyTbAdd(b, tkIdent, 'pysub_more', line);
    PyTbAdd(b, tkLParen, '', line);
    PyTbAdd(b, tkIdent, 'self', line);
    PyTbAdd(b, tkComma, '', line);
    PyTbTok(b, Tokens[first + 5]);
    PyTbAdd(b, tkRParen, '', line);
  end;
  RemoveTokens(k, c + 1 - k);
  PyTbInsert(k, b);
end;

{ The def __new__ at d of a class over base becomes its __init__. }
procedure PySubNewToInit(d: Integer; const base: AnsiString; builtin: Boolean);
var k, e, p, first, line, c: Integer; cls, obj: AnsiString; b: TPyTokBuf; ok: Boolean;
begin
  if (Tokens[d + 2].Kind <> tkLParen) or (Tokens[d + 3].Kind <> tkIdent) then Exit;
  e := PyNcEnd(d);
  if e < 0 then Exit;
  cls := PyLexTokText(d + 3);
  { every use of the class is in a base call, and that is returned or bound }
  obj := '';
  ok := True;
  k := d + 4;
  while k < e do
  begin
    if PySubIsInit(k, base, '__new__', p, first) then
    begin
      if Tokens[k - 1].Kind = tkAssign then
      begin
        if not (Tokens[k - 2].Kind = tkIdent) or not PyNcLineStart(k - 2, d) then ok := False;
        if (obj <> '') and (obj <> PyLexTokText(k - 2)) then ok := False;
        obj := PyLexTokText(k - 2);
      end
      else if not PyNcIs(k - 1, 'return') and (Tokens[k - 1].Kind <> tkExit) then ok := False;
      if not (Tokens[PySubClose(p) + 1].Kind in [tkNewline, tkSemicolon]) then ok := False;
      k := first;
      Continue;
    end;
    if PyNcIs(k, cls) and (Tokens[k - 1].Kind <> tkDot) then ok := False;
    Inc(k);
  end;
  if not ok then Exit;
  k := e - 1;
  while k > d do
  begin
    line := Tokens[k].Line;
    if PySubIsInit(k, base, '__new__', p, first) then
    begin
      c := PySubClose(p) + 1;
      PyTbInit(b);
      if Tokens[k - 1].Kind = tkAssign then
      begin
        PyTbAdd(b, tkSemicolon, '', line);
        PyTbTok(b, Tokens[k - 2]);
        PyTbTok(b, Tokens[k - 1]);
        PyTbAdd(b, tkIdent, 'self', line);
        PyTbInsert(c, b);
        PySubPutInit(k, p, first, base, builtin, line);
        RemoveTokens(k - 2, 2);
        k := k - 2;
      end
      else
      begin
        PyTbAdd(b, tkSemicolon, '', line);
        PyTbTok(b, Tokens[k - 1]);
        PyTbInsert(c, b);
        PySubPutInit(k, p, first, base, builtin, line);
        RemoveTokens(k - 1, 1);
        k := k - 1;
      end;
    end
    else if (obj <> '') and PyNcIs(k, obj) and (Tokens[k + 1].Kind in [tkNewline, tkSemicolon]) and
            (PyNcIs(k - 1, 'return') or (Tokens[k - 1].Kind = tkExit)) then
      RemoveTokens(k, 1);
    Dec(k);
  end;
  PyNcSetName(d + 1, '__init__');
  PyNcSetName(d + 3, 'self');
end;

{ `__getattr__ = dict.__getitem__` in the body [j, e) of a class over base:
  a def that calls it. }
procedure PySubAliases(j, e: Integer; const base: AnsiString);
var k, d: Integer; nm, pars, args: AnsiString; b: TPyTokBuf;
begin
  d := 0;
  for k := e - 1 downto j do
    if Tokens[k].Kind = tkDedent then Inc(d)
    else if Tokens[k].Kind = tkIndent then Dec(d)
    else if (d = 1) and (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkAssign) and
            PyNcIs(k + 2, base) and (Tokens[k + 3].Kind = tkDot) and (Tokens[k + 4].Kind = tkIdent) and
            (Tokens[k + 5].Kind = tkNewline) and PyNcLineStart(k, j) then
    begin
      nm := PyLexTokText(k + 4);
      if (nm = '__getitem__') or (nm = '__delitem__') or (nm = '__contains__') then
      begin
        pars := 'self, k'; args := pars;
      end
      else if (nm = '__setitem__') or (nm = 'setdefault') then
      begin
        pars := 'self, k, v'; args := pars;
      end
      else if nm = 'get' then
      begin
        pars := 'self, k, v=None'; args := 'self, k, v';
      end
      else if (nm = '__len__') or (nm = 'keys') or (nm = 'values') or (nm = 'items') or (nm = 'clear') or
              (nm = 'reverse') then
      begin
        pars := 'self'; args := pars;
      end
      else if (nm = 'append') or (nm = 'extend') or (nm = 'remove') or (nm = 'count') or (nm = 'add') or
              (nm = 'discard') then
      begin
        pars := 'self, k'; args := pars;
      end
      else if nm = 'insert' then
      begin
        pars := 'self, k, v'; args := pars;
      end
      else if (nm = 'pop') and (base = 'list') then
      begin
        pars := 'self, k=-1'; args := 'self, k';
      end
      else Continue;
      if PyNcIs(k, '__getattr__') and (nm = 'get') then
      begin
        pars := 'self, k'; args := pars;
      end;
      PySubSnippet('def ' + PyLexTokText(k) + '(' + pars + '):' + #10 +
                   '    return ' + base + '.' + nm + '(' + args + ')' + #10, Tokens[k].Line, b);
      RemoveTokens(k, 6);
      PyTbInsert(k, b);
    end;
end;


function PySubClassNamed(lo: Integer; const nm: AnsiString): Boolean;
var i: Integer;
begin
  Result := False;
  for i := lo to TokCount - 2 do
    if (Tokens[i].Kind = tkClass) and PyNcIs(i + 1, nm) then begin Result := True; Exit; end;
end;

{ `class LRU(OrderedDict[K, V], Generic[K, V])` says no more to the program than
  `class LRU(OrderedDict)`: what is between the brackets goes, and a Generic
  that is not alone. }
procedure PySubBaseArgs(lo, i: Integer);
var p, c, q, r: Integer; nm: AnsiString;
begin
  p := i + 3;
  c := PySubClose(i + 2);
  while p < c do
  begin
    q := p;
    while (Tokens[q].Kind = tkIdent) and (Tokens[q + 1].Kind = tkDot) do q := q + 2;
    if (Tokens[q].Kind = tkIdent) and (Tokens[q + 1].Kind = tkLBrack) then
    begin
      nm := PyLexTokText(q);
      { typing's own spelling: `class Env(Dict[str, Any])` }
      if ((nm = 'Dict') or (nm = 'List') or (nm = 'Set') or (nm = 'Tuple') or (nm = 'FrozenSet')) and
         ((q = p + 2) and PyNcIs(p, 'typing') or (q = p) and not PySubClassNamed(lo, nm)) then
      begin
        nm := LowerCase(nm);
        PyNcSetName(q, nm);
        if q > p then
        begin
          RemoveTokens(p, q - p);
          c := PySubClose(i + 2);
          q := p;
        end;
      end;
      r := PySubClose(q + 1);
      if (nm = 'Generic') and (p > i + 3) and (r < c) then
      begin
        RemoveTokens(p - 1, r - p + 2);
        c := PySubClose(i + 2);
        Inc(p, -1);
      end
      else if (nm = 'Generic') and (p = i + 3) and (r < c) and (Tokens[r + 1].Kind = tkComma) then
      begin
        RemoveTokens(p, r - p + 2);
        c := PySubClose(i + 2);
        Continue;
      end
      else if PySubIsCollBase(nm) or (nm = 'list') or (nm = 'dict') or (nm = 'set') or (nm = 'tuple') or
              (nm = 'frozenset') or
              { a generic class of the program, `Serializer[T]` }
              ((nm <> 'Generic') and (nm <> 'Protocol') and (nm <> 'NamedTuple') and (nm <> 'TypedDict') and
               (r > 0) and (Tokens[q + 2].Kind in [tkIdent, tkString, tkNil]) and
               not (Tokens[q + 3].Kind in [tkPlus, tkMinus, tkStar, tkLParen])) then
      begin
        RemoveTokens(q + 1, r - q);
        c := PySubClose(i + 2);
      end;
    end;
    { past this base }
    while p < c do
    begin
      if Tokens[p].Kind in [tkLParen, tkLBrack, tkBegin] then p := PySubClose(p);
      Inc(p);
      if Tokens[p - 1].Kind = tkComma then Break;
    end;
  end;
end;

procedure PySubBuiltins(lo: Integer);
var pNt: Integer; i, j, k, e, d, p, first, init, new, line: Integer; base: AnsiString; b: TPyTokBuf;
    sole, builtin, took, star, both: Boolean; text: AnsiString;

  { the parameters of the def at d behind the first, as a call passes them on }
  function PassOn(d: Integer): AnsiString;
  var k, z, n: Integer; behind: Boolean;
  begin
    Result := '';
    behind := False;
    z := PySubClose(d + 2);
    k := PySubTop(d + 3, z, tkComma, '');
    while (k > 0) and (k + 1 < z) do
    begin
      Inc(k);
      if Result <> '' then Result := Result + ', ';
      if Tokens[k].Kind = tkPow then Result := Result + '**' + PyLexTokText(k + 1)
      else if (Tokens[k].Kind = tkStar) and (Tokens[k + 1].Kind = tkStar) then Result := Result + '**' + PyLexTokText(k + 2)
      else if Tokens[k].Kind = tkStar then
      begin
        behind := True;
        if Tokens[k + 1].Kind = tkIdent then Result := Result + '*' + PyLexTokText(k + 1)
        else if Result <> '' then Delete(Result, Length(Result) - 1, 2);
      end
      else if behind then Result := Result + PyLexTokText(k) + '=' + PyLexTokText(k)
      else if Tokens[k].Kind = tkIdent then Result := Result + PyLexTokText(k);
      n := PySubTop(k, z, tkComma, '');
      k := n;
    end;
  end;


  { `class T(Mixin, tuple)`, the built-in at p: the mixins of this file
    construct nothing }
  function MixinsPlain: Boolean;
  var k, c: Integer;
  begin
    Result := True;
    for k := i + 3 to PySubClose(i + 2) - 1 do
      if (Tokens[k].Kind = tkIdent) and (k <> p) then
      begin
        if PyNcIs(k, 'Generic') or PyNcIs(k, 'ABC') then Continue;
        c := PySubClassAt(PyLexTokText(k), lo);
        if c < 0 then
        begin
          if Pos(':' + PyLexTokText(k) + ':', ':' + PyBareNames) > 0 then Continue;
          Result := False;
          Exit;
        end;
        if (Tokens[c + 2].Kind = tkLParen) and (Tokens[c + 3].Kind <> tkRParen) and
           not (PyNcIs(c + 3, 'object') and (Tokens[c + 4].Kind = tkRParen)) then Result := False;
        if (PySubOwnDef(c, '__init__', lo) >= 0) or (PySubOwnDef(c, '__new__', lo) >= 0) then Result := False;
      end
      else if not (Tokens[k].Kind in [tkComma, tkIdent]) then Result := False;
  end;

  procedure Defs;
  var k: Integer;
  begin
    e := PyNcEnd(i);
    init := -1;
    new := -1;
    d := 1;
    for k := j to e - 2 do
      if Tokens[k].Kind = tkIndent then Inc(d)
      else if Tokens[k].Kind = tkDedent then Dec(d)
      else if (d = 1) and (Tokens[k].Kind = tkFunction) then
        if PyNcIs(k + 1, '__init__') then init := k
        else if PyNcIs(k + 1, '__new__') then new := k;
  end;

begin
  i := TokCount - 5;
  while i >= lo do
  begin
    if (Tokens[i].Kind = tkClass) and PyNcLineStart(i, lo) and (Tokens[i + 2].Kind = tkLParen) then
    begin
      PySubBaseArgs(lo, i);
      j := PySubBody(i);
      p := i + 3;
      sole := Tokens[i + 4].Kind = tkRParen;
      builtin := False;
      if PyNcIs(p, 'collections') and (Tokens[p + 1].Kind = tkDot) and PySubIsCollBase(PyLexTokText(p + 2)) then
      begin
        RemoveTokens(p, 2);
        sole := Tokens[p + 1].Kind = tkRParen;
        j := PySubBody(i);
      end;
      while (Tokens[p].Kind = tkIdent) and (Tokens[p + 1].Kind in [tkComma, tkRParen]) and not builtin do
      begin
        base := PyLexTokText(p);
        builtin := PySubIsCollBase(base) or (base = 'list') or (base = 'dict') or (base = 'set') or (base = 'tuple') or
                   (base = 'frozenset') or (base = 'bytes') or (base = 'bytearray');
        if not builtin then
          if (Tokens[p + 1].Kind = tkRParen) or (Copy(base, 1, 4) = '_nt_') then Break else p := p + 2;
      end;
      if (j >= 0) and not builtin then
      begin
        { `list.__init__(self, xs)` in a class over a class over list }
        pNt := p;
        k := PyNcEnd(i) - 1;
        while k > j do
        begin
          if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkDot) and (Tokens[k - 1].Kind <> tkDot) and
             PyNcIs(k + 2, '__init__') then
          begin
            text := PyLexTokText(k);
            if (text = 'list') or (text = 'dict') or (text = 'set') then
              if PySubIsInit(k, text, '__init__', p, first) then
                PySubPutInit(k, p, first, text, True, Tokens[k].Line);
          end;
          Dec(k);
        end;
        p := pNt;
      end;
      if (j >= 0) and builtin then
      begin
        line := Tokens[i].Line;
        if (base = 'tuple') or (base = 'frozenset') then PyNcSetName(p, 'list');
        if PySubIsCollBase(base) and (base <> 'deque') then PyNcSetName(p, 'dict');
        Defs;
        if (new >= 0) and (init < 0) and sole then
        begin
          PySubNewToInit(new, base, True);
          Defs;
        end;
        if not sole and (init < 0) and (new < 0) then
        begin
          sole := MixinsPlain;
        end;
        both := False;
        if (new >= 0) and (init >= 0) and sole and ((base = 'tuple') or (base = 'frozenset') or (base = 'bytes')) then
        begin
          { both: __init__ runs what __new__ says first, with its own arguments }
          PySubNewToInit(new, base, True);
          if PyNcIs(new + 1, '__init__') then
          begin
            both := True;
            PyNcSetName(new + 1, '_pxx_init1');
            Defs;
            PySubSnippet('self._pxx_init1(' + PassOn(init) + ')' + #10, line, b);
            PyTbInsert(PySubBody(init), b);
            Defs;
          end;
        end;
        PySubAliases(j, e, base);
        Defs;
        { `tuple.__len__(self)` }
        if (base = 'tuple') or (base = 'frozenset') or PySubIsCollBase(base) and (base <> 'deque') then
          for k := j to e - 5 do
            if PyNcIs(k, base) and (Tokens[k + 1].Kind = tkDot) and not PyNcIs(k + 2, '__init__') and
               (Tokens[k + 3].Kind = tkLParen) and PyNcIs(k + 4, 'self') then
              if PySubIsCollBase(base) then PyNcSetName(k, 'dict') else PyNcSetName(k, 'list');
        took := False;
        k := e - 1;
        while k > j do
        begin
          if PySubIsInit(k, base, '__init__', p, first) and (sole or not PyNcIs(k, 'super')) then
            PySubPutInit(k, p, first, base, True, Tokens[k].Line);
          Dec(k);
        end;
        Defs;
        if (base = 'tuple') or (base = 'set') or (base = 'frozenset') or (base = 'defaultdict') then
        begin
          PySubSnippet('def __pxx_is_' + base + '__(self):' + #10 + '    pass' + #10, line, b);
          PyTbInsert(j, b);
          Defs;
        end;
        if init >= 0 then
        begin
          if ((base = 'set') or (base = 'tuple') or (base = 'frozenset') or (base = 'bytes')) and not both then
          begin
            p := PyNcEnd(init);
            for k := init to p - 1 do if PyNcIs(k, 'pysub_take') then took := True;
            if not took and (p >= 0) then
            begin
              { __new__ of an immutable one takes the argument whatever the
                __init__ does }
              if (base <> 'set') and (Tokens[init + 4].Kind = tkComma) and (Tokens[init + 5].Kind = tkIdent) then
                PySubSnippet('pysub_take(self, ' + base + '(' + PyLexTokText(init + 5) + '))' + #10, line, b)
              else
                PySubSnippet('pysub_take(self, ' + base + '())' + #10, line, b);
              PyTbInsert(PySubBody(init), b);
            end;
          end;
        end
        else if (new < 0) and sole then
        begin
          if base = 'defaultdict' then
            PySubSnippet('def __init__(self, factory=None, items=(), **kw):' + #10 +
                         '    pysub_take(self, defaultdict(factory, items))' + #10 +
                         '    if kw:' + #10 +
                         '        pysub_more(self, kw)' + #10, line, b)
          else if base = 'deque' then
            PySubSnippet('def __init__(self, items=(), maxlen=None):' + #10 +
                         '    pysub_take(self, deque(items, maxlen))' + #10, line, b)
          else if PySubIsCollBase(base) then
            PySubSnippet('def __init__(self, items=(), **kw):' + #10 +
                         '    pysub_take(self, ' + PySubBaseFn(base) + '(items))' + #10 +
                         '    if kw:' + #10 +
                         '        pysub_more(self, ' + PySubBaseFn(base) + '(kw))' + #10, line, b)
          else if base = 'dict' then
            PySubSnippet('def __init__(self, items=(), **kw):' + #10 +
                         '    pysub_take(self, dict(items))' + #10 +
                         '    if kw:' + #10 +
                         '        pysub_more(self, kw)' + #10, line, b)
          else
            PySubSnippet('def __init__(self, items=()):' + #10 +
                         '    pysub_take(self, ' + base + '(items))' + #10, line, b);
          PyTbInsert(j, b);
        end;
      end
      else if (j >= 0) and (Copy(base, 1, 4) = '_nt_') and (sole or MixinsPlain) then
      begin
        Defs;
        if (new >= 0) and (init < 0) then PySubNewToInit(new, base, False);
      end
      else if (j >= 0) and sole and (Pos(':' + base + ':', PyNtNames) > 0) then
      begin
        { a namedtuple's __new__ takes the arguments whatever this __init__ does }
        Defs;
        took := init < 0;
        if not took then
          for k := init to PyNcEnd(init) - 1 do
            if PyNcIs(k, '__init__') and (Tokens[k - 1].Kind = tkDot) then took := True;
        if not took then
        begin
          line := Tokens[i].Line;
          text := 'super().__init__(';
          p := PySubClose(init + 2);
          star := False;
          k := init + 4;
          while k < p do
          begin
            Inc(k);                      { the comma }
            if k >= p then Break;
            if (Tokens[k].Kind = tkStar) and (Tokens[k + 1].Kind = tkStar) then
            begin
              { with the fields named in front it has to be empty }
              if Pos('(, ', text) = 0 then text := text + ', **' + PyLexTokText(k + 2);
            end
            else if Tokens[k].Kind = tkStar then
            begin
              star := True;
              if Tokens[k + 1].Kind = tkIdent then text := text + ', *' + PyLexTokText(k + 1);
            end
            else if star then text := text + ', ' + PyLexTokText(k) + '=' + PyLexTokText(k)
            else text := text + ', ' + PyLexTokText(k);
            d := 0;
            while (k < p) and not ((d = 0) and (Tokens[k].Kind = tkComma)) do
            begin
              if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
              else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d);
              Inc(k);
            end;
          end;
          text := text + ')';
          k := Pos('(, ', text);
          if k > 0 then Delete(text, k + 1, 2);
          PySubSnippet(text + #10, line, b);
          PyTbInsert(PySubBody(init), b);
        end;
      end;
    end;
    Dec(i);
  end;
end;

{ `Counter(a=1, b=2)` / `OrderedDict(a=1)`: the keywords are the items }
{ Does this file have a class of token k's name? }
function PySubClassHere(k, lo: Integer): Boolean;
var c: Integer; nm: AnsiString;
begin
  Result := False;
  nm := PyLexTokText(k);
  for c := lo to TokCount - 2 do
    if (Tokens[c].Kind = tkClass) and PyNcIs(c + 1, nm) then begin Result := True; Exit; end;
end;

procedure PySubDocTok(i, lo, line: Integer; var b: TPyTokBuf); forward;

{ `C.go.__name__` for a def of class C, and `d.update(k=v)`, for a dict that is a
  class attribute, which is `d.update(dict(k=v))`. }
procedure PySubMemberNames(lo: Integer);
var i, c, k, e, o: Integer; own: Boolean; nm: AnsiString; b: TPyTokBuf;
begin
  own := False;
  for i := lo to TokCount - 3 do
    if (Tokens[i].Kind = tkFunction) and PyNcIs(i + 1, 'update') then own := True;
  for i := TokCount - 6 downto lo + 1 do
    if Tokens[i].Kind = tkDot then
      if PyNcIs(i + 1, 'update') and (Tokens[i + 2].Kind = tkLParen) then
      begin
        { `C.d.update(..)` and `C().d.update(..)`; elsewhere the parser knows a dict }
        if own or (Tokens[i + 3].Kind <> tkIdent) or (Tokens[i + 4].Kind <> tkAssign) or (i - 4 < lo) or
           (Tokens[i - 2].Kind <> tkDot) then Continue;
        k := i - 3;
        if (Tokens[k].Kind = tkRParen) and (Tokens[k - 1].Kind = tkLParen) then k := k - 2;
        if (Tokens[k].Kind <> tkIdent) or not PySubClassHere(k, lo) then Continue;
        PyTbInit(b);
        PyTbAdd(b, tkRParen, '', Tokens[i].Line);
        PyTbInsert(PySubClose(i + 2), b);
        PyTbInit(b);
        PyTbAdd(b, tkIdent, 'dict', Tokens[i].Line);
        PyTbAdd(b, tkLParen, '', Tokens[i].Line);
        PyTbInsert(i + 3, b);
      end
      else if (Tokens[i - 1].Kind = tkIdent) and (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkDot) and
              (PyNcIs(i + 3, '__name__') or PyNcIs(i + 3, '__qualname__') or PyNcIs(i + 3, '__doc__') or
               ((Tokens[i + 3].Kind = tkIdent) and (Copy(PyLexTokText(i + 3), 1, 2) <> '__'))) and (i - 2 >= lo) and
              (Tokens[i - 2].Kind <> tkDot) then
      begin
        for c := i - 4 downto lo do      { the nearest: a name can be redefined }
          if (Tokens[c].Kind = tkClass) and PyNcIs(c + 1, PyLexTokText(i - 1)) and PyNcLineStart(c, lo) then
          begin
            e := PyNcEnd(c);
            for k := c to e - 2 do
              if (Tokens[k].Kind = tkFunction) and
                 (PyNcIs(k + 1, PyLexTokText(i + 1)) or
                  PyNcIs(k + 1, '_pxxm_' + PyLexTokText(i - 1) + '_' + PyLexTokText(i + 1))) and PySubInClassBody(k, lo) then
              begin
                nm := PyLexTokText(i + 1);
                if PyNcIs(i + 3, '__qualname__') then
                begin
                  nm := PyLexTokText(i - 1) + '.' + nm;
                  o := PySubOuter(c, lo);
                  while o >= 0 do
                  begin
                    if Tokens[o].Kind = tkFunction then nm := PyLexTokText(o + 1) + '.<locals>.' + nm
                    else if Tokens[o].Kind = tkClass then nm := PyLexTokText(o + 1) + '.' + nm;
                    o := PySubOuter(o, lo);
                  end;
                end;
                if Copy(PyLexTokText(i + 3), 1, 2) <> '__' then
                begin
                  { an attribute of the function: `C.go.tag = 1` }
                  PySubSnippet('pymeth_of(' + PyLexTokText(i - 1) + ', "' + PyLexTokText(i + 1) + '")'#10, Tokens[i].Line, b);
                  while b.T[b.N - 1].Kind <> tkRParen do Dec(b.N);
                  RemoveTokens(i - 1, 3);
                  PyTbInsert(i - 1, b);
                  Break;
                end;
                if PyNcIs(i + 3, '__doc__') then PySubDocTok(k, lo, Tokens[i].Line, b)
                else PySubSnippet('"' + nm + '"', Tokens[i].Line, b);
                b.N := 1;
                RemoveTokens(i - 1, 5);
                PyTbInsert(i - 1, b);
                Break;
              end;
            Break;
          end;
      end;
end;

{ Does this source give `nm` a meaning of its own: a def, a class, an import, a
  variable, or a parameter of a def that `at` is in? }
function PySubNameRebound(const nm: AnsiString; lo, at: Integer): Boolean;
var i, hdrEnd, defEnd: Integer;
begin
  Result := True;
  hdrEnd := 0;
  defEnd := 0;
  for i := lo to TokCount - 2 do
  begin
    if (Tokens[i].Kind = tkFunction) and (Tokens[i + 2].Kind = tkLParen) then
    begin
      hdrEnd := PySubClose(i + 2);
      defEnd := PyNcEnd(i);
      if defEnd < 0 then defEnd := TokCount;      { a one-line body }
    end;
    if (i = lo) or (PyLexTokText(i) <> nm) then Continue;
    if (Tokens[i - 1].Kind in [tkFunction, tkClass, tkFor]) or PyNcIs(i - 1, 'as') or PyNcIs(i - 1, 'import') then Exit;
    if (i < hdrEnd) and (at > i) and (at < defEnd) and (Tokens[i - 1].Kind in [tkLParen, tkComma, tkStar, tkPow]) then Exit;
    if (Tokens[i + 1].Kind = tkAssign) and (i >= hdrEnd) and not (Tokens[i - 1].Kind in [tkLParen, tkComma, tkColon, tkDot]) then Exit;
  end;
  Result := False;
end;

{ `int.__name__`, `print.__qualname__`, `len.__module__`: the names of the built-in
  types and functions. }
procedure PySubBuiltinNames(lo: Integer);
const names = ':int:str:float:bool:complex:bytes:bytearray:list:tuple:dict:set:frozenset:object:type:range:slice:' +
              'memoryview:property:staticmethod:classmethod:super:enumerate:zip:map:filter:reversed:' +
              'abs:all:any:ascii:bin:callable:chr:compile:delattr:dir:divmod:eval:exec:format:getattr:globals:' +
              'hasattr:hash:hex:id:input:isinstance:issubclass:iter:len:locals:max:min:next:oct:ord:pow:print:' +
              'repr:round:setattr:sorted:sum:vars:';
var i: Integer; nm: AnsiString; b: TPyTokBuf;
begin
  for i := TokCount - 3 downto lo + 1 do
    if (Tokens[i].Kind = tkDot) and (PyNcIs(i + 1, '__name__') or PyNcIs(i + 1, '__qualname__') or PyNcIs(i + 1, '__module__')) and
       ((i - 2 < lo) or (Tokens[i - 2].Kind <> tkDot)) then
    begin
      nm := PyLexTokText(i - 1);
      if (nm = '') or (Pos(':' + nm + ':', names) = 0) or PySubNameRebound(nm, lo, i) then Continue;
      if PyNcIs(i + 1, '__module__') then nm := 'builtins';
      PySubSnippet('"' + nm + '"', Tokens[i].Line, b);
      b.N := 1;
      RemoveTokens(i - 1, 3);
      PyTbInsert(i - 1, b);
    end;
end;

{ `f(a, b,)` is `f(a, b)`. }
procedure PySubCallCommas(lo: Integer);
const Words = ':yield:assert:del:is:lambda:elif:case:await:match:with:for:as:from:global:nonlocal:type:';
var i, k, n: Integer; st: array of Integer;
begin
  { st: the open brackets, by a stack }
  SetLength(st, 256);
  n := 0;
  i := lo + 1;
  if i < 1 then i := 1;
  while i < TokCount - 1 do
  begin
    if Tokens[i].Kind in [tkLParen, tkLBrack, tkBegin] then
    begin
      if n >= Length(st) then SetLength(st, 2 * n);
      st[n] := i;
      Inc(n);
    end
    else if Tokens[i].Kind in [tkRParen, tkRBrack, tkEnd] then
    begin
      if n > 0 then
      begin
        Dec(n);
        k := st[n];
        if (Tokens[i].Kind = tkRParen) and (Tokens[i - 1].Kind = tkComma) and (k > 0) and (i > k + 2) then
          if (Tokens[k].Kind = tkLParen) and
             ((Tokens[k - 1].Kind in [tkRParen, tkRBrack]) or
              ((Tokens[k - 1].Kind = tkIdent) and (Pos(':' + PyLexTokText(k - 1) + ':', Words) = 0))) then
          begin
            RemoveTokens(i - 1, 1);
            Continue;     { the token at i is the one behind the bracket }
          end;
      end;
    end;
    Inc(i);
  end;
end;

{ `f(x).k = 1, 2` is `f(x).k = (1, 2)`, and `f(x).k, y = v` takes the parts in
  names of its own first. }
procedure PySubCallTargets(lo: Integer);
var i, j, k, e, n, nCalls: Integer; hasCall, ok, comma: Boolean;
    tLo, tHi: array[0..15] of Integer;
    nm: array[0..15] of AnsiString;
    left: AnsiString; b, v: TPyTokBuf;

  { the end of the target at k, `a.b(c)[d].e`; -1 for anything else }
  function Target(k: Integer; out call: Boolean): Integer;
  begin
    Result := -1;
    call := False;
    if Tokens[k].Kind <> tkIdent then Exit;
    Inc(k);
    while Tokens[k].Kind in [tkDot, tkLParen, tkLBrack] do
      if Tokens[k].Kind = tkDot then k := k + 2
      else
      begin
        if Tokens[k].Kind = tkLParen then call := True;
        k := PySubClose(k) + 1;
      end;
    if Tokens[k - 1].Kind <> tkRParen then Result := k;
  end;

begin
  for i := TokCount - 6 downto lo + 1 do
  begin
    if (Tokens[i].Kind <> tkIdent) or not (Tokens[i - 1].Kind in [tkNewline, tkIndent, tkDedent, tkColon]) then Continue;
    n := 0;
    nCalls := 0;
    ok := True;
    k := i;
    while ok and (n < 16) do
    begin
      if Tokens[k].Kind = tkStar then Inc(k);
      e := Target(k, hasCall);
      if e < 0 then ok := False
      else
      begin
        tLo[n] := k;
        tHi[n] := e;
        if hasCall then Inc(nCalls);
        Inc(n);
        k := e;
        if Tokens[k].Kind <> tkComma then Break;
        Inc(k);
        if Tokens[k].Kind = tkAssign then Break;
      end;
    end;
    if not ok or (nCalls = 0) or (Tokens[k].Kind <> tkAssign) then Continue;
    { the value: to the end of the statement, no second `=` }
    comma := False;
    j := k + 1;
    while not (Tokens[j].Kind in [tkNewline, tkSemicolon, tkEOF, tkAssign]) do
    begin
      if Tokens[j].Kind = tkComma then comma := True;
      if Tokens[j].Kind in [tkRParen, tkRBrack, tkEnd] then Break;   { `def f(a: g(x).k = 1)` }
      if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then j := PySubClose(j) + 1 else Inc(j);
    end;
    if (Tokens[j].Kind in [tkAssign, tkEOF, tkRParen, tkRBrack, tkEnd]) or PyNcIs(k + 1, 'yield') then Continue;
    if (n = 1) and (Tokens[k - 1].Kind <> tkComma) then
    begin
      if not comma then Continue;
      PyLexSnippet('()'#10, Tokens[i].Line, b);
      PyTbInit(v);
      PyTbTok(v, b.T[1]);
      PyTbInsert(j, v);
      PyTbInit(v);
      PyTbTok(v, b.T[0]);
      PyTbInsert(k + 1, v);
      Continue;
    end;
    if Tokens[i - 1].Kind = tkColon then Continue;
    { behind the statement: `target = part`, in the order of the text }
    PyTbInit(v);
    left := '';
    for e := 0 to n - 1 do
    begin
      nm[e] := PyHiddenName('part');
      if Tokens[tLo[e] - 1].Kind = tkStar then left := left + '*';
      left := left + nm[e] + ', ';
      PyLexSnippet('x; y = ' + nm[e] + #10, Tokens[i].Line, b);
      PyTbTok(v, b.T[1]);
      for k := tLo[e] to tHi[e] - 1 do PyTbTok(v, Tokens[k]);
      PyTbTok(v, b.T[3]);
      PyTbTok(v, b.T[4]);
    end;
    PyTbInsert(j, v);
    PyLexSnippet(left + '= x'#10, Tokens[i].Line, b);
    PyTbInit(v);
    for k := 0 to b.N - 1 do
      if b.T[k].Kind = tkAssign then Break else PyTbTok(v, b.T[k]);
    k := tHi[n - 1];
    if Tokens[k].Kind = tkComma then Inc(k);
    RemoveTokens(i, k - i);
    PyTbInsert(i, v);
  end;
end;

{ `def f(self: T, ..)` says nothing of self that the class does not;
  `object.__getattr__` is not there: an AttributeError when it is called. }
procedure PySubSelfAnn(lo: Integer);
var i, k, e, d: Integer; b: TPyTokBuf; seen: Boolean;
begin
  seen := False;
  for i := TokCount - 6 downto lo + 1 do
    if (Tokens[i].Kind = tkFunction) and (Tokens[i + 2].Kind = tkLParen) and (Tokens[i + 4].Kind = tkColon) and
       (PyNcIs(i + 3, 'self') or PyNcIs(i + 3, 'cls')) then
    begin
      if not PySubInClassBody(i, lo) then Continue;
      e := PySubClose(i + 2);
      k := i + 5;
      while (k < e) and not (Tokens[k].Kind in [tkComma, tkAssign]) do
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then k := PySubClose(k) + 1 else Inc(k);
      if k <= e then RemoveTokens(i + 4, k - (i + 4));
    end
    else if (Tokens[i].Kind = tkGt) and (Tokens[i - 1].Kind = tkMinus) and (Tokens[i + 1].Kind = tkNil) and
            (Tokens[i + 2].Kind = tkPipe) then
    begin
      { `-> None | str:` is `-> str | None:` }
      k := i + 3;
      while not (Tokens[k].Kind in [tkColon, tkNewline, tkEOF]) do
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then k := PySubClose(k) + 1 else Inc(k);
      if Tokens[k].Kind <> tkColon then Continue;
      PyTbInit(b);
      PyTbTok(b, Tokens[i + 2]);
      PyTbTok(b, Tokens[i + 1]);
      PyTbInsert(k, b);
      RemoveTokens(i + 1, 2);
    end
    else if (Tokens[i].Kind = tkAt) and
            (PyNcIs(i + 1, 'dataclass') and (Tokens[i + 2].Kind = tkLParen) and
             (Tokens[i + 3].Kind in [tkPow, tkStar]) or
             PyNcIs(i + 3, 'dataclass') and (Tokens[i + 2].Kind = tkDot) and (Tokens[i + 4].Kind = tkLParen) and
             (Tokens[i + 5].Kind in [tkPow, tkStar])) then
    begin
      { `@dataclass(**KW)`, KW = {"slots": True} for the newer versions }
      k := i + 2;
      if Tokens[k].Kind = tkDot then k := i + 4;
      e := PySubClose(k);
      if (Tokens[e - 1].Kind = tkIdent) and (Tokens[e - 2].Kind in [tkPow, tkStar]) then RemoveTokens(k, e + 1 - k);
    end
    else if PyNcIs(i, 'object') and (Tokens[i + 1].Kind = tkDot) and PyNcIs(i + 2, '__getattr__') and
            (Tokens[i + 3].Kind = tkLParen) and (Tokens[i - 1].Kind <> tkDot) then
    begin
      RemoveTokens(i + 1, 2);
      PyNcSetName(i, '_pxxnoga');
      seen := True;
    end;
  if not seen then Exit;
  d := PySubTopLine(lo);
  PySubSnippet('def _pxxnoga(o, n):' + #10 + '    raise AttributeError("type object ''object'' has no attribute ''__getattr__''")' + #10,
    Tokens[d].Line, b);
  PySubInsertTop(d, lo, b);
end;

{ An `if` that asks for Windows: `sys.platform == "win32"`,
  `sys.platform.startswith("win")`, `os.name == "nt"`, `typing.TYPE_CHECKING` or a name that is bound
  once, to one of these, and what is joined to it with `and`, is `if False`, and
  its imports need not be there. }
procedure PySubNotWindows(lo: Integer);
var i, k, z, br, n: Integer; names, typ, w: AnsiString; no: Boolean;

  { the end of a question for Windows at k, or -1 }
  function Asks(k: Integer): Integer;
  var w: AnsiString;
  begin
    Result := -1;
    if (k < TokCount - 8) and (Tokens[k].Kind = tkIdent) then
    begin
      if (names <> '') and (Pos(':' + PyLexTokText(k) + ':', names) > 0) and
         not (Tokens[k + 1].Kind in [tkDot, tkLParen, tkLBrack]) then Result := k + 1
      else if (Tokens[k + 1].Kind = tkDot) and PyNcIs(k + 2, 'TYPE_CHECKING') and
              (Pos(':' + PyLexTokText(k) + ':', typ) > 0) then Result := k + 3
      else if (Tokens[k + 1].Kind = tkDot) and (Tokens[k + 3].Kind = tkEq) and (Tokens[k + 4].Kind = tkString) then
      begin
        w := GetTokenStr(k + 4);
        if PyNcIs(k, 'sys') and PyNcIs(k + 2, 'platform') and ((w = 'win32') or (w = 'cygwin')) or
           PyNcIs(k, 'os') and PyNcIs(k + 2, 'name') and (w = 'nt') then Result := k + 5;
      end
      else if PyNcIs(k, 'sys') and (Tokens[k + 1].Kind = tkDot) and PyNcIs(k + 2, 'platform') and
              (Tokens[k + 3].Kind = tkDot) and PyNcIs(k + 4, 'startswith') and (Tokens[k + 5].Kind = tkLParen) and
              (Tokens[k + 6].Kind = tkString) and (Tokens[k + 7].Kind = tkRParen) then
      begin
        w := GetTokenStr(k + 6);
        if (w = 'win') or (w = 'win32') or (w = 'cygwin') then Result := k + 8;
      end;
    end;
  end;

begin
  names := '';
  typ := ':typing:';     { and `import typing as t` }
  for i := lo + 1 to TokCount - 4 do
    if (Tokens[i].Kind = tkUses) and PyNcIs(i + 1, 'typing') and PyNcIs(i + 2, 'as') then
      typ := typ + PyLexTokText(i + 3) + ':';
  { bound once at the module's level }
  for i := lo + 1 to TokCount - 9 do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkAssign) and PyNcLineStart(i, lo) then
    begin
      k := Asks(i + 2);
      if (k < 0) or not (Tokens[k].Kind in [tkNewline, tkSemicolon]) then Continue;
      if (PySubOuter(i, lo) >= 0) then Continue;
      w := PyLexTokText(i);
      n := 0;
      for z := lo + 1 to TokCount - 2 do
        if (Tokens[z].Kind = tkIdent) and PyNcIs(z, w) then
          if (Tokens[z + 1].Kind in [tkAssign, tkColon]) and not (Tokens[z - 1].Kind in [tkIf, tkAnd, tkNot, tkIdent, tkDot]) or
             PyNcIs(z - 1, 'global') then Inc(n);
      if n = 1 then names := names + ':' + w + ':';
    end;
  for i := TokCount - 4 downto lo do
    if (Tokens[i].Kind = tkIf) or PyNcIs(i, 'elif') then
      if PyNcLineStart(i, lo) then
      begin
        z := i + 1;
        br := 0;
        no := False;
        k := i;           { the last `if` or `and` }
        while (z < TokCount) and not ((br = 0) and (Tokens[z].Kind in [tkColon, tkOr, tkIf])) and
              not (Tokens[z].Kind in [tkNewline, tkEOF]) do
        begin
          if (br = 0) and (z = k + 1) then
          begin
            n := Asks(z);
            if n > 0 then if Tokens[n].Kind in [tkColon, tkAnd] then no := True;
          end;
          if Tokens[z].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
          else if Tokens[z].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
          else if (br = 0) and (Tokens[z].Kind = tkAnd) then k := z;
          Inc(z);
        end;
        if no and (Tokens[z].Kind = tkColon) then
        begin
          RemoveTokens(i + 2, z - (i + 2));
          Tokens[i + 1].Kind := tkFalse;
        end;
      end;
end;

{ `zip(a, b, strict=E)` is `pyzip_strict(zip(a, b), E)`. }
procedure PySubZipStrict(lo: Integer);
var i, k, e, d, close: Integer; b: TPyTokBuf; seen: Boolean;

  { `zip()` at i is `iter(())` }
  procedure ZipNone(i: Integer);
  var t: TPyTokBuf; k: Integer;
  begin
    for k := lo + 1 to TokCount - 2 do
      if PyNcIs(k, 'zip') and ((Tokens[k - 1].Kind = tkFunction) or (Tokens[k + 1].Kind = tkAssign)) then Exit;
    PyNcSetName(i, 'iter');
    PyTbInit(t);
    PyTbAdd(t, tkLParen, '', Tokens[i].Line);
    PyTbAdd(t, tkRParen, '', Tokens[i].Line);
    PyTbInsert(i + 2, t);
  end;

begin
  for i := TokCount - 3 downto lo + 1 do
    if PyNcIs(i, 'zip') and (Tokens[i + 1].Kind = tkLParen) and (Tokens[i + 2].Kind = tkRParen) and
       not (Tokens[i - 1].Kind in [tkDot, tkFunction]) then ZipNone(i);
  { map(map, fs, xs, ys): map as a value, with any number of them }
  seen := False;
  for i := TokCount - 6 downto lo + 1 do
    if (PyNcIs(i, 'map') or PyNcIs(i, 'starmap')) and (Tokens[i + 1].Kind = tkLParen) and PyNcIs(i + 2, 'map') and
       (Tokens[i + 3].Kind = tkComma) and (Tokens[i - 1].Kind <> tkFunction) then
    begin
      PyNcSetName(i + 2, '_pxxmapv');
      seen := True;
    end;
  if seen then
  begin
    i := PySubTopLine(lo);
    PySubSnippet('def _pxxmapv(f, *a):' + #10 + '    return (f(*t) for t in zip(*a))' + #10, Tokens[i].Line, b);
    PySubInsertTop(i, lo, b);
  end;
  { partial(zip, strict=True) }
  seen := False;
  for i := TokCount - 7 downto lo + 1 do
    if PyNcIs(i, 'partial') and (Tokens[i + 1].Kind = tkLParen) and PyNcIs(i + 2, 'zip') and
       (Tokens[i + 3].Kind = tkComma) and PyNcIs(i + 4, 'strict') and (Tokens[i + 5].Kind = tkAssign) then
    begin
      PyNcSetName(i + 2, '_pxxzips');
      seen := True;
    end;
  if seen then
  begin
    i := PySubTopLine(lo);
    PySubSnippet('def _pxxzips(*a, strict=False):' + #10 + '    return zip(*a, strict=strict)' + #10, Tokens[i].Line, b);
    PySubInsertTop(i, lo, b);
  end;
  for i := TokCount - 5 downto lo + 1 do
    if PyNcIs(i, 'zip') and (Tokens[i + 1].Kind = tkLParen) and
       not (Tokens[i - 1].Kind in [tkDot, tkFunction]) then
    begin
      e := PySubClose(i + 1);
      k := i + 2;
      while (k < e) and not (PyNcIs(k, 'strict') and (Tokens[k + 1].Kind = tkAssign) and (Tokens[k - 1].Kind in [tkComma, tkLParen])) do
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then k := PySubClose(k) + 1 else Inc(k);
      if k >= e then Continue;
      PyTbInit(b);
      PyTbAdd(b, tkRParen, '', Tokens[i].Line);
      PyTbAdd(b, tkComma, '', Tokens[i].Line);
      d := k + 2;
      while (d < e) and (Tokens[d].Kind <> tkComma) do
      begin
        if Tokens[d].Kind in [tkLParen, tkLBrack, tkBegin] then
        begin
          close := PySubClose(d);
          while d < close do begin PyTbTok(b, Tokens[d]); Inc(d); end;
        end;
        PyTbTok(b, Tokens[d]);
        Inc(d);
      end;
      if d < e then Continue;        { an argument behind it }
      if Tokens[k - 1].Kind = tkComma then Dec(k);
      RemoveTokens(k, e - k);
      PyTbInsert(k, b);
      { of nothing }
      if Tokens[i + 2].Kind = tkRParen then ZipNone(i);
      PyTbInit(b);
      PyTbAdd(b, tkIdent, 'pyzip_strict', Tokens[i].Line);
      PyTbAdd(b, tkLParen, '', Tokens[i].Line);
      PyTbInsert(i, b);
    end;
end;

{ Counter(a=1) is Counter(dict(a=1)), OrderedDict(m, a=1) is
  OrderedDict(dict(m, a=1)), defaultdict(f, m, a=1) is defaultdict(f, dict(m, a=1)) }
procedure PySubKwItems(lo: Integer);
var i, k, p, e, d, at, kw: Integer; b: TPyTokBuf;
begin
  i := TokCount - 5;
  while i > lo do
  begin
    p := PySubCallAt(i, lo, 'Counter', 'collections');
    if p < 0 then p := PySubCallAt(i, lo, 'OrderedDict', 'collections');
    if p < 0 then p := PySubCallAt(i, lo, 'defaultdict', 'collections');
    if (p > 0) and PyNcIs(p - 1, 'OrderedDict') and (Tokens[p].Kind = tkDot) and PyNcIs(p + 1, 'fromkeys') and
       (Tokens[p + 2].Kind = tkLParen) then
    begin
      { OrderedDict.fromkeys(..) is OrderedDict(dict.fromkeys(..)) }
      PyTbInit(b);
      PyTbAdd(b, tkRParen, '', Tokens[i].Line);
      PyTbInsert(PySubClose(p + 2) + 1, b);
      PyTbInit(b);
      PyTbAdd(b, tkLParen, '', Tokens[i].Line);
      PyTbAdd(b, tkIdent, 'dict', Tokens[i].Line);
      PyTbInsert(p, b);
    end;
    if p > 0 then
      if Tokens[p].Kind = tkLParen then
      begin
        e := PySubClose(p);
        at := p + 1;
        kw := -1;
        d := 0;
        for k := p + 1 to e - 1 do
        begin
          if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
          else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d);
          if (d = 0) and (kw < 0) then
          begin
            if (Tokens[k].Kind = tkComma) and (at = p + 1) and PyNcIs(p - 1, 'defaultdict') then at := k + 1;
            if (k = p + 1) or (Tokens[k - 1].Kind = tkComma) then
              if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkAssign) or
                 (Tokens[k].Kind = tkStar) and (Tokens[k + 1].Kind = tkStar) then kw := k;
          end;
        end;
        if (kw >= 0) and not (PyNcIs(p - 1, 'Counter') and (kw > at)) and
           not (PyNcIs(p - 1, 'defaultdict') and (at = p + 1)) then
        begin
          PyTbInit(b);
          PyTbAdd(b, tkIdent, 'dict', Tokens[p].Line);
          PyTbAdd(b, tkLParen, '', Tokens[p].Line);
          for k := at to e do PyTbTok(b, Tokens[k]);
          RemoveTokens(at, e - at);
          PyTbInsert(at, b);
        end;
      end;
    Dec(i);
  end;
end;

{ The plain method `nm` in the body of the class at c or of its one base: the
  token of its `def`, or -1 }
function PySubMethodOf(c, lo: Integer; nm: Integer): Integer;
var j, e, k, d, hop: Integer; twice: Boolean;
begin
  Result := -1;
  for hop := 0 to 7 do
  begin
    j := PySubBody(c);
    if j < 0 then Exit;
    e := PyNcEnd(c);
    d := 1;
    twice := False;
    for k := j to e - 2 do
      if Tokens[k].Kind = tkIndent then Inc(d)
      else if Tokens[k].Kind = tkDedent then Dec(d)
      else if (d = 1) and (Tokens[k].Kind = tkFunction) then
      begin
        if PyLexTokText(k + 1) = PyLexTokText(nm) then
        begin
          twice := twice or (Result >= 0);
          Result := k;
        end;
      end
      else if (d = 1) and (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkAssign) and PyNcLineStart(k, lo) then
        twice := twice or (PyLexTokText(k) = PyLexTokText(nm));
    if twice then begin Result := -1; Exit; end;
    if Result >= 0 then
    begin
      if PySubDecorated(Result, lo) <> Result then Result := -1;
      Exit;
    end;
    if not ((Tokens[c + 2].Kind = tkLParen) and (Tokens[c + 3].Kind = tkIdent) and
            (Tokens[c + 4].Kind = tkRParen)) then Exit;
    j := c + 3;
    c := lo;
    while (c < TokCount - 5) and not ((Tokens[c].Kind = tkClass) and (PyLexTokText(c + 1) = PyLexTokText(j))) do Inc(c);
    if c >= TokCount - 5 then Exit;
  end;
end;

{ Is the statement at i directly in a class body? }
function PySubInClassBody(i, lo: Integer): Boolean;
var d: Integer;
begin
  Result := False;
  d := 0;
  Dec(i);
  while i > lo do
  begin
    if Tokens[i].Kind = tkDedent then Inc(d)
    else if Tokens[i].Kind = tkIndent then
    begin
      if d = 0 then
      begin
        i := i - 2;
        while (i > lo) and not (Tokens[i - 1].Kind in [tkNewline, tkIndent, tkDedent]) do Dec(i);
        Result := Tokens[i].Kind = tkClass;
        Exit;
      end;
      Dec(d);
    end;
    Dec(i);
  end;
end;

{ `A.m` as a VALUE, a method read off its class: getattr(A, "m"), which knows its
  name and defaults, and `NAME = A.m` in a class body the def that calls it. }
procedure PySubMethodValues(lo: Integer);
var i, k, n, def, p, e, line, nCls, round: Integer; b, args: TPyTokBuf;
    cls: array of Integer; ok, asDef, first: Boolean;
begin
  nCls := 0;
  SetLength(cls, 16);
  for i := lo to TokCount - 5 do
    if (Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) then
    begin
      if nCls >= Length(cls) then SetLength(cls, 2 * nCls);
      cls[nCls] := i;
      Inc(nCls);
    end;
  if nCls = 0 then Exit;
  { the class bodies first: `B.old` below may name what one of them makes }
  for round := 0 to 1 do
  begin
  i := TokCount - 5;
  while i > lo do
  begin
    if (Tokens[i].Kind = tkDot) and (Tokens[i - 1].Kind = tkIdent) and (Tokens[i + 1].Kind = tkIdent) and
       ((Tokens[i + 2].Kind in [tkComma, tkRParen, tkRBrack, tkEnd, tkNewline, tkSemicolon, tkColon, tkEq, tkNeq,
                               tkAnd, tkOr, tkIdent, tkDedent, tkEOF, tkIf, tkElse, tkIn]) or
        ((Tokens[i + 2].Kind = tkDot) and
         (PyNcIs(i + 3, '__defaults__') or PyNcIs(i + 3, '__kwdefaults__') or PyNcIs(i + 3, '__annotations__') or
          PyNcIs(i + 3, '__code__') or PyNcIs(i + 3, '__pxxsig__')))) and
       (Tokens[i - 2].Kind in [tkComma, tkLParen, tkLBrack, tkBegin, tkAssign, tkColon, tkNewline, tkIdent,
                               tkExit, tkEq, tkNeq, tkAnd, tkOr, tkNot, tkIndent, tkDedent, tkElse, tkIn, tkIf]) then
      if not PyNcIs(i - 1, 'self') and not PyNcIs(i - 2, 'del') and
         not PyNcIs(i - 2, 'global') then
      begin
        def := -1;
        for k := 0 to nCls - 1 do
          if Tokens[cls[k] + 1].SLen = Tokens[i - 1].SLen then
            if PyLexTokText(cls[k] + 1) = PyLexTokText(i - 1) then
            begin
              if def >= 0 then begin def := -1; Break; end;
              def := PySubMethodOf(cls[k], lo, i + 1);
              if def < 0 then Break;
            end;
        if def >= 0 then
        begin
          line := Tokens[i].Line;
          asDef := (Tokens[i - 2].Kind = tkAssign) and (Tokens[i - 3].Kind = tkIdent) and
                   (Tokens[i + 2].Kind = tkNewline) and PyNcLineStart(i - 3, lo);
          if asDef then asDef := PySubInClassBody(i - 3, lo);
          n := TokCount;
          PyTbInit(b);
          PyTbInit(args);
          if (round = 1) and not asDef then
          begin
            PySubSnippet('getattr(' + PyLexTokText(i - 1) + ', "' + PyLexTokText(i + 1) + '")'#10, line, b);
            b.N := b.N - 1;
            RemoveTokens(i - 1, 3);
            PyTbInsert(i - 1, b);
            for k := 0 to nCls - 1 do
              if cls[k] > i then cls[k] := cls[k] + TokCount - n;
            Dec(i);
            Continue;
          end;
          if asDef then
          begin
            PyTbAdd(b, tkFunction, 'def', line);
            PyTbTok(b, Tokens[i - 3]);
          end;
          if asDef then PyTbAdd(b, tkLParen, '', line)
          else PyTbAdd(b, tkIdent, 'lambda', line);
          p := def + 3;
          e := PySubClose(def + 2);
          ok := (Tokens[def + 2].Kind = tkLParen) and (Tokens[p].Kind = tkIdent) and (asDef = (round = 0));
          first := True;
          while ok and (p < e) do
          begin
            if not first then
            begin
              PyTbAdd(b, tkComma, '', line);
              PyTbAdd(args, tkComma, '', line);
            end;
            first := False;
            { `*a` cannot be passed on in `A.m(self, *a)` yet: left refused }
            if Tokens[p].Kind <> tkIdent then begin ok := False; Break; end;
            PyTbTok(b, Tokens[p]);
            PyTbTok(args, Tokens[p]);
            Inc(p);
            if Tokens[p].Kind = tkColon then p := PySubExprEnd(p + 1);
            if Tokens[p].Kind = tkAssign then
            begin
              PyTbTok(b, Tokens[p]);
              PyTbTok(b, Tokens[p + 1]);
              p := p + 2;
            end;
            { a default that is more than one token would be evaluated twice }
            if (p < e) and (Tokens[p].Kind <> tkComma) then ok := False
            else if Tokens[p].Kind = tkComma then Inc(p);
          end;
          if ok then
          begin
            if asDef then PyTbAdd(b, tkRParen, '', line);
            PyTbAdd(b, tkColon, '', line);
            if asDef then
            begin
              PyTbAdd(b, tkNewline, '', line);
              PyTbAdd(b, tkIndent, '', line);
              PyTbAdd(b, tkExit, 'return', line);
            end;
            for k := i - 1 to i + 1 do PyTbTok(b, Tokens[k]);
            PyTbAdd(b, tkLParen, '', line);
            for k := 0 to args.N - 1 do PyTbTok(b, args.T[k]);
            PyTbAdd(b, tkRParen, '', line);
            if asDef then
            begin
              PyTbAdd(b, tkNewline, '', line);
              PyTbAdd(b, tkDedent, '', line);
              RemoveTokens(i - 3, 6);
              PyTbInsert(i - 3, b);
            end
            else
            begin
              RemoveTokens(i - 1, 3);
              PyTbInsert(i - 1, b);
            end;
            for k := 0 to nCls - 1 do
              if cls[k] > i then cls[k] := cls[k] + TokCount - n;
          end;
        end;
      end;
    Dec(i);
  end;
  end;
end;

{ The statement that owns the block i is in: its first token, or -1 at the top }
function PySubOuter(i, lo: Integer): Integer;
var d: Integer;
begin
  Result := -1;
  d := 0;
  Dec(i);
  while i > lo do
  begin
    if Tokens[i].Kind = tkDedent then Inc(d)
    else if Tokens[i].Kind = tkIndent then
    begin
      if d = 0 then
      begin
        i := i - 2;
        while (i > lo) and not PyNcLineStart(i, lo) do Dec(i);
        Result := i;
        Exit;
      end;
      Dec(d);
    end;
    Dec(i);
  end;
end;

{ Is there a `nonlocal w` in [a, b)? }
function PySubNonlocal(a, b: Integer; const w: AnsiString): Boolean;
begin
  Result := False;
  while a < b do
  begin
    if PyNcIs(a, 'nonlocal') then
      while Tokens[a].Kind <> tkNewline do
      begin
        if PyNcIs(a, w) then begin Result := True; Exit; end;
        Inc(a);
      end;
    Inc(a);
  end;
end;

{ Does the def [def, e) bind w, a parameter included? }
function PySubDefBinds(def, e, xa, xb: Integer; const w: AnsiString): Boolean;
begin
  Result := not PyNcIs(def + 1, w) and PyNcBinds(def, e, xa, xb, w);
end;

{ The parameters of the def at `def` past its first, as a lambda declares them
  (b) and as a call passes them on (args); False when one cannot be written so }
function PySubPassOn(def, line: Integer; var b, args: TPyTokBuf): Boolean;
var p, e: Integer; only: Boolean;
begin
  only := False;
  Result := False;
  p := def + 3;
  e := PySubClose(def + 2);
  if (Tokens[def + 2].Kind <> tkLParen) or (Tokens[p].Kind <> tkIdent) then Exit;
  Inc(p);
  if Tokens[p].Kind = tkColon then p := PySubExprEnd(p + 1);
  while p < e do
  begin
    if Tokens[p].Kind <> tkComma then Exit;
    Inc(p);
    if p >= e then Break;
    if b.N > 0 then PyTbAdd(b, tkComma, '', line);
    { a bare star }
    if (Tokens[p].Kind = tkStar) and (Tokens[p + 1].Kind = tkComma) then
    begin
      PyTbTok(b, Tokens[p]);
      Inc(p);
      only := True;
      Continue;
    end;
    if args.N > 0 then PyTbAdd(args, tkComma, '', line);
    { behind a star by keyword }
    if only and (Tokens[p].Kind = tkIdent) then
    begin
      PyTbTok(args, Tokens[p]);
      PyTbAdd(args, tkAssign, '', line);
    end;
    if Tokens[p].Kind = tkStar then only := True;
    while Tokens[p].Kind in [tkStar, tkPow] do
    begin
      PyTbTok(b, Tokens[p]);
      PyTbTok(args, Tokens[p]);
      Inc(p);
    end;
    if Tokens[p].Kind <> tkIdent then Exit;
    PyTbTok(b, Tokens[p]);
    PyTbTok(args, Tokens[p]);
    Inc(p);
    if Tokens[p].Kind = tkColon then p := PySubExprEnd(p + 1);
    if Tokens[p].Kind = tkAssign then
    begin
      PyTbTok(b, Tokens[p]);
      PyTbTok(b, Tokens[p + 1]);
      p := p + 2;
    end;
  end;
  Result := True;
end;

{ Do the statements [k, me) of the def m bind w, other than in a comprehension,
  a lambda or a def inside them? }
function PySubOwnFrom(m, k, me: Integer; const w: AnsiString): Boolean;
var e, j, br: Integer;
begin
  Result := True;
  while k < me do
  begin
    if (Tokens[k].Kind = tkFunction) and PyNcLineStart(k, m) then
    begin
      if PyNcIs(k + 1, w) then Exit;
      e := PyNcEnd(k);
      if e < 0 then Exit;
      k := e;
      Continue;
    end;
    { the names of a class body are its own }
    if (Tokens[k].Kind = tkClass) and PyNcLineStart(k, m) and (PyNcEnd(k) > k) then
    begin
      if PyNcIs(k + 1, w) then Exit;
      k := PyNcEnd(k);
      Continue;
    end;
    e := k;
    while (e < me) and not (Tokens[e].Kind in [tkNewline, tkIndent, tkDedent]) do Inc(e);
    if (e > k) and PyNcBinds(k, e, -1, -1, w) then
    begin
      if (Tokens[k].Kind in [tkFor, tkLParen, tkLBrack, tkUses]) or PyNcIs(k, 'for') or PyNcIs(k, 'with') then Exit;
      br := 0;
      for j := k to e - 1 do
        if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
        else if Tokens[j].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
        else if PyNcIs(j, w) and (Tokens[j - 1].Kind <> tkDot) and
                ((br = 0) or (Tokens[j + 1].Kind = tkColon) and (Tokens[j + 2].Kind = tkAssign)) then Exit;
    end;
    k := e + 1;
  end;
  Result := False;
end;

{ Does the def [m, me) itself bind w: not a comprehension or a lambda in it, nor a
  def inside it (its name counts)? }
function PySubSaysGlobal(g: Integer; const nm: AnsiString; lo: Integer): Boolean; forward;
function PySubDefOwn(m, me: Integer; const w: AnsiString): Boolean;
var k: Integer;
begin
  Result := False;
  if not PySubDefBinds(m, me, -1, -1, w) then Exit;
  if PySubSaysGlobal(m, w, m - 1) then Exit;
  Result := True;
  k := PySubBody(m);
  if (k < 0) or PyNcBinds(m, k, -1, -1, w) then Exit;
  Result := PySubOwnFrom(m, k, me, w);
end;

{ PySubBoundAt without the names of the def m itself }
function PySubBoundIn(k, m: Integer; const w: AnsiString): Boolean;
var i, j, d, br: Integer; tgt: Boolean;
begin
  Result := True;
  i := PySubOuter(k, m);
  while i > m do
  begin
    if (Tokens[i].Kind = tkFunction) and PySubDefOwn(i, PyNcEnd(i), w) and not PySubNonlocalOf(i, w) then Exit;
    i := PySubOuter(i, m);
  end;
  { a header's own parameters }
  i := k;
  while (i > m) and not PyNcLineStart(i, m) do Dec(i);
  if (i > m) and (Tokens[i].Kind = tkFunction) and (k > i + 1) and
     (Tokens[k - 1].Kind in [tkLParen, tkComma, tkStar]) and (k < PySubClose(i + 2)) then Exit;
  d := 0;
  i := k - 1;
  while (i > m) and not (Tokens[i].Kind in [tkNewline, tkIndent, tkDedent]) do
  begin
    if Tokens[i].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(d)
    else if (d > 0) and (Tokens[i].Kind in [tkLParen, tkLBrack, tkBegin]) then Dec(d)
    else if d = 0 then
      if PyNcIs(i, 'lambda') then
      begin
        br := 0;
        j := i + 1;
        tgt := False;
        while not ((br = 0) and (Tokens[j].Kind = tkColon)) and not (Tokens[j].Kind in [tkNewline, tkEOF]) do
        begin
          if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
          else if Tokens[j].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
          else if (br = 0) and PyNcIs(j, w) and
                  (PyNcIs(j - 1, 'lambda') or (Tokens[j - 1].Kind in [tkComma, tkStar])) then
          begin
            tgt := True;
            if j = k then Exit;
          end;
          Inc(j);
        end;
        if tgt and (k > j) and (PySubExprEnd(j + 1) > k) then Exit;
      end
      else if Tokens[i].Kind in [tkLParen, tkLBrack, tkBegin] then
      begin
        { the targets of the comprehension this opens, if it does }
        br := 0;
        tgt := False;
        for j := i + 1 to PySubClose(i) - 1 do
        begin
          if (br = 0) and ((Tokens[j].Kind = tkFor) or PyNcIs(j, 'for')) then tgt := True
          else if (br = 0) and ((Tokens[j].Kind = tkIn) or PyNcIs(j, 'in')) then tgt := False
          else if tgt and PyNcIs(j, w) then Exit;
          if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
          else if Tokens[j].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br);
        end;
      end;
    Dec(i);
  end;
  Result := False;
end;

{ Is the w at k, in the method [m, me), a name of that method or of a lambda, a
  comprehension or a def around k in it? }
function PySubBoundAt(k, m, me: Integer; const w: AnsiString): Boolean;
begin
  Result := PySubDefOwn(m, me, w) or PySubBoundIn(k, m, w);
end;

const
  PYSUB_CAP = '_pxxcap_';
  PYSUB_CAPS = 16;

{ The class at c, in a def whose names its methods read: they become attributes
  that every construction sets. `Counter()` is `Counter(n)`, and Counter as a
  value a lambda that adds them. Left alone, and refused later, when a name is
  bound again after the class, read at class level, and so on. }
var
  { the classes done, `:name@line=cap,cap,` }
  PySubCapDone: AnsiString;

{ The captured names of the class of that name around token at, '' none: in the
  def the class at c is in }
function PySubCapsOf(c, lo: Integer; const nm: AnsiString): AnsiString;
var k, p: Integer; key: AnsiString;
begin
  Result := '';
  for k := c - 1 downto lo do
    if (Tokens[k].Kind = tkClass) and PyNcIs(k + 1, nm) and PyNcLineStart(k, lo) and (Tokens[k].IVal = NC_CAPS) then
    begin
      if PySubDefOf(k, lo) <> PySubDefOf(c, lo) then Exit;
      key := ':' + nm + '@' + AIntToStr(Tokens[k].Line) + '=';
      p := Pos(key, PySubCapDone);
      if p = 0 then Exit;
      p := p + Length(key);
      while PySubCapDone[p] <> ':' do begin AppendChar(Result, PySubCapDone[p]); Inc(p); end;
      Exit;
    end;
end;

{ `nonlocal n` in a method of a class inside a def: what the class captures is a
  copy, so the def has its n in a list, `_pxxnl_n[0]`, which everybody shares. }
procedure PySubClassNonlocals(lo: Integer);
var c, k, f, z, line: Integer; w, cell: AnsiString; b: TPyTokBuf; par: Boolean;

  { is w at k a name of a def, a class or a lambda between it and f }
  function Hidden(k: Integer): Boolean;
  var g: Integer;
  begin
    Result := True;
    g := PySubOuter(k, lo);
    if PySubInClassBody(k, lo) and (Tokens[k + 1].Kind in [tkAssign, tkColon]) then Exit;
    while (g >= 0) and (g <> f) do
    begin
      if Tokens[g].Kind = tkFunction then
        if PySubDefOwn(g, PyNcEnd(g), w) and not PySubNonlocalOf(g, w) then Exit;
      g := PySubOuter(g, lo);
    end;
    { a parameter in the head of a def in f }
    g := PyNcLineOf(k);
    if (Tokens[g].Kind = tkFunction) and (Tokens[k - 1].Kind in [tkLParen, tkComma, tkStar, tkPow]) then Exit;
    Result := False;
  end;

  { the uses of w in a..z-1: how many, or -1 for one that cannot be written so;
    with edit they are written }
  function UsesIn(a, z: Integer; edit: Boolean): Integer;
  var k, e, q: Integer; ann: Boolean;
  begin
    Result := 0;
    k := z - 1;
    { from the end: an edit does not move what is still to come }
    while k >= a do
    begin
      if (Tokens[k].Kind = tkIdent) and PyNcIs(k, w) and (Tokens[k - 1].Kind <> tkDot) and
         not ((Tokens[k + 1].Kind = tkAssign) and (Tokens[k - 1].Kind in [tkComma, tkLParen])) and
         not Hidden(k) then
      begin
        Inc(Result);
        if Tokens[k - 1].Kind in [tkFunction, tkClass, tkUses, tkFor] then begin Result := -1; Exit; end;
        if PyNcIs(k - 1, 'as') or PyNcIs(k - 1, 'for') or PyNcIs(k - 1, 'del') or PyNcIs(k - 1, 'global') or
           ((Tokens[k + 1].Kind = tkColon) and (Tokens[k + 2].Kind = tkAssign)) then begin Result := -1; Exit; end;
        e := PyNcLineOf(k);
        if (PySubIsFor(e) and (PySubTop(e, PySubLineEnd(e), tkIn, '') > k)) or (Tokens[e].Kind = tkUses) or PyNcIs(e, 'from') then
        begin
          Result := -1;
          Exit;
        end;
        if edit and PyNcIs(e, 'nonlocal') then
        begin
          if Tokens[k + 1].Kind = tkComma then RemoveTokens(k, 2)
          else if Tokens[k - 1].Kind = tkComma then RemoveTokens(k - 1, 2)
          else
          begin
            RemoveTokens(k, 1);
            PyNcSetName(e, 'pass');
          end;
        end
        else if edit then
        begin
          { `n: int = 0` }
          ann := (k = e) and (Tokens[k + 1].Kind = tkColon);
          if ann then
          begin
            q := PySubTop(k, PySubLineEnd(k), tkAssign, '');
            if q < 0 then q := PySubLineEnd(k);
            RemoveTokens(k + 1, q - k - 1);
          end;
          PyTbInit(b);
          PyTbAdd(b, tkLBrack, '', Tokens[k].Line);
          PyTbTok(b, Tokens[k]);
          b.T[1].Kind := tkInteger;
          b.T[1].IVal := 0;
          b.T[1].SLen := 0;
          PyTbAdd(b, tkRBrack, '', Tokens[k].Line);
          PyNcSetName(k, cell);
          PyTbInsert(k + 1, b);
        end;
      end;
      Dec(k);
    end;
  end;

begin
  c := TokCount - 4;
  while c > lo + 1 do
  begin
    Dec(c);
    if not PyNcIs(c, 'nonlocal') or not PyNcLineStart(c, lo) then Continue;
    { in a method (or in a def of one) of a class in a def }
    k := PySubDefOf(c, lo);
    f := -1;
    while k >= 0 do
    begin
      k := PySubOuter(k, lo);
      if (k >= 0) and (Tokens[k].Kind = tkClass) then f := k;
      if (f >= 0) and (k >= 0) and (Tokens[k].Kind = tkFunction) then Break;
    end;
    if (f < 0) or (k < 0) then Continue;
    z := c + 1;
    while Tokens[z].Kind = tkIdent do
    begin
      w := PyLexTokText(z);
      { the def that has it }
      f := PySubDefOf(c, lo);
      while f >= 0 do
      begin
        if (Tokens[f].Kind = tkFunction) and PySubDefOwn(f, PyNcEnd(f), w) and not PySubNonlocalOf(f, w) then Break;
        f := PySubOuter(f, lo);
      end;
      if f < 0 then Break;
      Inc(PyDecSeq);
      cell := '_pxxnl' + PyIntLiteralText(PyDecSeq) + '_' + w;
      line := Tokens[f].Line;
      par := False;
      for k := f + 3 to PySubClose(f + 2) - 1 do
        if PyNcIs(k, w) and (Tokens[k - 1].Kind in [tkLParen, tkComma, tkStar, tkPow]) then par := True;
      if UsesIn(PySubBody(f), PyNcEnd(f), False) < 0 then Break;
      UsesIn(PySubBody(f), PyNcEnd(f), True);
      if par then PySubSnippet(cell + ' = [' + w + ']' + #10, line, b)
      else PySubSnippet(cell + ' = [None]' + #10, line, b);
      while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
      PyTbInsert(PySubBody(f), b);
      { this statement again, with what is left of it }
      c := TokCount - 4;
      Break;
    end;
  end;
end;

{ Does the def at d run once (a def of the main file, called in one place
  outside a loop)? fresh: can nothing of a call live on -- no value returned or
  yielded, no call of itself? }
procedure PySubRunsHow(d, lo: Integer; var once, fresh: Boolean);
var k, j, x, calls, dEnd: Integer; w: AnsiString;

  function InLoop(k: Integer): Boolean;
  begin
    Result := True;
    k := PySubOuter(k, lo);
    while (k >= 0) and not (Tokens[k].Kind in [tkFunction, tkClass]) do
    begin
      if PySubIsFor(k) or (Tokens[k].Kind = tkWhile) then Exit;
      k := PySubOuter(k, lo);
    end;
    Result := False;
  end;

begin
  once := False;
  fresh := False;
  dEnd := PyNcEnd(d);
  if dEnd < 0 then Exit;
  w := PyLexTokText(d + 1);
  { once }
  once := (lo <= 0) and (PySubOuter(d, lo) < 0) and (PySubDecorated(d, lo) = d);
  fresh := True;
  calls := 0;
  for k := lo + 1 to TokCount - 2 do
    if PyNcIs(k, w) and (k <> d + 1) then
      if Tokens[k - 1].Kind = tkDot then
      begin
        if (k > d) and (k < dEnd) then fresh := False;
      end
      else
      begin
        Inc(calls);
        if (k > d) and (k < dEnd) then fresh := False;
        x := PyNcLineOf(k);
        if (Tokens[k + 1].Kind <> tkLParen) or (PySubDefOf(k, lo) >= 0) or InLoop(k) or PySubIsFor(x) or
           (Tokens[x].Kind in [tkWhile, tkFunction, tkClass]) then once := False;
        for j := x to k do
          if PyNcIs(j, 'lambda') or (Tokens[j].Kind in [tkLBrack, tkBegin]) then once := False;
        for j := k to PySubLineEnd(k) do
          if PyNcIs(j, 'for') or (Tokens[j].Kind = tkFor) then once := False;
      end;
  if calls <> 1 then once := False;
  { nothing lives on }
  k := d + 1;
  while k < dEnd do
  begin
    if (k > d) and (Tokens[k].Kind = tkFunction) and PyNcLineStart(k, lo) and (PyNcEnd(k) > k) then
    begin
      k := PyNcEnd(k);
      Continue;
    end;
    if (Tokens[k].Kind = tkExit) and not (Tokens[k + 1].Kind in [tkNewline, tkSemicolon]) or PyNcIs(k, 'yield') or
       PyNcIs(k, 'global') or PyNcIs(k, 'nonlocal') then fresh := False;
    Inc(k);
  end;
end;

{ The same for a dataclass and an Enum in a def, which are not constructed by an
  __init__ this could add to.
      @dataclass                     @dataclass
      class C:                       class C:
          a: int                         a: int
          def go(self):                  _pxxcap_k = None
              return self.a + k          def go(self): return self.a + self._pxxcap_k
      C(1)                           def _pxxmk_C(*_pxxa, **_pxxk):
                                         _pxxo = C(*_pxxa, **_pxxk)
                                         _pxxo._pxxcap_k = k
                                         return _pxxo
                                     _pxxmk_C(1)
  The members of an Enum are there once: its methods read a variable of the
  module, which the class statement stores. }
{ Is the name at k the annotation of a parameter or of a result? }
function PySubIsAnn(k: Integer): Boolean;
var x: Integer;
begin
  Result := False;
  if not (Tokens[k - 1].Kind in [tkColon, tkGt]) then Exit;
  x := PyNcLineOf(k);
  Result := (Tokens[x].Kind = tkFunction) and (PySubBody(x) > k);
end;

{ Has the def d a class statement w, other than the one at c? }
function PySubLocalClass(d, c, lo: Integer; const w: AnsiString): Boolean;
var k: Integer;
begin
  Result := True;
  for k := d + 1 to PyNcEnd(d) - 2 do
    if (Tokens[k].Kind = tkClass) and PyNcIs(k + 1, w) and PyNcLineStart(k, lo) then
      if (k <> c) and (PySubDefOf(k, lo) = d) then Exit;
  Result := False;
end;

{ Is w, in the class [c, e), another class of the def d that is only looked into
  there, `A.make()`? That one leaves the def by itself. }
function PySubOnlyDotted(c, e, d, lo: Integer; const w: AnsiString): Boolean;
var k: Integer;
begin
  Result := False;
  if not PySubLocalClass(d, c, lo, w) then Exit;
  for k := PySubBody(c) to e - 1 do
    if PyNcIs(k, w) and (Tokens[k - 1].Kind <> tkDot) and (Tokens[k + 1].Kind <> tkDot) and
       not PySubIsAnn(k) then Exit;
  Result := True;
end;

procedure PySubCaptureOther(c, lo: Integer; isEnum: Boolean);
const NL = #10;
var caps: array[0..PYSUB_CAPS - 1] of AnsiString;
    nCaps, k, e, j, m, me, mb, d, i, q, dEnd, at, line, x, br, bodyDef: Integer;
    nm, w, txt, mk, slf, pre: AnsiString;
    b: TPyTokBuf;
    again, plain, frozen, inside, once, fresh: Boolean;

  { the def around the class that has w; -1 none, -2: bound again behind it }
  function Owner(const w: AnsiString; ann: Boolean): Integer;
  var k, x: Integer;
  begin
    Result := -1;
    k := PySubOuter(c, lo);
    while k >= 0 do
    begin
      if Tokens[k].Kind = tkFunction then
      begin
        x := PyNcEnd(k);
        if x < 0 then begin Result := -2; Exit; end;
        if PySubDefOwn(k, x, w) then
        begin
          Result := k;
          if PySubOnlyDotted(c, e, k, lo, w) or ann and PySubLocalClass(k, c, lo, w) then begin Result := -1; Exit; end;
          if PySubOwnFrom(k, e, x, w) or PySubNonlocal(k, x, w) then Result := -2;
          Exit;
        end;
      end;
      k := PySubOuter(k, lo);
    end;
  end;

begin
  j := PySubBody(c);
  e := PyNcEnd(c);
  if (j < 0) or (e < 0) or (Tokens[c + 1].Kind <> tkIdent) then Exit;
  nm := PyLexTokText(c + 1);
  bodyDef := PySubDefOf(c, lo);
  if (bodyDef < 0) or (PySubOuter(c, lo) <> bodyDef) then Exit;
  dEnd := PyNcEnd(bodyDef);
  { what the methods read }
  nCaps := 0;
  again := False;
  m := -1; me := -1; mb := -1;
  d := 1;
  plain := True;
  for k := j to e - 2 do
  begin
    if k = me then m := -1;
    if Tokens[k].Kind = tkIndent then Inc(d)
    else if Tokens[k].Kind = tkDedent then Dec(d);
    if (d = 1) and (Tokens[k].Kind = tkFunction) then
    begin
      m := k;
      me := PyNcEnd(k);
      mb := PySubBody(k);
      if (me < 0) or (mb < 0) then Exit;
      plain := Tokens[k + 3].Kind = tkIdent;
      for x := PySubDecorated(k, lo) to k - 1 do
        if PyNcIs(x, 'staticmethod') or PyNcIs(x, 'classmethod') then plain := False;
      if PyNcIs(k + 1, '__post_init__') or PyNcIs(k + 1, '__init__') or PyNcIs(k + 1, '__new__') then plain := False;
    end;
    if (Tokens[k].Kind <> tkIdent) or (Tokens[k - 1].Kind in [tkDot, tkFunction, tkClass]) then Continue;
    if (Tokens[k + 1].Kind = tkAssign) and (Tokens[k - 1].Kind in [tkLParen, tkComma]) then Continue;
    w := PyLexTokText(k);
    if (m < 0) and (Tokens[k + 1].Kind in [tkAssign, tkColon]) and PyNcLineStart(k, lo) then Continue;
    if m >= 0 then if PySubBoundAt(k, m, me, w) then Continue;
    if w = nm then
    begin
      if not isEnum and (m >= 0) and (k >= mb) and (Tokens[k + 1].Kind = tkLParen) then
        if plain then again := True else Exit;
      Continue;
    end;
    q := Owner(w, PySubIsAnn(k));
    if q = -1 then Continue;
    if (q = -2) or (m < 0) or (k < mb) or not (plain or isEnum) then Exit;
    for i := 0 to nCaps - 1 do if caps[i] = w then q := -1;
    if q < 0 then Continue;
    if nCaps >= PYSUB_CAPS - 1 then Exit;
    caps[nCaps] := w;
    Inc(nCaps);
  end;
  if nCaps = 0 then Exit;
  line := Tokens[c].Line;
  if isEnum then
  begin
    { a class that is handed out: two of them would share what they read }
    PySubRunsHow(bodyDef, lo, once, fresh);
    if not once and not fresh then
      for k := e to dEnd - 1 do
        if PyNcIs(k, nm) and not (Tokens[k + 1].Kind in [tkDot, tkLParen]) and not (Tokens[k - 1].Kind in [tkDot, tkIn]) then
          if Tokens[PyNcLineOf(k)].Kind = tkExit then Exit;
  end;
  Tokens[c].IVal := NC_CAPS;
  Inc(PyDecSeq);
  mk := '_pxxmk' + PyIntLiteralText(PyDecSeq) + '_' + nm;
  frozen := False;
  for k := PySubDecorated(c, lo) to c - 1 do if PyNcIs(k, 'frozen') then frozen := True;
  if not isEnum then
  begin
    { the class is a base, or copied with replace(), or its construction is not
      all there is }
    for k := bodyDef to dEnd - 1 do
    begin
      if PyNcIs(k, 'replace') and ((Tokens[k - 1].Kind <> tkDot) or PyNcIs(k - 2, 'dataclasses')) then Exit;
      if (Tokens[k].Kind = tkClass) and (k <> c) and (Tokens[k + 2].Kind = tkLParen) then
        for x := k + 3 to PySubClose(k + 2) - 1 do if PyNcIs(x, nm) then Exit;
    end;
    { behind the class: C( and C as a value }
    k := dEnd - 1;
    while k > e do
    begin
      Dec(k);
      if not PyNcIs(k, nm) or (Tokens[k - 1].Kind in [tkDot, tkFunction, tkClass]) or (Tokens[k + 1].Kind = tkDot) then Continue;
      if (Tokens[k + 1].Kind = tkAssign) and (Tokens[k - 1].Kind in [tkLParen, tkComma]) then Continue;
      if Tokens[k + 1].Kind <> tkLParen then
      begin
        { a type: an annotation, isinstance, except }
        x := PyNcLineOf(k);
        if PyNcIs(x, 'except') or (Tokens[x].Kind = tkExcept) or (Tokens[x].Kind = tkFunction) or
           (Tokens[x + 1].Kind = tkColon) and (k > x + 1) then Continue;
        br := 0;
        q := k - 1;
        while (q > x) and not ((br = 0) and (Tokens[q].Kind = tkLParen)) do
        begin
          if Tokens[q].Kind = tkRParen then Inc(br)
          else if Tokens[q].Kind = tkLParen then Dec(br);
          Dec(q);
        end;
        if (q > x) and (PyNcIs(q - 1, 'isinstance') or PyNcIs(q - 1, 'issubclass')) then Continue;
        if PyNcIs(k - 1, 'is') or PyNcIs(k - 2, 'is') or (Tokens[k - 1].Kind = tkEq) then Continue;
      end;
      PyNcSetName(k, mk);
    end;
  end;
  { behind the class statement }
  if isEnum then
  begin
    txt := 'global ';
    for i := 0 to nCaps - 1 do
    begin
      if i > 0 then txt := txt + ', ';
      txt := txt + mk + caps[i];
    end;
    txt := txt + NL;
    for i := 0 to nCaps - 1 do txt := txt + mk + caps[i] + ' = ' + caps[i] + NL;
  end
  else
  begin
    txt := 'def ' + mk + '(*_pxxa, **_pxxk):' + NL + '    _pxxo = ' + nm + '(*_pxxa, **_pxxk)' + NL;
    if again then begin caps[nCaps] := mk; Inc(nCaps); end;
    for i := 0 to nCaps - 1 do
      if frozen then txt := txt + '    object.__setattr__(_pxxo, "' + PYSUB_CAP + caps[i] + '", ' + caps[i] + ')' + NL
      else txt := txt + '    _pxxo.' + PYSUB_CAP + caps[i] + ' = ' + caps[i] + NL;
    txt := txt + '    return _pxxo' + NL;
  end;
  PySubSnippet(txt, line, b);
  while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
  PyTbInsert(e, b);
  { the methods, from the end }
  for k := e - 2 downto j do
  begin
    if (Tokens[k].Kind <> tkIdent) or (Tokens[k - 1].Kind in [tkDot, tkFunction, tkClass]) then Continue;
    if (Tokens[k + 1].Kind = tkAssign) and (Tokens[k - 1].Kind in [tkLParen, tkComma]) then Continue;
    w := PyLexTokText(k);
    inside := False;
    for i := 0 to nCaps - 1 do if caps[i] = w then inside := True;
    if (w = nm) and again and (Tokens[k + 1].Kind = tkLParen) then begin w := mk; inside := True; end;
    if not inside then Continue;
    { the method around it }
    m := PySubDefOf(k, lo);
    while (m >= 0) and (PySubOuter(m, lo) <> c) do m := PySubOuter(m, lo);
    if m < 0 then Continue;
    if PySubBoundAt(k, m, PyNcEnd(m), w) then Continue;
    if isEnum then PyNcSetName(k, mk + w)
    else
    begin
      slf := PyLexTokText(m + 3);
      PySubSnippet(slf + '.' + PYSUB_CAP + w + NL, Tokens[k].Line, b);
      b.N := 3;
      RemoveTokens(k, 1);
      PyTbInsert(k, b);
    end;
  end;
  pre := '';
  if isEnum then
  begin
    for i := 0 to nCaps - 1 do pre := pre + mk + caps[i] + ' = None' + NL;
    PySubSnippet(pre, line, b);
    while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
    at := PySubImportSpot(lo);
    PySubInsertTop(at, lo, b);
  end
  else
  begin
    { behind the fields: the first def }
    d := 1;
    at := -1;
    for k := PySubBody(c) to PyNcEnd(c) - 2 do
      if Tokens[k].Kind = tkIndent then Inc(d)
      else if Tokens[k].Kind = tkDedent then Dec(d)
      else if (d = 1) and (Tokens[k].Kind = tkFunction) and (at < 0) then at := PySubDecorated(k, lo);
    for i := 0 to nCaps - 1 do pre := pre + PYSUB_CAP + caps[i] + ' = None' + NL;
    PySubSnippet(pre, line, b);
    while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
    PyTbInsert(at, b);
  end;
end;

{ What kind of class c is: 1 a dataclass, 2 an Enum }
function PySubCapKind(c, lo: Integer): Integer;
var k: Integer; w: AnsiString;
begin
  Result := 0;
  for k := PySubDecorated(c, lo) to c - 1 do if PyNcIs(k, 'dataclass') then Result := 1;
  if (Result = 0) and (PySubDecorated(c, lo) = c) and (Tokens[c + 2].Kind = tkLParen) then
  begin
    k := PySubClose(c + 2) - 1;
    w := PyLexTokText(k);
    if (w = 'Enum') or (w = 'IntEnum') or (w = 'StrEnum') or (w = 'Flag') or (w = 'IntFlag') then Result := 2;
  end;
end;

{ Is w bound in the def d by one statement only, behind the class [c, e) and
  outside a loop? Whoever constructs the class has the one value then. }
function PySubBoundLate(d, c, e, lo: Integer; const w: AnsiString): Boolean;
var k, z, n, o, dEnd: Integer;
begin
  Result := False;
  dEnd := PyNcEnd(d);
  if PyNcBinds(d, PySubBody(d), -1, -1, w) or PySubOwnFrom(d, PySubBody(d), c, w) then Exit;
  n := 0;
  k := e;
  while k < dEnd - 1 do
  begin
    z := k;
    if (Tokens[k].Kind in [tkFunction, tkClass]) and (PyNcEnd(k) > k) then z := PyNcEnd(k)
    else
    begin
      while (z < dEnd) and not (Tokens[z].Kind in [tkNewline, tkSemicolon, tkIndent, tkDedent]) do Inc(z);
      Inc(z);
    end;
    if (z > k + 1) and PySubOwnFrom(d, k, z, w) then
    begin
      Inc(n);
      if PySubIsFor(k) then Exit;
      o := PySubOuter(k, lo);
      while o > d do
      begin
        if (Tokens[o].Kind = tkWhile) or PySubIsFor(o) then Exit;
        o := PySubOuter(o, lo);
      end;
    end;
    k := z;
  end;
  Result := n = 1;
end;

procedure PySubCaptureClass(c, lo: Integer);
var defs: array[0..15] of Integer;
    below: AnsiString;         { the captured names of its base }
    nBelow: Integer;
    caps: array[0..PYSUB_CAPS - 1] of AnsiString;
    nDefs, nCaps, i, j, k, e, m, me, mb, d, br, init, x, q, dEnd, nEd: Integer;
    nm, w, base, slf, txt: AnsiString;
    edAt, edRem: array of Integer;
    edB: array of TPyTokBuf;
    b, pars, args: TPyTokBuf;
    first: array[0..15] of Integer;   { the outermost loop inside defs[i] around c }
    bound, plain: Boolean;

  procedure Edit(at, rem: Integer);
  begin
    if nEd >= Length(edAt) then
    begin
      SetLength(edAt, 2 * nEd + 16);
      SetLength(edRem, 2 * nEd + 16);
      SetLength(edB, 2 * nEd + 16);
    end;
    edAt[nEd] := at;
    edRem[nEd] := rem;
    edB[nEd] := b;
    PyTbInit(b);
    Inc(nEd);
  end;

  { the captured values, as the code at hand reaches them }
  procedure Caps_(line: Integer);
  var z: Integer;
  begin
    for z := 0 to nCaps - 1 do
    begin
      if z > 0 then PyTbAdd(b, tkComma, '', line);
      if m >= 0 then
      begin
        PyTbAdd(b, tkIdent, slf, line);
        PyTbAdd(b, tkDot, '', line);
        PyTbAdd(b, tkIdent, PYSUB_CAP + caps[z], line);
      end
      else PyTbAdd(b, tkIdent, caps[z], line);
    end;
  end;

  { is the base at k a class of the same def, above this one? }
  function LocalClass(k: Integer): Boolean;
  var x: Integer;
  begin
    Result := False;
    for x := c - 1 downto lo + 1 do
      if (Tokens[x].Kind = tkClass) and PyNcIs(x + 1, PyLexTokText(k)) then
      begin
        Result := PyNcLineStart(x, lo) and (PySubDefOf(x, lo) = PySubDefOf(c, lo));
        Exit;
      end;
  end;

begin
  if (PySubDecorated(c, lo) <> c) or (Tokens[c].IVal = NC_CAPS) then Exit;
  j := PySubBody(c);
  e := PyNcEnd(c);
  if (j < 0) or (Tokens[c + 1].Kind <> tkIdent) then Exit;
  nm := PyLexTokText(c + 1);
  nDefs := 0;
  k := PySubOuter(c, lo);
  i := -1;
  while (k >= 0) and (nDefs < 16) do
  begin
    if Tokens[k].Kind = tkFunction then
    begin
      defs[nDefs] := k;
      first[nDefs] := i;
      Inc(nDefs);
    end
    else if (Tokens[k].Kind = tkClass) and (nDefs = 0) then Exit
    else if PyNcIs(k, 'async') then Exit
    else if (Tokens[k].Kind in [tkFor, tkWhile]) or PyNcIs(k, 'for') or PyNcIs(k, 'while') then i := k;
    k := PySubOuter(k, lo);
  end;
  if nDefs = 0 then Exit;
  dEnd := PyNcEnd(defs[0]);
  if dEnd < 0 then Exit;

  { what the methods read of the enclosing defs, behind what those of its base do }
  nCaps := 0;
  below := '';
  if (Tokens[c + 2].Kind = tkLParen) and (Tokens[c + 3].Kind = tkIdent) and (Tokens[c + 4].Kind = tkRParen) then
    below := PySubCapsOf(c, lo, PyLexTokText(c + 3));
  w := '';
  for k := 1 to Length(below) do
    if below[k] <> ',' then AppendChar(w, below[k])
    else
    begin
      caps[nCaps] := w;
      Inc(nCaps);
      w := '';
    end;
  nBelow := nCaps;
  init := -1;
  m := -1; me := -1; mb := -1;
  d := 1;
  br := 0;
  plain := True;
  for k := c + 2 to e - 1 do
  begin
    if k = me then m := -1;
    if (k >= j) and (Tokens[k].Kind = tkIndent) then Inc(d)
    else if (k >= j) and (Tokens[k].Kind = tkDedent) then Dec(d);
    if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
    else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br);
    if (k >= j) and (d = 1) and (Tokens[k].Kind = tkFunction) then
    begin
      m := k;
      me := PyNcEnd(k);
      mb := PySubBody(k);
      if (me < 0) or (mb < 0) then Exit;
      plain := Tokens[k + 3].Kind = tkIdent;
      x := PySubDecorated(k, lo);
      while x < k do
      begin
        if PyNcIs(x, 'staticmethod') or PyNcIs(x, 'classmethod') then plain := False;
        Inc(x);
      end;
      if PyNcIs(k + 1, '__new__') or PyNcIs(k + 1, '_pxx_new') then Exit;
      if PyNcIs(k + 1, '__init__') then
      begin
        init := k;
        if not plain then Exit;
      end;
    end;
    if (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind <> tkDot) and not PyNcIs(k, nm) and
       not ((nBelow > 0) and (k = c + 3)) and
       not ((k < j) and (Tokens[k - 1].Kind in [tkLParen, tkComma]) and LocalClass(k)) and
       not (Tokens[k - 1].Kind in [tkFunction, tkClass]) and
       { an attribute that the class body makes }
       not ((m < 0) and (Tokens[k + 1].Kind in [tkAssign, tkColon]) and
            (Tokens[k - 1].Kind in [tkNewline, tkIndent, tkDedent])) and
       not ((br > 0) and (Tokens[k + 1].Kind = tkAssign)) then
    begin
      w := PyLexTokText(k);
      bound := (m >= 0) and PySubBoundAt(k, m, me, w);
      if bound and PySubNonlocal(m, me, w) then Exit;
      for i := 0 to nCaps - 1 do
        if caps[i] = w then
        begin
          if not bound and ((m < 0) or (k < mb) or not plain) then Exit;
          bound := True;
        end;
      if not bound then
        for i := 0 to nDefs - 1 do
        begin
          x := PyNcEnd(defs[i]);
          if x < 0 then Exit;
          if PySubDefOwn(defs[i], x, w) then
          begin
            if PySubOnlyDotted(c, e, defs[i], lo, w) or PySubIsAnn(k) and PySubLocalClass(defs[i], c, lo, w) then Break;
            if (m < 0) or (k < mb) or not plain or (nCaps >= PYSUB_CAPS) then Exit;
            if PySubOwnFrom(defs[i], e, x, w) and not PySubBoundLate(defs[i], c, e, lo, w) or PySubNonlocal(defs[i], x, w) then Exit;
            if first[i] >= 0 then
              if PySubOwnFrom(defs[i], first[i], PyNcEnd(first[i]), w) then Exit;
            caps[nCaps] := w;
            Inc(nCaps);
            Break;
          end;
        end;
    end;
  end;
  if nCaps = 0 then Exit;

  { the edits, in token order }
  nEd := 0;
  PyTbInit(b);
  base := '';
  if (Tokens[c + 2].Kind = tkLParen) and (Tokens[c + 3].Kind <> tkRParen) then base := PyLexTokText(c + 3);
  if init < 0 then
  begin
    txt := 'def __init__(self';
    for i := 0 to nCaps - 1 do txt := txt + ', ' + PYSUB_CAP + caps[i];
    if base <> '' then txt := txt + ', *a, **k';
    txt := txt + '):' + #10;
    for i := 0 to nCaps - 1 do txt := txt + '    self.' + PYSUB_CAP + caps[i] + ' = ' + PYSUB_CAP + caps[i] + #10;
    if base <> '' then
    begin
      txt := txt + '    super().__init__(';
      for i := 0 to nBelow - 1 do txt := txt + PYSUB_CAP + caps[i] + ', ';
      txt := txt + '*a, **k)' + #10;
    end;
  end;
  m := -1; me := -1; mb := -1;
  d := 0;
  br := 0;
  for k := defs[0] + 3 to dEnd - 1 do
  begin
    if k = me then m := -1;
    if (k = j) and (init < 0) then
    begin
      PySubSnippet(txt, Tokens[c].Line, b);
      Edit(k, 0);
    end;
    if (k >= j) and (k < e) then
      if Tokens[k].Kind = tkIndent then Inc(d)
      else if Tokens[k].Kind = tkDedent then Dec(d);
    if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
    else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br);
    if (k >= j) and (k < e) and (d = 0) and (Tokens[k].Kind = tkFunction) then
    begin
      m := k;
      me := PyNcEnd(k);
      mb := PySubBody(k);
      slf := PyLexTokText(k + 3);
    end;
    if (init >= 0) and (k = init + 4) then
    begin
      for i := 0 to nCaps - 1 do
      begin
        PyTbAdd(b, tkComma, '', Tokens[k].Line);
        PyTbAdd(b, tkIdent, PYSUB_CAP + caps[i], Tokens[k].Line);
      end;
      Edit(k, 0);
    end;
    if (init >= 0) and (m = init) and (k = mb) then
    begin
      for i := 0 to nCaps - 1 do
      begin
        PyTbAdd(b, tkIdent, slf, Tokens[k].Line);
        PyTbAdd(b, tkDot, '', Tokens[k].Line);
        PyTbAdd(b, tkIdent, PYSUB_CAP + caps[i], Tokens[k].Line);
        PyTbAdd(b, tkAssign, '', Tokens[k].Line);
        PyTbAdd(b, tkIdent, PYSUB_CAP + caps[i], Tokens[k].Line);
        PyTbAdd(b, tkNewline, '', Tokens[k].Line);
      end;
      Edit(k, 0);
    end;
    if (Tokens[k].Kind <> tkIdent) or (Tokens[k - 1].Kind in [tkDot, tkFunction, tkClass]) or
       ((br > 0) and (Tokens[k + 1].Kind = tkAssign)) then Continue;
    if PyNcIs(k, nm) then
    begin
      if (k > c) and (k < j) then Exit;
      x := k;
      while (x > lo) and not PyNcLineStart(x, lo) do Dec(x);
      if Tokens[x].Kind = tkClass then
      begin
        { the base of another one: that takes the names over (PySubCaptures) }
        if (x > c) and (k = x + 3) and (Tokens[k + 1].Kind = tkRParen) and (PySubDefOf(x, lo) = defs[0]) and
           (PySubDecorated(x, lo) = x) then Continue;
        Exit;
      end;
      if Tokens[k + 1].Kind = tkLParen then
      begin
        Caps_(Tokens[k].Line);
        if Tokens[k + 2].Kind <> tkRParen then PyTbAdd(b, tkComma, '', Tokens[k].Line);
        Edit(k + 2, 0);
      end
      else if (Tokens[k - 1].Kind = tkRaise) and (Tokens[k + 1].Kind = tkNewline) then
      begin
        PyTbAdd(b, tkLParen, '', Tokens[k].Line);
        Caps_(Tokens[k].Line);
        PyTbAdd(b, tkRParen, '', Tokens[k].Line);
        Edit(k + 1, 0);
      end
      else if (Tokens[k - 1].Kind in [tkAssign, tkComma, tkLParen, tkLBrack, tkBegin, tkColon, tkExit]) and
              (Tokens[k + 1].Kind in [tkNewline, tkSemicolon, tkComma, tkRParen, tkRBrack, tkEnd]) then
      begin
        { the call it is an argument of }
        i := 0;
        q := k - 1;
        while (q > x) and not ((i = 0) and (Tokens[q].Kind = tkLParen) and (Tokens[q - 1].Kind = tkIdent)) do
        begin
          if Tokens[q].Kind = tkRParen then Inc(i)
          else if (Tokens[q].Kind = tkLParen) and (i > 0) then Dec(i);
          Dec(q);
        end;
        if (q > x) and (PyNcIs(q - 1, 'isinstance') or PyNcIs(q - 1, 'issubclass')) then Continue;
        if PyNcIs(x, 'except') or (Tokens[x].Kind = tkExcept) then Continue;
        PyTbInit(pars);
        PyTbInit(args);
        if init >= 0 then
        begin
          if not PySubPassOn(init, Tokens[k].Line, pars, args) then Exit;
        end
        else if base <> '' then
        begin
          PySubSnippet('*a, **k'#10, Tokens[k].Line, pars);
          while pars.T[pars.N - 1].Kind in [tkNewline, tkEOF] do Dec(pars.N);
          PyTbCat(args, pars);
        end;
        PyTbAdd(b, tkLParen, '', Tokens[k].Line);
        PyTbAdd(b, tkIdent, 'lambda', Tokens[k].Line);
        PyTbCat(b, pars);
        PyTbAdd(b, tkColon, '', Tokens[k].Line);
        PyTbAdd(b, tkIdent, nm, Tokens[k].Line);
        PyTbAdd(b, tkLParen, '', Tokens[k].Line);
        Caps_(Tokens[k].Line);
        if args.N > 0 then PyTbAdd(b, tkComma, '', Tokens[k].Line);
        PyTbCat(b, args);
        PyTbAdd(b, tkRParen, '', Tokens[k].Line);
        PyTbAdd(b, tkRParen, '', Tokens[k].Line);
        Edit(k, 1);
      end;
      Continue;
    end;
    if (m < 0) or (k < mb) then Continue;
    if (nBelow > 0) and (m = init) and PyNcIs(k, 'super') and (Tokens[k + 1].Kind = tkLParen) and
       (Tokens[k + 2].Kind = tkRParen) and PyNcIs(k + 4, '__init__') and (Tokens[k + 5].Kind = tkLParen) then
    begin
      for i := 0 to nBelow - 1 do
      begin
        if i > 0 then PyTbAdd(b, tkComma, '', Tokens[k].Line);
        PyTbAdd(b, tkIdent, PYSUB_CAP + caps[i], Tokens[k].Line);
      end;
      if Tokens[k + 6].Kind <> tkRParen then PyTbAdd(b, tkComma, '', Tokens[k].Line);
      Edit(k + 6, 0);
      Continue;
    end;
    w := PyLexTokText(k);
    for i := 0 to nCaps - 1 do
      if (caps[i] = w) and not PySubBoundAt(k, m, me, w) then
      begin
        PyTbAdd(b, tkIdent, slf, Tokens[k].Line);
        PyTbAdd(b, tkDot, '', Tokens[k].Line);
        PyTbAdd(b, tkIdent, PYSUB_CAP + w, Tokens[k].Line);
        Edit(k, 1);
      end;
  end;
  Tokens[c].IVal := NC_CAPS;
  PySubCapDone := PySubCapDone + ':' + nm + '@' + AIntToStr(Tokens[c].Line) + '=';
  for i := 0 to nCaps - 1 do PySubCapDone := PySubCapDone + caps[i] + ',';
  PySubCapDone := PySubCapDone + ':';
  for i := nEd - 1 downto 0 do
  begin
    if edRem[i] > 0 then RemoveTokens(edAt[i], edRem[i]);
    PyTbInsert(edAt[i], edB[i]);
  end;
end;

{ txt, whose first line is indented already, with the rest four further in }
function PySubIndentLines(const txt: AnsiString): AnsiString;
var i: Integer;
begin
  Result := '';
  for i := 1 to Length(txt) do
  begin
    AppendChar(Result, txt[i]);
    if txt[i] = #10 then Result := Result + '    ';
  end;
end;

{ Does the class body [j, e) bind nm itself? What its methods bind is theirs,
  and what a comprehension or a lambda in a value binds is that value's. }
function PySubBodyBinds(j, e, lo: Integer; const nm: AnsiString): Boolean;
var k, q, br: Integer;
begin
  Result := True;
  k := j;
  while k < e do
  begin
    if not PyNcLineStart(k, lo) or (Tokens[k].Kind in [tkNewline, tkIndent, tkDedent]) then begin Inc(k); Continue; end;
    if Tokens[k].Kind = tkFunction then
    begin
      q := PyNcEnd(k);
      if (q <= k) or PyNcIs(k + 1, nm) then Exit;
      k := q;
      Continue;
    end;
    q := k;
    br := 0;
    while (q < e) and not (Tokens[q].Kind in [tkNewline, tkIndent, tkDedent]) do
    begin
      if Tokens[q].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
      else if Tokens[q].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
      else if (br = 0) and (Tokens[q].Kind = tkAssign) and PyNcIs(q - 1, nm) then Exit;
      Inc(q);
    end;
    if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind in [tkAssign, tkColon]) then
    begin
      if PyNcIs(k, nm) then Exit;
    end
    else if PyNcBinds(k, q, -1, -1, nm) then Exit;
    k := q;
  end;
  Result := False;
end;

{ `items = []` in the body of a class in a def: evaluated where the class
  statement is, and given to every instance. When the class is a base, or read by
  its name, the value goes into the class behind the statement instead. }
procedure PySubLocalVal(c, lo: Integer);
const MAXV = 16;
var at, fin: array[0..MAXV - 1] of Integer;
    vn: array[0..MAXV - 1] of AnsiString;
    n, i, j, k, e, d, dA, dB, o, x, init, line: Integer;
    nm, id, slf, txt: AnsiString;
    esc, named, defNames, lit, hasBase, data: Boolean;
    b, pre: TPyTokBuf;

  { a class statement of the def: the same class on every call }
  function PySubLocalCls(const w: AnsiString): Boolean;
  var k: Integer;
  begin
    Result := True;
    for k := dA to c do
      if (Tokens[k].Kind = tkClass) and PyNcIs(k + 1, w) and PyNcLineStart(k, lo) then Exit;
    Result := False;
  end;

begin
  data := False;
  k := PySubDecorated(c, lo);
  if k <> c then
  begin
    { a dataclass: its annotated lines are fields, the others belong to it }
    while (k < c) and not PyNcIs(k, 'dataclass') do Inc(k);
    if k = c then Exit;
    data := True;
  end;
  o := PySubOuter(c, lo);
  while (o >= 0) and (Tokens[o].Kind <> tkFunction) do
  begin
    if Tokens[o].Kind = tkClass then Exit;
    o := PySubOuter(o, lo);
  end;
  if o < 0 then Exit;
  dA := o;
  dB := PyNcEnd(o);
  e := PyNcEnd(c);
  j := PySubBody(c);
  if (dB < 0) or (e < 0) or (j < 0) or (Tokens[c + 1].Kind <> tkIdent) then Exit;
  nm := PyLexTokText(c + 1);
  line := Tokens[c].Line;
  k := c + 2;
  while (k < j) and (Tokens[k].Kind <> tkNewline) do
  begin
    if PyNcIs(k, 'Enum') or PyNcIs(k, 'IntEnum') or PyNcIs(k, 'Flag') or PyNcIs(k, 'IntFlag') or
       PyNcIs(k, 'StrEnum') or PyNcIs(k, 'NamedTuple') or PyNcIs(k, 'TypedDict') then Exit;
    Inc(k);
  end;
  hasBase := (Tokens[c + 2].Kind = tkLParen) and (Tokens[c + 3].Kind <> tkRParen) and not PyNcIs(c + 3, 'object');
  { the values }
  n := 0;
  init := -1;
  d := 0;
  defNames := False;
  k := j;
  while k < e - 1 do
  begin
    if Tokens[k].Kind = tkIndent then Inc(d)
    else if Tokens[k].Kind = tkDedent then Dec(d)
    else if (d = 0) and PyNcLineStart(k, lo) then
      if Tokens[k].Kind = tkFunction then
      begin
        if PyNcIs(k + 1, '__init__') then
        begin
          init := k;
          if (Tokens[k + 3].Kind <> tkIdent) or (PySubBody(k) < 0) then Exit;
        end;
        if PyNcEnd(k) < 0 then Exit;
        k := PyNcEnd(k);
        Continue;
      end
      else if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind in [tkAssign, tkColon]) and
              not (data and (Tokens[k + 1].Kind = tkColon)) then
      begin
        x := k + 1;
        while not (Tokens[x].Kind in [tkNewline, tkAssign, tkEOF]) do Inc(x);
        if Tokens[x].Kind = tkAssign then
        begin
          i := x + 1;
          if Tokens[i].Kind = tkMinus then Inc(i);
          lit := (Tokens[i].Kind in [tkInteger, tkFloat, tkString, tkTrue, tkFalse, tkNil]) and (Tokens[i + 1].Kind = tkNewline) or
                 PyNcBuiltinMember(i);
          if Tokens[i].Kind = tkLParen then
          begin
            while Tokens[i + 1].Kind in [tkComma, tkString, tkInteger, tkRParen] do Inc(i);
            lit := Tokens[i + 1].Kind = tkNewline;
          end;
          if not lit then
          begin
            if n >= MAXV then Exit;
            at[n] := k;
            vn[n] := PyLexTokText(k);
            i := x + 1;
            while not (Tokens[i].Kind in [tkNewline, tkSemicolon, tkEOF]) do
            begin
              if Tokens[i].Kind = tkAssign then
                if Tokens[i - 1].Kind <> tkIdent then Exit;
              if Tokens[i].Kind = tkFunction then Exit;
              if (Tokens[i].Kind = tkIdent) and (Tokens[i - 1].Kind <> tkDot) then
              begin
                { a name of the class body itself }
                if PySubBodyBinds(j, e, lo, PyLexTokText(i)) then Exit;
                if PyNcBinds(dA, dB, c, e, PyLexTokText(i)) and not PySubLocalCls(PyLexTokText(i)) then defNames := True;
              end;
              Inc(i);
            end;
            if Tokens[i].Kind <> tkNewline then Exit;
            fin[n] := i;
            Inc(n);
            k := i;
          end;
        end;
      end;
    Inc(k);
  end;
  if n = 0 then Exit;
  { how the def uses the class }
  esc := False;
  named := False;
  for k := dA to dB - 1 do
  begin
    if (Tokens[k].Kind = tkDot) and (Tokens[k + 1].Kind = tkIdent) then
      if PyNcIs(k - 1, nm) or PyNcIs(k - 1, 'cls') or PyNcIs(k - 1, '__class__') or
         ((k > c) and (k < e) and (Tokens[k - 1].Kind = tkRParen)) then
        for i := 0 to n - 1 do
          if PyNcIs(k + 1, vn[i]) then named := True;
    if (k = c + 1) or not PyNcIs(k, nm) or (Tokens[k - 1].Kind = tkDot) then Continue;
    x := k;
    while (x > lo) and not PyNcLineStart(x, lo) do Dec(x);
    if Tokens[x].Kind = tkClass then named := True
    else if (Tokens[k + 1].Kind in [tkLParen, tkDot]) or (Tokens[x].Kind = tkExcept) or (Tokens[k - 1].Kind = tkRaise) then
    else
    begin
      x := k - 1;
      while Tokens[x].Kind in [tkComma, tkIdent, tkDot] do Dec(x);
      if Tokens[x].Kind = tkLParen then
        if PyNcIs(x - 1, 'isinstance') or PyNcIs(x - 1, 'issubclass') then Continue;
      esc := True;
    end;
  end;
  { what is looked up in the class, not in the object: a special method, and
    what stands for an abstract one }
  for i := 0 to n - 1 do
    if (Copy(vn[i], 1, 2) = '__') or (Pos('.' + vn[i] + ':', PyAbstractMeths) > 0) then
    begin
      if esc then Exit;
      named := True;
      defNames := False;
    end;
  if data then
  begin
    if esc then Exit;
    named := True;
  end;
  Str(line, id);
  if named or (esc and not defNames) then
  begin
    { into the class, behind it }
    if esc or defNames and named then Exit;
    PyTbInit(pre);
    for i := 0 to n - 1 do
    begin
      PyTbAdd(pre, tkIdent, nm, line);
      PyTbAdd(pre, tkDot, '', line);
      pre.T[pre.N - 1].IVal := NC_RESET;
      PyTbAdd(pre, tkIdent, vn[i], line);
      x := at[i];
      while Tokens[x].Kind <> tkAssign do Inc(x);
      for k := x to fin[i] do PyTbTok(pre, Tokens[k]);
    end;
    PyTbInsert(e, pre);
    for i := n - 1 downto 0 do
    begin
      x := at[i];
      while Tokens[x].Kind <> tkAssign do Inc(x);
      RemoveTokens(x + 1, fin[i] - x - 1);
      PyTbInit(b);
      PyTbAdd(b, tkNil, 'None', line);
      PyTbInsert(x + 1, b);
    end;
    Exit;
  end;
  { to the instances }
  if init >= 0 then slf := PyLexTokText(init + 3) else slf := 'self';
  txt := '';
  for i := 0 to n - 1 do txt := txt + slf + '.' + vn[i] + ' = _pxxcv_' + id + '_' + vn[i] + #10;
  if init < 0 then
  begin
    if hasBase then txt := 'def __init__(self, *a, **k):'#10'    ' + PySubIndentLines(txt) + 'super().__init__(*a, **k)'#10
    else txt := 'def __init__(self):'#10'    ' + PySubIndentLines(txt) + 'pass'#10;
  end;
  PyTbInit(pre);
  for i := 0 to n - 1 do
  begin
    PyTbAdd(pre, tkIdent, '_pxxcv_' + id + '_' + vn[i], line);
    x := at[i];
    while Tokens[x].Kind <> tkAssign do Inc(x);
    for k := x to fin[i] do PyTbTok(pre, Tokens[k]);
  end;
  PySubSnippet(txt, line, b);
  if init >= 0 then init := PySubBody(init) else init := j;
  { from the back: the values out, the constructor's lines in }
  x := n - 1;
  k := e;
  while k >= j do
  begin
    if (x >= 0) and (k = at[x]) then
    begin
      RemoveTokens(k, fin[x] - k + 1);
      Dec(x);
    end;
    if k = init then PyTbInsert(k, b);
    Dec(k);
  end;
  PyTbInsert(c, pre);
end;

{ A class in a def is one class for every call, so a store to an attribute of it,
      def test():
          class A:
              n = 0
              def __init__(self): A.n += 1
  would be seen by the next call. It is not when the def runs once (a def of the
  main file, called in one place outside a loop), or when nothing of the call can
  live on (no value returned or yielded, no call of itself): then `A.n = 0`
  behind the class statement starts each call afresh. The dot of a store that is
  fine is marked, for PyNcLocalMayMove. }
procedure PySubClassCounters(lo: Integer);
var c, d, dEnd, e, k, j, x, z, q, own, bs: Integer;
    nm, w, done: AnsiString;
    once, fresh, isBase, isCls, ok: Boolean;
    b: TPyTokBuf;

  function InLoop(k: Integer): Boolean;
  begin
    Result := True;
    k := PySubOuter(k, lo);
    while (k >= 0) and not (Tokens[k].Kind in [tkFunction, tkClass]) do
    begin
      if PySubIsFor(k) or (Tokens[k].Kind = tkWhile) then Exit;
      k := PySubOuter(k, lo);
    end;
    Result := False;
  end;

  { the statement of the body of the class at c that gives it w, -1 }
  function Attr(c: Integer; const w: AnsiString): Integer;
  var k, e, d: Integer;
  begin
    Result := -1;
    d := 0;
    k := PySubBody(c);
    e := PyNcEnd(c);
    if k < 0 then Exit;
    while k < e - 1 do
    begin
      if Tokens[k].Kind = tkIndent then Inc(d)
      else if Tokens[k].Kind = tkDedent then Dec(d)
      else if (d = 0) and PyNcLineStart(k, lo) and PyNcIs(k, w) and (Tokens[k + 1].Kind in [tkAssign, tkColon]) then
        if PySubTop(k, PySubLineEnd(k), tkAssign, '') > k then Result := k;
      Inc(k);
    end;
  end;

begin
  c := TokCount - 4;
  while c > lo + 1 do
  begin
    Dec(c);
    if (Tokens[c].Kind <> tkClass) or not PyNcLineStart(c, lo) or (Tokens[c + 1].Kind <> tkIdent) then Continue;
    d := PySubOuter(c, lo);
    while (d >= 0) and not (Tokens[d].Kind in [tkFunction, tkClass]) do d := PySubOuter(d, lo);
    if d < 0 then Continue;
    if (Tokens[d].Kind <> tkFunction) or InLoop(c) then Continue;
    dEnd := PyNcEnd(d);
    e := PyNcEnd(c);
    if (dEnd < 0) or (e < 0) or (PySubBody(c) < 0) then Continue;
    nm := PyLexTokText(c + 1);
    PySubRunsHow(d, lo, once, fresh);
    if not once and not fresh then Continue;
    isBase := False;
    for k := d to dEnd - 1 do
      if (Tokens[k].Kind = tkClass) and (k <> c) and (Tokens[k + 2].Kind = tkLParen) then
        for x := k + 3 to PySubClose(k + 2) - 1 do if PyNcIs(x, nm) then isBase := True;
    done := ',';
    PyTbInit(b);
    for k := d to dEnd - 1 do
      if (Tokens[k].Kind = tkDot) and (Tokens[k].IVal <> NC_RESET) and (Tokens[k + 1].Kind = tkIdent) and
         (Tokens[k + 2].Kind in [tkAssign, tkPlusEq, tkMinusEq, tkStarEq, tkSlashEq, tkModEq, tkTrueDivEq,
          tkAmpEq, tkPipeEq, tkXorEq, tkShlEq, tkShrEq, tkPowEq]) then
      begin
        isCls := PyNcIs(k - 1, 'cls') or PyNcIs(k - 1, '__class__');
        if isCls then
        begin
          { of this class }
          own := PySubOuter(k, lo);
          while (own >= 0) and (Tokens[own].Kind <> tkClass) do own := PySubOuter(own, lo);
          if own <> c then Continue;
        end
        else if not PyNcIs(k - 1, nm) or (Tokens[k - 2].Kind = tkDot) then Continue;
        if once then
        begin
          Tokens[k].IVal := NC_RESET;
          Continue;
        end;
        if isCls and isBase then Continue;
        w := PyLexTokText(k + 1);
        x := Attr(c, w);
        if (x < 0) or (PySubDecorated(c, lo) <> c) then Continue;
        z := PySubLineEnd(x);
        q := PySubTop(x, z, tkAssign, '') + 1;
        bs := q;
        if Tokens[bs].Kind = tkMinus then Inc(bs);
        ok := (bs = z - 1) and (Tokens[bs].Kind in [tkInteger, tkFloat, tkString, tkTrue, tkFalse, tkNil]);
        Tokens[k].IVal := NC_RESET;
        { PySubLocalVal does the others }
        if not ok or (Pos(',' + w + ',', done) > 0) then Continue;
        done := done + w + ',';
        PyTbTok(b, Tokens[c + 1]);
        PyTbAdd(b, tkDot, '', Tokens[c].Line);
        b.T[b.N - 1].IVal := NC_RESET;
        PyTbTok(b, Tokens[x]);
        PyTbAdd(b, tkAssign, '', Tokens[c].Line);
        for j := q to z - 1 do PyTbTok(b, Tokens[j]);
        PyTbAdd(b, tkNewline, '', Tokens[c].Line);
      end;
    if b.N > 0 then PyTbInsert(e, b);
  end;
end;

procedure PySubLocalVals(lo: Integer);
var i: Integer;
begin
  i := TokCount - 5;
  while i > lo do
  begin
    if (Tokens[i].Kind = tkClass) and PyNcLineStart(i, lo) then PySubLocalVal(i, lo);
    Dec(i);
  end;
end;

{ `class out: @staticmethod def write(x): fp.write(x)` in a def, a class of
  static methods that read names of the def and that nobody calls: a namespace.
  An object of it can hold those names (PySubCaptureClass), so it is one. }
procedure PySubLocalStatics(lo: Integer);
var i, d, e, k, x, q: Integer; nm, alt: AnsiString; b: TPyTokBuf; ok, reads: Boolean;
begin
  for i := TokCount - 6 downto lo + 1 do
  begin
    if (Tokens[i].Kind <> tkClass) or (Tokens[i + 1].Kind <> tkIdent) or (Tokens[i + 2].Kind <> tkColon) or
       (Tokens[i + 3].Kind <> tkNewline) or (Tokens[i + 4].Kind <> tkIndent) then Continue;
    if not PyNcLineStart(i, lo) then Continue;
    d := PySubDefOf(i, lo);
    if (d < 0) or PySubInClassBody(i, lo) or (PySubDecorated(i, lo) <> i) then Continue;
    e := PyNcEnd(i);
    if e < 0 then Continue;
    { its body: static methods and nothing else }
    ok := False;
    k := i + 5;
    if PyNcIs(k, '__doc__') and (Tokens[k + 1].Kind = tkAssign) then k := PySubLineEnd(k) + 1;    { PySubClassDocs' }
    if (Tokens[k].Kind = tkString) and (Tokens[k + 1].Kind = tkNewline) then k := k + 2;
    while (k < e) and (Tokens[k].Kind = tkAt) do
    begin
      ok := PyNcIs(k + 1, 'staticmethod') and (Tokens[k + 2].Kind = tkNewline) and
            (Tokens[k + 3].Kind = tkFunction) and (Tokens[k + 5].Kind = tkLParen);
      if not ok then Break;
      k := PyNcEnd(k + 3);
      if k < 0 then begin ok := False; Break; end;
    end;
    if not ok or (Tokens[k].Kind <> tkDedent) then Continue;
    nm := PyLexTokText(i + 1);
    { never called, subclassed or asked about }
    for x := d to PyNcEnd(d) - 1 do
      if PyNcIs(x, nm) and (Tokens[x - 1].Kind <> tkDot) and (x <> i + 1) then
        if (Tokens[x + 1].Kind = tkLParen) or ((Tokens[x + 1].Kind = tkDot) and (Copy(PyLexTokText(x + 2), 1, 2) = '__')) then ok := False;
    if not ok then Continue;
    reads := False;
    x := i + 5;
    while (x < k) and not reads do
    begin
      if (Tokens[x].Kind = tkIdent) and not (Tokens[x - 1].Kind in [tkDot, tkFunction]) and not PyNcIs(x, 'staticmethod') and
         not PySubBoundAt(x, PySubDefOf(x, lo), PyNcEnd(PySubDefOf(x, lo)), PyLexTokText(x)) then
        reads := PyNcBinds(d, PyNcEnd(d), i, e, PyLexTokText(x));
      Inc(x);
    end;
    if not reads then Continue;
    alt := PyNcAltName(nm);
    PyTbInit(b);
    PyTbAdd(b, tkIdent, nm, Tokens[i].Line);
    PyTbAdd(b, tkAssign, '', Tokens[i].Line);
    PyTbAdd(b, tkIdent, alt, Tokens[i].Line);
    PyTbAdd(b, tkLParen, '', Tokens[i].Line);
    PyTbAdd(b, tkRParen, '', Tokens[i].Line);
    PyTbAdd(b, tkNewline, '', Tokens[i].Line);
    PyTbInsert(e, b);
    for q := e - 1 downto i + 5 do
      if (Tokens[q].Kind = tkAt) and PyNcIs(q + 1, 'staticmethod') and (PySubOuter(q, lo) = i) then
      begin
        PyTbInit(b);
        PyTbAdd(b, tkIdent, '_pxxself', Tokens[q].Line);
        if Tokens[q + 6].Kind <> tkRParen then PyTbAdd(b, tkComma, '', Tokens[q].Line);
        PyTbInsert(q + 6, b);
        RemoveTokens(q, 3);
      end;
    PyNcSetName(i + 1, alt);
  end;
end;

{ `if n: class Q: ..` `else: class Q: ..` in a def, `class E(Exception)` in two
  of its blocks: each class gets a name of its own, and Q is a variable. }
procedure PySubLocalAlts(lo: Integer);
var i, k, d, z, n, j, w: Integer; nm, alt: AnsiString; b: TPyTokBuf; ok, more: Boolean;
begin
  i := lo;
  while i < TokCount - 5 do
  begin
    Inc(i);
    if (Tokens[i].Kind <> tkClass) or not PyNcLineStart(i, lo) or (Tokens[i + 1].Kind <> tkIdent) then Continue;
    d := PySubDefOf(i, lo);
    if d < 0 then Continue;
    z := PyNcEnd(d);
    if (z < 0) or PySubInClassBody(i, lo) then Continue;
    nm := PyLexTokText(i + 1);
    n := 0;
    ok := True;
    for k := d to z - 1 do
      if PyNcIs(k, nm) and (Tokens[k - 1].Kind = tkClass) then
      begin
        if (PySubDefOf(k - 1, lo) <> d) or PySubInClassBody(k - 1, lo) or (PyNcEnd(k - 1) < 0) then ok := False;
        { its own body, or a class below another, names it }
        if k - 1 > i then
          if PyNcBinds(k + 1, PyNcEnd(k - 1), -1, -1, nm) then ok := False;
        Inc(n);
      end;
    if not ok or (Pos(PY_CLS_ALT, nm) > 0) then Continue;
    { one class, and nm is assigned beside it }
    if n < 2 then
      if not PyNcBinds(PySubBody(d), z, i, PyNcEnd(i), nm) then Continue;
    k := z;
    while k > d do
    begin
      Dec(k);
      if (Tokens[k].Kind = tkClass) and PyNcIs(k + 1, nm) then
      begin
        alt := PyNcAltName(nm);
        n := PyNcEnd(k);
        PyNcSetName(k + 1, alt);
        { behind it in its block, and in the clauses of the `try` that block is
          of, nm can be no other }
        j := n;
        w := 0;
        { ...unless its block assigns nm again }
        while (j < z) and ((Tokens[j].Kind <> tkDedent) or (w > 0)) do
        begin
          if Tokens[j].Kind = tkIndent then Inc(w) else if Tokens[j].Kind = tkDedent then Dec(w);
          Inc(j);
        end;
        more := PyNcBinds(n, j, -1, -1, nm);
        w := 0;
        if not more then j := n;
        if not more then
        repeat
          while (j < z) and ((Tokens[j].Kind <> tkDedent) or (w > 0)) and
                not ((Tokens[j].Kind = tkClass) and (Copy(PyLexTokText(j + 1), 1, Length(nm) + 6) = nm + PY_CLS_ALT)) do
          begin
            if Tokens[j].Kind = tkIndent then Inc(w)
            else if Tokens[j].Kind = tkDedent then Dec(w)
            else if PyNcIs(j, nm) and (Tokens[j - 1].Kind <> tkDot) and
                    not ((Tokens[j + 1].Kind = tkAssign) and (Tokens[j - 1].Kind in [tkComma, tkLParen])) then PyNcSetName(j, alt);
            Inc(j);
          end;
          more := False;
          if (j < z) and (Tokens[j].Kind = tkDedent) and (PySubOuter(k, lo) >= 0) then
            if (Tokens[PySubOuter(k, lo)].Kind = tkTry) and
               (Tokens[j + 1].Kind in [tkExcept, tkElse, tkFinally]) then
            begin
              Inc(j);
              while not (Tokens[j].Kind in [tkIndent, tkNewline]) do
              begin
                if PyNcIs(j, nm) and (Tokens[j - 1].Kind <> tkDot) then PyNcSetName(j, alt);
                Inc(j);
              end;
              while (Tokens[j].Kind in [tkIndent, tkNewline]) do Inc(j);
              more := True;
            end;
        until not more;
        PyTbInit(b);
        PyTbAdd(b, tkIdent, nm, Tokens[k].Line);
        PyTbAdd(b, tkAssign, '', Tokens[k].Line);
        PyTbAdd(b, tkIdent, alt, Tokens[k].Line);
        PyTbAdd(b, tkNewline, '', Tokens[k].Line);
        PyTbInsert(n, b);
      end;
    end;
  end;
end;

{ `from dataclasses import dataclass` in a def that has a class statement: what
  makes classes is looked for at module level. }
procedure PySubLocalMakers(lo: Integer);
var i, d, e, k, at: Integer; b: TPyTokBuf; ok: Boolean;
begin
  i := lo;
  if i < 0 then i := 0;
  while i < TokCount - 5 do
  begin
    Inc(i);
    if not PyNcIs(i, 'from') or not PyNcLineStart(i, lo) or (Tokens[i + 2].Kind <> tkUses) or
       not (PyNcIs(i + 1, 'dataclasses') or PyNcIs(i + 1, 'typing') or PyNcIs(i + 1, 'enum') or PyNcIs(i + 1, 'abc') or
            PyNcIs(i + 1, 'collections')) then Continue;
    d := PySubDefOf(i, lo);
    if d < 0 then Continue;
    ok := False;
    for k := d to PyNcEnd(d) - 1 do if Tokens[k].Kind = tkClass then ok := True;
    e := PySubLineEnd(i);
    if not ok or (e < 0) or (Tokens[e].Kind <> tkNewline) then Continue;
    { the names mean nothing else in the file }
    for k := i + 3 to e - 1 do
      if (Tokens[k].Kind = tkIdent) and not PyNcIs(k, 'as') then
        if PyNcBinds(lo, TokCount - 1, i, e + 1, PyLexTokText(k)) and not PySubImports(lo, PyLexTokText(i + 1), PyLexTokText(k)) then ok := False;
    if not ok then Continue;
    PyTbInit(b);
    for k := i to e do PyTbTok(b, Tokens[k]);
    PyNcSetName(i, 'pass');
    RemoveTokens(i + 1, e - i - 1);
    at := PySubImportSpot(lo);
    PyTbInsert(at, b);
    i := i + b.N;
  end;
end;

procedure PySubCaptures(lo: Integer);
var i, c, k, line: Integer; done, w: AnsiString; more, once, fresh: Boolean;
begin
  PySubCapDone := '';
  done := ':';
  i := TokCount - 5;
  while i > lo do
  begin
    if (Tokens[i].Kind = tkClass) and PyNcLineStart(i, lo) and
       (Pos(':' + PyLexTokText(i + 1) + '@' + AIntToStr(Tokens[i].Line) + ':', done) = 0) then
    begin
      { a base in the same def goes first }
      c := i;
      repeat
        more := False;
        if (Tokens[c + 2].Kind = tkLParen) and (Tokens[c + 3].Kind = tkIdent) and (Tokens[c + 4].Kind = tkRParen) then
          for k := c - 1 downto lo + 1 do
            if (Tokens[k].Kind = tkClass) and PyNcIs(k + 1, PyLexTokText(c + 3)) and PyNcLineStart(k, lo) then
            begin
              w := PyLexTokText(k + 1) + '@' + AIntToStr(Tokens[k].Line) + ':';
              if (Pos(':' + w, done) = 0) and (PySubDefOf(c, lo) >= 0) and (PySubDefOf(k, lo) = PySubDefOf(c, lo)) then
              begin
                c := k;
                more := True;
              end;
              Break;
            end;
      until not more;
      done := done + PyLexTokText(c + 1) + '@' + AIntToStr(Tokens[c].Line) + ':';
      line := TokCount;
      case PySubCapKind(c, lo) of
        1: PySubCaptureOther(c, lo, False);
        2: PySubCaptureOther(c, lo, True);
      else
      begin
        PySubCaptureClass(c, lo);
        { a class or static method, a __new__ }
        if (Tokens[c].IVal <> NC_CAPS) and (PySubOuter(c, lo) >= 0) and (PySubDecorated(c, lo) = c) then
          if (Tokens[PySubOuter(c, lo)].Kind = tkFunction) and (PySubBody(c) >= 0) then
          begin
            PySubRunsHow(PySubOuter(c, lo), lo, once, fresh);
            if once or fresh then PySubCaptureOther(c, lo, True);
          end;
      end;
      end;
      if c <> i then i := i + (TokCount - line) + 1;      { and the one below it again }
    end;
    Dec(i);
  end;
end;

{ `lambda *a, **k: e`: no lifted lambda collects keywords, a nested def does.
  `def _pxxkwl_N(*a, **k): return e` goes before the statement and its name where
  the lambda was. One inside a comprehension or another lambda stays. }
procedure PySubKwLambdas(lo: Integer);
var i, j, st, colon, e, br, n: Integer; b: TPyTokBuf; ok, hasStar, hasDef: Boolean; nm, num: AnsiString;
begin
  n := 0;
  i := TokCount - 4;
  while i > lo do
  begin
    if PyNcIs(i, 'lambda') and (Tokens[i - 1].Kind <> tkDot) then
    begin
      ok := False;
      hasStar := False;
      hasDef := False;
      br := 0;
      colon := i + 1;
      while not ((br = 0) and (Tokens[colon].Kind = tkColon)) and
            not (Tokens[colon].Kind in [tkNewline, tkEOF]) do
      begin
        if Tokens[colon].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
        else if Tokens[colon].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
        else if (br = 0) and (Tokens[colon].Kind = tkStar) and
                (Tokens[colon + 1].Kind = tkStar) then ok := True
        else if (br = 0) and (Tokens[colon].Kind = tkStar) and
                (Tokens[colon + 1].Kind in [tkIdent, tkComma]) then hasStar := True
        else if (br = 0) and (Tokens[colon].Kind = tkAssign) then hasDef := True;
        Inc(colon);
      end;
      { `lambda x, b=0, *a:`, `lambda *a, b=0:` }
      if hasStar and hasDef then ok := True;
      if ok and (Tokens[colon].Kind = tkColon) then
      begin
        st := i;
        while (st > lo) and not PyNcLineStart(st, lo) do
        begin
          Dec(st);
          if PyNcIs(st, 'lambda') then
          begin
            j := st;          { around this one, or beside it }
            while (j < i) and (Tokens[j].Kind <> tkColon) do Inc(j);
            if PySubExprEnd(j + 1) > i then ok := False;
          end;
        end;
        if (Tokens[st].Kind in [tkWhile, tkElse]) or PyNcIs(st, 'while') or PyNcIs(st, 'elif') then ok := False;
        j := st + 1;
        while ok and not (Tokens[j].Kind in [tkNewline, tkEOF]) do
        begin
          { it reads the target of a comprehension on the line }
          if (Tokens[j].Kind = tkFor) or PyNcIs(j, 'for') then
          begin
            Inc(j);
            while not (Tokens[j].Kind in [tkIn, tkNewline, tkEOF]) and not PyNcIs(j, 'in') do
            begin
              if Tokens[j].Kind = tkIdent then
                for e := i + 1 to PySubExprEnd(colon + 1) - 1 do
                  if PyNcIs(e, PyLexTokText(j)) and (Tokens[e - 1].Kind <> tkDot) then ok := False;
              Inc(j);
            end;
          end
          else Inc(j);
        end;
        if ok then
        begin
          { above the first decorator }
          if Tokens[st].Kind = tkAt then st := PySubDecorated(st, lo);
          e := PySubExprEnd(colon + 1);
          Str(Tokens[i].Line, nm);
          Str(n, num);
          nm := '_pxxkwl_' + nm + '_' + num;
          Inc(n);
          PyTbInit(b);
          PyTbAdd(b, tkFunction, 'def', Tokens[i].Line);
          PyTbAdd(b, tkIdent, nm, Tokens[i].Line);
          PyTbAdd(b, tkLParen, '', Tokens[i].Line);
          for j := i + 1 to colon - 1 do PyTbTok(b, Tokens[j]);
          PyTbAdd(b, tkRParen, '', Tokens[i].Line);
          PyTbAdd(b, tkColon, '', Tokens[i].Line);
          PyTbAdd(b, tkNewline, '', Tokens[i].Line);
          PyTbAdd(b, tkIndent, '', Tokens[i].Line);
          PyTbAdd(b, tkExit, 'return', Tokens[i].Line);
          for j := colon + 1 to e - 1 do PyTbTok(b, Tokens[j]);
          PyTbAdd(b, tkNewline, '', Tokens[i].Line);
          PyTbAdd(b, tkDedent, '', Tokens[i].Line);
          RemoveTokens(i + 1, e - i - 1);
          PyNcSetName(i, nm);
          { a name of a class body is no name to its statements here: in front of
            the class }
          while PySubInClassBody(st, lo) do
          begin
            st := PySubOuter(st, lo);
            while (st - 2 > lo) and (Tokens[st - 1].Kind = tkNewline) do
            begin
              j := st - 2;
              while (j > lo) and not PyNcLineStart(j, lo) do Dec(j);
              if Tokens[j].Kind <> tkAt then Break;
              st := j;
            end;
          end;
          PyTbInsert(st, b);
          i := i + b.N;
        end;
      end;
    end;
    Dec(i);
  end;
end;

{ Where an import may go: past the docstring and the __future__ imports }
function PySubImportSpot(lo: Integer): Integer;
var at: Integer;
begin
  at := lo;
  while Tokens[at].Kind = tkNewline do Inc(at);
  if (Tokens[at].Kind = tkString) and (Tokens[at + 1].Kind = tkNewline) then at := at + 2;
  while PyNcIs(at, 'from') and PyNcIs(at + 1, '__future__') do
  begin
    while not (Tokens[at].Kind in [tkNewline, tkEOF]) do Inc(at);
    while Tokens[at].Kind = tkNewline do Inc(at);
  end;
  Result := at;
end;

{ Insert at such a spot. In front of a file's first token the insertion moves the
  start of the file too, and the new line would belong to the file before it: its
  names were unknown in the module they were meant for. }
procedure PySubInsertTop(at, lo: Integer; const b: TPyTokBuf);
begin
  PyTbInsert(at, b);           { which moves the start of the file }
end;

{ An imported module that raises to a power: `import _pxxpow` at its head, whose
  unit hands pylib the RTL's exact pow before the module's body runs. The main
  program does this for itself, too late for its modules. }
procedure PySubPow(lo: Integer);
var i, at: Integer; b: TPyTokBuf;
begin
  if not PyLexAppending or NoDefaultRtl then Exit;
  for i := lo + 1 to TokCount - 3 do
    if (Tokens[i].Kind = tkStar) and (Tokens[i + 1].Kind = tkStar) and
       (Tokens[i - 1].Kind in [tkIdent, tkInteger, tkFloat, tkRParen, tkRBrack]) then
    begin
      at := PySubImportSpot(lo);
      PySubSnippet('import _pxxpow' + #10, Tokens[at].Line, b);
      PySubInsertTop(at, lo, b);
      Exit;
    end;
end;

{ `setattr(o, name, v)` with a computed name and `o.__dict__.update(..)` store
  any value in any field, so the fields of the classes they can reach are
  variants: their names go to PyOpenFieldNames. On `self` that is the class
  around it with its bases and subclasses, else every class of the module. A
  class of another module stays typed and a value it cannot hold is refused at
  run time: one call in a library must not box the fields of every program.
  A lambda in a class body, `property(get, lambda s, v: setattr(s, "c", v))`,
  counts too: only the statement is seen as a store of c. }
procedure PySubOpenFields(lo: Integer);
var i, k, e, m, d, c: Integer; every, selfs, hit, more: Boolean; mine, local, nm: AnsiString;
begin
  every := False;
  mine := ':';
  local := ':';
  for i := lo to TokCount - 4 do
    if (Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) and PyNcLineStart(i, lo) then
      local := local + PyLexTokText(i + 1) + ':'
    else if Tokens[i].Kind = tkIdent then
    begin
      hit := False;
      selfs := False;
      if PyNcIs(i, 'setattr') and (Tokens[i + 1].Kind = tkLParen) and
         ((i = lo) or not (Tokens[i - 1].Kind in [tkDot, tkFunction])) then
      begin
        { onto the comma behind the receiver }
        k := i + 2;
        d := 0;
        while (k < TokCount - 2) and not (Tokens[k].Kind in [tkNewline, tkEOF]) do
        begin
          if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
          else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
          else if (d = 0) and (Tokens[k].Kind = tkComma) then Break;
          Inc(k);
        end;
        if Tokens[k].Kind = tkComma then
          hit := (Tokens[k + 1].Kind <> tkString) or (Tokens[k + 2].Kind <> tkComma);
        selfs := PyNcIs(i + 2, 'self') and (k = i + 3);
        { the statements are stores by now, `o.c = v` }
        if not hit and (Tokens[k].Kind = tkComma) then
          for m := lo to i - 1 do
            if (Tokens[m].Kind = tkClass) and (Tokens[m + 1].Kind = tkIdent) and PyNcLineStart(m, lo) then
              if PyNcEnd(m) > i then
              begin
                hit := True;
                selfs := True;
              end;
      end
      else if PyNcIs(i, '__dict__') and (i > lo + 1) and (Tokens[i - 1].Kind = tkDot) and
              (((Tokens[i + 1].Kind = tkDot) and PyNcIs(i + 2, 'update')) or
               ((Tokens[i + 1].Kind = tkLBrack) and (Tokens[i + 2].Kind <> tkString))) then
      begin
        hit := True;
        selfs := PyNcIs(i - 2, 'self');
      end;
      if hit then
      begin
        { the innermost class around it }
        c := -1;
        if selfs then
          for m := lo to i - 1 do
            if (Tokens[m].Kind = tkClass) and (Tokens[m + 1].Kind = tkIdent) and PyNcLineStart(m, lo) and
               (PyNcEnd(m) > i) then c := m;
        if c < 0 then every := True
        else mine := mine + PyLexTokText(c + 1) + ':';
      end;
    end;
  if every then mine := local;
  if mine = ':' then Exit;
  if PyOpenFieldNames = '' then PyOpenFieldNames := ':';
  repeat
    more := False;
    for i := lo to TokCount - 4 do
      if (Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) and PyNcLineStart(i, lo) then
      begin
        nm := PyLexTokText(i + 1);
        e := PySubBody(i);
        hit := Pos(':' + nm + ':', mine) > 0;
        k := i + 3;
        if Tokens[i + 2].Kind <> tkLParen then k := e;
        while k < e do
        begin
          if Tokens[k].Kind = tkIdent then
            if hit then
            begin
              if Pos(':' + PyLexTokText(k) + ':', local) > 0 then
              begin
                if Pos(':' + PyLexTokText(k) + ':', mine) <= 0 then
                begin
                  mine := mine + PyLexTokText(k) + ':';
                  more := True;
                end;
              end
              else if Pos(':' + PyLexTokText(k) + ':', PyOpenFieldNames) <= 0 then
                PyOpenFieldNames := PyOpenFieldNames + PyLexTokText(k) + ':';
            end
            else if Pos(':' + PyLexTokText(k) + ':', mine) > 0 then
            begin
              mine := mine + nm + ':';
              hit := True;
              more := True;
            end;
          Inc(k);
        end;
      end;
  until not more;
  PyOpenFieldNames := PyOpenFieldNames + mine;
end;

{ Classes with a `__setattr__` of their own or a base's: their names go to
  PySetattrNames, which makes `o.x = v` and setattr call it. In one,
  `super().__setattr__(k, v)` over no other such class is the raw
  `object.__setattr__(self, k, v)`. A class that never stores raw keeps no
  attributes: `self.x = v` becomes a setattr there, so that x is no field and a
  read of it asks `__getattr__`. }
procedure PySubSetattr(lo: Integer);
var i, k, e, d, m, me, p, line: Integer; own, inh, raw: Boolean; base, slf: AnsiString; b: TPyTokBuf;
begin
  { `object.__setattr__(self, "sep", sep or self.sep)`: the value in brackets }
  for i := TokCount - 8 downto lo + 1 do
    if PyNcIs(i, '__setattr__') and (Tokens[i - 1].Kind = tkDot) and (Tokens[i + 1].Kind = tkLParen) then
    begin
      e := PySubClose(i + 1);
      if e < 0 then Continue;
      p := -1;
      m := 0;
      d := 0;
      raw := False;
      for k := i + 2 to e - 1 do
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
        else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
        else if d = 0 then
        begin
          if Tokens[k].Kind = tkComma then begin Inc(m); if m = 2 then p := k; end
          else if (p > 0) and ((Tokens[k].Kind in [tkOr, tkAnd, tkNot, tkIf, tkEq, tkNeq, tkLt, tkGt, tkLe, tkGe, tkIn]) or
                               PyNcIs(k, 'is')) then raw := True;
        end;
      if (m <> 2) or not raw then Continue;
      PyTbInit(b);
      PyTbAdd(b, tkRParen, '', Tokens[e].Line);
      PyTbInsert(e, b);
      PyTbInit(b);
      PyTbAdd(b, tkLParen, '', Tokens[e].Line);
      PyTbInsert(p + 1, b);
    end;
  i := lo;
  while i < TokCount - 5 do
  begin
    if (Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) and PyNcLineStart(i, lo) then
    begin
      e := PyNcEnd(i);
      k := PySubBody(i);
      if (e > 0) and (k > 0) then
      begin
        own := False;
        inh := False;
        raw := False;
        m := i + 2;
        while m < k do
        begin
          if (Tokens[m].Kind = tkIdent) and (Pos(':' + PyLexTokText(m) + ':', PySetattrNames) > 0) then inh := True;
          Inc(m);
        end;
        d := 1;
        while k < e do
        begin
          if Tokens[k].Kind = tkIndent then Inc(d)
          else if Tokens[k].Kind = tkDedent then Dec(d)
          else if (d = 1) and (Tokens[k].Kind = tkFunction) and PyNcIs(k + 1, '__setattr__') then own := True
          else if PyNcIs(k, '__dict__') then raw := True
          else if PyNcIs(k, '__setattr__') and (Tokens[k - 1].Kind = tkDot) and (Tokens[k + 1].Kind = tkLParen) then
          begin
            raw := True;
            { dict.__setattr__(self, .. }
            if PyNcIs(k - 2, 'dict') or PyNcIs(k - 2, 'list') then PyNcSetName(k - 2, 'object');
          end;
          Inc(k);
        end;
        if own or inh then
        begin
          if PySetattrNames = '' then PySetattrNames := ':';
          PySetattrNames := PySetattrNames + PyLexTokText(i + 1) + ':';
          m := -1;
          me := -1;
          slf := '';
          k := PySubBody(i);
          while k < e do
          begin
            line := Tokens[k].Line;
            if (Tokens[k].Kind = tkFunction) and (k >= me) and (Tokens[k + 3].Kind = tkIdent) then
            begin
              m := k;
              me := PyNcEnd(k);
              slf := PyLexTokText(k + 3);
            end
            else if (m >= 0) and not inh and PyNcIs(k, 'super') and (Tokens[k + 1].Kind = tkLParen) and
                    (Tokens[k + 2].Kind = tkRParen) and (Tokens[k + 3].Kind = tkDot) and
                    PyNcIs(k + 4, '__setattr__') and (Tokens[k + 5].Kind = tkLParen) then
            begin
              PyTbInit(b);
              PyTbAdd(b, tkIdent, 'object', line);
              PyTbAdd(b, tkDot, '', line);
              PyTbAdd(b, tkIdent, '__setattr__', line);
              PyTbAdd(b, tkLParen, '', line);
              PyTbAdd(b, tkIdent, slf, line);
              PyTbAdd(b, tkComma, '', line);
              RemoveTokens(k, 6);
              PyTbInsert(k, b);
            end
            else if (m >= 0) and PyNcIs(k, slf) and
                    (PyNcLineStart(k, lo) or (Tokens[k - 1].Kind = tkSemicolon)) and (Tokens[k + 1].Kind = tkDot) and
                    PyNcIs(k + 2, '__dict__') and (Tokens[k + 3].Kind = tkLBrack) and
                    (Tokens[PySubClose(k + 3) + 1].Kind = tkAssign) then
            begin
              { `self.__dict__[k] = v` }
              p := PySubClose(k + 3);
              PyTbInit(b);
              PyTbAdd(b, tkComma, '', line);
              RemoveTokens(p, 2);
              PyTbInsert(p, b);
              while not (Tokens[p].Kind in [tkNewline, tkSemicolon, tkEOF]) do Inc(p);
              PyTbInit(b);
              PyTbAdd(b, tkRParen, '', line);
              PyTbInsert(p, b);
              PySubSnippet('object.__setattr__(' + slf + ', 0)', line, b);
                while b.T[b.N - 1].Kind <> tkInteger do Dec(b.N);
                Dec(b.N);
              RemoveTokens(k, 4);
              PyTbInsert(k, b);
              e := e + 2;
              me := me + 2;
            end
            else if (m >= 0) and own and not raw and not inh and PyNcIs(k, slf) and
                    (PyNcLineStart(k, lo) or (Tokens[k - 1].Kind = tkSemicolon)) and
                    (Tokens[k + 1].Kind = tkDot) and (Tokens[k + 2].Kind = tkIdent) and
                    (Tokens[k + 3].Kind = tkAssign) then
            begin
              p := k + 4;
              while not (Tokens[p].Kind in [tkNewline, tkSemicolon, tkEOF, tkAssign]) do Inc(p);
              if Tokens[p].Kind <> tkAssign then
              begin
                PyTbInit(b);
                PyTbAdd(b, tkRParen, '', line);
                PyTbInsert(p, b);
                base := PyLexTokText(k + 2);
                PySubSnippet('setattr(' + slf + ', "' + base + '", 0)', line, b);
                while b.T[b.N - 1].Kind <> tkInteger do Dec(b.N);
                Dec(b.N);
                RemoveTokens(k, 4);
                PyTbInsert(k, b);
                e := e + 3;
                me := me + 3;
              end;
            end;
            Inc(k);
          end;
        end;
      end;
    end;
    Inc(i);
  end;
end;

{ `os.system(cmd)`: subprocess has the runtime for it, `_os_system`. }
procedure PySubOsSystem(lo: Integer);
var i, at: Integer; b: TPyTokBuf; hit: Boolean;
begin
  hit := False;
  for i := lo + 1 to TokCount - 5 do
    if PyNcIs(i, 'os') and (Tokens[i - 1].Kind <> tkDot) and (Tokens[i + 1].Kind = tkDot) and
       PyNcIs(i + 2, 'system') and (Tokens[i + 3].Kind = tkLParen) then
    begin
      PyNcSetName(i, '_pxxsubp');
      PyNcSetName(i + 2, '_os_system');
      hit := True;
    end;
  if not hit then Exit;
  at := PySubImportSpot(lo);
  PySubSnippet('import subprocess as _pxxsubp' + #10, Tokens[at].Line, b);
  PySubInsertTop(at, lo, b);
end;

{ `exec(src, g)`, `eval(src)` and `compile(src, name, mode)` are the library's
  interpreter, _pxxexec. An exec without a namespace is left to the parser, which
  refuses it: the names of a compiled scope are not in any table. }
procedure PySubExec(lo: Integer);
const nm: array[0..2] of AnsiString = ('exec', 'eval', 'compile');
var i, k, c, d, w, at: Integer; b: TPyTokBuf; hit, comma: Boolean;
begin
  if NoDefaultRtl then Exit;
  hit := False;
  for w := 0 to 2 do
    for i := TokCount - 4 downto lo + 1 do
      if PyNcIs(i, nm[w]) and (Tokens[i + 1].Kind = tkLParen) and
         not (Tokens[i - 1].Kind in [tkDot, tkFunction]) then
      begin
        if PyNcBinds(lo, TokCount - 1, -1, -1, nm[w]) then Break;
        c := PySubClose(i + 1);
        comma := False;
        d := 0;
        for k := i + 1 to c - 1 do
          if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
          else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
          else if (d = 1) and (Tokens[k].Kind = tkComma) then comma := True;
        if (w = 0) and not comma then Continue;
        PyNcSetName(i, 'run_' + nm[w]);
        PyTbInit(b);
        PyTbAdd(b, tkIdent, '_pxxexec', Tokens[i].Line);
        PyTbAdd(b, tkDot, '', Tokens[i].Line);
        PyTbInsert(i, b);
        hit := True;
      end;
  if not hit then Exit;
  at := PySubImportSpot(lo);
  PySubSnippet('import _pxxexec' + #10, Tokens[at].Line, b);
  PySubInsertTop(at, lo, b);
end;

{ `str.maketrans(d)` of a dict, one argument, is pylib's pymaketrans_d;
  `bytes.maketrans(a, b)` its pybytes_maketrans. }
procedure PySubMaketrans(lo: Integer);
var i: Integer; b: TPyTokBuf;
begin
  for i := TokCount - 5 downto lo + 1 do
    if (PyNcIs(i, 'bytes') or PyNcIs(i, 'bytearray')) and (Tokens[i + 1].Kind = tkDot) and PyNcIs(i + 2, 'maketrans') and
       (Tokens[i + 3].Kind = tkLParen) and (Tokens[i - 1].Kind <> tkDot) then
    begin
      PyNcSetName(i, 'pybytes_maketrans');
      RemoveTokens(i + 1, 2);
    end
    { bytearray.fromhex(s) is bytearray(bytes.fromhex(s)) }
    else if PyNcIs(i, 'bytearray') and (Tokens[i + 1].Kind = tkDot) and PyNcIs(i + 2, 'fromhex') and
       (Tokens[i + 3].Kind = tkLParen) and (Tokens[i - 1].Kind <> tkDot) then
    begin
      PyTbInit(b);
      PyTbAdd(b, tkRParen, '', Tokens[i].Line);
      PyTbInsert(PySubClose(i + 3), b);
      PyTbInit(b);
      PyTbAdd(b, tkLParen, '', Tokens[i].Line);
      PyTbAdd(b, tkIdent, 'bytes', Tokens[i].Line);
      PyTbInsert(i + 1, b);
    end
    else if PyNcIs(i, 'str') and (Tokens[i + 1].Kind = tkDot) and PyNcIs(i + 2, 'maketrans') and
       (Tokens[i + 3].Kind = tkLParen) and (Tokens[i - 1].Kind <> tkDot) then
      if PySubTop(i + 4, PySubClose(i + 3), tkComma, '') < 0 then
      begin
        PyNcSetName(i, 'pymaketrans_d');
        RemoveTokens(i + 1, 2);
      end;
end;

{ In a module that stores to some `X.__name__`, that of a class C is
  pycls_rename(C, v) to store and pycls_name(C) to read; elsewhere it is a
  literal. }
procedure PySubClassNames(lo: Integer);
var i, e: Integer; b: TPyTokBuf; hit, st: Boolean;
begin
  hit := False;
  for i := lo + 1 to TokCount - 4 do
    if PyNcIs(i, '__name__') and (Tokens[i - 1].Kind = tkDot) and (Tokens[i + 1].Kind = tkAssign) then hit := True;
  if not hit then Exit;
  for i := TokCount - 5 downto lo + 1 do
    if PyNcIs(i + 2, '__name__') and (Tokens[i + 1].Kind = tkDot) and (Tokens[i].Kind = tkIdent) and
       (Tokens[i - 1].Kind <> tkDot) and PySubIsClass(lo, i) then
    begin
      e := i + 3;
      st := (Tokens[e].Kind = tkAssign) and PyNcLineStart(i, lo);
      if st then
        while not (Tokens[e].Kind in [tkNewline, tkSemicolon, tkEOF]) do Inc(e);
      PyTbInit(b);
      PyTbAdd(b, tkRParen, '', Tokens[i].Line);
      PyTbInsert(e, b);
      if st then Tokens[i + 3].Kind := tkComma;
      RemoveTokens(i + 1, 2);
      PyTbInit(b);
      if st then PyTbAdd(b, tkIdent, 'pycls_rename', Tokens[i].Line)
      else PyTbAdd(b, tkIdent, 'pycls_name', Tokens[i].Line);
      PyTbAdd(b, tkLParen, '', Tokens[i].Line);
      PyTbInsert(i, b);
    end;
end;

{ `vars(o)` is `(o).__dict__`. }
procedure PySubVars(lo: Integer);
var i, c: Integer; b: TPyTokBuf;
begin
  for i := TokCount - 4 downto lo + 1 do
    if PyNcIs(i, 'vars') and (Tokens[i + 1].Kind = tkLParen) and (Tokens[i + 2].Kind <> tkRParen) and
       not (Tokens[i - 1].Kind in [tkDot, tkFunction]) then
    begin
      if PyNcBinds(lo, TokCount - 1, -1, -1, 'vars') then Exit;
      c := PySubClose(i + 1);
      PyTbInit(b);
      PyTbAdd(b, tkDot, '', Tokens[i].Line);
      PyTbAdd(b, tkIdent, '__dict__', Tokens[i].Line);
      PyTbInsert(c + 1, b);
      RemoveTokens(i, 1);
    end;
end;

{ `type(E).name` and `a.b.__class__.name`, read, called or stored to, are
  `pytype_of_v(E).name`: an attribute of the class the value has at run time.
  The parser reads type(E) as a whole operand, and `self.__class__.n = v` stored
  to the object. `.__name__` keeps its own route. }
procedure PySubTypeAttr(lo: Integer);
var i, c, p: Integer; b: TPyTokBuf; own: Boolean;
begin
  own := PyNcBinds(lo, TokCount - 1, -1, -1, 'type');
  for i := TokCount - 3 downto lo + 1 do
  begin
    if Tokens[i].Kind <> tkIdent then Continue;
    if (not own) and PyNcIs(i, 'type') and (Tokens[i + 1].Kind = tkLParen) and (Tokens[i + 2].Kind <> tkRParen) and
       not (Tokens[i - 1].Kind in [tkDot, tkFunction]) then
    begin
      c := PySubClose(i + 1);
      if (c + 2 < TokCount) and (Tokens[c + 1].Kind = tkDot) and (Tokens[c + 2].Kind <> tkDot) and
         not PyNcIs(c + 2, '__name__') then
        PyNcSetName(i, 'pytype_of_v')
      { `type(self)(..).x` }
      else if (c + 2 < TokCount) and (Tokens[c + 1].Kind = tkLParen) and
              (Tokens[PySubClose(c + 1) + 1].Kind in [tkDot, tkLBrack]) then
        PyNcSetName(i, 'pytype_of_v');
    end
    else if PyNcIs(i, '__class__') and (Tokens[i - 1].Kind = tkDot) and (Tokens[i + 1].Kind = tkDot) and
            not PyNcIs(i + 2, '__name__') and (Tokens[i - 2].Kind = tkIdent) then
    begin
      p := i - 2;
      while (Tokens[p - 1].Kind = tkDot) and (Tokens[p - 2].Kind = tkIdent) do p := p - 2;
      if Tokens[p - 1].Kind = tkDot then Continue;
      PyTbInit(b);
      PyTbAdd(b, tkRParen, '', Tokens[i].Line);
      RemoveTokens(i - 1, 2);
      PyTbInsert(i - 1, b);
      PyTbInit(b);
      PyTbAdd(b, tkIdent, 'pytype_of_v', Tokens[p].Line);
      PyTbAdd(b, tkLParen, '', Tokens[p].Line);
      PyTbInsert(p, b);
    end;
  end;
end;

{ `delattr(o, "n")` is `del o.n`; with a computed name it is pylib's. }
procedure PySubDelattr(lo: Integer);
var i, j, c, e: Integer; b: TPyTokBuf; nm: AnsiString; known: Boolean;
begin
  for i := TokCount - 6 downto lo + 1 do
    if PyNcIs(i, 'delattr') and (Tokens[i + 1].Kind = tkLParen) and
       not (Tokens[i - 1].Kind in [tkDot, tkFunction]) then
    begin
      if PyNcBinds(lo, TokCount - 1, -1, -1, 'delattr') then Exit;
      c := PySubClose(i + 1);
      e := PySubExprEnd(i + 2);
      { an attribute no statement stores is not there to be deleted: pylib says so }
      known := False;
      if Tokens[e + 1].Kind = tkString then
        for j := lo to TokCount - 3 do
          if (Tokens[j].Kind = tkDot) and (Tokens[j + 2].Kind in [tkAssign, tkColon]) and
             PyNcIs(j + 1, PyLexTokText(e + 1)) then known := True;
      if known and PyNcLineStart(i, lo) and (Tokens[e].Kind = tkComma) and (Tokens[e + 1].Kind = tkString) and
         (e + 2 = c) and (Tokens[c + 1].Kind = tkNewline) then
      begin
        nm := PyLexTokText(e + 1);
        PyTbInit(b);
        PyTbAdd(b, tkDot, '', Tokens[i].Line);
        PyTbAdd(b, tkIdent, nm, Tokens[i].Line);
        RemoveTokens(e, 3);
        PyTbInsert(e, b);
        RemoveTokens(i + 1, 1);
        PyNcSetName(i, 'del');
      end
      else PyNcSetName(i, 'pydynattr_del_v');
    end;
end;

function PySubTop(i, stop: Integer; k: TTokenKind; const w: AnsiString): Integer;
{ The first token from i on, outside brackets and before stop, that is a k (or
  the word w); -1 when there is none. }
var d: Integer;
begin
  Result := -1;
  d := 0;
  while i < stop do
  begin
    if Tokens[i].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
    else if Tokens[i].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
    else if (d = 0) and (((w = '') and (Tokens[i].Kind = k)) or ((w <> '') and PyNcIs(i, w))) then
    begin
      Result := i;
      Exit;
    end;
    Inc(i);
  end;
end;

procedure PySubWithAt(i: Integer);
{ The `with` statement at i, as Python defines it:

      cm = E;  T = cm.__enter__();  ok = True
      try:
          try: BODY
          except BaseException as e:
              ok = False
              if not cm.__exit__(type(e), e, None): raise
      finally:
          if ok: cm.__exit__(None, None, None)

  for every kind of manager alike, one of an unknown type too. `with open(..)`
  stays with the parser, which closes the file. }
var colon, eol, bs, be, c, a, j, ln, nl: Integer; oneLine: Boolean;
    n, t: AnsiString; v, b: TPyTokBuf;
begin
  eol := i;
  while not (Tokens[eol].Kind in [tkNewline, tkEOF]) do Inc(eol);
  { a lambda or a slice has its colon inside brackets, or this gives up }
  if PySubTop(i, eol, tkIdent, 'lambda') >= 0 then Exit;
  colon := PySubTop(i, eol, tkColon, '');
  if colon < 0 then Exit;
  { `with (a() as x, b() as y):` }
  if (Tokens[i + 1].Kind = tkLParen) and (PySubClose(i + 1) = colon - 1) and
     ((PySubTop(i + 2, colon - 1, tkComma, '') >= 0) or (PySubTop(i + 2, colon - 1, tkIdent, 'as') >= 0)) then
  begin
    RemoveTokens(colon - 1, 1);
    RemoveTokens(i + 1, 1);
    colon := colon - 2;
    if Tokens[colon - 1].Kind = tkComma then begin RemoveTokens(colon - 1, 1); Dec(colon); end;
    eol := colon;
    while not (Tokens[eol].Kind in [tkNewline, tkEOF]) do Inc(eol);
  end;
  ln := Tokens[i].Line;
  oneLine := Tokens[colon + 1].Kind <> tkNewline;
  if oneLine then
  begin
    bs := colon + 1; be := eol;
  end
  else
  begin
    if Tokens[colon + 2].Kind <> tkIndent then Exit;
    bs := colon + 3;
    nl := 1;
    be := bs;
    while (be < TokCount) and (nl > 0) do
    begin
      if Tokens[be].Kind = tkIndent then Inc(nl)
      else if Tokens[be].Kind = tkDedent then Dec(nl);
      Inc(be);
    end;
    Dec(be);          { the DEDENT }
  end;
  c := PySubTop(i + 1, colon, tkComma, '');
  if c >= 0 then
  begin
    { more managers: the rest is a `with` inside this one }
    PyTbInit(b);
    PyTbAdd(b, tkColon, '', ln);
    PyTbAdd(b, tkNewline, '', ln);
    PyTbAdd(b, tkIndent, '', ln);
    PyTbTok(b, Tokens[i]);
    if oneLine then
    begin
      Inc(be);            { past the NEWLINE }
      PyTbInit(v); PyTbAdd(v, tkDedent, '', ln);
      PyTbInsert(be, v);
    end
    else
    begin
      PyTbInit(v); PyTbAdd(v, tkDedent, '', ln);
      PyTbInsert(be, v);
    end;
    RemoveTokens(c, 1);
    PyTbInsert(c, b);
    PySubWithAt(c + 3);
    PySubWithAt(i);
    Exit;
  end;
  if PyNcIs(i + 1, 'open') and (Tokens[i + 2].Kind = tkLParen) then
  begin
    j := PySubClose(i + 2) + 1;
    if (j = colon) or (PyNcIs(j, 'as') and (Tokens[j + 1].Kind = tkIdent) and (j + 2 = colon)) then Exit;
  end;
  a := PySubTop(i + 1, colon, tkIdent, 'as');
  Inc(PySubWithSeq);
  Str(PySubWithSeq, n);
  PySubLo[0] := i + 1; PySubHi[0] := colon;
  t := '';
  if a >= 0 then
  begin
    PySubHi[0] := a;
    PySubLo[2] := a + 1; PySubHi[2] := colon;
    t := '__a1__ = ';
  end;
  if (Tokens[be - 1].Kind = tkNewline) then PySubHi[4] := be - 1 else PySubHi[4] := be;
  PySubLo[4] := bs;
  t := '__pxxcm' + n + ' = __a0__' + #10 + t + '__pxxcm' + n + '.__enter__()' + #10 +
       '__pxxwk' + n + ' = True' + #10 +
       'try:' + #10 + ' try:' + #10 + '  __a2__' + #10 +
       ' except BaseException as __pxxwe' + n + ':' + #10 +
       '  __pxxwk' + n + ' = False' + #10 +
       '  if not __pxxcm' + n + '.__exit__(type(__pxxwe' + n + '), __pxxwe' + n + ', None):' + #10 +
       '   raise' + #10 +
       'finally:' + #10 +
       ' if __pxxwk' + n + ':' + #10 +
       '  __pxxcm' + n + '.__exit__(None, None, None)' + #10;
  PySubSnippet(t, ln, v);
  { a body that ends in a block has its own end of line }
  PyTbInit(b);
  for j := 0 to v.N - 1 do
    if not ((v.T[j].Kind = tkNewline) and (b.N > 0) and (b.T[b.N - 1].Kind in [tkNewline, tkDedent])) and
       (v.T[j].Kind <> tkEOF) then PyTbTok(b, v.T[j]);
  if oneLine then j := be + 1 else j := be + 1;     { the NEWLINE, or the DEDENT }
  RemoveTokens(i, j - i);
  PyTbInsert(i, b);
end;

procedure PySubWith(lo: Integer);
var i: Integer;
begin
  i := TokCount - 2;
  while i >= lo do
  begin
    if PyNcIs(i, 'with') and PyNcLineStart(i, lo) then PySubWithAt(i);
    Dec(i);
  end;
end;

function PySubIsFor(i: Integer): Boolean;
begin
  Result := (Tokens[i].Kind = tkFor) or PyNcIs(i, 'for');
end;

{ `import a; b()`: the import parsers read to the end of the line. }
procedure PySubImportLines(lo: Integer);
var i, j, k: Integer; b: TPyTokBuf;
begin
  for i := lo to TokCount - 2 do
    if ((Tokens[i].Kind = tkUses) or PyNcIs(i, 'from')) and PyNcLineStart(i, lo) then
    begin
      j := i + 1;
      while not (Tokens[j].Kind in [tkNewline, tkSemicolon, tkEOF, tkDedent]) do Inc(j);
      if Tokens[j].Kind = tkSemicolon then Tokens[j].Kind := tkNewline;
    end;
  { `del a[i], b.c` is one `del` for each }
  i := lo;
  while i < TokCount - 1 do
  begin
    if PyNcIs(i, 'del') and (PyNcLineStart(i, lo) or (Tokens[i - 1].Kind in [tkSemicolon, tkColon])) then
    begin
      j := i + 1; k := 0;
      while not (Tokens[j].Kind in [tkNewline, tkSemicolon, tkEOF, tkDedent]) do
      begin
        if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(k)
        else if Tokens[j].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(k)
        else if (k = 0) and (Tokens[j].Kind = tkComma) and
                not (Tokens[j + 1].Kind in [tkNewline, tkSemicolon]) then
        begin
          Tokens[j].Kind := tkSemicolon;
          PyTbInit(b);
          PyTbTok(b, Tokens[i]);
          PyTbInsert(j + 1, b);
          Break;
        end;
        Inc(j);
      end;
    end;
    Inc(i);
  end;
end;

{ Defined further down. }
function PySubKwStarAt(p: Integer): Boolean; forward;
function PySubClassAt(const nm: AnsiString; lo: Integer): Integer; forward;
function PySubOwnDef(c: Integer; const nm: AnsiString; lo: Integer): Integer; forward;
function PySubIsExc(c, lo, depth: Integer): Boolean; forward;

const PY_EXC_BASES = ':BaseException:Exception:ArithmeticError:AssertionError:AttributeError:BufferError:' +
  'EOFError:FloatingPointError:ImportError:IndexError:KeyError:KeyboardInterrupt:LookupError:MemoryError:' +
  'ModuleNotFoundError:NameError:NotImplementedError:OSError:IOError:OverflowError:RecursionError:' +
  'ReferenceError:RuntimeError:StopIteration:SyntaxError:SystemError:SystemExit:TimeoutError:TypeError:' +
  'ValueError:ZeroDivisionError:ConnectionError:FileExistsError:FileNotFoundError:PermissionError:' +
  'Warning:UserWarning:DeprecationWarning:RuntimeWarning:FutureWarning:';

const
  PYSUB_MATH1 = ',acos,acosh,asin,asinh,atan,atanh,cbrt,ceil,cos,cosh,degrees,erf,erfc,exp,exp2,expm1,fabs,'
              + 'factorial,floor,frexp,fsum,gamma,isfinite,isinf,isnan,isqrt,lgamma,log,log10,log1p,log2,'
              + 'modf,prod,radians,sin,sinh,sqrt,tan,tanh,trunc,ulp,';
  PYSUB_MATH2 = ',atan2,comb,copysign,dist,isclose,sumprod,fmod,gcd,hypot,lcm,ldexp,nextafter,perm,pow,remainder,';

{ A function of math as a value, `f = math.atan2` or `map(sin, xs)`, is a lambda
  that calls it: the calls are checked at the call site, there is no routine to
  point at. gcd, hypot and lcm take two arguments this way, log and perm the
  ones written here. }
procedure PySubMathValues(lo: Integer);
var i, j, at, line: Integer; nm, md: AnsiString; b, t: TPyTokBuf; two, dotted, ok: Boolean;
begin
  md := ':';             { the names math has here }
  for i := lo + 1 to TokCount - 2 do
    if (Tokens[i - 1].Kind = tkUses) and PyNcIs(i, 'math') and PyNcLineStart(i - 1, lo) then
      if PyNcIs(i + 1, 'as') then md := md + PyLexTokText(i + 2) + ':' else md := md + 'math:';
  for i := TokCount - 2 downto lo + 1 do
  begin
    if (Tokens[i].Kind <> tkIdent) or (Tokens[i + 1].Kind in [tkAssign, tkDot]) then Continue;
    { `math.pow(*xs)` calls the value }
    nm := PyLexTokText(i);
    if Tokens[i + 1].Kind = tkLParen then
      if nm = 'isclose' then begin if not PySubKwStarAt(i + 1) then Continue; end
      else if (i + 3 >= TokCount) or (Tokens[i + 2].Kind <> tkStar) or (Tokens[i + 3].Kind = tkLBrack) then Continue;
    two := Pos(',' + nm + ',', PYSUB_MATH2) > 0;
    if (not two) and (Pos(',' + nm + ',', PYSUB_MATH1) = 0) then Continue;
    dotted := (Length(md) > 1) and (i > lo + 2) and (Tokens[i - 1].Kind = tkDot) and (Tokens[i - 2].Kind = tkIdent);
    if dotted then dotted := Pos(':' + PyLexTokText(i - 2) + ':', md) > 0;
    if dotted and (i > 2) then dotted := Tokens[i - 3].Kind <> tkDot;
    at := i;
    if dotted then at := i - 2
    else
    begin
      if Tokens[i - 1].Kind in [tkDot, tkFunction, tkClass, tkUses] then Continue;
      { imported by name, and bound no other way }
      ok := False;
      for j := lo to i - 1 do
        if PyNcIs(j, 'from') and PyNcIs(j + 1, 'math') and PyNcLineStart(j, lo) then
        begin
          line := j + 3;
          while Tokens[line].Kind in [tkIdent, tkComma, tkLParen] do
          begin
            if line = i then begin ok := False; Break; end;
            if PyNcIs(line, nm) and not PyNcIs(line + 1, 'as') then ok := True;
            Inc(line);
          end;
          if line = i then Break;
        end;
      if not ok then Continue;
      for j := lo + 1 to TokCount - 2 do
        if PyNcIs(j, nm) and ((Tokens[j + 1].Kind in [tkAssign, tkColon]) or (Tokens[j - 1].Kind = tkFunction) or
                              PySubIsFor(j - 1) or PyNcIs(j - 1, 'as') or PyNcIs(j - 1, 'lambda')) then ok := False;
      j := PySubOuter(i, lo);
      while ok and (j > lo) do
      begin
        if (Tokens[j].Kind = tkFunction) and PySubDefOwn(j, PyNcEnd(j), nm) then ok := False;
        j := PySubOuter(j, lo);
      end;
      j := i;
      while (j > lo) and not PyNcLineStart(j, lo) do Dec(j);
      if (not ok) or (Tokens[j].Kind in [tkFunction, tkUses]) or PyNcIs(j, 'from') then Continue;
    end;
    line := Tokens[i].Line;
    if nm = 'isclose' then
      PySubSnippet('(lambda _pxa, _pxb, rel_tol=1e-09, abs_tol=0.0: X(_pxa, _pxb, rel_tol, abs_tol))' + #10, line, t)
    else if two then PySubSnippet('(lambda _pxa, _pxb: X(_pxa, _pxb))' + #10, line, t)
    else PySubSnippet('(lambda _pxa: X(_pxa))' + #10, line, t);
    PyTbInit(b);
    for j := 0 to t.N - 1 do
      if (t.T[j].Kind = tkIdent) and (t.T[j].SLen = 1) then
      begin
        if dotted then
        begin
          PyTbTok(b, Tokens[i - 2]);
          PyTbTok(b, Tokens[i - 1]);
        end;
        PyTbTok(b, Tokens[i]);
      end
      else if t.T[j].Kind <> tkNewline then PyTbTok(b, t.T[j]);
    RemoveTokens(at, i - at + 1);
    PyTbInsert(at, b);
  end;
end;

procedure PySubExcChain(lo: Integer);
var i, at: Integer; b: TPyTokBuf;
begin
  for i := lo + 1 to TokCount - 1 do
    if (Tokens[i].Kind = tkIdent) and (PyNcIs(i, '__cause__') or PyNcIs(i, '__context__') or PyNcIs(i, '__suppress_context__')) then
    begin
      PyExcChain := True;
      at := PySubImportSpot(lo);
      PySubSnippet('pyexc_ctx_on()' + #10, Tokens[at].Line, b);
      while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
      PySubInsertTop(at, lo, b);
      Exit;
    end;
end;

function PySubIsIn(i: Integer): Boolean;
begin
  Result := (Tokens[i].Kind = tkIn) or PyNcIs(i, 'in');
end;

{ The end of the clause at i, up to e: the next `for` or `if` outside brackets. }
function PySubClauseEnd(i, e: Integer): Integer;
var br: Integer;
begin
  br := 0;
  while i < e do
  begin
    if Tokens[i].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
    else if Tokens[i].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
    else if (br = 0) and (PySubIsFor(i) or (Tokens[i].Kind = tkIf)) then Break;
    Inc(i);
  end;
  Result := i;
end;

{ A number token of the text s. }
procedure PySubNumTok(var b: TPyTokBuf; const s: AnsiString; line: Integer);
var t: TPyTokBuf;
begin
  PySubSnippet(s + #10, line, t);
  PyTbTok(b, t.T[0]);
end;

{ Is token i the string s? }
function PyNcIs2(i: Integer; const s: AnsiString): Boolean;
begin
  Result := (Tokens[i].Kind = tkString) and (PyLexTokText(i) = s);
end;

{ `A, B = 1, 2` at j: `A = 1` and `B = 2`, when both sides are as long. }
procedure PySubEnumRow(j: Integer);
var n, i, v, e, k: Integer; b: TPyTokBuf;
begin
  n := 1;
  i := j + 1;
  while (Tokens[i].Kind = tkComma) and (Tokens[i + 1].Kind = tkIdent) do
  begin
    Inc(n);
    i := i + 2;
  end;
  if Tokens[i].Kind <> tkAssign then Exit;
  PyTbInit(b);
  v := i + 1;
  e := PySubExprEnd(v);
  if (Tokens[e].Kind = tkNewline) and (PyNcIs(v, 'range') or (Tokens[v].Kind in [tkString, tkLBrack])) then
  begin
    { `A, B = range(2)`: one value, taken apart }
    for k := 0 to n - 1 do
    begin
      PyTbTok(b, Tokens[j + 2 * k]);
      PyTbAdd(b, tkAssign, '', Tokens[j].Line);
      PyTbAdd(b, tkIdent, 'list', Tokens[j].Line);
      PyTbAdd(b, tkLParen, '', Tokens[j].Line);
      for i := v to e - 1 do PyTbTok(b, Tokens[i]);
      PyTbAdd(b, tkRParen, '', Tokens[j].Line);
      PyTbAdd(b, tkLBrack, '', Tokens[j].Line);
      PyTbAdd(b, tkInteger, '', Tokens[j].Line);
      b.T[b.N - 1].IVal := k;
      PyTbAdd(b, tkRBrack, '', Tokens[j].Line);
      PyTbAdd(b, tkNewline, '', Tokens[j].Line);
    end;
    RemoveTokens(j, e + 1 - j);
    PyTbInsert(j, b);
    Exit;
  end;
  for k := 0 to n - 1 do
  begin
    e := PySubExprEnd(v);
    if e <= v then Exit;
    PyTbTok(b, Tokens[j + 2 * k]);
    PyTbAdd(b, tkAssign, '', Tokens[j].Line);
    for i := v to e - 1 do PyTbTok(b, Tokens[i]);
    PyTbAdd(b, tkNewline, '', Tokens[j].Line);
    if (k < n - 1) and (Tokens[e].Kind <> tkComma) then Exit;
    if (k = n - 1) and (Tokens[e].Kind <> tkNewline) then Exit;
    v := e + 1;
  end;
  RemoveTokens(j, v - j);
  PyTbInsert(j, b);
end;

{ `C = Enum("C", "RED GREEN")` with the names written out -- a string, a list or
  tuple of strings or of (name, value) pairs, a dict -- is `class C(Enum):`, and
  `A, B = 1, 2` in an enumeration is one line for each. }
procedure PySubEnums(lo: Integer);
var i, j, k, p, c, line, cnt, start, vLo, e: Integer; b: TPyTokBuf; s, f: AnsiString; ok, seen, dict: Boolean;

  procedure Member(const nm: AnsiString; a, z: Integer);
  var q: Integer; num: AnsiString;
  begin
    PyTbAdd(b, tkIdent, nm, line);
    PyTbAdd(b, tkAssign, '', line);
    if a < 0 then
    begin
      Str(start + cnt, num);
      PySubNumTok(b, num, line);
    end
    else
      for q := a to z - 1 do PyTbTok(b, Tokens[q]);
    PyTbAdd(b, tkNewline, '', line);
    Inc(cnt);
  end;

begin
  seen := False;
  for i := lo + 1 to TokCount - 2 do
    if PyNcIs(i, 'enum') and ((Tokens[i - 1].Kind = tkUses) or PyNcIs(i - 1, 'from')) then seen := True;
  if not seen then Exit;
  for i := TokCount - 5 downto lo do
  begin
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkAssign) and PyNcLineStart(i, lo) then
    begin
      p := i + 2;
      if PyNcIs(p, 'enum') and (Tokens[p + 1].Kind = tkDot) then p := p + 2;
      if not (PyNcIs(p, 'Enum') or PyNcIs(p, 'IntEnum') or PyNcIs(p, 'StrEnum')) or
         (Tokens[p + 1].Kind <> tkLParen) or not PyNcIs2(p + 2, PyLexTokText(i)) or
         (Tokens[p + 3].Kind <> tkComma) then Continue;
      if PyNcIs(p, 'StrEnum') then Continue;       { its values are the names }
      c := PySubClose(p + 1);
      if Tokens[c + 1].Kind <> tkNewline then Continue;
      line := Tokens[i].Line;
      k := p + 4;
      if PyNcIs(k, 'names') and (Tokens[k + 1].Kind = tkAssign) then k := k + 2;
      start := 1;
      e := PySubExprEnd(k);
      ok := e = c;
      if (not ok) and (Tokens[e].Kind = tkComma) and PyNcIs(e + 1, 'start') and
         (Tokens[e + 3].Kind = tkInteger) and (e + 4 = c) then
      begin
        ok := True;
        start := Tokens[e + 3].IVal;
      end;
      if not ok then Continue;
      cnt := 0;
      PyTbInit(b);
      PyTbAdd(b, tkClass, 'class', line);
      PyTbTok(b, Tokens[i]);
      PyTbAdd(b, tkLParen, '', line);
      for j := i + 2 to p do PyTbTok(b, Tokens[j]);
      PyTbAdd(b, tkRParen, '', line);
      PyTbAdd(b, tkColon, '', line);
      PyTbAdd(b, tkNewline, '', line);
      PyTbAdd(b, tkIndent, '', line);
      if (Tokens[k].Kind = tkString) and (e = k + 1) then
      begin
        s := PyLexTokText(k) + ' ';
        f := '';
        for j := 1 to Length(s) do
          if s[j] in [' ', ',', #9, #10] then
          begin
            if f <> '' then Member(f, -1, -1);
            f := '';
          end
          else f := f + s[j];
      end
      else if (Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin]) and (PySubClose(k) = e - 1) then
      begin
        dict := Tokens[k].Kind = tkBegin;
        j := k + 1;
        while ok and (j < e - 1) do
        begin
          if dict then
          begin
            ok := (Tokens[j].Kind = tkString) and (Tokens[j + 1].Kind = tkColon);
            if not ok then Break;
            vLo := j + 2;
            Member(PyLexTokText(j), vLo, PySubExprEnd(vLo));
            j := PySubExprEnd(vLo);
          end
          else if Tokens[j].Kind = tkString then
          begin
            Member(PyLexTokText(j), -1, -1);
            Inc(j);
          end
          else
          begin
            ok := (Tokens[j].Kind in [tkLParen, tkLBrack]) and (Tokens[j + 1].Kind = tkString) and
                  (Tokens[j + 2].Kind = tkComma) and (PySubExprEnd(j + 3) = PySubClose(j));
            if not ok then Break;
            Member(PyLexTokText(j + 1), j + 3, PySubClose(j));
            j := PySubClose(j) + 1;
          end;
          if j < e - 1 then ok := Tokens[j].Kind = tkComma;
          Inc(j);
        end;
      end
      else ok := False;
      if (not ok) or (cnt = 0) then Continue;     { refused by name in pyenum.inc }
      PyTbAdd(b, tkDedent, '', line);
      RemoveTokens(i, c + 2 - i);
      PyTbInsert(i, b);
    end
    else if (Tokens[i].Kind = tkClass) and PyNcLineStart(i, lo) and (Tokens[i + 2].Kind = tkLParen) then
    begin
      ok := False;
      for j := i + 3 to PySubClose(i + 2) - 1 do
        if PyNcIs(j, 'Enum') or PyNcIs(j, 'IntEnum') or PyNcIs(j, 'StrEnum') or PyNcIs(j, 'Flag') or
           PyNcIs(j, 'IntFlag') then ok := True;
      k := PySubBody(i);
      if (not ok) or (k < 0) then Continue;
      j := PyNcEnd(i) - 1;
      while j >= k do
      begin
        if (Tokens[j].Kind = tkIdent) and (Tokens[j + 1].Kind = tkComma) and PyNcLineStart(j, lo) and
           (PySubOuter(j, lo) = i) then PySubEnumRow(j);
        Dec(j);
      end;
    end;
  end;
end;

{ Is the name at k that of a def of this file? }
function PySubHasDef(lo, k: Integer): Boolean;
var j: Integer; nm: AnsiString;
begin
  Result := False;
  nm := PyLexTokText(k);
  for j := lo to TokCount - 2 do
    if (Tokens[j].Kind = tkFunction) and PyNcIs(j + 1, nm) then
    begin
      Result := True;
      Exit;
    end;
end;

{ Is token i inside the lambda at j? }
function PySubLambdaHolds(j, i: Integer): Boolean;
var d: Integer;
begin
  Result := True;
  d := 0;
  j := PySubTop(j + 1, i, tkColon, '');
  if j < 0 then Exit;
  for j := j + 1 to i - 1 do
  begin
    if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
    else if Tokens[j].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d);
    if (d < 0) or (d = 0) and (Tokens[j].Kind = tkComma) then begin Result := False; Exit; end;
  end;
end;

{ A builtin or a function of itertools that takes from its argument only what it needs }
function PySubTakesLazily(const nm: AnsiString): Boolean;
begin
  Result := Pos(':' + nm + ':', ':zip:enumerate:map:filter:islice:takewhile:dropwhile:chain:starmap:pairwise:' +
                'accumulate:groupby:compress:filterfalse:batched:cycle:zip_longest:tee:') > 0;
end;

{ A generator expression that outlives its statement, or that a def of the
  program consumes, is a generator:

    g = (E for T in I if C)      def _pxxgen(_pxxit):
                                     for T in _pxxit:
                                         if C:
                                             yield E
                                 g = _pxxgen(I)

  Built as a list its elements were all computed at once, so one over an
  endless source never came back. I is evaluated here and now, as in Python.
  Those handed to a builtin (sum, join, sorted) are used up on the spot and
  stay with the parser, which also stops next(), any() and all() early. }
procedure PySubGenExprs(lo: Integer);
var i, c, st, j, br, at, n, ind, from, till, inAt, itEnd: Integer; ok, bare: Boolean;
    b, r: TPyTokBuf; nm, num: AnsiString;
begin
  n := 0;
  i := TokCount - 4;
  while i > lo + 1 do
  begin
    Dec(i);
    if Tokens[i].Kind <> tkLParen then Continue;
    c := PySubClose(i);
    if (c >= TokCount) or (Tokens[c].Kind <> tkRParen) then Continue;
    { a `for` outside the inner brackets, after an element }
    at := -1;
    br := 0;
    ok := True;
    for j := i + 1 to c - 1 do
    begin
      if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
      else if Tokens[j].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
      else if (br = 0) and (at < 0) and (Tokens[j].Kind = tkComma) then ok := False
      else if (br = 0) and (at < 0) and PySubIsFor(j) then at := j;
      if (Tokens[j].Kind = tkAssign) and (Tokens[j - 1].Kind = tkColon) then ok := False
      else if PyNcIs(j, 'await') or PyNcIs(j, 'yield') or PyNcIs(j, 'super') or PyNcIs(j, 'async') then ok := False;
    end;
    if (not ok) or (at <= i + 1) then Continue;
    { who takes it }
    bare := False;
    st := i;
    while (st > lo) and not PyNcLineStart(st, lo) do Dec(st);
    if Tokens[i - 1].Kind = tkExit then ok := i - 1 = st
    else if (Tokens[i - 1].Kind = tkAssign) and (Tokens[c + 1].Kind = tkNewline) then
    begin
      br := 0;
      for j := st to i - 1 do
        if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
        else if Tokens[j].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br);
      ok := br = 0;
    end
    else if PySubIsIn(i - 1) and PySubIsFor(st) and (Tokens[c + 1].Kind = tkColon) then ok := True
    else if (Tokens[i - 1].Kind = tkIdent) and (Tokens[i - 2].Kind <> tkDot) and (Tokens[i - 2].Kind <> tkFunction) then
    begin
      bare := True;
      ok := PySubHasDef(lo, i - 1) or PySubTakesLazily(PyLexTokText(i - 1));
    end
    else if (Tokens[i - 1].Kind = tkIdent) and (Tokens[i - 2].Kind = tkDot) and PyNcIs(i - 3, 'itertools') then
    begin
      bare := True;
      ok := PySubTakesLazily(PyLexTokText(i - 1));
    end
    else if Tokens[i - 1].Kind in [tkLParen, tkComma, tkAssign] then
    begin
      { one of the arguments of a call }
      br := 0;
      j := i - 1;
      while (j > st) and not ((br = 0) and (Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin])) do
      begin
        if Tokens[j].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(br)
        else if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then Dec(br);
        Dec(j);
      end;
      ok := (j > st) and (Tokens[j].Kind = tkLParen) and (Tokens[j - 1].Kind = tkIdent) and
            ((Tokens[j - 2].Kind <> tkDot) and (PySubHasDef(lo, j - 1) or PySubTakesLazily(PyLexTokText(j - 1))) or
             (Tokens[j - 2].Kind = tkDot) and PyNcIs(j - 3, 'itertools') and PySubTakesLazily(PyLexTokText(j - 1)));
    end
    else ok := False;
    if (Tokens[st].Kind in [tkWhile, tkAt, tkElse, tkFunction, tkClass]) or PyNcIs(st, 'while') or PyNcIs(st, 'elif') then ok := False;
    if not ok then Continue;
    { a statement of a class body: a def there does not see its names }
    j := PySubOuter(st, lo);
    if (j > lo) and (Tokens[j].Kind = tkClass) then Continue;
    { nothing of it bound by a lambda or comprehension around it }
    for j := st to i - 1 do
      if PyNcIs(j, 'lambda') and PySubLambdaHolds(j, i) then ok := False;
    br := 0;
    for j := i - 1 downto st do
      if Tokens[j].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(br)
      else if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then
      begin
        if br > 0 then Dec(br)
        else
        begin
          from := j + 1;
          while from < PySubClose(j) do
          begin
            if Tokens[from].Kind in [tkLParen, tkLBrack, tkBegin] then from := PySubClose(from)
            else if PySubIsFor(from) then ok := False;
            Inc(from);
          end;
        end;
      end;
    if not ok then Continue;
    inAt := at + 1;
    while (inAt < c) and not PySubIsIn(inAt) do Inc(inAt);
    if inAt >= c then Continue;
    itEnd := PySubClauseEnd(inAt + 1, c);
    Str(Tokens[i].Line, nm);
    Str(n, num);
    nm := '_pxxgen_' + nm + '_' + num;
    Inc(n);
    PyTbInit(b);
    PyTbAdd(b, tkFunction, 'def', Tokens[i].Line);
    PyTbAdd(b, tkIdent, nm, Tokens[i].Line);
    PyTbAdd(b, tkLParen, '', Tokens[i].Line);
    PyTbAdd(b, tkIdent, '_pxxit', Tokens[i].Line);
    PyTbAdd(b, tkRParen, '', Tokens[i].Line);
    PyTbAdd(b, tkColon, '', Tokens[i].Line);
    PyTbAdd(b, tkNewline, '', Tokens[i].Line);
    PyTbAdd(b, tkIndent, '', Tokens[i].Line);
    for j := at to inAt do PyTbTok(b, Tokens[j]);
    PyTbAdd(b, tkIdent, '_pxxit', Tokens[i].Line);
    ind := 1;
    from := itEnd;
    while True do
    begin
      PyTbAdd(b, tkColon, '', Tokens[i].Line);
      PyTbAdd(b, tkNewline, '', Tokens[i].Line);
      PyTbAdd(b, tkIndent, '', Tokens[i].Line);
      Inc(ind);
      if from >= c then Break;
      till := PySubClauseEnd(from + 1, c);
      for j := from to till - 1 do PyTbTok(b, Tokens[j]);
      from := till;
    end;
    PyTbAdd(b, tkIdent, 'yield', Tokens[i].Line);
    for j := i + 1 to at - 1 do PyTbTok(b, Tokens[j]);
    PyTbAdd(b, tkNewline, '', Tokens[i].Line);
    for j := 1 to ind do PyTbAdd(b, tkDedent, '', Tokens[i].Line);
    { the value: _pxxgen(I) }
    PyTbInit(r);
    PyTbAdd(r, tkIdent, nm, Tokens[i].Line);
    PyTbAdd(r, tkLParen, '', Tokens[i].Line);
    for j := inAt + 1 to itEnd - 1 do PyTbTok(r, Tokens[j]);
    PyTbAdd(r, tkRParen, '', Tokens[i].Line);
    if bare then
    begin
      RemoveTokens(i + 1, c - i - 1);
      PyTbInsert(i + 1, r);
    end
    else
    begin
      RemoveTokens(i, c - i + 1);
      PyTbInsert(i, r);
    end;
    PyTbInsert(st, b);
    i := i + b.N + r.N + 1;       { I may hold another one }
  end;
end;

{ The def at the module's top level named as token n is, undecorated, or -1 }
function PySubTopDef(lo, n: Integer): Integer;
var k: Integer; w: AnsiString;
begin
  Result := -1;
  w := PyLexTokText(n);
  for k := lo to TokCount - 5 do
    if (Tokens[k].Kind = tkFunction) and (Tokens[k + 1].SLen = Tokens[n].SLen) and PyNcLineStart(k, lo) then
      if PyLexTokText(k + 1) = w then
      begin
        if (Result >= 0) or (PySubOuter(k, lo) >= 0) or (PySubDecorated(k, lo) <> k) then
        begin
          Result := -1;
          Exit;
        end;
        Result := k;
      end;
end;

{ `NAME = lambda self, ..`, `NAME = f` or `NAME = staticmethod(f)` at i, f a
  def of this module: which of the three as 1..3, with f's def. 0: another
  statement. }
function PySubFuncAttr(i, lo: Integer; out def: Integer): Integer;
var f: Integer;
begin
  Result := 0;
  def := -1;
  if (Tokens[i].Kind <> tkIdent) or (Tokens[i + 1].Kind <> tkAssign) then Exit;
  if PyNcIs(i + 2, 'lambda') then
  begin
    if (Tokens[i + 3].Kind = tkIdent) and (Tokens[i + 4].Kind in [tkComma, tkColon]) then Result := 1;
    Exit;
  end;
  f := i + 2;
  if PyNcIs(f, 'staticmethod') and (Tokens[f + 1].Kind = tkLParen) and
     (Tokens[f + 3].Kind = tkRParen) and (Tokens[f + 4].Kind = tkNewline) then
  begin
    f := f + 2;
    Result := 3;
  end
  else if Tokens[f + 1].Kind = tkNewline then Result := 2
  else Exit;
  if Tokens[f].Kind = tkIdent then def := PySubTopDef(lo, f);
  if def < 0 then Result := 0;
end;

function PySubIsClass(lo, n: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  for k := lo to TokCount - 5 do
    if (Tokens[k].Kind = tkClass) and (Tokens[k + 1].SLen = Tokens[n].SLen) then
      if PyLexTokText(k + 1) = PyLexTokText(n) then begin Result := True; Exit; end;
end;

{ May NAME at i be a method: nobody stores it or reads it off a class, every
  class body that binds it binds a function, and the bases of its class are
  here to be seen. }
function PySubFuncAttrOk(i, lo: Integer): Boolean;
var k, d: Integer; w: AnsiString;
begin
  Result := False;
  w := PyLexTokText(i);
  k := PySubOuter(i, lo);
  if (k < 0) or (Tokens[k].Kind <> tkClass) or (PySubOuter(k, lo) >= 0) then Exit;
  if Tokens[k + 2].Kind = tkLParen then
    for d := k + 3 to PySubClose(k + 2) - 1 do
      if Tokens[d].Kind <> tkComma then
        if (Tokens[d].Kind <> tkIdent) or not (PyNcIs(d, 'object') or PyNcIs(d, 'ABC') or PySubIsClass(lo, d)) then Exit;
  for k := lo + 1 to TokCount - 5 do
    if (Tokens[k].Kind = tkIdent) and (Tokens[k].SLen = Tokens[i].SLen) then
      if PyLexTokText(k) = w then
      begin
        if Tokens[k - 1].Kind = tkDot then
        begin
          if Tokens[k + 1].Kind in [tkAssign, tkPlusEq, tkMinusEq] then Exit;
          if (Tokens[k - 2].Kind = tkIdent) and PySubIsClass(lo, k - 2) then Exit;
        end
        else if (Tokens[k + 1].Kind in [tkAssign, tkColon]) and PyNcLineStart(k, lo) and PySubInClassBody(k, lo) then
          if PySubFuncAttr(k, lo, d) = 0 then Exit;
      end;
  Result := True;
end;

{ What follows `def NAME` for a built-in with a method's place in a class body
  (PySubBuiltinAttrs), '' for another name }
function PySubBuiltinDef(i: Integer): AnsiString;
var w: AnsiString;
begin
  Result := '';
  w := PyLexTokText(i);
  if Pos(':' + w + ':', ':len:abs:ord:chr:hash:id:any:all:repr:ascii:bin:hex:oct:') > 0 then Result := '(a): return ' + w + '(a)'
  else if w = 'sum' then Result := '(a, start=0): return sum(a, start)'
  else if w = 'print' then Result := '(*a, sep=" ", end="\n"): print(*a, sep=sep, end=end)'
  else if w = 'round' then Result := '(number, ndigits=None): return round(number) if ndigits is None else round(number, ndigits)'
  else if w = 'sorted' then Result := '(a, key=None, reverse=False): return sorted(a, key=key, reverse=reverse)'
  else if (w = 'max') or (w = 'min') then
    Result := '(*a, key=None): return ' + w + '(a[0] if len(a) == 1 else a, key=key) if key is not None else ' + w + '(a[0] if len(a) == 1 else a)';
end;

{ The value at i of a class attribute is staticmethod(..) or a built-in: 1 a
  built-in with its name at f, 2 a lambda at f. 0: another one. }
function PySubStaticAttr(i: Integer; out f: Integer): Integer;
var e: Integer;
begin
  Result := 0;
  f := i;
  e := i + 1;
  if PyNcIs(i, 'staticmethod') and (Tokens[i + 1].Kind = tkLParen) then
  begin
    f := i + 2;
    e := PySubClose(i + 1);
    if Tokens[f].Kind = tkLParen then
      if PySubClose(f) = e - 1 then
      begin
        Inc(f);
        Dec(e);
        if Tokens[e + 2].Kind <> tkNewline then Exit;
        if PyNcIs(f, 'lambda') then Result := 2;
        Exit;
      end;
    if Tokens[e + 1].Kind <> tkNewline then Exit;
    if PyNcIs(f, 'lambda') then begin Result := 2; Exit; end;
    if e <> f + 1 then Exit;
  end
  else if Tokens[e].Kind <> tkNewline then Exit;
  if Tokens[f].Kind = tkIdent then
    if PySubBuiltinDef(f) <> '' then Result := 1;
end;

{ `size = len` and `f = staticmethod(lambda a: a)` in a class body: no object
  binds one, so it is written as the static method that it is. }
procedure PySubBuiltinAttrs(lo: Integer);
var i, j, k, f, how, line, br: Integer; w, nm: AnsiString; b: TPyTokBuf; ok: Boolean;
begin
  for i := TokCount - 4 downto lo + 4 do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkAssign) and (Tokens[i + 2].Kind = tkIdent) then
    begin
      how := PySubStaticAttr(i + 2, f);
      if how = 0 then Continue;
      if not PyNcLineStart(i, lo) or not PySubInClassBody(i, lo) then Continue;
      { stored through an object or a class, or data in another class; the
        built-in's name is the file's own }
      nm := PyLexTokText(i);
      w := PyLexTokText(f);
      ok := True;
      for k := lo + 1 to TokCount - 3 do
        if ok and (Tokens[k].Kind = tkIdent) then
          if (Tokens[k].SLen = Length(nm)) and (PyLexTokText(k) = nm) then
          begin
            if Tokens[k - 1].Kind = tkDot then ok := not (Tokens[k + 1].Kind in [tkAssign, tkPlusEq, tkMinusEq])
            else if (Tokens[k + 1].Kind in [tkAssign, tkColon]) and PyNcLineStart(k, lo) then
              if PySubInClassBody(k, lo) then ok := (Tokens[k + 1].Kind = tkAssign) and (PySubStaticAttr(k + 2, j) > 0);
          end
          else if (how = 1) and (Tokens[k].SLen = Length(w)) then
            if PyLexTokText(k) = w then
              ok := not (((Tokens[k + 1].Kind = tkAssign) and PyNcLineStart(k, lo)) or (Tokens[k - 1].Kind in [tkFunction, tkUses, tkClass]) or
                         PyNcIs(k - 1, 'as') or PyNcIs(k - 1, 'import'));
      if not ok then Continue;
      line := Tokens[i].Line;
      if how = 1 then PySubSnippet('@staticmethod' + #10 + 'def ' + nm + PySubBuiltinDef(f) + #10, line, b)
      else
      begin
        PySubSnippet('@staticmethod' + #10 + 'def ' + nm + #10, line, b);
        while Tokens[f].Kind <> tkIdent do Inc(f);
        while b.T[b.N - 1].Kind <> tkIdent do Dec(b.N);
        PyTbAdd(b, tkLParen, '', line);
        br := 0;
        k := f + 1;
        while (br > 0) or (Tokens[k].Kind <> tkColon) do
        begin
          if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
          else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br);
          PyTbTok(b, Tokens[k]);
          Inc(k);
        end;
        PyTbAdd(b, tkRParen, '', line);
        PyTbAdd(b, tkColon, '', line);
        PyTbAdd(b, tkNewline, '', line);
        PyTbAdd(b, tkIndent, '', line);
        PyTbAdd(b, tkExit, 'return', line);
        j := i + 3;
        j := PySubClose(j);
        if Tokens[i + 4].Kind = tkLParen then Dec(j);
        PyTbPool(b, k + 1, j);
        PyTbAdd(b, tkNewline, '', line);
        PyTbAdd(b, tkDedent, '', line);
      end;
      k := i;
      while Tokens[k].Kind <> tkNewline do
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then k := PySubClose(k) + 1 else Inc(k);
      RemoveTokens(i, k - i + 1);
      PyTbInsert(i, b);
    end;
end;

{ A function that a class body binds to a name is a method: written as the def
  it stands for, every way to call it knows that. }
procedure PySubFuncAttrs(lo: Integer);
var i, k, e, how, def, line: Integer; b, pars, args: TPyTokBuf;
begin
  i := TokCount - 5;
  while i > lo do
  begin
    how := 0;
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkAssign) and (Tokens[i + 2].Kind = tkIdent) and
       PyNcLineStart(i, lo) then
      if PySubInClassBody(i, lo) then how := PySubFuncAttr(i, lo, def);
    if how > 0 then
      if not PySubFuncAttrOk(i, lo) then how := 0;
    if how > 0 then
    begin
      line := Tokens[i].Line;
      PyTbInit(b); PyTbInit(pars); PyTbInit(args);
      if how = 3 then
      begin
        PyTbAdd(b, tkAt, '', line);
        PyTbAdd(b, tkIdent, 'staticmethod', line);
        PyTbAdd(b, tkNewline, '', line);
      end;
      PyTbAdd(b, tkFunction, 'def', line);
      PyTbTok(b, Tokens[i]);
      PyTbAdd(b, tkLParen, '', line);
      e := i;
      while Tokens[e].Kind <> tkNewline do
        if Tokens[e].Kind in [tkLParen, tkLBrack, tkBegin] then e := PySubClose(e) + 1 else Inc(e);
      if how = 1 then
      begin
        k := i + 3;
        while (k < e) and (Tokens[k].Kind <> tkColon) do
        begin
          def := k;
          if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then def := PySubClose(k);
          while k <= def do begin PyTbTok(b, Tokens[k]); Inc(k); end;
        end;
      end
      else
      begin
        if (Tokens[def + 2].Kind <> tkLParen) or (Tokens[def + 3].Kind <> tkIdent) or
           not PySubPassOn(def, line, pars, args) then how := 0
        else
        begin
          PyTbTok(b, Tokens[def + 3]);
          if pars.N > 0 then PyTbAdd(b, tkComma, '', line);
          PyTbCat(b, pars);
        end;
      end;
      if how > 0 then
      begin
        PyTbAdd(b, tkRParen, '', line);
        PyTbAdd(b, tkColon, '', line);
        PyTbAdd(b, tkNewline, '', line);
        PyTbAdd(b, tkIndent, '', line);
        PyTbAdd(b, tkExit, 'return', line);
        if how = 1 then
          for def := k + 1 to e - 1 do PyTbTok(b, Tokens[def])
        else
        begin
          PyTbTok(b, Tokens[def + 1]);
          PyTbAdd(b, tkLParen, '', line);
          PyTbTok(b, Tokens[def + 3]);
          if args.N > 0 then PyTbAdd(b, tkComma, '', line);
          PyTbCat(b, args);
          PyTbAdd(b, tkRParen, '', line);
        end;
        PyTbAdd(b, tkNewline, '', line);
        PyTbAdd(b, tkDedent, '', line);
        RemoveTokens(i, e + 1 - i);
        PyTbInsert(i, b);
      end;
    end;
    Dec(i);
  end;
end;

{ Is the def at i a generator: a yield in its body, not in a def in there }
function PySubIsGen(i: Integer): Boolean;
var e, k: Integer;
begin
  Result := False;
  e := PyNcEnd(i);
  k := i + 1;
  while k < e do
    if (Tokens[k].Kind = tkFunction) and (PyNcEnd(k) > k) then k := PyNcEnd(k)
    else if PyNcIs(k, 'yield') and (Tokens[k - 1].Kind <> tkDot) then begin Result := True; Exit; end
    else Inc(k);
end;

{ `o.items(2)` where nobody knows o's class and items is a generator method:
  what the run time can call is an ordinary method that makes the generator, so
  each gets one beside it, `def __pxxgen_items(self, n): return self.items(n)`,
  found by PyFindMethByNameScan in place of the step routine. }
procedure PySubGenMethods(lo: Integer);
var i, line: Integer; w: AnsiString; b, pars, args: TPyTokBuf;
begin
  i := TokCount - 5;
  while i > lo do
  begin
    if (Tokens[i].Kind = tkFunction) and PyNcLineStart(i, lo) and (Tokens[i + 1].Kind = tkIdent) and
       (Tokens[i + 2].Kind = tkLParen) and (Tokens[i + 3].Kind = tkIdent) then
      if PySubInClassBody(i, lo) then
      begin
        w := PyLexTokText(i + 1);
        if PySubDecorated(i, lo) = i then
          if PySubIsGen(i) then
          begin
            line := Tokens[i].Line;
            PyTbInit(pars); PyTbInit(args);
            if PySubPassOn(i, line, pars, args) then
            begin
              PyTbInit(b);
              PyTbAdd(b, tkFunction, 'def', line);
              PyTbAdd(b, tkIdent, '__pxxgen_' + w, line);
              PyTbAdd(b, tkLParen, '', line);
              PyTbTok(b, Tokens[i + 3]);
              if pars.N > 0 then PyTbAdd(b, tkComma, '', line);
              PyTbCat(b, pars);
              PyTbAdd(b, tkRParen, '', line);
              PyTbAdd(b, tkColon, '', line);
              PyTbAdd(b, tkNewline, '', line);
              PyTbAdd(b, tkIndent, '', line);
              PyTbAdd(b, tkExit, 'return', line);
              PyTbTok(b, Tokens[i + 3]);
              PyTbAdd(b, tkDot, '', line);
              PyTbTok(b, Tokens[i + 1]);
              PyTbAdd(b, tkLParen, '', line);
              PyTbCat(b, args);
              PyTbAdd(b, tkRParen, '', line);
              PyTbAdd(b, tkNewline, '', line);
              PyTbAdd(b, tkDedent, '', line);
              PyTbInsert(i, b);
              if PyGenMethNames = '' then PyGenMethNames := ':';
              { a dunder's is for super() alone: the run time asks for dunders by name }
              if (Length(w) < 2) or (w[1] <> '_') or (w[2] <> '_') then
                PyGenMethNames := PyGenMethNames + w + ':';
            end;
          end;
      end;
    Dec(i);
  end;
end;

{ `return self._cmp(">", o)`: does a def of that name return `Cond(..)`? }
function PySubMakesObj(const nm: AnsiString; lo: Integer): Boolean;
var i, e: Integer; w: AnsiString;
begin
  Result := False;
  for i := lo to TokCount - 3 do
    if (Tokens[i].Kind = tkFunction) and PyNcIs(i + 1, nm) then
    begin
      e := PyNcEnd(i);
      if e < 0 then
      begin
        e := i;
        while (e < TokCount) and (Tokens[e].Kind <> tkNewline) do Inc(e);
      end;
      while e > i do
      begin
        if (Tokens[e].Kind = tkExit) and (Tokens[e + 1].Kind = tkIdent) and (Tokens[e + 2].Kind = tkLParen) then
        begin
          w := PyLexTokText(e + 1);
          if (w <> '') and (w[1] >= 'A') and (w[1] <= 'Z') then begin Result := True; Exit; end;
        end;
        Dec(e);
      end;
    end;
end;

{ Does a comparison dunder in this module return an object -- a constructor
  call, a string, a number, a list? Then `x < y` on operands of unknown type is
  worth what the method returns (PyCmpObjSeen); otherwise it is a bool. Only
  what is plainly not a bool counts, the ordinary __eq__ must stay cheap. }
procedure PySubCmpObj(lo: Integer);
var i, e, k, d: Integer; w: AnsiString;
begin
  i := lo;
  while (i < TokCount - 1) and not PyCmpObjSeen do
  begin
    if Tokens[i].Kind = tkFunction then
    begin
      w := PyLexTokText(i + 1);
      if (w = '__lt__') or (w = '__le__') or (w = '__gt__') or (w = '__ge__') or
         (w = '__eq__') or (w = '__ne__') then
      begin
        e := PyNcEnd(i);
        if e < 0 then
        begin
          e := i;
          while (e < TokCount) and (Tokens[e].Kind <> tkNewline) do Inc(e);
        end;
        while i < e do
        begin
          if Tokens[i].Kind = tkExit then
            if (Tokens[i + 1].Kind in [tkString, tkInteger, tkFloat, tkLBrack, tkBegin]) then
              PyCmpObjSeen := True
            else if PyNcIs(i + 1, 'lambda') then PyCmpObjSeen := True
            else if Tokens[i + 1].Kind = tkLParen then
            begin
              { a tuple }
              k := i + 2;
              d := 0;
              while (k < e) and (d >= 0) do
              begin
                if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
                else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
                else if (d = 0) and (Tokens[k].Kind = tkComma) then PyCmpObjSeen := True;
                Inc(k);
              end;
            end
            else if (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkDot) and
                    (Tokens[i + 3].Kind = tkIdent) and (Tokens[i + 4].Kind = tkLParen) and not PyNcIs(i + 1, 'self') then
            begin
              { Cond.make(..); not Base.__eq__(self, o) }
              w := PyLexTokText(i + 1);
              if (w[1] >= 'A') and (w[1] <= 'Z') and (Copy(PyLexTokText(i + 3), 1, 1) <> '_') then PyCmpObjSeen := True;
            end
            else if (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkLParen) then
            begin
              w := PyLexTokText(i + 1);
              if (w <> '') and (w[1] >= 'A') and (w[1] <= 'Z') then PyCmpObjSeen := True;
            end
            else if PyNcIs(i + 1, 'self') and (Tokens[i + 2].Kind = tkDot) and (Tokens[i + 4].Kind = tkLParen) then
              if PySubMakesObj(PyLexTokText(i + 3), lo) then PyCmpObjSeen := True;
          Inc(i);
        end;
      end;
    end;
    Inc(i);
  end;
end;

{ An operator method that names NotImplemented: the operator on such an object
  is decided at run time, where the other operand gets its turn. Its annotations
  go, the value is not of the type they promise. }
procedure PySubNotImpl(lo: Integer);
var i, k, e, j, d, p: Integer; w: AnsiString; b: TPyTokBuf;
begin
  k := lo;
  while (k < TokCount) and not PyNcIs(k, 'NotImplemented') do Inc(k);
  if (k >= TokCount) and (PyNotImplNames = '') then Exit;
  for i := lo to TokCount - 5 do
    if (Tokens[i].Kind = tkFunction) and PyNcLineStart(i, lo) and (Tokens[i + 1].Kind = tkIdent) and
       (Tokens[i + 2].Kind = tkLParen) and (k < TokCount) then
    begin
      w := PyLexTokText(i + 1);
      if (Length(w) > 4) and (Copy(w, 1, 2) = '__') and PySubInClassBody(i, lo) then
      begin
        e := PyNcEnd(i);
        if e < 0 then
        begin
          e := i;
          while (e < TokCount) and (Tokens[e].Kind <> tkNewline) do Inc(e);
        end;
        j := i;
        while (j < e) and not PyNcIs(j, 'NotImplemented') do Inc(j);
        if j < e then
        begin
          if PyNotImplNames = '' then PyNotImplNames := ':';
          if Pos(':' + w + ':', PyNotImplNames) = 0 then PyNotImplNames := PyNotImplNames + w + ':';
        end;
      end;
    end;
  { every method of such a name: the same operator reaches them all }
  i := TokCount - 5;
  while i > lo do
  begin
    if (Tokens[i].Kind = tkFunction) and PyNcLineStart(i, lo) and (Tokens[i + 1].Kind = tkIdent) and
       (Tokens[i + 2].Kind = tkLParen) then
    begin
      w := PyLexTokText(i + 1);
      if (Length(w) > 4) and (Copy(w, 1, 2) = '__') and PySubInClassBody(i, lo) then
      begin
        e := PyNcEnd(i);
        if e < 0 then
        begin
          e := i;
          while (e < TokCount) and (Tokens[e].Kind <> tkNewline) do Inc(e);
        end;
        if Pos(':' + w + ':', PyNotImplNames) > 0 then
        begin
          p := PyEndOfGroup(i + 2, e);           { past the `)` }
          if p > i then
          begin
            { `-> T` }
            j := p;
            while (j < e) and (Tokens[j].Kind <> tkColon) do Inc(j);
            if (j > p) and (j < e) then RemoveTokens(p, j - p);
            { `, other: T` is `other: Any`, whatever the calls pass }
            j := i + 3;
            d := 0;
            while (j < TokCount) and ((Tokens[j].Kind <> tkRParen) or (d > 0)) do
            begin
              if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
              else if Tokens[j].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
              else if (d = 0) and (Tokens[j].Kind = tkComma) and (Tokens[j + 1].Kind = tkIdent) then
              begin
                Inc(j, 2);
                k := j;
                if Tokens[j].Kind = tkColon then
                begin
                  while (d > 0) or not (Tokens[k].Kind in [tkComma, tkRParen, tkAssign]) do
                  begin
                    if Tokens[k].Kind in [tkLParen, tkLBrack] then Inc(d)
                    else if Tokens[k].Kind in [tkRParen, tkRBrack] then Dec(d);
                    Inc(k);
                  end;
                  RemoveTokens(j, k - j);
                end;
                PyTbInit(b);
                PyTbAdd(b, tkColon, '', Tokens[i].Line);
                PyTbAdd(b, tkIdent, 'Any', Tokens[i].Line);
                PyTbInsert(j, b);
                Inc(j);
              end;
              Inc(j);
            end;
          end;
        end;
      end;
    end;
    Dec(i);
  end;
  for i := TokCount - 2 downto lo do
    if PyNcIs(i, 'NotImplemented') and (Tokens[i - 1].Kind <> tkDot) then
    begin
      PyTbInit(b);
      PyTbAdd(b, tkIdent, 'pynotimplemented', Tokens[i].Line);
      PyTbAdd(b, tkLParen, '', Tokens[i].Line);
      PyTbAdd(b, tkRParen, '', Tokens[i].Line);
      RemoveTokens(i, 1);
      PyTbInsert(i, b);
    end;
end;

{ Does the def f itself declare w nonlocal? }
function PySubNonlocalOf(f: Integer; const w: AnsiString): Boolean;
var k, e, o: Integer;
begin
  Result := False;
  e := PyNcEnd(f);
  for k := PySubBody(f) to e - 1 do
    if PyNcIs(k, 'nonlocal') and PySubNonlocal(k, k + 1, w) then
    begin
      o := PySubOuter(k, f);
      while (o > f) and (Tokens[o].Kind <> tkFunction) do o := PySubOuter(o, f);
      if o = f then begin Result := True; Exit; end;
    end;
end;

{ The first token of the line k is on }
function PyNcLineOf(k: Integer): Integer;
begin
  while (k > 0) and not (Tokens[k - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon, tkEOF]) do Dec(k);
  Result := k;
end;

{ A generator copies what it captures when it is made. A name of the enclosing
  def that is bound again after that, or that the generator declares nonlocal,
  is reached through a pair of closures over the cell:

    def f():                         def _pxxget_1():
        k = 5                            nonlocal k
        def g():                         return k
            yield k       ->         _pxxref_1 = _pxxget_1
        it = g()                     def g():
        k = 50                           yield _pxxref_1()

  and `k += e` in g is `t = _pxxref_1(); t += e; _pxxset_1(t)`. }
procedure PySubGenCells(lo: Integer);
var g, ge, f, fe, a, x, k, j, e, n, line: Integer;
    w, num, ln, done: AnsiString;
    non, later, writes, ok: Boolean;
    b: TPyTokBuf;

  procedure Id_(const s: AnsiString);
  begin
    PyTbAdd(b, tkIdent, s, line);
  end;

  procedure Op_(t: TTokenKind);
  begin
    PyTbAdd(b, t, '', line);
  end;

  procedure Helper_(const what, par: AnsiString);
  begin
    PyTbAdd(b, tkFunction, 'def', line);
    Id_('_pxx' + what + num);
    Op_(tkLParen);
    if par <> '' then Id_(par);
    Op_(tkRParen); Op_(tkColon); Op_(tkNewline); Op_(tkIndent);
    Id_('nonlocal'); Id_(w); Op_(tkNewline);
    if par <> '' then
    begin
      Id_(w); Op_(tkAssign); Id_(par);
    end
    else
    begin
      PyTbAdd(b, tkExit, 'return', line); Id_(w);
    end;
    Op_(tkNewline); Op_(tkDedent);
  end;

  function Written_(k: Integer): Boolean;
  begin
    Result := (Tokens[k + 1].Kind in [tkAssign, tkPowEq]) or (PyAugBinTok(Tokens[k + 1].Kind) <> tkEOF);
  end;

begin
  n := 0;
  g := TokCount - 5;
  while g > lo do
  begin
    Dec(g);
    if (Tokens[g].Kind <> tkFunction) or not PyNcLineStart(g, lo) then Continue;
    if PySubOuter(g, lo) < 0 then Continue;
    if not PySubIsGen(g) then Continue;
    done := ':';
    k := PySubBody(g) - 1;
    while (k > 0) and (k + 1 < PyNcEnd(g)) do
    begin
      Inc(k);
      if (Tokens[k].Kind <> tkIdent) or (Tokens[k - 1].Kind = tkDot) then Continue;
      w := PyLexTokText(k);
      if (Pos(':' + w + ':', done) > 0) or (Copy(w, 1, 4) = '_pxx') then Continue;
      done := done + w + ':';
      ge := PyNcEnd(g);
      { the def it is a name of, and the def a in there that holds g }
      a := g;
      f := PySubOuter(g, lo);
      while f >= 0 do
      begin
        if Tokens[f].Kind = tkFunction then
        begin
          if PySubDefOwn(f, PyNcEnd(f), w) then Break;
          a := f;
        end;
        f := PySubOuter(f, lo);
      end;
      if f < 0 then Continue;
      fe := PyNcEnd(f);
      if PySubNonlocalOf(f, w) then Continue;
      non := PySubNonlocal(g, ge, w);
      if not non and PySubDefOwn(g, ge, w) then Continue;
      later := non or PySubOwnFrom(f, PyNcEnd(a), fe, w) or
               PySubNonlocal(PySubBody(f), a, w) or PySubNonlocal(PyNcEnd(a), fe, w);
      x := PySubOuter(a, lo);
      while not later and (x > f) do
      begin
        if (Tokens[x].Kind = tkWhile) or PyNcIs(x, 'while') or PySubIsFor(x) then
          later := PySubOwnFrom(f, x, a, w);
        x := PySubOuter(x, lo);
      end;
      if not later then Continue;
      if (Copy(PyLexTokText(g + 1), 1, 8) = '_pxxgen_') and (Tokens[ge].Kind = tkExit) then Continue;
      { a def of that name, a global, a declaration deeper down, a store that is
        no plain statement }
      ok := True;
      writes := False;
      for j := PySubBody(f) to fe - 1 do
        if PyNcIs(j, w) then
        begin
          if Tokens[j - 1].Kind in [tkFunction, tkClass] then ok := False;
          if (j > g) and (j < ge) and (Tokens[j - 1].Kind <> tkDot) and
             (PyNcLineStart(j, g) or (Tokens[j - 1].Kind = tkColon)) and Written_(j) then
          begin
            if non then writes := True;
            e := j + 2;
            while not (Tokens[e].Kind in [tkNewline, tkSemicolon, tkEOF]) do
            begin
              if (Tokens[e].Kind = tkAssign) and (Tokens[e - 1].Kind <> tkColon) and
                 (Tokens[j + 1].Kind = tkAssign) then
                ok := ok and (PySubClose(j + 2) > e);
              Inc(e);
            end;
          end
          else if (j > g) and (j < ge) and non and
                  (PyNcIs(j - 1, 'as') or PyNcIs(j - 1, 'del') or PyNcIs(j - 1, 'import') or
                   PySubIsFor(j - 1) and not PySubBoundIn(j, g, w)) then ok := False;
        end
        else if PyNcIs(j, 'global') then
        begin
          e := j;
          while Tokens[e].Kind <> tkNewline do
          begin
            if PyNcIs(e, w) then ok := False;
            Inc(e);
          end;
        end
        else if (j > g) and (j < ge) and PyNcIs(j, 'nonlocal') then
        begin
          x := PySubOuter(j, lo);
          while (x > g) and (Tokens[x].Kind <> tkFunction) do x := PySubOuter(x, lo);
          if (x <> g) and PySubNonlocal(j, j + 1, w) then ok := False;
        end;
      if not ok then Continue;
      Inc(n);
      Str(n, num);
      Str(Tokens[g].Line, ln);
      num := '_' + ln + '_' + num;
      { back to front, so that what is ahead keeps its place }
      j := ge;
      while j > PySubBody(g) do
      begin
        Dec(j);
        line := Tokens[j].Line;
        if PyNcIs(j, 'nonlocal') and non and PySubNonlocal(j, j + 1, w) then
        begin
          e := j;
          while Tokens[e].Kind <> tkNewline do Inc(e);
          PyTbInit(b);
          PyTbAdd(b, tkIdent, 'pass', line);
          for x := j + 1 to e - 1 do
            if (Tokens[x].Kind = tkIdent) and not PyNcIs(x, w) then
            begin
              if b.N = 1 then PyTbInit(b);
              if b.N = 0 then Id_('nonlocal') else Op_(tkComma);
              PyTbTok(b, Tokens[x]);
            end;
          RemoveTokens(j, e - j);
          PyTbInsert(j, b);
        end
        else if PyNcIs(j, w) and (Tokens[j - 1].Kind <> tkDot) and
                not ((Tokens[j + 1].Kind = tkAssign) and (Tokens[j - 1].Kind in [tkLParen, tkComma])) then
        begin
          if PySubBoundIn(j, g, w) then Continue;
          if PyNcIs(PyNcLineOf(j), 'nonlocal') then Continue;
          PyTbInit(b);
          if writes and (PyNcLineStart(j, g) or (Tokens[j - 1].Kind = tkColon)) and Written_(j) then
          begin
            e := j + 2;
            while not (Tokens[e].Kind in [tkNewline, tkSemicolon, tkEOF]) do Inc(e);
            if Tokens[j + 1].Kind = tkAssign then
            begin
              Id_('_pxxput' + num); Op_(tkLParen); Op_(tkLParen);
              for x := j + 2 to e - 1 do PyTbTok(b, Tokens[x]);
              Op_(tkRParen); Op_(tkRParen);
            end
            else
            begin
              Id_('_pxxtmp' + num); Op_(tkAssign);
              Id_('_pxxref' + num); Op_(tkLParen); Op_(tkRParen); Op_(tkSemicolon);
              Id_('_pxxtmp' + num);
              for x := j + 1 to e - 1 do PyTbTok(b, Tokens[x]);
              Op_(tkSemicolon);
              Id_('_pxxput' + num); Op_(tkLParen); Id_('_pxxtmp' + num); Op_(tkRParen);
            end;
            RemoveTokens(j, e - j);
            PyTbInsert(j, b);
          end
          else
          begin
            Id_('_pxxref' + num); Op_(tkLParen); Op_(tkRParen);
            RemoveTokens(j, 1);
            PyTbInsert(j, b);
          end;
        end;
      end;
      PyTbInit(b);
      line := Tokens[a].Line;
      Helper_('get', '');
      Id_('_pxxref' + num); Op_(tkAssign); Id_('_pxxget' + num); Op_(tkNewline);
      if writes then
      begin
        Helper_('set', '_pxxv');
        Id_('_pxxput' + num); Op_(tkAssign); Id_('_pxxset' + num); Op_(tkNewline);
      end;
      PyTbInsert(PySubDecorated(a, lo), b);
      { the next name of g: from the start, its tokens moved }
      g := g + b.N;
      k := PySubBody(g) - 1;
    end;
  end;
end;

{ The step routine of a generator takes SL_MAX_PARAMS values and no star. One
  that needs more, or that is a value with captures (`return go`), its captures counted, gets them in a tuple:

    def g(a, *b):                  def _pxxgw_1(_pxxa):
        yield a, b, c      ->          (a, b, c) = _pxxa
                                       yield a, b, c
                                   def g(a, *b):
                                       return _pxxgw_1((a, b, c)) }
procedure PySubGenWide(lo: Integer);
const MAXV = 40;
var g, ge, f, c, body, k, j, d, n, np, nv, line: Integer;
    star, meth, dup: Boolean;
    w, nm: AnsiString;
    vals: array[0..MAXV-1] of AnsiString;
    b: TPyTokBuf;

  procedure Id_(const s: AnsiString);
  begin
    PyTbAdd(b, tkIdent, s, line);
  end;

  procedure Op_(t: TTokenKind);
  begin
    PyTbAdd(b, t, '', line);
  end;

  { the values from the first past self on: a, b, c or (a, b, c) }
  procedure Vals_;
  var i: Integer;
  begin
    if nv - Ord(meth) > 1 then Op_(tkLParen);
    for i := Ord(meth) to nv - 1 do
    begin
      if i > Ord(meth) then Op_(tkComma);
      Id_(vals[i]);
    end;
    if nv - Ord(meth) > 1 then Op_(tkRParen);
  end;

begin
  n := 0;
  g := TokCount - 5;
  while g > lo do
  begin
    Dec(g);
    if (Tokens[g].Kind <> tkFunction) or (Tokens[g + 2].Kind <> tkLParen) then Continue;
    if not PyNcLineStart(g, lo) then Continue;
    if not PySubIsGen(g) then Continue;
    ge := PyNcEnd(g);
    c := PySubClose(g + 2);
    { the parameters }
    star := False;
    nv := 0;
    d := 0;
    for k := g + 3 to c - 1 do
      if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
      else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
      else if (d = 0) and (Tokens[k].Kind = tkStar) and (Tokens[k - 1].Kind in [tkComma, tkLParen, tkStar]) then star := True
      else if (d = 0) and (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind in [tkComma, tkLParen, tkStar]) and
              (nv < MAXV) then
      begin
        vals[nv] := PyLexTokText(k);
        Inc(nv);
      end;
    np := nv;
    meth := PySubInClassBody(g, lo);
    if meth and ((np = 0) or (PySubDecorated(g, lo) <> g) or (Tokens[g + 3].Kind <> tkIdent)) then Continue;
    body := PySubBody(g);
    { the names of the defs around it that it reads }
    if PySubOuter(g, lo) >= 0 then
      for k := body to ge - 1 do
      begin
        if (Tokens[k].Kind <> tkIdent) or (Tokens[k - 1].Kind = tkDot) or (nv >= MAXV) then Continue;
        w := PyLexTokText(k);
        dup := False;
        for j := 0 to nv - 1 do
          if vals[j] = w then dup := True;
        if dup then Continue;
        if PySubNonlocal(body, ge, w) then Continue;
        f := PySubOuter(g, lo);
        while f >= 0 do
        begin
          if Tokens[f].Kind = tkFunction then
            if PySubDefOwn(f, PyNcEnd(f), w) then Break;
          f := PySubOuter(f, lo);
        end;
        if f < 0 then Continue;
        { not a sibling def, whose captures its call site finds; `f(w=1)` is no use }
        for j := PySubBody(f) to PyNcEnd(f) - 1 do
          if (Tokens[j].Kind in [tkFunction, tkClass]) and PyNcIs(j + 1, w) then dup := True;
        if dup then Continue;
        if (Tokens[k + 1].Kind = tkAssign) and (Tokens[k - 1].Kind in [tkComma, tkLParen]) then Continue;
        if PySubBoundAt(k, g, ge, w) then Continue;
        vals[nv] := w;
        Inc(nv);
      end;
    { one that reads names of the def around it, and is handed on: its step
      routine is no value }
    if (nv > np) and not meth and not star then
    begin
      f := PySubOuter(g, lo);
      if PySubDecorated(g, lo) <> g then star := True
      else if f >= 0 then
        for k := PySubBody(f) to PyNcEnd(f) - 1 do
          if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind <> tkLParen) and
             not (Tokens[k - 1].Kind in [tkDot, tkFunction]) and PyNcIs(k, PyLexTokText(g + 1)) then star := True;
    end;
    if (nv >= MAXV) or not (star or (nv > SL_MAX_PARAMS)) then Continue;
    Inc(n);
    line := Tokens[g].Line;
    Str(n, w);
    Str(line, nm);
    nm := '_pxxgw_' + nm + '_' + w;
    PyTbInit(b);
    PyTbAdd(b, tkFunction, 'def', line);
    Id_(nm);
    Op_(tkLParen);
    if meth then
    begin
      Id_(vals[0]);
      Op_(tkComma);
    end;
    Id_('_pxxa');
    Op_(tkRParen); Op_(tkColon); Op_(tkNewline); Op_(tkIndent);
    if nv > Ord(meth) then
    begin
      Vals_;
      Op_(tkAssign); Id_('_pxxa'); Op_(tkNewline);
    end;
    for k := body to ge - 1 do PyTbTok(b, Tokens[k]);
    PyTbInsert(PySubDecorated(g, lo), b);
    k := b.N;
    g := g + k; ge := ge + k; c := c + k;
    PyTbInit(b);
    Op_(tkColon); Op_(tkNewline); Op_(tkIndent);
    PyTbAdd(b, tkExit, 'return', line);
    if meth then
    begin
      Id_(vals[0]);
      Op_(tkDot);
    end;
    Id_(nm);
    Op_(tkLParen);
    Vals_;
    Op_(tkRParen); Op_(tkNewline); Op_(tkDedent);
    RemoveTokens(c + 1, ge - c - 1);
    PyTbInsert(c + 1, b);
    g := g - k;
  end;
end;

{ Is the token at i inside `X[..]`, brackets nearest to it counted? }
function PySubInSubscript(i, lo: Integer): Boolean;
var d: Integer;
begin
  Result := False;
  d := 0;
  Dec(i);
  while (i > lo) and not (Tokens[i].Kind in [tkIndent, tkDedent]) do
  begin
    if Tokens[i].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(d)
    else if Tokens[i].Kind in [tkLParen, tkLBrack, tkBegin] then
    begin
      if d = 0 then
      begin
        Result := (Tokens[i].Kind = tkLBrack) and (Tokens[i - 1].Kind in [tkIdent, tkRParen, tkRBrack]);
        Exit;
      end;
      Dec(d);
    end;
    Dec(i);
  end;
end;

{ `...`: a statement of its own does nothing, elsewhere it is the value Ellipsis.
  In a subscript it stays, `Tuple[int, ...]` is for the annotation reader. }
procedure PySubEllipsis(lo: Integer);
var i, line: Integer; b: TPyTokBuf;
begin
  for i := TokCount - 4 downto lo do
  begin
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkLParen) then
      if PyNcIs(i, 'slice') then PyUsesSliceObj := True;
    if Tokens[i].Kind = tkDot then
    begin
      if (Tokens[i + 1].Kind <> tkDot) or (Tokens[i + 2].Kind <> tkDot) then Continue;
      if (i > lo) and (Tokens[i - 1].Kind = tkDot) then Continue;
      if PyNcIs(PyNcLineOf(i), 'from') then Continue;
    end
    else if not PyNcIs(i, 'Ellipsis') or (Tokens[i - 1].Kind = tkDot) or (Tokens[i + 1].Kind = tkAssign) then Continue;
    if PySubInSubscript(i, lo) then Continue;
    line := Tokens[i].Line;
    PyTbInit(b);
    if (Tokens[i].Kind = tkDot) and (Tokens[i + 3].Kind in [tkNewline, tkSemicolon, tkEOF]) and
       ((i = lo) or (Tokens[i - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon, tkColon])) then
      PyTbAdd(b, tkIdent, 'pass', line)
    else
    begin
      PyTbAdd(b, tkIdent, 'pyellipsis', line);
      PyTbAdd(b, tkLParen, '', line);
      PyTbAdd(b, tkRParen, '', line);
    end;
    if Tokens[i].Kind = tkDot then RemoveTokens(i, 3) else RemoveTokens(i, 1);
    PyTbInsert(i, b);
  end;
end;

{ `@reg` / `@reg("a")` above a class calls it with the class, behind the class.
  The name stays the class: a decorator that answers another object is refused
  when it runs. The ones the compiler knows stay. }
procedure PySubClassDecos(lo: Integer);
var i, c, pos, e, k, j, line: Integer; w, nm, num: AnsiString; b, t: TPyTokBuf;
begin
  for i := TokCount - 5 downto lo + 3 do
  begin
    if (Tokens[i].Kind <> tkClass) or (Tokens[i + 1].Kind <> tkIdent) or not PyNcLineStart(i, lo) then Continue;
    if (Tokens[i - 1].Kind <> tkNewline) or PySubInClassBody(i, lo) then Continue;
    nm := PyLexTokText(i + 1);
    c := i;
    pos := i;
    PyTbInit(b);
    { upwards: the one next to the class runs first }
    while (pos > lo) and (Tokens[pos - 1].Kind = tkNewline) do
    begin
      e := pos - 1;
      k := e;
      while (k > lo) and not (Tokens[k - 1].Kind in [tkNewline, tkIndent, tkDedent]) do Dec(k);
      if Tokens[k].Kind <> tkAt then Break;
      pos := k;
      w := '';
      if Tokens[k + 1].Kind = tkIdent then w := PyLexTokText(k + 1);
      if (Tokens[k + 2].Kind = tkDot) and
         ((w = 'dataclasses') or (w = 'functools') or (w = 'enum') or (w = 'typing')) then w := PyLexTokText(k + 3);
      if (w = '') or (w = 'dataclass') or (w = 'total_ordering') or (w = 'unique') or (w = 'verify') or (w = 'final') or
         (w = 'runtime_checkable') then
      begin
        { it says nothing at run time }
        if w = 'final' then
        begin
          RemoveTokens(k, e - k + 1);
          c := c - (e - k + 1);
        end;
        Continue;
      end;
      line := Tokens[k].Line;
      Str(k, num);
      num := '_pxxcd_' + num;
      PyTbAdd(b, tkIdent, num, line);
      PyTbAdd(b, tkAssign, '', line);
      for j := k + 1 to e - 1 do PyTbTok(b, Tokens[j]);
      PyTbAdd(b, tkLParen, '', line);
      PyTbAdd(b, tkIdent, nm, line);
      PyTbAdd(b, tkRParen, '', line);
      PyTbAdd(b, tkNewline, '', line);
      PySubSnippet('if ' + num + ' is not ' + nm + ':' + #10 +
        '    raise TypeError("Nil Python: a class decorator that returns another object than the class is not supported")' + #10, line, t);
      PyTbCat(b, t);
      RemoveTokens(k, e - k + 1);
      c := c - (e - k + 1);
    end;
    if b.N > 0 then PyTbInsert(PyNcEnd(c), b);
  end;
end;

function PySubNamedOnImport(j: Integer; const w: AnsiString): Boolean;
var e: Integer;
begin
  Result := False;
  e := j + 1;
  if Tokens[e].Kind = tkLParen then
  begin
    j := e;
    e := PySubClose(e);
  end
  else
    while not (Tokens[e].Kind in [tkNewline, tkSemicolon, tkEOF]) do Inc(e);
  while j < e do
  begin
    if PyNcIs(j, w) and (Tokens[j + 1].Kind in [tkComma, tkNewline, tkSemicolon, tkEOF, tkRParen]) then Result := True;
    Inc(j);
  end;
end;

{ Is base token k (a class line's) a class from another module, which may have
  an `__init_subclass__` this file cannot see? }
function PySubForeignBase(k, lo: Integer): Boolean;
var j: Integer; w: AnsiString;
begin
  Result := False;
  w := PyLexTokText(k);
  if (w = 'ABC') or (w = 'Enum') or (w = 'IntEnum') or (w = 'StrEnum') or (w = 'Flag') or (w = 'IntFlag') or
     (w = 'NamedTuple') or (w = 'TypedDict') or (w = 'Protocol') or (w = 'Generic') or (w = 'Exception') then Exit;
  if (Tokens[k - 1].Kind = tkDot) and not (Tokens[k + 1].Kind in [tkDot, tkLParen]) then
  begin
    Result := True;
    Exit;
  end;
  if Tokens[k + 1].Kind = tkDot then Exit;
  for j := lo + 2 to k - 1 do
    if (Tokens[j].Kind = tkUses) or PyNcIs(j, 'import') then
      if (Tokens[j].Line <> Tokens[k].Line) and
         (PyNcIs(j - 2, 'from') or (j >= lo + 4) and PyNcIs(j - 4, 'from')) then
      begin
        Result := PySubNamedOnImport(j, w);
        if Result then Exit;
      end;
end;

{ `__init_subclass__` is a class method that runs behind every subclass, with
  the keywords of its class line. Over a class without one, a
  `super().__init_subclass__(..)` does nothing. }
procedure PySubInitSub(lo: Integer);
var i, k, e, d, c, z, own, line: Integer; inh, far: Boolean; nm: AnsiString; b, kw: TPyTokBuf;
begin
  i := lo;
  while i < TokCount - 5 do
  begin
    if (Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) and PyNcLineStart(i, lo) then
    begin
      line := Tokens[i].Line;
      nm := PyLexTokText(i + 1);
      inh := False;
      far := False;
      PyTbInit(kw);
      if Tokens[i + 2].Kind = tkLParen then
      begin
        z := PySubClose(i + 2);
        c := z;                { the bases end at the first keyword }
        for k := z - 1 downto i + 3 do
          if (Tokens[k].Kind = tkAssign) and (Tokens[k - 2].Kind in [tkLParen, tkComma]) then c := k - 1;
        for k := i + 3 to c - 1 do
          if (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind in [tkLParen, tkComma, tkDot]) and
             (Tokens[k + 1].Kind <> tkAssign) and (Pos(':' + PyLexTokText(k) + ':', PyInitSubNames) > 0) then inh := True;
        if not inh then
          for k := i + 3 to c - 1 do
            if (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind in [tkLParen, tkComma, tkDot]) and
               (Tokens[k + 1].Kind <> tkAssign) and PySubForeignBase(k, lo) then far := True;
        { the parser drops the call when no class above has the method }
        if far and PySubInClassBody(i, lo) then far := False;
        if far then inh := True;
        if inh then
        begin
          { the keywords leave the class line }
          k := i + 3;
          while (k < z) and not ((Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkAssign) and
                                 (Tokens[k - 1].Kind = tkComma)) do
            if Tokens[k].Kind in [tkLParen, tkLBrack] then k := PySubClose(k) + 1 else Inc(k);
          if (k < z) and not PyNcIs(k, 'metaclass') then
          begin
            for d := k to z - 1 do PyTbTok(kw, Tokens[d]);
            RemoveTokens(k - 1, z - k + 1);
          end;
        end;
      end;
      e := PyNcEnd(i);
      k := PySubBody(i);
      own := -1;
      if (e > 0) and (k > 0) then
      begin
        d := 1;
        for c := k to e - 1 do
          if Tokens[c].Kind = tkIndent then Inc(d)
          else if Tokens[c].Kind = tkDedent then Dec(d)
          else if (d = 1) and (Tokens[c].Kind = tkFunction) and PyNcIs(c + 1, '__init_subclass__') then own := c;
        if far and (own >= 0) then inh := False;
        if inh and (own >= 0) then
          ErrorAt(line, 'Nil Python: class ' + nm + ' has an __init_subclass__ and so has its base; one of them only is supported');
        if inh and (Copy(nm, 1, 7) <> '_pxxmi_') then   { a copy of PySubMro is no class of the program }
        begin
          PyTbInit(b);
          PyTbAdd(b, tkIdent, nm, line);
          PyTbAdd(b, tkDot, '', line);
          PyTbAdd(b, tkIdent, '__init_subclass__', line);
          PyTbAdd(b, tkLParen, '', line);
          PyTbCat(b, kw);
          PyTbAdd(b, tkRParen, '', line);
          PyTbAdd(b, tkNewline, '', line);
          PyTbInsert(e, b);
        end;
        if own >= 0 then
        begin
          c := own;
          while c < e do
          begin
            if PyNcIs(c, 'super') and (Tokens[c + 1].Kind = tkLParen) and (Tokens[PySubClose(c + 1) + 1].Kind = tkDot) and
               PyNcIs(PySubClose(c + 1) + 2, '__init_subclass__') then
            begin
              z := PySubClose(PySubClose(c + 1) + 3);
              RemoveTokens(c + 1, z - c);
              PyNcSetName(c, 'pass');
              Break;
            end;
            Inc(c);
          end;
          if PySubDecorated(own, lo) = own then
          begin
            PyTbInit(b);
            PyTbAdd(b, tkAt, '', line);
            PyTbAdd(b, tkIdent, 'classmethod', line);
            PyTbAdd(b, tkNewline, '', line);
            PyTbInsert(own, b);
          end;
        end;
        if inh or (own >= 0) then
        begin
          if PyInitSubNames = '' then PyInitSubNames := ':';
          PyInitSubNames := PyInitSubNames + nm + ':';
        end;
      end;
    end;
    Inc(i);
  end;
end;

{ The innermost def around token i; -1 when there is none. }
function PySubDefAround(i, lo: Integer): Integer;
var j: Integer;
begin
  Result := -1;
  for j := i - 1 downto lo do
    if (Tokens[j].Kind = tkFunction) and (Tokens[j + 1].Kind = tkIdent) and PyNcLineStart(j, lo) and (PyNcEnd(j) > i) then
    begin
      Result := j;
      Exit;
    end;
end;

{ Does a compound statement start at s? }
function PySubHeadWord(s: Integer): Boolean;
begin
  Result := (Tokens[s].Kind in [tkIf, tkElse, tkWhile, tkTry, tkExcept, tkFinally]) or PySubIsFor(s) or
            PyNcIs(s, 'if') or PyNcIs(s, 'elif') or PyNcIs(s, 'else') or PyNcIs(s, 'while') or PyNcIs(s, 'for') or
            PyNcIs(s, 'try') or PyNcIs(s, 'except') or PyNcIs(s, 'finally') or PyNcIs(s, 'with');
end;

{ Where a line can be put before all others of the module: behind the docstring
  and `from __future__` }
function PySubTopLine(lo: Integer): Integer;
begin
  Result := lo;
  while (Result < TokCount) and
        ((Tokens[Result].Kind in [tkNewline, tkString]) or PyNcIs(Result, 'from') and PyNcIs(Result + 1, '__future__')) do
    if Tokens[Result].Kind in [tkNewline, tkString] then Inc(Result)
    else while (Result < TokCount) and (Tokens[Result].Kind <> tkNewline) do Inc(Result);
end;

var PySubExcHook: Boolean = False;   { a program that names sys.excepthook }

{ The names of sys that are in lib/rtl/mimic__pxxsys.py, and those of shutil in
  mimic__pxxarchive.py }
function PySubSplitWord(const m, nm: AnsiString): Boolean;
const OSX =
    ':major:minor:readinto:confstr:WCOREDUMP:WIFCONTINUED:WIFSTOPPED:WSTOPSIG:wait4:wait3:waitid_result:waitid:setuid:setgid:setreuid:' +
    'setregid:setresuid:setresgid:seteuid:setegid:getresuid:getresgid:setgroups:getgrouplist:initgroups:' +
    'setxattr:getxattr:listxattr:removexattr:pipe2:fchdir:chroot:makedev:mknod:closerange:readv:writev:' +
    'preadv:pwritev:posix_fadvise:posix_fallocate:copy_file_range:splice:lockf:fwalk:fpathconf:pathconf:' +
    'memfd_create:eventfd:eventfd_read:eventfd_write:pidfd_open:setns:unshare:timerfd_create:' +
    'timerfd_settime_ns:timerfd_gettime_ns:timerfd_settime:timerfd_gettime:sched_param:' +
    'sched_get_priority_max:sched_get_priority_min:sched_getscheduler:sched_setscheduler:sched_getparam:' +
    'sched_setparam:sched_setaffinity:sched_rr_get_interval:spawnv:spawnve:spawnvp:spawnvpe:spawnl:' +
    'spawnle:spawnlp:spawnlpe:execle:execlpe:posix_spawn:posix_spawnp:posix_openpt:grantpt:unlockpt:' +
    'ptsname:login_tty:forkpty:device_encoding:getcwdb:getenvb:CLD_CONTINUED:CLD_DUMPED:CLD_EXITED:' +
    'CLD_KILLED:CLD_STOPPED:CLD_TRAPPED:CLONE_FILES:CLONE_FS:CLONE_NEWCGROUP:CLONE_NEWIPC:CLONE_NEWNET:' +
    'CLONE_NEWNS:CLONE_NEWPID:CLONE_NEWTIME:CLONE_NEWUSER:CLONE_NEWUTS:CLONE_SIGHAND:CLONE_SYSVSEM:' +
    'CLONE_THREAD:CLONE_VM:EFD_CLOEXEC:EFD_NONBLOCK:EFD_SEMAPHORE:EX_CANTCREAT:EX_NOHOST:EX_NOUSER:' +
    'EX_OSFILE:EX_PROTOCOL:F_LOCK:F_TEST:F_TLOCK:F_ULOCK:MFD_ALLOW_SEALING:MFD_CLOEXEC:MFD_HUGETLB:' +
    'MFD_HUGE_16GB:MFD_HUGE_16MB:MFD_HUGE_1GB:MFD_HUGE_1MB:MFD_HUGE_256MB:MFD_HUGE_2GB:MFD_HUGE_2MB:' +
    'MFD_HUGE_32MB:MFD_HUGE_512KB:MFD_HUGE_512MB:MFD_HUGE_64KB:MFD_HUGE_8MB:MFD_HUGE_MASK:MFD_HUGE_SHIFT:' +
    'O_ASYNC:O_DIRECT:O_FSYNC:O_LARGEFILE:O_NOATIME:O_RSYNC:O_TMPFILE:PIDFD_NONBLOCK:POSIX_FADV_DONTNEED:' +
    'POSIX_FADV_NOREUSE:POSIX_FADV_NORMAL:POSIX_FADV_RANDOM:POSIX_FADV_SEQUENTIAL:POSIX_FADV_WILLNEED:' +
    'POSIX_SPAWN_CLOSE:POSIX_SPAWN_CLOSEFROM:POSIX_SPAWN_DUP2:POSIX_SPAWN_OPEN:P_ALL:P_NOWAIT:P_NOWAITO:' +
    'P_PGID:P_PID:P_PIDFD:P_WAIT:RTLD_DEEPBIND:RTLD_GLOBAL:RTLD_LAZY:RTLD_LOCAL:RTLD_NODELETE:RTLD_NOLOAD:' +
    'RTLD_NOW:RWF_APPEND:RWF_DSYNC:RWF_HIPRI:RWF_NOWAIT:RWF_SYNC:SCHED_BATCH:SCHED_DEADLINE:SCHED_FIFO:' +
    'SCHED_IDLE:SCHED_NORMAL:SCHED_OTHER:SCHED_RESET_ON_FORK:SCHED_RR:SEEK_DATA:SEEK_HOLE:SPLICE_F_MORE:' +
    'SPLICE_F_MOVE:SPLICE_F_NONBLOCK:ST_APPEND:ST_MANDLOCK:ST_NOATIME:ST_NODEV:ST_NODIRATIME:ST_NOEXEC:' +
    'ST_RELATIME:ST_SYNCHRONOUS:ST_WRITE:TFD_CLOEXEC:TFD_NONBLOCK:TFD_TIMER_ABSTIME:' +
    'TFD_TIMER_CANCEL_ON_SET:TMP_MAX:WCONTINUED:WEXITED:WNOWAIT:WSTOPPED:XATTR_CREATE:XATTR_REPLACE:' +
    'XATTR_SIZE_MAX:supports_bytes_environ:confstr_names:pathconf_names:environb:supports_dir_fd:' +
    'supports_effective_ids:supports_fd:supports_follow_symlinks:';
var w: AnsiString;
begin
  Result := False;
  w := ':' + nm + ':';
  if m = 'os' then Result := Pos(w, OSX) > 0
  else if m = 'zipfile' then Result := w = ':Path:'
  else if m = 'time' then Result := Pos(w, ':timezone:altzone:daylight:tzname:tzset:') > 0
  else if m = 'shutil' then
    Result := Pos(w, ':make_archive:unpack_archive:get_archive_formats:get_unpack_formats:register_archive_format:' +
                     'unregister_archive_format:register_unpack_format:unregister_unpack_format:ReadError:' +
                     'RegistryError:') > 0
  else if m = 'sys' then
  Result := (w = ':excepthook:') or (Pos(w, ':intern:getrecursionlimit:setrecursionlimit:getsizeof:getdefaultencoding:getfilesystemencoding:' +
                    'getfilesystemencodeerrors:maxunicode:float_info:int_info:hash_info:thread_info:flags:prefix:') > 0) or
            (Pos(w, ':exec_prefix:base_prefix:base_exec_prefix:platlibdir:abiflags:api_version:float_repr_style:' +
                    'dont_write_bytecode:pycache_prefix:warnoptions:meta_path:path_hooks:path_importer_cache:copyright:') > 0) or
            (Pos(w, ':path:orig_argv:stdlib_module_names:builtin_module_names:getswitchinterval:setswitchinterval:' +
                    'get_int_max_str_digits:set_int_max_str_digits:getrefcount:getallocatedblocks:getunicodeinternedsize:') > 0) or
            (Pos(w, ':is_finalizing:displayhook:__displayhook__:__excepthook__:settrace:setprofile:gettrace:getprofile:addaudithook:' +
                    'audit:exception:') > 0);
end;

function PySubSplitName(const m: AnsiString; k: Integer): Boolean;
begin
  Result := (Tokens[k].Kind = tkIdent) and PySubSplitWord(m, PyLexTokText(k));
  if Result and PyNcIs(k, 'excepthook') then PySubExcHook := True;
end;

{ Is token k a call of os that names dir_fd= and the like? Those have functions
  of their own, kw_NAME of _pxxosx. }
function PySubOsKw(k: Integer): Boolean;
var c, d, j: Integer;
begin
  Result := False;
  if (Tokens[k].Kind <> tkIdent) or (Tokens[k + 1].Kind <> tkLParen) then Exit;
  if Pos(':' + PyLexTokText(k) + ':', ':stat:lstat:access:chmod:chown:mkdir:mkfifo:open:readlink:unlink:remove:' +
         'rmdir:utime:rename:replace:link:symlink:') <= 0 then Exit;
  c := PySubClose(k + 1);
  d := 0;
  for j := k + 2 to c - 2 do
    if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
    else if Tokens[j].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
    else if (d = 0) and (Tokens[j].Kind = tkIdent) and (Tokens[j + 1].Kind = tkAssign) and
            (Tokens[j - 1].Kind in [tkComma, tkLParen]) then
      if Pos(':' + PyLexTokText(j) + ':', ':dir_fd:src_dir_fd:dst_dir_fd:follow_symlinks:effective_ids:') > 0 then Exit(True);
end;

{ `t: tuple = 1, 2` -> `t: tuple = (1, 2)`; without the annotation the
  assignment makes the tuple itself. }
procedure PySubAnnTuples(lo: Integer);
var i, k, d, at, e: Integer; comma: Boolean; b: TPyTokBuf;
begin
  i := lo;
  while i < TokCount - 4 do
  begin
    if (Tokens[i].Kind = tkIdent) and PyNcLineStart(i, lo) then
    begin
      k := i + 1;
      while (Tokens[k].Kind = tkDot) and (Tokens[k + 1].Kind = tkIdent) do Inc(k, 2);
      if Tokens[k].Kind = tkColon then
      begin
        d := 0;
        at := -1;
        comma := False;
        e := k + 1;
        while (e < TokCount - 1) and not ((d = 0) and (Tokens[e].Kind in [tkNewline, tkSemicolon, tkEOF])) do
        begin
          if Tokens[e].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
          else if Tokens[e].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
          else if (d = 0) and (Tokens[e].Kind = tkAssign) and (at < 0) then at := e
          else if (d = 0) and (at >= 0) and PyNcIs(e, 'lambda') and (PyLambdaColon(e) > e) then e := PyLambdaColon(e)
          else if (d = 0) and (at >= 0) and (Tokens[e].Kind = tkComma) then comma := True;
          Inc(e);
        end;
        if comma then
        begin
          PyTbInit(b);
          PyTbAdd(b, tkRParen, '', Tokens[e - 1].Line);
          PyTbInsert(e, b);
          PyTbInit(b);
          PyTbAdd(b, tkLParen, '', Tokens[at].Line);
          PyTbInsert(at + 1, b);
        end;
      end;
    end;
    Inc(i);
  end;
end;

{ `b + ~r`, `-~x`, `2 ** ~n` -> `b + (~r)`: the expression parser takes a `~`
  only where an operand of `|`, `&`, `^` or a shift begins. }
procedure PySubInvert(lo: Integer);
var i, e: Integer; b: TPyTokBuf;
begin
  for i := TokCount - 2 downto lo + 1 do
    if (Tokens[i].Kind = tkLogNot) and (Tokens[i - 1].Kind in [tkPlus, tkMinus, tkStar, tkSlash, tkDiv, tkMod, tkPow]) then
    begin
      e := i + 1;
      while Tokens[e].Kind in [tkLogNot, tkMinus, tkPlus] do Inc(e);
      repeat
        { an atom and what follows it }
        if Tokens[e].Kind in [tkLParen, tkLBrack, tkBegin] then e := PySubClose(e) + 1 else Inc(e);
        while (Tokens[e].Kind in [tkLParen, tkLBrack]) or (Tokens[e].Kind = tkDot) and (Tokens[e + 1].Kind <> tkEOF) do
          if Tokens[e].Kind = tkDot then e := e + 2 else e := PySubClose(e) + 1;
        if not ((Tokens[e].Kind = tkStar) and (Tokens[e + 1].Kind = tkStar)) then Break;
        e := e + 2;
        while Tokens[e].Kind in [tkLogNot, tkMinus, tkPlus] do Inc(e);
      until False;
      PyTbInit(b);
      PyTbAdd(b, tkRParen, '', Tokens[e - 1].Line);
      PyTbInsert(e, b);
      PyTbInit(b);
      PyTbAdd(b, tkLParen, '', Tokens[i].Line);
      PyTbInsert(i, b);
    end;
end;

{ `os.path.basename(p=x)`, `os.getenv(key=x, default=y)`: these are functions of
  the runtime with names of their own; written in order the names say nothing. }
procedure PySubOsNames(lo: Integer);
var i, d, c, j: Integer; w: AnsiString;
begin
  for i := TokCount - 4 downto lo + 3 do
  begin
    if (Tokens[i].Kind <> tkIdent) or (Tokens[i + 1].Kind <> tkLParen) or (Tokens[i + 2].Kind <> tkIdent) or
       (Tokens[i + 3].Kind <> tkAssign) or (Tokens[i - 1].Kind <> tkDot) then Continue;
    w := ':' + PyLexTokText(i + 2) + ':';
    if PyNcIs(i - 2, 'path') and (Tokens[i - 3].Kind = tkDot) and PyNcIs(i - 4, 'os') then
    begin
      if Pos(':' + PyLexTokText(i) + w, ':abspath:path:basename:p:dirname:p:exists:path:expanduser:path:isabs:s:' +
             'isdir:s:isfile:path:split:p:splitext:p:getsize:filename:getmtime:filename:normpath:path:relpath:path:') > 0 then
        RemoveTokens(i + 2, 2);
    end
    else if (Tokens[i - 2].Kind = tkIdent) and (Tokens[i - 3].Kind <> tkDot) and
            (PyNcIs(i, 'open') and PyNcIs(i - 2, 'io') and (w = ':file:') or
             PyNcIs(i, 'literal_eval') and PyNcIs(i - 2, 'ast') and (w = ':node_or_string:') or
             PyNcIs(i, 'fsum') and PyNcIs(i - 2, 'math') and (w = ':seq:') or
             PyNcIs(i - 2, 'hashlib') and (w = ':string:')) then
      RemoveTokens(i + 2, 2)
    else if PyNcIs(i, 'getenv') and PyNcIs(i - 2, 'os') and (w = ':key:') then
    begin
      c := PySubClose(i + 1);
      d := 0;
      for j := i + 4 to c - 3 do
        if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
        else if Tokens[j].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
        else if (d = 0) and (Tokens[j].Kind = tkComma) and PyNcIs(j + 1, 'default') and (Tokens[j + 2].Kind = tkAssign) then
        begin
          RemoveTokens(j + 1, 2);
          Break;
        end;
      RemoveTokens(i + 2, 2);
    end;
  end;
end;

{ `sys.intern(s)`, `from sys import intern, argv`: what the runtime does not have
  itself is taken from the module _pxxsys. So with shutil and _pxxarchive. }
procedure PySubModSplit(lo: Integer; const md, target: AnsiString);
var i, k, e, n, m, at: Integer; names, t: AnsiString; used: Boolean; b: TPyTokBuf;
begin
  names := ':';
  used := False;
  i := lo;
  while i < TokCount - 1 do
  begin
    if (i > lo + 1) and (Tokens[i].Kind = tkUses) and PyNcIs(i - 1, md) and PyNcIs(i - 2, 'from') then
    begin
      if Tokens[i + 1].Kind = tkLParen then
      begin
        { without the parentheses, on one line }
        e := PySubClose(i + 1);
        RemoveTokens(e, 1);
        for k := e - 1 downto i + 2 do
          if (Tokens[k].Kind = tkNewline) or (Tokens[k].Kind = tkComma) and (k = e - 1) then
          begin
            RemoveTokens(k, 1);
            Dec(e);
          end;
        RemoveTokens(i + 1, 1);
      end;
      e := i;
      while (e < TokCount) and (Tokens[e].Kind <> tkNewline) do Inc(e);
      n := 0;
      m := 0;
      t := '';
      for k := i + 1 to e - 1 do
        if (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind in [tkUses, tkLParen, tkComma]) then
        begin
          Inc(m);
          if PySubSplitName(md, k) then
          begin
            Inc(n);
            if t <> '' then t := t + ', ';
            t := t + PyLexTokText(k);
            if PyNcIs(k + 1, 'as') then t := t + ' as ' + PyLexTokText(k + 2);
          end;
        end;
      if (n > 0) and (n = m) then PyNcSetName(i - 1, target)
      else if n > 0 then
      begin
        for k := e - 1 downto i + 1 do
          if (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind in [tkUses, tkLParen, tkComma]) and PySubSplitName(md, k) then
          begin
            m := 1;
            if PyNcIs(k + 1, 'as') then m := 3;
            if Tokens[k + m].Kind = tkComma then RemoveTokens(k, m + 1)
            else RemoveTokens(k - 1, m + 1);
          end;
        PySubSnippet('from ' + target + ' import ' + t + #10, Tokens[i].Line, b);
        PyTbInsert(i - 2, b);
        i := i + b.N;
      end;
    end
    else if (i > lo) and PyNcIs(i, md) and (Tokens[i - 1].Kind in [tkUses, tkComma]) and
            ((Tokens[i + 1].Kind in [tkNewline, tkComma, tkSemicolon]) or PyNcIs(i + 1, 'as')) then
    begin
      k := i;
      while (k > lo) and not (Tokens[k].Kind in [tkUses, tkNewline]) do Dec(k);
      if (Tokens[k].Kind = tkUses) and ((k < lo + 2) or not PyNcIs(k - 2, 'from')) then
        if PyNcIs(i + 1, 'as') then names := names + PyLexTokText(i + 2) + ':'
        else names := names + md + ':';
    end;
    Inc(i);
  end;
  if names = ':' then Exit;
  for i := lo to TokCount - 3 do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkDot) and
       ((i = lo) or (Tokens[i - 1].Kind <> tkDot)) and
       (PySubSplitName(md, i + 2) or (md = 'os') and PySubOsKw(i + 2)) and
       (Pos(':' + PyLexTokText(i) + ':', names) > 0) then
    begin
      if (md = 'os') and PySubOsKw(i + 2) then PyNcSetName(i + 2, 'kw_' + PyLexTokText(i + 2));
      PyNcSetName(i, target);
      used := True;
    end;
  if not used then Exit;
  at := PySubTopLine(lo);
  PySubSnippet('import ' + target + #10, Tokens[at].Line, b);
  PySubInsertTop(at, lo, b);
end;

var PySubOpener: Boolean = False;    { the program works with URL openers }

{ urllib.request is a small Pascal unit that knows urlopen. A file that names
  more of it (build_opener, a handler, urlretrieve(url), context=) takes all of it
  from _pxxopener, with every file read after it. http.client is without
  HTTPSConnection, which brings TLS along: _pxxhttps has both. }
procedure PySubWholeMod(lo: Integer; const pkg, md, target: AnsiString; url: Boolean);
var i, k, at: Integer; w, names, add: AnsiString; want, plain, seen: Boolean; b: TPyTokBuf;

  function Wanted(k: Integer): Boolean;
  var w: AnsiString;
  begin
    Wanted := False;
    if Tokens[k].Kind <> tkIdent then Exit;
    w := PyLexTokText(k);
    if not url then Wanted := w = 'HTTPSConnection'
    else
      Wanted := (Pos(':' + w + ':', ':build_opener:install_opener:OpenerDirector:HTTPPasswordMgr:addinfourl:' +
                      'HTTPPasswordMgrWithDefaultRealm:HTTPPasswordMgrWithPriorAuth:HTTPCookieProcessor:') > 0) or
                (Pos(':' + w + ':', ':HTTPErrorProcessor:urlcleanup:getproxies:' +
                      'proxy_bypass:parse_http_list:parse_keqv_list:') > 0) or
                (Length(w) > 7) and (Copy(w, Length(w) - 6, 7) = 'Handler');
  end;

  function Dotted(k: Integer): Boolean;
  begin
    Dotted := PyNcIs(k, pkg) and (Tokens[k + 1].Kind = tkDot) and PyNcIs(k + 2, md);
  end;

begin
  want := url and PySubOpener;
  seen := False;
  names := ':';
  i := lo;
  while i < TokCount - 3 do
  begin
    if (Tokens[i].Kind = tkUses) and (i >= lo + 2) and PyNcIs(i - 1, pkg) and PyNcIs(i - 2, 'from') then
    begin
      k := i + 1;
      while (k < TokCount - 2) and (Tokens[k].Kind in [tkIdent, tkComma, tkLParen, tkNewline]) and
            ((Tokens[k].Kind <> tkNewline) or (Tokens[i + 1].Kind = tkLParen)) do
      begin
        if PyNcIs(k, md) and not PyNcIs(k - 1, 'as') then
        begin
          seen := True;
          if PyNcIs(k + 1, 'as') then names := names + PyLexTokText(k + 2) + ':'
          else names := names + md + ':';
        end;
        Inc(k);
      end;
    end
    else if Dotted(i) and ((i = lo) or (Tokens[i - 1].Kind <> tkDot)) then
    begin
      if Tokens[i + 3].Kind = tkUses then
      begin
        seen := True;
        k := i + 4;
        while (k < TokCount - 1) and (Tokens[k].Kind in [tkIdent, tkComma, tkLParen, tkNewline]) and
              ((Tokens[k].Kind <> tkNewline) or (Tokens[i + 4].Kind = tkLParen)) do
        begin
          if Wanted(k) then want := True;
          Inc(k);
        end;
      end
      else if (Tokens[i + 3].Kind = tkDot) and Wanted(i + 4) then want := True
      else if (i > lo) and (Tokens[i - 1].Kind in [tkUses, tkComma]) then
      begin
        k := i;
        while (k > lo) and not (Tokens[k].Kind in [tkUses, tkNewline]) do Dec(k);
        if Tokens[k].Kind = tkUses then
        begin
          seen := True;
          if PyNcIs(i + 3, 'as') then names := names + PyLexTokText(i + 4) + ':';
        end;
      end;
    end
    else if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkDot) and Wanted(i + 2) and
            ((i = lo) or (Tokens[i - 1].Kind <> tkDot)) and
            (Pos(':' + PyLexTokText(i) + ':', names) > 0) then
      want := True;
    Inc(i);
  end;
  if not seen then Exit;
  if url and not want then
    for i := lo + 1 to TokCount - 2 do
      if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkAssign) and
         (Tokens[i - 1].Kind in [tkComma, tkLParen]) and PyNcIs(i, 'context') then
        want := True
      { without a file name it makes one, and data= is a request }
      else if (Tokens[i + 1].Kind = tkLParen) and PyNcIs(i, 'urlretrieve') then
        if (PySubExprEnd(i + 2) >= PySubClose(i + 1)) then want := True
        else
          for k := i + 2 to PySubClose(i + 1) do
            if PyNcIs(k, 'data') and (Tokens[k + 1].Kind = tkAssign) then want := True;
  if not want then Exit;
  if url then PySubOpener := True;
  plain := False;
  add := '';
  i := lo;
  while i < TokCount - 3 do
  begin
    if Dotted(i) and ((i = lo) or (Tokens[i - 1].Kind <> tkDot)) then
    begin
      if (i > lo) and (Tokens[i - 1].Kind in [tkUses, tkComma]) and not PyNcIs(i + 3, 'as') then plain := True;
      RemoveTokens(i + 1, 2);
      PyNcSetName(i, target);
    end
    else if (Tokens[i].Kind = tkUses) and (i >= lo + 2) and PyNcIs(i - 1, pkg) and PyNcIs(i - 2, 'from') then
    begin
      k := i + 1;
      while (k < TokCount - 2) and (Tokens[k].Kind in [tkIdent, tkComma, tkLParen, tkNewline]) and
            ((Tokens[k].Kind <> tkNewline) or (Tokens[i + 1].Kind = tkLParen)) do
      begin
        if PyNcIs(k, md) and not PyNcIs(k - 1, 'as') then
        begin
          at := 1;
          w := md;
          if PyNcIs(k + 1, 'as') then
          begin
            at := 3;
            w := PyLexTokText(k + 2);
          end;
          PySubSnippet('import ' + target + ' as ' + w + #10, Tokens[i].Line, b);
          if Tokens[k + at].Kind = tkComma then RemoveTokens(k, at + 1)
          else if Tokens[k - 1].Kind = tkComma then RemoveTokens(k - 1, at + 1)
          else
          begin
            { the only name: `import target as w` stands in its place }
            RemoveTokens(i - 2, k + at - i + 2);
            while (b.N > 0) and (b.T[b.N - 1].Kind in [tkNewline, tkEOF]) do Dec(b.N);
          end;
          PyTbInsert(i - 2, b);
          i := i + b.N;
          Break;
        end;
        Inc(k);
      end;
    end;
    Inc(i);
  end;
  if plain then
  begin
    add := 'import ' + target + #10;
    if url then add := 'import ' + target + ', urllib.error, urllib.parse' + #10;
    at := PySubTopLine(lo);
    PySubSnippet(add, Tokens[at].Line, b);
    PySubInsertTop(at, lo, b);
  end;
end;

var
  PyMvText: AnsiString;       { the source of the module that is looked at }
  PyMvPas: Boolean;           { ...a Pascal unit of the library }
  PyMvOwn: Boolean;           { ...a file of the program or of a package, no shim }

function PySubFindModule(const path: AnsiString; level: Integer): Boolean; forward;

{ A module without the TLS client, for a file that names what needs it (the
  class cls, or the method meth): its variant with TLS. cls may be more names,
  as in ':A:B:'. }
procedure PySubTlsMod(lo: Integer; const md, target, cls, meth: AnsiString);
var i, k: Integer; want: Boolean; b: TPyTokBuf;
begin
  want := False;
  for i := lo + 1 to TokCount - 2 do
    if (Tokens[i].Kind = tkIdent) and not (Tokens[i - 1].Kind in [tkFunction, tkClass]) and not PyNcIs(i - 1, 'class') and
       (PyNcIs(i, meth) and (Tokens[i - 1].Kind = tkDot) or PyNcIs(i, cls) or
         (cls[1] = ':') and (Tokens[i].Kind = tkIdent) and (Pos(':' + PyLexTokText(i) + ':', cls) > 0) and
         ((Tokens[i - 1].Kind <> tkNewline) or (Tokens[i + 1].Kind <> tkAssign))) then want := True;
  if not want then Exit;
  if PySubFindModule(md, 0) and PyMvOwn then Exit;
  for i := TokCount - 2 downto lo + 1 do
    if PyNcIs(i, md) and (Tokens[i + 1].Kind <> tkDot) and not PyNcIs(i + 2, 'dbapi2') then
      if PyNcIs(i - 1, 'from') then PyNcSetName(i, target)
      else if Tokens[i - 1].Kind in [tkUses, tkComma] then
      begin
        k := i;
        while (k > lo) and not (Tokens[k].Kind in [tkUses, tkNewline]) do Dec(k);
        if Tokens[k].Kind <> tkUses then Continue;
        PyNcSetName(i, target);
        if PyNcIs(i + 1, 'as') then Continue;
        PyTbInit(b);
        PyTbAdd(b, tkIdent, 'as', Tokens[i].Line);
        PyTbAdd(b, tkIdent, md, Tokens[i].Line);
        PyTbInsert(i + 1, b);
      end;
end;

{ `log.info(..)` is `_pxxlogm._at(file, line, def, log, level).info(..)`: where a
  record comes from, which logging of CPython reads off the stack. For what is
  called logging, or has `log` in its name. }
procedure PySubLogPlaces(lo: Integer);
var i, s, k, lev, d, line: Integer; w, nm, args: AnsiString; done: Boolean; b: TPyTokBuf;
begin
  done := False;
  for i := TokCount - 3 downto lo + 1 do
  begin
    if (Tokens[i].Kind <> tkIdent) or (Tokens[i - 1].Kind <> tkDot) or (Tokens[i + 1].Kind <> tkLParen) then Continue;
    w := PyLexTokText(i);
    lev := -1;
    if w = 'debug' then lev := 10
    else if w = 'info' then lev := 20
    else if w = 'warning' then lev := 30
    else if (w = 'error') or (w = 'exception') then lev := 40
    else if (w = 'critical') or (w = 'fatal') then lev := 50
    else if w = 'log' then lev := 0;
    if lev < 0 then Continue;
    { the receiver: names with dots, or getLogger(..) }
    s := i - 2;
    if (s > lo) and (Tokens[s].Kind = tkRParen) then
    begin
      k := s;
      d := 0;
      repeat
        if Tokens[k].Kind = tkRParen then Inc(d) else if Tokens[k].Kind = tkLParen then Dec(d);
        Dec(k);
      until (d = 0) or (k <= lo);
      if not PyNcIs(k, 'getLogger') then Continue;
      s := k;
    end
    else
    begin
      if (s < lo) or (Tokens[s].Kind <> tkIdent) then Continue;
      nm := LowerCase(PyLexTokText(s));
      if Pos('log', nm) = 0 then Continue;
      if (Pos('login', nm) > 0) or (Pos('dialog', nm) > 0) or (Pos('catalog', nm) > 0) then Continue;
    end;
    while (s - 2 >= lo) and (Tokens[s - 1].Kind = tkDot) and (Tokens[s - 2].Kind = tkIdent) do s := s - 2;
    if s > 0 then
      if (Tokens[s - 1].Kind in [tkDot, tkAt]) then Continue;
    d := PySubDefOf(i, lo);
    if d >= 0 then nm := PyLexTokText(d + 1) else nm := '<module>';
    line := Tokens[s].Line;
    args := PasSrcOfTok(s);
    if args = '' then args := DbgSrcName;
    PyTbInit(b);
    PyTbAdd(b, tkIdent, '_pxxlogm', line);
    PyTbAdd(b, tkDot, '', line);
    PyTbAdd(b, tkIdent, '_at', line);
    PyTbAdd(b, tkLParen, '', line);
    PyTbAdd(b, tkString, args, line);
    PyTbAdd(b, tkComma, '', line);
    PyTbInt(b, line, line);
    PyTbAdd(b, tkComma, '', line);
    PyTbAdd(b, tkString, nm, line);
    PyTbAdd(b, tkComma, '', line);
    PyTbInt(b, lev, line);
    PyTbAdd(b, tkComma, '', line);
    k := i - 1 - s;
    if (k = 1) and PyNcIs(s, 'logging') then
    begin
      PyTbAdd(b, tkNil, '', line);
      PyTbAdd(b, tkRParen, '', line);
      RemoveTokens(s, 1);
      PyTbInsert(s, b);
    end
    else
    begin
      PyTbInsert(s, b);
      PyTbInit(b);
      PyTbAdd(b, tkRParen, '', line);
      k := s + 12;
      while not ((Tokens[k].Kind = tkDot) and PyNcIs(k + 1, w) and (Tokens[k + 2].Kind = tkLParen)) do Inc(k);
      PyTbInsert(k, b);
    end;
    done := True;
  end;
  if not done then Exit;
  PySubSnippet('import logging as _pxxlogm', Tokens[lo].Line, b);
  PySubInsertTop(PySubImportSpot(lo), lo, b);
end;

{ `"class": "pkg.mod.X"` and `"()": ...` for logging.config: `_late("pkg.mod.X",
  lambda: m.X)`, still the text, and the class can be found when it is asked. }
procedure PySubLogNames(lo: Integer);
var i, p, k, n: Integer; w, md, cls, imps: AnsiString; ok: Boolean; b: TPyTokBuf;
begin
  ok := False;
  for i := lo + 3 to TokCount - 2 do
    if PyNcIs(i, 'config') and (Tokens[i - 1].Kind in [tkDot, tkUses]) and PyNcIs(i - 2, 'logging') then ok := True;
  if not ok then Exit;
  imps := '';
  n := 0;
  for i := TokCount - 3 downto lo + 2 do
  begin
    if (Tokens[i].Kind <> tkString) or (Tokens[i - 1].Kind <> tkColon) or (Tokens[i - 2].Kind <> tkString) then Continue;
    w := GetTokenStr(i - 2);
    if (w <> 'class') and (w <> '()') then Continue;
    w := GetTokenStr(i);
    if Copy(w, 1, 6) = 'ext://' then w := Copy(w, 7, Length(w));
    if Copy(w, 1, 8) = 'logging.' then Continue;
    p := 0;
    ok := w <> '';
    for k := 1 to Length(w) do
      if w[k] = '.' then p := k
      else if not (w[k] in ['A'..'Z', 'a'..'z', '0'..'9', '_']) then ok := False;
    if not ok or (p < 2) or (p = Length(w)) then Continue;
    md := Copy(w, 1, p - 1);
    cls := Copy(w, p + 1, Length(w));
    if md <> '__main__' then
    begin
      Inc(n);
      imps := imps + 'import ' + md + ' as _pxxlc' + PyIntLiteralText(n) + #10;
      cls := '_pxxlc' + PyIntLiteralText(n) + '.' + cls;
    end;
    PySubSnippet('_pxxlclate("' + w + '", lambda: ' + cls + ')', Tokens[i].Line, b);
    while b.T[b.N - 1].Kind <> tkRParen do Dec(b.N);
    RemoveTokens(i, 1);
    PyTbInsert(i, b);
    ok := True;
    if Pos('_pxxlclate', imps) = 0 then imps := 'from logging.config import _late as _pxxlclate' + #10 + imps;
  end;
  if imps = '' then Exit;
  PySubSnippet(imps, Tokens[lo].Line, b);
  PySubInsertTop(PySubImportSpot(lo), lo, b);
end;

{ What some handlers of logging.handlers work with, brought along by a file that
  names them, also in the text of a configuration: a thread for QueueListener
  (that needs a build with --threadsafe), smtplib, http.client. }
procedure PySubLogHandlers(lo: Integer);
const NAMES: array[0..2] of AnsiString = ('QueueListener', 'SMTPHandler', 'HTTPHandler');
      MODS: array[0..2] of AnsiString = ('threading as _pxxqthreads', '_pxxlogmail', '_pxxloghttp');
var i, n, p: Integer; hit, about: Boolean; w: AnsiString; b: TPyTokBuf;
begin
  about := False;
  for i := lo + 1 to TokCount - 2 do
    if PyNcIs(i, 'logging') then about := True
    else if PyNcIs(i, '_pxxlogown') then Exit;      { those modules themselves }
  if not about then Exit;
  { the program's own logging.py }
  if PySubFindModule('logging', 0) and PyMvOwn then Exit;
  PySubLogNames(lo);
  PySubLogPlaces(lo);
  for n := 0 to 2 do
  begin
    hit := False;
    for i := lo + 1 to TokCount - 2 do
      if not hit then
        if Tokens[i].Kind = tkIdent then
          hit := PyNcIs(i, NAMES[n]) and (Tokens[i - 1].Kind in [tkDot, tkComma, tkUses, tkLParen])
        else if Tokens[i].Kind = tkString then
        begin
          w := GetTokenStr(i);
          p := Pos('handlers.' + NAMES[n], w);
          hit := p > 0;
        end;
    if not hit then Continue;
    if n = 0 then
      if PySubImports(lo, 'threading', 'Thread') then Continue;
    PySubSnippet('import ' + MODS[n], Tokens[lo].Line, b);
    PySubInsertTop(PySubImportSpot(lo), lo, b);
  end;
end;

{ `import builtins [as b]`: `b.print` is print, the import goes. In a module that
  has a print of its own it is _pxxbuiltins.b_print, which calls the builtin.
  `builtins._ = f` at the top level is `_ = f`, for this module only. }
procedure PySubBuiltinsMod(lo: Integer);
const WRAPPED = ':print:open:input:len:repr:hash:abs:round:pow:divmod:sum:sorted:min:max:any:all:iter:reversed:' +
                'enumerate:zip:map:filter:id:chr:ord:hex:oct:bin:ascii:format:callable:';
var i, k, e, at: Integer; names, own, w: AnsiString; used, only: Boolean; b: TPyTokBuf;
begin
  names := ':';
  i := lo;
  while i < TokCount - 1 do
  begin
    if (Tokens[i].Kind = tkUses) and PyNcLineStart(i, lo) then
    begin
      e := i;
      while (e < TokCount) and not (Tokens[e].Kind in [tkNewline, tkSemicolon]) do Inc(e);
      k := e - 1;
      while k > i do
      begin
        if PyNcIs(k, 'builtins') and (Tokens[k - 1].Kind in [tkUses, tkComma]) and (Tokens[k + 1].Kind <> tkDot) then
        begin
          only := False;
          at := k + 1;
          if PyNcIs(k + 1, 'as') then
          begin
            names := names + PyLexTokText(k + 2) + ':';
            at := k + 3;
          end
          else names := names + 'builtins:';
          if Tokens[at].Kind = tkComma then RemoveTokens(k, at + 1 - k)
          else if Tokens[k - 1].Kind = tkComma then RemoveTokens(k - 1, at + 1 - k)
          else only := True;
          if only then
          begin
            RemoveTokens(k - 1, at + 1 - k);
            PyTbInit(b);
            PyTbAdd(b, tkIdent, 'pass', Tokens[i].Line);
            PyTbInsert(i, b);
            Break;
          end;
          e := i;
          while (e < TokCount) and not (Tokens[e].Kind in [tkNewline, tkSemicolon]) do Inc(e);
          k := e;
        end;
        Dec(k);
      end;
    end
    else if (i > lo + 1) and (Tokens[i].Kind = tkUses) and PyNcIs(i - 1, 'builtins') and PyNcIs(i - 2, 'from') then
    begin
      { from builtins import print, open as o:  o = open }
      w := '';
      k := i + 1;
      while (k < TokCount) and (Tokens[k].Kind <> tkNewline) do
      begin
        if (Tokens[k].Kind = tkIdent) and PyNcIs(k + 1, 'as') then
        begin
          if w <> '' then w := w + '; ';
          w := w + PyLexTokText(k + 2) + ' = ' + PyLexTokText(k);
          k := k + 2;
        end;
        Inc(k);
      end;
      if w = '' then w := 'pass';
      PySubSnippet(w + #10, Tokens[i].Line, b);
      while (b.N > 0) and (b.T[b.N - 1].Kind in [tkNewline, tkEOF]) do Dec(b.N);
      RemoveTokens(i - 2, k - i + 2);
      PyTbInsert(i - 2, b);
    end;
    Inc(i);
  end;
  if names = ':' then Exit;
  own := ':';
  for i := lo to TokCount - 2 do
    if (Tokens[i].Kind = tkIdent) and ((i = lo) or (Tokens[i - 1].Kind <> tkDot)) and
       ((Tokens[i + 1].Kind = tkAssign) and PyNcLineStart(i, lo) or
        (i > lo) and (Tokens[i - 1].Kind in [tkFunction, tkClass])) then
      own := own + PyLexTokText(i) + ':';
  used := False;
  for i := TokCount - 3 downto lo do
  begin
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkDot) and
       ((i = lo) or (Tokens[i - 1].Kind <> tkDot)) and (Pos(':' + PyLexTokText(i) + ':', names) > 0) then
    begin
      w := ':' + PyLexTokText(i + 2) + ':';
      if (Pos(w, own) > 0) and (Pos(w, WRAPPED) > 0) and (Tokens[i + 3].Kind <> tkAssign) then
      begin
        PyNcSetName(i, '_pxxbuiltins');
        PyNcSetName(i + 2, 'b_' + Copy(w, 2, Length(w) - 2));
        used := True;
      end
      else RemoveTokens(i, 2);
    end
    { getattr(builtins, "print") }
    else if PyNcIs(i, 'getattr') and (Tokens[i + 1].Kind = tkLParen) and (Tokens[i + 2].Kind = tkIdent) and
            (Pos(':' + PyLexTokText(i + 2) + ':', names) > 0) and (Tokens[i + 3].Kind = tkComma) and
            (Tokens[i + 4].Kind = tkString) and (Tokens[i + 5].Kind = tkRParen) then
    begin
      w := GetTokenStr(i + 4);
      RemoveTokens(i + 1, 5);
      PyNcSetName(i, w);
    end;
  end;
  if not used then Exit;
  at := PySubTopLine(lo);
  PySubSnippet('import _pxxbuiltins' + #10, Tokens[at].Line, b);
  PySubInsertTop(at, lo, b);
end;

{ Is there a module of this name, beside the source or in the library? }
function PySubModuleThere(const nm: AnsiString): Boolean;
var w, t: AnsiString; e: Integer;
begin
  w := LowerCase(nm);
  t := '';
  for e := 1 to Length(w) do if w[e] = '.' then t := t + '/' else t := t + w[e];
  Result := PySourceExists(CurUnitDir + t + '.py') or PySourceExists(CurUnitDir + t + '/__init__.py');
  if Result then Exit;
  t := w;
  for e := 1 to Length(t) do if t[e] = '.' then t[e] := '_';
  Result := PyNameOfALibModule(t) or (Pos(':' + w + ':', ':sys:os:math:time:builtins:collections:itertools:re:') > 0);
end;

{ `m = importlib.import_module("a.b")` is `import a.b as m`, and
  `importlib.util.find_spec("json")` a spec or None by what is there now. }
procedure PySubImportlib(lo: Integer);
var i, e, p: Integer; w, t, tops: AnsiString; b: TPyTokBuf; path: Boolean;
begin
  tops := '';
  { "punycode" and "idna" are written in codecs }
  for i := TokCount - 4 downto lo + 1 do
    if (Tokens[i].Kind = tkString) and (Tokens[i - 1].Kind in [tkLParen, tkComma]) and (tops = '') then
    begin
      w := LowerCase(GetTokenStr(i));
      if (w = 'punycode') or (w = 'idna') then tops := 'import codecs as _pxxcodecs' + #10;
    end;
  { `__import__("a", None, None, fromlist=["x"])`: the rest says nothing, but for
    a dotted name, of which it is the module itself that is wanted }
  for i := TokCount - 6 downto lo + 1 do
    if PyNcIs(i, '__import__') and (Tokens[i + 1].Kind = tkLParen) and (Tokens[i + 2].Kind = tkString) and
       (Tokens[i + 3].Kind = tkComma) then
    begin
      e := PySubClose(i + 1);
      if e < 0 then Continue;
      if (Pos('.', GetTokenStr(i + 2)) > 0) and (PySubTop(i + 2, e, tkIdent, 'fromlist') < 0) then Continue;
      RemoveTokens(i + 3, e - i - 3);
      if Pos('.', GetTokenStr(i + 2)) > 0 then
      begin
        PyNcSetName(i, '_pxximpm');
        if Pos('_pxximpm', tops) = 0 then tops := tops + 'from importlib import import_module as _pxximpm' + #10;
      end;
    end;
  { `__import__(name)`: importlib's }
  for i := TokCount - 4 downto lo + 1 do
    if PyNcIs(i, '__import__') and (Tokens[i + 1].Kind = tkLParen) and not (Tokens[i - 1].Kind in [tkDot, tkFunction]) then
    begin
      if Tokens[i + 2].Kind = tkString then
        if PySubModuleThere(GetTokenStr(i + 2)) then Continue;
      PyNcSetName(i, '_pxximpm');
      if Pos('_pxximpm', tops) = 0 then tops := tops + 'from importlib import import_module as _pxximpm' + #10;
    end;
  if tops <> '' then
  begin
    i := PySubTopLine(lo);
    PySubSnippet(tops, Tokens[i].Line, b);
    PySubInsertTop(i, lo, b);
  end;
  { `__import__("json").dumps(..)`: the module, imported at the top }
  tops := '';
  i := lo + 1;
  if i < 0 then i := 0;
  while i < TokCount - 4 do
  begin
    if (PyNcIs(i, '__import__') or
        PyNcIs(i, 'import_module') and (i > lo + 2) and PyNcIs(i - 2, 'importlib') and
        (Tokens[i + 4].Kind = tkDot)) and
       (Tokens[i + 1].Kind = tkLParen) and (Tokens[i + 2].Kind = tkString) and (Tokens[i + 3].Kind = tkRParen) then
    begin
      w := GetTokenStr(i + 2);
      path := (w <> '') and not (w[1] in ['0'..'9']);
      for e := 1 to Length(w) do
        if not (w[e] in ['a'..'z', 'A'..'Z', '0'..'9', '_']) then path := False;
      { `__import__("a.b").b.x`: a.b, b being what the name ends in }
      e := Pos('.', w);
      if (e > 0) and PyNcIs(i, '__import__') and (Tokens[i + 4].Kind = tkDot) and PyNcIs(i + 5, Copy(w, e + 1, Length(w))) then
      begin
        t := 'import ' + w + ' as _pxximp_' + Copy(w, 1, e - 1) + '_' + Copy(w, e + 1, Length(w)) + #10;
        if Pos(t, tops) = 0 then tops := tops + t;
        RemoveTokens(i + 1, 5);
        PyNcSetName(i, '_pxximp_' + Copy(w, 1, e - 1) + '_' + Copy(w, e + 1, Length(w)));
        path := False;
      end;
      { `m = __import__("json")` is below }
      if path and (i > 1) and (Tokens[i - 1].Kind = tkAssign) and (Tokens[i + 4].Kind in [tkNewline, tkSemicolon]) then
        if PyNcLineStart(i - 2, lo) then
        begin
          PyNcSetName(i, 'import_module');
          path := False;
        end;
      if path then
      begin
        t := 'import ' + w + ' as _pxximp_' + w + #10;
        if Pos(t, tops) = 0 then tops := tops + t;
        RemoveTokens(i + 1, 3);
        PyNcSetName(i, '_pxximp_' + w);
        if i > 0 then if Tokens[i - 1].Kind = tkDot then RemoveTokens(i - 2, 2);
      end;
    end;
    Inc(i);
  end;
  if tops <> '' then
  begin
    i := PySubTopLine(lo);
    PySubSnippet(tops, Tokens[i].Line, b);
    PySubInsertTop(i, lo, b);
  end;
  i := lo;
  while i < TokCount - 5 do
  begin
    if PyNcIs(i, 'import_module') and (Tokens[i + 1].Kind = tkLParen) and (Tokens[i + 2].Kind = tkString) and
       (Tokens[i + 3].Kind = tkRParen) and (Tokens[i + 4].Kind in [tkNewline, tkSemicolon]) then
    begin
      p := i;
      if (i > lo + 2) and (Tokens[i - 1].Kind = tkDot) and PyNcIs(i - 2, 'importlib') then p := i - 2;
      w := GetTokenStr(i + 2);
      if (p > lo + 1) and (Tokens[p - 1].Kind = tkAssign) and (Tokens[p - 2].Kind = tkIdent) and
         PyNcLineStart(p - 2, lo) and (w <> '') and (w[1] <> '.') then
      begin
        t := 'import ' + w + ' as ' + PyLexTokText(p - 2);
        PySubSnippet(t + #10, Tokens[i].Line, b);
        while (b.N > 0) and (b.T[b.N - 1].Kind in [tkNewline, tkEOF]) do Dec(b.N);
        RemoveTokens(p - 2, i + 4 - (p - 2));
        PyTbInsert(p - 2, b);
        i := p - 2 + b.N;
      end;
    end
    else if PyNcIs(i, 'find_spec') and (Tokens[i + 1].Kind = tkLParen) and (Tokens[i + 2].Kind = tkString) and
            (Tokens[i + 3].Kind = tkRParen) then
    begin
      path := PySubModuleThere(GetTokenStr(i + 2));
      if path then PyNcSetName(i, '_pxx_found');
    end;
    Inc(i);
  end;
end;

{ `open(p if p else q)`, `getattr(o, a or b)`: the builtins with a parse of their
  own read an argument as a comparison at most, so one that is more gets
  parentheses. }
procedure PySubArgParens(lo: Integer);
const NAMES = ':open:isinstance:issubclass:getattr:hasattr:setattr:delattr:exec:eval:';
var i, a, k, z, d: Integer; wide: Boolean; b: TPyTokBuf;

  procedure Close(at: Integer);
  begin
    if wide and (at > a) then
    begin
      PyTbInit(b);
      PyTbAdd(b, tkRParen, ')', Tokens[i].Line);
      PyTbInsert(at, b);
      PyTbInit(b);
      PyTbAdd(b, tkLParen, '(', Tokens[i].Line);
      PyTbInsert(a, b);
      k := k + 2;
      z := z + 2;
    end;
    wide := False;
  end;

begin
  i := lo;
  while i < TokCount - 3 do
  begin
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkLParen) and (Tokens[i].SLen in [4..10]) and
       ((i = lo) or not (Tokens[i - 1].Kind in [tkDot, tkFunction, tkClass])) and
       (Pos(':' + PyLexTokText(i) + ':', NAMES) > 0) then
    begin
      z := PySubClose(i + 1);
      a := i + 2;
      wide := False;
      d := 0;
      k := a;
      while k < z do
      begin
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
        else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
        else if d = 0 then
        begin
          if Tokens[k].Kind = tkComma then
          begin
            Close(k);
            a := k + 1;
          end
          else if (Tokens[k].Kind = tkAssign) and (k = a + 1) then a := k + 1
          { a lambda's body and a generator's `if` are inside them already }
          else if PyNcIs(k, 'lambda') or (Tokens[k].Kind = tkFor) then
          begin
            wide := False;
            Break;
          end
          else if (Tokens[k].Kind in [tkIf, tkOr, tkAnd, tkNot, tkIn, tkShl, tkShr]) or PyNcIs(k, 'is') then wide := True;
        end;
        Inc(k);
      end;
      if k >= z then Close(z);
    end;
    Inc(i);
  end;
end;

{ A module that casts a memoryview, or takes one of an array: the views of
  lib/rtl/mimic__pxxview.py }
procedure PySubViews(lo: Integer);
var i, at: Integer; view, more: Boolean; b: TPyTokBuf;
begin
  view := False;
  more := False;
  for i := lo + 1 to TokCount - 2 do
    if Tokens[i].Kind = tkIdent then
      if PyNcIs(i, 'memoryview') then view := True
      else if PyNcIs(i, 'cast') and (Tokens[i - 1].Kind = tkDot) or
              PyNcIs(i, 'array') and (Tokens[i - 1].Kind in [tkUses, tkComma]) then more := True;
  if not (view and more) then Exit;
  at := PySubTopLine(lo);
  PySubSnippet('import _pxxview' + #10, Tokens[at].Line, b);
  PySubInsertTop(at, lo, b);
end;

{ Is one of the bases of the class at c an enumeration's? }
function PySubEnumBase(c, lo, deep: Integer): Boolean;
var k, z, j: Integer; w: AnsiString;
begin
  Result := False;
  if (Tokens[c + 2].Kind <> tkLParen) or (deep > 8) then Exit;
  z := PySubClose(c + 2);
  for k := c + 3 to z - 1 do
    if Tokens[k].Kind = tkIdent then
    begin
      w := PyLexTokText(k);
      if (Length(w) >= 4) and ((Copy(w, Length(w) - 3, 4) = 'Enum') or (Copy(w, Length(w) - 3, 4) = 'Flag')) then Result := True
      else
        for j := lo to c - 1 do
          if (Tokens[j].Kind = tkClass) and PyNcIs(j + 1, w) and PyNcLineStart(j, lo) and PySubEnumBase(j, lo, deep + 1) then
            Result := True;
      if Result then Exit;
    end;
end;

function PySubFindModule(const path: AnsiString; level: Integer): Boolean; forward;
function PyNcOpenOf(i: Integer): Integer; forward;
function PySubBasesIn(const t, nm: AnsiString; var bases: AnsiString): Boolean; forward;

const PY_EXC_BASES = ':BaseException:Exception:ArithmeticError:AssertionError:AttributeError:BufferError:' +
  'EOFError:FloatingPointError:ImportError:IndexError:KeyError:KeyboardInterrupt:LookupError:MemoryError:' +
  'ModuleNotFoundError:NameError:NotImplementedError:OSError:IOError:OverflowError:RecursionError:' +
  'ReferenceError:RuntimeError:StopIteration:SyntaxError:SystemError:SystemExit:TimeoutError:TypeError:' +
  'ValueError:ZeroDivisionError:ConnectionError:FileExistsError:FileNotFoundError:PermissionError:' +
  'Warning:UserWarning:DeprecationWarning:RuntimeWarning:FutureWarning:';

var PyExcNames: AnsiString;   { `:A:B:`, classes over an exception }

procedure PySubPlainInit;
begin
  if PyExcNames = '' then PyExcNames := PY_EXC_BASES;
  if PyPlainNames = '' then begin PyPlainNames := ':object:tzinfo:_pxxstr:_pxxint:_pxxfloat:_pxxvalue:'; PyNewNames := ':'; end;
end;

{ Where a from-import above token i has the name w from }
function PySubFromOf(var w: AnsiString; i, lo: Integer; var path: AnsiString; var level: Integer): Boolean;
{ ...and its name there, for `import R as w` }
var k, z: Integer;
begin
  Result := False;
  for k := lo + 1 to i - 1 do
    if PyNcIs(k, w) and (Tokens[k - 1].Kind in [tkUses, tkComma, tkLParen, tkNewline]) and not PyNcIs(k + 1, 'as') or
       PyNcIs(k, w) and PyNcIs(k - 1, 'as') and (Tokens[k - 2].Kind = tkIdent) then
    begin
      z := PyNcLineOf(k);
      if not PyNcIs(z, 'from') then Continue;
      if PyNcIs(k - 1, 'as') then w := PyLexTokText(k - 2);
      Inc(z);
      path := '';
      level := 0;
      while Tokens[z].Kind = tkDot do begin Inc(z); Inc(level); end;
      while (Tokens[z].Kind in [tkIdent, tkDot]) and (z < k) do
      begin
        if Tokens[z].Kind = tkDot then path := path + '/' else path := path + PyLexTokText(z);
        Inc(z);
      end;
      Result := True;
      Exit;
    end;
end;

{ Is the imported class w one over str, int or float? The main file is lexed
  before its modules: their text says it. }
function PySubExtValue(w: AnsiString; i, lo: Integer): Boolean;
var path, t, todo, bases, h: AnsiString; level, p, n: Integer;
begin
  Result := False;
  if not PySubFromOf(w, i, lo, path, level) then Exit;
  if not PySubFindModule(path, level) or PyMvPas or not PyMvOwn then Exit;
  t := PyMvText;
  if Pos('class ' + w, t) = 0 then Exit;
  todo := w + ':';
  n := 0;
  while (todo <> '') and (n < 40) do
  begin
    Inc(n);
    p := Pos(':', todo);
    h := Copy(todo, 1, p - 1);
    todo := Copy(todo, p + 1, Length(todo));
    if (Pos('Enum', h) > 0) or (Pos('Flag', h) > 0) then begin Result := False; Exit; end;
    if (h = 'str') or (h = 'int') or (h = 'float') then Result := True
    else if PySubBasesIn(t, h, bases) then todo := todo + Copy(bases, 2, Length(bases));
  end;
end;

{ `class T(str)`, int and float too: the base is a class of _pxxvalue. An
  instance stays untyped, so that every place that takes the plain type takes it. }
procedure PySubValues(lo: Integer);
var i, k, z, e, at: Integer; w, mine, base, nm: AnsiString; b: TPyTokBuf;
begin
  if PyValueNames = '' then PyValueNames := ':';
  mine := '';
  i := lo;
  while i < TokCount - 5 do
  begin
    if (Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkLParen) and
       PyNcLineStart(i, lo) then
    begin
      z := PySubClose(i + 2);
      nm := PyLexTokText(i + 1);
      base := '';
      for k := i + 3 to z - 1 do
        if (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind in [tkLParen, tkComma]) and
           (Tokens[k + 1].Kind in [tkRParen, tkComma]) then
        begin
          w := PyLexTokText(k);
          if ((w = 'str') or (w = 'int') or (w = 'float')) and (base = '') and not PySubEnumBase(i, lo, 0) then
          begin
            base := w;
            PyNcSetName(k, '_pxx' + w);
            if Pos('_pxx' + w, mine) = 0 then
              if mine = '' then mine := '_pxx' + w else mine := mine + ', _pxx' + w;
          end
          else if Pos(':' + w + ':', PyValueNames) > 0 then base := w
          else if (base = '') and PySubExtValue(w, i, lo) then
          begin
            base := w;
            PyValueNames := PyValueNames + w + ':';
            PySubPlainInit;
            PyPlainNames := PyPlainNames + w + ':';
            PyNewNames := PyNewNames + w + ':';
          end;
        end;
      if base <> '' then
      begin
        PyValueNames := PyValueNames + nm + ':';
        e := PyNcEnd(i);
        for k := PySubBody(i) to e - 5 do
        begin
          { `str.upper(self)`, `str.__new__(cls, x)` }
          if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkDot) and (Tokens[k + 3].Kind = tkLParen) and
             (Tokens[k - 1].Kind <> tkDot) and (PyNcIs(k, 'str') or PyNcIs(k, 'int') or PyNcIs(k, 'float')) and
             (PyNcIs(k + 4, 'self') or PyNcIs(k + 2, '__new__')) then
          begin
            w := PyLexTokText(k);
            PyNcSetName(k, '_pxx' + w);
            if Pos('_pxx' + w, mine) = 0 then
              if mine = '' then mine := '_pxx' + w else mine := mine + ', _pxx' + w;
          end;
        end;
        { `f(self)`: untyped, like an instance anywhere else }
        k := e - 1;
        while k > PySubBody(i) do
        begin
          if PyNcIs(k, 'self') and (Tokens[k - 1].Kind in [tkLParen, tkComma]) and
             (Tokens[k + 1].Kind in [tkRParen, tkComma]) and
             not ((Tokens[k - 1].Kind = tkLParen) and
                  ((Tokens[k - 3].Kind = tkFunction) or (Tokens[k - 3].Kind = tkDot) and
                   (Copy(PyLexTokText(k - 4), 1, 4) = '_pxx') or
                   (Tokens[k - 3].Kind = tkDot) and (Pos(':' + PyLexTokText(k - 4) + ':', PyValueNames) > 0))) then
          begin
            PySubSnippet('pyvalue_self(self)' + #10, Tokens[k].Line, b);
            while b.T[b.N - 1].Kind <> tkRParen do Dec(b.N);
            RemoveTokens(k, 1);
            PyTbInsert(k, b);
          end;
          Dec(k);
        end;
      end;
    end;
    Inc(i);
  end;
  if mine = '' then Exit;
  PyEnumMixed := True;                 { isinstance looks at the marks }
  at := PySubTopLine(lo);
  PySubSnippet('from _pxxvalue import ' + mine + #10, Tokens[at].Line, b);
  PySubInsertTop(at, lo, b);
end;

{ `__new__` of an ordinary class. It becomes the static method _pxx_new, and
  beside it goes _pxx_make, what a construction runs: _pxx_new and then the
  __init__ of what that answered. The parser constructs such a class through its
  value (PyParseClassCtorCall), and so PyClassRefNewV does too. `super().__new__(cls)`
  and `object.__new__(cls)` are pynew_raw(cls), an instance no constructor ran on. }

var
  PyDateNames: AnsiString;   { `:Day:Stamp:`, the classes over datetime's without a __new__ }

{ Is the name at k one of datetime's classes? They have a _pxx_new for the
  `date.__new__(cls, ..)` of a class over them, and no _pxx_make. }
function PySubDateClass(k, lo: Integer): Boolean;
var w: AnsiString; i: Integer;
begin
  w := PyLexTokText(k);
  if Tokens[k - 1].Kind <> tkDot then
    if (PyDateNames <> '') and (Pos(':' + w + ':', PyDateNames) > 0) then begin Result := True; Exit; end;
  Result := False;
  if Pos(':' + w + ':', ':date:time:datetime:timedelta:') = 0 then Exit;
  if Tokens[k - 1].Kind <> tkDot then begin Result := PySubImports(lo, 'datetime', w); Exit; end;
  if Tokens[k - 3].Kind = tkDot then Exit;
  for i := lo to TokCount - 4 do
    if (Tokens[i].Kind = tkUses) and PyNcIs(i + 1, 'datetime') then
      if PyNcIs(i + 2, 'as') and (PyLexTokText(i + 3) = PyLexTokText(k - 2)) or
         not PyNcIs(i + 2, 'as') and PyNcIs(k - 2, 'datetime') then Result := True;
end;

procedure PySubNew(lo: Integer);
var i, j, k, e, d, z, own, line: Integer; plain, hasNew, dated, other, init, exc: Boolean; nm, base, w: AnsiString; b: TPyTokBuf;

  procedure Raw(at, open: Integer);
  { tokens at..open are the callee: keep the first argument only }
  var q, c: Integer;
  begin
    c := PySubClose(open);
    q := open + 1;
    if exc and (PySubTop(q, c, tkAssign, '') < 0) then
    begin
      { an exception's keeps the arguments: pynew_exc(cls, (a, b,)) }
      z := PySubTop(q, c, tkComma, '');
      PyTbInit(b);
      if z < 0 then PyTbAdd(b, tkComma, '', Tokens[c].Line);
      PyTbAdd(b, tkLParen, '', Tokens[c].Line);
      if z < 0 then
      begin
        PyTbAdd(b, tkRParen, '', Tokens[c].Line);
        PyTbInsert(c, b);
      end
      else
      begin
        PyTbInsert(z + 1, b);
        PyTbInit(b);
        if (z + 1 < c) and (Tokens[c].Kind <> tkComma) then PyTbAdd(b, tkComma, '', Tokens[c].Line);
        PyTbAdd(b, tkRParen, '', Tokens[c].Line);
        PyTbInsert(c + 1, b);
      end;
      RemoveTokens(at + 1, open - at - 1);
      PyNcSetName(at, 'pynew_exc');
      Exit;
    end;
    while (q < c) and (Tokens[q].Kind <> tkComma) do
      if Tokens[q].Kind in [tkLParen, tkLBrack, tkBegin] then q := PySubClose(q) + 1 else Inc(q);
    if q < c then RemoveTokens(q, c - q);
    RemoveTokens(at + 1, open - at - 1);
    PyNcSetName(at, 'pynew_raw');
  end;

begin
  PySubPlainInit;
  i := lo;
  while i < TokCount - 5 do
  begin
    if (Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) and PyNcLineStart(i, lo) then
    begin
      line := Tokens[i].Line;
      nm := PyLexTokText(i + 1);
      plain := True;
      hasNew := False;
      dated := False;
      other := False;
      exc := False;
      base := '';
      if Tokens[i + 2].Kind = tkLParen then
      begin
        z := PySubClose(i + 2);
        k := i + 3;
        while k < z do
        begin
          if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkAssign) then k := k + 2
          else if (PyNcIs(k, 'Generic') or PyNcIs(k, 'Protocol')) and (Tokens[k + 1].Kind = tkLBrack) then k := PySubClose(k + 1)
          else if PyNcIs(k, 'abc') and (Tokens[k + 1].Kind = tkDot) and PyNcIs(k + 2, 'ABC') then k := k + 2
          else if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkDot) and PySubDateClass(k + 2, lo) then
          begin
            if base = '' then base := PyLexTokText(k) + '.' + PyLexTokText(k + 2);
            dated := True;
            k := k + 2;
          end
          else if (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind <> tkDot) and PySubDateClass(k, lo) then
          begin
            if base = '' then base := PyLexTokText(k);
            dated := True;
          end
          else if Tokens[k].Kind = tkIdent then
          begin
            other := True;
            w := ':' + PyLexTokText(k) + ':';
            if (Tokens[k - 1].Kind <> tkDot) and (Pos(w, PyExcNames) > 0) then exc := True
            else if (Tokens[k - 1].Kind = tkDot) or (Pos(w, PyPlainNames) = 0) and (w <> ':ABC:') and
               not ((Pos(w, ':Number:Complex:Real:Rational:Integral:') > 0) and PySubImports(lo, 'numbers', PyLexTokText(k))) then
              plain := False;
            if ((w = ':_pxxstr:') or (w = ':_pxxint:') or (w = ':_pxxfloat:')) and (Pos(w, PyNewNames) = 0) then
              PyNewNames := PyNewNames + Copy(w, 2, Length(w) - 1);
            if (base = '') and (Pos(w, PyNewNames) > 0) then begin base := PyLexTokText(k); hasNew := True; end;
          end
          else if Tokens[k].Kind <> tkComma then plain := False;
          Inc(k);
        end;
      end;
      e := PyNcEnd(i);
      j := PySubBody(i);
      if plain and (e > 0) and (j > 0) then
      begin
        if exc then PyExcNames := PyExcNames + nm + ':' else PyPlainNames := PyPlainNames + nm + ':';
        own := -1;
        init := False;
        d := 1;
        for k := j to e - 1 do
          if Tokens[k].Kind = tkIndent then Inc(d)
          else if Tokens[k].Kind = tkDedent then Dec(d)
          else if (d = 1) and (Tokens[k].Kind = tkFunction) then
            if PyNcIs(k + 1, '__new__') then own := k else if PyNcIs(k + 1, '__init__') then init := True;
        if dated and not hasNew and (own < 0) then
          PyDateNames := PyDateNames + ':' + nm + ':';
        if hasNew or (own >= 0) then PyNewNames := PyNewNames + nm + ':';
        if own >= 0 then
        begin
          w := '';
          if exc then w := '        else:' + #10 + '            pynew_excargs(o, cls, a)' + #10;
          PySubSnippet('class X:' + #10 + '    @staticmethod' + #10 +
            '    def _pxx_make(cls, *a, **k) -> Any:' + #10 +
            '        o = cls._pxx_new(cls, *a, **k)' + #10 +
            '        if pynew_init(o, cls):' + #10 +
            '            o.__init__(*a, **k)' + #10 + w +
            '        return o' + #10, line, b);
          { the class line with its Indent, and the last Dedent }
          k := 0;
          while b.T[k].Kind <> tkIndent do Inc(k);
          for z := k + 1 to b.N - 1 do b.T[z - k - 1] := b.T[z];
          b.N := b.N - k - 1;
          while b.T[b.N - 1].Kind <> tkDedent do Dec(b.N);
          Dec(b.N);
          PyTbInsert(e - 1, b);
          if dated and not other and not init then
          begin
            { what the base would do once more is done }
            PySubSnippet('def __init__(self, *a, **k):' + #10 + '    pass' + #10, line, b);
            PyTbInsert(e - 1, b);
          end;
          PyNcSetName(own + 1, '_pxx_new');
          if PySubDecorated(own, lo) = own then
          begin
            PyTbInit(b);
            PyTbAdd(b, tkAt, '', line);
            PyTbAdd(b, tkIdent, 'staticmethod', line);
            PyTbAdd(b, tkNewline, '', line);
            PyTbInsert(own, b);
          end;
          k := own;
          while k < PyNcEnd(i) do
          begin
            if PyNcIs(k, 'super') and (Tokens[k + 1].Kind = tkLParen) then
            begin
              z := PySubClose(k + 1);
              if (Tokens[z + 1].Kind = tkDot) and PyNcIs(z + 2, '__new__') and (Tokens[z + 3].Kind = tkLParen) then
                if base = '' then Raw(k, z + 3)
                else
                begin
                  RemoveTokens(k + 1, z - k);
                  if Pos('.', base) > 0 then
                  begin
                    PySubSnippet(base + #10, Tokens[k].Line, b);
                    b.N := 3;
                    RemoveTokens(k, 1);
                    PyTbInsert(k, b);
                    Inc(k, 2);
                  end
                  else PyNcSetName(k, base);
                end;
            end;
            Inc(k);
          end;
        end;
      end;
    end;
    Inc(i);
  end;
  for i := TokCount - 5 downto lo do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkDot) and PyNcIs(i + 2, '__new__') and
       (Tokens[i + 3].Kind = tkLParen) and ((Tokens[i - 1].Kind <> tkDot) or PySubDateClass(i, lo)) then
    begin
      w := ':' + PyLexTokText(i) + ':';
      if PySubDateClass(i, lo) then PyNcSetName(i + 2, '_pxx_new')
      else if (Pos(w, PyNewNames) > 0) or (Pos(w, ':_pxxstr:_pxxint:_pxxfloat:') > 0) then PyNcSetName(i + 2, '_pxx_new')
      else
      begin
        exc := Pos(w, PyExcNames) > 0;
        if exc or (Pos(w, PyPlainNames) > 0) then Raw(i, i + 3);
      end;
    end;
end;

{ What a generator is sent. `x = yield v` is `yield v; x = pygen_sent()`, and a
  `(yield v)` in a larger statement goes ahead of it the same way.
  `x = yield from e` is the loop that hands on what it is sent:
      it = pygen_from(e); s = None
      while pygen_more(it, s): s = yield next(it)
      x = pygen_result(it)
  and a plain `yield from` too when the module sends at all. Where it throws,
  the inner generator is given the exception (pygen_deliver). `return v` keeps v
  for StopIteration.value. }
procedure PySubYieldValues(lo: Integer);
var i, s, h, e, k, d, line: Integer; sends, throws, yf: Boolean; num: AnsiString; b, t: TPyTokBuf;
begin
  sends := False;
  yf := False;
  throws := False;
  for i := lo to TokCount - 4 do
    if (Tokens[i].Kind = tkDot) and PyNcIs(i + 1, 'send') and (Tokens[i + 2].Kind = tkLParen) then sends := True
    else if PyNcIs(i, 'yield') then yf := True
    { an exception thrown in is for the inner generator; `with` does that too }
    else if (Tokens[i].Kind = tkDot) and PyNcIs(i + 1, 'throw') or PyNcIs(i, 'contextmanager') or PyNcIs(i, 'contextlib') then
      throws := True;
  if not yf then Exit;
  i := TokCount - 2;
  while i > lo do
  begin
    Dec(i);
    if Tokens[i].Kind = tkExit then
    begin
      if (Tokens[i + 1].Kind in [tkNewline, tkSemicolon, tkEOF, tkDedent]) or (Tokens[i - 1].Kind = tkDot) then Continue;
      d := PySubDefAround(i, lo);
      if (d < 0) or not PySubIsGen(d) then Continue;
      e := i;
      while not (Tokens[e].Kind in [tkNewline, tkEOF]) do Inc(e);
      line := Tokens[i].Line;
      { `return a, b` is one tuple }
      PyTbInit(b);
      PyTbAdd(b, tkRParen, '', line);
      PyTbAdd(b, tkRParen, '', line);
      PyTbAdd(b, tkSemicolon, '', line);
      PyTbTok(b, Tokens[i]);
      PyTbInsert(e, b);
      PyTbInit(b);
      PyTbAdd(b, tkIdent, 'pygen_return', line);
      PyTbAdd(b, tkLParen, '', line);
      PyTbAdd(b, tkLParen, '', line);
      RemoveTokens(i, 1);
      PyTbInsert(i, b);
      Continue;
    end;
    if not PyNcIs(i, 'yield') or (Tokens[i - 1].Kind = tkDot) then Continue;
    { the start of the statement }
    s := i;
    while (s > lo) and not (Tokens[s - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon]) do Dec(s);
    line := Tokens[i].Line;
    { `while True: t += (yield t)`, `if a: b(); yield from c`: a suite of its own }
    h := s;
    while (h > lo) and not (Tokens[h - 1].Kind in [tkNewline, tkIndent, tkDedent]) do Dec(h);
    d := 0;
    for k := h to i - 1 do
      if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
      else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
      else if (d = 0) and (Tokens[k].Kind = tkColon) and (PySubHeadWord(h) or PyNcIs(h, 'case')) then
      begin
        e := i;
        while not (Tokens[e].Kind in [tkNewline, tkEOF]) do Inc(e);
        PyTbInit(b);
        PyTbAdd(b, tkDedent, '', line);
        PyTbInsert(e + 1, b);
        PyTbInit(b);
        PyTbAdd(b, tkNewline, '', line);
        PyTbAdd(b, tkIndent, '', line);
        PyTbInsert(k + 1, b);
        i := i + 2;
        if s <= k then s := k + 3 else s := s + 2;
        Break;
      end;
    e := i + 1;
    d := 0;
    while not (Tokens[e].Kind in [tkNewline, tkSemicolon, tkEOF]) do
    begin
      if PyNcIs(e, 'yield') then d := 1;
      Inc(e);
    end;
    if d = 1 then ErrorAt(line, 'Nil Python: two yields in one statement are not supported; give each a statement of its own');
    if s = i then
    begin
      if not ((sends or throws) and PyNcIs(i + 1, 'from')) then Continue;
      e := i;
      while not (Tokens[e].Kind in [tkNewline, tkSemicolon, tkEOF]) do Inc(e);
    end
    else
    begin
      if (Tokens[s].Kind = tkWhile) or PyNcIs(s, 'while') then
      begin
        { `while (x := (yield)):` asks at every turn: `while True:` with
          `if not (..): break` first in its suite }
        d := 0;
        e := s + 1;
        while not (Tokens[e].Kind in [tkNewline, tkEOF]) and ((d > 0) or (Tokens[e].Kind <> tkColon)) do
        begin
          if Tokens[e].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
          else if Tokens[e].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d);
          Inc(e);
        end;
        if Tokens[e].Kind <> tkColon then Continue;
        if Tokens[e + 1].Kind <> tkNewline then
        begin
          k := e;
          while not (Tokens[k].Kind in [tkNewline, tkEOF]) do Inc(k);
          PyTbInit(b);
          PyTbAdd(b, tkDedent, '', line);
          PyTbInsert(k + 1, b);
          PyTbInit(b);
          PyTbAdd(b, tkNewline, '', line);
          PyTbAdd(b, tkIndent, '', line);
          PyTbInsert(e + 1, b);
        end;
        k := PyNcEnd(s);
        if (Tokens[e + 2].Kind <> tkIndent) or (k < 0) or (Tokens[k].Kind = tkElse) or PyNcIs(k, 'else') then Continue;
        PySubSnippet('if not (0):' + #10 + '    break' + #10, line, t);
        while (t.N > 0) and (t.T[t.N - 1].Kind = tkEOF) do Dec(t.N);
        PyTbInit(b);
        for d := 0 to t.N - 1 do
          if t.T[d].Kind = tkInteger then
            for k := s + 1 to e - 1 do PyTbTok(b, Tokens[k])
          else PyTbTok(b, t.T[d]);
        PyTbInsert(e + 3, b);
        i := e + 3 + b.N;
        RemoveTokens(s + 1, e - s - 1);
        i := i - (e - s - 1);
        PySubSnippet('True', line, t);
        t.N := 1;
        PyTbInsert(s + 1, t);
        Inc(i);
        Continue;
      end;
      if Tokens[i - 1].Kind = tkLParen then
      begin
        e := PySubClose(i - 1);
      end
      else
      begin
        if not (Tokens[i - 1].Kind in [tkAssign, tkPlusEq, tkMinusEq, tkStarEq, tkSlashEq, tkModEq, tkTrueDivEq]) then Continue;
        e := i;
        while not (Tokens[e].Kind in [tkNewline, tkSemicolon, tkEOF]) do Inc(e);
      end;
    end;
    Str(i, num);
    PyTbInit(b);
    if PyNcIs(i + 1, 'from') then
    begin
      PyTbAdd(b, tkIdent, '_pxxyf_' + num, line);
      PyTbAdd(b, tkAssign, '', line);
      PyTbAdd(b, tkIdent, 'pygen_from', line);
      PyTbAdd(b, tkLParen, '', line);
      for k := i + 2 to e - 1 do PyTbTok(b, Tokens[k]);
      PyTbAdd(b, tkRParen, '', line);
      PyTbAdd(b, tkNewline, '', line);
      PySubSnippet('_pxxys_' + num + ' = None' + #10 +
        'while pygen_more(_pxxyf_' + num + ', _pxxys_' + num + '):' + #10 +
        '    yield next(_pxxyf_' + num + ')' + #10 +
        '    _pxxys_' + num + ' = pygen_sent()' + #10, line, t);
      if throws then
        PySubSnippet('_pxxys_' + num + ' = None' + #10 +
          'while pygen_more(_pxxyf_' + num + ', _pxxys_' + num + '):' + #10 +
          '    try:' + #10 +
          '        yield next(_pxxyf_' + num + ')' + #10 +
          '        _pxxys_' + num + ' = pygen_sent()' + #10 +
          '    except BaseException as _pxxye_' + num + ':' + #10 +
          '        _pxxys_' + num + ' = None' + #10 +
          '        pygen_deliver(_pxxyf_' + num + ', _pxxye_' + num + ')' + #10, line, t);
      PyTbCat(b, t);
      PySubSnippet('pygen_result(_pxxyf_' + num + ')', line, t);
    end
    else
    begin
      for k := i to e - 1 do PyTbTok(b, Tokens[k]);
      PyTbAdd(b, tkNewline, '', line);
      PySubSnippet('pygen_sent()', line, t);
    end;
    while (t.N > 0) and (t.T[t.N - 1].Kind in [tkNewline, tkEOF]) do Dec(t.N);
    if s = i then
    begin
      RemoveTokens(i, e - i);
      PyTbInsert(i, t);
      PyTbInsert(i, b);
    end
    else
    begin
      RemoveTokens(i, e - i);
      PyTbInsert(i, t);
      { behind a `;` the lines cannot stand: end that statement first }
      if Tokens[s - 1].Kind = tkSemicolon then Tokens[s - 1].Kind := tkNewline;
      PyTbInsert(s, b);
    end;
    i := i + b.N;
  end;
end;

{ `@Lazy` over a method, Lazy a class with a __get__:

    class C:                       def __pxxdec900012_total(self, *a, **k):
        @Lazy                          return self._pxxraw_12_total(*a, **k)
        def total(self): ..   ->   class C:
                                       def _pxxraw_12_total(self): ..
                                       total = Lazy(__pxxdec900012_total) }
procedure PySubDescrDecos(lo: Integer);
const NL = #10;
var i, d0, c, e, line: Integer; nm, w, id: AnsiString; b: TPyTokBuf;
begin
  i := TokCount - 5;
  while i > lo do
  begin
    Dec(i);
    if (Tokens[i].Kind <> tkFunction) or (Tokens[i + 1].Kind <> tkIdent) or not PyNcLineStart(i, lo) then Continue;
    d0 := PySubDecorated(i, lo);
    if (d0 <> i - 3) or (Tokens[d0 + 1].Kind <> tkIdent) or (Tokens[i - 1].Kind <> tkNewline) then Continue;
    w := PyLexTokText(d0 + 1);
    if (Pos(':' + w + ':', PyDescrNames[0]) <= 0) and (Pos(':' + w + ':', PyDescrNames[1]) <= 0) then Continue;
    if not PySubInClassBody(i, lo) then Continue;
    c := PySubDecorated(PySubOuter(i, lo), lo);
    nm := PyLexTokText(i + 1);
    line := Tokens[i].Line;
    e := PyNcEnd(i);
    if e < 0 then
    begin
      e := i;
      while not (Tokens[e].Kind in [tkNewline, tkEOF]) do Inc(e);
      Inc(e);
    end;
    Str(line, id);
    id := id + '_' + nm;
    PySubSnippet(nm + ' = ' + w + '(__pxxdec9000' + id + ')' + NL, line, b);
    while b.T[b.N - 1].Kind <> tkNewline do Dec(b.N);
    PyTbInsert(e, b);
    PyNcSetName(i + 1, '_pxxraw_' + id);
    RemoveTokens(d0, 3);
    PySubSnippet('def __pxxdec9000' + id + '(self, *_pxxa, **_pxxk):' + NL +
                 '    return self._pxxraw_' + id + '(*_pxxa, **_pxxk)' + NL, line, b);
    while b.T[b.N - 1].Kind <> tkDedent do Dec(b.N);
    PyTbInsert(c, b);
    i := i + b.N - 3;
  end;
end;

{ `U.x` of a class with the descriptor x (its own or a base's) asks it with no
  object: `U._pxxdsc_x.__get__(None, U)`. }
var PyDescrAttrs: AnsiString;       { :Class.attr=: with a __get__, :Class.attr-: without }
procedure PySubDescrOfClass(lo: Integer);
var i, c, n, kind: Integer; cn, nm, w: AnsiString; b: TPyTokBuf;
begin
  for i := TokCount - 3 downto lo + 1 do
  begin
    if (Tokens[i].Kind <> tkIdent) or (Tokens[i + 1].Kind <> tkDot) or (Tokens[i + 2].Kind <> tkIdent) or
       (Tokens[i - 1].Kind = tkDot) or (Tokens[i + 3].Kind = tkAssign) then Continue;
    nm := PyLexTokText(i + 2);
    if Pos('.' + nm, PyDescrAttrs) = 0 then Continue;
    w := PyLexTokText(i);
    cn := w;
    kind := 0;
    for n := 1 to 20 do
    begin
      if Pos(':' + cn + '.' + nm + '=:', PyDescrAttrs) > 0 then kind := 1
      else if Pos(':' + cn + '.' + nm + '-:', PyDescrAttrs) > 0 then kind := 2;
      if kind > 0 then Break;
      c := lo;
      while (c < TokCount - 4) and not ((Tokens[c].Kind = tkClass) and PyNcIs(c + 1, cn)) do Inc(c);
      if (c >= TokCount - 4) or (Tokens[c + 2].Kind <> tkLParen) or (Tokens[c + 3].Kind <> tkIdent) then Break;
      cn := PyLexTokText(c + 3);
    end;
    if kind = 0 then Continue;
    PyNcSetName(i + 2, '_pxxdsc_' + nm);
    if kind = 1 then
    begin
      PySubSnippet('x.__get__(None, ' + w + ')' + #10, Tokens[i].Line, b);
      for c := 1 to b.N - 1 do b.T[c - 1] := b.T[c];
      Dec(b.N, 2);
      PyTbInsert(i + 3, b);
    end;
  end;
end;

{ A descriptor: `x = D(..)` in a class body, D a class with `__get__` or
  `__set__`, is the class attribute `_pxxdsc_x` and a property x that calls
  them; `__set_name__` runs behind the class. One without a `__get__` is read
  from the instance's own values, as in Python. }
procedure PySubDescriptors(lo: Integer);
const NL = #10; W: array[0..2] of AnsiString = ('__get__', '__set__', '__set_name__');
var i, k, e, d, j, q, line: Integer; nm, cn, dn, t: AnsiString; b, tail, tail2: TPyTokBuf; has: array[0..2] of Boolean;
begin
  i := lo;
  while i < TokCount - 5 do
  begin
    if (Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) and PyNcLineStart(i, lo) then
    begin
      e := PyNcEnd(i);
      k := PySubBody(i);
      if (e > 0) and (k > 0) then
      begin
        cn := PyLexTokText(i + 1);
        for q := 0 to 2 do
        begin
          has[q] := False;
          if PyDescrNames[q] <> '' then
            for j := i + 3 to k - 1 do
              if (Tokens[j].Kind = tkIdent) and (Pos(':' + PyLexTokText(j) + ':', PyDescrNames[q]) > 0) then has[q] := True;
        end;
        d := 1;
        j := k;
        while j < e do
        begin
          if Tokens[j].Kind = tkIndent then Inc(d)
          else if Tokens[j].Kind = tkDedent then Dec(d)
          else if (d = 1) and (Tokens[j].Kind = tkFunction) then
            for q := 0 to 2 do if PyNcIs(j + 1, W[q]) then has[q] := True;
          Inc(j);
        end;
        for q := 0 to 2 do
          if has[q] then
          begin
            if PyDescrNames[q] = '' then PyDescrNames[q] := ':';
            PyDescrNames[q] := PyDescrNames[q] + cn + ':';
          end;
      end;
    end;
    Inc(i);
  end;
  if (PyDescrNames[0] = '') and (PyDescrNames[1] = '') and (PyDescrNames[2] = '') then Exit;
  PySubDescrDecos(lo);
  for i := TokCount - 6 downto lo do
    if (Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) and PyNcLineStart(i, lo) then
    begin
      e := PyNcEnd(i);
      k := PySubBody(i);
      if (e < 0) or (k < 0) then Continue;
      cn := PyLexTokText(i + 1);
      PyTbInit(tail);
      d := 1;
      while (k < e - 3) and (d > 0) do
      begin
        if Tokens[k].Kind = tkIndent then Inc(d)
        else if Tokens[k].Kind = tkDedent then Dec(d)
        else if (d = 1) and (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon]) then
        begin
          j := k + 1;
          if Tokens[j].Kind = tkColon then
            while not (Tokens[j].Kind in [tkAssign, tkNewline, tkEOF]) do Inc(j);
          if (Tokens[j].Kind = tkAssign) and (Tokens[j + 1].Kind = tkIdent) and (Tokens[j + 2].Kind = tkLParen) and
             (Tokens[PySubClose(j + 2) + 1].Kind in [tkNewline, tkSemicolon]) then
          begin
            dn := ':' + PyLexTokText(j + 1) + ':';
            for q := 0 to 2 do has[q] := Pos(dn, PyDescrNames[q]) > 0;
            if has[2] and not (has[0] or has[1]) then
            begin
              nm := PyLexTokText(k);
              PySubSnippet(cn + '.' + nm + '.__set_name__(' + cn + ', "' + nm + '")' + NL, Tokens[k].Line, tail2);
              PyTbCat(tail, tail2);
            end;
            if has[0] or has[1] then
            begin
              nm := PyLexTokText(k);
              line := Tokens[k].Line;
              if has[0] then PyDescrAttrs := PyDescrAttrs + ':' + cn + '.' + nm + '=:'
              else PyDescrAttrs := PyDescrAttrs + ':' + cn + '.' + nm + '-:';
              t := 'class X:' + NL + '    @property' + NL + '    def ' + nm + '(self):' + NL;
              { without a __set__ the instance's own value comes first }
              if has[0] and not has[1] then
                t := t + '        if pydynattr_has(self, "' + nm + '"): return pydynattr_raw(self, "' + nm + '")' + NL;
              if has[0] then t := t + '        return type(self)._pxxdsc_' + nm + '.__get__(self, type(self))' + NL
              else t := t + '        return pydynattr_raw(self, "' + nm + '")' + NL;
              if has[1] then
                t := t + '    @' + nm + '.setter' + NL + '    def ' + nm + '(self, _pxxv):' + NL +
                     '        type(self)._pxxdsc_' + nm + '.__set__(self, _pxxv)' + NL
              else
                t := t + '    @' + nm + '.setter' + NL + '    def ' + nm + '(self, _pxxv):' + NL +
                     '        pydynattr_set_raw(self, "' + nm + '", _pxxv)' + NL;
              PySubSnippet(t, line, b);
              q := 0;
              while b.T[q].Kind <> tkIndent do Inc(q);
              Inc(q);
              for d := q to b.N - 1 do b.T[d - q] := b.T[d];
              b.N := b.N - q;
              while b.T[b.N - 1].Kind <> tkDedent do Dec(b.N);
              Dec(b.N);
              d := 1;
              if has[2] then
              begin
                PySubSnippet(cn + '._pxxdsc_' + nm + '.__set_name__(' + cn + ', "' + nm + '")' + NL, line, tail2);
                PyTbCat(tail, tail2);
              end;
              PyNcSetName(k, '_pxxdsc_' + nm);
              if j > k + 1 then
              begin
                RemoveTokens(k + 1, j - k - 1);
                e := e - (j - k - 1);
                j := k + 1;
              end;
              j := PySubClose(j + 2) + 1;
              { behind the whole line }
              while Tokens[j].Kind <> tkNewline do Inc(j);
              PyTbInsert(j + 1, b);
              e := e + b.N;
              k := j + b.N;
            end;
          end;
        end;
        Inc(k);
      end;
      if tail.N > 0 then PyTbInsert(PyNcEnd(i), tail);
    end;
  if PyDescrAttrs <> '' then PySubDescrOfClass(lo);
end;

{ `@x.deleter` makes the def an ordinary method `_pxxdel_x`, which `del o.x`
  calls. A `functools.cached_property` is a property over the def renamed, which
  runs it once and keeps the answer; `del o.x` forgets it. }
procedure PySubAccessors(lo: Integer);
const NL = #10;
var i, d0, e, j, line: Integer; nm, w, t: AnsiString; b: TPyTokBuf; stored: Boolean;
begin
  for i := TokCount - 5 downto lo + 3 do
  begin
    if (Tokens[i].Kind <> tkFunction) or (Tokens[i + 1].Kind <> tkIdent) or (Tokens[i + 2].Kind <> tkLParen) then Continue;
    if not PyNcLineStart(i, lo) then Continue;
    d0 := PySubDecorated(i, lo);
    if d0 = i then Continue;
    e := d0;
    while Tokens[e].Kind <> tkNewline do Inc(e);
    if e + 1 <> i then Continue;
    if (e <> d0 + 2) and ((e <> d0 + 4) or (Tokens[d0 + 2].Kind <> tkDot)) then Continue;
    w := PyLexTokText(e - 1);
    if (w <> 'cached_property') and (w <> 'deleter') then Continue;
    if not PySubInClassBody(i, lo) then Continue;
    nm := PyLexTokText(i + 1);
    if (w = 'deleter') and ((e <> d0 + 4) or (PyLexTokText(d0 + 1) <> nm)) then Continue;
    line := Tokens[i].Line;
    if PyDeleterNames = '' then PyDeleterNames := ':';
    if Pos(':' + nm + ':', PyDeleterNames) <= 0 then PyDeleterNames := PyDeleterNames + nm + ':';
    if w = 'deleter' then
    begin
      PyNcSetName(i + 1, '_pxxdel_' + nm);
      RemoveTokens(d0, i - d0);
      Continue;
    end;
    stored := False;
    for j := lo to TokCount - 3 do
      if (Tokens[j].Kind = tkDot) and (Tokens[j + 2].Kind = tkAssign) and PyNcIs(j + 1, nm) then stored := True;
    PyNcSetName(i + 1, '_pxxcpf_' + nm);
    t := 'class X:' + NL + '    _pxxcs_' + nm + ' = False' + NL +
         '    @property' + NL + '    def ' + nm + '(self):' + NL +
         '        if not self._pxxcs_' + nm + ':' + NL +
         '            self._pxxcp_' + nm + ' = self._pxxcpf_' + nm + '()' + NL +
         '            self._pxxcs_' + nm + ' = True' + NL +
         '        return self._pxxcp_' + nm + NL;
    if stored then
      t := t + '    @' + nm + '.setter' + NL + '    def ' + nm + '(self, _pxxv):' + NL +
           '        self._pxxcp_' + nm + ' = _pxxv' + NL + '        self._pxxcs_' + nm + ' = True' + NL;
    t := t + '    def _pxxdel_' + nm + '(self):' + NL + '        if not self._pxxcs_' + nm + ':' + NL +
         '            raise AttributeError("''" + type(self).__name__ + "'' object has no attribute ''' + nm + '''")' + NL + '        self._pxxcs_' + nm + ' = False' + NL;
    PySubSnippet(t, line, b);
    { without the class line and its suite's brackets }
    j := 0;
    while b.T[j].Kind <> tkIndent do Inc(j);
    Inc(j);
    for e := j to b.N - 1 do b.T[e - j] := b.T[e];
    b.N := b.N - j;
    while b.T[b.N - 1].Kind <> tkDedent do Dec(b.N);
    Dec(b.N);
    RemoveTokens(d0, i - d0);
    PyTbInsert(d0, b);
  end;
end;

{ A method decorated by the program itself:

    class C:                          def __pxxdec900012_add(self, *a, **k):
        @log                              return self._pxxraw_12_add(*a, **k)
        def add(self, x):             _pxxdeco_12_add = log(__pxxdec900012_add)
            return x           ->     class C:
                                          def _pxxraw_12_add(self, x):
                                              return x
                                          def add(self, *a, **k):
                                              return _pxxdeco_12_add(self, *a, **k)

  @property, @staticmethod, @classmethod and a setter stay, on the def that keeps
  the name. The function is made ahead of the class: it needs only its self.
  @abstractmethod is noted and dropped, @final and @override are dropped, and a
  metaclass=ABCMeta goes. }
procedure PySubStdDecos(lo: Integer);
{ `@enum.property` is @property, `@abc.abstractproperty` is @property over
  @abstractmethod; `isinstance(C, EnumMeta)` asks whether C is an enumeration. }
var i, k, c, m: Integer; w: AnsiString; b: TPyTokBuf; hit: Boolean;
begin
  if lo < 0 then lo := 0;
  hit := False;
  for i := TokCount - 4 downto lo do
    if (Tokens[i].Kind = tkAt) and PyNcLineStart(i, lo) then
    begin
      k := i + 1;
      if Tokens[k + 1].Kind = tkDot then
        if PyNcIs(k, 'enum') or PyNcIs(k, 'abc') then k := k + 2;
      if Tokens[k + 1].Kind <> tkNewline then Continue;
      w := PyLexTokText(k);
      if w = 'property' then
      begin
        if k > i + 1 then RemoveTokens(i + 1, 2);
        Continue;
      end;
      if (w <> 'abstractproperty') and (w <> 'abstractclassmethod') and (w <> 'abstractstaticmethod') then Continue;
      PyTbInit(b);
      PyTbAdd(b, tkNewline, '', Tokens[i].Line);
      PyTbAdd(b, tkAt, '', Tokens[i].Line);
      PyTbAdd(b, tkIdent, 'abstractmethod', Tokens[i].Line);
      PyTbInsert(k + 1, b);
      PyNcSetName(k, Copy(w, 9, Length(w)));
      if k > i + 1 then RemoveTokens(i + 1, 2);
    end
    else if PyNcIs(i, 'isinstance') and (Tokens[i + 1].Kind = tkLParen) and (Tokens[i - 1].Kind <> tkDot) then
    begin
      c := PySubClose(i + 1);
      m := PySubTop(i + 2, c, tkComma, '');
      if m < 0 then Continue;
      if not (PyNcIs(c - 1, 'EnumMeta') or PyNcIs(c - 1, 'EnumType')) then Continue;
      if not ((m = c - 2) or ((m = c - 4) and PyNcIs(c - 3, 'enum'))) then Continue;
      RemoveTokens(m, c - m);
      PyNcSetName(i, '_pxxisenum');
      hit := True;
    end;
  if not hit then Exit;
  k := PySubImportSpot(lo);
  PySubSnippet('from enum import _is_enum_type as _pxxisenum'#10, Tokens[k].Line, b);
  PySubInsertTop(k, lo, b);
end;

procedure PySubDecos(lo: Integer);
const MAXD = 8;
var i, c, cc, d, d0, ge, k, e, p, nUser, line, kind: Integer;
    keepAt, keepEnd, userAt, userEnd: array[0..MAXD-1] of Integer;
    nKeep: Integer;
    w, nm, id, slf, doc: AnsiString;
    b, pre: TPyTokBuf;
    isStatic, isClass, isProp, isSet, isAbs, isDun, ok, hasDoc, asks: Boolean;
    dunPars, dunArgs, sPars, sArgs: TPyTokBuf;
    full: Boolean;
    preCls, preN: Integer;   { the class last worked on, and what stands before it }
    nOpen: Integer;          { brackets the decorators opened }

  procedure Id_(var t: TPyTokBuf; const s: AnsiString);
  begin
    PyTbAdd(t, tkIdent, s, line);
  end;

  procedure Op_(var t: TPyTokBuf; k: TTokenKind);
  begin
    PyTbAdd(t, k, '', line);
  end;

  { `(self, *a, **k)`, or what a property takes; with its brackets }
  procedure Pars_(var t: TPyTokBuf; withSelf: Boolean);
  begin
    Op_(t, tkLParen);
    if withSelf then Id_(t, slf);
    if isDun then
    begin
      if dunPars.N > 0 then Op_(t, tkComma);
      PyTbCat(t, dunPars);
    end
    else if isSet then begin Op_(t, tkComma); Id_(t, '_pxxv'); end
    else if not isProp then
    begin
      if withSelf then Op_(t, tkComma);
      Op_(t, tkStar); Id_(t, '_pxxa'); Op_(t, tkComma);
      Op_(t, tkStar); Op_(t, tkStar); Id_(t, '_pxxk');
    end;
    Op_(t, tkRParen);
  end;

  procedure Args_(var t: TPyTokBuf);
  begin
    Op_(t, tkLParen);
    if isDun then PyTbCat(t, dunArgs)
    else if isSet then Id_(t, '_pxxv')
    else if not isProp then
    begin
      Op_(t, tkStar); Id_(t, '_pxxa'); Op_(t, tkComma);
      Op_(t, tkStar); Op_(t, tkStar); Id_(t, '_pxxk');
    end;
    Op_(t, tkRParen);
  end;

  procedure Head_(var t: TPyTokBuf);
  begin
    Op_(t, tkColon); Op_(t, tkNewline); Op_(t, tkIndent);
    if hasDoc then begin PyTbAdd(t, tkString, doc, line); Op_(t, tkNewline); end;
    { the result of a constructor is no value }
    if nm <> '__init__' then PyTbAdd(t, tkExit, 'return', line);
  end;

  procedure Tail_(var t: TPyTokBuf);
  begin
    Op_(t, tkNewline); Op_(t, tkDedent);
  end;

  { The decorator at tokens a..z-1, and its open bracket. `@go.register(int)`,
    go a decorated method above in this class, asks what that decorator made.
    A bare `@go.register` takes the annotation of the def's first argument. }
  procedure Deco_(a, z: Integer);
  var q, g, t0, t1: Integer; own, text: AnsiString;
  begin
    own := '';
    if (Tokens[a].Kind = tkIdent) and (Tokens[a + 1].Kind = tkDot) then
      for q := c to d0 - 1 do
        if (Tokens[q].Kind = tkFunction) and PyNcIs(q + 1, PyLexTokText(a)) and (PySubDecorated(q, lo) <> q) and
           PySubInClassBody(q, lo) then
        begin
          Str(Tokens[q].Line, text);
          own := '_pxxdeco_' + text + '_' + PyLexTokText(a);
        end;
    if (own <> '') and PyNcIs(a + 2, 'register') and (a + 3 = z) and (Tokens[i + 4].Kind = tkComma) and
       (Tokens[i + 6].Kind = tkColon) then
    begin
      t0 := i + 7;
      t1 := PySubExprEnd(t0);
      while t0 < t1 do
      begin
        q := t0;
        while (q < t1) and (Tokens[q].Kind <> tkPipe) do Inc(q);
        Id_(pre, own); Op_(pre, tkDot); Id_(pre, 'register'); Op_(pre, tkLParen);
        g := t0;
        while (g < q) and (Tokens[g].Kind <> tkLBrack) do begin PyTbTok(pre, Tokens[g]); Inc(g); end;
        Op_(pre, tkRParen); Op_(pre, tkLParen);
        Inc(nOpen);
        t0 := q + 1;
      end;
      Exit;
    end;
    for q := a to z - 1 do
      if (q = a) and (own <> '') then Id_(pre, own) else PyTbTok(pre, Tokens[q]);
    Op_(pre, tkLParen);
    Inc(nOpen);
  end;

begin
  preCls := -1;
  { does the file ask for attributes by name? }
  asks := False;
  for i := lo to TokCount - 1 do
    if PyNcIs(i, 'getattr') or PyNcIs(i, 'hasattr') or PyNcIs(i, 'inspect') or
       PyNcIs(i, 'cache_clear') or PyNcIs(i, 'cache_info') then asks := True;
  { ...or a module of the program does: a plugin manager }
  if not asks then asks := PySubOwnImports(lo);
  preN := 0;
  i := TokCount - 5;
  while i > lo do
  begin
    Dec(i);
    if (Tokens[i].Kind = tkClass) and (Tokens[i + 2].Kind = tkLParen) and PyNcLineStart(i, lo) then
    begin
      e := PySubClose(i + 2);
      for k := i + 3 to e - 1 do
        if PyNcIs(k, 'metaclass') and (Tokens[k + 1].Kind = tkAssign) and PyNcIs(e - 1, 'ABCMeta') then
        begin
          if Tokens[k - 1].Kind = tkComma then RemoveTokens(k - 1, e - k + 1)
          else RemoveTokens(i + 2, e - i - 1);
          Break;
        end;
    end;
    if (Tokens[i].Kind <> tkFunction) or (Tokens[i + 1].Kind <> tkIdent) or
       (Tokens[i + 2].Kind <> tkLParen) then Continue;
    if not PyNcLineStart(i, lo) then Continue;
    d0 := PySubDecorated(i, lo);
    if d0 = i then Continue;
    if not PySubInClassBody(i, lo) then Continue;
    nm := PyLexTokText(i + 1);
    c := PySubOuter(i, lo);
    nUser := 0; nKeep := 0;
    isStatic := False; isClass := False; isProp := False; isSet := False; isAbs := False;
    ok := True;
    d := d0;
    while d < i do
    begin
      e := d;
      while Tokens[e].Kind <> tkNewline do Inc(e);
      w := PyLexTokText(e - 1);
      { what it is: 0 the program's own, 1 kept, 2 dropped }
      kind := 0;
      if (e = d + 2) or ((e = d + 4) and (Tokens[d + 2].Kind = tkDot)) then
      begin
        if (w = 'overload') then ok := False
        else if (w = 'abstractmethod') or (w = 'final') or (w = 'override') then
        begin
          kind := 2;
          isAbs := isAbs or (w = 'abstractmethod');
        end
        else if e = d + 2 then
        begin
          if w = 'property' then begin kind := 1; isProp := True; end
          else if w = 'staticmethod' then begin kind := 1; isStatic := True; end
          else if w = 'classmethod' then begin kind := 1; isClass := True; end;
        end
        else if (w = 'setter') and (PyLexTokText(d + 1) = nm) then begin kind := 1; isSet := True; end
        else if (w = 'deleter') or (w = 'getter') then ok := False;
      end;
      if (kind < 2) and ((nUser >= MAXD) or (nKeep >= MAXD)) then ok := False;
      if ok and (kind = 0) then
      begin
        userAt[nUser] := d; userEnd[nUser] := e; Inc(nUser);
      end
      else if ok and (kind = 1) then
      begin
        { below one of its own it would get what that returned }
        keepAt[nKeep] := d; keepEnd[nKeep] := e; Inc(nKeep);
      end;
      d := e + 1;
      while (d < i) and (Tokens[d].Kind = tkNewline) do Inc(d);
    end;
    if not ok then Continue;
    if isAbs then
    begin
      if PyAbstractMeths = '' then PyAbstractMeths := ':';
      PyAbstractMeths := PyAbstractMeths + PyLexTokText(c + 1) + '.' + nm + ':';
    end;
    if (nUser = 0) and (nKeep > 0) and not isAbs then
    begin
      { nothing to drop either }
      k := 0;
      d := d0;
      while d < i do
      begin
        if Tokens[d].Kind = tkAt then Inc(k);
        Inc(d);
      end;
      if k = nKeep then Continue;
    end;
    line := Tokens[i].Line;
    PyTbInit(b);
    if nUser = 0 then
    begin
      for d := 0 to nKeep - 1 do
      begin
        for k := keepAt[d] to keepEnd[d] do PyTbTok(b, Tokens[k]);
      end;
      RemoveTokens(d0, i - d0);
      PyTbInsert(d0, b);
      i := d0;
      Continue;
    end;
    ge := PyNcEnd(i);
    if ge < 0 then
    begin
      { `def f(self): return 1` on one line }
      ge := i;
      while not (Tokens[ge].Kind in [tkNewline, tkEOF]) do Inc(ge);
      Inc(ge);
    end;
    PySubDocTok(i, lo, line, b);
    hasDoc := b.T[0].Kind = tkString;
    doc := '';
    if hasDoc then
      for k := 0 to b.T[0].SLen - 1 do AppendChar(doc, TokChars[b.T[0].SOffset + k]);
    PyTbInit(b);
    Str(line, id);
    id := id + '_' + nm;
    slf := '_pxxself';
    p := i + 3;
    if not isStatic and (Tokens[p].Kind = tkIdent) then slf := PyLexTokText(p);
    { an operator method is called by its signature }
    PyTbInit(dunPars); PyTbInit(dunArgs);
    isDun := False;
    if (Copy(nm, 1, 2) = '__') and not isStatic and (nm <> '__init__') and (nm <> '__call__') then
      isDun := PySubPassOn(i, line, dunPars, dunArgs);
    { ahead of the class }
    PyTbInit(pre);
    PyTbAdd(pre, tkFunction, 'def', line);
    Id_(pre, '__pxxdec9000' + id);
    if isStatic then
      for k := i + 2 to ge - 1 do PyTbTok(pre, Tokens[k])
    else
    begin
      { with the parameters of the def where its defaults are plain values: the
        decorator may ask for the signature }
      full := False;
      PyTbInit(sPars); PyTbInit(sArgs);
      if not isDun and not isProp and not isSet then full := PySubPassOn(i, line, sPars, sArgs);
      for k := 0 to sPars.N - 2 do
        if (sPars.T[k].Kind = tkAssign) and (sPars.T[k + 1].Kind = tkIdent) then full := False;
      if full then
      begin
        Op_(pre, tkLParen); Id_(pre, slf);
        if sPars.N > 0 then Op_(pre, tkComma);
        PyTbCat(pre, sPars);
        Op_(pre, tkRParen);
      end
      else Pars_(pre, True);
      Head_(pre);
      Id_(pre, slf); Op_(pre, tkDot); Id_(pre, '_pxxraw_' + id);
      if full then
      begin
        Op_(pre, tkLParen);
        PyTbCat(pre, sArgs);
        Op_(pre, tkRParen);
      end
      else Args_(pre);
      Tail_(pre);
    end;
    Id_(pre, '_pxxdeco_' + id);
    Op_(pre, tkAssign);
    nOpen := 0;
    for d := 0 to nUser - 1 do Deco_(userAt[d] + 1, userEnd[d]);
    Id_(pre, '__pxxdec9000' + id);
    for d := 1 to nOpen do Op_(pre, tkRParen);
    Op_(pre, tkNewline);
    { in the class }
    if not isStatic then
    begin
      if isClass then
      begin
        Op_(b, tkAt); Id_(b, 'classmethod'); Op_(b, tkNewline);
      end;
      PyTbTok(b, Tokens[i]);
      Id_(b, '_pxxraw_' + id);
      for k := i + 2 to ge - 1 do PyTbTok(b, Tokens[k]);
    end;
    for d := 0 to nKeep - 1 do
      for k := keepAt[d] to keepEnd[d] do PyTbTok(b, Tokens[k]);
    PyTbTok(b, Tokens[i]);
    PyTbTok(b, Tokens[i + 1]);
    Pars_(b, not isStatic);
    Head_(b);
    Id_(b, '_pxxdeco_' + id);
    if isStatic then Args_(b)
    else
    begin
      Op_(b, tkLParen);
      Id_(b, slf);
      if isDun then
      begin
        if dunArgs.N > 0 then Op_(b, tkComma);
        PyTbCat(b, dunArgs);
      end
      else if isSet then begin Op_(b, tkComma); Id_(b, '_pxxv'); end
      else if not isProp then
      begin
        Op_(b, tkComma);
        Op_(b, tkStar); Id_(b, '_pxxa'); Op_(b, tkComma);
        Op_(b, tkStar); Op_(b, tkStar); Id_(b, '_pxxk');
      end;
      Op_(b, tkRParen);
    end;
    Tail_(b);
    { the attributes a decorator stored are the method's }
    if (asks or PySubReadsThrough(nm, lo)) and not isProp and not isSet and (PySubOuter(c, lo) < 0) then
    begin
      PySubSnippet('pymeth_attrs(' + PyLexTokText(c + 1) + ', "' + nm + '", _pxxdeco_' + id + ')'#10, line, dunPars);
      while dunPars.T[dunPars.N - 1].Kind <> tkNewline do Dec(dunPars.N);
      PyTbInsert(PyNcEnd(c), dunPars);
    end;
    RemoveTokens(d0, ge - d0);
    PyTbInsert(d0, b);
    { the outermost class around it }
    cc := c;
    while PySubInClassBody(cc, lo) do cc := PySubOuter(cc, lo);
    { the methods are met last one first, their decorators run in order }
    if cc <> preCls then preN := 0;
    PyTbInsert(PySubDecorated(cc, lo) - preN, pre);
    preN := preN + pre.N;
    preCls := cc + pre.N;
    i := d0 + pre.N;
  end;
end;

{ `super().m(a)[0]`, `super().p.x`: in brackets of its own, which is where the
  parser takes what follows }
procedure PySubSuper(lo: Integer);
var i, c, e, line: Integer; b: TPyTokBuf;
begin
  for i := TokCount - 6 downto lo do
  begin
    if not PyNcIs(i, 'super') or (Tokens[i + 1].Kind <> tkLParen) then Continue;
    c := PySubClose(i + 1);
    if (Tokens[c + 1].Kind <> tkDot) or (Tokens[c + 2].Kind <> tkIdent) then Continue;
    e := c + 2;
    if Tokens[e + 1].Kind = tkLParen then e := PySubClose(e + 1);
    if not (Tokens[e + 1].Kind in [tkDot, tkLBrack]) then Continue;
    line := Tokens[i].Line;
    PyTbInit(b); PyTbAdd(b, tkRParen, '', line); PyTbInsert(e + 1, b);
    PyTbInit(b); PyTbAdd(b, tkLParen, '', line); PyTbInsert(i, b);
  end;
end;

{ Is k, outside brackets, where a comparison starts or ends? }
function PySubCmpEdge(k: Integer): Boolean;
begin
  Result := (Tokens[k].Kind in [tkAnd, tkOr, tkIf, tkElse, tkWhile, tkExit, tkComma, tkColon,
              tkSemicolon, tkNewline, tkIndent, tkDedent, tkEOF, tkAssign, tkPlusEq, tkMinusEq,
              tkStarEq, tkSlashEq, tkModEq, tkTrueDivEq]) or
            ((Tokens[k].Kind = tkNot) and not PySubIsIn(k + 1) and not PyNcIs(k - 1, 'is')) or
            PySubIsFor(k) or PyNcIs(k, 'elif') or PyNcIs(k, 'assert') or PyNcIs(k, 'return') or
            PyNcIs(k, 'yield') or PyNcIs(k, 'lambda') or PyNcIs(k, 'if') or PyNcIs(k, 'else') or
            PyNcIs(k, 'while') or PyNcIs(k, 'and') or PyNcIs(k, 'or') or PyNcIs(k, 'print');
end;

{ `x in t == t` is `(x in t) and (t == t)`, the middle evaluated once. A chain
  of the ordering operators alone is the parser's; one with `in` or `is` in it
  becomes that. }
procedure PySubCmpMix(lo: Integer);
const MAXOPS = 16;
var i, k, s, e, br, n, j, line, a, z: Integer;
    opAt, opLen: array[0..MAXOPS - 1] of Integer;
    b, t: TPyTokBuf; nm, num, prev: AnsiString;
begin
  i := lo + 1;
  while i < TokCount - 1 do
  begin
    if not (PySubIsIn(i) or PyNcIs(i, 'is')) then begin Inc(i); Continue; end;
    s := i; br := 0;
    while s > lo do
    begin
      if Tokens[s - 1].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(br)
      else if Tokens[s - 1].Kind in [tkLParen, tkLBrack, tkBegin] then
      begin
        if br = 0 then Break;
        Dec(br);
      end
      else if (br = 0) and PySubCmpEdge(s - 1) then Break;
      Dec(s);
    end;
    if (s > lo) and PySubIsFor(s - 1) then begin Inc(i); Continue; end;
    n := 0; br := 0; e := s;
    while e < TokCount do
    begin
      if Tokens[e].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
      else if Tokens[e].Kind in [tkRParen, tkRBrack, tkEnd] then
      begin
        if br = 0 then Break;
        Dec(br);
      end
      else if br = 0 then
      begin
        if PySubCmpEdge(e) then Break;
        if (Tokens[e].Kind in [tkEq, tkNeq, tkLt, tkLe, tkGt, tkGe, tkNot]) or
           PySubIsIn(e) or PyNcIs(e, 'is') then
        begin
          if n = MAXOPS then Break;
          opAt[n] := e;
          opLen[n] := 1;
          if (Tokens[e].Kind = tkNot) or (PyNcIs(e, 'is') and (Tokens[e + 1].Kind = tkNot)) then opLen[n] := 2;
          e := e + opLen[n] - 1;
          Inc(n);
        end;
      end;
      Inc(e);
    end;
    if (n < 2) or (n = MAXOPS) then begin Inc(i); Continue; end;
    line := Tokens[i].Line;
    PyTbInit(b);
    PyTbAdd(b, tkLParen, '', line);
    prev := '';
    for j := 0 to n - 1 do
    begin
      if j > 0 then PyTbAdd(b, tkAnd, 'and', line);
      PyTbAdd(b, tkLParen, '', line);
      { the left operand: as written, or the one the comparison before read }
      if j = 0 then a := s else a := opAt[j - 1] + opLen[j - 1];
      if prev <> '' then PyTbAdd(b, tkIdent, prev, line)
      else for k := a to opAt[j] - 1 do PyTbTok(b, Tokens[k]);
      for k := opAt[j] to opAt[j] + opLen[j] - 1 do PyTbTok(b, Tokens[k]);
      a := opAt[j] + opLen[j];
      if j = n - 1 then z := e else z := opAt[j + 1];
      prev := '';
      if (j < n - 1) and (z - a > 1) then
      begin
        Str(a, num);
        nm := '_pxxch_' + num;
        PySubSnippet('(' + nm + ' := 0)' + #10, line, t);
        for k := 0 to t.N - 1 do
          if (t.T[k].Kind <> tkNewline) and (t.T[k].Kind <> tkEOF) and (t.T[k].Kind <> tkRParen) and
             (k < 4) then PyTbTok(b, t.T[k]);
        for k := a to z - 1 do PyTbTok(b, Tokens[k]);
        PyTbAdd(b, tkRParen, '', line);
        prev := nm;
      end
      else
        for k := a to z - 1 do PyTbTok(b, Tokens[k]);
      PyTbAdd(b, tkRParen, '', line);
    end;
    PyTbAdd(b, tkRParen, '', line);
    RemoveTokens(s, e - s);
    PyTbInsert(s, b);
    i := s + 1;
  end;
end;

{ `o[a:b] += v`: the slice, bound to a name, is added to and stored back. What
  is not a name or a number is evaluated once, into a name of its own. }
procedure PySubSliceAug(lo: Integer);
var i, o, c, st, e, br, k, p, part, line, op: Integer; b, sub: TPyTokBuf; num: AnsiString; sliced: Boolean;

  { tokens [x, y) for later use: themselves, or a name they are bound to first }
  procedure Take(x, y: Integer; const how: AnsiString; var into: TPyTokBuf);
  var q: Integer;
  begin
    if y <= x then Exit;
    if (y - x = 1) and (Tokens[x].Kind in [tkIdent, tkInteger, tkNil]) then
    begin
      PyTbTok(into, Tokens[x]);
      Exit;
    end;
    PyTbAdd(b, tkIdent, '_pxxsa' + how + num, line);
    PyTbAdd(b, tkAssign, '', line);
    for q := x to y - 1 do PyTbTok(b, Tokens[q]);
    PyTbAdd(b, tkSemicolon, '', line);
    PyTbAdd(into, tkIdent, '_pxxsa' + how + num, line);
  end;

begin
  i := TokCount - 2;
  while i > lo + 2 do
  begin
    if not (Tokens[i].Kind in [tkPlusEq, tkStarEq]) or (Tokens[i - 1].Kind <> tkRBrack) then
    begin Dec(i); Continue; end;
    c := i - 1; o := c; br := 0; sliced := False;
    while o > lo do
    begin
      if Tokens[o].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(br)
      else if Tokens[o].Kind in [tkLParen, tkLBrack, tkBegin] then
      begin
        Dec(br);
        if br = 0 then Break;
      end
      else if br = 1 then
      begin
        if Tokens[o].Kind = tkColon then sliced := True
        else if Tokens[o].Kind = tkComma then begin sliced := False; Break; end;
      end;
      Dec(o);
    end;
    if not sliced or (Tokens[o].Kind <> tkLBrack) then begin Dec(i); Continue; end;
    st := o; br := 0;
    while (st > lo) and not ((br = 0) and (Tokens[st - 1].Kind in [tkNewline, tkSemicolon, tkColon, tkIndent, tkDedent])) do
    begin
      if Tokens[st - 1].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(br)
      else if Tokens[st - 1].Kind in [tkLParen, tkLBrack, tkBegin] then Dec(br);
      if br < 0 then Break;
      Dec(st);
    end;
    if br < 0 then begin Dec(i); Continue; end;
    e := i + 1;
    while not (Tokens[e].Kind in [tkNewline, tkSemicolon, tkEOF, tkDedent]) do Inc(e);
    line := Tokens[i].Line;
    Str(i, num);
    PyTbInit(b); PyTbInit(sub);
    Take(st, o, 'o', sub);
    PyTbAdd(sub, tkLBrack, '', line);
    p := o + 1; br := 0; part := 0;
    for k := o + 1 to c do
    begin
      if (br = 0) and ((k = c) or (Tokens[k].Kind = tkColon)) then
      begin
        case part of
          0: Take(p, k, 'a', sub);
          1: Take(p, k, 'b', sub);
        else Take(p, k, 'c', sub);
        end;
        PyTbTok(sub, Tokens[k]);
        p := k + 1;
        Inc(part);
      end
      else if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
      else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br);
    end;
    PyTbAdd(b, tkIdent, '_pxxsav' + num, line);
    PyTbAdd(b, tkAssign, '', line);
    PyTbCat(b, sub);
    PyTbAdd(b, tkSemicolon, '', line);
    PyTbAdd(b, tkIdent, '_pxxsav' + num, line);
    for op := i to e - 1 do PyTbTok(b, Tokens[op]);
    PyTbAdd(b, tkSemicolon, '', line);
    PyTbCat(b, sub);
    PyTbAdd(b, tkAssign, '', line);
    PyTbAdd(b, tkIdent, '_pxxsav' + num, line);
    RemoveTokens(st, e - st);
    PyTbInsert(st, b);
    i := st - 1;
  end;
end;

{ A class over a builtin with an `__eq__` and no `__ne__` has the builtin's
  `!=`, which compares the contents. }
procedure PySubBuiltinNe(lo: Integer);
var i, k, d, e, at, line: Integer; hasNe: Boolean; b: TPyTokBuf; base, shown: AnsiString;
begin
  i := TokCount - 6;
  while i >= lo do
  begin
    if (Tokens[i].Kind = tkFunction) and PyNcIs(i + 1, '__ne__') then PyNeSeen := True;
    if (Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkLParen) and
       (Tokens[i + 4].Kind = tkRParen) and (Tokens[i + 5].Kind = tkColon) then
    begin
      base := PyLexTokText(i + 3);
      e := PyNcEnd(i);
      if (e > 0) and ((base = 'tuple') or (base = 'list') or (base = 'dict') or (base = 'set') or
                      (base = 'frozenset')) then
      begin
        at := -1; hasNe := False; d := 0;
        for k := i + 6 to e - 1 do
          if Tokens[k].Kind = tkIndent then Inc(d)
          else if Tokens[k].Kind = tkDedent then Dec(d)
          else if (d = 1) and PyNcIs(k, '__eq__') then at := k - 1
          else if (d = 1) and PyNcIs(k, '__ne__') then hasNe := True;
        if (at > 0) and not hasNe and (Tokens[at].Kind = tkFunction) then
        begin
          line := Tokens[at].Line;
          { tuple(t) is t itself, of its own class }
          shown := base;
          if base = 'tuple' then base := 'list'
          else if base = 'frozenset' then base := 'set';
          PySubSnippet('def __ne__(self, _pxxo):' + #10 + ' return not isinstance(_pxxo, ' + shown + ') or ' +
                       base + '(self) != ' + base + '(_pxxo)' + #10, line, b);
          k := PyNcEnd(at);
          if k < 0 then   { a body on the def's own line }
          begin
            k := at;
            while not (Tokens[k].Kind in [tkNewline, tkEOF]) do Inc(k);
            Inc(k);
          end;
          PyTbInsert(k, b);
          PyNeSeen := True;
        end;
      end;
    end;
    Dec(i);
  end;
end;

{ `f(1)[g()] = f(2)[h()] = v` is `t = v; f(1)[g()] = t; f(2)[h()] = t`: the
  value first, then the targets from left to right. The parser's own chain arm
  does that for targets it can name; this is for one with a call in it, and
  for one that unpacks: `p = x, y = f()`. }
procedure PySubCallChain(lo: Integer);
var i, k, e, n, d, line, from: Integer; call, many, comma: Boolean; num: AnsiString; b: TPyTokBuf;
begin
  if lo < 0 then lo := 0;
  i := TokCount - 6;
  while i >= lo do
  begin
    if (Tokens[i].Kind in [tkIdent, tkLParen, tkLBrack, tkStar]) and
       ((i = lo) or (Tokens[i - 1].Kind in [tkNewline, tkSemicolon, tkIndent, tkDedent, tkColon])) then
    begin
      k := i;
      n := 0;
      d := 0;
      e := -1;
      call := False;
      many := Tokens[i].Kind <> tkIdent;   { a target of several }
      comma := False;
      while not (Tokens[k].Kind in [tkNewline, tkEOF]) do
      begin
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then
        begin
          if Tokens[k].Kind = tkLParen then call := True;
          Inc(d);
        end
        else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then
        begin
          Dec(d);
          if d < 0 then begin n := 0; Break; end;
        end
        else if d = 0 then
        begin
          if Tokens[k].Kind = tkSemicolon then Break;
          if Tokens[k].Kind = tkColon then begin n := 0; Break; end;
          if Tokens[k].Kind = tkComma then comma := True;
          if Tokens[k].Kind = tkAssign then
          begin
            Inc(n);
            e := k;
            if comma or (Tokens[k + 1].Kind in [tkLParen, tkLBrack, tkStar]) then
            begin
              { `(` may as well begin the value }
              if comma then many := True
              else
              begin
                from := PySubLineEnd(k);
                line := PySubClose(k + 1);
                if (line > 0) and (line < from) and (Tokens[line + 1].Kind = tkAssign) then many := True;
              end;
            end;
            comma := False;
          end;
        end;
        Inc(k);
      end;
      if (n >= 2) and call then
      begin
        { a call in a target, not only in the value }
        call := False;
        for d := i to e do
          if Tokens[d].Kind = tkLParen then call := True;
      end;
      if (n >= 2) and (many or call and not comma) and (Tokens[k].Kind in [tkNewline, tkSemicolon]) then
      begin
        line := Tokens[i].Line;
        Str(i, num);
        PyTbInit(b);
        PyTbAdd(b, tkIdent, '_pxxca_' + num, line);
        PyTbAdd(b, tkAssign, '', line);
        for from := e + 1 to k - 1 do PyTbTok(b, Tokens[from]);
        PyTbAdd(b, tkSemicolon, '', line);
        d := 0;
        for from := i to e do
        begin
          if Tokens[from].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
          else if Tokens[from].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d);
          PyTbTok(b, Tokens[from]);
          { `[p, q] = t`: as `(p, q) = t` }
          if (Tokens[from].Kind = tkLBrack) and ((from = i) or (d = 1) and (Tokens[from - 1].Kind = tkAssign)) then
            b.T[b.N - 1].Kind := tkLParen
          else if (Tokens[from].Kind = tkRBrack) and (Tokens[from + 1].Kind = tkAssign) and (d = 0) then
          begin
            n := from;
            while (n > i) and (PySubClose(n) <> from) do Dec(n);
            { not that of `d[k]` }
            if (n = i) or (Tokens[n - 1].Kind = tkAssign) then b.T[b.N - 1].Kind := tkRParen;
          end;
          if (d = 0) and (Tokens[from].Kind = tkAssign) then
          begin
            PyTbAdd(b, tkIdent, '_pxxca_' + num, line);
            if from < e then PyTbAdd(b, tkSemicolon, '', line);
          end;
        end;
        RemoveTokens(i, k - i);
        PyTbInsert(i, b);
      end;
    end;
    Dec(i);
  end;
end;

{ A def named as a parameter of the def around it is an assignment to that
  parameter: `if key is None: def key(x): ..` becomes `def _pxxpd_12_key(x): ..`
  and `key = _pxxpd_12_key` behind it. }
function PySubHasParam(f: Integer; const nm: AnsiString): Boolean; forward;

procedure PySubParamDefs(lo: Integer);
var i, o, e, body: Integer; nm, num: AnsiString; b: TPyTokBuf;
begin
  i := TokCount - 6;
  while i > lo do
  begin
    if (Tokens[i].Kind = tkFunction) and (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkLParen) and
       (Tokens[i - 1].Kind in [tkNewline, tkSemicolon, tkIndent, tkDedent]) then
    begin
      o := PySubOuter(i, lo);
      while (o >= 0) and not (Tokens[o].Kind in [tkFunction, tkClass]) do o := PySubOuter(o, lo);
      nm := PyLexTokText(i + 1);
      { of a def further out: that one would be taken for the name }
      if (o >= 0) and (Tokens[o].Kind = tkFunction) then
        while (o >= 0) and not ((Tokens[o].Kind = tkFunction) and PySubHasParam(o, nm)) do o := PySubOuter(o, lo);
      if (o >= 0) and (Tokens[o].Kind = tkFunction) and PySubHasParam(o, nm) and (PySubDecorated(i, lo) = i) then
      begin
        body := i;
        e := PyDefBlockEnd(i, body);
        if (e > i) and (Tokens[e].Kind in [tkNewline, tkDedent]) then
        begin
          Str(i + 100, num);
          num := '_pxxpd_' + num + '_' + nm;
          PyTbInit(b);
          PyTbAdd(b, tkIdent, nm, Tokens[i].Line);
          PyTbAdd(b, tkAssign, '', Tokens[i].Line);
          PyTbAdd(b, tkIdent, num, Tokens[i].Line);
          PyTbAdd(b, tkNewline, '', Tokens[i].Line);
          PyTbInsert(e + 1, b);
          PyNcSetName(i + 1, num);
        end;
      end;
    end;
    Dec(i);
  end;
end;

{ `mod.Cls.attr, z = 1, 2`, `mod.x, z = ..`: the unpacking parser takes a name, an attribute and
  a subscript. A module in front goes through a name of its own. }
procedure PySubModTargets(lo: Integer);
var i, k, e, br, line, len: Integer; b: TPyTokBuf; nm, num: AnsiString; many: Boolean;
begin
  i := TokCount - 6;
  while i > lo do
  begin
    len := 5;
    if Tokens[i + 3].Kind <> tkDot then len := 3;
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkDot) and (Tokens[i + 2].Kind = tkIdent) and
       ((len = 3) or (Tokens[i + 4].Kind = tkIdent)) and
       (Tokens[i + len].Kind in [tkComma, tkAssign]) and
       ((Tokens[i - 1].Kind in [tkNewline, tkSemicolon, tkIndent, tkDedent]) or (Tokens[i - 1].Kind = tkComma)) and
       PyNameIsImportedModule(PyLexTokText(i), lo, TokCount) then
    begin
      { back to the start of the statement and on to its `=`, no brackets }
      many := Tokens[i + len].Kind = tkComma;
      k := i - 1;
      while (k > lo) and not (Tokens[k].Kind in [tkNewline, tkSemicolon, tkIndent, tkDedent, tkColon, tkAssign,
                                                 tkLParen, tkLBrack, tkBegin]) do
      begin
        if Tokens[k].Kind = tkComma then many := True;
        Dec(k);
      end;
      if (Tokens[k].Kind in [tkNewline, tkSemicolon, tkIndent, tkDedent]) and many and
         not (Tokens[k + 1].Kind in [tkUses, tkExit]) then
      begin
        e := i + len;
        while not (Tokens[e].Kind in [tkNewline, tkSemicolon, tkEOF, tkAssign, tkLParen, tkLBrack, tkBegin]) do Inc(e);
        if Tokens[e].Kind = tkAssign then
        begin
          br := 0;
          while not (Tokens[e].Kind in [tkNewline, tkSemicolon, tkEOF, tkDedent]) do Inc(e);
          line := Tokens[i].Line;
          Str(i, num);
          nm := '_pxxmt_' + num;
          PyTbInit(b);
          PyTbAdd(b, tkSemicolon, '', line);
          for br := i to i + len - 1 do PyTbTok(b, Tokens[br]);
          PyTbAdd(b, tkAssign, '', line);
          PyTbAdd(b, tkIdent, nm, line);
          PyTbInsert(e, b);
          PyTbInit(b);
          PyTbAdd(b, tkIdent, nm, line);
          RemoveTokens(i, len);
          PyTbInsert(i, b);
        end;
      end;
    end;
    Dec(i);
  end;
end;

{ `for i in xs: n = n * i` at module level, on one line, becomes the block it
  abbreviates: the passes that type module names look for a statement at the
  start of a line, and took a name bound here for one that never changes. }
procedure PySubOneLineSuites(lo: Integer);
var i, c, e, br, d, w: Integer; b: TPyTokBuf; hdr, cls: Boolean;

  { a `;` behind a lambda on this line: PySubLambdaSemis needs the block }
  function LamSemi(k: Integer): Boolean;
  var lam: Boolean;
  begin
    Result := False;
    lam := False;
    while (k < TokCount) and not (Tokens[k].Kind in [tkNewline, tkEOF]) do
    begin
      if PyNcIs(k, 'lambda') then lam := True
      else if lam and (Tokens[k].Kind = tkSemicolon) then begin Result := True; Exit; end;
      Inc(k);
    end;
  end;

begin
  i := lo;
  d := 0;          { inside this many blocks of a def }
  w := 0;
  while i < TokCount - 2 do
  begin
    if Tokens[i].Kind = tkIndent then begin if d > 0 then Inc(d); end
    else if Tokens[i].Kind = tkDedent then begin if d > 0 then Dec(d); end;
    if d = 1 then d := 0;
    if (i > lo) and not (Tokens[i - 1].Kind in [tkNewline, tkIndent, tkDedent]) then
    begin Inc(i); Continue; end;
    { in a def only the clauses of a try: the import walk looks for their blocks }
    if (d > 0) and not (Tokens[i].Kind in [tkTry, tkExcept, tkElse, tkFinally]) and not LamSemi(i) or
       (Tokens[i].Kind in [tkNewline, tkIndent, tkDedent]) then begin Inc(i); Continue; end;
    hdr := (Tokens[i].Kind in [tkIf, tkElse, tkWhile, tkTry, tkExcept, tkFinally, tkFor]) or
           PyNcIs(i, 'for') or PyNcIs(i, 'elif') or PyNcIs(i, 'with');
    if not (hdr or (Tokens[i].Kind in [tkFunction, tkClass])) then begin Inc(i); Continue; end;
    { the colon that ends the header }
    c := i + 1; br := 0; w := 0;
    while (c < TokCount) and not (Tokens[c].Kind in [tkNewline, tkEOF]) do
    begin
      if Tokens[c].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
      else if Tokens[c].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
      else if br = 0 then
      begin
        if PyNcIs(c, 'lambda') then Inc(w)
        else if Tokens[c].Kind = tkColon then
        begin
          if w = 0 then Break;
          Dec(w);
        end;
      end;
      Inc(c);
    end;
    if (c >= TokCount - 1) or (Tokens[c].Kind <> tkColon) then begin Inc(i); Continue; end;
    if Tokens[c + 1].Kind = tkNewline then
    begin
      if d > 0 then begin i := c + 1; Continue; end;
      cls := Tokens[i].Kind = tkClass;
      i := c + 1;
      while (i < TokCount - 1) and (Tokens[i].Kind = tkNewline) do Inc(i);
      if not hdr and not cls and (Tokens[i].Kind = tkIndent) then begin d := 2; Inc(i); end;
      Continue;
    end;
    e := c + 1;
    while (e < TokCount) and not (Tokens[e].Kind in [tkNewline, tkEOF]) do Inc(e);
    if not hdr or (Tokens[e].Kind <> tkNewline) then begin i := e; Continue; end;
    PyTbInit(b);
    PyTbAdd(b, tkDedent, '', Tokens[e].Line);
    PyTbInsert(e + 1, b);
    PyTbInit(b);
    PyTbAdd(b, tkNewline, '', Tokens[c].Line);
    PyTbAdd(b, tkIndent, '', Tokens[c].Line);
    PyTbInsert(c + 1, b);
    i := e + 4;
  end;
end;

function PySubStatic(a, z, lo: Integer): Integer;
{ The value of the condition Tokens[a..z-1] when it is known before the program
  runs: 1, 0, or -1. }
var i, n: Integer; w: AnsiString; v: Int64;
begin
  Result := -1;
  if a >= z then Exit;
  if Tokens[a].Kind = tkNot then
  begin
    n := PySubStatic(a + 1, z, lo);
    if n >= 0 then Result := 1 - n;
    Exit;
  end;
  if z = a + 1 then
  begin
    case Tokens[a].Kind of
      tkTrue: Result := 1;
      tkFalse: Result := 0;
      tkInteger: Result := Ord(Tokens[a].IVal <> 0);
      tkIdent:
        begin
          w := PyLexTokText(a);
          if w = 'TYPE_CHECKING' then begin Result := 0; Exit; end;
          { a module name with one binding, `FLAG = True` before this }
          n := 0;
          for i := lo to TokCount - 2 do
            if (Tokens[i].Kind = tkIdent) and PyNcIs(i, w) and (Tokens[i + 1].Kind <> tkColon) then
              if PyNcLineStart(i, lo) and (Tokens[i + 1].Kind = tkAssign) and
                 (Tokens[i + 2].Kind in [tkTrue, tkFalse]) and (Tokens[i + 3].Kind = tkNewline) and
                 (PySubOuter(i, lo) < 0) and (i < a) then
              begin
                if n > 0 then begin Result := -1; Exit; end;
                Inc(n);
                Result := Ord(Tokens[i + 2].Kind = tkTrue);
              end
              else if (Tokens[i + 1].Kind in [tkAssign, tkComma]) or
                      ((i > lo) and ((Tokens[i - 1].Kind in [tkFunction, tkClass, tkUses, tkComma]) or
                                     PyNcIs(i - 1, 'as') or PyNcIs(i - 1, 'for') or PyNcIs(i - 1, 'global'))) or
                      (Tokens[i + 2].Kind = tkAssign) then
              begin
                Result := -1;
                Exit;
              end;
        end;
    end;
    Exit;
  end;
  { `sys.platform == "win32"`, `os.name == "nt"`: no target is Windows }
  if (z = a + 5) and (Tokens[a + 1].Kind = tkDot) and (Tokens[a + 3].Kind in [tkEq, tkNeq]) and
     (Tokens[a + 4].Kind = tkString) then
  begin
    w := GetTokenStr(a + 4);
    if PyNcIs(a, 'sys') and PyNcIs(a + 2, 'platform') and ((w = 'win32') or (w = 'cygwin')) or
       PyNcIs(a, 'os') and PyNcIs(a + 2, 'name') and (w = 'nt') then
    begin
      n := lo;
      if n < 0 then n := 0;
      for i := n to TokCount - 4 do
        if (Tokens[i + 3].Kind = tkAssign) and (Tokens[i + 1].Kind = tkDot) and PyNcIs(i, PyLexTokText(a)) and
           PyNcIs(i + 2, PyLexTokText(a + 2)) then Exit;
      Result := Ord(Tokens[a + 3].Kind = tkNeq);
    end;
    Exit;
  end;
  { `sys.version_info[0] == 3`, `sys.version_info[:2] >= (3, 4)`, `sys.version_info.major < 3` }
  if (z > a + 5) and PyNcIs(a, 'sys') and (Tokens[a + 1].Kind = tkDot) and PyNcIs(a + 2, 'version_info') and
     (Tokens[a + 3].Kind in [tkLBrack, tkDot]) then
  begin
    n := 0;
    i := a + 5;
    if (Tokens[a + 3].Kind = tkDot) and PyNcIs(a + 4, 'major') then n := 1
    else if (Tokens[a + 3].Kind = tkLBrack) and (Tokens[a + 4].Kind = tkInteger) and (Tokens[a + 4].IVal = 0) and
            (Tokens[a + 5].Kind = tkRBrack) then begin n := 1; i := a + 6; end
    else if Tokens[a + 3].Kind = tkLBrack then
    begin
      i := a + 4;
      if (Tokens[i].Kind = tkInteger) and (Tokens[i].IVal = 0) then Inc(i);
      if (Tokens[i].Kind = tkColon) and (Tokens[i + 1].Kind = tkInteger) and (Tokens[i + 1].IVal = 2) and
         (Tokens[i + 2].Kind = tkRBrack) then begin n := 2; i := i + 3; end;
    end;
    if (n = 1) and (z = i + 2) and (Tokens[i + 1].Kind = tkInteger) then v := Tokens[i + 1].IVal - 3
    else if (n = 2) and (z = i + 6) and (Tokens[i + 1].Kind = tkLParen) and (Tokens[i + 2].Kind = tkInteger) and
            (Tokens[i + 3].Kind = tkComma) and (Tokens[i + 4].Kind = tkInteger) and (Tokens[i + 5].Kind = tkRParen) then
      v := Tokens[i + 2].IVal * 256 + Tokens[i + 4].IVal - (3 * 256 + 9)
    else Exit;
    case Tokens[i].Kind of
      tkEq: Result := Ord(v = 0);
      tkNeq: Result := Ord(v <> 0);
      tkGe: Result := Ord(v <= 0);
      tkGt: Result := Ord(v < 0);
      tkLt: Result := Ord(v > 0);
      tkLe: Result := Ord(v >= 0);
    end;
    Exit;
  end;
  if (z = a + 3) and PyNcIs(a, 'typing') and (Tokens[a + 1].Kind = tkDot) and PyNcIs(a + 2, 'TYPE_CHECKING') then
    Result := 0
  else if (z = a + 9) and PyNcIs(a, 'sys') and (Tokens[a + 1].Kind = tkDot) and PyNcIs(a + 2, 'version_info') and
          (Tokens[a + 4].Kind = tkLParen) and (Tokens[a + 5].Kind = tkInteger) and (Tokens[a + 6].Kind = tkComma) and
          (Tokens[a + 7].Kind = tkInteger) and (Tokens[a + 8].Kind = tkRParen) then
  begin
    { PYVER_HEX in pylib: 3.9 }
    v := Tokens[a + 5].IVal * 256 + Tokens[a + 7].IVal;
    if Tokens[a + 3].Kind = tkGe then Result := Ord(3 * 256 + 9 >= v)
    else if Tokens[a + 3].Kind = tkLt then Result := Ord(3 * 256 + 9 < v);
  end
  else if ((z = a + 8) or (z = a + 11)) and PyNcIs(a, 'sys') and (Tokens[a + 1].Kind = tkDot) and
          PyNcIs(a + 2, 'version_info') and (Tokens[a + 4].Kind = tkLParen) and (Tokens[a + 5].Kind = tkInteger) and
          (Tokens[a + 6].Kind = tkComma) and (Tokens[z - 1].Kind = tkRParen) then
  begin
    { `(3,)`, and `(3, 0, 0)`: longer than either, never equal }
    v := Tokens[a + 5].IVal * 256;
    if z = a + 11 then
    begin
      if (Tokens[a + 7].Kind <> tkInteger) or (Tokens[a + 9].Kind <> tkInteger) then Exit;
      v := v + Tokens[a + 7].IVal;
      if v = 3 * 256 + 9 then Exit;
    end;
    if Tokens[a + 3].Kind in [tkGe, tkGt] then Result := Ord(3 * 256 + 9 > v)
    else if Tokens[a + 3].Kind in [tkLt, tkLe] then Result := Ord(3 * 256 + 9 < v);
  end;
end;

procedure PySubUnwrap(k: Integer);
{ `if x:` or `else:` at k whose suite is an indented block: only the statements
  of the block stay. }
var e, c: Integer;
begin
  e := PyNcEnd(k);
  c := k;
  while Tokens[c].Kind <> tkIndent do Inc(c);
  RemoveTokens(e - 1, 1);
  RemoveTokens(k, c + 1 - k);
end;

function PySubCheckGone(k: Integer): Boolean;
{ Is k an import, for the type checker alone, of a module that is not here? }
var j, level: Integer; path: AnsiString;
begin
  Result := False;
  j := k + 1;
  level := 0;
  path := '';
  while Tokens[j].Kind = tkDot do begin Inc(level); Inc(j); end;
  while (Tokens[j].Kind in [tkIdent, tkDot]) and not PyNcIs(j, 'as') do
  begin
    if Tokens[j].Kind = tkDot then path := path + '/' else path := path + PyLexTokText(j);
    Inc(j);
  end;
  if (path = '') or (Tokens[j].Kind = tkComma) then Exit;
  if (level = 0) and (Pos(':' + path + ':', ':typing:collections:collections/abc:abc:dataclasses:enum:types:') > 0) then Exit;
  Result := not PySubFindModule(path, level) and (PyMvText = '');
end;

procedure PySubCheckOnly(i, e: Integer);
{ `if TYPE_CHECKING:` at i, up to e, with imports and then type aliases, type
  variables and classes: those go behind the block, so that annotations know
  them. The imports stay under the if. }
var c, k, j, q, first: Integer; b: TPyTokBuf; w, gone, brought: AnsiString; stays, imp: Boolean;
begin
  gone := ':';
  brought := ':';
  c := i;
  while (c < e) and not (Tokens[c].Kind in [tkIndent, tkEOF]) do Inc(c);
  if (c >= e) or (Tokens[c].Kind <> tkIndent) or (Tokens[e - 1].Kind <> tkDedent) then Exit;
  { nothing of the block runs: only what an annotation may name stays }
  k := c + 1;
  while k < e - 1 do
  begin
    if Tokens[k].Kind = tkAt then Exit;
    q := -1;
    if (Tokens[k].Kind in [tkClass, tkFunction, tkIf, tkElse, tkFor, tkWhile, tkTry, tkExcept, tkFinally, tkWith]) or
       PyNcIs(k, 'elif') or PyNcIs(k, 'for') then q := PyNcEnd(k);
    if q < 0 then q := PySubLineEnd(k) + 1;
    if (q <= k) or (q > e - 1) then Exit;
    imp := (Tokens[k].Kind = tkUses) or PyNcIs(k, 'from');
    if imp then
    begin
      stays := not PySubCheckGone(k);
      if stays and not PyNcIs(k + 1, 'typing') and not PyNcIs(k + 1, 'typing_extensions') then
        for j := k + 1 to q - 1 do
          if Tokens[j].Kind = tkIdent then brought := brought + PyLexTokText(j) + ':';
    end
    else
    begin
      stays := (Tokens[k].Kind = tkClass) or
               (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind in [tkAssign, tkColon]);
      { `Q = Path`, a second name for what only this block imports }
      j := k + 2;
      while (Tokens[k + 1].Kind = tkAssign) and (Tokens[j].Kind in [tkIdent, tkDot]) do Inc(j);
      if (j > k + 2) and (Tokens[j].Kind = tkNewline) then stays := False;
      { a class over one of those is nothing but a name either }
      j := k + 2;
      while (Tokens[k].Kind = tkClass) and not (Tokens[j].Kind in [tkColon, tkNewline, tkEOF]) do
      begin
        if (Tokens[j].Kind = tkIdent) and (Pos(':' + PyLexTokText(j) + ':', brought) > 0) then stays := False;
        Inc(j);
      end;
      { one made of what is not here goes with it }
      for j := k + 1 to q - 1 do
        if (Tokens[j].Kind = tkIdent) and (Tokens[j - 1].Kind <> tkDot) and
           (Pos(':' + PyLexTokText(j) + ':', gone) > 0) then stays := False;
    end;
    if stays then k := q
    else
    begin
      if imp then
      begin
        for j := k + 1 to q - 1 do
          if Tokens[j].Kind = tkIdent then gone := gone + PyLexTokText(j) + ':';
      end
      else
      begin
        j := k;
        if Tokens[k].Kind = tkClass then j := k + 1;
        if Tokens[j].Kind = tkIdent then gone := gone + PyLexTokText(j) + ':';
      end;
      RemoveTokens(k, q - k);
      e := e - (q - k);
    end;
  end;
  if e - 1 = c + 1 then
  begin
    PyTbInit(b);
    PyTbAdd(b, tkIdent, 'pass', Tokens[i].Line);
    PyTbAdd(b, tkNewline, '', Tokens[i].Line);
    PyTbInsert(e - 1, b);
    PySubUnwrap(i);
    Exit;
  end;
  first := -1;
  k := c + 1;
  while k < e - 1 do
  begin
    q := -1;
    if Tokens[k].Kind = tkClass then q := PyNcEnd(k);
    if q < 0 then q := PySubLineEnd(k) + 1;
    if (Tokens[k].Kind = tkUses) or PyNcIs(k, 'from') then
    begin
      if first >= 0 then Exit;
    end
    else if Tokens[k].Kind = tkClass then
    begin
      if first < 0 then first := k;
    end
    else if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind in [tkAssign, tkColon]) then
    begin
      j := k + 1;
      while (j < q) and (Tokens[j].Kind <> tkAssign) do Inc(j);
      if j >= q then Exit;
      Inc(j);
      if not (Tokens[j].Kind in [tkIdent, tkString]) then Exit;
      while (Tokens[j].Kind = tkIdent) and (Tokens[j + 1].Kind = tkDot) do j := j + 2;
      w := ':' + PyLexTokText(j) + ':';
      if Tokens[j + 1].Kind = tkLParen then
        if Pos(w, ':TypeVar:ParamSpec:TypeVarTuple:NewType:') <= 0 then Exit;
      if first < 0 then first := k;
    end
    else Exit;
    k := q;
  end;
  if first < 0 then Exit;
  if first = c + 1 then
  begin
    PySubUnwrap(i);
    Exit;
  end;
  RemoveTokens(e - 1, 1);
  PyTbInit(b);
  PyTbAdd(b, tkDedent, '', Tokens[first].Line);
  PyTbInsert(first, b);
end;

procedure PySubCheckFalse(lo: Integer);
{ TYPE_CHECKING of typing is False. An `if False:` that PySubCheckOnly has left
  has the imports that annotations may name. }
var i, k: Integer; mine: Boolean; al: AnsiString;
begin
  mine := False;
  al := ':typing:';
  for i := lo + 1 to TokCount - 4 do
  begin
    if PyNcIs(i, 'from') and PyNcIs(i + 1, 'typing') and (Tokens[i + 2].Kind = tkUses) then
      for k := i + 3 to PySubLineEnd(i) - 1 do
        if PyNcIs(k, 'TYPE_CHECKING') and not PyNcIs(k + 1, 'as') then mine := True;
    if PyNcIs(i, 'typing') and PyNcIs(i + 1, 'as') and (Tokens[i - 1].Kind in [tkUses, tkComma]) then
      al := al + PyLexTokText(i + 2) + ':';
  end;
  if (lo = 0) and PyNcIs(0, 'from') and PyNcIs(1, 'typing') then
    for k := 3 to PySubLineEnd(0) - 1 do
      if PyNcIs(k, 'TYPE_CHECKING') and not PyNcIs(k + 1, 'as') then mine := True;
  for i := lo to TokCount - 3 do
    if PyNcIs(i, 'TYPE_CHECKING') and (Tokens[i + 1].Kind = tkAssign) and
       ((Tokens[i + 2].Kind <> tkFalse) or (Tokens[i + 3].Kind <> tkNewline)) then mine := False;
  i := lo + 1;
  while i < TokCount - 2 do
  begin
    if PyNcIs(i, 'TYPE_CHECKING') then
      if Tokens[i - 1].Kind = tkDot then
      begin
        if (i > lo + 2) and (Tokens[i - 2].Kind = tkIdent) and (Tokens[i - 3].Kind <> tkDot) and
           (Pos(':' + PyLexTokText(i - 2) + ':', al) > 0) then
        begin
          Tokens[i].Kind := tkFalse;
          RemoveTokens(i - 2, 2);
          i := i - 2;
        end;
      end
      else if mine and (Tokens[i + 1].Kind <> tkAssign) then
      begin
        k := i;
        while (k > lo) and not (Tokens[k].Kind in [tkNewline, tkSemicolon, tkUses]) do Dec(k);
        if Tokens[k].Kind <> tkUses then Tokens[i].Kind := tkFalse;
      end;
    Inc(i);
  end;
end;

procedure PySubKnownIfs(lo: Integer);
{ `if PY3:` where the module says `PY3 = sys.version_info[0] == 3`, and an `if
  TYPE_CHECKING:` that has an else, are the arm that runs. }
var i, k, n, v, p, e, line: Integer; yes, no, w, ofSys: AnsiString; b: TPyTokBuf; mine: Boolean;
begin
  ofSys := ':';
  i := lo;
  if i < 0 then i := 0;
  while i < TokCount - 4 do
  begin
    if PyNcIs(i, 'from') and PyNcIs(i + 1, 'sys') and (Tokens[i + 2].Kind = tkUses) then
    begin
      k := i + 3;
      while Tokens[k].Kind in [tkIdent, tkComma, tkLParen] do
      begin
        if (Tokens[k].Kind = tkIdent) and not PyNcIs(k + 1, 'as') and not PyNcIs(k - 1, 'as') then
          if not PyNcBinds(lo, TokCount, i, PySubLineEnd(i), PyLexTokText(k)) then ofSys := ofSys + PyLexTokText(k) + ':';
        Inc(k);
      end;
    end;
    Inc(i);
  end;
  yes := ':';
  no := ':';
  for i := lo to TokCount - 8 do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkAssign) and PyNcLineStart(i, lo) and
       (PyNcIs(i + 2, 'sys') or PyNcIs(i, 'TYPE_CHECKING')) and (PySubOuter(i, lo) < 0) then
    begin
      k := i + 2;
      while not (Tokens[k].Kind in [tkNewline, tkSemicolon, tkEOF]) do Inc(k);
      v := PySubStatic(i + 2, k, lo);
      if v < 0 then Continue;
      w := PyLexTokText(i);
      n := 0;
      for k := lo to TokCount - 2 do
        if (Tokens[k].Kind = tkIdent) and PyNcIs(k, w) and ((k = lo) or (Tokens[k - 1].Kind <> tkDot)) then
          if (Tokens[k + 1].Kind = tkAssign) or ((k > lo) and PyNcIs(k - 1, 'global')) then Inc(n);
      if n <> 1 then Continue;
      if v = 1 then yes := yes + w + ':' else no := no + w + ':';
    end;
  i := lo;
  while i < TokCount - 4 do
  begin
    if (Tokens[i].Kind = tkIf) and PyNcLineStart(i, lo) then
    begin
      e := PyNcEnd(i);
      if e > 0 then
      begin
        p := PySubTop(i + 1, e, tkColon, '');
        v := -1;
        k := i + 1;
        if Tokens[k].Kind = tkNot then Inc(k);
        mine := (p = k + 1) and (Tokens[k].Kind = tkIdent);
        if mine then
        begin
          w := ':' + PyLexTokText(k) + ':';
          if Pos(w, yes) > 0 then v := 1
          else if (Pos(w, no) > 0) or (w = ':TYPE_CHECKING:') then v := 0;
          { what only the type checker imports is the text of annotations }
          if (w = ':TYPE_CHECKING:') and not ((Tokens[e].Kind = tkElse) or PyNcIs(e, 'elif')) then
          begin
            v := -1;
            if k = i + 1 then PySubCheckOnly(i, e);
          end;
          if (v >= 0) and (k > i + 1) then v := 1 - v;
        end
        else if PyNcIs(k, 'sys') or PyNcIs(k, 'os') then v := PySubStatic(i + 1, p, lo)
        else if (PyNcIs(k, 'version_info') or PyNcIs(k, 'platform')) and (Pos(':' + PyLexTokText(k) + ':', ofSys) > 0) then
        begin
          { `from sys import version_info` }
          PyTbInit(b);
          PyTbAdd(b, tkIdent, 'sys', Tokens[k].Line);
          PyTbAdd(b, tkDot, '', Tokens[k].Line);
          PyTbInsert(k, b);
          v := PySubStatic(i + 1, p + 2, lo);
          RemoveTokens(k, 2);
        end
        else if (p = k + 3) and (Tokens[k + 1].Kind = tkDot) and PyNcIs(k + 2, 'TYPE_CHECKING') and
                not ((Tokens[e].Kind = tkElse) or PyNcIs(e, 'elif')) then PySubCheckOnly(i, e);
        if v = 1 then
        begin
          while (Tokens[e].Kind = tkElse) or PyNcIs(e, 'elif') do
            if PyNcEnd(e) < 0 then Break else RemoveTokens(e, PyNcEnd(e) - e);
          if not ((Tokens[e].Kind = tkElse) or PyNcIs(e, 'elif')) then
          begin
            PySubUnwrap(i);
            Continue;
          end;
        end
        else if (v = 0) and not (((Tokens[e].Kind = tkElse) or PyNcIs(e, 'elif')) and (PyNcEnd(e) < 0)) then
        begin
          line := Tokens[i].Line;
          RemoveTokens(i, e - i);
          if PyNcIs(i, 'elif') then Tokens[i].Kind := tkIf
          else if Tokens[i].Kind = tkElse then PySubUnwrap(i)
          else if (i > lo) and (Tokens[i - 1].Kind = tkIndent) and (Tokens[i].Kind = tkDedent) then
          begin
            PyTbInit(b);
            PyTbAdd(b, tkIdent, 'pass', line);
            PyTbAdd(b, tkNewline, '', line);
            PyTbInsert(i, b);
          end;
          Continue;
        end;
      end;
    end;
    Inc(i);
  end;
  PySubCheckFalse(lo);
end;

procedure PySubClassIfs(c, lo: Integer);
{ An `if` in a class body whose condition is known is its arm. }
var k, e, v, p: Integer; b: TPyTokBuf; none: Boolean;
begin
  k := PySubBody(c);
  while k < PyNcEnd(c) - 1 do
  begin
    if Tokens[k].Kind = tkNewline then begin Inc(k); Continue; end;
    e := PyNcEnd(k);
    if Tokens[k].Kind in [tkIf, tkFunction, tkClass, tkFor, tkWhile, tkTry, tkElse, tkExcept, tkFinally] then
    else if not (PyNcIs(k, 'for') or PyNcIs(k, 'with') or PyNcIs(k, 'elif')) then e := -1;
    if (Tokens[k].Kind = tkIf) and (e > 0) then
    begin
      p := PySubTop(k + 1, e, tkColon, '');
      v := PySubStatic(k + 1, p, lo);
      if v = 1 then
      begin
        while (Tokens[e].Kind = tkElse) or PyNcIs(e, 'elif') do
          if PyNcEnd(e) < 0 then Break else RemoveTokens(e, PyNcEnd(e) - e);
        PySubUnwrap(k);
        Continue;
      end;
      if v = 0 then
      begin
        RemoveTokens(k, e - k);
        if PyNcIs(k, 'elif') then Tokens[k].Kind := tkIf
        else if (Tokens[k].Kind = tkElse) and (PyNcEnd(k) > 0) then PySubUnwrap(k);
        Continue;
      end;
    end;
    if e > 0 then k := e
    else
    begin
      while not (Tokens[k].Kind in [tkNewline, tkEOF, tkDedent]) do Inc(k);
      if Tokens[k].Kind = tkNewline then Inc(k) else Exit;
    end;
  end;
  none := True;
  k := PySubBody(c);
  while none and (k < PyNcEnd(c) - 1) do
  begin
    if Tokens[k].Kind <> tkNewline then none := False;
    Inc(k);
  end;
  if none then
  begin
    PyTbInit(b);
    PyTbAdd(b, tkIdent, 'pass', Tokens[c].Line);
    PyTbAdd(b, tkNewline, '', Tokens[c].Line);
    PyTbInsert(PySubBody(c), b);
  end;
end;

procedure PySubClassRun(c, lo: Integer);
{ The statements of a class body that are more than a binding, a def or a class
  -- a loop, an `if`, a call, `a, b = 1, 2` -- run just before the class, on
  hidden variables, and the class binds each name to its variable's value. A
  binding that they read or change moves along with them. A def among them is
  an ordinary function, and its method hands the call on. }
const MAXST = 400; MAXNM = 200;
type
  TSt = record a, z, kind: Integer; tgt: AnsiString; mk: Boolean; end;     { kind 0 stays, 1 a binding, 2 runs, 3 a binding that runs,
                                                               4 a def that they call, 5 a def }
  TNm = record nm: AnsiString; first: Integer; comp, simple, gone, fn: Boolean; end;
var st: array[0..MAXST - 1] of TSt; ns: array[0..MAXNM - 1] of TNm;
    nst, nnm, i, k, e, last, line, at, x, q: Integer; ok, more: Boolean;
    defs, pre, w: AnsiString; b, t, one: TPyTokBuf;

  function Compound(k: Integer): Boolean;
  begin
    Result := (Tokens[k].Kind in [tkIf, tkFor, tkWhile, tkTry, tkElse, tkExcept, tkFinally]) or
              ((PyNcIs(k, 'for') or PyNcIs(k, 'with') or PyNcIs(k, 'elif')) and (PyNcEnd(k) > 0));
  end;

  function Start(k: Integer): Boolean;
  begin
    Result := Tokens[k - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon];
  end;

  function LineEnd(k: Integer): Integer;
  begin
    while not (Tokens[k].Kind in [tkNewline, tkEOF, tkDedent]) do Inc(k);
    if Tokens[k].Kind = tkNewline then Inc(k);
    Result := k;
  end;

  function Find(const w: AnsiString): Integer;
  var i: Integer;
  begin
    Result := -1;
    for i := 0 to nnm - 1 do if ns[i].nm = w then begin Result := i; Exit; end;
  end;

  { a variable of a class inside this one }
  function Lifted(const w: AnsiString): Boolean;
  begin
    Result := Copy(w, 1, 6) = '_pxxcb';
  end;

  function Bind(k, s: Integer; comp: Boolean): Integer;
  var w: AnsiString;
  begin
    w := PyLexTokText(k);
    Result := Find(w);
    if Lifted(w) then Exit;
    if (Result >= 0) and (ns[Result].first > s) then
    begin
      ns[Result].first := s;
      ns[Result].comp := comp;
    end;
    if (Result >= 0) or (nnm >= MAXNM) then Exit;
    Result := nnm;
    ns[nnm].nm := w;
    ns[nnm].first := s;
    ns[nnm].comp := comp;
    ns[nnm].simple := False;
    ns[nnm].gone := False;
    ns[nnm].fn := False;
    Inc(nnm);
  end;

  { the `=` that ends the targets of the statement at k, or -1 }
  function Targets(k: Integer): Integer;
  var d: Integer;
  begin
    Result := -1;
    d := 0;
    while not (Tokens[k].Kind in [tkNewline, tkSemicolon, tkEOF, tkDedent]) do
    begin
      if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
      else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
      else if (d = 0) and PyNcIs(k, 'lambda') then Exit
      else if (d = 0) and (Tokens[k].Kind = tkAssign) then Result := k;
      Inc(k);
    end;
  end;

  { every name the statement(s) in a..z-1 bind }
  procedure Binds(a, z, s: Integer; comp: Boolean);
  var k, q, d, x: Integer;
  begin
    k := a;
    while k < z do
    begin
      if not Start(k) or (Tokens[k].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon]) then begin Inc(k); Continue; end;
      if Tokens[k].Kind = tkFunction then
      begin
        x := Bind(k + 1, s, True);
        if x >= 0 then
        begin
          ns[x].fn := True;
          if Pos(':' + ns[x].nm + ':', defs) > 0 then ok := False;
        end;
        k := PyNcEnd(k);
        if k < 0 then begin ok := False; Exit; end;
        Continue;
      end;
      if Tokens[k].Kind in [tkClass, tkAt] then begin ok := False; Exit; end;
      if (Tokens[k].Kind = tkFor) or PyNcIs(k, 'for') then
      begin
        q := k + 1;
        while (q < z) and (Tokens[q].Kind <> tkIn) and not PyNcIs(q, 'in') do
        begin
          if (Tokens[q].Kind = tkIdent) and (Tokens[q - 1].Kind <> tkDot) and
             not (Tokens[q + 1].Kind in [tkDot, tkLBrack, tkLParen]) then Bind(q, s, True);
          Inc(q);
        end;
      end
      else if PyNcIs(k, 'with') then
      begin
        q := k;
        while not (Tokens[q].Kind in [tkNewline, tkEOF]) do
        begin
          if PyNcIs(q, 'as') and (Tokens[q + 1].Kind = tkIdent) and (Tokens[q + 2].Kind <> tkDot) then
            Bind(q + 1, s, True);
          Inc(q);
        end;
      end
      else if PyNcIs(k, 'del') and (Tokens[k + 1].Kind = tkIdent) and (Tokens[k + 2].Kind in [tkComma, tkNewline, tkSemicolon]) then
      begin
        if comp then begin ok := False; Exit; end;
        q := k + 1;
        while Tokens[q].Kind = tkIdent do
        begin
          x := Bind(q, s, comp);
          if x >= 0 then ns[x].gone := True;
          Inc(q);
          if Tokens[q].Kind = tkComma then Inc(q);
        end;
      end
      else if not Compound(k) and not (Tokens[k].Kind in [tkUses, tkExit]) and not PyNcIs(k, 'from') and not PyNcIs(k, 'global') then
      begin
        x := Targets(k);
        d := 0;
        for q := k to x - 1 do
        begin
          if Tokens[q].Kind = tkLBrack then Inc(d) else if Tokens[q].Kind = tkRBrack then Dec(d);
          if (d = 0) and (Tokens[q].Kind = tkIdent) and (Tokens[q - 1].Kind <> tkDot) and
             not (Tokens[q + 1].Kind in [tkDot, tkLBrack, tkLParen]) then Bind(q, s, comp);
        end;
      end;
      Inc(k);
    end;
  end;

  { is Tokens[k] a use of a name of the class body? its row in ns, or -1 }
  function Use(k, d, s, eq: Integer): Integer;
  begin
    Result := -1;
    if (Tokens[k].Kind <> tkIdent) or (Tokens[k - 1].Kind = tkDot) then Exit;
    if (d > 0) and (Tokens[k + 1].Kind = tkAssign) then Exit;       { f(name=..) }
    Result := Find(PyLexTokText(k));
    if Result < 0 then Exit;
    { before its first binding the name is the module's }
    if (s < ns[Result].first) or ((s = ns[Result].first) and not ns[Result].comp and (k > eq)) then Result := -1;
  end;

  { The parameters behind self of an operator's method, '-' for another name:
    `__add__ = _bin("+")` is a def that calls the function, for the operators
    look for a method. }
  function OpPars(const w: AnsiString): AnsiString;
  var q: AnsiString;
  begin
    Result := '-';
    if (Copy(w, 1, 2) <> '__') or (Copy(w, Length(w) - 1, 2) <> '__') then Exit;
    q := ':' + Copy(w, 3, Length(w) - 4) + ':';
    if Pos(q, ':repr:str:len:bool:hash:iter:next:neg:pos:invert:abs:int:float:index:enter:reversed:bytes:complex:') > 0 then
      Result := ''
    else if Pos(q, ':eq:ne:lt:le:gt:ge:add:sub:mul:truediv:floordiv:mod:matmul:lshift:rshift:and:or:xor:divmod:pow:' +
                   'radd:rsub:rmul:rtruediv:rfloordiv:rmod:rmatmul:rlshift:rrshift:rand:ror:rxor:rdivmod:rpow:' +
                   'iadd:isub:imul:itruediv:ifloordiv:imod:imatmul:ilshift:irshift:iand:ior:ixor:ipow:' +
                   'getitem:delitem:contains:format:') > 0 then
      Result := ', a'
    else if q = ':setitem:' then Result := ', a, b'
    else if q = ':exit:' then Result := ', a, b, c'
    else if q = ':call:' then Result := ', *a, **k';
  end;

  { Does the def that the name at k calls end in `return lambda ..` or in
    `return g`, g a def in it? }
  function Maker(k: Integer): Boolean;
  var d, q, r, z: Integer;
  begin
    Result := False;
    if (Tokens[k].Kind <> tkIdent) or not (Tokens[k + 1].Kind in [tkLParen, tkComma]) then Exit;
    d := lo;
    while (d < TokCount - 1) and not ((Tokens[d].Kind = tkFunction) and PyOwnSame(d + 1, k) and
          ((PySubOuter(d, lo) < 0) or (PySubOuter(d, lo) = c))) do Inc(d);
    if (d >= TokCount - 1) or (PySubDecorated(d, lo) <> d) then Exit;
    z := PyNcEnd(d);
    r := -1;
    for q := d + 1 to z - 1 do
      if (Tokens[q].Kind = tkExit) and (PySubDefOf(q, lo) = d) then r := q;
    if r < 0 then Exit;
    if PyNcIs(r + 1, 'lambda') then begin Result := True; Exit; end;
    if (Tokens[r + 1].Kind <> tkIdent) or not (Tokens[r + 2].Kind in [tkNewline, tkSemicolon]) then Exit;
    for q := d + 1 to r do
      if Tokens[q].Kind = tkFunction then
        if PyOwnSame(q + 1, r + 1) then
        begin
          { in d itself, perhaps under an `if` }
          z := PySubOuter(q, lo);
          while (z > d) and not (Tokens[z].Kind in [tkFunction, tkClass]) do z := PySubOuter(z, lo);
          if z = d then Result := True;
        end;
    { with `@wraps(fn)` on it, it is `g = wraps(fn)(..)` by now }
    for q := d + 1 to r do
      if PyNcIs(q, 'wraps') and (PySubDefOf(q, lo) = d) then
      begin
        { `functools.wraps` too }
        z := q - 1;
        if Tokens[z].Kind = tkDot then z := z - 2;
        if (Tokens[z].Kind = tkAssign) and PyOwnSame(z - 1, r + 1) then Result := True;
      end;
  end;

  { are the values behind the `=` at x all functions made by such defs, and is
    none of the names an object's own? }
  function Makes(k, x: Integer): Boolean;
  var q, d: Integer;
  begin
    Result := False;
    if PyNcIs(x + 1, 'map') and (Tokens[x + 2].Kind = tkLParen) then
    begin
      if not Maker(x + 3) or (Tokens[x + 4].Kind <> tkComma) or
         (Tokens[PySubClose(x + 2) + 1].Kind <> tkNewline) then Exit;
    end
    else
    begin
      q := x + 1;
      repeat
        if not Maker(q) or (Tokens[q + 1].Kind <> tkLParen) then Exit;
        q := PySubClose(q + 1) + 1;
        if Tokens[q].Kind = tkNewline then Break;
        if Tokens[q].Kind <> tkComma then Exit;
        Inc(q);
      until False;
    end;
    for q := k to x - 1 do
      if Tokens[q].Kind = tkIdent then
      begin
        for d := lo + 1 to TokCount - 2 do
          if (Tokens[d].Kind = tkIdent) and (Tokens[d - 1].Kind = tkDot) and
             (Tokens[d + 1].Kind in [tkAssign, tkPlusEq, tkMinusEq]) then
            if PyOwnSame(d, q) then Exit;
      end
      else if Tokens[q].Kind <> tkComma then Exit;
    Result := True;
  end;

  { the binding at k with its `=` at x runs before the class: an operator's
    function is computed, or a def of the class body computes the value }
  function RunsFirst(k, x: Integer): Boolean;
  var q: Integer;
  begin
    Result := False;
    if (x <> k + 1) or (Tokens[x + 1].Kind <> tkIdent) or (Tokens[x + 2].Kind <> tkLParen) or
       (Tokens[PySubClose(x + 2) + 1].Kind <> tkNewline) then Exit;
    if PyNcIs(x + 1, 'classmethod') or PyNcIs(x + 1, 'staticmethod') or PyNcIs(x + 1, 'property') or
       PyNcIs(x + 1, 'partialmethod') then Exit;
    if Pos(':' + PyLexTokText(x + 1) + ':', defs) > 0 then
    begin
      { a def, not a class of the body, nor one with a decorator }
      for q := 0 to nst - 1 do
        if (st[q].kind = 5) and (st[q].tgt = PyLexTokText(x + 1)) then Result := True;
    end
    else Result := (OpPars(PyLexTokText(k)) <> '-') or Makes(k, x);
  end;

  { a..z-1 with the names of the class body as variables }
  procedure Copy1(a, z, s, eq: Integer);
  var k, d, x: Integer;
  begin
    d := 0;
    k := a;
    while k < z do
    begin
      if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
      else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d);
      if (Tokens[k].Kind = tkFunction) and Start(k) then
      begin
        e := PyNcEnd(k);
        PyTbTok(b, Tokens[k]);
        if Lifted(PyLexTokText(k + 1)) then PyTbTok(b, Tokens[k + 1])
        else PyTbAdd(b, tkIdent, pre + PyLexTokText(k + 1), Tokens[k].Line);
        for x := k + 2 to e - 1 do PyTbTok(b, Tokens[x]);
        k := e;
        Continue;
      end;
      if (d = 0) and Start(k) and (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkColon) then
      begin
        { `x: int = 1` is `x = 1`, and `x: int` nothing }
        x := k;
        while not (Tokens[x].Kind in [tkAssign, tkNewline, tkSemicolon]) do Inc(x);
        if Tokens[x].Kind = tkAssign then
          PyTbAdd(b, tkIdent, pre + PyLexTokText(k), Tokens[k].Line)
        else
          PyTbAdd(b, tkIdent, 'pass', Tokens[k].Line);
        k := x;
        Continue;
      end;
      x := Use(k, d, s, eq);
      if x >= 0 then PyTbAdd(b, tkIdent, pre + ns[x].nm, Tokens[k].Line)
      else PyTbTok(b, Tokens[k]);
      Inc(k);
    end;
  end;

  { do the statements in a..z-1 use a name that a binding which stays gives? }
  function Pull(a, z, s, eq: Integer): Boolean;
  var k, d, i: Integer; w: AnsiString;
  begin
    Result := False;
    d := 0;
    k := a;
    while k < z do
    begin
      if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
      else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
      else if (Tokens[k].Kind = tkFunction) and Start(k) then begin k := PyNcEnd(k); Continue; end
      else if (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind <> tkDot) and
              not ((d > 0) and (Tokens[k + 1].Kind = tkAssign)) then
      begin
        w := PyLexTokText(k);
        if Pos(':' + w + ':', defs) > 0 then
        begin
          i := nst - 1;
          while (i >= 0) and not ((st[i].tgt = w) and (st[i].kind in [0, 4, 5]) and
                                  (Tokens[st[i].a].Kind in [tkFunction, tkClass])) do Dec(i);
          if (i < 0) or (st[i].kind = 0) then ok := False
          else if st[i].kind = 5 then
          begin
            { the def runs as a plain function too }
            st[i].kind := 4;
            x := Bind(st[i].a + 1, i, False);
            if x >= 0 then ns[x].simple := True;
            Result := True;
          end;
        end;
        if (w = 'locals') or (w = 'vars') then ok := False;
        for i := 0 to nst - 1 do
          if (st[i].kind = 1) and (st[i].tgt = w) and (st[i].a < last) and
             ((i < s) or (Find(w) >= 0)) then
          begin
            st[i].kind := 3;
            x := Bind(st[i].a, i, False);
            ns[x].simple := True;
            Result := True;
          end;
      end;
      Inc(k);
    end;
  end;

begin
  nst := 0; nnm := 0; last := -1; defs := ':'; ok := True;
  k := PySubBody(c);
  e := PyNcEnd(c) - 1;
  line := Tokens[c].Line;
  Str(c, pre);
  pre := '_pxxcb' + pre + '_';
  while k < e do
  begin
    if Tokens[k].Kind = tkNewline then begin Inc(k); Continue; end;
    if nst >= MAXST then Exit;
    st[nst].a := k; st[nst].kind := 0; st[nst].tgt := ''; st[nst].mk := False;
    if Tokens[k].Kind in [tkFunction, tkClass] then
    begin
      st[nst].tgt := PyLexTokText(k + 1);
      defs := defs + st[nst].tgt + ':';
      if (Tokens[k].Kind = tkFunction) and (PyNcEnd(k) > 0) and
         ((nst = 0) or (Tokens[st[nst - 1].a].Kind <> tkAt)) then st[nst].kind := 5;
      { a static method is called in the class body as the function it is }
      if (Tokens[k].Kind = tkFunction) and (PyNcEnd(k) > 0) and (nst > 0) then
        if (Tokens[st[nst - 1].a].Kind = tkAt) and PyNcIs(st[nst - 1].a + 1, 'staticmethod') and
           (Tokens[st[nst - 1].a + 2].Kind = tkNewline) and (PySubDecorated(k, lo) = st[nst - 1].a) then st[nst].kind := 5;
      if PyNcEnd(k) > 0 then k := PyNcEnd(k) else k := LineEnd(k);
    end
    else if (Tokens[k].Kind in [tkAt, tkString, tkDot]) or PyNcIs(k, 'pass') then k := LineEnd(k)
    else if PyNcIs(k, 'async') then Exit
    else if Compound(k) then
    begin
      st[nst].kind := 2;
      k := PyNcEnd(k);
      if k < 0 then Exit;
      while (Tokens[k].Kind in [tkElse, tkExcept, tkFinally]) or PyNcIs(k, 'elif') do
      begin
        k := PyNcEnd(k);
        if k < 0 then Exit;
      end;
      last := k;
    end
    else
    begin
      x := Targets(k);
      if Lifted(PyLexTokText(k)) then st[nst].kind := 2
      else if (Tokens[k].Kind = tkIdent) and ((x = k + 1) or (Tokens[k + 1].Kind = tkColon)) then
      begin
        st[nst].kind := 1;
        st[nst].tgt := PyLexTokText(k);
        if x < 0 then st[nst].kind := 0       { `x: int` }
        else if RunsFirst(k, x) then st[nst].kind := 2;
      end
      else st[nst].kind := 2;
      if (st[nst].kind = 2) and (x > k) then st[nst].mk := Makes(k, x);
      k := LineEnd(k);
      if st[nst].kind = 2 then last := k;
    end;
    st[nst].z := k;
    Inc(nst);
  end;
  { a value made with a static method of the body: `n = make(f)`, not `m = f` }
  for i := 1 to nst - 1 do
    if st[i].kind = 1 then
      for x := Targets(st[i].a) + 1 to st[i].z - 2 do
        if (st[i].kind = 1) and (Tokens[x].Kind = tkIdent) and (Tokens[x - 1].Kind <> tkDot) and (Tokens[x + 1].Kind <> tkAssign) and
           not (Tokens[x - 1].Kind = tkAssign) then
          for q := 1 to i - 1 do
            if (st[q].kind = 5) and (Tokens[st[q - 1].a].Kind = tkAt) then
              if PyOwnSame(st[q].a + 1, x) then
              begin
                st[i].kind := 2;
                if st[i].z > last then last := st[i].z;
              end;
  if last < 0 then Exit;
  for i := 0 to nst - 1 do
    if st[i].kind = 2 then Binds(st[i].a, st[i].z, i, Compound(st[i].a));
  { a binding above a `del a` may have read a }
  more := False;
  for i := 0 to nnm - 1 do if ns[i].gone then more := True;
  if more then
    for i := 0 to nst - 1 do
      if (st[i].kind = 1) and (st[i].a < last) then
      begin
        st[i].kind := 3;
        x := Bind(st[i].a, i, False);
        ns[x].simple := True;
      end;
  { what the moved statements use moves too }
  repeat
    more := False;
    for i := 0 to nst - 1 do
      if ok and (st[i].kind in [2, 3]) then
        if Pull(st[i].a, st[i].z, i, 0) then more := True;
  until not more or not ok;
  if not ok then
    ErrorAt(Tokens[c].Line, 'Nil Python: class ' + PyLexTokText(c + 1) + ': a loop, an if or a call in the class ' +
      'body that uses a decorated def or a class of that same body is not supported; put the statement after the class');
  PyTbInit(b);
  for i := 0 to nnm - 1 do
    if ns[i].comp and not ns[i].simple then
    begin
      PyTbAdd(b, tkIdent, pre + ns[i].nm, line);
      PyTbAdd(b, tkAssign, '', line);
      PyTbAdd(b, tkNil, 'None', line);
      PyTbAdd(b, tkNewline, '', line);
    end;
  for i := 0 to nst - 1 do
    if (st[i].kind in [2, 3, 4]) and not PyNcIs(st[i].a, 'del') then
      Copy1(st[i].a, st[i].z, i, Targets(st[i].a));
  { the class body, from its end }
  for i := nst - 1 downto 0 do
    if st[i].kind in [2, 3] then
    begin
      PyTbInit(t);
      for k := 0 to nnm - 1 do
        if (ns[k].first = i) and not ns[k].gone then
          if ns[k].fn then
          begin
            PySubSnippet('def ' + ns[k].nm + '(self, *a, **k):' + #10 +
                         '    return ' + pre + ns[k].nm + '(self, *a, **k)' + #10, Tokens[st[i].a].Line, t);
            PyTbInsert(st[i].z, t);
            PyTbInit(t);
          end
          else if (st[i].kind = 2) and ((OpPars(ns[k].nm) <> '-') or st[i].mk) then
          begin
            w := OpPars(ns[k].nm);
            if w = '-' then w := ', *a, **k';
            { what a made comparison returns is anything (PySubCmpObj) }
            if Pos(':' + ns[k].nm + ':', ':__lt__:__le__:__gt__:__ge__:__eq__:__ne__:') > 0 then PyCmpObjSeen := True;
            PySubSnippet('def ' + ns[k].nm + '(self' + w + '):' + #10 +
                         '    return ' + pre + ns[k].nm + '(self' + w + ')' + #10, Tokens[st[i].a].Line, t);
            PyTbInsert(st[i].z, t);
            PyTbInit(t);
          end
          else if st[i].kind = 2 then
          begin
            PyTbAdd(t, tkIdent, ns[k].nm, Tokens[st[i].a].Line);
            PyTbAdd(t, tkAssign, '', Tokens[st[i].a].Line);
            PyTbAdd(t, tkIdent, pre + ns[k].nm, Tokens[st[i].a].Line);
            PyTbAdd(t, tkNewline, '', Tokens[st[i].a].Line);
          end;
      if st[i].kind = 3 then
      begin
        x := Find(st[i].tgt);
        if not ns[x].gone then
        begin
          k := st[i].a;
          while Tokens[k].Kind <> tkAssign do begin PyTbTok(t, Tokens[k]); Inc(k); end;
          PyTbTok(t, Tokens[k]);
          PyTbAdd(t, tkIdent, pre + st[i].tgt, Tokens[k].Line);
          PyTbAdd(t, tkNewline, '', Tokens[k].Line);
        end;
      end;
      RemoveTokens(st[i].a, st[i].z - st[i].a);
      PyTbInsert(st[i].a, t);
    end;
  if PyNcEnd(c) - 1 = PySubBody(c) then
  begin
    PyTbInit(t);
    PyTbAdd(t, tkIdent, 'pass', line);
    PyTbAdd(t, tkNewline, '', line);
    PyTbInsert(PySubBody(c), t);
  end;
  at := PySubDecorated(c, lo);
  { a class in a def that makes its objects itself cannot be given what its
    methods read: these are variables of the module then }
  if PySubDefAround(c, lo) >= 0 then
    if (PySubOwnDef(c, '__new__', lo) >= 0) or (PySubOwnDef(c, '_pxx_new', lo) >= 0) then
    begin
      w := '';
      PyTbInit(t);
      for i := 0 to b.N - 2 do
        if (b.T[i].Kind = tkIdent) and (b.T[i + 1].Kind = tkAssign) then
          if (i = 0) or (b.T[i - 1].Kind = tkNewline) then
          begin
            PyTbInit(one);
            PyTbTok(one, b.T[i]);
            PyTbAdd(one, tkAssign, '', line);
            PyTbAdd(one, tkNil, 'None', line);
            PyTbAdd(one, tkNewline, '', line);
            PyTbCat(t, one);
          end;
      if t.N > 0 then
      begin
        PyTbInit(one);
        for i := 0 to t.N div 4 - 1 do
        begin
          PyTbAdd(one, tkIdent, 'global', line);
          PyTbTok(one, t.T[4 * i]);
          PyTbAdd(one, tkNewline, '', line);
        end;
        PyTbCat(one, b);
        b := one;
      end;
      PyTbInsert(at, b);
      if t.N > 0 then PySubInsertTop(PySubImportSpot(lo), lo, t);
      Exit;
    end;
  PyTbInsert(at, b);
end;

{ `on = classmethod(lambda cls, n: cls.put(n, 1))` in a class is
  `@classmethod` on `def on(cls, n): return cls.put(n, 1)`; with a def of the
  module in the brackets, the method hands its arguments on. }
procedure PySubClassMethodOf(lo: Integer);
var i, k, z, c, line: Integer; nm: AnsiString; b: TPyTokBuf;
begin
  i := TokCount - 6;
  while i > lo do
  begin
    Dec(i);
    if not (PyNcIs(i, 'classmethod') and (Tokens[i - 1].Kind = tkAssign) and (Tokens[i + 1].Kind = tkLParen) and
            (Tokens[i - 2].Kind = tkIdent)) then Continue;
    if not PyNcLineStart(i - 2, lo) or not PySubInClassBody(i - 2, lo) then Continue;
    z := PySubClose(i + 1);
    if Tokens[z + 1].Kind <> tkNewline then Continue;
    line := Tokens[i].Line;
    nm := PyLexTokText(i - 2);
    PyTbInit(b);
    if PyNcIs(i + 2, 'lambda') then
    begin
      c := PyLambdaColon(i + 2);
      if c < 0 then Continue;
      PySubSnippet('@classmethod' + #10, line, b);
      PyTbAdd(b, tkFunction, 'def', line);
      PyTbAdd(b, tkIdent, nm, line);
      PyTbAdd(b, tkLParen, '', line);
      for k := i + 3 to c - 1 do PyTbTok(b, Tokens[k]);
      PyTbAdd(b, tkRParen, '', line);
      PyTbAdd(b, tkColon, '', line);
      PyTbAdd(b, tkNewline, '', line);
      PyTbAdd(b, tkIndent, '', line);
      PyTbAdd(b, tkExit, 'return', line);
      PyTbAdd(b, tkLParen, '', line);
      for k := c + 1 to z - 1 do PyTbTok(b, Tokens[k]);
      PyTbAdd(b, tkRParen, '', line);
      PyTbAdd(b, tkNewline, '', line);
      PyTbAdd(b, tkDedent, '', line);
    end
    else
    begin
      if (z <> i + 3) or (Tokens[i + 2].Kind <> tkIdent) then Continue;
      c := -1;
      for k := lo to TokCount - 3 do
        if (Tokens[k].Kind = tkFunction) and PyOwnSame(k + 1, i + 2) then
          if PySubOuter(k, lo) < 0 then begin if c <> -2 then c := k; end
          else if PySubOuter(k, lo) = PySubOuter(i, lo) then c := -2;
      if c < 0 then Continue;
      PySubSnippet('@classmethod' + #10 + 'def ' + nm + '(cls, *a, **k):' + #10 +
                   '    return ' + PyLexTokText(i + 2) + '(cls, *a, **k)' + #10, line, b);
    end;
    RemoveTokens(i - 2, z + 2 - (i - 2));
    PyTbInsert(i - 2, b);
  end;
end;

procedure PySubClassStmts(lo: Integer);
var i, k: Integer; enum: Boolean;
begin
  i := TokCount - 5;
  while i >= lo do
  begin
    if (Tokens[i].Kind = tkClass) and PyNcLineStart(i, lo) and (PySubBody(i) >= 0) then
    begin
      PySubClassIfs(i, lo);
      enum := False;
      k := i;
      while Tokens[k].Kind <> tkNewline do
      begin
        if (Tokens[k].Kind = tkIdent) and (Pos('Enum', PyLexTokText(k)) + Pos('Flag', PyLexTokText(k)) > 0) then enum := True;
        Inc(k);
      end;
      if not enum then PySubClassRun(i, lo);
    end;
    Dec(i);
  end;
end;

{ ChainMap, UserDict, UserList and UserString are Python classes in
  lib/rtl/mimic__pxxcollections.py; the rest of `collections` is pylib's. An
  import of one of the four, or a `collections.ChainMap`, is sent there. }
function PySubCollName(k: Integer): Boolean;
begin
  Result := PyNcIs(k, 'ChainMap') or PyNcIs(k, 'UserDict') or PyNcIs(k, 'UserList') or PyNcIs(k, 'UserString');
end;

procedure PySubCollections(lo: Integer);
var i, j, k, n: Integer; b: TPyTokBuf; mine, rest, one, al: AnsiString; hit: Boolean;
begin
  i := lo;
  while i < TokCount - 3 do
  begin
    if PyNcIs(i, 'from') and PyNcIs(i + 1, 'collections') and (Tokens[i + 2].Kind = tkUses) and
       PyNcLineStart(i, lo) then
    begin
      mine := '';
      rest := '';
      j := i + 3;
      while Tokens[j].Kind in [tkLParen, tkRParen, tkComma, tkIdent, tkNewline, tkIndent, tkDedent] do
      begin
        if Tokens[j].Kind = tkRParen then begin Inc(j); Break; end;
        if (Tokens[j].Kind = tkNewline) and (Tokens[i + 3].Kind <> tkLParen) then Break;
        if Tokens[j].Kind = tkIdent then
        begin
          one := PyLexTokText(j);
          hit := PySubCollName(j);
          if PyNcIs(j + 1, 'as') then
          begin
            one := one + ' as ' + PyLexTokText(j + 2);
            j := j + 2;
          end;
          if hit then
          begin
            if mine <> '' then mine := mine + ', ';
            mine := mine + one;
          end
          else
          begin
            if rest <> '' then rest := rest + ', ';
            rest := rest + one;
          end;
        end;
        Inc(j);
      end;
      if mine <> '' then
      begin
        mine := 'from _pxxcollections import ' + mine + #10;
        if rest <> '' then mine := mine + 'from collections import ' + rest + #10;
        PySubSnippet(mine, Tokens[i].Line, b);
        if Tokens[j].Kind = tkNewline then Inc(j);
        RemoveTokens(i, j - i);
        PyTbInsert(i, b);
        i := i + b.N;
        Continue;
      end;
    end
    else if (Tokens[i].Kind = tkUses) and PyNcLineStart(i, lo) then
    begin
      { `import collections [as c]`, alone or in a list }
      j := i + 1;
      al := '';
      while not (Tokens[j].Kind in [tkNewline, tkEOF]) do
      begin
        if PyNcIs(j, 'collections') and (Tokens[j - 1].Kind <> tkDot) and (Tokens[j + 1].Kind <> tkDot) and
           not PyNcIs(j - 1, 'as') then
          if PyNcIs(j + 1, 'as') then al := PyLexTokText(j + 2) else al := 'collections';
        Inc(j);
      end;
      if (al <> '') and (Tokens[j].Kind = tkNewline) then
      begin
        n := 0;
        for k := j + 1 to TokCount - 3 do
          if (PyNcIs(k, al) or PyNcIs(k, 'collections')) and (Tokens[k + 1].Kind = tkDot) and PySubCollName(k + 2) and
             (Tokens[k - 1].Kind <> tkDot) then
          begin
            PyNcSetName(k, '_pxxcollections');
            Inc(n);
          end;
        if n > 0 then
        begin
          PySubSnippet('import _pxxcollections' + #10, Tokens[i].Line, b);
          PyTbInsert(j + 1, b);
          j := j + b.N;
        end;
      end;
      i := j;
    end;
    Inc(i);
  end;
end;

{ `def f(*a: float, **k: str)`: what a collector's elements are changes nothing
  here, and the parameter list has no place for it. }
procedure PySubStarAnns(lo: Integer);
var i, k, z, a: Integer;
begin
  for i := TokCount - 6 downto lo do
    if (Tokens[i].Kind = tkFunction) and (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkLParen) then
    begin
      z := PySubClose(i + 2);
      k := z - 1;
      while k > i + 3 do
      begin
        if (Tokens[k].Kind = tkColon) and (Tokens[k - 1].Kind = tkIdent) and (Tokens[k - 2].Kind = tkStar) then
        begin
          { not `key=lambda *a: a` }
          a := i + 3;
          while (a < k) and not (PyNcIs(a, 'lambda') and (PyLambdaColon(a) = k)) do Inc(a);
          if a = k then RemoveTokens(k, PySubExprEnd(k + 1) - k);
        end;
        Dec(k);
      end;
    end;
end;

{ `max(a, b, key=f)` is `max([a, b], key=f)`. }
procedure PySubMaxKey(lo: Integer);
var i, k, z, d, n, kw: Integer; star: Boolean; b: TPyTokBuf;
begin
  for i := lo to TokCount - 2 do
    if (Tokens[i].Kind = tkFunction) and (PyNcIs(i + 1, 'max') or PyNcIs(i + 1, 'min')) then Exit;
  for i := TokCount - 6 downto lo + 1 do
    if (PyNcIs(i, 'max') or PyNcIs(i, 'min')) and (Tokens[i + 1].Kind = tkLParen) and (Tokens[i - 1].Kind <> tkDot) then
    begin
      z := PySubClose(i + 1);
      d := 0;
      n := 1;
      kw := -1;
      star := Tokens[i + 2].Kind = tkStar;
      k := i + 2;
      while (k < z) and (kw < 0) do
      begin
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
        else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
        else if (d = 0) and (Tokens[k].Kind = tkComma) then
        begin
          if (Tokens[k + 1].Kind = tkIdent) and (Tokens[k + 2].Kind = tkAssign) then kw := k
          else Inc(n);
          if Tokens[k + 1].Kind = tkStar then star := True;
        end
        else if (d = 0) and PyNcIs(k, 'lambda') then Break;
        Inc(k);
      end;
      if (kw < 0) or not PyNcIs(kw + 1, 'key') or ((n < 2) and not star) then Continue;
      PyTbInit(b);
      PyTbAdd(b, tkRBrack, '', Tokens[i].Line);
      PyTbInsert(kw, b);
      PyTbInit(b);
      PyTbAdd(b, tkLBrack, '', Tokens[i].Line);
      PyTbInsert(i + 2, b);
    end;
end;

{ Does the call whose `(` is token p have a `**k` argument? }
function PySubKwStarAt(p: Integer): Boolean;
var k, d, c: Integer;
begin
  Result := False;
  c := PySubClose(p);
  d := 0;
  for k := p + 1 to c - 2 do
    if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
    else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
    else if (d = 0) and (Tokens[k].Kind = tkStar) and (Tokens[k + 1].Kind = tkStar) and
            (Tokens[k - 1].Kind in [tkComma, tkLParen]) then Exit(True);
end;

{ Is token i the name of an exception, one of Python's or a class without an
  __init__ of its own, or of a collection? }
function PySubStarClass(i, lo: Integer): Boolean;
var c: Integer; w: AnsiString;
begin
  w := PyLexTokText(i);
  c := PySubClassAt(w, lo);
  Result := False;
  if c < 0 then
    Result := Pos(':' + w + ':', PY_EXC_BASES + 'deque:Counter:OrderedDict:defaultdict:') > 0
  else if PySubOwnDef(c, '__init__', lo) < 0 then
    Result := PySubIsExc(c, lo, 0);
end;

{ `s.split(**k)` -> `pyvar_id(s.split)(**k)`: the method as a value takes any
  keyword, the call written out only the ones it can see. }
procedure PySubKwStarMethods(lo: Integer);
const NM = ':split:rsplit:splitlines:encode:decode:to_bytes:expandtabs:';
      { overloads of bytes: the call written out settles for one of them before
        the length of `*a` is known }
      NS = ':replace:ljust:rjust:center:hex:';
var i, a, k, d, line: Integer; b: TPyTokBuf;
begin
  for i := TokCount - 5 downto lo + 1 do
  begin
    if (i < 1) or (Tokens[i].Kind <> tkIdent) or (Tokens[i + 1].Kind <> tkLParen) then Continue;
    { `raise ValueError(*a)`, `deque(*a, **k)`: the class as a value }
    if not (Tokens[i - 1].Kind in [tkClass, tkFunction]) and
       ((Tokens[i - 1].Kind <> tkDot) or PyNcIs(i - 2, 'collections')) then
      if PyCallHasStarArgAt(i + 1) and PySubStarClass(i, lo) then
      begin
        a := i;
        if Tokens[i - 1].Kind = tkDot then a := i - 2;
        line := Tokens[i].Line;
        PyTbInit(b);
        PyTbAdd(b, tkRParen, '', line);
        PyTbInsert(i + 1, b);
        PyTbInit(b);
        PyTbAdd(b, tkIdent, 'pyvar_id', line);
        PyTbAdd(b, tkLParen, '', line);
        PyTbInsert(a, b);
        Continue;
      end;
    if Tokens[i - 1].Kind <> tkDot then Continue;
    if Pos(':' + PyLexTokText(i) + ':', NS) > 0 then
    begin
      if not PyCallHasStarArgAt(i + 1) then Continue;
    end
    else if (Pos(':' + PyLexTokText(i) + ':', NM) <= 0) or not PySubKwStarAt(i + 1) then Continue;
    { where the receiver begins }
    a := i - 2;
    while a > lo do
    begin
      if Tokens[a].Kind in [tkRParen, tkRBrack, tkEnd] then
      begin
        d := 0;
        k := a;
        while k > lo do
        begin
          if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(d)
          else if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then begin Dec(d); if d = 0 then Break; end;
          Dec(k);
        end;
        a := k;
        if (Tokens[a].Kind <> tkBegin) and (Tokens[a - 1].Kind in [tkIdent, tkRParen, tkRBrack, tkString]) then begin Dec(a); Continue; end;
      end
      else if (Tokens[a].Kind = tkIdent) and (Tokens[a - 1].Kind = tkDot) then begin a := a - 2; Continue; end;
      Break;
    end;
    line := Tokens[i].Line;
    PyTbInit(b);
    PyTbAdd(b, tkRParen, '', line);
    PyTbInsert(i + 1, b);
    PyTbInit(b);
    PyTbAdd(b, tkIdent, 'pyvar_id', line);
    PyTbAdd(b, tkLParen, '', line);
    PyTbInsert(a, b);
  end;
end;

{ A builtin that is no function of the runtime, used as a value: `f = isinstance`,
  `partial(getattr, o)`, `map(type, xs)`. The value is a lambda that calls it. A
  type (range, type) stays one wherever it may be compared with. }
procedure PySubBuiltinValues(lo: Integer);
const NW = 20;
      { these are functions of the runtime, which know no name: only when it is asked }
      ONE = ':abs:all:any:ascii:bin:callable:chr:hash:hex:id:iter:len:oct:ord:repr:reversed:';
var i, k, z, q, a: Integer; w, t, pre, shared: AnsiString; ok, names, star: Boolean; b: TPyTokBuf;

  { The first token of the line token k stands on. }
  function PyNcLineStartOf(k, lo: Integer): Integer;
  begin
    Result := k;
    while (Result > lo) and not (Tokens[Result - 1].Kind in [tkNewline, tkSemicolon, tkIndent, tkDedent]) do Dec(Result);
  end;

  { The bracket that is open at token k of the line that starts at a, -1. }
  function PySubOpenBefore(k, a: Integer): Integer;
  var d: Integer;
  begin
    Result := -1;
    d := 0;
    Dec(k);
    while k >= a do
    begin
      if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(d)
      else if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then
      begin
        if d = 0 then Exit(k);
        Dec(d);
      end;
      Dec(k);
    end;
  end;

  { The first parameter tells the function's name (PySigDisplayName). }
  function Text_(n: Integer): AnsiString;
  var p, c, q: AnsiString;
  begin
    case n of
      0: Result := 'isinstance|, b|(#, b)';
      1: Result := 'issubclass|, b|(#, b)';
      2: Result := 'getattr|, b, *c|(#, b, c[0]) if c else getattr(#, b)';
      3: Result := 'hasattr|, b|(#, b)';
      4: Result := 'setattr|, b, c|(#, b, c)';
      5: Result := 'round|, ndigits=None|(#) if ndigits is None else round(#, ndigits)';
      6: Result := 'format|, b=""|(#, b)';
      7: Result := 'next|, *b|(#, b[0]) if b else next(#)';
      8: Result := 'range|, b=None, c=1|(#) if b is None else range(#, b, c)';
      9: Result := 'type||(#)';
      10: Result := 'sorted|, key=None, reverse=False|(#, key=key, reverse=reverse)';
      13: Result := 'sum|, start=0|(#, start)';
      14: Result := 'pow|, exp, mod=None|(#, exp) if mod is None else pow(#, exp, mod)';
      15: Result := 'input|=""|(#)';
      16: Result := 'Counter|=()|(#)';
      17: Result := 'OrderedDict|=()|(#)';
      18: Result := 'deque|=(), maxlen=None|(#, maxlen)';
      19: Result := 'defaultdict|=None, b=()|(#, b)';
      20: Result := 'divmod|, b|(#, b)';
      21: Result := 'enumerate|, start=0|(#, start)';
      22: Result := 'filter|, b|(#, b)';
      23: Result := w + '||(#)';
      24: Result := 'fromkeys|, value=None|(#, value)';
      25: Result := 'fromhex||(#)';
      26: Result := 'from_bytes|, byteorder="big", signed=False|(#, byteorder, signed=signed)';
      27: Result := 'maketrans|, *b|(#) if not b else ' + pre + 'maketrans(#, b[0]) if len(b) == 1 else ' + pre + 'maketrans(#, b[0], b[1])';
      28: Result := 'open|, mode="r", buffering=-1, encoding=None, errors=None, newline=None|(#, mode, buffering, encoding=encoding, errors=errors, newline=newline)';
      29: Result := 'exit|=None|(#)';
      30: Result := 'slice|, *b|(#) if not b else slice(#, b[0]) if len(b) == 1 else slice(#, b[0], b[1])';
      31: Result := 'int|=0, base=None|(#) if base is None else int(#, base)';
      32: Result := 'str|="", encoding=None, errors=None|(#) if encoding is None and errors is None else ' +
                    'str(#, encoding or "utf-8", errors or "strict")';
      33: Result := 'bytes|=(), encoding=None, errors=None|(#) if encoding is None else bytes(#, encoding, errors or "strict")';
      34: Result := 'bytearray|=(), encoding=None, errors=None|(#) if encoding is None else bytearray(#, encoding, errors or "strict")';
      35: Result := 'complex|=0, imag=0|(#, imag)';
      38: Result := 'float|=0.0|(#)';
      39: Result := 'bool|=False|(#)';
    else
      if n = 11 then p := 'max' else p := 'min';
      Result := '(lambda *_pxxbi_' + p + ', key=None: ' + p + '(#[0] if len(#) == 1 else #, key=key) if key is not None else ' +
                p + '(#[0] if len(#) == 1 else #))';
      q := '_pxxbi_' + p;
    end;
    { `open(**k)` may name what is opened }
    if star and (n = 28) then
    begin
      Result := '(lambda file, mode="r", buffering=-1, encoding=None, errors=None, newline=None: ' +
                'open(file, mode, buffering, encoding=encoding, errors=errors, newline=newline))';
      Exit;
    end;
    { `zip(*xs, **{"strict": True})` }
    if n = 37 then
    begin
      Result := '(lambda _pxxbi_' + w + '=(): ' + w + '(_pxxbi_' + w + '))';
      Exit;
    end;
    if n = 36 then
    begin
      Result := '(lambda *_pxxbi_zip, strict=False: zip(*_pxxbi_zip, strict=True) if strict else zip(*_pxxbi_zip))';
      Exit;
    end;
    if (n <> 11) and (n <> 12) then
    begin
      p := Copy(Result, 1, Pos('|', Result) - 1);
      Delete(Result, 1, Length(p) + 1);
      c := Copy(Result, 1, Pos('|', Result) - 1);
      Delete(Result, 1, Length(c) + 1);
      q := '_pxxbi_' + p;
      Result := '(lambda ' + q + c + ': ' + pre + p + Result + ')';
    end;
    while Pos('#', Result) > 0 do
      Result := Copy(Result, 1, Pos('#', Result) - 1) + q + Copy(Result, Pos('#', Result) + 1, Length(Result));
  end;

  function Name_(n: Integer): AnsiString;
  begin
    case n of
      0: Result := 'isinstance';
      1: Result := 'issubclass';
      2: Result := 'getattr';
      3: Result := 'hasattr';
      4: Result := 'setattr';
      5: Result := 'round';
      6: Result := 'format';
      7: Result := 'next';
      8: Result := 'range';
      9: Result := 'type';
      10: Result := 'sorted';
      11: Result := 'max';
      12: Result := 'min';
      13: Result := 'sum';
      14: Result := 'pow';
      15: Result := 'input';
      16: Result := 'Counter';
      17: Result := 'OrderedDict';
      18: Result := 'deque';
    else Result := 'defaultdict';
    end;
  end;

begin
  shared := ':';
  names := False;
  for i := lo + 1 to TokCount - 2 do
    if (Tokens[i - 1].Kind = tkDot) and PyNcIs(i, '__name__') then names := True;
  for i := TokCount - 2 downto lo + 1 do
  begin
    { `collections.Counter` }
    a := i;
    pre := '';
    if (i > lo + 3) and (Tokens[i - 1].Kind = tkDot) and PyNcIs(i - 2, 'collections') then
    begin a := i - 2; pre := 'collections.'; end
    else if (i > lo + 3) and (Tokens[i - 1].Kind = tkDot) then
    begin
      w := PyLexTokText(i - 2) + '.' + PyLexTokText(i);
      if (w = 'dict.fromkeys') or (w = 'float.fromhex') or (w = 'bytes.fromhex') or (w = 'bytearray.fromhex') or
         (w = 'int.from_bytes') or (w = 'str.maketrans') or (w = 'sys.exit') then
      begin a := i - 2; pre := PyLexTokText(a) + '.'; end;
    end;
    { `open(*a, **k)`: the call is of the value, too }
    star := (Tokens[i + 1].Kind = tkLParen) and (Tokens[i].Kind = tkIdent) and (Tokens[a - 1].Kind <> tkDot) and
            (Tokens[i - 1].Kind <> tkFunction) and ((a = i) or PyNcIs(i, 'from_bytes'));
    if star then
    begin
      w := ':' + PyLexTokText(i) + ':';
      { those the call itself has no way for }
      if Pos(w, ':open:isinstance:issubclass:slice:bytes:bytearray:divmod:list:set:tuple:frozenset:int:str:float:bool:') > 0 then star := PyCallHasStarArgAt(i + 1)
      else if Pos(w, ':enumerate:sum:zip:round:pow:complex:from_bytes:') > 0 then star := PySubKwStarAt(i + 1)
      else star := False;
    end;
    if star or (Tokens[i].Kind = tkIdent) and
       (Tokens[i + 1].Kind in [tkRParen, tkRBrack, tkEnd, tkComma, tkNewline, tkSemicolon, tkEOF, tkIf, tkElse]) and
       (Tokens[a - 1].Kind in [tkAssign, tkLParen, tkLBrack, tkComma, tkColon, tkExit, tkElse]) then
    begin
      q := 0;
      while (q < NW) and not PyNcIs(i, Name_(q)) do Inc(q);
      if q < NW then w := Name_(q)
      else if (pre <> '') and (pre <> 'collections.') then
      begin
        w := PyLexTokText(i);
        if w = 'fromkeys' then q := 24 else if w = 'fromhex' then q := 25
        else if w = 'from_bytes' then q := 26 else if w = 'exit' then q := 29 else q := 27;
        w := PyLexTokText(a);       { the name that must be the built-in }
      end
      else if PyNcIs(i, 'open') then begin q := 28; w := 'open'; end
      else if star then
      begin
        w := PyLexTokText(i);
        if w = 'divmod' then q := 20 else if w = 'enumerate' then q := 21 else if w = 'slice' then q := 30
        else if w = 'int' then q := 31 else if w = 'str' then q := 32 else if w = 'bytes' then q := 33
        else if w = 'bytearray' then q := 34 else if w = 'complex' then q := 35 else if w = 'zip' then q := 36
        else if w = 'float' then q := 38 else if w = 'bool' then q := 39 else q := 37;
      end
      else
      begin
        if not names then Continue;
        w := PyLexTokText(i);
        if w = 'divmod' then q := 20
        else if w = 'enumerate' then q := 21
        else if w = 'filter' then q := 22
        else if Pos(':' + w + ':', ONE) > 0 then q := 23
        else Continue;
      end;
      { the collections are type values of their own (PyCollTypeCode, PyDequeType) }
      if (pre = 'collections.') or (q in [16..19]) then Continue;
      { an annotation, an import, a class's base }
      k := PyNcLineStartOf(i, lo);
      if (Tokens[k].Kind = tkUses) or ((Tokens[k].Kind = tkFunction) and not star and ((q < 13) or (q in [20..23]) or (Tokens[a - 1].Kind <> tkAssign))) or PyNcIs(k, 'from') or PyNcIs(k, 'class') or
         PyNcIs(k, 'global') or PyNcIs(k, 'nonlocal') then Continue;
      if (Tokens[a - 1].Kind = tkColon) and not star and not PyNcIs(k, 'return') and (PySubOpenBefore(i, k) < 0) then Continue;
      if not star and (q >= 8) and (q <> 10) and not (q in [11..15]) and (q < 20) then
      begin
        z := PySubOpenBefore(i, k);
        ok := (Tokens[a - 1].Kind in [tkAssign, tkElse]) or ((z > k) and (Tokens[z].Kind in [tkLBrack, tkBegin])) or
              ((z = a - 1) and (z > k) and (Tokens[z].Kind = tkLParen) and
               (((q < 10) or (q >= 16)) and (PyNcIs(z - 1, 'map') or PyNcIs(z - 1, 'filter')) or PyNcIs(z - 1, 'partial')));
        if not ok then Continue;
      end;
      { the file's own name }
      ok := True;
      for k := lo to TokCount - 2 do
        if PyNcIs(k, w) then
        begin
          if ((Tokens[k + 1].Kind = tkAssign) and ((k = lo) or not (Tokens[k - 1].Kind in [tkColon, tkDot])) and (PySubOpenBefore(k, PyNcLineStartOf(k, lo)) < 0)) or ((k > lo) and ((Tokens[k - 1].Kind in [tkFunction, tkClass, tkFor]) or ((Tokens[k - 1].Kind = tkUses) and (q < 16)))) or
             ((k > lo) and (PyNcIs(k - 1, 'as') or PyNcIs(k - 1, 'for') or PyNcIs(k - 1, 'class'))) then
          begin ok := False; Break; end;
          z := PyNcLineStartOf(k, lo);
          { `(magic, format) = unpack(..)`, `format, n = ..`, `for (i, max) in ..` }
          if (Tokens[k + 1].Kind in [tkComma, tkRParen, tkRBrack, tkIn]) and
             ((Tokens[z].Kind in [tkLParen, tkLBrack, tkIdent, tkFor])) and
             not PyNcIs(z, 'from') and not PySubInClassBody(k, lo) then
            if PyNcBinds(z, PySubLineEnd(z), -1, -1, w) then begin ok := False; Break; end;
          { `all: list = []` }
          if (z = k) and (Tokens[k + 1].Kind = tkColon) and not PySubInClassBody(k, lo) then begin ok := False; Break; end;
          if (PyNcIs(z, 'from') and not ((q >= 16) and PyNcIs(z + 1, 'collections'))) or
             ((Tokens[z].Kind = tkFunction) and not (Tokens[k - 1].Kind in [tkAssign, tkColon, tkDot]) and (k < PySubClose(z + 2)) and (i > z) and
              ((PyNcEnd(z) < 0) or (i < PyNcEnd(z)))) then
          begin ok := False; Break; end;
        end;
      if not ok then Continue;
      t := Text_(q);
      { compared somewhere, `fn is pow`: one value for the file, or each use is
        an object of its own }
      if (pre = '') and (q in [0..7, 10..15]) and not star then
      begin
        if Pos(':' + w + ':', shared) <= 0 then
        begin
          ok := False;
          for k := lo + 1 to TokCount - 2 do
            if PyNcIs(k, w) and (Tokens[k + 1].Kind <> tkLParen) and
               ((Tokens[k - 1].Kind in [tkEq, tkNeq]) or PyNcIs(k - 1, 'is') or
                PyNcIs(k - 2, 'is') and ((Tokens[k - 1].Kind = tkNot) or PyNcIs(k - 1, 'not'))) then ok := True;
          if ok then shared := shared + w + ':';
        end;
        if Pos(':' + w + ':', shared) > 0 then
        begin
          PyNcSetName(i, '_pxxbv_' + w);
          Continue;
        end;
      end;
      { an object of the class does not bind it }
      if (Tokens[i - 1].Kind = tkAssign) and (Tokens[i + 1].Kind in [tkNewline, tkSemicolon]) and
         PySubInClassBody(PyNcLineStartOf(i, lo), lo) then t := 'staticmethod(' + t + ')';
      PySubSnippet(t + #10, Tokens[i].Line, b);
      while not (b.T[b.N - 1].Kind = tkRParen) do Dec(b.N);
      RemoveTokens(a, i - a + 1);
      PyTbInsert(a, b);
    end;
  end;
  { the shared ones: made ahead of the file's first statement, and the names
    they are compared with }
  for q := 0 to 15 do
  begin
    w := Name_(q);
    if Pos(':' + w + ':', shared) <= 0 then Continue;
    pre := '';
    for k := lo + 1 to TokCount - 2 do
      if PyNcIs(k, w) and (Tokens[k + 1].Kind <> tkLParen) and
         ((Tokens[k - 1].Kind in [tkEq, tkNeq]) or PyNcIs(k - 1, 'is') or
          PyNcIs(k - 2, 'is') and ((Tokens[k - 1].Kind = tkNot) or PyNcIs(k - 1, 'not'))) then
        PyNcSetName(k, '_pxxbv_' + w);
    PySubSnippet('_pxxbv_' + w + ' = ' + Text_(q) + #10, Tokens[lo].Line, b);
    while (b.N > 0) and (b.T[b.N - 1].Kind in [tkEOF, tkDedent]) do Dec(b.N);
    k := lo;
    while Tokens[k].Kind = tkNewline do Inc(k);
    if (Tokens[k].Kind = tkString) and (Tokens[k + 1].Kind = tkNewline) then k := k + 2;
    while PyNcIs(k, 'from') and PyNcIs(k + 1, '__future__') do k := PySubLineEnd(k) + 1;
    PyTbInsert(k, b);
  end;
end;

{ `sorted(xs, reverse=r)`: `reverse=bool(r)`. With an r of any type the call
  took the list form whatever xs was. }
procedure PySubReverseArg(lo: Integer);
var i, k, z, d, e: Integer; b: TPyTokBuf;
begin
  for i := TokCount - 6 downto lo + 1 do
    if (Tokens[i + 1].Kind = tkLParen) and
       ((PyNcIs(i, 'sorted') and (Tokens[i - 1].Kind <> tkDot)) or (PyNcIs(i, 'sort') and (Tokens[i - 1].Kind = tkDot))) then
    begin
      z := PySubClose(i + 1);
      d := 0;
      for k := z - 1 downto i + 2 do
        if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(d)
        else if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Dec(d)
        else if (d = 0) and (Tokens[k].Kind = tkAssign) and PyNcIs(k - 1, 'reverse') and
                (Tokens[k - 2].Kind in [tkComma, tkLParen]) then
        begin
          e := PySubExprEnd(k + 1);
          if (e = k + 2) and (PyNcIs(k + 1, 'True') or PyNcIs(k + 1, 'False') or (Tokens[k + 1].Kind in [tkTrue, tkFalse])) then Break;
          PyTbInit(b);
          PyTbAdd(b, tkRParen, '', Tokens[i].Line);
          PyTbInsert(e, b);
          PyTbInit(b);
          PyTbAdd(b, tkIdent, 'bool', Tokens[i].Line);
          PyTbAdd(b, tkLParen, '', Tokens[i].Line);
          PyTbInsert(k + 1, b);
          Break;
        end;
    end;
end;

{ A snippet's `class X:` without the class line and its suite's brackets }
procedure PySubSuiteOnly(var b: TPyTokBuf);
var j, e: Integer;
begin
  j := 0;
  while b.T[j].Kind <> tkIndent do Inc(j);
  Inc(j);
  for e := j to b.N - 1 do b.T[e - j] := b.T[e];
  b.N := b.N - j;
  while b.T[b.N - 1].Kind <> tkDedent do Dec(b.N);
  Dec(b.N);
end;

{ `from .sub import a, nm` at the top of a source text: `sub`; '' when there is
  none. all: every name such imports bind, `:a:nm:` }
function PySubBroughtBy(const t, nm: AnsiString; var all: AnsiString): AnsiString;
var p, e, q: Integer; w, sub: AnsiString; paren, asNow: Boolean;

  procedure Name_;
  begin
    if w = 'as' then asNow := True
    else if w <> '' then
    begin
      if (w = nm) and (Result = '') then Result := sub;
      if asNow then
      begin
        { the name in front of `as` is not bound }
        Delete(all, Length(all), 1);
        while (all <> '') and (all[Length(all)] <> ':') do Delete(all, Length(all), 1);
        asNow := False;
      end;
      all := all + w + ':';
    end;
    w := '';
  end;

begin
  Result := '';
  all := ':';
  p := 1;
  while p <= Length(t) do
  begin
    e := p;
    while (e <= Length(t)) and (t[e] <> #10) do Inc(e);
    if (t[p] = 'f') and (e - p > 12) and (Copy(t, p, 6) = 'from .') and (t[p + 6] in ['a'..'z', 'A'..'Z', '_']) then
    begin
      q := p + 6;
      sub := '';
      while t[q] in ['a'..'z', 'A'..'Z', '0'..'9', '_', '.'] do begin sub := sub + t[q]; Inc(q); end;
      if Copy(t, q, 8) = ' import ' then
      begin
        q := q + 8;
        paren := False;
        asNow := False;
        w := '';
        while (q <= Length(t)) and (t[q] <> '#') and (paren or (t[q] <> #10)) do
        begin
          if t[q] in ['a'..'z', 'A'..'Z', '0'..'9', '_'] then w := w + t[q]
          else
          begin
            Name_;
            if t[q] = '(' then paren := True
            else if t[q] = ')' then paren := False;
          end;
          Inc(q);
          { a comment between the names }
          if paren and (q <= Length(t)) and (t[q] = '#') then
          begin
            Name_;
            while (q <= Length(t)) and (t[q] <> #10) do Inc(q);
          end;
        end;
        Name_;
        if q > e then e := q;
      end;
    end;
    p := e + 1;
  end;
end;

{ Is nm, of the module `path`, a class with type parameters and no
  __class_getitem__? Through the from-imports of a package too. }
function PySubGenericIn(const nm, path: AnsiString; level, depth: Integer): Boolean;
var t, ln, sub: AnsiString; p, e, q: Integer;

  function WordAt(at: Integer): AnsiString;
  begin
    Result := '';
    while (at <= Length(ln)) and (ln[at] in ['a'..'z', 'A'..'Z', '0'..'9', '_', '.']) do
    begin
      Result := Result + ln[at];
      Inc(at);
    end;
  end;

begin
  Result := False;
  if (depth > 3) or not PySubFindModule(path, level) or PyMvPas then Exit;
  t := PyMvText;
  p := 1;
  while p <= Length(t) do
  begin
    e := p;
    while (e <= Length(t)) and (t[e] <> #10) do Inc(e);
    if t[p] = 'c' then
    begin
      ln := Copy(t, p, e - p);
      { not the `class Ruler` of a docstring }
      if (Copy(ln, 1, 6) = 'class ') and (WordAt(7) = nm) and
         (Pos(Copy(ln + ' ', 7 + Length(nm), 1), '([:') > 0) then
      begin
        q := 7 + Length(nm);
        Result := (Copy(ln, q, 1) = '[') or (Pos('Generic[', ln) > 0) or (Pos('Protocol[', ln) > 0);
        if Result then
        begin
          { its body, up to the next line that starts a statement }
          while e < Length(t) do
          begin
            p := e + 1;
            e := p;
            while (e <= Length(t)) and (t[e] <> #10) do Inc(e);
            if (e > p) and (t[p] in ['a'..'z', 'A'..'Z', '_', '@']) then Break;
            if Pos('def __class_getitem__', Copy(t, p, e - p)) > 0 then Result := False;
          end;
        end;
        Exit;
      end;
    end;
    p := e + 1;
  end;
  sub := PySubBroughtBy(t, nm, ln);
  if sub = '' then Exit;
  if path <> '' then sub := path + '/' + sub;
  Result := PySubGenericIn(nm, sub, level, depth + 1);
end;

{ `Ruler[Rule]()` and `R = Ruler[Rule]` of a class that `from .ruler import
  Ruler` brings: the subscript goes. }
procedure PySubImportedGenerics(lo: Integer);
var i, k, z, level: Integer; nm, path, done: AnsiString;
begin
  done := ':';
  for i := TokCount - 4 downto lo + 1 do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkLBrack) and (Tokens[i - 1].Kind <> tkDot) and
       (PyLexTokText(i)[1] in ['A'..'Z']) then
    begin
      z := PySubClose(i + 1);
      if (z < 0) or (z + 1 >= TokCount) then Continue;
      if not ((Tokens[z + 1].Kind = tkLParen) or
              ((Tokens[z + 1].Kind in [tkNewline, tkSemicolon]) and (Tokens[i - 1].Kind = tkAssign))) then Continue;
      nm := PyLexTokText(i);
      if Pos(':-' + nm + ':', done) > 0 then Continue;
      if Pos(':+' + nm + ':', done) = 0 then
      begin
        { the import that brings it }
        path := '';
        level := -1;
        for k := lo + 1 to TokCount - 2 do
          if PyNcIs(k, nm) and ((Tokens[k - 1].Kind = tkUses) or (Tokens[k - 1].Kind = tkComma) or (Tokens[k - 1].Kind = tkLParen) or
             (Tokens[k - 1].Kind = tkNewline)) and not PyNcIs(k + 1, 'as') and (level < 0) then
          begin
            z := PyNcLineOf(k);
            if not PyNcIs(z, 'from') then Continue;
            Inc(z);
            level := 0;
            while Tokens[z].Kind = tkDot do begin Inc(z); Inc(level); end;
            while (Tokens[z].Kind in [tkIdent, tkDot]) and (z < k) do
            begin
              if Tokens[z].Kind = tkDot then path := path + '/' else path := path + PyLexTokText(z);
              Inc(z);
            end;
          end;
        if (level < 0) or (path = 'typing') or not PySubGenericIn(nm, path, level, 0) then
        begin
          done := done + '-' + nm + ':';
          Continue;
        end;
        done := done + '+' + nm + ':';
      end;
      RemoveTokens(i + 1, PySubClose(i + 1) - i);
    end;
end;

{ `class Stack(Generic[T])`, `class Stack[T]`, `def f[T](x: T)`: the type
  parameters say nothing at run time. `Stack[int]` is Stack wherever it stands. }
procedure PySubGenerics(lo: Integer);
var i, k, z: Integer; names, nm: AnsiString; gen: Boolean;
begin
  names := ':';
  i := lo;
  while i < TokCount - 4 do
  begin
    if (Tokens[i].Kind in [tkClass, tkFunction]) and (Tokens[i + 1].Kind = tkIdent) and PyNcLineStart(i, lo) then
    begin
      nm := PyLexTokText(i + 1);
      gen := False;
      if Tokens[i + 2].Kind = tkLBrack then
      begin
        RemoveTokens(i + 2, PySubClose(i + 2) + 1 - (i + 2));
        gen := True;
      end;
      if (Tokens[i].Kind = tkClass) and (Tokens[i + 2].Kind = tkLParen) then
      begin
        z := PySubClose(i + 2);
        for k := i + 3 to z do
          if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkLBrack) and
             (PyNcIs(k, 'Generic') or PyNcIs(k, 'Protocol') or (Pos(':' + PyLexTokText(k) + ':', names) > 0)) then
            gen := True;
      end;
      if gen and (Tokens[i].Kind = tkClass) then
      begin
        for k := i to PyNcEnd(i) do
          if (Tokens[k].Kind = tkFunction) and PyNcIs(k + 1, '__class_getitem__') then gen := False;
        if gen then names := names + nm + ':';
      end;
    end;
    Inc(i);
  end;
  if names = ':' then Exit;
  for i := TokCount - 3 downto lo + 1 do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkLBrack) and (Tokens[i - 1].Kind <> tkDot) and
       (Pos(':' + PyLexTokText(i) + ':', names) > 0) then
      RemoveTokens(i + 1, PySubClose(i + 1) - i);
end;

{ `C[k]` for a class with `__class_getitem__`, its own or a base's, calls it;
  in an annotation or as a base class the subscript says nothing. }
procedure PySubClassItems(lo: Integer);
var i, k, z, d, o, e: Integer; names: AnsiString; hit, wide: Boolean; b: TPyTokBuf;
begin
  names := ':';
  i := lo;
  while i < TokCount - 4 do
  begin
    if (Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) and PyNcLineStart(i, lo) then
    begin
      hit := False;
      if Tokens[i + 2].Kind = tkLParen then
        for k := i + 3 to PySubClose(i + 2) do
          if (Tokens[k].Kind = tkIdent) and (Pos(':' + PyLexTokText(k) + ':', names) > 0) then hit := True;
      k := i;
      e := PyNcEnd(i);
      while k < e do
      begin
        if (Tokens[k].Kind = tkFunction) and PyNcIs(k + 1, '__class_getitem__') and PySubInClassBody(k, lo) then
        begin
          hit := True;
          if PySubDecorated(k, lo) = k then
          begin
            PyTbInit(b);
            PyTbAdd(b, tkAt, '', Tokens[k].Line);
            PyTbAdd(b, tkIdent, 'classmethod', Tokens[k].Line);
            PyTbAdd(b, tkNewline, '', Tokens[k].Line);
            PyTbInsert(k, b);
            k := k + 3;
            e := PyNcEnd(i);
          end;
        end;
        Inc(k);
      end;
      if hit then names := names + PyLexTokText(i + 1) + ':';
    end;
    Inc(i);
  end;
  if names = ':' then Exit;
  for i := TokCount - 3 downto lo + 2 do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkLBrack) and (Tokens[i - 1].Kind <> tkDot) and
       (Pos(':' + PyLexTokText(i) + ':', names) > 0) then
    begin
      z := PySubClose(i + 1);
      { the bracket it stands in, and whether a class or def header opened it }
      o := i - 1;
      d := 0;
      while (o > lo) and (d >= 0) and not (Tokens[o].Kind in [tkNewline, tkIndent, tkDedent]) do
      begin
        if Tokens[o].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(d)
        else if Tokens[o].Kind in [tkLParen, tkLBrack, tkBegin] then Dec(d);
        if d >= 0 then Dec(o);
      end;
      hit := (Tokens[i - 1].Kind = tkGt) and (Tokens[i - 2].Kind = tkMinus);
      if (d < 0) and (o >= lo + 2) and (Tokens[o].Kind = tkLParen) and (Tokens[o - 2].Kind in [tkClass, tkFunction]) then
        hit := hit or (Tokens[o - 2].Kind = tkClass) or (Tokens[i - 1].Kind = tkColon);
      { `x: C[int] = ..`, `self.x: C[int]` }
      if (d >= 0) and (Tokens[i - 1].Kind = tkColon) and (Tokens[i - 2].Kind = tkIdent) then
      begin
        k := i - 2;
        while (Tokens[k - 1].Kind = tkDot) and (Tokens[k - 2].Kind = tkIdent) do k := k - 2;
        if Tokens[k - 1].Kind in [tkNewline, tkIndent, tkDedent] then hit := True;
      end;
      if hit then
      begin
        RemoveTokens(i + 1, z - i);
        Continue;
      end;
      wide := False;
      d := 0;
      for k := i + 2 to z - 1 do
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
        else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
        else if (d = 0) and (Tokens[k].Kind = tkComma) then wide := True;
      Tokens[z].Kind := tkRParen;
      Tokens[i + 1].Kind := tkLParen;
      PyTbInit(b);
      if wide then
      begin
        PyTbAdd(b, tkRParen, '', Tokens[i].Line);
        PyTbInsert(z, b);
        PyTbInit(b);
        PyTbAdd(b, tkLParen, '', Tokens[i].Line);
        PyTbInsert(i + 1, b);
        PyTbInit(b);
      end;
      PyTbAdd(b, tkDot, '', Tokens[i].Line);
      PyTbAdd(b, tkIdent, '__class_getitem__', Tokens[i].Line);
      PyTbInsert(i + 1, b);
    end;
end;

{ `a = 1; b = 2`: a statement to a line, as the passes that look for the
  bindings of a name expect. A line that opens a suite keeps its own. }
procedure PySubFieldLines(lo: Integer);
var i, d: Integer; suite: Boolean;

  procedure Look(k: Integer);
  begin
    suite := (Tokens[k].Kind in [tkIf, tkElse, tkFunction, tkClass, tkWhile, tkFor, tkTry, tkExcept, tkFinally, tkWith]) or
             (Tokens[k].Kind = tkIdent) and (Pos(':' + PyLexTokText(k) + ':', ':for:with:while:elif:async:match:case:try:finally:') > 0);
  end;

begin
  d := 0;
  Look(lo);
  i := lo;
  while i < TokCount - 1 do
  begin
    if Tokens[i].Kind in [tkNewline, tkIndent, tkDedent] then
    begin
      d := 0;
      Look(i + 1);
    end
    else if Tokens[i].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
    else if Tokens[i].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
    else if (Tokens[i].Kind = tkSemicolon) and (d = 0) and not suite then
    begin
      if Tokens[i + 1].Kind = tkNewline then begin RemoveTokens(i, 1); Continue; end;
      Tokens[i].Kind := tkNewline;
    end;
    Inc(i);
  end;
end;

function PySubDefOf(i, lo: Integer): Integer;
{ The `def` a token belongs to, its header included; -1 at module level }
var k: Integer;
begin
  while i >= lo do
  begin
    k := i;
    while (k > lo) and not (Tokens[k].Kind in [tkNewline, tkIndent, tkDedent, tkFunction]) do Dec(k);
    if Tokens[k].Kind = tkFunction then begin Result := k; Exit; end;
    i := PySubOuter(i, lo);
    if i >= 0 then
      while (i < TokCount - 1) and not (Tokens[i].Kind in [tkNewline, tkFunction]) do Inc(i);
  end;
  Result := -1;
end;

{ `m[1] if (m := f()) else x` reads the name to the left of the place that
  binds it. A name nothing before the statement mentions gets `m = None` in
  front of the statement, for the parser to know it. }
procedure PySubWalrusFirst(lo: Integer);
var i, k, st, ind: Integer; nm: AnsiString; used, lam: Boolean; b: TPyTokBuf;

  { is the name at k one of a lambda or a comprehension around it }
  function Inner(k: Integer): Boolean;
  var p, d, q, c: Integer;
  begin
    Result := False;
    p := k;
    d := 0;
    while (p > lo) and not Result and not ((d = 0) and (Tokens[p - 1].Kind in [tkNewline, tkIndent, tkDedent])) do
    begin
      if (p < k) and (Tokens[p].Kind in [tkRParen, tkRBrack, tkEnd]) then Inc(d)
      else if Tokens[p].Kind in [tkLParen, tkLBrack, tkBegin] then
      begin
        if d > 0 then Dec(d)
        else
        begin
          c := PySubClose(p);
          q := PySubTop(p + 1, c, tkIdent, 'for');
          while (q > 0) and not Result do
          begin
            Inc(q);
            while (q < c) and (Tokens[q].Kind <> tkIn) do
            begin
              if (Tokens[q].Kind = tkIdent) and PyNcIs(q, nm) then Result := True;
              Inc(q);
            end;
            q := PySubTop(q, c, tkIdent, 'for');
          end;
        end;
      end
      else if (d = 0) and PyNcIs(p, 'lambda') then
        for q := p + 1 to PyLambdaColon(p) do
          if PyNcIs(q, nm) and (Tokens[q - 1].Kind <> tkAssign) then Result := True;
      Dec(p);
    end;
  end;

begin
  i := lo + 1;
  while i < TokCount - 3 do
  begin
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkColon) and (Tokens[i + 2].Kind = tkAssign) then
    begin
      nm := PyLexTokText(i);
      st := i;
      while (st > lo) and not (Tokens[st - 1].Kind in [tkNewline, tkIndent, tkDedent]) do Dec(st);
      used := False;
      lam := False;
      for k := st to i - 1 do
      begin
        if PyNcIs(k, 'lambda') then lam := True;
        if (Tokens[k].Kind = tkIdent) and PyNcIs(k, nm) and ((k = lo) or (Tokens[k - 1].Kind <> tkDot)) and
           (Tokens[k + 1].Kind <> tkAssign) and not ((Tokens[k + 1].Kind = tkColon) and (Tokens[k + 2].Kind = tkAssign)) then
          used := True;
      end;
      if used and not lam and not PyNcIs(st, 'elif') and not (Tokens[st].Kind in [tkElse, tkExcept, tkAt]) then
      begin
        { mentioned before, in the def the statement is in }
        ind := PySubDefOf(st, lo);
        k := st - 1;
        while used and (k >= lo) and (k >= ind) do
        begin
          if (Tokens[k].Kind = tkIdent) and PyNcIs(k, nm) and ((k = lo) or (Tokens[k - 1].Kind <> tkDot)) and
             (PySubDefOf(k, lo) = ind) and not Inner(k) then used := False;
          Dec(k);
        end;
        if used then
        begin
          PySubSnippet(nm + ' = None'#10, Tokens[st].Line, b);
          while b.T[b.N - 1].Kind = tkEOF do Dec(b.N);
          PyTbInsert(st, b);
          i := i + b.N;
        end;
      end;
    end;
    Inc(i);
  end;
end;

{ How many arguments, the object included, a method of a builtin type gets when
  it is passed on as a value; 0 for one the parser knows or nobody passes }
function PySubTypeMethArgs(const t, m: AnsiString): Integer;
var k: AnsiString;
begin
  k := ':' + m + ':';
  Result := 0;
  if t = 'str' then
  begin
    if Pos(k, ':strip:lstrip:rstrip:split:rsplit:splitlines:encode:') > 0 then Result := 1
    else if Pos(k, ':join:startswith:endswith:count:find:rfind:index:partition:rpartition:removeprefix:removesuffix:zfill:ljust:rjust:center:') > 0 then Result := 2
    else if m = 'replace' then Result := 3;
  end
  else if t = 'list' then
  begin
    if Pos(k, ':pop:copy:reverse:sort:clear:') > 0 then Result := 1
    else if Pos(k, ':append:extend:remove:count:index:') > 0 then Result := 2
    else if m = 'insert' then Result := 3;
  end
  else if t = 'dict' then
  begin
    if Pos(k, ':items:keys:values:copy:clear:popitem:') > 0 then Result := 1
    else if Pos(k, ':get:pop:update:') > 0 then Result := 2;
  end
  else if (t = 'set') or (t = 'frozenset') then
  begin
    if Pos(k, ':copy:pop:clear:') > 0 then Result := 1
    else if Pos(k, ':add:discard:remove:union:intersection:difference:symmetric_difference:issubset:issuperset:isdisjoint:update:') > 0 then Result := 2;
  end
  else if t = 'bytes' then
  begin
    if Pos(k, ':decode:strip:split:hex:upper:lower:') > 0 then Result := 1;
  end
  else if (t = 'int') and (Pos(k, ':bit_length:bit_count:') > 0) or
          (t = 'float') and (Pos(k, ':is_integer:hex:as_integer_ratio:') > 0) then Result := 1;
end;

{ What such a method also takes, with the value it has when left out:
  `f = str.split; f(s, ",")` }
function PySubTypeMethOpt(const t, m: AnsiString): AnsiString;
var k: AnsiString;
begin
  k := ':' + m + ':';
  Result := '';
  if (t = 'str') or (t = 'bytes') then
  begin
    if Pos(k, ':strip:lstrip:rstrip:') > 0 then Result := '_pxxo1=None'
    else if Pos(k, ':split:rsplit:') > 0 then Result := '_pxxo1=None, _pxxo2=-1'
    else if m = 'splitlines' then Result := '_pxxo1=False'
    else if (m = 'encode') or (m = 'decode') then Result := '_pxxo1="utf-8", _pxxo2="strict"'
    else if m = 'replace' then Result := '_pxxo1=-1'
    else if Pos(k, ':ljust:rjust:center:') > 0 then Result := '_pxxo1=" "';
  end
  else if (t = 'dict') and (m = 'get') then Result := '_pxxo1=None'
  else if (t = 'list') and (m = 'pop') then Result := '_pxxo1=-1';
end;

{ `map(str.strip, xs)`, `reduce(set.union, ss)`: the method as a lambda }
procedure PySubTypeMethods(lo: Integer);
var i, n, k, c, e: Integer; t, m, a, w, o: AnsiString; b: TPyTokBuf;
begin
  for i := TokCount - 4 downto lo + 1 do
  begin
    if (Tokens[i].Kind <> tkIdent) or (Tokens[i + 1].Kind <> tkDot) or (Tokens[i + 2].Kind <> tkIdent) or
       (Tokens[i + 3].Kind in [tkDot, tkAssign]) or (Tokens[i - 1].Kind = tkDot) then Continue;
    t := PyLexTokText(i);
    m := PyLexTokText(i + 2);
    { `bool.__mro__`: asked of the type as a value }
    if ((m = '__mro__') or (m = '__bases__') or (m = '__base__')) and
       (Pos(':' + t + ':', ':int:str:float:bool:bytes:bytearray:list:tuple:dict:set:frozenset:object:') > 0) and
       (PySubTopDef(lo, i) < 0) then
    begin
      PySubSnippet('getattr(' + t + ', "' + m + '")'#10, Tokens[i].Line, b);
      while b.T[b.N - 1].Kind <> tkRParen do Dec(b.N);
      RemoveTokens(i, 3);
      PyTbInsert(i, b);
      Continue;
    end;
    n := PySubTypeMethArgs(t, m);
    { a default `f=str.lower` would be typed a str }
    if (n = 0) and (t = 'str') and (Tokens[i - 1].Kind = tkAssign) and (Tokens[i + 3].Kind in [tkComma, tkRParen]) and
       (Pos(':' + m + ':', ':lower:upper:title:capitalize:swapcase:casefold:isdigit:isalpha:isalnum:isspace:isupper:islower:' +
                           'isnumeric:isdecimal:isidentifier:istitle:isprintable:isascii:') > 0) then n := 1;
    if (n = 0) and (Pos(':' + t + '.' + m + ':', ':str.lower:str.upper:str.title:str.capitalize:str.isdigit:str.isalpha:') = 0) or
       (PySubTopDef(lo, i) >= 0) or PySubBoundIn(i, lo, t) then Continue;
    { `__getattr__ = dict.get` in a class; and `dict.get(self, k)` in a subclass
      of dict passes over its own get: the parser does both }
    if PySubInClassBody(i, lo) and (Tokens[i - 1].Kind = tkAssign) and PyNcLineStart(i - 2, lo) or
       (Tokens[i + 3].Kind = tkLParen) and (t <> 'str') then Continue;
    if Tokens[i + 3].Kind = tkLParen then
    begin
      { `str.strip(x, y)` is `(x).strip(y)` }
      c := PySubClose(i + 3);
      e := PySubTop(i + 4, c, tkComma, '');
      if e < 0 then e := c;
      if (e = i + 4) or (Tokens[i + 4].Kind = tkStar) or PyNcIs(i + 4, 'lambda') or
         (PySubTop(i + 4, e, tkIdent, 'for') > 0) then Continue;
      PyTbInit(b);
      if e > i + 5 then PyTbAdd(b, tkLParen, '', Tokens[i].Line);
      for k := i + 4 to e - 1 do PyTbTok(b, Tokens[k]);
      if e > i + 5 then PyTbAdd(b, tkRParen, '', Tokens[i].Line);
      PyTbTok(b, Tokens[i + 1]);
      PyTbTok(b, Tokens[i + 2]);
      PyTbTok(b, Tokens[i + 3]);
      if e < c then Inc(e);
      RemoveTokens(i, e - i);
      PyTbInsert(i, b);
      Continue;
    end;
    if n = 0 then Continue;
    a := '';
    for k := 2 to n do
    begin
      if k > 2 then a := a + ', ';
      Str(k, w);
      a := a + '_pxxa' + w;
    end;
    w := '';
    if a <> '' then w := ', ' + a;
    o := PySubTypeMethOpt(t, m);
    if o <> '' then
    begin
      w := w + ', ' + o;
      if a <> '' then a := a + ', ';
      a := a + '_pxxo1';
      if Pos('_pxxo2', o) > 0 then a := a + ', _pxxo2';
    end;
    PySubSnippet('(lambda _pxxs' + w + ': _pxxs.' + m + '(' + a + '))'#10, Tokens[i].Line, b);
    while b.T[b.N - 1].Kind in [tkNewline, tkEOF] do Dec(b.N);
    RemoveTokens(i, 3);
    PyTbInsert(i, b);
  end;
end;

{ `reg: ClassVar[dict] = {}` is `reg = {}`: no field, and one dict for the class }
procedure PySubClassVars(lo: Integer);
var i, k: Integer;
begin
  for i := TokCount - 6 downto lo do
  begin
    if (Tokens[i].Kind <> tkIdent) or (Tokens[i + 1].Kind <> tkColon) or not PyNcLineStart(i, lo) then Continue;
    k := i + 2;
    if PyNcIs(k, 'typing') and (Tokens[k + 1].Kind = tkDot) then k := k + 2;
    if not PyNcIs(k, 'ClassVar') then Continue;
    Inc(k);
    if Tokens[k].Kind = tkLBrack then k := PySubClose(k) + 1;
    if (Tokens[k].Kind = tkAssign) and PySubInClassBody(i, lo) then RemoveTokens(i + 1, k - i - 1);
  end;
end;

{ Does the def at f list nm among its parameters? }
function PySubHasParam(f: Integer; const nm: AnsiString): Boolean;
var k, c: Integer;
begin
  Result := False;
  k := f;
  while (k < TokCount - 1) and (Tokens[k].Kind <> tkLParen) do Inc(k);
  c := PySubClose(k);
  for k := k + 1 to c - 1 do
    if PyNcIs(k, nm) and (Tokens[k - 1].Kind in [tkLParen, tkComma, tkStar]) then begin Result := True; Exit; end;
end;

function PySubLineEnd(i: Integer): Integer;
begin
  while (i < TokCount - 1) and (Tokens[i].Kind <> tkNewline) do Inc(i);
  Result := i;
end;

function PySubSaysGlobal(g: Integer; const nm: AnsiString; lo: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  for k := g to PyNcEnd(g) - 2 do
    if PyNcIs(k, 'global') and PyNcLineStart(k, lo) and (PySubDefOf(k, lo) = g) and
       (PySubTop(k, PySubLineEnd(k), tkIdent, nm) > 0) then begin Result := True; Exit; end;
end;

{ `global x` in a def inside a def that has an x of its own: the parser would
  take the nearer one, so the outer def's x gets another name. }
procedure PySubGlobalUnder(lo: Integer);
var i, k, g, f, e, q: Integer; nm: AnsiString; ok: Boolean;
begin
  for i := lo to TokCount - 3 do
  begin
    if not PyNcIs(i, 'global') or not PyNcLineStart(i, lo) then Continue;
    g := PySubDefOf(i, lo);
    if g < 0 then Continue;
    f := PySubOuter(g, lo);
    if f < 0 then Continue;
    while (f < g) and not (Tokens[f].Kind in [tkNewline, tkFunction]) do Inc(f);
    f := PySubDefOf(f, lo);
    if f < 0 then Continue;
    e := PyNcEnd(f);
    q := i + 1;
    while Tokens[q].Kind = tkIdent do
    begin
      nm := PyLexTokText(q);
      ok := False;
      for k := f to e - 2 do
        if PyNcIs(k, nm) then
        begin
          if (Tokens[k + 1].Kind = tkAssign) and PyNcLineStart(k, lo) and (PySubDefOf(k, lo) = f) then ok := True;
        end
        else if PyNcIs(k, 'global') and PyNcLineStart(k, lo) and (PySubDefOf(k, lo) = f) and
                (PySubTop(k, PySubLineEnd(k), tkIdent, nm) > 0) then begin ok := False; Break; end;
      if ok and not PySubHasParam(f, nm) then
        for k := f to e - 2 do
          if (Tokens[k].Kind = tkIdent) and PyNcIs(k, nm) and (Tokens[k - 1].Kind <> tkDot) and
             not ((Tokens[k + 1].Kind = tkAssign) and (Tokens[k - 1].Kind in [tkLParen, tkComma]) and not PyNcLineStart(k, lo)) then
          begin
            g := PySubDefOf(k, lo);
            if (g <> f) and (PySubHasParam(g, nm) or PySubSaysGlobal(g, nm, lo)) then Continue;
            PyNcSetName(k, '_pxxl_' + nm);
          end;
      Inc(q);
      if Tokens[q].Kind = tkComma then Inc(q);
    end;
  end;
end;

{ `global x` in a def, x read in another one or by the module, and no line of
  the module itself binds it: `x = None; del x` before the module's first def gives the reader a
  variable to name. }
procedure PySubGlobalOnly(lo: Integer);
var i, k, q, g, at, first: Integer; nm, seen: AnsiString; b: TPyTokBuf; asked, own: Boolean;

  function Binds(g: Integer; const nm: AnsiString): Boolean;
  var k: Integer;
  begin
    Result := False;
    for k := g to PyNcEnd(g) - 2 do
      if PyNcIs(k, nm) and ((Tokens[k + 1].Kind = tkAssign) or (Tokens[k - 1].Kind in [tkFor, tkFunction, tkClass, tkUses]) or
                            PyNcIs(k - 1, 'as')) then begin Result := True; Exit; end;
  end;

begin
  first := lo;
  while (first < TokCount - 2) and
        not (PyNcLineStart(first, lo) and (PySubOuter(first, lo) < 0) and
             ((Tokens[first].Kind in [tkFunction, tkClass, tkAt]) or PyNcIs(first, 'async'))) do Inc(first);
  if first >= TokCount - 2 then Exit;
  seen := ':';
  i := TokCount - 3;
  while i > first do
  begin
    if PyNcIs(i, 'global') and PyNcLineStart(i, lo) and (PySubDefOf(i, lo) >= 0) then
    begin
      q := i + 1;
      while Tokens[q].Kind = tkIdent do
      begin
        nm := PyLexTokText(q);
        if Pos(':' + nm + ':', seen) = 0 then
        begin
          seen := seen + nm + ':';
          asked := False;
          own := False;
          for k := lo to TokCount - 2 do
            if (Tokens[k].Kind = tkIdent) and PyNcIs(k, nm) and ((k = lo) or (Tokens[k - 1].Kind <> tkDot)) then
            begin
              g := PySubDefOf(k, lo);
              if g < 0 then
              begin
                { any line of the module that could bind it }
                at := k;
                while (at > lo) and not PyNcLineStart(at, lo) do Dec(at);
                if ((k = at) and not (Tokens[k + 1].Kind in [tkNewline, tkLParen, tkDot, tkLBrack])) or
                   (Tokens[at].Kind in [tkUses, tkFor]) or PyNcIs(at, 'from') or PyNcIs(at, 'with') or
                   PyNcIs(at, 'except') or PyNcIs(at, 'async') or PyNcIs(at, 'type') or
                   (Tokens[k - 1].Kind in [tkFunction, tkClass]) or
                   ((PySubTop(k, PySubLineEnd(k), tkAssign, '') > 0) and not (Tokens[at].Kind in [tkFunction, tkClass]) and
                    (PySubTop(k, PySubLineEnd(k), tkAssign, '') = PySubTop(at, PySubLineEnd(k), tkAssign, ''))) then
                  own := True
                else if Tokens[at].Kind in [tkFunction, tkClass] then
                else if Tokens[k + 1].Kind <> tkAssign then asked := True;
              end
              else if (Tokens[k - 1].Kind in [tkFunction, tkClass]) and (PySubOuter(k, lo) < 0) then own := True
              else if PySubSaysGlobal(g, nm, lo) then
              begin
                { read in one def and stored in another }
                if g <> PySubDefOf(i, lo) then asked := True;
              end
              else if not PySubHasParam(g, nm) and not Binds(g, nm) then asked := True;
            end;
          if asked and not own then
          begin
            PySubSnippet(nm + ' = None' + #10 + 'del ' + nm + #10, Tokens[first].Line, b);
            while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
            PyTbInsert(first, b);
            Inc(i, b.N);
            Inc(q, b.N);
            first := first + b.N;
          end;
        end;
        Inc(q);
        if Tokens[q].Kind = tkComma then Inc(q);
      end;
    end;
    Dec(i);
  end;
end;

{ `x = property(g, s)` in a class body is the decorated form, which a subclass
  can override:
      T = property(lambda self: E)     @property
                                       def T(self): return E
      x = property(g, fset=s)          @property
                                       def x(self): return C.g(self)
                                       @x.setter
                                       def x(self, value): C.s(self, value) }
procedure PySubPropertyCalls(lo: Integer);
var i, c, k, a, e, slot, n, j, line, col, cls: Integer; prop: AnsiString;
    from, till: array[0..3] of Integer; pre, d: TPyTokBuf;

  procedure Def(q: Integer; const deco, extra: AnsiString);
  var h, g, own: Integer; lam, params: Boolean;
  begin
    lam := PyNcIs(from[q], 'lambda');
    own := 0;
    if not lam and (till[q] = from[q] + 1) and (Tokens[from[q]].Kind = tkIdent) then
    begin
      for g := cls to i do
        if (Tokens[g].Kind = tkFunction) and PyNcIs(g + 1, PyLexTokText(from[q])) and PySubInClassBody(g, lo) then own := 2;
      if own > 0 then
        for g := lo to TokCount - 2 do
          if ((g < cls) or (g > i)) and (Tokens[g].Kind = tkFunction) and PyNcIs(g + 1, PyLexTokText(from[q])) then own := 1;
    end;
    { a def of the class: by its class when there is another of that name, which
      a subclass may have and the property is not to call }
    if own = 2 then
      PySubSnippet('@' + deco + #10'def ' + prop + '(self' + extra + '): return self.' + PyLexTokText(from[q]) + '(' +
                   Copy(extra, 3, 99) + ')'#10, line, d)
    else if own = 1 then
      PySubSnippet('@' + deco + #10'def ' + prop + '(self' + extra + '): return ' + PyLexTokText(cls + 1) + '.' +
                   PyLexTokText(from[q]) + '(self' + extra + ')'#10, line, d)
    else if lam then PySubSnippet('@' + deco + #10'def ' + prop + '(): return 1'#10, line, d)
    else PySubSnippet('@' + deco + #10'def ' + prop + '(self' + extra + '): return (1)(self' + extra + ')'#10, line, d);
    col := from[q] - 1;
    if lam then col := PySubTop(from[q] + 1, till[q], tkColon, '');
    params := False;
    for h := 0 to d.N - 1 do
    begin
      if d.T[h].Kind = tkEOF then Break;
      if d.T[h].Kind = tkInteger then
      begin
        for g := col + 1 to till[q] - 1 do PyTbTok(pre, Tokens[g]);
        Continue;
      end;
      { a setter's value is nobody's, and `setattr(..)` has none }
      if (d.T[h].Kind = tkExit) and (q > 0) then Continue;
      { the snippet's lexer takes another decorator apart by itself }
      if (h = 1) and (q = 0) and PyNcIs(i + 2, 'cached_property') then PyTbAdd(pre, tkIdent, 'cached_property', line)
      else PyTbTok(pre, d.T[h]);
      if lam and (d.T[h].Kind = tkLParen) and not params then
      begin
        for g := from[q] + 1 to col - 1 do PyTbTok(pre, Tokens[g]);
        params := True;
      end;
    end;
  end;

begin
  for i := TokCount - 6 downto lo do
  begin
    if (Tokens[i].Kind <> tkIdent) or (Tokens[i + 1].Kind <> tkAssign) or (Tokens[i + 3].Kind <> tkLParen) or
       not (PyNcIs(i + 2, 'property') or PyNcIs(i + 2, 'cached_property')) or not PyNcLineStart(i, lo) or not PySubInClassBody(i, lo) then Continue;
    c := PySubClose(i + 3);
    if Tokens[c + 1].Kind <> tkNewline then Continue;
    line := Tokens[i].Line;
    for k := 0 to 3 do from[k] := -1;
    n := 0;
    a := i + 4;
    while a < c do
    begin
      e := a;
      if PyNcIs(a, 'lambda') then e := PySubTop(a + 1, c, tkColon, '');
      if e < 0 then e := a;
      e := PySubTop(e, c, tkComma, '');
      if e < 0 then e := c;
      slot := n;
      if (Tokens[a].Kind = tkIdent) and (Tokens[a + 1].Kind = tkAssign) then
      begin
        slot := -1;
        if PyNcIs(a, 'fget') then slot := 0
        else if PyNcIs(a, 'fset') then slot := 1
        else if PyNcIs(a, 'fdel') then slot := 2
        else if PyNcIs(a, 'doc') then slot := 3;
        a := a + 2;
      end;
      if (slot < 0) or (slot > 3) then Break;
      from[slot] := a;
      till[slot] := e;
      Inc(n);
      a := e + 1;
    end;
    if (from[0] < 0) or (Tokens[from[0]].Kind = tkNil) or (n > 4) then Continue;
    cls := PySubOuter(i, lo);
    while (cls < i) and (Tokens[cls].Kind <> tkClass) do Inc(cls);
    if cls >= i then Continue;
    { `x = property(x)`: the parser knows that one }
    if PyNcIs(from[0], PyLexTokText(i)) then Continue;
    prop := PyLexTokText(i);
    PyTbInit(pre);
    for j := 0 to 2 do
    begin
      if (from[j] < 0) or (Tokens[from[j]].Kind = tkNil) then Continue;
      if j = 0 then Def(j, 'property', '')
      else if j = 1 then Def(j, prop + '.setter', ', value')
      else Def(j, prop + '.deleter', '');
    end;
    RemoveTokens(i, c + 2 - i);
    PyTbInsert(i, pre);
  end;
end;

{ `Counter(x for x in xs)` is `Counter((x for x in xs))`, and so for the other
  collections }
procedure PySubBareGen(lo: Integer);
var i, c, k: Integer; b: TPyTokBuf;
begin
  for i := TokCount - 6 downto lo do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkLParen) and
       (PyNcIs(i, 'Counter') or PyNcIs(i, 'deque') or PyNcIs(i, 'OrderedDict')) and
       ((i = lo) or not (Tokens[i - 1].Kind in [tkFunction, tkClass])) then
    begin
      c := PySubClose(i + 1);
      k := PySubTop(i + 2, c, tkIdent, 'for');
      if (k <= i + 2) or (k >= c) then Continue;
      PyTbInit(b);
      PyTbAdd(b, tkRParen, '', Tokens[c].Line);
      PyTbInsert(c, b);
      PyTbInit(b);
      PyTbAdd(b, tkLParen, '', Tokens[i].Line);
      PyTbInsert(i + 2, b);
    end;
end;

{ A `*xs` among the arguments of a builtin that takes any number of them:
      zip(a, *xs)      zip(*[a, *xs])
      max(a, *xs)      max([a, *xs])
      map(f, a, *xs)   (g(*t) for g in [f] for t in zip(*[a, *xs]))
      s.union(*xs)     s.union([y for x in [*xs] for y in x])
      s.update(a, b)   s.update([y for x in [a, b] for y in x])
      set.union(*xs)   pyset_all([*xs], 1)
      range(*xs)       a lambda that counts them }
function PySubSetOp(const nm: AnsiString): Integer;
begin
  Result := 0;
  if (nm = 'union') or (nm = 'update') then Result := 1
  else if (nm = 'intersection') or (nm = 'intersection_update') then Result := 2
  else if (nm = 'difference') or (nm = 'difference_update') then Result := 3;
end;

{ `sorted(xs, key=f, **k)` -> `pysorted_kw([xs], {"key": f, **k})`; max and min
  the same way, with a last argument that says which. }
procedure PySubSortedKw(lo: Integer);
var i, c, k, d, a, line: Integer; nm: AnsiString; first, star, inKw, lam: Boolean; pos, kws, w: TPyTokBuf;
begin
  for i := TokCount - 5 downto lo + 1 do
  begin
    if (Tokens[i].Kind <> tkIdent) or (Tokens[i + 1].Kind <> tkLParen) then Continue;
    if not (PyNcIs(i, 'sorted') or PyNcIs(i, 'max') or PyNcIs(i, 'min')) then Continue;
    if Tokens[i - 1].Kind in [tkDot, tkFunction] then Continue;
    nm := PyLexTokText(i);
    c := PySubClose(i + 1);
    { a `**` that opens an argument }
    star := False;
    d := 0;
    for k := i + 2 to c - 2 do
    begin
      if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
      else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
      else if (d = 0) and (Tokens[k].Kind = tkStar) and (Tokens[k + 1].Kind = tkStar) and
              (Tokens[k - 1].Kind in [tkComma, tkLParen]) then star := True;
    end;
    if not star or (PySubTopDef(lo, i) >= 0) then Continue;
    line := Tokens[i].Line;
    PyTbInit(pos);
    PyTbInit(kws);
    first := True;
    inKw := False;
    lam := False;
    d := 0;
    a := i + 2;
    k := a;
    while k < c do
    begin
      if first then
      begin
        inKw := (Tokens[k].Kind = tkStar) and (Tokens[k + 1].Kind = tkStar) or
                (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkAssign);
        if inKw and (Tokens[k].Kind = tkIdent) then
        begin
          PyTbAdd(kws, tkString, PyLexTokText(k), line);
          PyTbAdd(kws, tkColon, '', line);
          k := k + 2;
        end;
      end;
      first := False;
      if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
      else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
      else if (d = 0) and PyNcIs(k, 'lambda') then lam := True
      else if (d = 0) and (Tokens[k].Kind = tkColon) then lam := False
      else if (d = 0) and (Tokens[k].Kind = tkComma) and not lam then first := True;
      if inKw then PyTbTok(kws, Tokens[k]) else PyTbTok(pos, Tokens[k]);
      Inc(k);
    end;
    PyTbInit(w);
    if nm = 'sorted' then PyTbAdd(w, tkIdent, 'pysorted_kw', line) else PyTbAdd(w, tkIdent, 'pyextreme_kw', line);
    PyTbAdd(w, tkLParen, '', line);
    PyTbAdd(w, tkLBrack, '', line);
    PyTbCat(w, pos);
    PyTbAdd(w, tkRBrack, '', line);
    PyTbAdd(w, tkComma, '', line);
    PyTbAdd(w, tkBegin, '', line);
    PyTbCat(w, kws);
    PyTbAdd(w, tkEnd, '', line);
    if nm <> 'sorted' then
    begin
      PyTbAdd(w, tkComma, '', line);
      PyTbInt(w, Ord(nm = 'max'), line);
    end;
    PyTbAdd(w, tkRParen, '', line);
    RemoveTokens(i, c + 1 - i);
    PyTbInsert(i, w);
  end;
end;

{ Does the operand that ends at k look like a set: `{1, 2}`, `set(xs)`, or a
  name that is given one somewhere in the file, or has it as its annotation? }
function PySubIsSetAt(k, lo: Integer): Boolean;
var j: Integer; w: AnsiString;

  function SetAt(j: Integer): Boolean;
  var c, x: Integer;
  begin
    Result := False;
    if (PyNcIs(j, 'set') or PyNcIs(j, 'frozenset')) and (Tokens[j + 1].Kind in [tkLParen, tkLBrack, tkRParen, tkComma, tkAssign, tkNewline]) then
    begin
      Result := True;
      Exit;
    end;
    if Tokens[j].Kind <> tkBegin then Exit;
    c := PySubClose(j);
    if c < j + 2 then Exit;
    x := PySubTop(j + 1, c, tkColon, '');
    Result := x < 0;
  end;

begin
  Result := False;
  if k <= lo then Exit;
  if Tokens[k].Kind in [tkEnd, tkRParen] then
  begin
    j := PyNcOpenOf(k);
    if j < 0 then Exit;
    if (Tokens[k].Kind = tkRParen) and (j > lo) then Dec(j);
    Result := SetAt(j);
    Exit;
  end;
  if Tokens[k].Kind <> tkIdent then Exit;
  w := PyLexTokText(k);
  for j := lo to TokCount - 4 do
    if PyNcIs(j, w) and (Tokens[j + 1].Kind in [tkAssign, tkColon]) and SetAt(j + 2) then begin Result := True; Exit; end;
end;

procedure PySubStarCalls(lo: Integer);
const NL = #10;
var i, i2, c, k, d, a, kw, z, nArg, line: Integer; nm, id, t: AnsiString; star, first, meth, cls: Boolean; b, w, args: TPyTokBuf; sup: Boolean;
begin
  for i := TokCount - 5 downto lo + 1 do
  begin
    if (Tokens[i].Kind <> tkIdent) or (Tokens[i + 1].Kind <> tkLParen) then Continue;
    nm := PyLexTokText(i);
    if not ((nm = 'zip') or (nm = 'max') or (nm = 'min') or (nm = 'map') or (nm = 'range') or (PySubSetOp(nm) > 0)) then Continue;
    meth := PySubSetOp(nm) > 0;
    if meth <> (Tokens[i - 1].Kind = tkDot) then Continue;
    if (Tokens[i - 1].Kind = tkFunction) or not meth and (PySubTopDef(lo, i) >= 0) then Continue;
    c := PySubClose(i + 1);
    { `super().union(..)`: the set's own, whatever the program has }
    sup := meth and (i - 4 > lo) and (Tokens[i - 2].Kind = tkRParen) and (Tokens[i - 3].Kind = tkLParen) and
           PyNcIs(i - 4, 'super');
    { the stars, and the first keyword }
    star := False;
    first := True;
    nArg := 1;
    kw := -1;
    d := 0;
    k := i + 2;
    a := k;
    while (k < c) and (kw < 0) do
    begin
      if first and (Tokens[k].Kind = tkStar) and (Tokens[k + 1].Kind = tkStar) or
         first and (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkAssign) then
      begin
        kw := k;
        Break;
      end;
      if first and (Tokens[k].Kind = tkStar) then star := True;
      first := False;
      { the commas of a lambda's parameters }
      if PyNcIs(k, 'lambda') and (PySubTop(k + 1, c, tkColon, '') > 0) then k := PySubTop(k + 1, c, tkColon, '');
      if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
      else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
      else if (d = 0) and (Tokens[k].Kind = tkComma) then
      begin
        first := True;
        if k + 1 < c then Inc(nArg);
        if (nArg = 2) and (a = i + 2) and (nm = 'map') then a := k + 1;
      end;
      Inc(k);
    end;
    if kw >= 0 then Dec(nArg);
    cls := meth and (i - 2 >= lo) and (PyNcIs(i - 2, 'set') or PyNcIs(i - 2, 'frozenset')) and
           ((i - 3 < lo) or (Tokens[i - 3].Kind <> tkDot));
    if (nm = 'zip') and not star and (kw < 0) and (nArg = 1) then
    begin
      { `zip(a)` and `zip()`: zip(*[a]) }
      line := Tokens[i].Line;
      z := c;
      if Tokens[z - 1].Kind = tkComma then begin RemoveTokens(z - 1, 1); Dec(z); end;
      PyTbInit(b);
      PyTbAdd(b, tkRBrack, '', line);
      PyTbInsert(z, b);
      PyTbInit(b);
      PyTbAdd(b, tkStar, '', line);
      PyTbAdd(b, tkLBrack, '', line);
      PyTbInsert(i + 2, b);
      Continue;
    end;
    if not star and not (cls and (nArg > 1)) and not (meth and (nArg > 3)) then Continue;
    if meth and not sup then
    begin
      { a method of the program by that name }
      first := False;
      for k := lo to TokCount - 2 do
        if (Tokens[k].Kind = tkFunction) and (PyLexTokText(k + 1) = nm) then begin first := True; Break; end;
      { or one of a class of another module: only what this file shows to be a set }
      if (first or not cls) and not PySubIsSetAt(i - 2, lo) then Continue;
    end;
    if (nArg = 1) and ((nm = 'zip') or (nm = 'max') or (nm = 'min')) then Continue;
    if (nm = 'map') and ((nArg = 1) or (Tokens[i + 2].Kind = tkStar)) then Continue;
    if (kw >= 0) and ((nm = 'map') or (nm = 'range') or meth) then Continue;
    line := Tokens[i].Line;
    Str(i, id);
    z := c;
    if kw >= 0 then z := kw - 1;
    if Tokens[z - 1].Kind = tkComma then Dec(z);
    PyTbInit(args);
    PyTbAdd(args, tkLBrack, '', line);
    for k := a to z - 1 do PyTbTok(args, Tokens[k]);
    PyTbAdd(args, tkRBrack, '', line);
    if nm = 'zip' then t := '*0'
    else if nm = 'map' then
      t := '(_pxxsg' + id + '(*_pxxst' + id + ') for _pxxsg' + id + ' in [1] for _pxxst' + id + ' in zip(*0))'
    else if cls or (PySubSetOp(nm) = 2) then
    begin
      Str(PySubSetOp(nm), t);
      t := 'pyset_all(0, ' + t + ')';
    end
    else if meth then t := '[_pxxsy' + id + ' for _pxxsx' + id + ' in 0 for _pxxsy' + id + ' in _pxxsx' + id + ']'
    else if nm = 'range' then
      t := '(lambda _pxxr: range(*_pxxr))(0)'
    else t := '0';
    if nm = 'range' then
      t := '(lambda _pxxr: range(_pxxr[0]) if len(_pxxr) == 2 - 1 else range(_pxxr[0], _pxxr[2 - 1]) if len(_pxxr) == 2 ' +
           'else range(_pxxr[0], _pxxr[2 - 1], _pxxr[2]))(0)';
    PySubSnippet(t + NL, line, b);
    while b.T[b.N - 1].Kind in [tkNewline, tkEOF] do Dec(b.N);
    PyTbInit(w);
    d := 0;
    for k := 0 to b.N - 1 do
      if (b.T[k].Kind = tkInteger) and (b.T[k].IVal = 0) and
         ((nm <> 'range') or (k = b.N - 2)) then PyTbCat(w, args)
      else if (b.T[k].Kind = tkInteger) and (nm = 'map') then
        for d := i + 2 to a - 2 do PyTbTok(w, Tokens[d])
      else PyTbTok(w, b.T[k]);
    if cls then i2 := i - 2 else i2 := i;
    if (nm = 'map') or (nm = 'range') or cls then
    begin
      RemoveTokens(i2, c + 1 - i2);
      PyTbInsert(i2, w);
    end
    else
    begin
      RemoveTokens(i + 2, z - i - 2);
      PyTbInsert(i + 2, w);
    end;
  end;
end;

{ `chain.from_iterable(xs)` is `(y for x in xs for y in x)`: chain is a def,
  which has no attribute of the kind. }
procedure PySubChainFrom(lo: Integer);
var i, a, z, k, q, line: Integer; n: AnsiString; b, w: TPyTokBuf;
begin
  for i := TokCount - 6 downto lo + 1 do
    if PyNcIs(i, 'chain') and (Tokens[i + 1].Kind = tkDot) and PyNcIs(i + 2, 'from_iterable') and
       (Tokens[i + 3].Kind = tkLParen) then
    begin
      a := i;
      if Tokens[i - 1].Kind = tkDot then
      begin
        if Tokens[i - 2].Kind <> tkIdent then Continue;
        if not PyNcIs(i - 2, 'itertools') then
        begin
          { `import itertools as it` }
          k := lo;
          while (k < i - 3) and not (PyNcIs(k, 'itertools') and PyNcIs(k + 1, 'as') and PyNcIs(k + 2, PyLexTokText(i - 2))) do Inc(k);
          if k >= i - 3 then Continue;
        end;
        a := i - 2;
      end
      else if not PySubImports(lo, 'itertools', 'chain') then Continue;
      line := Tokens[i].Line;
      z := PySubClose(i + 3);
      Str(i, n);
      PySubSnippet('(_pxxcy' + n + ' for _pxxcx' + n + ' in (0) for _pxxcy' + n + ' in _pxxcx' + n + ')' + #10, line, b);
      while b.T[b.N - 1].Kind <> tkRParen do Dec(b.N);
      PyTbInit(w);
      for k := 0 to b.N - 1 do
        if b.T[k].Kind = tkInteger then
        begin
          for q := i + 4 to z - 1 do PyTbTok(w, Tokens[q]);
        end
        else PyTbTok(w, b.T[k]);
      RemoveTokens(a, z + 1 - a);
      PyTbInsert(a, w);
    end;
end;

{ `gettext.install("app")`, which puts _ among the builtins, is
  `_ = gettext.install("app")`: here the name is this module's. }
procedure PySubGettextInstall(lo: Integer);
var i, line: Integer; b: TPyTokBuf;
begin
  for i := TokCount - 5 downto lo do
    if PyNcIs(i, 'gettext') and (Tokens[i + 1].Kind = tkDot) and PyNcIs(i + 2, 'install') and
       (Tokens[i + 3].Kind = tkLParen) and PyNcLineStart(i, lo) then
    begin
      line := Tokens[i].Line;
      PyTbInit(b);
      PyTbAdd(b, tkIdent, '_', line);
      PyTbAdd(b, tkAssign, '', line);
      PyTbInsert(i, b);
    end;
end;

{ `@show.register` over `def _(x: int)`, show a functools.singledispatch, came
  from the lexer as `_ = show.register(__pxxdec4__)`. It becomes
  `_ = show.register(int, __pxxdec4__)`; `int | str` registers it for both. }
procedure PySubDispatch(lo: Integer);
var i, k, a, e, q, f, line: Integer; names: AnsiString; b: TPyTokBuf;
begin
  names := ':';
  for i := lo + 1 to TokCount - 5 do
    if PyNcIs(i, 'singledispatch') and (Tokens[i + 1].Kind = tkLParen) then
    begin
      k := i;
      if Tokens[i - 1].Kind = tkDot then k := i - 2;
      if (k > lo + 1) and (Tokens[k - 1].Kind = tkAssign) then names := names + PyLexTokText(k - 2) + ':';
    end;
  if names = ':' then Exit;
  for i := TokCount - 8 downto lo + 1 do
    if (Tokens[i].Kind = tkAssign) and (Tokens[i - 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkDot) and
       PyNcIs(i + 3, 'register') and (Tokens[i + 4].Kind = tkLParen) and (Tokens[i + 5].Kind = tkIdent) and
       (Tokens[i + 6].Kind = tkRParen) and (Tokens[i + 7].Kind = tkNewline) and
       (Pos(':' + PyLexTokText(i + 1) + ':', names) > 0) then
    begin
      f := i;
      while (f > lo) and not ((Tokens[f].Kind = tkFunction) and PyNcIs(f + 1, PyLexTokText(i + 5))) do Dec(f);
      if (Tokens[f].Kind <> tkFunction) or (Tokens[f + 4].Kind <> tkColon) then Continue;
      line := Tokens[i].Line;
      e := PySubExprEnd(f + 5);
      PyTbInit(b);
      a := f + 5;
      while a < e do
      begin
        q := a;
        while (q < e) and (Tokens[q].Kind <> tkPipe) do Inc(q);
        for k := i - 1 to i + 4 do PyTbTok(b, Tokens[k]);
        { a type's own parameters are no part of it }
        while (a < q) and (Tokens[a].Kind <> tkLBrack) do begin PyTbTok(b, Tokens[a]); Inc(a); end;
        PyTbAdd(b, tkComma, '', line);
        for k := i + 5 to i + 7 do PyTbTok(b, Tokens[k]);
        a := q + 1;
      end;
      RemoveTokens(i - 1, 9);
      PyTbInsert(i - 1, b);
    end;
end;

{ Is the class or tuple an `except` names at a..z-1 a value of the program: a
  parameter, a field of self, a tuple in a variable? A class known by name is
  the parser's. }
function PySubExceptValue(a, z, lo: Integer): Boolean;
var k, d, q, br: Integer; w: AnsiString;
begin
  Result := True;
  k := a;
  while k < z do
  begin
    if (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind <> tkDot) then
    begin
      w := PyLexTokText(k);
      if ((w = 'self') or (w = 'cls')) and (Tokens[k + 1].Kind = tkDot) then Exit;
      begin
        d := PySubDefAround(a, lo);
        while d >= 0 do
        begin
          br := 0;
          for q := d + 2 to PySubClose(d + 2) do
          begin
            if Tokens[q].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
            else if Tokens[q].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br);
            if (br = 1) and PyNcIs(q, w) and (Tokens[q - 1].Kind in [tkLParen, tkComma, tkStar]) then Exit;
          end;
          { `from .errors import E` in the def: perhaps from a module that is
            still being read (PyLateImports), and E a variable }
          for q := PySubClose(d + 2) to a do
            if PyNcIs(q, w) and not PyNcIs(q + 1, 'as') and PyNcIs(PyNcLineOf(q), 'from') and
               (Tokens[PyNcLineOf(q) + 1].Kind = tkDot) then Exit;
          d := PySubOuter(d, lo);
        end;
        for q := lo to TokCount - 3 do
          if PyNcIs(q, w) and (Tokens[q + 1].Kind = tkAssign) and (Tokens[q + 2].Kind = tkLParen) and
             (Tokens[k + 1].Kind <> tkDot) and PyNcLineStart(q, lo) then Exit;
        { `for c in (KeyError, ValueError):` around it, in the same def or at the top }
        for q := lo to a do
          if PySubIsFor(q) and PyNcLineStart(q, lo) then
            if (PySubDefOf(q, lo) < 0) or (PySubDefOf(q, lo) = PySubDefAround(a, lo)) then
            begin
              d := q + 1;
              while not (Tokens[d].Kind in [tkIn, tkNewline, tkEOF]) do
              begin
                if PyNcIs(d, w) then Exit;
                Inc(d);
              end;
            end;
        { `errs = Errs()` at the top, `except errs.base` }
        if Tokens[k + 1].Kind = tkDot then
          for q := lo to TokCount - 5 do
            if PyNcIs(q, w) and (Tokens[q + 1].Kind = tkAssign) and (Tokens[q + 2].Kind = tkIdent) and
               (Tokens[q + 3].Kind = tkLParen) and PyNcLineStart(q, lo) then Exit;
      end;
    end;
    Inc(k);
  end;
  Result := False;
end;

{ `except errs as e:` with the classes in a value. That handler and those behind
  it become one that asks:

    except errs as e:            except BaseException as _pxxe7:
        A                            if isinstance(_pxxe7, errs):
    except KeyError:       ->            e = _pxxe7
        B                                A
                                     elif isinstance(_pxxe7, KeyError):
                                         B
                                     else:
                                         raise }
procedure PySubExceptValues(lo: Integer);
var i, k, z, a, e, s, q, line, arm: Integer; n: AnsiString; bare, star, oneLine: Boolean; b: TPyTokBuf;
begin
  for i := TokCount - 5 downto lo + 1 do
    if (Tokens[i].Kind = tkExcept) and (Tokens[i + 1].Kind <> tkColon) then
    begin
      a := i + 1;
      z := a;
      while not (Tokens[z].Kind in [tkColon, tkNewline, tkEOF]) and not PyNcIs(z, 'as') do Inc(z);
      if not PySubExceptValue(a, z, lo) then Continue;
      line := Tokens[i].Line;
      Str(i, n);
      n := '_pxxe' + n;
      PyTbInit(b);
      PyTbAdd(b, tkExcept, 'except', line);
      PyTbAdd(b, tkIdent, 'BaseException', line);
      PyTbAdd(b, tkIdent, 'as', line);
      PyTbAdd(b, tkIdent, n, line);
      PyTbAdd(b, tkColon, '', line);
      PyTbAdd(b, tkNewline, '', line);
      PyTbAdd(b, tkIndent, '', line);
      k := i;
      arm := 0;
      bare := False;
      while (Tokens[k].Kind = tkExcept) and not bare do
      begin
        line := Tokens[k].Line;
        a := k + 1;
        z := a;
        while not (Tokens[z].Kind in [tkColon, tkNewline, tkEOF]) and not PyNcIs(z, 'as') do Inc(z);
        bare := z = a;
        s := z;
        while not (Tokens[s].Kind in [tkColon, tkNewline, tkEOF]) do Inc(s);
        oneLine := Tokens[s + 1].Kind <> tkNewline;
        if oneLine then
        begin
          e := s;
          while not (Tokens[e].Kind in [tkNewline, tkEOF]) do Inc(e);
          Inc(e);
        end
        else e := PyNcEnd(k);
        if e < 0 then begin arm := -1; Break; end;
        if bare then PyTbAdd(b, tkElse, 'else', line)
        else
        begin
          if arm = 0 then PyTbAdd(b, tkIf, 'if', line) else PyTbAdd(b, tkIdent, 'elif', line);
          PyTbAdd(b, tkIdent, 'isinstance', line);
          PyTbAdd(b, tkLParen, '', line);
          PyTbAdd(b, tkIdent, n, line);
          PyTbAdd(b, tkComma, '', line);
          star := False;
          for q := a to z - 1 do if Tokens[q].Kind = tkStar then star := True;
          if star and (Tokens[a].Kind = tkLParen) then
          begin
            { tuple([A, *more]) }
            PyTbAdd(b, tkIdent, 'tuple', line);
            PyTbAdd(b, tkLParen, '', line);
            PyTbAdd(b, tkLBrack, '', line);
            for q := a + 1 to z - 2 do PyTbTok(b, Tokens[q]);
            PyTbAdd(b, tkRBrack, '', line);
            PyTbAdd(b, tkRParen, '', line);
          end
          else
            while a < z do begin PyTbTok(b, Tokens[a]); Inc(a); end;
          PyTbAdd(b, tkRParen, '', line);
        end;
        PyTbAdd(b, tkColon, '', line);
        PyTbAdd(b, tkNewline, '', line);
        PyTbAdd(b, tkIndent, '', line);
        if PyNcIs(z, 'as') then
        begin
          PyTbTok(b, Tokens[z + 1]);
          PyTbAdd(b, tkAssign, '', line);
          PyTbAdd(b, tkIdent, n, line);
          PyTbAdd(b, tkNewline, '', line);
        end;
        if oneLine then a := s + 1 else a := s + 3;
        while a < e do begin PyTbTok(b, Tokens[a]); Inc(a); end;
        if oneLine then PyTbAdd(b, tkDedent, '', line);
        k := e;
        Inc(arm);
      end;
      if arm <= 0 then Continue;
      if not bare then
      begin
        PyTbAdd(b, tkElse, 'else', line);
        PyTbAdd(b, tkColon, '', line);
        PyTbAdd(b, tkNewline, '', line);
        PyTbAdd(b, tkIndent, '', line);
        PyTbAdd(b, tkRaise, 'raise', line);
        PyTbAdd(b, tkNewline, '', line);
        PyTbAdd(b, tkDedent, '', line);
      end;
      PyTbAdd(b, tkDedent, '', line);
      RemoveTokens(i, k - i);
      PyTbInsert(i, b);
    end;
end;

{ @functools.total_ordering: the comparisons the class leaves out, written from
  the one it has. }
procedure PySubTotalOrder(lo: Integer);
const NL = #10;
var c, d0, k, e, q, root, line: Integer; t: AnsiString; b: TPyTokBuf;
    has: array[0..3] of Boolean;

  function Name_(n: Integer): AnsiString;
  begin
    case n of
      0: Result := '__lt__';
      1: Result := '__gt__';
      2: Result := '__le__';
    else Result := '__ge__';
    end;
  end;

  { method m from r, what the root method answered }
  function From_(m: Integer): AnsiString;
  begin
    case root * 4 + m of
      1, 4: Result := 'not r and self != other';
      2, 7: Result := 'r or self == other';
      3, 6, 9, 12: Result := 'not r';
      8, 13: Result := 'r and self != other';
    else Result := 'not r or self == other';
    end;
  end;

begin
  c := lo;
  while c < TokCount - 4 do
  begin
    if (Tokens[c].Kind = tkClass) and PyNcLineStart(c, lo) and (PyNcEnd(c) >= 0) then
    begin
      d0 := PySubDecorated(c, lo);
      k := d0;
      while (k < c) and not PyNcIs(k, 'total_ordering') do Inc(k);
      if k < c then
      begin
        line := Tokens[c].Line;
        e := k;
        while Tokens[k].Kind <> tkAt do Dec(k);
        c := c - (e + 2 - k);
        RemoveTokens(k, e + 2 - k);
        root := -1;
        for q := 3 downto 0 do
        begin
          has[q] := False;
          for k := c to PyNcEnd(c) do
            if (Tokens[k].Kind = tkFunction) and PyNcIs(k + 1, Name_(q)) and PySubInClassBody(k, lo) then has[q] := True;
        end;
        { CPython takes the first of lt, le, gt, ge }
        if has[0] then root := 0 else if has[2] then root := 2 else if has[1] then root := 1
        else if has[3] then root := 3;
        t := '';
        if root >= 0 then
          for q := 0 to 3 do
            if not has[q] then
              t := t + '    def ' + Name_(q) + '(self, other):' + NL + '        r = self.' + Name_(root) + '(other)' + NL +
                   '        if r is NotImplemented: return r' + NL + '        return ' + From_(q) + NL;
        if t <> '' then
        begin
          PySubSnippet('class X:' + NL + t, line, b);
          PySubSuiteOnly(b);
          PyTbInsert(PyNcEnd(c) - 1, b);
        end;
      end;
    end;
    Inc(c);
  end;
end;

{ In a def, `h = lambda n: .. h(n - 1) ..` is `def h(n): return ..`: a lambda
  holds what the names around it had when it was made, and h had nothing. }
procedure PySubSelfLambdas(lo: Integer);
var i, k, br, colon, e, line: Integer; nm: AnsiString; b: TPyTokBuf; own: Boolean;
begin
  for i := TokCount - 6 downto lo + 1 do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkAssign) and PyNcIs(i + 2, 'lambda') and
       PyNcLineStart(i, lo) then
    begin
      nm := PyLexTokText(i);
      br := 0;
      colon := i + 3;
      own := False;
      while not ((br = 0) and (Tokens[colon].Kind = tkColon)) and not (Tokens[colon].Kind in [tkNewline, tkEOF]) do
      begin
        if Tokens[colon].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
        else if Tokens[colon].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
        else if PyNcIs(colon, nm) then own := True;
        Inc(colon);
      end;
      e := colon + 1;
      while not (Tokens[e].Kind in [tkNewline, tkSemicolon, tkEOF]) do Inc(e);
      if own or (Tokens[colon].Kind <> tkColon) or (Tokens[e].Kind <> tkNewline) or (PySubExprEnd(colon + 1) <> e) then Continue;
      own := False;
      for k := colon + 1 to e - 1 do
        if PyNcIs(k, nm) and (Tokens[k - 1].Kind <> tkDot) and (Tokens[k + 1].Kind <> tkAssign) then own := True;
      if not own or (PySubDefAround(i, lo) < 0) or PySubInClassBody(i, lo) then Continue;
      line := Tokens[i].Line;
      PyTbInit(b);
      PyTbAdd(b, tkFunction, 'def', line);
      PyTbTok(b, Tokens[i]);
      PyTbAdd(b, tkLParen, '', line);
      for k := i + 3 to colon - 1 do PyTbTok(b, Tokens[k]);
      PyTbAdd(b, tkRParen, '', line);
      PyTbAdd(b, tkColon, '', line);
      PyTbAdd(b, tkNewline, '', line);
      PyTbAdd(b, tkIndent, '', line);
      PyTbAdd(b, tkExit, 'return', line);
      for k := colon + 1 to e do PyTbTok(b, Tokens[k]);
      PyTbAdd(b, tkDedent, '', line);
      RemoveTokens(i, e + 1 - i);
      PyTbInsert(i, b);
    end;
end;

{ `self.shape = a, b` and `d[k] = a, b`: the value in brackets. }
procedure PySubBareTuples(lo: Integer);
var i, k, d, eq, lam: Integer; comma, bad: Boolean; b: TPyTokBuf;
begin
  for i := TokCount - 5 downto lo + 1 do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind in [tkDot, tkLBrack, tkAssign]) and
       (Tokens[i - 1].Kind in [tkNewline, tkSemicolon, tkIndent, tkDedent, tkColon]) then
    begin
      { a plain name only as a class attribute }
      if Tokens[i + 1].Kind = tkAssign then
      begin
        k := PySubOuter(i, lo);
        if (k < 0) or (Tokens[k].Kind <> tkClass) then Continue;
      end;
      k := i;
      d := 0;
      eq := -1;
      lam := 0;
      comma := False;
      bad := False;
      while not (Tokens[k].Kind in [tkNewline, tkEOF]) and not ((d = 0) and (Tokens[k].Kind = tkSemicolon)) do
      begin
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
        else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
        else if d = 0 then
        begin
          if PyNcIs(k, 'lambda') then Inc(lam)
          else if Tokens[k].Kind = tkColon then
          begin
            if lam > 0 then Dec(lam) else bad := True;
          end
          else if (Tokens[k].Kind = tkAssign) and (lam = 0) then
          begin
            if comma then bad := True;
            eq := k;
          end
          else if (Tokens[k].Kind = tkComma) and (lam = 0) then comma := True;
        end;
        if (d < 0) or bad then Break;
        Inc(k);
      end;
      if bad or (d <> 0) or (eq < 0) or not comma then Continue;
      PyTbInit(b);
      PyTbAdd(b, tkRParen, '', Tokens[i].Line);
      PyTbInsert(k, b);
      PyTbInit(b);
      PyTbAdd(b, tkLParen, '', Tokens[i].Line);
      PyTbInsert(eq + 1, b);
    end;
end;

{ `f()[a, b]`: the key in brackets. After a name the parser sees to it, and an
  annotation is always after a name. }
procedure PySubTupleKeys(lo: Integer);
var i, k, z, d: Integer; comma, bad: Boolean; b: TPyTokBuf;
begin
  for i := TokCount - 5 downto lo + 1 do
    if (Tokens[i].Kind = tkLBrack) and (Tokens[i - 1].Kind in [tkRParen, tkRBrack]) then
    begin
      z := PySubClose(i);
      d := 0;
      comma := False;
      bad := False;
      for k := i + 1 to z - 1 do
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
        else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
        else if d = 0 then
        begin
          if Tokens[k].Kind = tkComma then comma := True
          else if (Tokens[k].Kind = tkColon) or ((Tokens[k].Kind = tkDot) and (Tokens[k + 1].Kind = tkDot)) then bad := True;
        end;
      if bad or not comma then Continue;
      PyTbInit(b);
      PyTbAdd(b, tkRParen, '', Tokens[i].Line);
      PyTbInsert(z, b);
      PyTbInit(b);
      PyTbAdd(b, tkLParen, '', Tokens[i].Line);
      PyTbInsert(i + 1, b);
    end;
end;

{ `for h in (f, g): h(1)` and `h = f` with a `def h` further down the module:
  until that def runs the name is a variable, and its calls are no calls of the
  def. So the def gets a name of its own, bound where it stands. The same for a
  def that `if fast: f = g` or a `global f` in another def gives a new value. }
procedure PySubLateDefs(lo: Integer);
const NL = #10;
var i, j, k, d, di, e, line, br, st, ann, annEq: Integer; nm, id: AnsiString; b: TPyTokBuf; bound: Boolean;

  { the name is used between the def at i and another one of the name }
  function Between(j: Integer): Boolean;
  var a, z: Integer;
  begin
    a := i; z := j;
    if j < i then begin a := j; z := i; end;
    Result := False;
    for a := a + 2 to z - 1 do
      if PyNcIs(a, nm) and (Tokens[a - 1].Kind <> tkDot) and (Tokens[a - 1].Kind <> tkFunction) then Result := True;
  end;

begin
  for i := TokCount - 5 downto lo do
    if (Tokens[i].Kind = tkFunction) and (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkLParen) and
       PyNcLineStart(i, lo) and (PySubDecorated(i, lo) = i) then
    begin
      nm := PyLexTokText(i + 1);
      bound := False;
      ann := -1;
      annEq := -1;
      d := 0;       { suites open at j, and the first of them that is a def's or a class's }
      k := -1;
      br := 0;
      st := lo;
      di := 0;
      for j := lo to TokCount - 3 do
      begin
        if j = i then di := d;
        if j = i + 1 then Continue;
        if (Tokens[j].Kind = tkFunction) and (j <> i) and (d = 0) and (br = 0) and PyNcIs(j + 1, nm) and
           PyNcLineStart(j, lo) and Between(j) then bound := True;
        if PyNcLineStart(j, lo) and not (Tokens[j].Kind in [tkNewline, tkIndent, tkDedent]) and (br = 0) then st := j;
        case Tokens[j].Kind of
          tkIndent:
            begin
              Inc(d);
              if (k < 0) and (Tokens[st].Kind in [tkFunction, tkClass]) then k := d;
            end;
          tkDedent:
            begin
              if d = k then k := -1;
              Dec(d);
            end;
          tkLParen, tkLBrack, tkBegin: Inc(br);
          tkRParen, tkRBrack, tkEnd: Dec(br);
          tkIdent:
            if (k < 0) and (not (Tokens[st].Kind in [tkFunction, tkClass])) and PyNcIs(j, nm) then
              { `g: float = 0.5` ahead of the def }
              if (br = 0) and (d = 0) and (j < i) and PyNcLineStart(j, lo) and (Tokens[j + 1].Kind = tkColon) then
              begin
                e := PySubTop(j + 2, PySubLineEnd(j), tkAssign, '');
                if (e > j) and (e < PySubLineEnd(j)) then
                begin
                  bound := True;
                  ann := j + 1;
                  annEq := e;
                end;
              end
              else if (br = 0) and PyNcLineStart(j, lo) and (Tokens[j + 1].Kind in [tkAssign, tkComma]) then
              begin
                { ahead of the def, or in an `if` or a `try` behind it }
                if (j < i) or (d > 0) or (d = 0) and (Tokens[j + 1].Kind = tkAssign) and
                   (Copy(PyLexTokText(j + 2), 1, 12) = '__pxxdec9100') and Between(j) then bound := True;
              end
              else if PyNcIs(st, 'for') and (Tokens[j - 1].Kind <> tkDot) and
                      (PySubTop(st, TokCount - 1, tkIn, '') > j) then bound := True
              else
            else if (j > i) and not bound and (br = 0) and (Tokens[j + 1].Kind = tkAssign) and PyNcIs(j, nm) and
                    PyNcLineStart(j, lo) and (PySubDefOf(j, lo) >= 0) then
              bound := PySubSaysGlobal(PySubDefOf(j, lo), nm, lo);
        end;
      end;
      if (di <> 0) or not bound then Continue;
      line := Tokens[i].Line;
      Str(line, id);
      e := PyNcEnd(i);
      if e < 0 then
      begin
        e := i;
        while not (Tokens[e].Kind in [tkNewline, tkEOF]) do Inc(e);
        Inc(e);
      end;
      PySubSnippet(nm + ' = __pxxdec9100' + id + '_' + nm + NL, line, b);
      while b.T[b.N - 1].Kind <> tkNewline do Dec(b.N);
      PyTbInsert(e, b);
      PyNcSetName(i + 1, '__pxxdec9100' + id + '_' + nm);
      { the name holds a def as well now }
      if ann >= 0 then RemoveTokens(ann, annEq - ann);
    end;
end;

{ `isinstance(a, int) != isinstance(b, int)`: in brackets each, for a parser
  that reads the call as a whole condition. And a second argument that is
  worked out, `isinstance(v, int if c else str)`, `.., a + b)`, `.., (*a, b))`:
  as `[..][0]`, which that parser takes for a value. }
procedure PySubInstOps(lo: Integer);
var i, c, k, a: Integer; b: TPyTokBuf; sum: Boolean;
begin
  for i := TokCount - 5 downto lo + 1 do
    if PyNcIs(i, 'isinstance') and (Tokens[i + 1].Kind = tkLParen) and
       not (Tokens[i - 1].Kind in [tkDot, tkFunction]) then
    begin
      c := PySubClose(i + 1);
      if c < 0 then Continue;
      a := PySubTop(i + 2, c, tkComma, '');
      if a < 0 then Continue;
      Inc(a);
      sum := (PySubTop(a, c, tkIf, '') >= 0) or (PySubTop(a, c, tkPlus, '') >= 0);
      if Tokens[a].Kind = tkLParen then
        for k := a + 1 to c - 1 do
          if (Tokens[k].Kind = tkIf) or
             (Tokens[k].Kind = tkStar) and (Tokens[k - 1].Kind in [tkLParen, tkComma]) then sum := True;
      if not sum then Continue;
      PyTbInit(b);
      PyTbAdd(b, tkRBrack, '', Tokens[c].Line);
      PyTbAdd(b, tkLBrack, '', Tokens[c].Line);
      PyTbInt(b, 0, Tokens[c].Line);
      PyTbAdd(b, tkRBrack, '', Tokens[c].Line);
      PyTbInsert(c, b);
      PyTbInit(b);
      PyTbAdd(b, tkLBrack, '', Tokens[a].Line);
      PyTbInsert(a, b);
    end;
  for i := TokCount - 5 downto lo + 1 do
    if (PyNcIs(i, 'isinstance') or PyNcIs(i, 'issubclass')) and (Tokens[i + 1].Kind = tkLParen) and
       not (Tokens[i - 1].Kind in [tkDot, tkFunction]) then
    begin
      c := PySubClose(i + 1);
      if not (Tokens[c + 1].Kind in [tkEq, tkNeq, tkLt, tkGt, tkLe, tkGe, tkPlus, tkMinus, tkStar, tkSlash,
                                     tkIn, tkAmp, tkPipe, tkXor]) and
         not PyNcIs(c + 1, 'is') and
         not (Tokens[i - 1].Kind in [tkEq, tkNeq, tkLt, tkGt, tkLe, tkGe, tkPlus, tkMinus, tkAmp, tkPipe, tkXor]) and
         not PyNcIs(i - 1, 'is') then Continue;
      PyTbInit(b);
      PyTbAdd(b, tkRParen, '', Tokens[c].Line);
      PyTbInsert(c + 1, b);
      PyTbInit(b);
      PyTbAdd(b, tkLParen, '', Tokens[i].Line);
      PyTbInsert(i, b);
    end;
end;

{ `{a, b}` in an f-string is a tuple. The hole is an argument of pystr_of here. }
procedure PySubHoleTuples(lo: Integer);
var i, k, c, last, n: Integer; b: TPyTokBuf;
begin
  for i := TokCount - 5 downto lo do
    if (Tokens[i + 1].Kind = tkLParen) and
       (PyNcIs(i, 'pystr_of') or PyNcIs(i, 'pyrepr_of') or PyNcIs(i, 'pyformat_of')) then
    begin
      c := PySubClose(i + 1);
      n := 0;
      last := c;
      k := i + 2;
      while k < c do
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then k := PySubClose(k) + 1
        else if PyNcIs(k, 'lambda') then Break
        else
        begin
          if Tokens[k].Kind = tkComma then
          begin
            Inc(n);
            last := k;
          end;
          Inc(k);
        end;
      if PyNcIs(i, 'pyformat_of') then Dec(n)     { its spec }
      else last := c;
      if n <= 0 then Continue;
      PyTbInit(b);
      PyTbAdd(b, tkRParen, '', Tokens[i].Line);
      PyTbInsert(last, b);
      PyTbInit(b);
      PyTbAdd(b, tkLParen, '', Tokens[i].Line);
      PyTbInsert(i + 2, b);
    end;
end;

function PySubIsCollBase(const nm: AnsiString): Boolean;
{ A dict of its own kind, or a deque. }
begin
  Result := (nm = 'OrderedDict') or (nm = 'defaultdict') or (nm = 'Counter') or (nm = 'deque');
end;

{ The first module that the text of PyMvText imports at its left margin and that
  is nowhere, or ''. }
function PySubTextMisses: AnsiString;
var src, w, r: AnsiString; p, n, q, a: Integer; tq: Char;
begin
  Result := '';
  src := PyMvText;
  n := Length(src);
  p := 1;
  tq := #0;
  while p <= n do
  begin
    { at the start of a line }
    if tq = #0 then
    begin
      a := 0;
      if Copy(src, p, 7) = 'import ' then a := p + 7
      else if Copy(src, p, 5) = 'from ' then a := p + 5;
      if a > 0 then
      begin
        while (a <= n) and (src[a] = ' ') do Inc(a);
        q := a;
        while (q <= n) and (src[q] in ['a'..'z', 'A'..'Z', '0'..'9', '_', '.', #128..#255]) do Inc(q);
        w := Copy(src, a, q - a);
        if (w <> '') and (w[1] <> '.') then
        begin
          r := w;
          if Pos('.', r) > 0 then r := Copy(r, 1, Pos('.', r) - 1);
          for a := 1 to Length(w) do if w[a] = '.' then w[a] := '/';
          if not PySubModuleThere(r) and not PyNameOfALibModule(LowerCase(r)) and
             not PySubFindModule(r, 0) and not PySubFindModule(w, 0) then
          begin
            Result := r;
            Exit;
          end;
        end;
      end;
    end;
    while (p <= n) and (src[p] <> #10) do
    begin
      if (tq = #0) and (src[p] = '#') then
      begin
        while (p <= n) and (src[p] <> #10) do Inc(p);
        Break;
      end;
      if (src[p] in ['"', #39]) and (p + 2 <= n) and (src[p + 1] = src[p]) and (src[p + 2] = src[p]) and
         ((tq = #0) or (tq = src[p])) then
      begin
        if tq = #0 then tq := src[p] else tq := #0;
        p := p + 2;
      end;
      Inc(p);
    end;
    Inc(p);
  end;
end;

{ `try: from .diagram import f` with an `except ImportError`, and diagram.py
  imports a module that is not installed: the import is one of that module. }
procedure PySubDeadImports(lo: Integer);
var i, k, e, level: Integer; path, miss: AnsiString; plain: Boolean;
begin
  for i := TokCount - 6 downto lo + 4 do
    if PyNcIs(i, 'from') and (Tokens[i - 1].Kind = tkIndent) and (Tokens[i - 2].Kind = tkNewline) and
       (Tokens[i - 4].Kind = tkTry) then
    begin
      e := PyNcEnd(i - 4);
      if (e < 0) or (Tokens[e].Kind <> tkExcept) then Continue;
      if not PyExceptTakesImport(e, plain) then Continue;
      level := 0;
      k := i + 1;
      while Tokens[k].Kind = tkDot do begin Inc(level); Inc(k); end;
      path := '';
      while Tokens[k].Kind in [tkIdent, tkDot] do
      begin
        if Tokens[k].Kind = tkDot then path := path + '/' else path := path + PyLexTokText(k);
        Inc(k);
      end;
      if (path = '') or (Tokens[k].Kind <> tkUses) then Continue;
      if not PySubFindModule(path, level) or PyMvPas or not PyMvOwn then Continue;
      miss := PySubTextMisses;
      if miss = '' then Continue;
      PyNcSetName(i + 1, miss);
      Tokens[i + 1].Kind := tkIdent;
      RemoveTokens(i + 2, k - i - 2);
    end;
end;

{ `def f(x, isinstance=isinstance, len=len):` makes locals of builtins, for speed
  in CPython. Those behind the positional parameters go: the builtin is meant. }
procedure PySubBuiltinPars(lo: Integer);
const FNS = ':isinstance:issubclass:len:hasattr:getattr:setattr:repr:sorted:enumerate:zip:map:filter:iter:next:' +
            'range:sum:min:max:any:all:abs:ord:chr:id:hash:reversed:callable:print:';
var i, k, c, d, z, star: Integer; posn: Boolean;

  function IsFn(k: Integer): Boolean;
  begin
    Result := Pos(':' + PyLexTokText(k) + ':', FNS) > 0;
  end;

begin
  for i := TokCount - 6 downto lo do
    if (Tokens[i].Kind = tkFunction) and (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkLParen) then
    begin
      c := PySubClose(i + 2);
      star := c;
      d := 0;
      for k := c - 1 downto i + 3 do
        if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(d)
        else if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Dec(d)
        else if (d = 0) and (Tokens[k].Kind = tkStar) and (Tokens[k - 1].Kind in [tkComma, tkLParen]) then star := k;
      posn := False;
      z := c;                      { the end of the parameter that begins at k }
      d := 0;
      for k := c - 1 downto i + 4 do
        if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(d)
        else if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Dec(d)
        else if (d = 0) and (Tokens[k].Kind = tkComma) then
        begin
          if (z = k + 4) and (Tokens[k + 1].Kind = tkIdent) and (Tokens[k + 2].Kind = tkAssign) and
             (Tokens[k + 3].Kind = tkIdent) and PyOwnSame(k + 1, k + 3) and not (posn and (k < star)) and
             (Tokens[k - 1].Kind <> tkStar) and (IsFn(k + 3)) then
          begin
            RemoveTokens(k, 4);
            if star > k then star := star - 4;
          end
          else if (k < star) and (z > k + 1) and (Tokens[k + 1].Kind <> tkStar) then posn := True;
          z := k;
        end;
    end;
end;

{ `from typing import Iterable` and `isinstance(x, Iterable)`: typing's name is
  for annotations only here, so the line `from collections.abc import Iterable`
  goes behind it; `typing.Iterable` in the call gets such a name of its own. }
procedure PySubTypingAbc(lo: Integer);
const ABCS = ':Hashable:Iterable:Iterator:Reversible:Generator:Sized:Container:Collection:Callable:Sequence:' +
             'MutableSequence:MutableSet:Mapping:MutableMapping:Awaitable:Coroutine:AsyncIterable:AsyncIterator:' +
             'MappingView:KeysView:ItemsView:ValuesView:';
var i, k, c, at: Integer; asked, own, nm: AnsiString; b: TPyTokBuf;
begin
  asked := ':'; own := ':';
  i := lo;
  while i < TokCount - 5 do
  begin
    Inc(i);
    if not (PyNcIs(i, 'isinstance') or PyNcIs(i, 'issubclass')) or (Tokens[i + 1].Kind <> tkLParen) then Continue;
    c := PySubClose(i + 1);
    k := i + 2;
    while k < c do
    begin
      if Tokens[k].Kind = tkIdent then
      begin
        nm := PyLexTokText(k);
        if Pos(':' + nm + ':', ABCS) > 0 then
          if (Tokens[k - 1].Kind = tkDot) and PyNcIs(k - 2, 'typing') and (Tokens[k - 3].Kind <> tkDot) then
          begin
            RemoveTokens(k - 2, 2);
            k := k - 2;
            c := c - 2;
            PyNcSetName(k, '_pxxabc' + nm);
            if Pos(':' + nm + ':', own) = 0 then own := own + nm + ':';
          end
          else if (Tokens[k - 1].Kind <> tkDot) and (Pos(':' + nm + ':', asked) = 0) then asked := asked + nm + ':';
      end;
      Inc(k);
    end;
  end;
  if asked <> ':' then
    for i := TokCount - 5 downto lo do
      if PyNcIs(i, 'from') and PyNcIs(i + 1, 'typing') and (Tokens[i + 2].Kind = tkUses) and PyNcLineStart(i, lo) then
      begin
        c := PySubLineEnd(i);
        for k := i + 3 to c - 1 do
          if (Tokens[k].Kind = tkIdent) and not PyNcIs(k - 1, 'as') and not PyNcIs(k + 1, 'as') and
             (Pos(':' + PyLexTokText(k) + ':', asked) > 0) then
          begin
            PySubSnippet('from collections.abc import ' + PyLexTokText(k) + #10, Tokens[i].Line, b);
            PyTbInsert(c + 1, b);
          end;
      end;
  while own <> ':' do
  begin
    Delete(own, 1, 1);
    nm := Copy(own, 1, Pos(':', own) - 1);
    Delete(own, 1, Length(nm));
    at := PySubTopLine(lo);
    PySubSnippet('from collections.abc import ' + nm + ' as _pxxabc' + nm + #10, Tokens[at].Line, b);
    PySubInsertTop(at, lo, b);
  end;
end;

{ `isinstance(x, OrderedDict)`: a dict that knows its kind, not a class }
procedure PySubIsColl(lo: Integer);
var i, c, k: Integer; b: TPyTokBuf; nm: AnsiString;
begin
  for i := TokCount - 5 downto lo + 1 do
    if PyNcIs(i, 'isinstance') and (Tokens[i + 1].Kind = tkLParen) and (Tokens[i - 1].Kind <> tkDot) then
    begin
      c := PySubClose(i + 1);
      if (Tokens[c - 1].Kind <> tkIdent) then Continue;
      nm := PyLexTokText(c - 1);
      if not PySubIsCollBase(nm) then Continue;
      k := c - 2;
      if Tokens[k].Kind = tkDot then
      begin
        if not PyNcIs(k - 1, 'collections') then Continue;
        k := k - 2;
      end;
      if Tokens[k].Kind <> tkComma then Continue;
      PyTbInit(b);
      PyTbAdd(b, tkString, nm, Tokens[i].Line);
      RemoveTokens(k + 1, c - k - 1);
      PyTbInsert(k + 1, b);
      PyNcSetName(i, 'pyis_coll');
    end;
end;

{ A `__del__` in the file: the run time looks for one when an object goes. }
procedure PySubDels(lo: Integer);
var i, o: Integer; b: TPyTokBuf;
begin
  for i := lo + 1 to TokCount - 3 do
    if (Tokens[i].Kind = tkFunction) and PyNcIs(i + 1, '__getattribute__') then
      WarnAt(Tokens[i].Line, 'Nil Python: __getattribute__ is not asked for an attribute the object has; __getattr__ is, for one it has not');
  { a weak reference shows as well when an object goes }
  for i := lo + 1 to TokCount - 3 do
    if PyNcIs(i, 'weakref') and ((Tokens[i - 1].Kind in [tkUses, tkComma]) or PyNcIs(i - 1, 'from')) then PyHasDel := True;
  for i := lo + 1 to TokCount - 3 do
    if PyNcIs(i, '__del__') and (Tokens[i - 1].Kind = tkFunction) then
    begin
      PyHasDel := True;
      o := i - 1;
      while PySubOuter(o, lo) >= lo do o := PySubOuter(o, lo);
      o := PySubDecorated(o, lo);
      PySubSnippet('pydel_on()'#10, Tokens[o].Line, b);
      while b.T[b.N - 1].Kind <> tkNewline do Dec(b.N);
      PyTbInsert(o, b);
      Exit;
    end;
end;

var PyStarCompN: Integer;           { the names PySubStarComp made }

{ `for a, *b in xs` of a comprehension, target at j, `in` at z, is
  `for t in xs for a, b in [pyunpack_star(t, 1, 0)]`; a bracket with a star in
  the target likewise is a name that a clause of its own takes apart. }
procedure PySubStarComp(j, z: Integer);
var parts: array of TPyTokBuf; names: array of AnsiString;
    b, o, whole: TPyTokBuf; e, d, k, q, n, line, before, after: Integer; first, star, sole, one1: Boolean; nm: AnsiString;

  procedure Push(const c: TPyTokBuf);
  begin
    SetLength(parts, n + 1);
    SetLength(names, n + 1);
    parts[n] := c;
    Inc(PyStarCompN);
    names[n] := '_pxxsc_' + AIntToStr(PyStarCompN);
    Inc(n);
  end;

begin
  line := Tokens[j].Line;
  d := 0;
  e := z + 1;
  while Tokens[e].Kind <> tkEOF do
  begin
    if Tokens[e].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
    else if Tokens[e].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
    else if (d = 0) and ((Tokens[e].Kind in [tkIf, tkComma]) or PySubIsFor(e) or PyNcIs(e, 'async')) then Break;
    if d < 0 then Break;
    Inc(e);
  end;
  n := 0;
  PyTbInit(b);
  for k := j to z - 1 do PyTbTok(b, Tokens[k]);
  Push(b);
  PyTbInit(whole);
  q := 0;
  while q < n do
  begin
    b := parts[q];
    { brackets round the whole list }
    if (b.T[0].Kind = tkLParen) and (b.T[b.N - 1].Kind = tkRParen) then
    begin
      d := 0;
      k := 0;
      repeat
        if b.T[k].Kind = tkLParen then Inc(d) else if b.T[k].Kind = tkRParen then Dec(d);
        Inc(k);
      until d = 0;
      if k = b.N then
      begin
        PyTbInit(o);
        for k := 1 to b.N - 2 do PyTbTok(o, b.T[k]);
        b := o;
      end;
    end;
    PyTbInit(o);
    first := True;
    star := False;
    before := 0;
    after := 0;
    k := 0;
    while k < b.N do
    begin
      if first then
        if b.T[k].Kind = tkStar then
        begin
          star := True;
          Inc(k);
          first := False;
          Continue;
        end
        else if star then Inc(after)
        else Inc(before);
      first := False;
      if b.T[k].Kind = tkComma then first := True;
      if b.T[k].Kind = tkLParen then
      begin
        PyTbInit(whole);
        d := 0;
        repeat
          if b.T[k].Kind = tkLParen then Inc(d) else if b.T[k].Kind = tkRParen then Dec(d);
          PyTbTok(whole, b.T[k]);
          Inc(k);
        until d = 0;
        nm := '';
        for d := 1 to whole.N - 1 do
          if (whole.T[d].Kind = tkStar) or (whole.T[d].Kind = tkRParen) and (whole.T[d - 1].Kind = tkComma) then nm := 's';
        if nm <> '' then
        begin
          Push(whole);
          PyTbAdd(o, tkIdent, names[n - 1], line);
        end
        else PyTbCat(o, whole);
        Continue;
      end;
      PyTbTok(o, b.T[k]);
      Inc(k);
    end;
    if first and star then Dec(o.N);                  { `*x,` }
    one1 := first and (before = 1) and not star;      { `x,` }
    if one1 then Dec(o.N);
    if (q = 0) and not star and not one1 then
    begin
      { the clause as it stands, with names for its brackets }
      RemoveTokens(j, z - j);
      PyTbInsert(j, o);
      e := e + o.N - (z - j);
    end
    else
    begin
      if q = 0 then
      begin
        PyTbInit(b);
        PyTbAdd(b, tkIdent, names[0], line);
        RemoveTokens(j, z - j);
        PyTbInsert(j, b);
        e := e + 1 - (z - j);
      end;
      PyTbInit(b);
      PyTbAdd(b, tkIdent, 'for', line);
      PyTbCat(b, o);
      { `*w,` alone: w is the one element of what pyunpack_star gives }
      sole := one1 or star and (before + after = 0);
      PyTbAdd(b, tkIn, 'in', line);
      if not sole then PyTbAdd(b, tkLBrack, '', line);
      if star then
      begin
        PyTbAdd(b, tkIdent, 'pyunpack_star', line);
        PyTbAdd(b, tkLParen, '', line);
        PyTbAdd(b, tkIdent, names[q], line);
        PyTbAdd(b, tkComma, '', line);
        PyTbInt(b, before, line);
        PyTbAdd(b, tkComma, '', line);
        PyTbInt(b, after, line);
        PyTbAdd(b, tkRParen, '', line);
      end
      else if one1 then
      begin
        PyTbAdd(b, tkIdent, 'pyunpack_one', line);
        PyTbAdd(b, tkLParen, '', line);
        PyTbAdd(b, tkIdent, names[q], line);
        PyTbAdd(b, tkRParen, '', line);
      end
      else PyTbAdd(b, tkIdent, names[q], line);
      if not sole then PyTbAdd(b, tkRBrack, '', line);
      PyTbInsert(e, b);
      e := e + b.N;
    end;
    Inc(q);
  end;
end;

{ `[a, b] = v` and `for [a, b] in v` are `(a, b)`, and the values of
  `a, *b = 1, 2, 3` are one tuple. }
procedure PySubListTargets(lo: Integer);
var i, j, k, d, z, q, at, dd: Integer; star, comma, isFor: Boolean; b, v: TPyTokBuf; nm: AnsiString;
begin
  i := lo;
  while i < TokCount - 3 do
  begin
    isFor := PyNcIs(i, 'for') and (Tokens[i + 1].Kind in [tkLBrack, tkIdent, tkLParen, tkStar]);
    if not isFor and not ((Tokens[i].Kind in [tkIdent, tkLParen, tkLBrack, tkStar]) and PyNcLineStart(i, lo)) then
    begin
      Inc(i);
      Continue;
    end;
    j := i;
    if isFor then Inc(j);
    z := j;
    d := 0;
    star := False;
    while Tokens[z].Kind in [tkIdent, tkComma, tkDot, tkStar, tkLParen, tkRParen, tkLBrack, tkRBrack,
                             tkInteger, tkMinus, tkPlus, tkString, tkColon] do
    begin
      if Tokens[z].Kind in [tkLParen, tkLBrack] then Inc(d)
      else if Tokens[z].Kind in [tkRParen, tkRBrack] then Dec(d)
      else if (Tokens[z].Kind = tkColon) and (d = 0) then Break
      else if (Tokens[z].Kind = tkStar) and (d = 0) then
        if (z = j) or (Tokens[z - 1].Kind = tkComma) then star := True;
      if d < 0 then Break;
      Inc(z);
    end;
    if (d <> 0) or (isFor and (Tokens[z].Kind <> tkIn)) or (not isFor and (Tokens[z].Kind <> tkAssign)) then
    begin
      Inc(i);
      Continue;
    end;
    { a star in brackets round the whole list }
    if Tokens[j].Kind in [tkLParen, tkLBrack] then
      if PySubClose(j) = z - 1 then
        for k := j + 1 to z - 1 do
          if (Tokens[k].Kind = tkStar) and (Tokens[k - 1].Kind in [tkComma, tkLParen, tkLBrack]) then star := True;
    k := j;
    while k < z do
    begin
      { the subscript in `d[1, [2]] = v` is a value }
      if (Tokens[k].Kind in [tkLParen, tkLBrack]) and (k > j) and
         (Tokens[k - 1].Kind in [tkIdent, tkRParen, tkRBrack, tkString]) then
      begin
        k := PySubClose(k) + 1;
        Continue;
      end;
      if (Tokens[k].Kind = tkLBrack) and ((k = j) or (Tokens[k - 1].Kind in [tkComma, tkLParen, tkStar])) then
      begin
        d := PySubClose(k);
        Tokens[k].Kind := tkLParen;
        Tokens[d].Kind := tkRParen;
        { `[a] = v` }
        d := k + 1;
        while Tokens[d].Kind in [tkIdent, tkDot] do Inc(d);
        if Tokens[d].Kind = tkRParen then
        begin
          PyTbInit(b);
          PyTbAdd(b, tkComma, '', Tokens[d].Line);
          PyTbInsert(d, b);
          Inc(z);
        end;
      end;
      Inc(k);
    end;
    if isFor and not PyNcLineStart(i, lo) then
    begin
      for k := j to z - 1 do
        if (Tokens[k].Kind = tkStar) or (Tokens[k].Kind = tkComma) and (Tokens[k + 1].Kind in [tkRParen, tkIn]) then
        begin
          PySubStarComp(j, z);
          Break;
        end;
      i := j;
      Continue;
    end;
    if isFor and (star and (Tokens[j].Kind <> tkLParen) or star and (PySubClose(j) < z - 1) or (Tokens[z - 1].Kind = tkComma)) then
    begin
      { `for a, *b in v: f(b)` in a def: the suite becomes a block }
      at := PySubTop(z, TokCount - 1, tkColon, '');
      if (at > 0) and (Tokens[at + 1].Kind <> tkNewline) then
      begin
        q := PySubLineEnd(at);
        PyTbInit(b);
        PyTbAdd(b, tkDedent, '', Tokens[at].Line);
        PyTbInsert(q + 1, b);
        PyTbInit(b);
        PyTbAdd(b, tkNewline, '', Tokens[at].Line);
        PyTbAdd(b, tkIndent, '', Tokens[at].Line);
        PyTbInsert(at + 1, b);
      end;
      PyTbInit(b);
      PyTbAdd(b, tkRParen, '', Tokens[j].Line);
      PyTbInsert(z, b);
      PyTbInit(b);
      PyTbAdd(b, tkLParen, '', Tokens[j].Line);
      PyTbInsert(j, b);
      z := z + 2;
    end;
    { `(fn, *params), body = v`: the bracket with a star takes its value whole
      and is a statement of its own behind this one, first in a for's body }
    k := j;
    while k < z do
    begin
      if (Tokens[k].Kind = tkLParen) and ((k = j) or (Tokens[k - 1].Kind = tkComma)) and
         ((k > j) or isFor or (PySubClose(k) < z - 1)) then
      begin
        d := PySubClose(k);
        PyTbInit(b);
        for q := k + 1 to d - 1 do PyTbTok(b, Tokens[q]);
        comma := False;
        for q := k + 1 to d - 1 do
          if (Tokens[q].Kind = tkStar) and (Tokens[q - 1].Kind in [tkComma, tkLParen]) then comma := True;
        if isFor and (Tokens[d - 1].Kind = tkComma) then comma := True;
        { the end of the statement, or the start of the suite }
        at := z + 1;
        dd := 0;
        while not ((dd = 0) and ((Tokens[at].Kind in [tkNewline, tkSemicolon, tkEOF]) or (isFor and (Tokens[at].Kind = tkColon)))) do
        begin
          if Tokens[at].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(dd)
          else if Tokens[at].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(dd);
          if dd < 0 then Break;           { a comprehension's }
          Inc(at);
        end;
        if comma and (dd = 0) then
        begin
          nm := '_pxxnt_' + AIntToStr(Tokens[k].Line) + '_' + AIntToStr(k - j);
          PyTbAdd(b, tkAssign, '', Tokens[k].Line);
          PyTbAdd(b, tkIdent, nm, Tokens[k].Line);
          PyTbAdd(b, tkNewline, '', Tokens[k].Line);
          if isFor and (Tokens[at + 1].Kind = tkNewline) then at := at + 3
          else if isFor then
          begin
            Dec(b.N);
            PyTbAdd(b, tkSemicolon, '', Tokens[k].Line);
            Inc(at);
          end
          else
          begin
            { `; content = tmp` }
            Dec(b.N);
            PyTbInit(v);
            PyTbAdd(v, tkSemicolon, '', Tokens[k].Line);
            PyTbCat(v, b);
            b := v;
          end;
          PyTbInsert(at, b);
          PyTbInit(b);
          PyTbAdd(b, tkIdent, nm, Tokens[k].Line);
          RemoveTokens(k, d - k + 1);
          PyTbInsert(k, b);
          z := z - (d - k);
        end;
      end;
      Inc(k);
    end;
    if star and not isFor then
    begin
      comma := False;
      d := 0;
      k := z + 1;
      while not ((d = 0) and (Tokens[k].Kind in [tkNewline, tkSemicolon, tkEOF, tkAssign])) do
      begin
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
        else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
        else if (d = 0) and (Tokens[k].Kind = tkComma) then comma := True;
        Inc(k);
      end;
      if comma and (Tokens[k].Kind <> tkAssign) then
      begin
        PyTbInit(b);
        PyTbAdd(b, tkRParen, '', Tokens[z].Line);
        PyTbInsert(k, b);
        PyTbInit(b);
        PyTbAdd(b, tkLParen, '', Tokens[z].Line);
        PyTbInsert(z + 1, b);
      end;
    end;
    i := z;
  end;
end;

{ The docstring of the statement at i, a def or a class, or its absence: the
  token of a string or of None. }
procedure PySubDocTok(i, lo, line: Integer; var b: TPyTokBuf);
var k, d: Integer;
begin
  PyTbInit(b);
  k := i;
  d := 0;
  while (Tokens[k].Kind <> tkEOF) and not ((d = 0) and (Tokens[k].Kind = tkColon)) do
  begin
    if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
    else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d);
    Inc(k);
  end;
  Inc(k);
  while Tokens[k].Kind in [tkNewline, tkIndent] do Inc(k);
  if (Tokens[k].Kind = tkString) and (Tokens[k + 1].Kind in [tkNewline, tkSemicolon, tkDedent, tkEOF]) then
    PyTbAdd(b, tkString, PyCleanDoc(PyLexTokText(k)), line)
  else
    PyTbAdd(b, tkNil, 'None', line);
end;

{ `__doc__` of the classes of a file that reads it: an attribute of each. }
procedure PySubClassDocs(lo: Integer);
var i, k, c, line: Integer; want: Boolean; b, v: TPyTokBuf;
begin
  want := False;
  for i := lo + 1 to TokCount - 1 do
    if (Tokens[i].SLen = 7) and (((Tokens[i].Kind = tkIdent) and (Tokens[i - 1].Kind = tkDot)) or
       (Tokens[i].Kind = tkString)) then
      if PyLexTokText(i) = '__doc__' then want := True;
  for i := lo + 1 to TokCount - 1 do
    if PyNcIs(i, 'getdoc') then want := True;                 { inspect's }
  { ...or an importer that was read before it }
  if want then PyDocWanted := True;
  { ...and in a package, whose files are read in any order }
  want := PyDocWanted or ((CurUnitDir <> '') and PySourceExists(CurUnitDir + '__init__.py'));
  if not want then Exit;
  for i := TokCount - 4 downto lo do
    if (Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) and PyNcLineStart(i, lo) then
    begin
      k := PySubBody(i);
      if k < 0 then Continue;
      want := True;
      for c := i + 2 to k do
        if PyNcIs(c, 'Enum') or PyNcIs(c, 'IntEnum') or PyNcIs(c, 'Flag') or PyNcIs(c, 'IntFlag') or
           PyNcIs(c, 'StrEnum') or PyNcIs(c, 'NamedTuple') or PyNcIs(c, 'TypedDict') or PyNcIs(c, 'Protocol') or
           PyNcIs(c, '__doc__') then want := False;
      if not want then Continue;
      line := Tokens[k].Line;
      PySubDocTok(i, lo, line, v);
      PyTbInit(b);
      PyTbAdd(b, tkIdent, '__doc__', line);
      PyTbAdd(b, tkAssign, '', line);
      PyTbCat(b, v);
      PyTbAdd(b, tkNewline, '', line);
      PyTbInsert(k, b);
    end;
end;

{ `f.calls = 0` for a def f. The name of a def is its code to the parser; a def
  with attributes gets another name, and this one is a variable with it in. A
  mere `f.__doc__` is the string. }
procedure PySubFnAttrs(lo: Integer);
var i, k, o, a, z, e, line: Integer; nm, id: AnsiString; b: TPyTokBuf; own, other: Boolean;
begin
  for i := TokCount - 5 downto lo do
    if (Tokens[i].Kind = tkFunction) and (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkLParen) and
       PyNcLineStart(i, lo) and (PySubDecorated(i, lo) = i) then
    begin
      nm := PyLexTokText(i + 1);
      if Copy(nm, 1, 8) = '__pxxdec' then Continue;
      if PySubInClassBody(i, lo) then Continue;
      { where the name is this def: the file, or the def around it }
      a := lo;
      z := TokCount;
      o := PySubOuter(i, lo);
      while (o >= lo) and (Tokens[o].Kind <> tkFunction) and (Tokens[o].Kind <> tkClass) and (PySubOuter(o, lo) >= lo) and
            (PySubOuter(o, lo) < o) do o := PySubOuter(o, lo);
      if o >= lo then
        if Tokens[o].Kind = tkFunction then
        begin
          a := o;
          z := PyNcEnd(o);
          if z < 0 then Continue;
        end;
      own := False;
      for k := a + 1 to z - 3 do
        if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkDot) and (Tokens[k + 2].Kind = tkIdent) and
           (Tokens[k - 1].Kind <> tkDot) and PyNcIs(k, nm) then
        begin
          other := not (PyNcIs(k + 2, '__name__') or PyNcIs(k + 2, '__qualname__') or PyNcIs(k + 2, '__doc__'));
          if other or (Tokens[k + 3].Kind = tkAssign) then own := True;
          if other and (Tokens[k + 3].Kind = tkAssign) then
          begin
            if PyFnAttrNames = '' then PyFnAttrNames := ':';
            PyFnAttrNames := PyFnAttrNames + PyLexTokText(k + 2) + ':';
          end;
        end;
      if not own then
      begin
        if z = TokCount then
          for k := z - 3 downto a + 1 do
            if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkDot) and PyNcIs(k + 2, '__doc__') and
               (Tokens[k - 1].Kind <> tkDot) and PyNcIs(k, nm) then
            begin
              PySubDocTok(i, lo, Tokens[k].Line, b);
              RemoveTokens(k, 3);
              PyTbInsert(k, b);
            end;
        Continue;
      end;
      line := Tokens[i].Line;
      Str(line, id);
      e := PyNcEnd(i);
      if e < 0 then
      begin
        e := i;
        while not (Tokens[e].Kind in [tkNewline, tkEOF]) do Inc(e);
        Inc(e);
      end;
      PySubSnippet(nm + ' = __pxxdec9200' + id + '_' + nm + #10, line, b);
      while b.T[b.N - 1].Kind <> tkNewline do Dec(b.N);
      PyTbInsert(e, b);
      PyNcSetName(i + 1, '__pxxdec9200' + id + '_' + nm);
    end;
end;

{ `wraps(f)(w)`, which is what `@wraps(f)` over a def became, is `pyfn_wraps(w, f)`. }
procedure PySubWraps(lo: Integer);
var i, p, c, c2, k, s: Integer; b: TPyTokBuf;
begin
  for i := TokCount - 5 downto lo + 1 do
    if PyNcIs(i, 'wraps') and (Tokens[i + 1].Kind = tkLParen) then
    begin
      c := PySubClose(i + 1);
      if Tokens[c + 1].Kind <> tkLParen then Continue;
      s := i;
      if Tokens[i - 1].Kind = tkDot then
        if (Tokens[i - 2].Kind = tkIdent) and (Tokens[i - 3].Kind <> tkDot) then s := i - 2 else Continue;
      { one argument: `assigned=` goes to functools' own }
      p := 0;
      k := i + 2;
      while k < c do
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then k := PySubClose(k) + 1
        else
        begin
          if Tokens[k].Kind in [tkComma, tkAssign] then Inc(p);
          Inc(k);
        end;
      if (p > 0) or (c = i + 2) then Continue;
      c2 := PySubClose(c + 1);
      PyTbInit(b);
      PyTbAdd(b, tkIdent, 'pyfn_wraps', Tokens[i].Line);
      for k := c + 1 to c2 - 1 do PyTbTok(b, Tokens[k]);
      PyTbAdd(b, tkComma, '', Tokens[i].Line);
      for k := i + 2 to c do PyTbTok(b, Tokens[k]);
      RemoveTokens(s, c2 - s + 1);
      PyTbInsert(s, b);
    end;
end;

{ The dataclass fields the parser does not take. `x: T = field(..)` becomes what
  it does take: a plain default, a factory, or no default. repr=False,
  compare=False and init=False change what the methods show, so a class with one
  of them (or a base that has) gets its __repr__, __eq__, __hash__ and order
  written out. An init=False field moves behind the others, with a default.
  A keyword-only field is noted in PyDcKwOnly: the constructor has it last. }
{ Do the tokens [k, e), in the class at c, name a variable of a def around it? }
function PySubReadsDef(k, e, c, lo: Integer): Boolean;
var d: Integer;
begin
  Result := True;
  while k < e do
  begin
    if (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind <> tkDot) then
    begin
      d := PySubDefAround(c, lo);
      while d >= 0 do
      begin
        if PyNcEnd(d) < 0 then Exit;
        if PySubDefOwn(d, PyNcEnd(d), PyLexTokText(k)) then Exit;
        d := PySubDefAround(d, lo);
      end;
    end;
    Inc(k);
  end;
  Result := False;
end;

{ Are the tokens [k, e) a literal, or a tuple of some? }
function PySubPlainValue(k, e: Integer): Boolean;
begin
  if (Tokens[k].Kind = tkMinus) and (k < e - 1) then Inc(k);
  Result := (k = e - 1) and (Tokens[k].Kind in [tkInteger, tkFloat, tkString, tkTrue, tkFalse, tkNil]);
  if Result or (Tokens[k].Kind <> tkLParen) then Exit;
  Inc(k);
  while (k < e - 1) and (Tokens[k].Kind in [tkComma, tkString, tkInteger]) do Inc(k);
  Result := (k = e - 1) and (Tokens[k].Kind = tkRParen);
end;

procedure PySubDataFields(lo: Integer);
const NL = #10; MAXC = 400;
var mark, c, d0, i, k, z, e, a, line, nc, q, j, last, anE: Integer;
    cls: array[0..MAXC-1] of AnsiString;      { a class, its shown, compared and stored fields }
    reprs, cmps, lists: array[0..MAXC-1] of AnsiString;
    marks: array[0..MAXC-1] of Boolean;
    rs, cs, nm, w, t, tup, un, alls: AnsiString;
    marked, call, order, frozen, eq, rep, noInit, noRepr, noCmp, hasField, seenOther, isIv, kwAll, kwOnly, kwSeen: Boolean;
    b, moved, dv, pre, top: TPyTokBuf;

  { the names of `:a:b:` as `self.a, self.b, ` }
  function Members(const l, obj: AnsiString; shown: Boolean): AnsiString;
  var p, s: Integer; n: AnsiString; first: Boolean;
  begin
    Result := '';
    first := True;
    s := 2;
    for p := 2 to Length(l) do
      if l[p] = ':' then
      begin
        n := Copy(l, s, p - s);
        s := p + 1;
        if shown then
        begin
          if first then Result := Result + ' + "' + n + '="' else Result := Result + ' + ", ' + n + '="';
          Result := Result + ' + repr(' + obj + n + ')';
        end
        else Result := Result + obj + n + ', ';
        first := False;
      end;
  end;

  { does the class body define nm? }
  function Defines(const n: AnsiString): Boolean;
  var p: Integer;
  begin
    Result := True;
    for p := PySubBody(c) to PyNcEnd(c) do
      if (Tokens[p].Kind = tkFunction) and PyNcIs(p + 1, n) and PySubInClassBody(p, lo) then Exit;
    Result := False;
  end;

  { take `name=..` out of the decorator's list; True when it was given as yes }
  function Option(const n: AnsiString; dflt, drop: Boolean): Boolean;
  var p, x: Integer;
  begin
    Result := dflt;
    p := d0;
    while p < c - 2 do
    begin
      if PyNcIs(p, n) and (Tokens[p + 1].Kind = tkAssign) then
      begin
        Result := (Tokens[p + 2].Kind = tkTrue) or PyNcIs(p + 2, 'True');
        if drop then
        begin
          x := p + 3;
          if Tokens[x].Kind = tkComma then Inc(x)
          else if Tokens[p - 1].Kind = tkComma then Dec(p);
          c := c - (x - p);
          RemoveTokens(p, x - p);
        end;
        Exit;
      end;
      Inc(p);
    end;
  end;

begin
  if not PySubImports(lo, 'dataclasses', 'dataclass') then
  begin
    k := lo;
    while (k < TokCount) and not PyNcIs(k, 'dataclasses') do Inc(k);
    if k >= TokCount then Exit;
  end;
  nc := 0;
  c := lo;
  while c < TokCount - 4 do
  begin
    if (Tokens[c].Kind <> tkClass) or not PyNcLineStart(c, lo) or (PyNcEnd(c) < 0) or (nc >= MAXC) then
    begin Inc(c); Continue; end;
    d0 := PySubDecorated(c, lo);
    k := d0;
    while (k < c) and not PyNcIs(k, 'dataclass') do Inc(k);
    if k >= c then begin Inc(c); Continue; end;
    line := Tokens[c].Line;
    kwAll := Option('kw_only', False, True);
    marked := False;
    kwSeen := False;
    alls := '';
    rs := ':';
    cs := ':';
    { a base in this file gives its fields first }
    if Tokens[c + 2].Kind = tkLParen then
      for k := c + 3 to PySubClose(c + 2) do
        if Tokens[k].Kind = tkIdent then
          for q := nc - 1 downto 0 do
            if cls[q] = PyLexTokText(k) then
            begin
              rs := reprs[q];
              cs := cmps[q];
              alls := lists[q];
              marked := marks[q];
              kwSeen := Pos(':' + cls[q] + '.', PyDcKwOnly) > 0;
              Break;
            end;
    PyTbInit(moved);
    PyTbInit(pre);
    PyTbInit(top);
    i := PySubBody(c);
    while i < PyNcEnd(c) - 1 do
    begin
      if (Tokens[i].Kind = tkIndent) then
      begin
        { a method's body }
        j := 0;
        repeat
          if Tokens[i].Kind = tkIndent then Inc(j) else if Tokens[i].Kind = tkDedent then Dec(j);
          Inc(i);
        until (j = 0) or (i >= TokCount);
        Continue;
      end;
      if not ((Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkColon) and
              (Tokens[i - 1].Kind in [tkNewline, tkIndent, tkDedent])) then
      begin Inc(i); Continue; end;
      anE := PySubExprEnd(i + 2);
      nm := PyLexTokText(i);
      last := anE;
      while not (Tokens[last].Kind in [tkNewline, tkEOF]) do Inc(last);
      seenOther := False;
      isIv := False;
      { `unit: InitVar[str] = "cm"`: a parameter __post_init__ is given, kept in
        a field nobody sees }
      k := i + 2;
      if PyNcIs(k, 'dataclasses') and (Tokens[k + 1].Kind = tkDot) and PyNcIs(k + 2, 'InitVar') then
      begin
        RemoveTokens(k, 2);
        anE := anE - 2;
        last := last - 2;
      end;
      if PyNcIs(k, 'InitVar') then
      begin
        isIv := True;
        if Tokens[k + 1].Kind = tkLBrack then
        begin
          RemoveTokens(PySubClose(k + 1), 1);
          RemoveTokens(k, 2);
          anE := anE - 3;
          last := last - 3;
        end
        else PyNcSetName(k, 'object');
        nm := PY_IV_PRE + nm;
        PyNcSetName(i, nm);
      end;
      for k := i + 2 to anE - 1 do
      begin
        if PyNcIs(k, 'ClassVar') then seenOther := True;
        if PyNcIs(k, 'KW_ONLY') then
        begin
          kwAll := True;
          RemoveTokens(i, last + 1 - i);
          seenOther := True;
          last := i - 1;
          Break;
        end;
      end;
      if seenOther then begin i := last + 1; Continue; end;
      noRepr := isIv;
      noCmp := isIv;
      noInit := False;
      kwOnly := kwAll;
      if (Tokens[anE].Kind = tkAssign) and PyNcIs(anE + 1, 'lambda') then
      begin
        { a function as the default: made once, ahead of the class }
        w := '_pxxdf_' + AIntToStr(line) + '_' + nm;
        PyTbAdd(pre, tkIdent, w, line);
        PyTbAdd(pre, tkAssign, '', line);
        for q := anE + 1 to last - 1 do PyTbTok(pre, Tokens[q]);
        PyTbAdd(pre, tkNewline, '', line);
        RemoveTokens(anE + 1, last - anE - 1);
        PyTbInit(dv);
        PyTbAdd(dv, tkIdent, w, line);
        PyTbInsert(anE + 1, dv);
        last := anE + 2;
      end;
      if Tokens[anE].Kind = tkAssign then
      begin
        a := anE + 1;
        z := a;
        if PyNcIs(z, 'dataclasses') and (Tokens[z + 1].Kind = tkDot) then z := z + 2;
        if PyNcIs(z, 'field') and (Tokens[z + 1].Kind = tkLParen) then
        begin
          PyTbInit(dv);
          k := z + 2;
          z := PySubClose(z + 1);
          hasField := False;
          while k < z do
          begin
            w := PyLexTokText(k);
            e := PySubExprEnd(k + 2);
            if PyNcIs(k + 2, 'lambda') then
            begin
              e := k + 2;
              while Tokens[e].Kind <> tkColon do Inc(e);
              e := PySubExprEnd(e + 1);
            end;
            if w = 'default' then
            begin
              hasField := True;
              if PyNcIs(k + 2, 'lambda') then
              begin
                w := '_pxxdf_' + AIntToStr(line) + '_' + nm;
                PyTbAdd(pre, tkIdent, w, line);
                PyTbAdd(pre, tkAssign, '', line);
                for q := k + 2 to e - 1 do PyTbTok(pre, Tokens[q]);
                PyTbAdd(pre, tkNewline, '', line);
                PyTbAdd(dv, tkIdent, w, line);
                w := '';
              end
              else for q := k + 2 to e - 1 do PyTbTok(dv, Tokens[q]);
            end
            else if w = 'default_factory' then
            begin
              hasField := True;
              PyTbAdd(dv, tkIdent, 'field', line);
              PyTbAdd(dv, tkLParen, '', line);
              PyTbAdd(dv, tkIdent, 'default_factory', line);
              PyTbAdd(dv, tkAssign, '', line);
              call := False;
              for q := k + 2 to e - 1 do if Tokens[q].Kind = tkLParen then call := True;
              if (PyNcIs(k + 2, 'lambda') and (Tokens[k + 3].Kind = tkColon) or
                  (e = k + 3) and not PyNcIs(k + 2, 'list') and not PyNcIs(k + 2, 'dict')) and
                 not PySubReadsDef(k + 2, e, c, lo) then
              begin
                mark := pre.N;
                { a def of its own ahead of the class: the parser takes a lambda's
                  text over to every call of the class, where `ids` may be a local
                  variable, and what it does ahead of the call was done by the module }
                w := '_pxxdf_' + PyLexTokText(c + 1) + '_' + AIntToStr(line) + '_' + nm;
                PySubSnippet('def ' + w + '():' + NL + '    return 1' + NL, line, b);
                for q := 0 to b.N - 1 do
                  if b.T[q].Kind = tkInteger then
                  begin
                    if PyNcIs(k + 2, 'lambda') then
                      for j := k + 4 to e - 1 do PyTbTok(pre, Tokens[j])
                    else
                    begin
                      PyTbTok(pre, Tokens[k + 2]);
                      PyTbAdd(pre, tkLParen, '', line);
                      PyTbAdd(pre, tkRParen, '', line);
                    end;
                  end
                  else if b.T[q].Kind <> tkEOF then PyTbTok(pre, b.T[q]);
                { of a class in a def: ahead of that }
                if PySubDefAround(c, lo) >= 0 then
                begin
                  for q := mark to pre.N - 1 do PyTbTok(top, pre.T[q]);
                  pre.N := mark;
                end;
                PySubSnippet('lambda: ' + w + '()' + NL, line, b);
                PyTbCat(dv, b);
                while dv.T[dv.N - 1].Kind <> tkRParen do Dec(dv.N);
              end
              else if (PySubDefAround(c, lo) >= 0) and PySubReadsDef(k + 2, e, c, lo) then
              begin
                { a factory that reads the def around the class: kept in a
                  variable of the module by the class statement }
                Inc(PyDecSeq);
                t := PyIntLiteralText(PyDecSeq) + '_' + nm;
                PySubSnippet('_pxxdv_' + t + ' = None' + NL + 'def _pxxdf_' + t + '():' + NL + '    return _pxxdv_' + t + '()' + NL, line, b);
                while b.T[b.N - 1].Kind = tkEOF do Dec(b.N);
                PyTbCat(top, b);
                PySubSnippet('global _pxxdv_' + t + NL + '_pxxdv_' + t + ' = 1' + NL, line, b);
                for q := 0 to b.N - 1 do
                  if b.T[q].Kind = tkInteger then
                    for j := k + 2 to e - 1 do PyTbTok(pre, Tokens[j])
                  else if b.T[q].Kind <> tkEOF then PyTbTok(pre, b.T[q]);
                PySubSnippet('lambda: _pxxdf_' + t + '()' + NL, line, b);
                PyTbCat(dv, b);
                while dv.T[dv.N - 1].Kind <> tkRParen do Dec(dv.N);
              end
              else if call and not PyNcIs(k + 2, 'lambda') then
              begin
                { `count().__next__`: worked out once, ahead of the class }
                w := '_pxxdf_' + AIntToStr(line) + '_' + nm;
                PyTbAdd(pre, tkIdent, w, line);
                PyTbAdd(pre, tkAssign, '', line);
                for q := k + 2 to e - 1 do PyTbTok(pre, Tokens[q]);
                PyTbAdd(pre, tkNewline, '', line);
                PySubSnippet('lambda: ' + w + '()' + NL, line, b);
                PyTbCat(dv, b);
                while dv.T[dv.N - 1].Kind <> tkRParen do Dec(dv.N);
              end
              else if not (PyNcIs(k + 2, 'lambda') or ((e = k + 3) and (PyNcIs(k + 2, 'list') or PyNcIs(k + 2, 'dict')))) then
              begin
                PyTbAdd(dv, tkIdent, 'lambda', line);
                PyTbAdd(dv, tkColon, '', line);
                for q := k + 2 to e - 1 do PyTbTok(dv, Tokens[q]);
                PyTbAdd(dv, tkLParen, '', line);
                PyTbAdd(dv, tkRParen, '', line);
              end
              else
                for q := k + 2 to e - 1 do PyTbTok(dv, Tokens[q]);
              PyTbAdd(dv, tkRParen, '', line);
            end
            else if (Tokens[k + 2].Kind = tkFalse) or PyNcIs(k + 2, 'False') then
            begin
              if w = 'repr' then noRepr := True
              else if w = 'compare' then noCmp := True
              else if w = 'init' then noInit := True
              else if w = 'kw_only' then kwOnly := False;
            end
            else if w = 'kw_only' then kwOnly := True;
            k := e + 1;
          end;
          if noInit and not hasField then
          begin
            w := PyLexTokText(i + 2);
            if w = 'int' then t := '0'
            else if w = 'float' then t := '0.0'
            else if w = 'str' then t := '""'
            else if w = 'bool' then t := 'False'
            else if (w = 'list') or (w = 'List') then t := 'field(default_factory=list)'
            else if (w = 'dict') or (w = 'Dict') then t := 'field(default_factory=dict)'
            else t := 'None';
            for k := i + 2 to anE - 1 do
              if PyNcIs(k, 'None') or (Tokens[k].Kind = tkNil) then t := 'None';
            PySubSnippet(t + NL, line, dv);
            while (dv.N > 0) and (dv.T[dv.N - 1].Kind in [tkNewline, tkEOF, tkDedent]) do Dec(dv.N);
          end;
          RemoveTokens(a, z + 1 - a);
          if dv.N = 0 then RemoveTokens(anE, 1) else PyTbInsert(a, dv);
          last := i;
          while not (Tokens[last].Kind in [tkNewline, tkEOF]) do Inc(last);
          if noInit then
          begin
            for k := i to last do PyTbTok(moved, Tokens[k]);
            RemoveTokens(i, last + 1 - i);
            last := i - 1;
          end;
        end;
      end;
      if (last > anE) and (Tokens[anE].Kind = tkAssign) and (PySubDefAround(c, lo) >= 0) and
         not PySubPlainValue(anE + 1, last) and not (Tokens[anE + 1].Kind in [tkLBrack, tkBegin]) and
         not (PyNcIs(anE + 1, 'field') and (Tokens[anE + 2].Kind = tkLParen)) then
      begin
        { `x: int = LIMIT + 1` of a class in a def: worked out where the class
          statement stands, into a variable of the module, which every
          construction reads }
        Inc(PyDecSeq);
        t := PyIntLiteralText(PyDecSeq) + '_' + nm;
        PySubSnippet('_pxxdv_' + t + ' = None' + NL + 'def _pxxdf_' + t + '():' + NL + '    return _pxxdv_' + t + NL, line, b);
        while b.T[b.N - 1].Kind = tkEOF do Dec(b.N);
        PyTbCat(top, b);
        PySubSnippet('global _pxxdv_' + t + NL + '_pxxdv_' + t + ' = 1' + NL, line, b);
        for q := 0 to b.N - 1 do
          if b.T[q].Kind = tkInteger then
            for k := anE + 1 to last - 1 do PyTbTok(pre, Tokens[k])
          else if b.T[q].Kind <> tkEOF then PyTbTok(pre, b.T[q]);
        RemoveTokens(anE + 1, last - anE - 1);
        PySubSnippet('field(default_factory=lambda: _pxxdf_' + t + '())' + NL, line, b);
        while b.T[b.N - 1].Kind <> tkRParen do Dec(b.N);
        PyTbInsert(anE + 1, b);
        last := anE + 1 + b.N;
      end;
      if kwOnly then
      begin
        if PyDcKwOnly = '' then PyDcKwOnly := ':';
        PyDcKwOnly := PyDcKwOnly + PyLexTokText(c + 1) + '.' + nm + ':';
        kwSeen := True;
      end;
      if noRepr or noCmp or noInit or kwOnly then marked := True;
      if not isIv and (Pos(',' + nm + ',', ',' + alls) <= 0) then alls := alls + nm + ',';
      if not noRepr and (Pos(':' + nm + ':', rs) <= 0) then rs := rs + nm + ':';
      if not noCmp and (Pos(':' + nm + ':', cs) <= 0) then cs := cs + nm + ':';
      i := last + 1;
    end;
    { a field below a method: up to the others }
    j := 1;
    q := -1;
    k := PySubBody(c);
    while k < PyNcEnd(c) - 1 do
    begin
      if Tokens[k].Kind = tkIndent then Inc(j)
      else if Tokens[k].Kind = tkDedent then Dec(j)
      else if (j = 1) and (Tokens[k - 1].Kind in [tkNewline, tkIndent, tkDedent]) then
        if (q < 0) and (Tokens[k].Kind in [tkFunction, tkAt, tkClass]) then q := k
        else if (q >= 0) and (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkColon) then
        begin
          PyTbInit(b);
          e := k;
          while Tokens[e].Kind <> tkNewline do begin PyTbTok(b, Tokens[e]); Inc(e); end;
          PyTbTok(b, Tokens[e]);
          RemoveTokens(k, e + 1 - k);
          PyTbInsert(q, b);
          q := q + b.N;
          k := e;
        end;
      Inc(k);
    end;
    if moved.N > 0 then
    begin
      { behind the last field, ahead of the first method }
      i := PySubBody(c);
      j := 1;
      for k := i to PyNcEnd(c) - 2 do
        if Tokens[k].Kind = tkIndent then Inc(j)
        else if Tokens[k].Kind = tkDedent then Dec(j)
        else if (j = 1) and (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkColon) and
                (Tokens[k - 1].Kind in [tkNewline, tkIndent, tkDedent]) then
        begin
          i := k;
          while Tokens[i].Kind <> tkNewline do Inc(i);
          Inc(i);
        end;
      PyTbInsert(i, moved);
    end;
    if (moved.N > 0) or kwSeen then
    begin
      { fields() has the order of the text }
      PyDcTextOrder := PyDcTextOrder + ':' + PyLexTokText(c + 1) + '=' + alls;
    end;
    lists[nc] := alls;
    cls[nc] := PyLexTokText(c + 1);
    reprs[nc] := rs;
    cmps[nc] := cs;
    marks[nc] := marked;
    Inc(nc);
    if marked then
    begin
      order := Option('order', False, True);
      frozen := Option('frozen', False, False);
      eq := Option('eq', True, False);
      rep := Option('repr', True, False);
      t := '';
      if rep and not Defines('__repr__') then
        t := t + '    def __repr__(self):' + NL + '        return type(self).__qualname__ + "("' + Members(rs, 'self.', True) + ' + ")"' + NL;
      tup := '(' + Members(cs, 'self.', False) + ')';
      un := '(' + Members(cs, '_pxxo.', False) + ')';
      if eq and not Defines('__eq__') then
        t := t + '    def __eq__(self, _pxxo):' + NL + '        if type(self) is not type(_pxxo): return NotImplemented' + NL +
             '        return ' + tup + ' == ' + un + NL;
      if eq and frozen and not Defines('__hash__') then
        t := t + '    def __hash__(self):' + NL + '        return hash(' + tup + ')' + NL;
      if order then
        for q := 0 to 3 do
        begin
          case q of
            0: begin nm := '__lt__'; w := '<'; end;
            1: begin nm := '__le__'; w := '<='; end;
            2: begin nm := '__gt__'; w := '>'; end;
          else begin nm := '__ge__'; w := '>='; end;
          end;
          t := t + '    def ' + nm + '(self, _pxxo):' + NL + '        if type(self) is not type(_pxxo): return NotImplemented' + NL +
               '        return ' + tup + ' ' + w + ' ' + un + NL;
        end;
      if t <> '' then
      begin
        PySubSnippet('class X:' + NL + t, line, b);
        PySubSuiteOnly(b);
        PyTbInsert(PyNcEnd(c) - 1, b);
      end;
    end;
    if pre.N > 0 then
    begin
      PyTbInsert(PySubDecorated(c, lo), pre);
      c := c + pre.N;
    end;
    if top.N > 0 then
    begin
      j := c;
      while PySubOuter(j, lo) >= 0 do j := PySubOuter(j, lo);
      PyTbInsert(PySubDecorated(j, lo), top);
      c := c + top.N;
    end;
    Inc(c);
  end;
end;

{ The class statement of this file that defines nm (the last), -1. }
function PySubClassAt(const nm: AnsiString; lo: Integer): Integer;
var c: Integer;
begin
  Result := -1;
  for c := TokCount - 3 downto lo do
    if (Tokens[c].Kind = tkClass) and PyNcIs(c + 1, nm) and PyNcLineStart(c, lo) and (PySubBody(c) >= 0) then
    begin Result := c; Exit; end;
end;

{ The plain, undecorated `def nm` in the body of the class at c, -1. }
function PySubOwnDef(c: Integer; const nm: AnsiString; lo: Integer): Integer;
var k, d: Integer;
begin
  Result := -1;
  d := 1;
  for k := PySubBody(c) to PyNcEnd(c) - 2 do
    if Tokens[k].Kind = tkIndent then Inc(d)
    else if Tokens[k].Kind = tkDedent then Dec(d)
    else if (d = 1) and (Tokens[k].Kind = tkFunction) and PyNcIs(k + 1, nm) and PyNcLineStart(k, lo) and
            (PySubDecorated(k, lo) = k) then Result := k;
end;

{ Does the class at c or one of its bases define nm? `foreign`: a base this
  file does not have. }
function PySubChainDef(c: Integer; const nm: AnsiString; lo, depth: Integer; var foreign: Boolean): Boolean;
var k, z, b: Integer;
begin
  Result := PySubOwnDef(c, nm, lo) >= 0;
  if (Tokens[c + 2].Kind <> tkLParen) or (depth > 20) then Exit;
  z := PySubClose(c + 2);
  k := c + 3;
  while k < z do
  begin
    if Tokens[k].Kind = tkIdent then
    begin
      b := -1;
      if (Tokens[k + 1].Kind in [tkComma, tkRParen]) and (Tokens[k - 1].Kind <> tkDot) then
      begin
        b := PySubClassAt(PyLexTokText(k), lo);
        if (b < 0) and not PyNcIs(k, 'object') and not PyNcIs(k, 'ABC') then foreign := True;
      end
      else foreign := True;
      if (b >= 0) and (b <> c) and PySubChainDef(b, nm, lo, depth + 1, foreign) then Result := True;
    end;
    Inc(k);
  end;
end;

{ The name of the class nearest above the one at c that defines nm, ''. }
function PySubChainOwner(c: Integer; const nm: AnsiString; lo, depth: Integer): AnsiString;
var k, z, b: Integer;
begin
  Result := '';
  if (Tokens[c + 2].Kind <> tkLParen) or (depth > 20) then Exit;
  z := PySubClose(c + 2);
  for k := c + 3 to z - 1 do
    if (Tokens[k].Kind = tkIdent) and (Result = '') then
    begin
      b := PySubClassAt(PyLexTokText(k), lo);
      if (b < 0) or (b = c) then Continue;
      if PySubOwnDef(b, nm, lo) >= 0 then Result := PyLexTokText(b + 1)
      else Result := PySubChainOwner(b, nm, lo, depth + 1);
    end;
end;

var PySubExcN: Integer = 0;   { defaults held in PySubLo/PySubHi }

{ CPython's exceptions take their arguments twice: BaseException.__new__ keeps
  what the construction was given as `args`, and a base __init__ the class calls
  replaces them.
      Exception.__init__(self, a, b)     pyexc_init(self, (a, b,))
      super().__init__()                 pyexc_init(self, ())
  and an __init__ that calls neither starts with
      pyexc_newargs(self, (a, *pyexc_given([b, 3]), *rest))
  whose optional parameters count when they are not at their default. }
{ PY_EXC_BASES is above PySubPlainInit }

function PySubIsExc(c, lo, depth: Integer): Boolean;
var b: Integer; nm: AnsiString;
begin
  Result := False;
  if (Tokens[c + 2].Kind <> tkLParen) or (Tokens[c + 3].Kind <> tkIdent) or
     not (Tokens[c + 4].Kind in [tkComma, tkRParen]) or (depth > 20) then Exit;
  nm := PyLexTokText(c + 3);
  b := PySubClassAt(nm, lo);
  if b < 0 then Result := Pos(':' + nm + ':', PY_EXC_BASES) > 0
  else if b <> c then Result := PySubIsExc(b, lo, depth + 1);
end;

procedure PySubExcInit(lo: Integer);
var c, k, e, p, first, z, j, line, init: Integer; b: TPyTokBuf; base, me, req, opt, rest, nm: AnsiString;
    direct, calls, plain: Boolean;
begin
  for c := TokCount - 6 downto lo do
  begin
    if (Tokens[c].Kind <> tkClass) or not PyNcLineStart(c, lo) or (PySubBody(c) < 0) then Continue;
    if not PySubIsExc(c, lo, 0) then Continue;
    base := PyLexTokText(c + 3);
    direct := (PySubClassAt(base, lo) < 0) and (Tokens[c + 4].Kind = tkRParen);
    init := PySubOwnDef(c, '__init__', lo);
    if init < 0 then Continue;
    if (Tokens[init + 2].Kind <> tkLParen) or (Tokens[init + 3].Kind <> tkIdent) then Continue;
    me := PyLexTokText(init + 3);
    calls := False;
    for k := PyNcEnd(init) - 6 downto PySubBody(init) do
    begin
      if Tokens[k].Kind <> tkIdent then Continue;
      if PyNcIs(k, 'super') then
      begin
        if not PySubIsInit(k, 'super', '__init__', p, first) then Continue;
        if not direct then Continue;
        calls := True;
      end
      else
      begin
        nm := PyLexTokText(k);
        if (Pos(':' + nm + ':', PY_EXC_BASES) = 0) or (PySubClassAt(nm, lo) >= 0) or
           not PySubIsInit(k, nm, '__init__', p, first) or not PyNcIs(p + 1, me) then Continue;
        calls := True;
      end;
      z := PySubClose(p);
      { keywords are the parser's to refuse }
      plain := True;
      j := first;
      while j < z do
      begin
        if (Tokens[j].Kind = tkStar) and (Tokens[j + 1].Kind = tkStar) then plain := False;
        e := PySubExprEnd(j);
        if Tokens[e].Kind = tkAssign then plain := False;
        if e = j then j := j + 1 else j := e + Ord(Tokens[e].Kind = tkComma);
        if Tokens[e].Kind = tkAssign then j := z;
      end;
      if not plain then Continue;
      line := Tokens[k].Line;
      PyTbInit(b);
      PyTbAdd(b, tkIdent, 'pyexc_init', line);
      PyTbAdd(b, tkLParen, '', line);
      PyTbAdd(b, tkIdent, me, line);
      PyTbAdd(b, tkComma, '', line);
      PyTbAdd(b, tkLParen, '', line);
      for j := first to z - 1 do PyTbTok(b, Tokens[j]);
      if (z > first) and (Tokens[z - 1].Kind <> tkComma) then PyTbAdd(b, tkComma, '', line);
      PyTbAdd(b, tkRParen, '', line);
      PyTbAdd(b, tkRParen, '', line);
      RemoveTokens(k, z + 1 - k);
      PyTbInsert(k, b);
    end;
    if calls then Continue;
    { the parameters }
    req := ''; opt := ''; rest := '';
    z := PySubClose(init + 2);
    k := init + 4;
    plain := True;
    while (k < z) and plain do
    begin
      if Tokens[k].Kind = tkComma then begin Inc(k); Continue; end;
      if Tokens[k].Kind = tkStar then
      begin
        if Tokens[k + 1].Kind = tkIdent then rest := '*' + PyLexTokText(k + 1) + ',';
        Break;                             { keywords only, from here on }
      end;
      if Tokens[k].Kind <> tkIdent then begin plain := Tokens[k].Kind = tkSlash; Inc(k); Continue; end;
      nm := PyLexTokText(k);
      Inc(k);
      { past an annotation }
      while (k < z) and not (Tokens[k].Kind in [tkComma, tkAssign]) do
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then k := PySubClose(k) + 1 else Inc(k);
      if Tokens[k].Kind = tkAssign then
      begin
        e := PySubExprEnd(k + 1);
        { a default that is one token can be compared with; past another kind
          nothing is known }
        if (e <> k + 2) or not (Tokens[k + 1].Kind in [tkInteger, tkString, tkNil, tkTrue, tkFalse]) then Break;
        PySubLo[2 * PySubExcN] := k + 1;
        PySubHi[2 * PySubExcN] := e;
        opt := opt + nm + ', __a' + AIntToStr(PySubExcN) + '__, ';
        Inc(PySubExcN);
        k := e;
      end
      else if opt = '' then req := req + nm + ', ';
    end;
    if not plain then begin PySubExcN := 0; Continue; end;
    if opt <> '' then opt := '*pyexc_given([' + opt + ']), ';
    PySubSnippet('pyexc_newargs(' + me + ', (' + req + opt + rest + '))' + #10, Tokens[init].Line, b);
    PySubExcN := 0;
    PyTbInsert(PySubBody(init), b);
  end;
end;

{ In a module with a `def __delattr__`: `object.__delattr__(o, n)` and
  `super().__delattr__(n)` are the plain delete, and every `del a.b.n` asks at run
  time, where the class's own one is found. }
procedure PySubDelHook(lo: Integer);
var i, k, z, c: Integer; b: TPyTokBuf; own: Boolean; nm: AnsiString;
begin
  own := False;
  for i := lo + 1 to TokCount - 3 do
    if PyNcIs(i, '__delattr__') and (Tokens[i - 1].Kind = tkFunction) then own := True;
  if not own then Exit;
  for i := TokCount - 5 downto lo + 1 do
    if PyNcIs(i, '__delattr__') and (Tokens[i - 1].Kind = tkDot) and (Tokens[i + 1].Kind = tkLParen) then
    begin
      if PyNcIs(i - 2, 'object') then
      begin
        PyNcSetName(i, 'pydynattr_del_raw');
        RemoveTokens(i - 2, 2);
      end
      else if (Tokens[i - 2].Kind = tkRParen) and (Tokens[i - 3].Kind = tkLParen) and PyNcIs(i - 4, 'super') then
      begin
        { a base of the module with one of its own keeps the call }
        c := i;
        while (c > lo) and not ((Tokens[c].Kind = tkClass) and PyNcLineStart(c, lo) and (PyNcEnd(c) > i)) do Dec(c);
        if (c <= lo) and (Tokens[c].Kind <> tkClass) then Continue;
        if PySubChainOwner(c, '__delattr__', lo, 0) <> '' then Continue;
        z := i;
        while (z > c) and not ((Tokens[z].Kind = tkFunction) and PyNcIs(z + 1, '__delattr__')) do Dec(z);
        if z = c then Continue;
        nm := PyLexTokText(z + 3);
        PyTbInit(b);
        PyTbAdd(b, tkIdent, nm, Tokens[i].Line);
        PyTbAdd(b, tkComma, '', Tokens[i].Line);
        PyTbInsert(i + 2, b);
        PyNcSetName(i, 'pydynattr_del_raw');
        RemoveTokens(i - 4, 4);
      end;
    end
    else if PyNcIs(i, 'del') and (PyNcLineStart(i, lo) or (Tokens[i - 1].Kind in [tkSemicolon, tkColon])) and
            (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkDot) then
    begin
      k := i + 1;
      while (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkDot) do k := k + 2;
      if (Tokens[k].Kind <> tkIdent) or not (Tokens[k + 1].Kind in [tkNewline, tkSemicolon]) then Continue;
      nm := PyLexTokText(k);
      PyTbInit(b);
      PyTbAdd(b, tkComma, '', Tokens[i].Line);
      PyTbAdd(b, tkString, nm, Tokens[i].Line);
      PyTbAdd(b, tkRParen, '', Tokens[i].Line);
      RemoveTokens(k - 1, 2);
      PyTbInsert(k - 1, b);
      PyNcSetName(i, 'pydynattr_del_v');
      PyTbInit(b);
      PyTbAdd(b, tkLParen, '', Tokens[i].Line);
      PyTbInsert(i + 1, b);
    end;
end;

var PySubSignals: Boolean = False;

{ In a program that imports `signal`, or has an `except KeyboardInterrupt` (which
  then gets mimic__pxxsig alone), every turn of a loop starts with `pysig_poll()`: where
  the handlers of arrived signals run (mimic__pxxsig). }
procedure PySubPolls(lo: Integer);
var i, k, br: Integer; b: TPyTokBuf; has, wants, line: Boolean;
begin
  if NoSignals or not TargetHasSignalRuntime then Exit;
  has := False;
  wants := False;
  for i := lo to TokCount - 3 do
    if PyNcIs(i, 'signal') then
    begin
      k := i;
      while (k > lo) and not PyNcLineStart(k, lo) and (Tokens[k].Kind <> tkSemicolon) do Dec(k);
      if (Tokens[k].Kind = tkUses) or (PyNcIs(k, 'from') and (k = i - 1)) then has := True;
    end
    else if PyNcIs(i, 'KeyboardInterrupt') then
    begin
      k := i;
      while (k > lo) and not PyNcLineStart(k, lo) do Dec(k);
      if Tokens[k].Kind = tkExcept then wants := True;
    end;
  if wants and not has then
  begin
    { behind the docstring and `from __future__` }
    i := lo;
    while Tokens[i].Kind = tkNewline do Inc(i);
    while (Tokens[i].Kind = tkString) or PyNcIs(i, 'from') and PyNcIs(i + 1, '__future__') do
    begin
      while not (Tokens[i].Kind in [tkNewline, tkEOF]) do Inc(i);
      while Tokens[i].Kind = tkNewline do Inc(i);
    end;
    PySubSnippet('import _pxxsig as __pxx_signal' + #10 + '__pxx_signal.sg_ctrl_c()' + #10, Tokens[i].Line, b);
    PySubInsertTop(i, lo, b);
  end;
  if has or wants then PySubSignals := True;
  if not PySubSignals then Exit;
  for i := TokCount - 2 downto lo do
  begin
    if not (Tokens[i].Kind in [tkFor, tkWhile]) then Continue;
    line := PyNcLineStart(i, lo);
    if not line then Continue;
    k := i;
    br := 0;
    while (Tokens[k].Kind <> tkEOF) and not ((br = 0) and (Tokens[k].Kind = tkColon)) do
    begin
      if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
      else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br);
      Inc(k);
    end;
    if Tokens[k].Kind = tkEOF then Continue;
    PyTbInit(b);
    PyTbAdd(b, tkIdent, 'pysig_poll', Tokens[k].Line);
    PyTbAdd(b, tkLParen, '', Tokens[k].Line);
    PyTbAdd(b, tkRParen, '', Tokens[k].Line);
    if Tokens[k + 1].Kind = tkNewline then
    begin
      while Tokens[k + 1].Kind in [tkNewline, tkIndent] do
      begin
        Inc(k);
        if Tokens[k].Kind = tkIndent then Break;
      end;
      PyTbAdd(b, tkNewline, '', Tokens[k].Line);
    end
    else PyTbAdd(b, tkSemicolon, '', Tokens[k].Line);
    PyTbInsert(k + 1, b);
  end;
end;

{ `self.on = cb`, `c.m = f`, `C.m = f` for a method the class defines: calls of
  it are resolved when compiling, so the store changed nothing. The method
  becomes a function in a class attribute, where the store finds it:
      class C:                  class C:
          def m(self): ..           m = None
                                    def _pxxm_C_m(self): ..
                                C.m = lambda self, *a, **k: self._pxxm_C_m(*a, **k) }
procedure PySubReassigned(lo: Integer);
var i, j, c, d, k, z, line: Integer; nm, r, names, cn: AnsiString; ok, foreign, any: Boolean; b: TPyTokBuf;

  { the class whose body k stands in, or -1 }
  function Around(k: Integer): Integer;
  begin
    Result := k;
    while (Result > lo) and not ((Tokens[Result].Kind = tkClass) and PyNcLineStart(Result, lo) and (PyNcEnd(Result) > k)) do
      Dec(Result);
    if Tokens[Result].Kind <> tkClass then Result := -1;
  end;

  { `nm = ..` in a class body: a store over the def of a base }
  function OverBase(k: Integer): Boolean;
  var c: Integer; f: Boolean;
  begin
    Result := False;
    if not ((Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkAssign) and
            (Tokens[k - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon]) and PySubInClassBody(k, lo)) then Exit;
    c := Around(k);
    if c < 0 then Exit;
    f := False;
    Result := (PySubOwnDef(c, PyLexTokText(k), lo) < 0) and PySubChainDef(c, PyLexTokText(k), lo, 0, f) and not f;
  end;

  { what is stored at k is one to call }
  function Callable_(k: Integer): Boolean;
  var t: AnsiString; q: Integer;
  begin
    t := PyLexTokText(k);
    Result := (Tokens[k].Kind = tkIdent) and
      ((t = 'str') or (t = 'lambda') or (t = 'int') or (t = 'float') or (t = 'repr') or (t = 'staticmethod') or (t = '_pxxfn'));
    if not Result and (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind in [tkNewline, tkSemicolon]) then
      for q := lo to TokCount - 3 do
        if (Tokens[q].Kind = tkFunction) and PyNcIs(q + 1, t) and not PySubInClassBody(q, lo) then Result := True;
  end;

begin
  names := ':';
  { stores over a method that a module read later may define }
  for i := lo + 1 to TokCount - 3 do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkAssign) and Callable_(i + 2) and
       ((Tokens[i - 1].Kind = tkDot) or
        (Tokens[i - 1].Kind in [tkNewline, tkIndent, tkDedent]) and PySubInClassBody(i, lo)) then
    begin
      nm := PyLexTokText(i);
      any := Copy(nm, 1, 2) = '__';
      { ...or that a class of this file has over an imported base's }
      for k := lo to TokCount - 3 do
        if not any and (Tokens[k].Kind = tkFunction) and PyNcIs(k + 1, nm) and PySubInClassBody(k, lo) then
        begin
          c := Around(k);
          foreign := False;
          if c >= 0 then PySubChainDef(c, nm, lo, 0, foreign);
          any := not foreign;
        end;
      if any then Continue;
      if PyStoredNames = '' then PyStoredNames := ':';
      if Pos(':' + nm + ':', PyStoredNames) = 0 then PyStoredNames := PyStoredNames + nm + ':';
    end;
  if PyStoredNames <> '' then
    for k := lo to TokCount - 3 do
      if (Tokens[k].Kind = tkFunction) and (Tokens[k + 1].Kind = tkIdent) and
         (Pos(':' + PyLexTokText(k + 1) + ':', PyStoredNames) > 0) and (Pos(':' + PyLexTokText(k + 1) + ':', names) = 0) and
         PySubInClassBody(k, lo) and (PySubDecorated(k, lo) = k) then
        names := names + PyLexTokText(k + 1) + ':';
  for i := lo + 1 to TokCount - 3 do
  begin
    j := -1;
    if (Tokens[i].Kind = tkDot) and (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkAssign) and
       (Tokens[i - 1].Kind = tkIdent) then j := i + 1
    else if OverBase(i) then
    begin
      nm := PyLexTokText(i);
      if Pos(':' + nm + ':', names) = 0 then names := names + nm + ':';
      Continue;
    end
    else if PyNcIs(i, 'setattr') and (Tokens[i + 1].Kind = tkLParen) and (Tokens[i + 2].Kind = tkIdent) and
            (Tokens[i + 3].Kind = tkComma) and (Tokens[i + 4].Kind = tkString) and
            (Tokens[i + 5].Kind = tkComma) then j := i + 4;   { not `"get" + name` }
    if j < 0 then Continue;
    nm := PyLexTokText(j);
    if (nm = '') or (Copy(nm, 1, 2) = '__') or (Pos(':' + nm + ':', names) > 0) then Continue;
    any := False;
    for k := lo to TokCount - 3 do
      if (Tokens[k].Kind = tkFunction) and PyNcIs(k + 1, nm) and PySubInClassBody(k, lo) and
         (PySubDecorated(k, lo) = k) then
      begin any := True; Break; end;
    if not any then Continue;
    k := i - 1;
    if Tokens[i].Kind <> tkDot then k := i + 2;
    r := PyLexTokText(k);
    ok := False;
    foreign := False;
    if (k > lo) and (Tokens[k - 1].Kind = tkDot) then c := -1
    else if r = 'self' then
    begin
      { the class around it }
      c := k;
      while (c > lo) and not ((Tokens[c].Kind = tkClass) and PyNcLineStart(c, lo) and (PyNcEnd(c) > k)) do Dec(c);
      if Tokens[c].Kind <> tkClass then Continue;
      ok := PySubChainDef(c, nm, lo, 0, foreign);
      if not ok then Continue;
    end
    else c := PySubClassAt(r, lo);
    if (c >= 0) and not ok then ok := PySubChainDef(c, nm, lo, 0, foreign)
    else if c < 0 then
    begin
      { any object: unless another class has a plain attribute of the name }
      ok := True;
      for d := lo + 2 to TokCount - 3 do
        if (Tokens[d].Kind = tkIdent) and (Tokens[d + 1].Kind in [tkAssign, tkColon]) and PyNcIs(d, nm) and
           ((Tokens[d - 1].Kind = tkDot) and PyNcIs(d - 2, 'self') or
            (Tokens[d - 1].Kind in [tkNewline, tkIndent, tkDedent]) and PySubInClassBody(d, lo) and not OverBase(d)) then
        begin ok := False; Break; end;
      { or a property }
      for d := lo to TokCount - 3 do
        if ok and (Tokens[d].Kind = tkFunction) and PyNcIs(d + 1, nm) and PySubInClassBody(d, lo) and
           (PySubDecorated(d, lo) <> d) then ok := False;
    end;
    if not ok or foreign then Continue;
    { every class that defines it has to be one whose bases are known }
    for c := lo to TokCount - 3 do
      if (Tokens[c].Kind = tkClass) and PyNcLineStart(c, lo) and (PySubBody(c) >= 0) and
         (PySubOwnDef(c, nm, lo) >= 0) and
         (PySubChainDef(c, nm, lo, 0, foreign) and foreign or PySubInClassBody(c, lo)) then
      begin ok := False; Break; end;
    if ok then names := names + nm + ':';
  end;
  while names <> ':' do
  begin
    names := Copy(names, 2, Length(names) - 1);
    nm := Copy(names, 1, Pos(':', names) - 1);
    names := Copy(names, Pos(':', names), Length(names));
    if PyReNames = '' then PyReNames := ':';
    PyReNames := PyReNames + nm + ':';
    for i := TokCount - 5 downto lo do
      if PyNcIs(i, 'del') and (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkDot) and
         PyNcIs(i + 3, nm) and (Tokens[i + 4].Kind in [tkNewline, tkSemicolon]) and PyNcLineStart(i, lo) then
      begin
        PySubSnippet('pydynattr_del_v(' + PyLexTokText(i + 1) + ', "' + nm + '")' + #10, Tokens[i].Line, b);
        b.N := 6;
        RemoveTokens(i, 4);
        PyTbInsert(i, b);
      end;
    i := TokCount - 3;
    while i >= lo do
    begin
      if (Tokens[i].Kind = tkClass) and PyNcLineStart(i, lo) and (PySubBody(i) >= 0) then
      begin
        for k := i to PyNcEnd(i) - 5 do
          if PyNcIs(k, 'super') and (Tokens[k + 1].Kind = tkLParen) then
          begin
            z := PySubClose(k + 1);
            if (Tokens[z + 1].Kind = tkDot) and PyNcIs(z + 2, nm) then
            begin
              cn := PySubChainOwner(i, nm, lo, 0);
              if cn <> '' then PyNcSetName(z + 2, '_pxxm_' + cn + '_' + nm);
            end;
          end;
        d := PySubOwnDef(i, nm, lo);
        if d >= 0 then
        begin
          cn := PyLexTokText(i + 1);
          line := Tokens[d].Line;
          PyNcSetName(d + 1, '_pxxm_' + cn + '_' + nm);
          PySubSnippet(cn + '.' + nm + ' = lambda self, *a, **k: self._pxxm_' + cn + '_' + nm + '(*a, **k)' + #10, line, b);
          PyTbInsert(PyNcEnd(i), b);
          PySubSnippet(nm + ' = None' + #10, line, b);
          PyTbInsert(PySubBody(i), b);
        end;
      end;
      Dec(i);
    end;
  end;
end;

{ `f = lambda q: [q]; g()`: a new line behind a lambda, whose body has no end
  at a `;` for the passes that read it. }
procedure PySubLambdaSemis(lo: Integer);
var i, k, d: Integer; lam, simple: Boolean;
begin
  d := 0;
  lam := False;
  simple := False;
  for i := lo to TokCount - 2 do
  begin
    if PyNcLineStart(i, lo) then
    begin
      lam := False;
      { no suite may be on the line: `if c: f = lambda: 1; g()` }
      simple := True;
      k := i;
      while simple and (k < TokCount) and not (Tokens[k].Kind in [tkNewline, tkEOF]) do
      begin
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
        else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
        else if PyNcIs(k, 'lambda') then lam := True
        else if (Tokens[k].Kind = tkColon) and (d = 0) then
        begin
          if lam then lam := False else simple := False;
        end;
        Inc(k);
      end;
      d := 0;
      lam := False;
    end;
    if PyNcIs(i, 'lambda') then lam := True
    else if (Tokens[i].Kind = tkSemicolon) and simple and lam and (Tokens[i + 1].Kind <> tkNewline) then
      Tokens[i].Kind := tkNewline;
  end;
end;

function PySubBareIn(const nm: AnsiString; d, lo: Integer): Boolean;
{ Does def d (-1: the module's own level), or a def around it, mention nm other
  than as `nm.x`, an attribute, a keyword argument's name or an import's? }
var k: Integer;
begin
  Result := True;
  for k := lo + 1 to TokCount - 2 do
    if PyNcIs(k, nm) and (Tokens[k + 1].Kind <> tkDot) and (Tokens[k - 1].Kind <> tkDot) and
       not PyNcIs(k - 1, 'as') and
       not (PyNcLineStart(k, lo) and PySubInClassBody(k, lo)) and   { a class's own name }
       not ((Tokens[k + 1].Kind = tkAssign) and (Tokens[k - 1].Kind in [tkLParen, tkComma]) and
            (PySubDefOf(k, lo) <> d)) then
    begin
      if PySubDefOf(k, lo) = d then Exit;
      if (d >= 0) and (PySubDefOf(k, lo) >= 0) and (PySubDefOf(k, lo) < d) and
         (PyNcEnd(PySubDefOf(k, lo)) > d) then Exit;
    end;
  Result := False;
end;

{ In a subclass `@Base.area.getter` over `def area` is `@property`, and
  `@Base.area.setter` is `@area.setter`: the other half is inherited. }
procedure PySubBaseAccessors(lo: Integer);
var i: Integer;
begin
  for i := TokCount - 9 downto lo do
    if (Tokens[i].Kind = tkAt) and (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkDot) and
       (Tokens[i + 3].Kind = tkIdent) and (Tokens[i + 4].Kind = tkDot) and (Tokens[i + 6].Kind = tkNewline) and
       (Tokens[i + 7].Kind = tkFunction) then
      if PyOwnSame(i + 3, i + 8) then
        if PyNcIs(i + 5, 'setter') then RemoveTokens(i + 1, 2)
        else if PyNcIs(i + 5, 'getter') then
        begin
          RemoveTokens(i + 2, 4);
          PyNcSetName(i + 1, 'property');
          if PySubOuter(i, lo) >= 0 then
            PyInhProps := PyInhProps + ':' + PyLexTokText(PySubOuter(i, lo) + 1) + '.' + PyLexTokText(i + 4) + ':';
        end;
end;

{ `@overload` defs are for the type checker: the def of the same name behind them
  is the one that counts, and the defaults (`first: bool = ...`) are its own. }
procedure PySubOverloads(lo: Integer);
var i, k, e, d: Integer; nm: AnsiString;
begin
  i := lo;
  while i < TokCount - 6 do
  begin
    d := 0;
    if (Tokens[i].Kind = tkAt) and ((i = lo) or (Tokens[i - 1].Kind in [tkNewline, tkIndent, tkDedent])) then
      if PyNcIs(i + 1, 'overload') and (Tokens[i + 2].Kind = tkNewline) then d := i + 3
      else if (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkDot) and PyNcIs(i + 3, 'overload') and
              (Tokens[i + 4].Kind = tkNewline) then d := i + 5;
    if d = 0 then begin Inc(i); Continue; end;
    { other decorators: @staticmethod, @classmethod }
    while Tokens[d].Kind = tkAt do
    begin
      while not (Tokens[d].Kind in [tkNewline, tkEOF]) do Inc(d);
      Inc(d);
    end;
    if Tokens[d].Kind <> tkFunction then begin Inc(i); Continue; end;
    nm := PyLexTokText(d + 1);
    e := PyNcEnd(d);
    if e < 0 then
    begin
      e := d;
      while not (Tokens[e].Kind in [tkNewline, tkEOF]) do Inc(e);
      Inc(e);
    end;
    { is it defined again behind this, in the same block }
    k := e;
    while Tokens[k].Kind = tkNewline do Inc(k);
    while Tokens[k].Kind = tkAt do
    begin
      while not (Tokens[k].Kind in [tkNewline, tkEOF]) do Inc(k);
      Inc(k);
    end;
    if (Tokens[k].Kind = tkFunction) and PyNcIs(k + 1, nm) then RemoveTokens(i, e - i)
    else Inc(i);
  end;
end;

{ The field of a dataclass said again in a subclass, with another default:
      @dataclass                    @dataclass
      class B:                      class Q(B):
          x: int = 1                    z: int = 3
          t: str = "t"                  def __init__(self, x: int = 9, t: str = "t", z: int = 3):
      @dataclass                            self.x = x; self.t = t; self.z = z
      class Q(B):
          x: int = 9
          z: int = 3
  The field keeps its place. A class over such a one gets its __init__ as well.
  What this does not take (another type, InitVar, frozen, a base of another file)
  stays refused. }
procedure PySubDcAgain(lo: Integer);
const MAXF = 64;
var c, i, k, e, n, depth: Integer; b: TPyTokBuf; again, ok, post: Boolean; nm: AnsiString;
    fNm: array[0..MAXF - 1] of AnsiString;
    fTy, fTyE, fDf, fDfE: array[0..MAXF - 1] of Integer;       { annotation and default, -1 none }
    fFac: array[0..MAXF - 1] of Boolean;

  { `@dataclass` or `@dataclass()` right above the class at c }
  function IsDc(c: Integer): Boolean;
  var d: Integer;
  begin
    Result := False;
    d := PySubDecorated(c, lo);
    if (d = c) or (Tokens[d].Kind <> tkAt) then Exit;
    if PyNcIs(d + 1, 'dataclasses') and (Tokens[d + 2].Kind = tkDot) then d := d + 2;
    if not PyNcIs(d + 1, 'dataclass') then Exit;
    d := d + 2;
    if (Tokens[d].Kind = tkLParen) and (Tokens[d + 1].Kind = tkRParen) then d := d + 2;
    Result := (Tokens[d].Kind = tkNewline) and (d + 1 = c);
  end;

  function Same(a, ae, b, be: Integer): Boolean;
  begin
    Result := ae - a = be - b;
    while Result and (a < ae) do
    begin
      Result := (Tokens[a].Kind = Tokens[b].Kind) and (PyLexTokText(a) = PyLexTokText(b));
      Inc(a); Inc(b);
    end;
  end;

  { the fields of the class at c behind those of its bases }
  procedure Collect(c: Integer);
  var i, k, d, q, z, a: Integer; w: AnsiString;
  begin
    Inc(depth);
    if depth > 20 then ok := False;
    if ok and (Tokens[c + 2].Kind = tkLParen) then
    begin
      z := PySubClose(c + 2);
      for k := c + 3 to z - 1 do
        if Tokens[k].Kind = tkIdent then
        begin
          a := PySubClassAt(PyLexTokText(k), lo);
          if (a < 0) or (a >= c) then ok := False else Collect(a);
        end
        else ok := False;                                { one base }
    end;
    if PySubBody(c) < 0 then ok := False;
    if not ok then Exit;
    if PySubOwnDef(c, '__post_init__', lo) >= 0 then post := True;
    if not IsDc(c) then
    begin
      if PySubDecorated(c, lo) <> c then ok := False;
      Exit;
    end;
    d := 1;
    i := PySubBody(c);
    while ok and (i < PyNcEnd(c) - 1) do
    begin
      if Tokens[i].Kind = tkIndent then Inc(d)
      else if Tokens[i].Kind = tkDedent then Dec(d)
      else if (d = 1) and (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkColon) and PyNcLineStart(i, lo) then
      begin
        k := PySubExprEnd(i + 2);
        for q := i + 2 to k - 1 do
          if PyNcIs(q, 'InitVar') or PyNcIs(q, 'KW_ONLY') then ok := False;
        if PyNcIs(i + 2, 'ClassVar') or PyNcIs(i + 4, 'ClassVar') and (Tokens[i + 3].Kind = tkDot) then
        begin
          i := k;
          Continue;
        end;
        w := PyLexTokText(i);
        q := 0;
        while (q < n) and (fNm[q] <> w) do Inc(q);
        if q < n then
        begin
          again := True;
          if not Same(fTy[q], fTyE[q], i + 2, k) then ok := False;
        end
        else
        begin
          if n >= MAXF then begin ok := False; Exit; end;
          Inc(n);
          fNm[q] := w;
          fTy[q] := i + 2; fTyE[q] := k;
          fDf[q] := -1; fFac[q] := False;
        end;
        if Tokens[k].Kind = tkAssign then
        begin
          fFac[q] := False;
          fDf[q] := k + 1;
          fDfE[q] := PySubExprEnd(k + 1);
          if PyNcIs(k + 1, 'field') and (Tokens[k + 2].Kind = tkLParen) then
          begin
            z := PySubClose(k + 2);
            fFac[q] := PyNcIs(k + 3, 'default_factory');
            if not fFac[q] and not PyNcIs(k + 3, 'default') or (Tokens[k + 4].Kind <> tkAssign) or
               (PySubTop(k + 5, z, tkComma, '') >= 0) then ok := False;
            fDf[q] := k + 5;
            fDfE[q] := z;
          end;
          i := PySubExprEnd(k + 1) - 1;
        end;
      end;
      Inc(i);
    end;
  end;

begin
  if not PySubImports(lo, 'dataclasses', 'dataclass') then Exit;
  c := TokCount - 5;
  while c > lo + 1 do
  begin
    Dec(c);
    if (Tokens[c].Kind <> tkClass) or (Tokens[c + 2].Kind <> tkLParen) then Continue;
    if not IsDc(c) then Continue;
    n := 0; depth := 0; again := False; ok := True; post := False;
    Collect(c);
    if not again or not ok then Continue;
    for k := 0 to n - 1 do
      for i := lo + 1 to TokCount - 3 do
        if PyNcIs(i, PyLexTokText(c + 1)) and (Tokens[i + 1].Kind = tkDot) and PyNcIs(i + 2, fNm[k]) then ok := False;
    if not ok then Continue;
    PyTbInit(b);
    if (PySubOwnDef(c, '__init__', lo) < 0) then
    begin
      PySubSnippet('class X:' + #10 + '    def __init__(self, x):' + #10 + '        pass' + #10, Tokens[c].Line, b);
      PySubSuiteOnly(b);
      { def __init__ ( self , x ) : NEWLINE INDENT pass NEWLINE DEDENT }
      b.N := 4;
      for k := 0 to n - 1 do
      begin
        PyTbAdd(b, tkComma, '', Tokens[c].Line);
        PyTbAdd(b, tkIdent, fNm[k], Tokens[c].Line);
        if not fFac[k] then
        begin
          PyTbAdd(b, tkColon, '', Tokens[c].Line);
          for i := fTy[k] to fTyE[k] - 1 do PyTbTok(b, Tokens[i]);
        end;
        if fDf[k] >= 0 then
        begin
          PyTbAdd(b, tkAssign, '', Tokens[c].Line);
          if fFac[k] then
            for i := 1 to 3 do PyTbAdd(b, tkDot, '', Tokens[c].Line)
          else
            for i := fDf[k] to fDfE[k] - 1 do PyTbTok(b, Tokens[i]);
        end;
      end;
      PyTbAdd(b, tkRParen, '', Tokens[c].Line);
      PyTbAdd(b, tkColon, '', Tokens[c].Line);
      PyTbAdd(b, tkNewline, '', Tokens[c].Line);
      PyTbAdd(b, tkIndent, '', Tokens[c].Line);
      for k := 0 to n - 1 do
      begin
        PyTbAdd(b, tkIdent, 'self', Tokens[c].Line);
        PyTbAdd(b, tkDot, '', Tokens[c].Line);
        PyTbAdd(b, tkIdent, fNm[k], Tokens[c].Line);
        PyTbAdd(b, tkAssign, '', Tokens[c].Line);
        if fFac[k] then
        begin
          { `F() if x is ... else x` }
          { `(list)` would be the type as a value }
          if (Tokens[fDf[k]].Kind <> tkIdent) or PyNcIs(fDf[k], 'lambda') then PyTbAdd(b, tkLParen, '', Tokens[c].Line);
          for i := fDf[k] to fDfE[k] - 1 do PyTbTok(b, Tokens[i]);
          if (Tokens[fDf[k]].Kind <> tkIdent) or PyNcIs(fDf[k], 'lambda') then PyTbAdd(b, tkRParen, '', Tokens[c].Line);
          PyTbAdd(b, tkLParen, '', Tokens[c].Line);
          PyTbAdd(b, tkRParen, '', Tokens[c].Line);
          PyTbAdd(b, tkIf, '', Tokens[c].Line);
          PyTbAdd(b, tkIdent, fNm[k], Tokens[c].Line);
          PyTbAdd(b, tkIdent, 'is', Tokens[c].Line);
          for i := 1 to 3 do PyTbAdd(b, tkDot, '', Tokens[c].Line);
          PyTbAdd(b, tkElse, '', Tokens[c].Line);
        end;
        PyTbAdd(b, tkIdent, fNm[k], Tokens[c].Line);
        PyTbAdd(b, tkNewline, '', Tokens[c].Line);
      end;
      if post then
      begin
        PyTbAdd(b, tkIdent, 'self', Tokens[c].Line);
        PyTbAdd(b, tkDot, '', Tokens[c].Line);
        PyTbAdd(b, tkIdent, '__post_init__', Tokens[c].Line);
        PyTbAdd(b, tkLParen, '', Tokens[c].Line);
        PyTbAdd(b, tkRParen, '', Tokens[c].Line);
        PyTbAdd(b, tkNewline, '', Tokens[c].Line);
      end;
      PyTbAdd(b, tkDedent, '', Tokens[c].Line);
      PyTbInsert(PyNcEnd(c) - 1, b);
    end;
    { its own lines of the fields a base has: those that sit in front of the
      place of the first new one were taken over by fTy }
    i := PySubBody(c);
    k := 1;
    while i < PyNcEnd(c) - 1 do
    begin
      if Tokens[i].Kind = tkIndent then Inc(k)
      else if Tokens[i].Kind = tkDedent then Dec(k)
      else if (k = 1) and (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkColon) and PyNcLineStart(i, lo) then
      begin
        nm := PyLexTokText(i);
        for e := 0 to n - 1 do
          if (fNm[e] = nm) and (fTy[e] < c) then
          begin
            { `pass` keeps the suite from being empty }
            RemoveTokens(i, PySubLineEnd(i) - i - 1);
            Tokens[i].Kind := tkIdent;
            PyNcSetName(i, 'pass');
            Break;
          end;
      end;
      Inc(i);
    end;
  end;
end;

{ `@dataclass(init=False)` over a class that has its own __init__: a dataclass
  never writes over one, so the word changes nothing. }
{ `x: int = None`, `self.x: str = None`, or `x: int = 5` whose scope has an
  `x = None` too: annotated with what it is not always. It is an Any. }
procedure PySubNoneAnn(lo: Integer);
const MAXN = 256;
var i, k, n, d, e, q, st: Integer; at: array[0..MAXN - 1] of Integer; hit: Boolean; nm: AnsiString;
begin
  n := 0;
  for i := lo + 1 to TokCount - 4 do
    if (Tokens[i].Kind = tkNil) and (Tokens[i - 1].Kind = tkAssign) and (Tokens[i - 2].Kind = tkIdent) and
       (Tokens[i + 1].Kind in [tkNewline, tkSemicolon, tkEOF, tkDedent]) and (n < MAXN) then
      if (i = lo + 2) or (Tokens[i - 3].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon, tkColon]) then
      begin
        at[n] := i - 2;
        Inc(n);
      end;
  for i := lo + 1 to TokCount - 4 do
    if (Tokens[i].Kind = tkColon) and (Tokens[i - 1].Kind = tkIdent) and (Tokens[i + 1].Kind = tkIdent) and
       (Tokens[i + 2].Kind in [tkAssign, tkNewline]) then
      if PyNcIs(i + 1, 'int') or PyNcIs(i + 1, 'float') or PyNcIs(i + 1, 'bool') or PyNcIs(i + 1, 'str') then
      begin
        st := i - 1;
        if (i > lo + 3) and (Tokens[i - 2].Kind = tkDot) and PyNcIs(i - 3, 'self') then st := i - 3;
        if (st > lo) and not (Tokens[st - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon]) then Continue;
        hit := (Tokens[i + 2].Kind = tkAssign) and (Tokens[i + 3].Kind = tkNil) and
               (Tokens[i + 4].Kind in [tkNewline, tkSemicolon, tkEOF, tkDedent]);
        if not hit and (st = i - 1) then
        begin
          nm := PyLexTokText(st);
          for k := 0 to n - 1 do
            if not hit and PyNcIs(at[k], nm) then
            begin
              if PySubInClassBody(st, lo) then Break;
              d := PySubDefOf(at[k], lo);
              if d = PySubDefOf(st, lo) then hit := not PySubInClassBody(at[k], lo)
              else if (d >= 0) and (PySubDefOf(st, lo) < 0) then
              begin
                { `global x` in that def }
                e := PyNcEnd(d);
                for q := d to e - 1 do
                  if PyNcIs(q, 'global') and PyNcLineStart(q, lo) then
                  begin
                    st := q + 1;
                    while Tokens[st].Kind in [tkIdent, tkComma] do
                    begin
                      if PyNcIs(st, nm) then hit := True;
                      Inc(st);
                    end;
                    st := i - 1;
                  end;
              end;
            end;
        end;
        if hit then PyNcSetName(i + 1, 'object');
      end;
end;

procedure PySubDcNoInit(lo: Integer);
var i, z, k, c: Integer; b: TPyTokBuf;
begin
  for i := TokCount - 8 downto lo do
    if (Tokens[i].Kind = tkAt) and
       (PyNcIs(i + 1, 'dataclass') or PyNcIs(i + 1, 'dataclasses') and (Tokens[i + 2].Kind = tkDot) and PyNcIs(i + 3, 'dataclass')) then
    begin
      z := i + 2;
      if Tokens[z].Kind = tkDot then z := i + 4;
      if Tokens[z].Kind <> tkLParen then Continue;
      c := PySubClose(z);
      if c < 0 then Continue;
      k := z + 1;
      while (k < c) and not (PyNcIs(k, 'init') and (Tokens[k + 1].Kind = tkAssign) and (Tokens[k + 2].Kind = tkFalse)) do Inc(k);
      if k >= c then Continue;
      Inc(c);
      while (Tokens[c].Kind = tkNewline) or (Tokens[c].Kind = tkAt) do
        if Tokens[c].Kind = tkNewline then Inc(c)
        else while Tokens[c].Kind <> tkNewline do Inc(c);
      if Tokens[c].Kind <> tkClass then Continue;
      if PySubOwnDef(c, '__init__', lo) < 0 then
      begin
        { without one, and no base to have it from: object's, which sets nothing }
        if Tokens[c + 2].Kind <> tkColon then Continue;
        PySubSnippet('def __init__(self):'#10'    pass'#10, Tokens[c].Line, b);
        while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
        PyTbInsert(PyNcEnd(c) - 1, b);
      end;
      if Tokens[k + 3].Kind = tkComma then RemoveTokens(k, 4)
      else if Tokens[k - 1].Kind = tkComma then RemoveTokens(k - 1, 4)
      else RemoveTokens(k, 3);
    end;
end;

{ A dataclass with an __init__ of its own: `b: int = 3` is an attribute of the
  class, which the instance shows until something is stored in it. The __init__
  starts by storing it. }
{ A class in a def whose body takes a def beside it: `area = f`, `size = prop`
  with a decorated prop. When f keeps nothing of the call it is written into the
  class body, a method like the others. }
procedure PySubLocalDefsIn(lo: Integer);
var c, d, k, f, x, dep, n, i: Integer; w: AnsiString; b: TPyTokBuf;
begin
  c := TokCount - 4;
  while c > lo + 1 do
  begin
    Dec(c);
    if (Tokens[c].Kind <> tkClass) or not PyNcLineStart(c, lo) then Continue;
    d := PySubOuter(c, lo);
    if (d < 0) or (PySubBody(c) < 0) then Continue;
    if (Tokens[d].Kind <> tkFunction) or (PyNcEnd(d) < 0) then Continue;
    dep := 0;
    k := PyNcEnd(c) - 1;
    while k > PySubBody(c) do
    begin
      Dec(k);
      if Tokens[k].Kind = tkDedent then Inc(dep)
      else if Tokens[k].Kind = tkIndent then Dec(dep);
      if (dep <> 0) or (Tokens[k].Kind <> tkIdent) or not PyNcLineStart(k, lo) or (Tokens[k + 1].Kind <> tkAssign) or
         (Tokens[k + 2].Kind <> tkIdent) or (Tokens[k + 3].Kind <> tkNewline) then Continue;
      w := PyLexTokText(k + 2);
      f := -1;
      n := 0;
      for x := d + 1 to c - 1 do
        if (Tokens[x].Kind = tkFunction) and PyNcIs(x + 1, w) and PyNcLineStart(x, lo) then
          if PySubOuter(x, lo) = d then begin f := x; Inc(n); end;
      if (n <> 1) or PySubOwnFrom(c, PySubBody(c), PyNcEnd(c) - 1, w) then Continue;
      if PyNcEnd(f) < 0 then Continue;
      x := PySubDecorated(f, lo);
      if not ((x = f) or (Tokens[x].Kind = tkAt) and PyNcIs(x + 1, 'property') and (Tokens[x + 2].Kind = tkNewline) and (x + 3 = f)) then Continue;
      if PySubReadsDef(PySubClose(f + 2), PyNcEnd(f), f, lo) or PySubBoundIn(f, d, w) then Continue;
      { bound once in the def }
      if PyNcBinds(d, PyNcEnd(d), f, PyNcEnd(f), w) then Continue;
      PyTbInit(b);
      for i := x to PyNcEnd(f) - 1 do
        if i = f + 1 then PyTbTok(b, Tokens[k])
        else PyTbTok(b, Tokens[i]);
      if not PyNcIs(k, w) and PyNcIs(k, '__init__') then Continue;
      RemoveTokens(k, 4);
      PyTbInsert(k, b);
      dep := 0;
      { a property that nothing else reads is of no use in a def }
      if x = f then Continue;
      n := 0;
      for i := d to PyNcEnd(d) - 1 do if PyNcIs(i, w) and (Tokens[i - 1].Kind <> tkDot) then Inc(n);
      if (n > 2) or (n = 2) and not PyNcIs(k + 4, w) then Continue;
      i := PyNcEnd(f) - x;
      RemoveTokens(x, i);
      c := c - i;
      k := k - i;
    end;
  end;
end;

procedure PySubDcOwnInit(lo: Integer);
var i, c, m, d, k, z, q, e, body: Integer; b: TPyTokBuf; self: AnsiString; plain: Boolean;
begin
  if lo < 0 then lo := 0;
  for i := TokCount - 8 downto lo do
    if (Tokens[i].Kind = tkAt) and
       (PyNcIs(i + 1, 'dataclass') or PyNcIs(i + 1, 'dataclasses') and (Tokens[i + 2].Kind = tkDot) and PyNcIs(i + 3, 'dataclass')) then
    begin
      c := i;
      while (Tokens[c].Kind = tkNewline) or (Tokens[c].Kind = tkAt) do
        if Tokens[c].Kind = tkNewline then Inc(c)
        else while not (Tokens[c].Kind in [tkNewline, tkEOF]) do Inc(c);
      if Tokens[c].Kind <> tkClass then Continue;
      m := PySubOwnDef(c, '__init__', lo);
      if (m < 0) or (Tokens[m + 2].Kind <> tkLParen) or (Tokens[m + 3].Kind <> tkIdent) then Continue;
      self := PyLexTokText(m + 3);
      PyTbInit(b);
      d := 1;
      for k := PySubBody(c) to PyNcEnd(c) - 2 do
        if Tokens[k].Kind = tkIndent then Inc(d)
        else if Tokens[k].Kind = tkDedent then Dec(d)
        else if (d = 1) and (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkColon) and PyNcLineStart(k, lo) then
        begin
          z := k + 2;
          q := 0;
          while not (Tokens[z].Kind in [tkNewline, tkEOF]) and not ((q = 0) and (Tokens[z].Kind = tkAssign)) do
          begin
            if Tokens[z].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(q)
            else if Tokens[z].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(q);
            Inc(z);
          end;
          if Tokens[z].Kind <> tkAssign then Continue;
          plain := True;
          q := z + 1;
          while not (Tokens[q].Kind in [tkNewline, tkEOF]) do
          begin
            if (Tokens[q].Kind = tkLParen) and (Tokens[q - 1].Kind = tkIdent) or
               (Tokens[q].Kind in [tkSemicolon, tkBegin, tkLBrack]) then plain := False;
            Inc(q);
          end;
          if not plain then Continue;
          PyTbAdd(b, tkIdent, self, Tokens[m].Line);
          PyTbAdd(b, tkDot, '', Tokens[m].Line);
          PyTbTok(b, Tokens[k]);
          e := q - 1;
          for q := z to e do PyTbTok(b, Tokens[q]);
          PyTbAdd(b, tkNewline, '', Tokens[m].Line);
        end;
      if b.N = 0 then Continue;
      body := PySubClose(m + 2);
      while not (Tokens[body].Kind in [tkIndent, tkEOF]) and (body < m + 4000) do Inc(body);
      if Tokens[body].Kind = tkIndent then PyTbInsert(body + 1, b);
    end;
end;

{ `from dataclasses import dataclass as dc`: the passes and the parser know the
  module's own names. }
procedure PySubDcAlias(lo: Integer);
var i, j, k: Integer; nm, own: AnsiString;
begin
  for i := lo to TokCount - 6 do
    if PyNcIs(i, 'from') and PyNcIs(i + 1, 'dataclasses') and (Tokens[i + 2].Kind = tkUses) then
    begin
      j := i + 3;
      while (j < TokCount - 3) and (Tokens[j].Kind in [tkIdent, tkLParen, tkComma]) do
      begin
        if (Tokens[j].Kind = tkIdent) and PyNcIs(j + 1, 'as') then
        begin
          nm := PyLexTokText(j);
          own := PyLexTokText(j + 2);
          if (own <> nm) and ((nm = 'dataclass') or (nm = 'field') or (nm = 'InitVar') or (nm = 'KW_ONLY')) and
             not PyShimNameRebound(lo, own, j + 2) then
          begin
            for k := lo + 1 to TokCount - 1 do
              if PyNcIs(k, own) and (Tokens[k - 1].Kind <> tkDot) then PyNcSetName(k, nm);
            RemoveTokens(j + 1, 2);
          end
          else j := j + 2;
        end;
        Inc(j);
      end;
    end;
end;

{ A name that is a variable first and a module from an import on:

    def show(t):
        head = t.upper()
        import textwrap as t        import textwrap as _pxxal_t
        return t.dedent(head)       return _pxxal_t.dedent(head)

  The module gets a name of its own, from the import to the end of the scope.
  Not in an `if`, a `try` or a loop, and not where the name is bound once more. }
procedure PySubAliasAfterVar(lo: Integer);
var i, k, a, d, e, first, q: Integer; nm: AnsiString; before, ok, plain: Boolean; b: TPyTokBuf;
begin
  i := lo + 1;
  while i < TokCount - 3 do
  begin
    if (Tokens[i].Kind = tkUses) and PyNcLineStart(i, lo) and (Tokens[i + 1].Kind = tkIdent) then
    begin
      { one module on the line }
      a := i + 1;
      while (Tokens[a + 1].Kind = tkDot) and (Tokens[a + 2].Kind = tkIdent) do Inc(a, 2);
      plain := a = i + 1;
      if PyNcIs(a + 1, 'as') and (Tokens[a + 2].Kind = tkIdent) then begin Inc(a, 2); plain := False; end
      else if not plain then a := -1;
      if (a > 0) and not (Tokens[a + 1].Kind in [tkNewline, tkSemicolon]) then a := -1;
      d := PySubOuter(i, lo);
      if (d >= 0) and (Tokens[d].Kind <> tkFunction) then a := -1;
      if a > 0 then
      begin
        nm := PyLexTokText(a);
        first := lo;
        e := TokCount - 1;
        if d >= 0 then begin first := d; e := PyNcEnd(d); end;
        before := (d >= 0) and PySubHasParam(d, nm);
        ok := True;
        for k := first to e - 1 do
          if ok and PyNcIs(k, nm) and (k <> a) and (PySubDefOf(k, lo) = d) and not PySubInClassBody(k, lo) then
          begin
            if (d < 0) or (k > PySubBody(d)) then
              if (k = lo) or not (Tokens[k - 1].Kind in [tkDot, tkUses]) then
              begin
                { a statement that binds it }
                q := PyNcLineOf(k);
                if (Tokens[k + 1].Kind = tkAssign) and (q = k) or
                   (q < k) and (Tokens[q].Kind = tkIdent) and (Tokens[k + 1].Kind = tkComma) and PyNcBinds(q, PySubLineEnd(q), -1, -1, nm) or
                   PySubIsFor(k - 1) and (q = k - 1) or
                   (k > lo) and PyNcIs(k - 1, 'as') then
                  if k < i then before := True else ok := False
                else if (k > lo) and (PyNcIs(k - 1, 'global') or PyNcIs(k - 1, 'nonlocal') or PyNcIs(k - 1, 'del') or
                                      (Tokens[k - 1].Kind in [tkFunction, tkClass])) then ok := False;
              end;
          end;
        if ok and before then
        begin
          for k := a + 1 to e - 1 do
            if PyNcIs(k, nm) and (Tokens[k - 1].Kind <> tkDot) and
               not ((Tokens[k + 1].Kind = tkAssign) and (Tokens[k - 1].Kind in [tkLParen, tkComma])) then
            begin
              q := PySubDefOf(k, lo);
              if (q <> d) and (q >= 0) and (PySubHasParam(q, nm) or PySubBoundIn(k, q, nm)) then Continue;
              PyNcSetName(k, '_pxxal_' + nm);
            end;
          if plain then
          begin
            PyTbInit(b);
            PyTbAdd(b, tkIdent, 'as', Tokens[a].Line);
            PyTbAdd(b, tkIdent, '_pxxal_' + nm, Tokens[a].Line);
            PyTbInsert(a + 1, b);
          end
          else PyNcSetName(a, '_pxxal_' + nm);
        end;
      end;
    end;
    Inc(i);
  end;
end;

{ `import typing as t`: the passes and the parser know what `typing.NamedTuple`,
  `dataclasses.field` or `enum.auto` is by the module's own name. The import
  binds that name too, and `t.x` is written with it wherever t is the module:
  a scope that mentions a bare `t` has, or may have, one of its own. }
procedure PySubModAlias(lo: Integer);
var i, k, d: Integer; m, a: AnsiString; b: TPyTokBuf; ok: Boolean;
begin
  i := lo;
  while i < TokCount - 4 do
  begin
    if (Tokens[i].Kind = tkAt) and PyNcIs(i + 1, 'dataclasses') and (Tokens[i + 2].Kind = tkDot) and
       PyNcIs(i + 3, 'dataclass') then RemoveTokens(i + 1, 2);
    if PyNcIs(i, 'dataclasses') and (Tokens[i + 1].Kind = tkDot) and PyNcIs(i + 2, 'FrozenInstanceError') then
      RemoveTokens(i, 2);
    if (Tokens[i].Kind in [tkUses, tkComma]) and (Tokens[i + 1].Kind = tkIdent) and PyNcIs(i + 2, 'as') and
       (Tokens[i + 3].Kind = tkIdent) and (Tokens[i + 4].Kind in [tkComma, tkNewline, tkSemicolon]) then
    begin
      m := PyLexTokText(i + 1);
      a := PyLexTokText(i + 3);
      ok := (m <> a) and ((m = 'typing') or (m = 'dataclasses') or (m = 'enum') or (m = 'collections'));
      { an `import` line, not a `from` one }
      k := i;
      while ok and (k > lo) and not (Tokens[k].Kind in [tkUses, tkNewline, tkSemicolon]) do Dec(k);
      if ok and ((Tokens[k].Kind <> tkUses) or not PyNcLineStart(k, lo)) then ok := False;
      { the module's own name must be free }
      if ok then
        for k := lo to TokCount - 2 do
          if PyNcIs(k, m) and ((k < 1) or not (Tokens[k - 1].Kind in [tkDot, tkUses, tkComma]) and
             not PyNcIs(k - 1, 'from')) and (Tokens[k + 1].Kind <> tkDot) then ok := False;
      if ok then
      begin
        for k := lo to TokCount - 2 do
          if PyNcIs(k, a) and (Tokens[k + 1].Kind = tkDot) and ((k < 1) or (Tokens[k - 1].Kind <> tkDot)) then
          begin
            d := PySubDefOf(k, lo);
            if not PySubBareIn(a, d, lo) then PyNcSetName(k, m);
          end;
        PyTbInit(b);
        PyTbAdd(b, tkIdent, m, Tokens[i + 1].Line);
        PyTbAdd(b, tkComma, '', Tokens[i + 1].Line);
        PyTbInsert(i + 1, b);
        Inc(i, 5);
      end;
    end;
    Inc(i);
  end;
end;

{ `typing.Optional[int]` is `Optional[int]`: the parser has the names of typing
  without their module. Not where the program has something else of that name. }
procedure PySubTypingNames(lo: Integer);
var i, k: Integer; nm: AnsiString; free: Boolean;
begin
  i := lo + 1;
  while i < TokCount - 3 do
  begin
    if PyNcIs(i, 'typing') and (Tokens[i + 1].Kind = tkDot) and (Tokens[i + 2].Kind = tkIdent) and
       (Tokens[i - 1].Kind <> tkDot) and not PyNcIs(i - 1, 'from') and (Tokens[i - 1].Kind <> tkUses) then
    begin
      nm := PyLexTokText(i + 2);
      free := (nm <> 'NamedTuple') and (nm <> 'TYPE_CHECKING');
      if free then
        for k := lo + 1 to TokCount - 2 do
          if PyNcIs(k, nm) and (Tokens[k - 1].Kind <> tkDot) and
             ((Tokens[k - 1].Kind in [tkClass, tkFunction]) or PyNcIs(k - 1, 'as') or
              (Tokens[k - 1].Kind = tkUses) and not PyNcIs(k - 2, 'typing') or
              (Tokens[k + 1].Kind in [tkAssign, tkColon])) then free := False;
      if free then RemoveTokens(i, 2);
    end;
    Inc(i);
  end;
end;

{ `class Movie(TypedDict): ...` describes a dict and makes one: `Movie(a=1)` is
  `dict(a=1)`, and an annotation says dict. The name stays, for a module that
  imports it. A class over such a class goes the same way. }
procedure PySubTypedDicts(lo: Integer);
var i, k, e: Integer; nm: AnsiString; b: TPyTokBuf; hit: Boolean;
begin
  i := lo;
  while i < TokCount - 5 do
  begin
    if (Tokens[i].Kind = tkClass) and PyNcLineStart(i, lo) and (Tokens[i + 1].Kind = tkIdent) and
       (Tokens[i + 2].Kind = tkLParen) and PyNcIs(i + 3, 'TypedDict') and (PyNcEnd(i) > 0) then
    begin
      nm := PyLexTokText(i + 1);
      e := PyNcEnd(i);
      { the classes over it name it first: they become TypedDict classes }
      for k := i + 4 to TokCount - 5 do
        if (Tokens[k].Kind = tkClass) and (Tokens[k + 1].Kind = tkIdent) and
           (Tokens[k + 2].Kind = tkLParen) and PyNcIs(k + 3, nm) then PyNcSetName(k + 3, 'TypedDict');
      PyTbInit(b);
      PyTbAdd(b, tkIdent, nm, Tokens[i].Line);
      PyTbAdd(b, tkAssign, '', Tokens[i].Line);
      PyTbAdd(b, tkIdent, 'dict', Tokens[i].Line);
      PyTbAdd(b, tkNewline, '', Tokens[i].Line);
      RemoveTokens(i, e - i);
      PyTbInsert(i, b);
      for k := lo + 1 to TokCount - 2 do
      begin
        hit := PyNcIs(k, nm) and (k <> i) and (Tokens[k - 1].Kind <> tkDot) and
               (Tokens[k + 1].Kind <> tkDot) and (Tokens[k - 1].Kind <> tkUses) and
               not ((Tokens[k + 1].Kind = tkAssign) and (Tokens[k - 1].Kind in [tkLParen, tkComma]));
        if hit then PyNcSetName(k, 'dict');
      end;
    end;
    Inc(i);
  end;
end;

function PySubTypingHead(const w: AnsiString): Boolean;
{ A name of typing that stands in front of `[..]` and is no value here. }
begin
  Result := (w = 'List') or (w = 'Dict') or (w = 'Set') or (w = 'FrozenSet') or (w = 'Tuple') or
            (w = 'Type') or (w = 'Optional') or (w = 'Union') or (w = 'Callable') or
            (w = 'Iterable') or (w = 'Iterator') or (w = 'Sequence') or (w = 'MutableSequence') or
            (w = 'Mapping') or (w = 'MutableMapping') or (w = 'Collection') or (w = 'Generator') or
            (w = 'Literal') or (w = 'Annotated') or (w = 'DefaultDict') or (w = 'Awaitable') or
            (w = 'Coroutine') or (w = 'AbstractSet') or (w = 'Container') or (w = 'Deque');
end;

function PySubPlainType(const w: AnsiString): Boolean;
begin
  Result := (w = 'int') or (w = 'float') or (w = 'str') or (w = 'bool') or (w = 'bytes');
end;

function PySubBuiltinColl(const w: AnsiString): Boolean;
begin
  Result := (w = 'list') or (w = 'dict') or (w = 'set') or (w = 'tuple') or (w = 'frozenset');
end;

{ Is the statement at i one of the module, be it in an `if` or a `try`? }
function PySubAtTop(i, lo: Integer): Boolean;
begin
  repeat
    i := PySubOuter(i, lo);
  until (i < 0) or not ((Tokens[i].Kind in [tkIf, tkElse, tkTry, tkExcept]) or PyNcIs(i, 'elif'));
  Result := i < 0;
end;

{ `def f(x) -> (tuple[A] | tuple[B]):`: the brackets go. }
procedure PySubAnnBrackets(lo: Integer);
var i, e: Integer;
begin
  for i := TokCount - 5 downto lo + 1 do
    if (Tokens[i].Kind = tkLParen) and (Tokens[i - 1].Kind = tkGt) and (Tokens[i - 2].Kind = tkMinus) and
       (Tokens[i - 3].Kind = tkRParen) then
    begin
      e := PySubClose(i);
      if (e < i + 2) or (Tokens[e + 1].Kind <> tkColon) or (PySubTop(i + 1, e, tkComma, '') > 0) then Continue;
      RemoveTokens(e, 1);
      RemoveTokens(i, 1);
    end;
end;

{ `int.to_bytes(n, 2, "big")`, `float.is_integer(x)`: the method called through
  its class. As a value a method without arguments is a lambda. }
procedure PySubNumUnbound(lo: Integer);
const none = ':bit_length:bit_count:conjugate:as_integer_ratio:is_integer:hex:';
var i, q, c, line: Integer; w: AnsiString; b: TPyTokBuf;
begin
  for i := TokCount - 5 downto lo + 1 do
    if (Tokens[i + 1].Kind = tkDot) and (PyNcIs(i, 'int') or PyNcIs(i, 'float')) and (Tokens[i - 1].Kind <> tkDot) then
    begin
      w := PyLexTokText(i + 2);
      if (w <> 'to_bytes') and (Pos(':' + w + ':', none) = 0) then Continue;
      line := Tokens[i].Line;
      if Tokens[i + 3].Kind <> tkLParen then
      begin
        if w = 'to_bytes' then Continue;
        PySubSnippet('(lambda _pxxn: _pxxn.' + w + '())' + #10, line, b);
        while b.T[b.N - 1].Kind <> tkRParen do Dec(b.N);
        RemoveTokens(i, 3);
        PyTbInsert(i, b);
        Continue;
      end;
      c := PySubClose(i + 3);
      if (c < i + 5) or (Tokens[i + 4].Kind in [tkStar, tkPow]) or (Tokens[i + 5].Kind = tkAssign) then Continue;
      q := PySubTop(i + 4, c, tkComma, '');
      { behind the first argument: `).to_bytes(` }
      PyTbInit(b);
      PyTbAdd(b, tkRParen, '', line);
      PyTbAdd(b, tkDot, '', line);
      PyTbAdd(b, tkIdent, w, line);
      PyTbAdd(b, tkLParen, '', line);
      if q > 0 then RemoveTokens(q, 1) else q := c;
      PyTbInsert(q, b);
      RemoveTokens(i, 3);
    end;
end;

{ `dir(super(C, self))` lists the instance and the super object's own }
procedure PySubDirSuper(lo: Integer);
var i, c, a: Integer; me: AnsiString; b: TPyTokBuf;
begin
  for i := TokCount - 5 downto lo + 1 do
    if PyNcIs(i, 'dir') and (Tokens[i + 1].Kind = tkLParen) and PyNcIs(i + 2, 'super') and (Tokens[i + 3].Kind = tkLParen) and
       (Tokens[i - 1].Kind <> tkDot) then
    begin
      c := PySubClose(i + 3);
      if (c < 0) or (Tokens[c + 1].Kind <> tkRParen) then Continue;
      a := PySubTop(i + 4, c, tkComma, '');
      if a > 0 then me := PyLexTokText(a + 1) else me := 'self';
      PySubSnippet('sorted(set(dir(object())) | {"__get__", "__self__", "__self_class__", "__thisclass__"} | set(getattr(' + me +
                   ', "__dict__", ())))' + #10, Tokens[i].Line, b);
      while b.T[b.N - 1].Kind <> tkRParen do Dec(b.N);
      RemoveTokens(i, c + 2 - i);
      PyTbInsert(i, b);
    end;
end;

{ `Handler = Callable[[Event], None]`, `Num = int | float`, `type P = ..`,
  `P: TypeAlias = ..` at the top of a module: a type under a name of its own.
  Every use of the name is written out, for the annotations to be read. }
procedure PySubTypeAliases(lo: Integer);
var i, k, r, e, d, j: Integer; nm, w: AnsiString; b: TPyTokBuf; ok, typ, pipe, builtin: Boolean;
begin
  i := lo;
  while i < TokCount - 4 do
  begin
    if (Tokens[i].Kind <> tkIdent) or not PyNcLineStart(i, lo) then begin Inc(i); Continue; end;
    { `type P[T] = ..` and `P: TypeAlias = ..` }
    if PyNcIs(i, 'type') and (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind in [tkAssign, tkLBrack]) then
    begin
      if Tokens[i + 2].Kind = tkLBrack then
      begin
        k := PySubClose(i + 2);
        if (k > 0) and (Tokens[k].Kind = tkRBrack) then RemoveTokens(i + 2, k - i - 1);
      end;
      RemoveTokens(i, 1);
    end
    else if (Tokens[i + 1].Kind = tkColon) and PyNcIs(i + 2, 'TypeAlias') and (Tokens[i + 3].Kind = tkAssign) then
      RemoveTokens(i + 1, 2);
    if (Tokens[i + 1].Kind <> tkAssign) or (Tokens[i + 2].Kind <> tkIdent) or not PySubAtTop(i, lo) then
    begin Inc(i); Continue; end;
    nm := PyLexTokText(i);
    r := i + 2;
    { `Node = Sub[Key, Any] | Any` says no more than Any }
    e := r;
    d := 0;
    pipe := False;
    ok := False;
    while Tokens[e].Kind in [tkIdent, tkDot, tkComma, tkString, tkNil, tkPipe, tkLBrack, tkRBrack] do
    begin
      if Tokens[e].Kind = tkLBrack then Inc(d)
      else if Tokens[e].Kind = tkRBrack then Dec(d)
      else if (d = 0) and (Tokens[e].Kind = tkPipe) then pipe := True
      else if (d = 0) and PyNcIs(e, 'Any') and (Tokens[e - 1].Kind <> tkDot) then ok := True;
      Inc(e);
    end;
    if ok and pipe and (Tokens[e].Kind = tkNewline) then
    begin
      RemoveTokens(r + 1, e - r - 1);
      PyNcSetName(r, 'Any');
      Tokens[r].Kind := tkIdent;
    end;
    w := PyLexTokText(r);
    typ := (PySubTypingHead(w) and (Tokens[r + 1].Kind = tkLBrack)) or
           ((w = 'Any') and (Tokens[r + 1].Kind = tkNewline));
    { to the end of the line; only what a type is made of }
    ok := True;
    pipe := False;
    builtin := False;
    d := 0;
    e := r;
    while ok and not (Tokens[e].Kind in [tkNewline, tkEOF]) do
    begin
      case Tokens[e].Kind of
        tkLBrack: Inc(d);
        tkRBrack: Dec(d);
        tkPipe: if d = 0 then pipe := True;
        tkNil: if d = 0 then builtin := True;
        tkIdent:
          if d = 0 then
          begin
            w := PyLexTokText(e);
            if PySubPlainType(w) or PySubBuiltinColl(w) then builtin := True;
          end;
        tkComma:
          if typ and (d > 0) and (Tokens[e + 1].Kind = tkRBrack) then
          begin
            RemoveTokens(e, 1);
            Dec(e);
          end;
        tkDot, tkString: ;
        tkInteger, tkTrue, tkFalse, tkMinus, tkLParen, tkRParen: if d = 0 then ok := False;
      else
        ok := False;
      end;
      Inc(e);
    end;
    w := PyLexTokText(r);
    if not typ then
      ok := ok and ((pipe and builtin) or
                    (PySubPlainType(w) and (e = r + 1)) or
                    (PySubBuiltinColl(w) and (Tokens[r + 1].Kind = tkLBrack)));
    { the name means this and nothing else }
    k := lo + 1;
    while ok and (k < TokCount - 1) do
    begin
      if (k <> i) and PyNcIs(k, nm) and (Tokens[k - 1].Kind <> tkDot) then
        if ((Tokens[k + 1].Kind = tkAssign) and not (Tokens[k - 1].Kind in [tkColon, tkPipe])) or
           (Tokens[k - 1].Kind in [tkFunction, tkClass, tkUses]) or PyNcIs(k - 1, 'as') or PyNcIs(k - 1, 'for') or PyNcIs(k - 1, 'global') or PyNcIs(k - 1, 'del') or
           ((Tokens[k + 1].Kind = tkColon) and (Tokens[k - 1].Kind in [tkLParen, tkComma, tkNewline, tkIndent, tkDedent])) or
           { `g = float; g.__name__`: a value }
           (Tokens[k + 1].Kind = tkDot) then
          ok := False;
      Inc(k);
    end;
    if ok then
    begin
      k := e;
      while k < TokCount - 1 do
      begin
        { `Ruler[Handler]()` makes a Ruler, whatever the name is }
        if PyNcIs(k, nm) and (Tokens[k - 1].Kind <> tkDot) and
           not (typ and (Tokens[k - 1].Kind = tkLBrack) and (Tokens[k + 1].Kind = tkRBrack) and
                (Tokens[k + 2].Kind = tkLParen)) then
        begin
          PyTbInit(b);
          for j := r to e - 1 do PyTbTok(b, Tokens[j]);
          for j := 0 to b.n - 1 do b.t[j].Line := Tokens[k].Line;
          { `Impl[object]` of a `Impl = Callable[.., T]` }
          j := 1;
          if typ and (Tokens[k + 1].Kind = tkLBrack) and (PySubClose(k + 1) > k) then j := PySubClose(k + 1) - k + 1;
          RemoveTokens(k, j);
          PyTbInsert(k, b);
          k := k + (e - r);
        end
        else Inc(k);
      end;
      if typ then
      begin
        { the statement itself: no value here has those names. Not `object`,
          which an isinstance() in a module that imports it would match. }
        PyTbInit(b);
        PyTbAdd(b, tkIdent, 'NotImplemented', Tokens[r].Line);
        RemoveTokens(r, e - r);
        PyTbInsert(r, b);
      end
      else if pipe then
      begin
        { `int | list[str] | None` as a value: what isinstance() takes }
        PyTbInit(b);
        PyTbAdd(b, tkLParen, '', Tokens[r].Line);
        d := 0;
        for j := r to e - 1 do
          if Tokens[j].Kind = tkLBrack then Inc(d)
          else if Tokens[j].Kind = tkRBrack then Dec(d)
          else if d > 0 then
          else if Tokens[j].Kind = tkPipe then PyTbAdd(b, tkComma, '', Tokens[j].Line)
          else if Tokens[j].Kind = tkNil then
          begin
            PyTbAdd(b, tkIdent, 'type', Tokens[j].Line);
            PyTbAdd(b, tkLParen, '', Tokens[j].Line);
            PyTbTok(b, Tokens[j]);
            PyTbAdd(b, tkRParen, '', Tokens[j].Line);
          end
          else PyTbTok(b, Tokens[j]);
        PyTbAdd(b, tkRParen, '', Tokens[r].Line);
        RemoveTokens(r, e - r);
        PyTbInsert(r, b);
      end;
    end;
    Inc(i);
  end;
end;

{ `x: Final[int]`, `a: Annotated[int, ..]` say int; `m: Literal['r', 'w']` says
  str; `Union[A, B]` is `A | B`. `x: Final = 3` says nothing. }
procedure PySubAnnWrappers(lo: Integer);
var i, k, c, d: Integer; w: AnsiString; b: TPyTokBuf; strs, ints: Boolean;
begin
  i := lo + 1;
  while i < TokCount - 3 do
  begin
    if (Tokens[i].Kind = tkIdent) and
       ((Tokens[i - 1].Kind in [tkColon, tkLBrack, tkComma, tkPipe]) or
        ((Tokens[i - 1].Kind = tkGt) and (Tokens[i - 2].Kind = tkMinus))) then
    begin
      w := PyLexTokText(i);
      if (w = 'Final') and (Tokens[i - 1].Kind = tkColon) and (Tokens[i + 1].Kind = tkAssign) and
         (Tokens[i - 2].Kind = tkIdent) and PySubImports(lo, 'typing', 'Final') then
        RemoveTokens(i - 1, 2)
      else if (Tokens[i + 1].Kind = tkLBrack) and
              ((w = 'Final') or (w = 'Annotated') or (w = 'Literal') or (w = 'Required') or (w = 'NotRequired') or
               (w = 'Union')) then
      begin
        c := PySubClose(i + 1);
        if (c > i + 2) and (Tokens[c].Kind = tkRBrack) then
        begin
          if w = 'Union' then
          begin
            { `Union[A, B]` is `A | B` }
            d := 0;
            for k := i + 2 to c - 1 do
              if Tokens[k].Kind in [tkLBrack, tkLParen] then Inc(d)
              else if Tokens[k].Kind in [tkRBrack, tkRParen] then Dec(d)
              else if (Tokens[k].Kind = tkComma) and (d = 0) then Tokens[k].Kind := tkPipe;
            RemoveTokens(c, 1);
            RemoveTokens(i, 2);
            Dec(i);
          end
          else if w = 'Literal' then
          begin
            strs := True;
            ints := True;
            for k := i + 2 to c - 1 do
              if Tokens[k].Kind = tkString then ints := False
              else if Tokens[k].Kind = tkInteger then strs := False
              else if Tokens[k].Kind <> tkComma then begin strs := False; ints := False; end;
            if strs or ints then
            begin
              if strs then w := 'str' else w := 'int';
              PyTbInit(b);
              PyTbAdd(b, tkIdent, w, Tokens[i].Line);
              RemoveTokens(i, c - i + 1);
              PyTbInsert(i, b);
            end;
          end
          else
          begin
            { to the first comma of its own }
            d := 0;
            k := i + 2;
            while k < c do
            begin
              if Tokens[k].Kind in [tkLBrack, tkLParen] then Inc(d)
              else if Tokens[k].Kind in [tkRBrack, tkRParen] then Dec(d)
              else if (Tokens[k].Kind = tkComma) and (d = 0) then Break;
              Inc(k);
            end;
            RemoveTokens(k, c - k + 1);
            RemoveTokens(i, 2);
            Dec(i);   { `Final[Annotated[..]]` }
          end;
        end;
      end;
    end;
    Inc(i);
  end;
end;

{ `class Repo(Protocol):` names what an object can do, not what it is: any
  class with the methods will do. So `r: Repo` and `-> Repo[User]` say Any. }
procedure PySubProtocolAnns(lo: Integer);
var i, k, c, d, n: Integer; names, w: AnsiString; hit, checked: Boolean; b: TPyTokBuf;
    pNm, pMem: array of AnsiString;

  function Members(at: Integer): AnsiString;
  { the methods and annotated names in the body of the class at `at` }
  var k, stop: Integer;
  begin
    Result := '';
    stop := PyNcEnd(at);
    for k := at + 3 to stop - 2 do
      if PySubInClassBody(k, lo) and (PySubOuter(k, lo) = at) then
      begin
        if (Tokens[k].Kind = tkFunction) and (Tokens[k + 1].Kind = tkIdent) then
          Result := Result + PyLexTokText(k + 1) + ' '
        else if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkColon) and PyNcLineStart(k, lo) then
          Result := Result + PyLexTokText(k) + ' ';
      end;
  end;

  function InAnnotation(k: Integer): Boolean;
  { back over the brackets, commas and bars of a type to the `:` of a name or
    the `->` of a def }
  var d, j: Integer;
  begin
    Result := False;
    d := 0;
    j := k - 1;
    while j > lo do
    begin
      case Tokens[j].Kind of
        tkRBrack: Inc(d);
        tkLBrack: if d > 0 then Dec(d)
                  else if Tokens[j - 1].Kind <> tkIdent then Exit;
        tkIdent, tkPipe, tkDot, tkNil: ;
        tkComma: if d = 0 then
                 begin
                   { only inside a bracket of the type }
                   c := j - 1;
                   while (c > lo) and (Tokens[c].Kind in [tkIdent, tkPipe, tkDot, tkNil, tkComma, tkRBrack]) do Dec(c);
                   if Tokens[c].Kind <> tkLBrack then Exit;
                 end;
        tkGt: begin Result := Tokens[j - 1].Kind = tkMinus; Exit; end;
        tkColon:
          begin
            { a parameter, or a line that starts with the name annotated }
            if Tokens[j - 1].Kind <> tkIdent then Exit;
            if PyNcLineStart(j - 1, lo) then begin Result := not PyNcIs(j - 1, 'else') and not PyNcIs(j - 1, 'try'); Exit; end;
            if (Tokens[j - 2].Kind = tkDot) and PyNcIs(j - 3, 'self') and PyNcLineStart(j - 3, lo) then
              begin Result := True; Exit; end;
            if not (Tokens[j - 2].Kind in [tkLParen, tkComma, tkStar]) then Exit;
            c := j - 1;
            while (c > lo) and not PyNcLineStart(c, lo) do Dec(c);
            if PyNcIs(c, 'async') then Inc(c);
            Result := Tokens[c].Kind = tkFunction;
            Exit;
          end;
      else
        Exit;
      end;
      Dec(j);
    end;
  end;

  function IsinstanceAt(k: Integer): Boolean;
  { the name at k closes an `isinstance(x, `: c is that token }
  begin
    c := k - 1;
    Result := False;
    while (c > lo) and not PyNcLineStart(c, lo) do
    begin
      Dec(c);
      if PyNcIs(c, 'isinstance') and (Tokens[c + 1].Kind = tkLParen) and (Tokens[c - 1].Kind <> tkDot) and
         (PySubClose(c + 1) = k + 1) then begin Result := True; Exit; end;
    end;
  end;

begin
  names := ':';
  n := 0;
  checked := False;
  i := lo;
  while i < TokCount - 4 do
  begin
    if (Tokens[i].Kind = tkAt) and PyNcLineStart(i, lo) then
    begin
      k := i + 1;
      if PyNcIs(k, 'typing') and (Tokens[k + 1].Kind = tkDot) then Inc(k, 2);
      if PyNcIs(k, 'runtime_checkable') and (Tokens[k + 1].Kind = tkNewline) then
      begin
        RemoveTokens(i, k + 2 - i);
        checked := True;
      end;
    end;
    if (Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkLParen) then
    begin
      c := PySubClose(i + 2);
      hit := False;
      for k := i + 3 to c - 1 do
        if PyNcIs(k, 'Protocol') then hit := True;
      if hit then
      begin
        names := names + PyLexTokText(i + 1) + ':';
        w := Members(i);
        for k := i + 3 to c - 1 do
          for d := 0 to n - 1 do
            if PyNcIs(k, pNm[d]) then w := w + pMem[d];
        SetLength(pNm, n + 1);
        SetLength(pMem, n + 1);
        pNm[n] := PyLexTokText(i + 1);
        pMem[n] := w;
        Inc(n);
      end;
    end;
    Inc(i);
  end;
  if names = ':' then Exit;
  if checked then
    for d := 0 to n - 1 do PyProtoList := PyProtoList + ':' + pNm[d] + '=' + pMem[d] + ':';
  i := lo + 2;
  while i < TokCount - 2 do
  begin
    if (Tokens[i].Kind = tkIdent) and (Tokens[i - 1].Kind <> tkDot) and
       (Pos(':' + PyLexTokText(i) + ':', names) > 0) then
      if checked and (Tokens[i + 1].Kind = tkRParen) and (Tokens[i - 1].Kind = tkComma) and IsinstanceAt(i) then
      begin
        { `isinstance(x, P)` asks for the members of P }
        for d := 0 to n - 1 do
          if pNm[d] = PyLexTokText(i) then w := pMem[d];
        PyNcSetName(c, 'pyhas_all');
        PyTbInit(b);
        PyTbAdd(b, tkString, w, Tokens[i].Line);
        RemoveTokens(i, 1);
        PyTbInsert(i, b);
      end
      else if InAnnotation(i) then
      begin
        if Tokens[i + 1].Kind = tkLBrack then
        begin
          c := PySubClose(i + 1);
          RemoveTokens(i + 1, c - i);
        end;
        PyTbInit(b);
        PyTbAdd(b, tkIdent, 'Any', Tokens[i].Line);
        RemoveTokens(i, 1);
        PyTbInsert(i, b);
      end;
    Inc(i);
  end;
end;

{ `K = TypeVar("K", bound=Hashable)`: all but the name is for a checker. }
procedure PySubTypeVars(lo: Integer);
var i, c: Integer;
begin
  i := lo + 1;
  while i < TokCount - 4 do
  begin
    if ((PyNcIs(i, 'TypeVar') or PyNcIs(i, 'ParamSpec') or PyNcIs(i, 'TypeVarTuple')) and
        (Tokens[i - 1].Kind = tkAssign)) and (Tokens[i + 1].Kind = tkLParen) and
       (Tokens[i + 2].Kind = tkString) and (Tokens[i + 3].Kind = tkComma) then
    begin
      c := PySubClose(i + 1);
      if (c > i + 3) and (Tokens[c].Kind = tkRParen) then RemoveTokens(i + 3, c - i - 3);
    end;
    { `P = ParamSpec("P")` }
    if (PyNcIs(i, 'ParamSpec') or PyNcIs(i, 'TypeVarTuple')) and (Tokens[i - 1].Kind = tkAssign) and
       (Tokens[i + 1].Kind = tkLParen) then PyNcSetName(i, 'TypeVar');
    Inc(i);
  end;
end;

{ `isinstance(x, int | None)` is `isinstance(x, (int, type(None)))`. }
procedure PySubIsUnions(lo: Integer);
var i, k, c, d, m: Integer; b: TPyTokBuf; hit: Boolean;
begin
  i := lo + 1;
  while i < TokCount - 5 do
  begin
    if (PyNcIs(i, 'isinstance') or PyNcIs(i, 'issubclass')) and (Tokens[i - 1].Kind <> tkDot) and
       (Tokens[i - 1].Kind <> tkFunction) and (Tokens[i + 1].Kind = tkLParen) then
    begin
      c := PySubClose(i + 1);
      m := -1;
      hit := False;
      d := 0;
      for k := i + 2 to c - 1 do
      begin
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
        else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
        else if (Tokens[k].Kind = tkComma) and (d = 0) and (m < 0) then m := k
        else if (Tokens[k].Kind = tkPipe) and (m > 0) then hit := True;
      end;
      if hit then
      begin
        PyTbInit(b);
        if Tokens[m + 1].Kind <> tkLParen then PyTbAdd(b, tkLParen, '', Tokens[i].Line);
        for k := m + 1 to c - 1 do
          if Tokens[k].Kind = tkPipe then PyTbAdd(b, tkComma, '', Tokens[k].Line)
          else if Tokens[k].Kind = tkNil then
          begin
            PyTbAdd(b, tkIdent, 'type', Tokens[k].Line);
            PyTbAdd(b, tkLParen, '', Tokens[k].Line);
            PyTbTok(b, Tokens[k]);
            PyTbAdd(b, tkRParen, '', Tokens[k].Line);
          end
          else PyTbTok(b, Tokens[k]);
        if Tokens[m + 1].Kind <> tkLParen then PyTbAdd(b, tkRParen, '', Tokens[i].Line);
        RemoveTokens(m + 1, c - m - 1);
        PyTbInsert(m + 1, b);
      end;
    end;
    Inc(i);
  end;
end;

{ `TABLE: Dict[str, int] = {}` below a def that reads it: the parser meets the
  name in the def first, and knows an unannotated one by then. And `c: Dict[..]
  = {}` where the module binds c again as `b, *c = ..`, `for c in ..` or `as c`:
  the name holds more than its annotation says. }
procedure PySubLateAnns(lo: Integer);
var i, k, e, d: Integer; nm: AnsiString; hit: Boolean;

  function Unpacked(k: Integer): Boolean;
  { is the name at k a target of an unpack, a loop or an `as`, at module level }
  var at, stop, eq: Integer;
  begin
    Result := False;
    if Tokens[k + 1].Kind in [tkLBrack, tkDot, tkLParen, tkColon] then Exit;
    at := k;
    while (at > lo) and not PyNcLineStart(at, lo) do Dec(at);
    if Tokens[at].Kind in [tkFunction, tkClass, tkAt] then Exit;
    stop := PySubLineEnd(k);
    if PySubIsFor(at) then
    begin
      eq := PySubTop(at, stop, tkIn, '');
      Result := (eq > k) and (PySubOuter(k, lo) < 0);
      Exit;
    end;
    if PyNcIs(k - 1, 'as') then begin Result := PySubOuter(k, lo) < 0; Exit; end;
    eq := PySubTop(at, stop, tkAssign, '');
    if eq <= k then Exit;
    if (PySubTop(at, eq, tkComma, '') < 0) and not (Tokens[at].Kind in [tkLParen, tkLBrack]) then Exit;
    Result := PySubOuter(k, lo) < 0;
  end;

begin
  i := lo;
  while i < TokCount - 4 do
  begin
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkColon) and PyNcLineStart(i, lo) and
       (Tokens[i + 2].Kind <> tkNewline) and (PySubOuter(i, lo) < 0) then
    begin
      { the `=` behind the annotation }
      e := i + 2;
      d := 0;
      while not ((d = 0) and (Tokens[e].Kind in [tkAssign, tkNewline])) and (Tokens[e].Kind <> tkEOF) do
      begin
        if Tokens[e].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
        else if Tokens[e].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d);
        Inc(e);
      end;
      if Tokens[e].Kind = tkAssign then
      begin
        nm := PyLexTokText(i);
        hit := False;
        k := lo + 1;
        while (k < i) and not hit do
        begin
          if PyNcIs(k, nm) and (Tokens[k - 1].Kind <> tkDot) then hit := PySubDefOf(k, lo) >= 0;
          Inc(k);
        end;
        k := lo + 1;
        while (k < TokCount - 1) and not hit do
        begin
          if (k <> i) and PyNcIs(k, nm) and (Tokens[k - 1].Kind <> tkDot) then hit := Unpacked(k);
          Inc(k);
        end;
        if hit then RemoveTokens(i + 1, e - i - 1);
      end;
    end;
    Inc(i);
  end;
end;

{ --- a module as a value ------------------------------------------------- }

{ The module `path` (its dots as slashes) of `level` leading dots: its source to
  PyMvText. False: none found, or one that is built in. }
function PySubFindModule(const path: AnsiString; level: Integer): Boolean;
var cdir, bdir, rtldir, lcldir, asmdir, where: AnsiString; i: Integer;
begin
  Result := False;
  PyMvText := '';
  PyMvPas := False;
  PyMvOwn := level > 0;
  if level = 0 then
  begin
    if path = 'sys' then
      PyMvText := ':argv:stdout:stderr:stdin:version:platform:exit:maxsize:byteorder:path:version_info:getrecursionlimit:' +
                  'setrecursionlimit:executable:modules:implementation:exc_info:intern:flags:float_info:hexversion:maxunicode:'
    else if path = 'os' then
      PyMvText := ':getcwd:getpid:environ:sep:listdir:mkdir:makedirs:remove:unlink:rename:rmdir:stat:getenv:walk:urandom:name:' +
                  'linesep:scandir:chdir:cpu_count:pathsep:devnull:replace:kill:F_OK:umask:chmod:fspath:get_terminal_size:path:'
    else if path = 'os/path' then
      PyMvText := ':join:exists:basename:dirname:isfile:isdir:abspath:splitext:split:getsize:normpath:relpath:expanduser:realpath:sep:isabs:islink:'
    else if path = 'math' then
      PyMvText := ':acos:acosh:asin:asinh:atan:atan2:atanh:cbrt:ceil:comb:copysign:cos:cosh:degrees:dist:e:erf:erfc:exp:exp2:' +
                  'expm1:fabs:factorial:floor:fmod:frexp:fsum:gamma:gcd:hypot:inf:isclose:isfinite:isinf:isnan:isqrt:lcm:' +
                  'ldexp:lgamma:log:log10:log1p:log2:modf:nan:nextafter:perm:pi:pow:prod:radians:remainder:sin:sinh:sqrt:' +
                  'sumprod:tan:tanh:tau:trunc:ulp:';
    Result := PyMvText <> '';
    if Result then Exit;
  end;
  if level > 0 then PyTryPackageSource(PyRelativeDir(CurUnitDir, level), path, True, where, PyMvText)
  else
  begin
    { a module of a package asks for a top-level one }
    if (CurUnitDir = SourceFileDir) or not PySourceExists(CurUnitDir + '__init__.py') then
      PyTryPackageSource(CurUnitDir, path, True, where, PyMvText);
    PyTryPackageSource(SourceFileDir, path, True, where, PyMvText);
    PyMvOwn := True;
    for i := 0 to PasUnitDirCount - 1 do PyTryPackageSource(PasUnitDirs[i], path, True, where, PyMvText);
    if (PyMvText = '') and (Pos('/', path) = 0) then
    begin
      ResolveToolchainDirs(cdir, bdir, rtldir, lcldir, asmdir);
      PyTryPackageSource(rtldir, 'mimic_' + LowerCase(path), True, where, PyMvText);
      if PyMvText = '' then
      begin
        ConcatThree(rtldir + 'mimic_', LowerCase(path), '.pas', where);
        LoadFile(where, PyMvText);
        if (PyMvText = '') and PyRtlUnitServesPython(LowerCase(path)) then
        begin
          ConcatThree(rtldir, LowerCase(path), '.pas', where);
          LoadFile(where, PyMvText);
        end;
        PyMvPas := True;
      end;
      PyMvOwn := False;
    end;
  end;
  Result := PyMvText <> '';
end;

{ The source of the module path, '' when it is not there. }
function PySubSourceOf(const path: AnsiString): AnsiString;
begin
  Result := '';
  if PySubFindModule(path, 0) then Result := PyMvText;
end;

{ Does the file import a module of the program, or of a package? }
function PySubOwnImports(lo: Integer): Boolean;
var i, k, n: Integer; w: AnsiString;
begin
  Result := False;
  i := lo;
  if i < 0 then i := 0;
  while (i < TokCount - 1) and not Result do
  begin
    if (Tokens[i].Kind = tkUses) or PyNcIs(i, 'from') then
      if PyNcLineStart(i, lo) then
      begin
        w := '';
        k := i + 1;
        n := 0;
        while Tokens[k].Kind = tkDot do begin Inc(n); Inc(k); end;
        while Tokens[k].Kind in [tkIdent, tkDot] do
        begin
          if Tokens[k].Kind = tkDot then w := w + '.' else w := w + PyLexTokText(k);
          Inc(k);
          if (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind = tkIdent) then Break;
        end;
        if w <> '' then
          if PySubFindModule(w, n) then Result := PyMvOwn;
      end;
    Inc(i);
  end;
end;

{ The names at the top of PyMvText, as ':a:b:'; vars: those that are assigned }
function PySubModuleNames(var vars: AnsiString): AnsiString;
var p, e, a, n: Integer; w: AnsiString; isVar, inConst: Boolean;

  function Word_: AnsiString;
  begin
    a := p;
    while (p <= n) and (PyMvText[p] in ['a'..'z', 'A'..'Z', '0'..'9', '_', #128..#255]) do Inc(p);
    Result := Copy(PyMvText, a, p - a);
  end;

  procedure Blanks_;
  begin
    while (p <= n) and (PyMvText[p] in [' ', #9]) do Inc(p);
  end;

begin
  Result := ':';
  vars := ':';
  inConst := False;
  n := Length(PyMvText);
  p := 1;
  while p <= n do
  begin
    e := p;
    while (e <= n) and (PyMvText[e] <> #10) do Inc(e);
    if PyMvText[p] in ['a'..'z', 'A'..'Z', '_', #128..#255] then
    begin
      w := Word_;
      isVar := False;
      if PyMvPas then
      begin
        inConst := LowerCase(w) = 'const';
        if LowerCase(w) = 'implementation' then Exit;
        if (LowerCase(w) = 'function') or (LowerCase(w) = 'procedure') then begin Blanks_; w := Word_; end
        else w := '';
      end
      else
      begin
        if w = 'async' then begin Blanks_; w := Word_; end;
        if (w = 'def') or (w = 'class') then begin Blanks_; w := Word_; end
        else
        begin
          Blanks_;
          isVar := (p < n) and ((PyMvText[p] = '=') and (PyMvText[p + 1] <> '=') or (PyMvText[p] = ':') and (w <> 'try') and (w <> 'else') and (w <> 'finally') and (w <> 'except'));
          if not isVar then w := '';
        end;
      end;
    end
    else
    begin
      w := '';
      isVar := False;
      if PyMvPas and inConst then
      begin
        Blanks_;
        if (p <= n) and (PyMvText[p] in ['a'..'z', 'A'..'Z', '_']) then w := Word_;
        Blanks_;
        if (p > n) or not (PyMvText[p] in ['=', ':']) then w := '';
      end;
    end;
    begin
      if (w <> '') and (Pos(':' + w + ':', Result) = 0) then
      begin
        Result := Result + w + ':';
        if isVar then vars := vars + w + ':';
      end;
    end;
    p := e + 1;
  end;
end;

{ Is the line at k in no block at all? }
function PySubTopLevelLine(k, lo: Integer): Boolean;
var d: Integer;
begin
  d := 0;
  while (k > lo) and (d <= 0) do
  begin
    Dec(k);
    if Tokens[k].Kind = tkIndent then Inc(d) else if Tokens[k].Kind = tkDedent then Dec(d);
  end;
  Result := d <= 0;
end;

{ `[n for n in locals() if n[0] != "_"]` in a class body: the names that the body
  has bound so far, as a list. Behind an if or a loop of the body it stays. }
procedure PySubClassLocals(lo: Integer);
var i, c, k, z: Integer; txt, nm, seen: AnsiString; ok, start: Boolean; b: TPyTokBuf;
begin
  i := lo;
  while i < TokCount - 5 do
  begin
    Inc(i);
    if not (PyNcIs(i, 'vars') or PyNcIs(i, 'locals')) or (Tokens[i - 1].Kind <> tkIn) or
       (Tokens[i + 1].Kind <> tkLParen) or (Tokens[i + 2].Kind <> tkRParen) or
       not (Tokens[i + 3].Kind in [tkIf, tkRBrack, tkRParen, tkEnd]) then Continue;
    c := PySubOuter(i, lo);
    if c < 0 then Continue;
    if Tokens[c].Kind <> tkClass then Continue;
    txt := '["__module__", "__qualname__", "__firstlineno__", ';
    seen := ':';
    ok := True;
    k := c;
    while (k < i) and (Tokens[k].Kind <> tkIndent) do Inc(k);
    Inc(k);
    if Tokens[k].Kind = tkString then txt := txt + '"__doc__", ';
    z := PyNcLineOf(i);
    start := True;
    while ok and (k < z) do
    begin
      if Tokens[k].Kind in [tkNewline, tkSemicolon] then begin start := True; Inc(k); Continue; end;
      if not start then begin Inc(k); Continue; end;
      start := False;
      nm := '';
      if Tokens[k].Kind in [tkFunction, tkClass] then
      begin
        nm := PyLexTokText(k + 1);
        if PyNcEnd(k) > 0 then begin k := PyNcEnd(k) - 1; start := True; end;
      end
      else if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkAssign) then
      begin
        nm := PyLexTokText(k);
        if PySubTop(k + 2, PySubLineEnd(k), tkAssign, '') >= 0 then ok := False;
      end
      else if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkColon) and (Tokens[k + 2].Kind <> tkNewline) then
      begin
        if PySubTop(k + 2, PySubLineEnd(k), tkAssign, '') >= 0 then nm := PyLexTokText(k)
        else ok := False;
      end
      else if not (Tokens[k].Kind in [tkString, tkAt, tkDot]) and not PyNcIs(k, 'pass') then ok := False;
      if nm <> '' then
      begin
        if (Length(nm) > 2) and (Copy(nm, 1, 2) = '__') and (Copy(nm, Length(nm) - 1, 2) <> '__') then ok := False;
        if Pos(':' + nm + ':', seen) = 0 then
        begin
          seen := seen + nm + ':';
          txt := txt + '"' + nm + '", ';
        end;
      end;
      Inc(k);
    end;
    if not ok then Continue;
    PySubSnippet(txt + ']' + #10, Tokens[i].Line, b);
    while (b.N > 0) and (b.T[b.N - 1].Kind in [tkNewline, tkEOF]) do Dec(b.N);
    RemoveTokens(i, 3);
    PyTbInsert(i, b);
  end;
end;

{ `del _Base` at the top of a module, of a class, a def or an imported name that
  no line below reads: nothing to do. }
procedure PySubDelNames(lo: Integer);
var i, k: Integer; bound, used: Boolean;
begin
  for i := TokCount - 4 downto lo + 1 do
    if PyNcIs(i, 'del') and (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkNewline) and
       PyNcLineStart(i, lo) and PySubTopLevelLine(i, lo) then
    begin
      bound := False;
      used := False;
      for k := lo + 1 to i - 1 do
        if (Tokens[k].Kind = tkIdent) and PyOwnSame(k, i + 1) and (Tokens[k - 1].Kind <> tkDot) then
          if ((Tokens[k - 1].Kind in [tkFunction, tkClass]) and (PySubOuter(k - 1, lo) < 0)) or
             (PyNcIs(PyNcLineOf(k), 'from') and (PySubOuter(k, lo) < 0)) then bound := True
          else if (Tokens[k + 1].Kind = tkAssign) and PyNcLineStart(k, lo) then used := True;
      for k := i + 2 to TokCount - 2 do
        if (Tokens[k].Kind = tkIdent) and PyOwnSame(k, i + 1) and (Tokens[k - 1].Kind <> tkDot) then used := True;
      if not bound or used then Continue;
      PyNcSetName(i, 'pass');
      RemoveTokens(i + 1, 1);
    end;
end;

{ `from .. import LIMIT, errors`, a name of the package's __init__ and a module
  of the package: a line for each kind, which the parser reads apart
  (PyRelImportMemberPackage). }
procedure PySubMixedImports(lo: Integer);
var i, k, z, level, kind, n, line: Integer; dir, nm: AnsiString; b: array[0..1] of TPyTokBuf; paren: Boolean;
begin
  for i := TokCount - 6 downto lo do
    if PyNcIs(i, 'from') and (Tokens[i + 1].Kind = tkDot) and PyNcLineStart(i, lo) then
    begin
      k := i + 1;
      while Tokens[k].Kind = tkDot do Inc(k);
      level := k - i - 1;
      if Tokens[k].Kind <> tkUses then Continue;
      dir := PyRelativeDir(CurUnitDir, level);
      if (dir = '') or not PySourceExists(dir + '__init__.py') then Continue;
      line := Tokens[i].Line;
      for n := 0 to 1 do
      begin
        PyTbInit(b[n]);
        for z := i to k do PyTbTok(b[n], Tokens[z]);
      end;
      n := b[0].N;
      Inc(k);
      paren := Tokens[k].Kind = tkLParen;
      if paren then Inc(k);
      while not (Tokens[k].Kind in [tkRParen, tkSemicolon, tkEOF]) and (paren or (Tokens[k].Kind <> tkNewline)) do
      begin
        if Tokens[k].Kind = tkIdent then
        begin
          nm := PyLexTokText(k);
          kind := Ord(PySourceExists(dir + nm + '.py') or PySourceExists(dir + nm + '/__init__.py'));
          if b[kind].N > n then PyTbAdd(b[kind], tkComma, '', line);
          PyTbTok(b[kind], Tokens[k]);
          if PyNcIs(k + 1, 'as') and (Tokens[k + 2].Kind = tkIdent) then
          begin
            PyTbTok(b[kind], Tokens[k + 1]);
            PyTbTok(b[kind], Tokens[k + 2]);
            k := k + 2;
          end;
        end;
        Inc(k);
      end;
      if paren then Inc(k);
      if (b[0].N = n) or (b[1].N = n) or (Tokens[k].Kind <> tkNewline) then Continue;
      PyTbAdd(b[0], tkNewline, '', line);
      PyTbCat(b[0], b[1]);
      RemoveTokens(i, k - i);
      PyTbInsert(i, b[0]);
    end;
end;

{ Does `from m import *` of the module in PyMvText bring nm: 1 yes, 0 no, -1 not
  known (it has star imports itself) }
function PySubStarBrings(const nm: AnsiString): Integer;
var vars, all, names, t: AnsiString; p: Integer;
begin
  t := #10 + PyMvText;
  p := Pos(#10 + '__all__', t);
  if p > 0 then
  begin
    Delete(t, 1, p);
    if (Pos('"' + nm + '"', t) > 0) or (Pos(#39 + nm + #39, t) > 0) then Result := 1 else Result := 0;
    Exit;
  end;
  if nm[1] = '_' then begin Result := 0; Exit; end;
  names := PySubModuleNames(vars);
  PySubBroughtBy(PyMvText, nm, all);
  if (Pos(':' + nm + ':', names) > 0) or (Pos(':' + nm + ':', all) > 0) then Result := 1
  else if Pos(nm, t) = 0 then
    if Pos('import *', t) > 0 then Result := -1 else Result := 0
  else Result := -1;
end;

{ `"tool" in globals()`, vars() or locals() at the top of a module, with the name
  in quotes: True when a line above binds it for certain, False when none does. }
procedure PySubTopHas(lo: Integer);
var i, k, z, level, r: Integer; nm, path: AnsiString; known, there: Boolean; b: TPyTokBuf;
begin
  i := lo;
  while i < TokCount - 5 do
  begin
    Inc(i);
    if not (PyNcIs(i, 'vars') or PyNcIs(i, 'globals') or PyNcIs(i, 'locals')) or (Tokens[i - 1].Kind <> tkIn) or
       (Tokens[i + 1].Kind <> tkLParen) or (Tokens[i + 2].Kind <> tkRParen) or (Tokens[i + 3].Kind = tkDot) then Continue;
    if PySubOuter(i, lo) >= 0 then Continue;
    z := i - 2;
    if Tokens[z].Kind = tkNot then Dec(z);
    if (Tokens[z].Kind <> tkString) or not (Tokens[z - 1].Kind in [tkIf, tkLParen, tkComma, tkAssign, tkAnd, tkOr, tkNot]) then Continue;
    nm := PyLexTokText(z);
    if nm = '' then Continue;
    known := True;
    there := False;
    k := lo;
    while k < PyNcLineOf(i) do
    begin
      if PyNcLineStart(k, lo) and (PySubOuter(k, lo) < 0) then
        if PyNcIs(k, 'from') then
        begin
          r := k + 1; level := 0; path := '';
          while Tokens[r].Kind = tkDot do begin Inc(level); Inc(r); end;
          while Tokens[r].Kind in [tkIdent, tkDot] do
          begin
            if Tokens[r].Kind = tkDot then path := path + '/' else path := path + PyLexTokText(r);
            Inc(r);
          end;
          if (Tokens[r].Kind = tkUses) and (Tokens[r + 1].Kind = tkStar) then
          begin
            r := -1;
            if PySubFindModule(path, level) and PyMvOwn and not PyMvPas then r := PySubStarBrings(nm);
            if r < 0 then known := False
            else if r = 1 then
              if PySubTopLevelLine(k, lo) then there := True else known := False;
          end
          else
            for r := r + 1 to PySubLineEnd(k) - 1 do
              if PyNcIs(r, nm) and not PyNcIs(r + 1, 'as') then
                if PySubTopLevelLine(k, lo) then there := True else known := False;
        end
        else if (((Tokens[k].Kind in [tkFunction, tkClass]) and PyNcIs(k + 1, nm)) or
                 (PyNcIs(k, nm) and (Tokens[k + 1].Kind = tkAssign))) and PySubTopLevelLine(k, lo) then there := True
        else if PyNcIs(k, 'del') and PyNcIs(k + 1, nm) then
        begin
          known := (Tokens[k + 2].Kind = tkNewline) and PySubTopLevelLine(k, lo);
          there := False;
        end
        else
          { bound some other way, perhaps }
          for r := k to PySubLineEnd(k) - 1 do
            if PyNcIs(r, nm) and (Tokens[r - 1].Kind <> tkDot) then known := False;
      Inc(k);
    end;
    if not (known or there) then Continue;
    PyTbInit(b);
    if there = (Tokens[i - 2].Kind <> tkNot) then PyTbAdd(b, tkTrue, 'True', Tokens[i].Line)
    else PyTbAdd(b, tkFalse, 'False', Tokens[i].Line);
    RemoveTokens(z, i + 3 - z);
    PyTbInsert(z, b);
    i := z;
  end;
end;

{ `[v for v in vars().values() if isinstance(v, Rule)]` at the top of a module,
  or globals(), locals(), items(): a list of what the module has assigned there so
  far, with the names of its own modules' imports. A name that only a branch or a
  loop binds is not known to be there: then the call stays (and is refused). }
procedure PySubTopValues(lo: Integer);
var i, k, z, q, level, line: Integer; seen, vars, path, txt, nm: AnsiString; items, ok: Boolean; b: TPyTokBuf;

  procedure Take(const nm: AnsiString);
  begin
    if (nm <> '') and (Pos(':' + nm + ':', seen) = 0) then seen := seen + nm + ':';
  end;

begin
  i := lo;
  while i < TokCount - 9 do
  begin
    Inc(i);
    if not (PyNcIs(i, 'vars') or PyNcIs(i, 'globals') or PyNcIs(i, 'locals')) or (Tokens[i - 1].Kind <> tkIn) or
       (Tokens[i + 1].Kind <> tkLParen) or (Tokens[i + 2].Kind <> tkRParen) or (Tokens[i + 3].Kind <> tkDot) or
       not (PyNcIs(i + 4, 'values') or PyNcIs(i + 4, 'items')) or (Tokens[i + 5].Kind <> tkLParen) or
       (Tokens[i + 6].Kind <> tkRParen) or (Tokens[i + 7].Kind <> tkIf) or not PyNcIs(i + 8, 'isinstance') then Continue;
    if (PySubOuter(i, lo) >= 0) or PyNcIs(i + 12, 'type') then Continue;
    items := PyNcIs(i + 4, 'items');
    line := Tokens[i].Line;
    seen := ':';
    ok := True;
    for q := 0 to 1 do       { what is bound for certain, then the rest }
    begin
      k := lo;
      while k < PyNcLineOf(i) do
      begin
        if PyNcLineStart(k, lo) and (PySubOuter(k, lo) < 0) then
        begin
          if PyNcIs(k, 'from') and (q = 0) then
          begin
            z := k + 1; level := 0; path := '';
            while Tokens[z].Kind = tkDot do begin Inc(level); Inc(z); end;
            while Tokens[z].Kind in [tkIdent, tkDot] do
            begin
              if Tokens[z].Kind = tkDot then path := path + '/' else path := path + PyLexTokText(z);
              Inc(z);
            end;
            if (path <> '') and (Tokens[z].Kind = tkUses) then
              if PySubFindModule(path, level) and PyMvOwn and not PyMvPas then
              begin
                PySubModuleNames(vars);
                if Tokens[z + 1].Kind = tkStar then
                begin
                  while Length(vars) > 1 do
                  begin
                    Delete(vars, 1, 1);
                    nm := Copy(vars, 1, Pos(':', vars) - 1);
                    Delete(vars, 1, Length(nm));
                    if (nm <> '') and (nm[1] <> '_') then Take(nm);
                  end;
                end
                else
                  for z := z + 1 to PySubLineEnd(k) - 1 do
                    if (Tokens[z].Kind = tkIdent) and (Pos(':' + PyLexTokText(z) + ':', vars) > 0) then
                      if PyNcIs(z + 1, 'as') then Take(PyLexTokText(z + 2))
                      else if not PyNcIs(z - 1, 'as') then Take(PyLexTokText(z));
              end;
          end
          else if PySubIsFor(k) then
          begin
            if q = 1 then
            begin
              z := k + 1;
              while not (Tokens[z].Kind in [tkIn, tkNewline, tkEOF]) do
              begin
                if (Tokens[z].Kind = tkIdent) and (Pos(':' + PyLexTokText(z) + ':', seen) = 0) then ok := False;
                Inc(z);
              end;
            end;
          end
          else if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind in [tkAssign, tkColon, tkComma]) and
                  not ((Tokens[k + 1].Kind = tkColon) and (Tokens[k + 2].Kind = tkNewline)) then
          begin
            z := k;
            while (Tokens[z].Kind = tkIdent) and (Tokens[z + 1].Kind = tkComma) do z := z + 2;
            path := PyLexTokText(k);
            if Tokens[k + 1].Kind = tkColon then
            begin
              z := k;
              while not (Tokens[z].Kind in [tkAssign, tkNewline, tkEOF]) do Inc(z);
              if Tokens[z].Kind <> tkAssign then path := '';
              z := k;
            end
            else if (Tokens[z].Kind <> tkIdent) or (Tokens[z + 1].Kind <> tkAssign) then path := '';
            if path <> '' then
            begin
              level := k;
              while level <= z do
              begin
                nm := PyLexTokText(level);
                if q = 0 then begin if PySubTopLevelLine(k, lo) then Take(nm); end
                else if Pos(':' + nm + ':', seen) = 0 then ok := False;
                level := level + 2;
              end;
            end;
          end;
        end;
        Inc(k);
      end;
    end;
    for k := lo + 1 to i do
      if PyNcIs(k, 'del') and PyNcLineStart(k, lo) and (PySubOuter(k, lo) < 0) and (Tokens[k + 2].Kind = tkNewline) then
      begin
        nm := PyLexTokText(k + 1);
        q := Pos(':' + nm + ':', seen);
        if q > 0 then
          if PySubTopLevelLine(k, lo) then Delete(seen, q, Length(nm) + 1) else ok := False;
      end;
    if not ok then Continue;
    txt := '[';
    Delete(seen, 1, 1);
    while seen <> '' do
    begin
      nm := Copy(seen, 1, Pos(':', seen) - 1);
      Delete(seen, 1, Length(nm) + 1);
      if items then txt := txt + '("' + nm + '", ' + nm + '), ' else txt := txt + nm + ', ';
    end;
    PySubSnippet(txt + ']' + #10, line, b);
    while (b.N > 0) and (b.T[b.N - 1].Kind in [tkNewline, tkEOF]) do Dec(b.N);
    RemoveTokens(i, 7);
    PyTbInsert(i, b);
  end;
end;

{ `for m in (json, pickle)`, `backend = numpy`, `run(settings)`: the name of an
  imported module where a value is wanted is an object with the module's names,
  one for each module in a file:

    import json as _pxxmi_json
    class _pxxmc_json:
        def __getattr__(self, n):
            if n == "dumps": return _pxxmi_json.dumps
            raise AttributeError(..)
    _pxxmo_json = _pxxmc_json() }
procedure PySubModValues(lo: Integer);
var
  i, j, k, d, at, line, level, stop, count, spot, moved: Integer;
  nm, m, sub, how, names, vars, w, t, sets, said, full: AnsiString;
  isFrom, any, computed, ok, again: Boolean;
  b: TPyTokBuf;

  { Is token k in the def d, or in one inside it? }
  function Within(k: Integer): Boolean;
  begin
    Result := d < 0;
    while not Result and (k > d) do
    begin
      k := PySubOuter(k, lo);
      Result := k = d;
    end;
  end;

  { Is token k the module `nm` as a value? }
  function Used(k: Integer): Boolean;
  var s, j: Integer;
  begin
    Result := False;
    if not PyNcIs(k, nm) or not Within(k) or (Tokens[k + 1].Kind in [tkAssign, tkString]) then Exit;
    if (Tokens[k + 1].Kind = tkDot) and not PyNcIs(k + 2, '__name__') and not PyNcIs(k + 2, '__dict__') then Exit;
    if (Tokens[k - 1].Kind in [tkDot, tkUses, tkFunction, tkClass]) or PyNcIs(k - 1, 'as') or PyNcIs(k - 1, 'global') or
       PyNcIs(k - 1, 'nonlocal') or PyNcIs(k - 1, 'import') or PyNcIs(k - 1, 'del') then Exit;
    s := PyNcLineOf(k);
    if (Tokens[s].Kind = tkUses) or PyNcIs(s, 'from') or PyNcIs(s, 'global') or ((s = k) and not (Tokens[k + 1].Kind in [tkNewline, tkDot])) then Exit;
    { a parameter of a def }
    if (Tokens[s].Kind = tkFunction) and (Tokens[k - 1].Kind in [tkLParen, tkComma, tkStar, tkPow]) then
    begin
      j := s + 2;
      while (j < k) and (Tokens[j].Kind <> tkAssign) do Inc(j);
      while (j > s) and (j < k) and not (Tokens[j].Kind in [tkLParen, tkLBrack, tkComma]) do Inc(j);
      if (j >= k) or (Tokens[j].Kind = tkComma) then Exit;
    end;
    { a comprehension or a lambda with a variable of the name }
    while not (Tokens[s].Kind in [tkNewline, tkEOF]) do
    begin
      if PyNcIs(s, 'for') and PyNcIs(s + 1, nm) then Exit;
      if PyNcIs(s, 'lambda') then
        while not (Tokens[s].Kind in [tkColon, tkNewline, tkEOF]) do
        begin
          if PyNcIs(s, nm) and (Tokens[s - 1].Kind <> tkAssign) then Exit;
          Inc(s);
        end;
      if not (Tokens[s].Kind in [tkNewline, tkEOF]) then Inc(s);
    end;
    { the compiler answers these itself }
    if (Tokens[k - 1].Kind = tkLParen) and (Tokens[k + 1].Kind = tkComma) and (Tokens[k + 2].Kind = tkString) and
       (Tokens[k + 3].Kind in [tkRParen, tkComma]) and
       (PyNcIs(k - 2, 'getattr') or PyNcIs(k - 2, 'hasattr')) then Exit;
    s := PySubDefOf(k, lo);
    if (s >= 0) and (s <> d) then
      if PySubBoundIn(k, s, nm) or (PyNcEnd(s) > 0) and PySubDefOwn(s, PyNcEnd(s), nm) then Exit;
    Result := True;
  end;

  { Does another import of the same scope, not in a `try`, give nm another module? }
  function Rebound(imp, a, z: Integer): Boolean;
  var x, y, o: Integer; how2: AnsiString;
  begin
    Result := False;
    for x := lo + 1 to TokCount - 3 do
      if PyNcIs(x, nm) and ((x < a) or (x > z)) and (PySubDefOf(x, lo) = d) then
      begin
        y := PyNcLineOf(x);
        if (y = PyNcLineOf(imp)) or not ((Tokens[y].Kind = tkUses) or PyNcIs(y, 'from')) then Continue;
        if not (PyNcIs(x - 1, 'as') or (Tokens[x - 1].Kind in [tkUses, tkComma, tkLParen])) or PyNcIs(x + 1, 'as') or (Tokens[x + 1].Kind = tkDot) then Continue;
        how2 := '';
        if PyNcIs(x - 1, 'as') then how2 := PyLexTokText(x - 2) else how2 := nm;
        if how2 = PyLexTokText(z) then Continue;
        if PyNcIs(z - 1, 'as') and (how2 = PyLexTokText(z - 2)) then Continue;
        o := PySubOuter(y, lo);
        if (o >= 0) and ((Tokens[o].Kind in [tkTry, tkExcept]) or PyNcIs(o, 'except') or PyNcIs(o, 'try')) then Continue;
        { `else:` of a try: an import decided which arm there is }
        if (o > lo) and (Tokens[o].Kind = tkElse) and (Tokens[o - 1].Kind = tkDedent) and
           (Tokens[PySubOuter(o - 1, lo)].Kind in [tkTry, tkExcept]) then Continue;
        Result := True;
      end;
  end;

  { tokens a..z are the name in the import statement at imp }
  procedure One(imp, a, z: Integer);
  var x, q, at, mainEnd, first: Integer; names, vars, id, key, entries: AnsiString; many, alone, dict, old: Boolean;
  begin
    d := PySubDefOf(imp, lo);
    key := ':' + nm + '@:';
    if d >= 0 then key := ':' + nm + '@' + AIntToStr(Tokens[d].Line) + ':';
    many := (Pos('+' + key, said) > 0) or Rebound(imp, a, z);
    if not many and (Pos(key, said) > 0) then Exit;
    any := many;
    { `from datetime import datetime` above `import datetime`: that until here }
    first := lo;
    if (d < 0) and not many then
      for x := lo + 1 to imp - 1 do
        if PyNcIs(x, nm) and not PyNcIs(x + 1, 'as') and (PyNcIs(x - 1, 'as') or (Tokens[x - 1].Kind in [tkUses, tkComma, tkLParen])) and
           PyNcIs(PyNcLineOf(x), 'from') and (PySubOuter(x, lo) < 0) then first := imp;
    for x := first + 1 to TokCount - 2 do
      if PyNcIs(x, nm) then
      begin
        if many then Break;
        { bound to something else as well }
        if (Tokens[x + 1].Kind = tkAssign) and PyNcLineStart(x, lo) or (Tokens[x - 1].Kind in [tkFunction, tkClass]) or
           PySubIsFor(x - 1) and PyNcLineStart(x - 1, lo) then
        begin
          q := PySubDefOf(x, lo);
          if (q >= 0) and (q <> d) then
          begin
            if not PySubBoundIn(x, q, nm) then Exit;
          end
          else if not PySubInClassBody(x, lo) then Exit;
        end;
        if Used(x) then
        begin
          any := True;
          { `from glob import glob` too: a module is not called }
          if Tokens[x + 1].Kind = tkLParen then Exit;
        end;
      end;
    if not any then Exit;
    { a name of the package's own __init__ }
    if isFrom then
    begin
      q := Length(sub);
      while (q > 0) and (sub[q] <> '/') do Dec(q);
      names := '__init__';
      if q > 1 then names := Copy(sub, 1, q - 1);
      if PySubFindModule(names, level) then
      begin
        id := Copy(sub, q + 1, Length(sub));
        { `from .normalize import normalize`: the function }
        if (Pos(':' + id + ':', PySubModuleNames(vars)) > 0) or (PySubBroughtBy(PyMvText, id, vars) <> '') then Exit;
      end;
    end;
    if not PySubFindModule(sub, level) then Exit;
    if many then key := '+' + key;
    said := said + key;
    Inc(count);
    id := nm + AIntToStr(count);
    { one object for a module, whatever it is called }
    key := '|' + m + '=';
    x := Pos(key, said);
    old := x > 0;
    if old then
    begin
      id := Copy(said, x + Length(key), Length(said));
      id := Copy(id, 1, Pos('|', id) - 1);
    end
    else said := said + key + id + '|';
    if PyMvText[1] = ':' then
    begin
      names := PyMvText;       { a module of the compiler: its names }
      vars := ':';
      PyMvPas := True;
    end
    else
    begin
      names := PySubModuleNames(vars);
      { what a package has from its modules }
      if not PyMvPas and (PySubBroughtBy(PyMvText, '', key) = '') and (key <> ':') then
        names := names + Copy(key, 2, Length(key));
    end;
    computed := False;
    dict := False;
    for x := lo + 1 to TokCount - 3 do
    begin
      if (PyNcIs(x, 'getattr') or PyNcIs(x, 'hasattr')) and (Tokens[x + 1].Kind = tkLParen) then computed := True;
      if (PyNcIs(x, 'dir') or PyNcIs(x, 'vars')) and (Tokens[x + 1].Kind = tkLParen) or PyNcIs(x, '__dict__') then dict := True;
    end;
    dict := dict and (not PyMvPas or (m = 'math'));
    computed := computed or dict;
    entries := '';
    { the pairs `if n == "x": return M.x` }
    t := '';
    sets := '';
    q := 2;
    while q <= Length(names) do
    begin
      x := q;
      while names[x] <> ':' do Inc(x);
      w := Copy(names, q, x - q);
      q := x + 1;
      ok := (computed and (not PyMvPas or (m = 'math')) and (w[1] <> '_')) or
            { a package's module that is handed on: who asks is in another file }
            (PyMvOwn and (lo > 0) and (w[1] <> '_'));
      { the main program's words first, which is lexed before its modules }
      if not ok and (lo > 0) and not PyMvPas then
      begin
        if not PyPyRangeAt(0, x, mainEnd) then begin x := 0; mainEnd := 0; end;
        while (x < mainEnd) and not ok do
        begin
          if (Tokens[x].SLen = Length(w)) and (Tokens[x].Kind = tkIdent) then
            if (Tokens[x + 1].Kind <> tkAssign) and (PyLexTokText(x) = w) then ok := True;
          Inc(x);
        end;
      end;
      for x := lo + 1 to TokCount - 2 do
        if Tokens[x].SLen = Length(w) then
          if ((Tokens[x].Kind = tkIdent) and (Tokens[x - 1].Kind = tkDot) or (Tokens[x].Kind = tkString)) and
             ((PyLexTokText(x) = w) or PyMvPas and (LowerCase(PyLexTokText(x)) = LowerCase(w))) then
          begin
            w := PyLexTokText(x);
            ok := True;
            if ((Tokens[x + 1].Kind in [tkAssign, tkPlusEq, tkMinusEq]) and (Tokens[x].Kind = tkIdent) or
                (Tokens[x].Kind = tkString) and PyNcIs(x - 4, 'setattr')) and (Pos(':' + w + ':', vars) > 0) and
               (not PyNcIs(x - 2, nm) or (Tokens[x].Kind = tkString)) and not PyNcIs(x - 2, 'self') and (Pos('"' + w + '"', sets) = 0) then
              sets := sets + '        if n == "' + w + '":' + #10 + '            _pxxmi_' + id + '.' + w + ' = v' + #10 + '            return' + #10;
          end;
      if ok and (w = 'path') and (m = 'os') then
      begin
        again := True;           { to come past the import in it }
        t := t + '        if n == "path":' + #10 + '            import os.path as _pxxmi_osp' + #10 + '            return _pxxmi_osp' + #10;
      end
      else if ok then t := t + '        if n == "' + w + '": return _pxxmi_' + id + '.' + w + #10;
      if ok and dict then
      begin
        if entries <> '' then entries := entries + ', ';
        entries := entries + '"' + w + '": _pxxmi_' + id + '.' + w;
      end;
    end;
    names := '';
    if dict then
    begin
      names := '    def __dir__(self): return list(self._pxxmd())' + #10 +
               '    def _pxxmd(self): return {"__name__": "' + m + '", ' + entries + '}' + #10;
      entries := '        if n == "__dict__": return self._pxxmd()' + #10;
    end;
    t := how + ' as _pxxmi_' + id + #10 +
         'class _pxxmc_' + id + ':' + #10 + names +
         '    def __getattr__(self, n):' + #10 +
         '        if n == "__name__": return "' + m + '"' + #10 + t + entries +
         '        raise AttributeError("module ''' + m + ''' has no attribute ''" + n + "''")' + #10;
    if sets <> '' then
      t := t + '    def __setattr__(self, n, v):' + #10 + sets +
           '        raise AttributeError("module ''' + m + ''' has no attribute ''" + n + "''")' + #10;
    t := t + '    def __repr__(self): return "<module ''' + m + '''>"' + #10 +
         '_pxxmo_' + id + ' = _pxxmc_' + id + '()' + #10;
    if first > lo then first := imp;     { lines went in above it }
    if not many then
      for x := first + 1 to TokCount - 2 do
        if PyNcIs(x, nm) then
          if Used(x) then
          begin
            PyNcSetName(x, '_pxxmo_' + id);
            { vars(m) is m.__dict__ }
            if PyNcIs(x - 2, 'vars') and (Tokens[x - 1].Kind = tkLParen) and (Tokens[x + 1].Kind = tkRParen) then
            begin
              Tokens[x + 1].Kind := tkDot;
              PyTbInit(b);
              PyTbAdd(b, tkIdent, '_pxxmd', line);
              PyTbAdd(b, tkLParen, '', line);
              PyTbAdd(b, tkRParen, '', line);
              PyTbInsert(x + 2, b);
              RemoveTokens(x - 2, 2);
            end
            else if PyNcIs(x + 2, '__dict__') and (Tokens[x + 1].Kind = tkDot) then
            begin
              PyNcSetName(x + 2, '_pxxmd');
              PyTbInit(b);
              PyTbAdd(b, tkLParen, '', line);
              PyTbAdd(b, tkRParen, '', line);
              PyTbInsert(x + 3, b);
            end;
          end;
    { in front of the statement at the top of the module that has the import,
      and of what an earlier name of the line put there }
    at := PyNcLineOf(imp);
    if spot >= 0 then at := spot;
    while PySubOuter(at, lo) >= 0 do at := PySubOuter(at, lo);
    while (at > lo) and ((Tokens[at].Kind in [tkElse, tkExcept, tkFinally]) or PyNcIs(at, 'elif') or PyNcIs(at, 'except') or PyNcIs(at, 'finally')) do
    begin
      Dec(at);
      while (at > lo) and not (PyNcLineStart(at, lo) and not (Tokens[at].Kind in [tkIndent, tkDedent, tkNewline]) and (PySubOuter(at, lo) < 0)) do Dec(at);
    end;
    while (at > lo + 1) and (Tokens[PyNcLineOf(at - 1)].Kind = tkAt) and (PyNcLineOf(at - 1) < at) do at := PyNcLineOf(at - 1);
    { bound more than once: a variable. The line keeps its other names }
    if many then
    begin
      alone := (Tokens[z + 1].Kind in [tkNewline, tkSemicolon]) and (a = imp + 1);
      PyTbInit(b);
      if alone or isFrom then
      begin
        x := z;
        while not (Tokens[x + 1].Kind in [tkNewline, tkSemicolon, tkEOF]) do Inc(x);
        PyTbAdd(b, tkIdent, nm, line);
        PyTbAdd(b, tkAssign, '', line);
        PyTbAdd(b, tkIdent, '_pxxmo_' + id, line);
        if alone or (Tokens[a - 1].Kind = tkUses) and (x = z) then
        begin
          RemoveTokens(imp, x - imp + 1);
          PyTbInsert(imp, b);
        end
        else Exit;
      end
      else Exit;
    end;
    PySubSnippet(t, line, b);
    if old then begin if many then moved := 1; Exit; end;
    moved := TokCount;
    PyTbInsert(at, b);
    moved := TokCount - moved;
    spot := at;
  end;

begin
  said := '';
  count := 0;
  i := lo;
  while i < TokCount - 2 do
  begin
    isFrom := PyNcIs(i, 'from');
    if (isFrom or (Tokens[i].Kind = tkUses)) and ((i = lo) or PyNcLineStart(i, lo)) then
    begin
      line := Tokens[i].Line;
      j := i + 1;
      level := 0;
      sub := '';
      if isFrom then
      begin
        while Tokens[j].Kind = tkDot do begin Inc(level); Inc(j); end;
        while (Tokens[j].Kind in [tkIdent, tkDot]) do
        begin
          if Tokens[j].Kind = tkDot then sub := sub + '/' else sub := sub + PyLexTokText(j);
          Inc(j);
        end;
        if Tokens[j].Kind <> tkUses then begin Inc(i); Continue; end;
        Inc(j);
        if Tokens[j].Kind = tkLParen then Inc(j);
      end;
      vars := sub;                 { the package, of a `from` }
      stop := i;
      spot := -1;
      again := False;
      k := j;
      while Tokens[k].Kind in [tkIdent, tkDot, tkComma] do Inc(k);
      { every name of the line, last first: what is put in stands behind it }
      j := k - 1;
      while (j > stop) and (Tokens[j].Kind in [tkIdent, tkDot, tkComma]) do
      begin
        at := j;
        while Tokens[at - 1].Kind in [tkIdent, tkDot] do Dec(at);
        { at..j is `a.b as c` }
        if Tokens[at].Kind = tkIdent then
        begin
          sub := '';
          m := '';
          k := at;
          while (k <= j) and not PyNcIs(k, 'as') do
          begin
            if Tokens[k].Kind = tkDot then begin sub := sub + '/'; m := m + '.'; end
            else begin sub := sub + PyLexTokText(k); m := m + PyLexTokText(k); end;
            Inc(k);
          end;
          nm := '';
          if k < j then nm := PyLexTokText(j)
          else if Pos('.', m) = 0 then nm := m;
          how := 'import ' + m;
          names := vars;
          if isFrom then
          begin
            how := '';
            for k := 1 to level do how := how + '.';
            for k := 1 to Length(vars) do if vars[k] = '/' then how := how + '.' else how := how + vars[k];
            how := 'from ' + how + ' import ' + m;
            full := '';
            if level > 0 then
            begin
              full := PyRelativeDir(CurUnitDir, level);
              full := Copy(full, 1, Length(full) - 1);
              k := Length(full);
              while (k > 0) and (full[k] <> '/') do Dec(k);
              full := Copy(full, k + 1, Length(full)) + '.';
            end;
            for k := 1 to Length(vars) do if vars[k] = '/' then full := full + '.' else full := full + vars[k];
            if vars <> '' then begin full := full + '.'; sub := vars + '/' + sub; end;
            m := full + m;
          end;
          moved := 0;
          if nm <> '' then One(i, at, j);
          Inc(i, moved);
          Inc(at, moved);
          Inc(stop, moved);
          if (moved > 0) and not PyNcIs(i, 'from') and (Tokens[i].Kind <> tkUses) then Break;
          vars := names;
        end;
        j := at - 1;
        if Tokens[j].Kind = tkComma then Dec(j) else Break;
      end;
      if again then i := spot;
    end;
    Inc(i);
  end;
end;

{ --- several bases and super() -------------------------------------------

  The object model has one parent. `class E(B, C)` whose classes call super(),
  or that share a base, is written out along Python's order (C3): from the last
  class of the order to the first, each class whose next one is not the parent
  it was written with is copied, `class _pxxmi_B__of__E(C)`, and E gets the last of
  those for its base. So every super() reaches the next class of the order, and
  each class is there once. That an E is a B is a row in UClsFlatOwner
  (PyParseClass knows the name of the copy), its __mro__ is pylib's. A copy has
  the class attributes of its own that a flattened base has as well.

  Left alone: classes that need none of this (their extra bases are flattened),
  a class of another module anywhere but at the end of the order, one with a
  decorator but @dataclass, and enums. }

{ `:A:B:`: the first name of it, and the rest }
function PyMroHead(const s: AnsiString): AnsiString;
begin
  Result := Copy(s, 2, Length(s) - 1);
  Result := Copy(Result, 1, Pos(':', Result) - 1);
end;

function PyMroTail(const s: AnsiString): AnsiString;
begin
  Result := Copy(s, Length(PyMroHead(s)) + 2, Length(s));
end;

{ C3: the merge of the lists in seq[0..n-1]; '' when there is no order }
function PyMroMerge(var seq: array of AnsiString; n: Integer): AnsiString;
var i, j: Integer; h: AnsiString; found, left: Boolean;
begin
  Result := ':';
  repeat
    left := False;
    found := False;
    i := 0;
    while (i < n) and not found do
    begin
      if Length(seq[i]) > 1 then
      begin
        left := True;
        h := PyMroHead(seq[i]);
        found := True;
        for j := 0 to n - 1 do
          if Length(seq[j]) > 1 then
            if Pos(':' + h + ':', PyMroTail(seq[j])) > 0 then found := False;
      end;
      Inc(i);
    end;
    if found then
    begin
      Result := Result + h + ':';
      for j := 0 to n - 1 do
        if Length(seq[j]) > 1 then
          if PyMroHead(seq[j]) = h then seq[j] := PyMroTail(seq[j]);
    end
    else if left then begin Result := ''; Exit; end;
  until not left;
end;

{ The bases `class nm(..)` names at the top of the source text t, `:A:B:`; what
  is no class of the order (Generic, ABC, object) is left out. False: no such class. }
function PySubBasesIn(const t, nm: AnsiString; var bases: AnsiString): Boolean;
var p, q, d: Integer; w: AnsiString; key: Boolean;
begin
  Result := False;
  { one in the arm of an `if` }
  if (Pos(#10 + 'class ' + nm, #10 + t) = 0) then
  begin
    p := Pos(#10 + '    class ' + nm, t);
    if p > 0 then begin Result := PySubBasesIn(Copy(t, p + 5, Length(t)), nm, bases); Exit; end;
  end;
  bases := ':';
  p := 1;
  while p <= Length(t) do
  begin
    if (t[p] = 'c') and (Copy(t, p, 6 + Length(nm)) = 'class ' + nm) then
    begin
      q := p + 6 + Length(nm);
      if (q <= Length(t)) and (t[q] in ['(', ':', '[']) then
      begin
        Result := True;
        if t[q] = '[' then
          while (q < Length(t)) and not (t[q] in ['(', ':', #10]) do Inc(q);
        if t[q] <> '(' then Exit;
        d := 0;
        w := '';
        key := False;
        while q <= Length(t) do
        begin
          if (d = 1) and (t[q] in ['a'..'z', 'A'..'Z', '0'..'9', '_']) then w := w + t[q]
          else if (d = 1) and (t[q] = '.') then w := ''
          else if (d = 1) and (t[q] = '=') then key := True;
          if (d = 1) and (t[q] in [',', ')']) then
          begin
            if (w <> '') and not key and (w <> 'ABC') and (w <> 'Generic') and (w <> 'Protocol') and (w <> 'object') then
              bases := bases + w + ':';
            w := '';
            key := False;
          end;
          if t[q] in ['(', '['] then Inc(d)
          else if t[q] in [')', ']'] then
          begin
            Dec(d);
            if d = 0 then Exit;
          end;
          Inc(q);
        end;
        Exit;
      end;
    end;
    while (p <= Length(t)) and (t[p] <> #10) do Inc(p);
    Inc(p);
  end;
end;

var
  PyExtN: Integer = 0;               { the classes PySubExtOrder came past, with their orders }
  PyExtNm, PyExtMro, PyExtPath: array[0..63] of AnsiString;
  PyExtLevel: array[0..63] of Integer;
  PyMroAgain: Boolean = False;
  PyMroLeft: AnsiString;             { classes that stay as they are: a copy could not be made }
  PyMroPlan: Boolean = False;        { PySubMro only looks for imported classes to copy in }

{ The order of the class nm of the module `path`, `:nm:A:B:`. A base that no
  source tells of ends it. '' when there is no order. }
function PySubExtOrder(const nm, path: AnsiString; level, depth: Integer): AnsiString;
var t, bases, rest, h, sub, all, dir: AnsiString; seq: array[0..12] of AnsiString; n, k: Integer;
begin
  Result := ':' + nm + ':';
  if (depth > 12) or not PySubFindModule(path, level) or PyMvPas then Exit;
  t := PyMvText;
  dir := path;
  while (dir <> '') and (dir[Length(dir)] <> '/') do Delete(dir, Length(dir), 1);
  if not PySubBasesIn(t, nm, bases) then
  begin
    sub := PySubBroughtBy(t, nm, all);
    if sub = '' then Exit;
    for k := 1 to Length(sub) do if sub[k] = '.' then sub[k] := '/';
    { a package hands it on, or a module beside it }
    if PySubFindModule(path + '/' + sub, level) then Result := PySubExtOrder(nm, path + '/' + sub, level, depth + 1)
    else Result := PySubExtOrder(nm, dir + sub, level, depth + 1);
    Exit;
  end;
  n := 0;
  rest := bases;
  while (Length(rest) > 1) and (n < 12) do
  begin
    h := PyMroHead(rest);
    rest := PyMroTail(rest);
    sub := '';
    if not PySubBasesIn(t, h, all) then
    begin
      sub := PySubBroughtBy(t, h, all);
      for k := 1 to Length(sub) do if sub[k] = '.' then sub[k] := '/';
      if sub = '' then seq[n] := ':' + h + ':'
      else if (path <> '') and PySubFindModule(path + '/' + sub, level) then seq[n] := PySubExtOrder(h, path + '/' + sub, level, depth + 1)
      else seq[n] := PySubExtOrder(h, dir + sub, level, depth + 1);
    end
    else seq[n] := PySubExtOrder(h, path, level, depth + 1);
    if seq[n] = '' then begin Result := ''; Exit; end;
    Inc(n);
  end;
  seq[n] := bases;
  rest := PyMroMerge(seq, n + 1);
  if rest = '' then begin Result := ''; Exit; end;
  Result := ':' + nm + rest;
  if PyExtN <= High(PyExtNm) then
  begin
    PyExtNm[PyExtN] := nm;
    PyExtMro[PyExtN] := Result;
    PyExtPath[PyExtN] := path;
    PyExtLevel[PyExtN] := level;
    Inc(PyExtN);
  end;
end;

{ --- a class of another module, copied in --------------------------------- }

function PyMixText(const m: TPyTokBuf; i: Integer): AnsiString;
var k: Integer;
begin
  Result := '';
  if (i < 0) or (i >= m.N) then Exit;
  for k := 0 to m.T[i].SLen - 1 do AppendChar(Result, TokChars[m.T[i].SOffset + k]);
end;

{ The module `path` of `level` dots as this file's import writes it }
function PyMixFrom(const path: AnsiString; level: Integer): AnsiString;
var i: Integer;
begin
  Result := '';
  for i := 1 to level do Result := Result + '.';
  for i := 1 to Length(path) do
    if path[i] = '/' then Result := Result + '.' else Result := Result + path[i];
end;

{ How the file binds nm at its top: 0 not, 1 `from m import nm`, 2 otherwise }
function PyMixBinds(const nm, m: AnsiString; lo: Integer): Integer;
var k, z: Integer; w: AnsiString;
begin
  Result := 0;
  for k := lo + 1 to TokCount - 2 do
    if PyNcIs(k, nm) and (Tokens[k - 1].Kind <> tkDot) then
    begin
      if PySubDefOf(k, lo) >= 0 then
      begin
        if (Tokens[k - 1].Kind <> tkFunction) or (PySubOuter(k - 1, lo) >= 0) then Continue;
      end;
      if PySubInClassBody(k, lo) then Continue;
      z := PyNcLineOf(k);
      if PyNcIs(z, 'from') then
      begin
        if PyNcIs(k + 1, 'as') then Continue;
        w := '';
        Inc(z);
        while (Tokens[z].Kind in [tkIdent, tkDot]) and (z < k) do
        begin
          if Tokens[z].Kind = tkDot then w := w + '.' else w := w + PyLexTokText(z);
          Inc(z);
        end;
        if (w = m) and not PyNcIs(k - 1, 'as') then begin if Result = 0 then Result := 1; end else Result := 2;
      end
      else if Tokens[z].Kind = tkUses then
      begin
        if (m = '') and not PyNcIs(k - 1, 'as') then begin if Result = 0 then Result := 1; end else Result := 2;
      end
      else if (Tokens[k - 1].Kind in [tkFunction, tkClass]) or (Tokens[k + 1].Kind = tkAssign) and PyNcLineStart(k, lo) or
              PyNcIs(k - 1, 'for') then Result := 2;
    end;
end;

{ In front of `at`: the class cls of the module `path` as `_pxxmx_cls`, with
  the imports it needs. want: the classes that are copied as well. False, and
  nothing inserted, when it says what a copy cannot. }
function PyMixCopy(at, lo: Integer; const cls, path: AnsiString; level: Integer; const want: AnsiString): Boolean;
var m, b, im: TPyTokBuf; i, k, d, a, z, line, cnt, how, p, q, h: Integer; md, w, imports, done, spec, al, vars: AnsiString;
    isVar, deco: Boolean;

  { `.api` in the module `path`, as this file writes that module; '' unknown }
  function FromHere(const t: AnsiString): AnsiString;
  var n, d: Integer; q: AnsiString;
  begin
    Result := '';
    n := 0;
    while (n < Length(t)) and (t[n + 1] = '.') do Inc(n);
    q := path;
    for d := 1 to n do
    begin
      if q = '' then Exit;
      while (q <> '') and (q[Length(q)] <> '/') do Delete(q, Length(q), 1);
      if q <> '' then Delete(q, Length(q), 1);
    end;
    if (q = '') and (level = 0) or (n = Length(t)) then Exit;
    if q <> '' then q := q + '/';
    Result := PyMixFrom(q + Copy(t, n + 1, Length(t)), level);
  end;

  { the statement at i of m binds w: its text as an import, or 'def', 'var' }
  function Bound(const w: AnsiString): AnsiString;
  var i, d, k: Integer; t, nm: AnsiString; st, plain: Boolean;
  begin
    Result := '';
    d := 0;
    st := True;
    i := 0;
    while i < m.N do
    begin
      if m.T[i].Kind = tkIndent then Inc(d)
      else if m.T[i].Kind = tkDedent then Dec(d);
      if st and (m.T[i].Kind = tkIdent) and (PyMixText(m, i) = 'from') or st and (m.T[i].Kind = tkUses) then
      begin
        plain := m.T[i].Kind = tkUses;
        t := '';
        k := i + 1;
        if not plain then
          while (k < m.N) and (m.T[k].Kind in [tkIdent, tkDot]) do
          begin
            if m.T[k].Kind = tkDot then t := t + '.' else t := t + PyMixText(m, k);
            Inc(k);
          end;
        while (k < m.N) and not (m.T[k].Kind in [tkNewline, tkSemicolon]) do
        begin
          if m.T[k].Kind = tkIdent then
          begin
            nm := PyMixText(m, k);
            while (k + 2 < m.N) and (m.T[k + 1].Kind = tkDot) do begin k := k + 2; nm := nm + '.' + PyMixText(m, k); end;
            al := nm;
            if (k + 2 < m.N) and (m.T[k + 1].Kind = tkIdent) and (PyMixText(m, k + 1) = 'as') then begin al := PyMixText(m, k + 2); k := k + 2; end;
            if al = w then
              if plain then
              begin
                if al = nm then Result := 'import ' + nm else Result := 'import ' + nm + ' as ' + al;
                Exit;
              end
              else if (t <> '') and (t[1] = '.') then
              begin
                Result := 'def';
                t := FromHere(t);
                if t <> '' then
                  if PyMixBinds(nm, t, lo) <= 1 then
                  begin
                    Result := 'from ' + t + ' import ' + nm;
                    if al <> nm then Result := Result + ' as ' + al;
                  end;
                Exit;
              end
              else
              begin
                Result := 'from ' + t + ' import ' + nm;
                if al <> nm then Result := Result + ' as ' + al;
                Exit;
              end
            else if plain and (Copy(nm, 1, Length(w) + 1) = w + '.') and (al = nm) then begin Result := 'import ' + nm; Exit; end;
          end;
          Inc(k);
        end;
        i := k;
      end
      else if (d = 0) and (m.T[i].Kind in [tkFunction, tkClass]) and (i + 1 < m.N) then
      begin
        if PyMixText(m, i + 1) = w then begin Result := 'def'; Exit; end;
      end
      else if (d = 0) and st and (m.T[i].Kind = tkIdent) and (i + 1 < m.N) and (m.T[i + 1].Kind in [tkAssign, tkColon, tkComma]) then
      begin
        if PyMixText(m, i) = w then begin Result := 'var'; Exit; end;
      end;
      st := (i < m.N) and (m.T[i].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon]);
      Inc(i);
    end;
  end;

begin
  Result := False;
  if not PySubFindModule(path, level) or PyMvPas or not PyMvOwn then Exit;
  line := Tokens[at].Line;
  w := Source;
  Source := PyMvText + #10;
  PyExpandFStrings;
  md := Source;
  Source := w;
  PySubSnippet(md, line, m);
  { the class }
  a := -1;
  d := 0;
  deco := False;
  for i := 0 to m.N - 3 do
  begin
    if m.T[i].Kind = tkIndent then Inc(d) else if m.T[i].Kind = tkDedent then Dec(d);
    if (d = 0) and (m.T[i].Kind = tkClass) and (PyMixText(m, i + 1) = cls) then a := i;
  end;
  if a < 0 then Exit;
  { a decorator: only `@dataclass` alone }
  if a > 1 then
    if m.T[a - 1].Kind = tkNewline then
    begin
      k := a - 2;
      while (k > 0) and not (m.T[k].Kind in [tkNewline, tkDedent]) do Dec(k);
      if (k >= 0) and (m.T[k].Kind in [tkNewline, tkDedent]) then Inc(k);
      if m.T[k].Kind = tkAt then
      begin
        if (k + 2 >= m.N) or (PyMixText(m, k + 1) <> 'dataclass') then Exit;
        a := k;
        deco := True;
      end;
    end;
  z := a;
  while m.T[z].Kind <> tkClass do Inc(z);
  while (z < m.N) and not (m.T[z].Kind = tkIndent) do
  begin
    { `class A: x = 1` }
    if (m.T[z].Kind = tkNewline) and (z + 1 < m.N) and (m.T[z + 1].Kind <> tkIndent) then Exit;
    Inc(z);
  end;
  d := 0;
  repeat
    if m.T[z].Kind = tkIndent then Inc(d) else if m.T[z].Kind = tkDedent then Dec(d);
    Inc(z);
  until (d = 0) or (z >= m.N);
  PyTbInit(b);
  for i := a to z - 1 do
  begin
    if (m.T[i].Kind = tkIdent) and (PyMixText(m, i) = 'global') then Exit;
    if (m.T[i].Kind = tkIdent) and (i > a) and (PyMixText(m, i) = 'from') and (m.T[i + 1].Kind = tkDot) then Exit;
    PyTbTok(b, m.T[i]);
  end;
  cnt := b.N;
  PyTbInsert(at, b);
  p := at;
  while Tokens[p].Kind <> tkClass do Inc(p);
  md := PyMixFrom(path, level);
  imports := '';
  done := ':';
  { the names of its module }
  h := p + 1;
  if Tokens[p + 2].Kind = tkLParen then h := PySubClose(p + 2);
  vars := '';
  i := at;
  while i < at + cnt do
  begin
    if (Tokens[i].Kind = tkIdent) and (i <> p + 1) and ((i = at) or (Tokens[i - 1].Kind <> tkDot)) and
       not (Tokens[i - 1].Kind in [tkFunction, tkClass]) and
       not ((Tokens[i + 1].Kind = tkAssign) and ((Tokens[i - 1].Kind in [tkLParen, tkComma]) or (i < h) or PyNcLineStart(i, lo) and (PySubDefOf(i, lo) < 0))) then
    begin
      w := PyLexTokText(i);
      if w = cls then
      begin
        if (Tokens[i - 1].Kind = tkLParen) and PyNcIs(i - 2, 'super') then begin PyNcSetName(i, '_pxxmx_' + w); Inc(i); Continue; end;
        spec := 'def';
      end
      else spec := Bound(w);
      if spec <> '' then
      begin
        { a name of the def's own }
        q := PySubDefOf(i, lo);
        if (q > p) and (i > h) then
          if PySubHasParam(q, w) or PySubDefOwn(q, PyNcEnd(q), w) then begin Inc(i); Continue; end;
        isVar := spec = 'var';
        if (i < h) and (i > p) and (Pos(':' + w + ':', want) > 0) then
        begin
          PyNcSetName(i, '_pxxmx_' + w);
          Inc(i);
          Continue;
        end;
        if isVar then
        begin
          vars := '_pxxmm_' + cls;
          PySubSnippet(vars + '.' + w + #10, line, im);
          im.N := 3;
          RemoveTokens(i, 1);
          PyTbInsert(i, im);
          cnt := cnt + 2;
          if i < h then h := h + 2;
          i := i + 3;
          Continue;
        end;
        if spec = 'def' then how := PyMixBinds(w, md, lo)
        else
        begin
          al := '';
          if Copy(spec, 1, 5) = 'from ' then al := Copy(spec, 6, Pos(' import ', spec) - 6);
          how := PyMixBinds(w, al, lo);
        end;
        if (how = 2) and ((spec <> 'def') or (i < h)) then
        begin
          RemoveTokens(at, cnt);
          Exit;
        end;
        if how = 2 then PyNcSetName(i, '_pxxmg_' + w);
        if (how <> 1) and (Pos(':' + w + ':', done) = 0) then
        begin
          done := done + w + ':';
          if spec <> 'def' then imports := imports + spec + #10
          else if how = 2 then imports := imports + 'from ' + md + ' import ' + w + ' as _pxxmg_' + w + #10
          else imports := imports + 'from ' + md + ' import ' + w + #10;
        end;
      end;
    end;
    Inc(i);
  end;
  PyNcSetName(p + 1, '_pxxmx_' + cls);
  if vars <> '' then
  begin
    d := Length(path);
    while (d > 0) and (path[d] <> '/') do Dec(d);
    if level = 0 then imports := imports + 'import ' + md + ' as ' + vars + #10
    else imports := imports + 'from ' + PyMixFrom(Copy(path, 1, d - 1), level) + ' import ' + Copy(path, d + 1, Length(path)) + ' as ' + vars + #10;
  end;
  if imports <> '' then
  begin
    PySubSnippet(imports, line, b);
    while b.T[b.N - 1].Kind = tkEOF do Dec(b.N);
    PyTbInsert(at, b);
  end;
  Result := True;
end;

{ Has the class nm of the module `path` a super() in it? A guess by its text. }
function PyMixSuper(const nm, path: AnsiString; level: Integer): Boolean;
var p, e: Integer;
begin
  Result := False;
  if not PySubFindModule(path, level) or PyMvPas or not PyMvOwn then Exit;
  p := Pos(#10 + 'class ' + nm, #10 + PyMvText);
  if p = 0 then Exit;
  e := p + 6;
  while (e <= Length(PyMvText)) and not ((PyMvText[e] = #10) and (e < Length(PyMvText)) and
        not (PyMvText[e + 1] in [' ', #9, #10, #13, '#', ')'])) do Inc(e);
  Result := Pos('super(', Copy(PyMvText, p, e - p)) > 0;
end;

{ `class R(namedtuple(..), uri.Mixin)` with a __new__, `from . import uri` above:
  the base gets an import of its own, `from .uri import Mixin`, and is looked up
  as any other then. }
procedure PySubDottedBases(lo: Integer);
var i, k, q, level, at, hops: Integer; w, nm, path, sub, dir, all: AnsiString; b: TPyTokBuf; taken: Boolean;
begin
  i := TokCount - 8;
  while i > lo do
  begin
    Dec(i);
    if (Tokens[i].Kind <> tkClass) or (Tokens[i + 2].Kind <> tkLParen) or not PyNcLineStart(i, lo) or (PySubOuter(i, lo) >= 0) then Continue;
    if PySubOwnDef(i, '__new__', lo) < 0 then Continue;
    q := PySubTop(i + 3, PySubClose(i + 2), tkComma, '');
    while q > 0 do
    begin
      Inc(q);
      if (Tokens[q].Kind = tkIdent) and (Tokens[q + 1].Kind = tkDot) and (Tokens[q + 2].Kind = tkIdent) and
         (Tokens[q + 3].Kind in [tkComma, tkRParen]) then
      begin
        w := PyLexTokText(q);
        nm := PyLexTokText(q + 2);
        path := '';
        level := 0;
        if PySubFromOf(w, i, lo, path, level) then
        begin
          if path <> '' then path := path + '/';
          path := path + w;
        end
        else
          for k := lo to i - 1 do
            if (Tokens[k].Kind = tkUses) and PyNcIs(k + 1, w) and (Tokens[k + 2].Kind = tkNewline) and PyNcLineStart(k, lo) then path := w;
        taken := False;
        for k := lo to TokCount - 2 do
          if PyNcIs(k, nm) and (k > lo) then
            if Tokens[k - 1].Kind <> tkDot then taken := True;
        if (path <> '') and not taken then
        begin
          { the module may hand on what one beside it declares }
          hops := 0;
          while (hops < 6) and PySubFindModule(path, level) and not PyMvPas and not PySubBasesIn(PyMvText, nm, all) do
          begin
            sub := PySubBroughtBy(PyMvText, nm, all);
            if sub = '' then Break;
            for k := 1 to Length(sub) do if sub[k] = '.' then sub[k] := '/';
            dir := path;
            while (dir <> '') and (dir[Length(dir)] <> '/') do Delete(dir, Length(dir), 1);
            if PySubFindModule(path + '/' + sub, level) then path := path + '/' + sub else path := dir + sub;
            Inc(hops);
          end;
          if PySubFindModule(path, level) and not PyMvPas and PyMvOwn and PySubBasesIn(PyMvText, nm, all) then
          begin
            RemoveTokens(q, 2);
            at := PySubDecorated(i, lo);
            PySubSnippet('from ' + PyMixFrom(path, level) + ' import ' + nm + #10, Tokens[i].Line, b);
            while b.T[b.N - 1].Kind = tkEOF do Dec(b.N);
            PyTbInsert(at, b);
            i := i + b.N;
            q := q + b.N;
          end;
        end;
      end;
      q := PySubTop(q, PySubClose(i + 2), tkComma, '');
    end;
    while (i > lo) and (Tokens[i].Kind <> tkClass) do Dec(i);
  end;
end;

{ PySubNew must know that a base has no construction of its own kind (dict, an
  Enum). One that a from-import brings is looked up in its source, with what it
  stands on. }
procedure PySubPlainImports(lo: Integer);
var i, k, z, q, p, level: Integer; w, path, order, bases, h, t: AnsiString; ok, isNew, isInit, found: Boolean;
begin
  PySubPlainInit;
  for i := lo + 1 to TokCount - 6 do
  begin
    if (Tokens[i].Kind <> tkClass) or (Tokens[i + 2].Kind <> tkLParen) or not PyNcLineStart(i, lo) then Continue;
    if PySubOwnDef(i, '__new__', lo) < 0 then Continue;
    for q := i + 3 to PySubClose(i + 2) - 1 do
    begin
      if (Tokens[q].Kind <> tkIdent) or not (Tokens[q - 1].Kind in [tkLParen, tkComma]) or
         not (Tokens[q + 1].Kind in [tkComma, tkRParen]) then Continue;
      w := PyLexTokText(q);
      if Pos(':' + w + ':', PyPlainNames) > 0 then Continue;
      level := -1;
      for k := lo + 1 to i - 1 do
        if (level < 0) and PyNcIs(k, w) and (Tokens[k - 1].Kind in [tkUses, tkComma, tkLParen, tkNewline]) and
           not PyNcIs(k + 1, 'as') then
        begin
          z := PyNcLineOf(k);
          if not PyNcIs(z, 'from') then Continue;
          Inc(z);
          path := '';
          level := 0;
          while Tokens[z].Kind = tkDot do begin Inc(z); Inc(level); end;
          while (Tokens[z].Kind in [tkIdent, tkDot]) and (z < k) do
          begin
            if Tokens[z].Kind = tkDot then path := path + '/' else path := path + PyLexTokText(z);
            Inc(z);
          end;
        end;
      if level < 0 then Continue;
      if not PySubFindModule(path, level) or PyMvPas or not PyMvOwn then Continue;
      t := PyMvText;
      if not PySubBasesIn(t, w, bases) then Continue;
      PyExtN := 0;
      order := PySubExtOrder(w, path, level, 0);
      ok := order <> '';
      isNew := False;
      isInit := False;
      while Length(order) > 1 do
      begin
        h := PyMroHead(order);
        order := PyMroTail(order);
        found := Pos(':' + h + ':', PyPlainNames) > 0;
        for k := 0 to PyExtN - 1 do found := found or (PyExtNm[k] = h);
        ok := ok and found;
        if ((Pos('__new__', t) > 0) or (Pos('__init__', t) > 0)) and PySubBasesIn(t, h, bases) then
        begin
          p := Pos(#10 + 'class ' + h + '(', #10 + t);
          if p = 0 then p := Pos(#10 + 'class ' + h + ':', #10 + t);
          if p > 0 then
          repeat
            while (p <= Length(t)) and (t[p] <> #10) do Inc(p);
            Inc(p);
            if Copy(t, p, 16) = '    def __new__(' then isNew := True;
            if Copy(t, p, 17) = '    def __init__(' then isInit := True;
          until (p > Length(t)) or not (t[p] in [' ', #9, #10, #13, '#', ')']);
        end;
      end;
      if not ok then Continue;
      PyPlainNames := PyPlainNames + w + ':';
      if isNew then PyNewNames := PyNewNames + w + ':'
      else if not isInit then PyBareNames := PyBareNames + w + ':';
    end;
  end;
end;

procedure PySubMro(lo: Integer);
const MAXB = 12;
var
  nm, mro, ext, pth: array of AnsiString;      { ext: ':ABC:' and what else is no class of the order }
  lvl: array of Integer;                  { where an imported one is }
  want: AnsiString;
  tok: array of Integer;
  bad, sup: array of Boolean;
  n, i, k, c, d, e, s, bn, line, at, abcs, bq: Integer;
  bnm: array[0..MAXB - 1] of AnsiString;
  seq: array[0..MAXB] of AnsiString;
  w, order, rest, cur, h, num: AnsiString;
  fail, need, native: Boolean;
  b, one: TPyTokBuf;

  function Known(const w: AnsiString): Integer;
  var q: Integer;
  begin
    Result := -1;
    for q := n - 1 downto 0 do
      if nm[q] = w then begin Result := q; Exit; end;
  end;

  { A base that a from-import brings: the order it has where it is written }
  procedure Imported(const w: AnsiString);
  var k, z, level: Integer; path: AnsiString;
  begin
    level := -1;
    for k := lo + 1 to i - 1 do
      if (level < 0) and PyNcIs(k, w) and (Tokens[k - 1].Kind in [tkUses, tkComma, tkLParen, tkNewline]) and
         not PyNcIs(k + 1, 'as') then
      begin
        z := PyNcLineOf(k);
        if not PyNcIs(z, 'from') then Continue;
        Inc(z);
        path := '';
        level := 0;
        while Tokens[z].Kind = tkDot do begin Inc(z); Inc(level); end;
        while (Tokens[z].Kind in [tkIdent, tkDot]) and (z < k) do
        begin
          if Tokens[z].Kind = tkDot then path := path + '/' else path := path + PyLexTokText(z);
          Inc(z);
        end;
      end;
    if level < 0 then Exit;
    PyExtN := 0;
    PySubExtOrder(w, path, level, 0);
    for k := 0 to PyExtN - 1 do
      if Known(PyExtNm[k]) < 0 then
      begin
        SetLength(nm, n + 1); SetLength(mro, n + 1); SetLength(ext, n + 1);
        SetLength(tok, n + 1); SetLength(bad, n + 1); SetLength(sup, n + 1);
      SetLength(pth, n + 1); SetLength(lvl, n + 1);
        nm[n] := PyExtNm[k];
        mro[n] := PyExtMro[k];
        ext[n] := '';
        tok[n] := -1;       { in another module: it cannot be copied }
        bad[n] := False;
        sup[n] := True;
        pth[n] := PyExtPath[k];
        lvl[n] := PyExtLevel[k];
        if PyMroPlan then sup[n] := PyMixSuper(nm[n], pth[n], lvl[n]);
        Inc(n);
      end;
  end;

  { the class at `at`, over cur, under the name `as_` }
  procedure CopyClass(q: Integer; const as_: AnsiString);
  var x, e, st: Integer;
  begin
    st := PySubDecorated(tok[q], lo);
    for x := st to tok[q] do PyTbTok(b, Tokens[x]);
    line := Tokens[tok[q]].Line;
    PyTbAdd(b, tkIdent, as_, line);
    x := tok[q] + 2;
    if Tokens[x].Kind = tkLParen then x := PySubClose(x) + 1;
    if cur <> '' then
    begin
      PyTbAdd(b, tkLParen, '', line);
      PyTbAdd(b, tkIdent, cur, line);
      PyTbAdd(b, tkRParen, '', line);
    end;
    e := PyNcEnd(tok[q]);
    while x < e do
    begin
      if PyNcIs(x, nm[q]) and (Tokens[x - 1].Kind = tkLParen) and PyNcIs(x - 2, 'super') then
        PyTbAdd(b, tkIdent, as_, Tokens[x].Line)
      else PyTbTok(b, Tokens[x]);
      Inc(x);
    end;
  end;

begin
  { is there a class of two bases at all? }
  i := lo;
  while (i < TokCount - 4) and not ((Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) and
        (Tokens[i + 2].Kind = tkLParen) and (PySubTop(i + 3, PySubClose(i + 2), tkComma, '') > 0)) do Inc(i);
  if i >= TokCount - 4 then Exit;
  n := 0;
  i := lo;
  while i < TokCount - 4 do
  begin
    if (Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) and PyNcLineStart(i, lo) and
       (PySubOuter(i, lo) < 0) and (PyNcEnd(i) > 0) then
    begin
      w := PyLexTokText(i + 1);
      { a base of another module }
      if Tokens[i + 2].Kind = tkLParen then
        for k := i + 3 to PySubClose(i + 2) - 1 do
          if (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind in [tkLParen, tkComma]) and
             (Tokens[k + 1].Kind in [tkComma, tkRParen, tkLBrack]) then
            if Known(PyLexTokText(k)) < 0 then Imported(PyLexTokText(k));
      SetLength(nm, n + 1); SetLength(mro, n + 1); SetLength(ext, n + 1);
      SetLength(tok, n + 1); SetLength(bad, n + 1); SetLength(sup, n + 1);
      SetLength(pth, n + 1); SetLength(lvl, n + 1);
      fail := False;   { a name bound again: the last one so far counts (Known) }
      ext[n] := '';
      { the bases }
      bn := 0;
      abcs := 0;
      at := -1;                 { the end of the last base }
      if Tokens[i + 2].Kind = tkLParen then
      begin
        c := PySubClose(i + 2);
        k := i + 3;
        while k < c do
        begin
          if (Tokens[k].Kind <> tkIdent) then begin fail := True; Break; end;
          if Tokens[k + 1].Kind = tkAssign then
          begin
            if PyNcIs(k, 'metaclass') and not (PyNcIs(k + 2, 'ABCMeta') or PyNcIs(k + 4, 'ABCMeta')) then fail := True;
            Break;
          end;
          e := k;
          while (Tokens[e + 1].Kind = tkDot) and (Tokens[e + 2].Kind = tkIdent) do Inc(e, 2);
          h := PyLexTokText(e);
          if Tokens[e + 1].Kind = tkLBrack then e := PySubClose(e + 1);
          if not (Tokens[e + 1].Kind in [tkComma, tkRParen]) then begin fail := True; Break; end;
          at := e;
          if (h = 'ABC') or (h = 'Generic') or (h = 'Protocol') then
          begin
            if (h = 'ABC') and (e = k) then abcs := 1;
          end
          else if h = 'object' then
          else
          begin
            if (e > k) and (Tokens[k + 1].Kind = tkDot) then
            begin
              { a class of another module: the tokens name it }
              h := '.' + h;
            end;
            if bn >= MAXB then begin fail := True; Break; end;
            bnm[bn] := h;
            Inc(bn);
          end;
          k := e + 2;
        end;
      end;
      { its order }
      for k := 0 to bn - 1 do
      begin
        d := Known(bnm[k]);
        if d >= 0 then
        begin
          seq[k] := mro[d];
          if bad[d] then fail := True;
          if ext[d] <> '' then abcs := 1;
        end
        else seq[k] := ':' + bnm[k] + ':';
      end;
      seq[bn] := ':';
      for k := 0 to bn - 1 do seq[bn] := seq[bn] + bnm[k] + ':';
      if fail then order := '' else order := PyMroMerge(seq, bn + 1);
      if order = '' then begin fail := True; order := ':'; end;
      nm[n] := w;
      tok[n] := i;
      mro[n] := ':' + w + order;
      if abcs = 1 then ext[n] := ':ABC:';
      bad[n] := fail;
      { does it call super(), is it decorated }
      sup[n] := False;
      e := PyNcEnd(i);
      for k := i + 2 to e - 1 do
        if PyNcIs(k, 'super') and (Tokens[k + 1].Kind = tkLParen) then sup[n] := True;
      s := PySubDecorated(i, lo);
      if s < i then
        if not PyNcIs(s + 1, 'dataclass') and not (PyNcIs(s + 1, 'dataclasses') and PyNcIs(s + 3, 'dataclass')) or
           (PySubLineEnd(s) + 1 < i) then bad[n] := True;
      Inc(n);

      if not fail and (bn > 1) then
      begin
        { the order of the bases alone, from its end; does all of it stand on
          the parent it has? }
        need := False;
        want := ':';
        rest := order;
        native := True;
        while Length(rest) > 1 do
        begin
          h := PyMroHead(rest);
          d := Known(h);
          if d < 0 then
          begin
            { a dotted one has no single token to stand for it }
            if (Length(PyMroTail(rest)) > 1) or (h[1] = '.') then fail := True;
            if (Pos('Enum', h) > 0) or (Pos('Flag', h) > 0) then fail := True;
          end
          else if mro[d] <> rest then
          begin
            native := False;
            if sup[d] then need := True;
            if PyMroPlan and (tok[d] < 0) then want := want + h + ':'
            else if bad[d] or (tok[d] < 0) then fail := True;
          end;
          rest := PyMroTail(rest);
        end;
        { the class's own `super().m()` in its m, which the first base has not }
        if not native and (Known(bnm[0]) >= 0) then
          for k := i + 3 to e - 7 do
            if not need and PyNcIs(k, 'super') and (Tokens[k + 1].Kind = tkLParen) then
            begin
              c := PySubClose(k + 1);
              if (Tokens[c + 1].Kind <> tkDot) or (Tokens[c + 2].Kind <> tkIdent) then Continue;
              w := PyLexTokText(c + 2);
              if (w = '__init__') or (PySubOwnDef(i, w, lo) < 0) then Continue;
              rest := order;
              while Length(rest) > 1 do
              begin
                h := PyMroHead(rest);
                d := Known(h);
                if Pos(':' + h + ':', mro[Known(bnm[0])]) = 0 then
                begin
                  need := True;
                  Break;
                end;
                if d < 0 then Break;
                if tok[d] < 0 then Break;
                if PySubOwnDef(tok[d], w, lo) >= 0 then Break;
                rest := PyMroTail(rest);
              end;
            end;
        w := nm[n - 1];
        { a class two of the bases have }
        rest := order;
        while (Length(rest) > 1) and not need do
        begin
          h := PyMroHead(rest);
          if Known(h) >= 0 then
          begin
            c := 0;
            for k := 0 to bn - 1 do
            begin
              d := Known(bnm[k]);
              if d >= 0 then
                if Pos(':' + h + ':', mro[d]) > 0 then Inc(c);
            end;
            if c > 1 then need := True;
          end;
          rest := PyMroTail(rest);
        end;
        { `class X(M, B)`, M with no base and B with one: B is the parent then
          (PyParseClass), and M is what super() means where M has the method }
        { `class S(str, Item)`: str has no __init__ of its own }
        bq := 0;
        if (Known(bnm[0]) < 0) and ((bnm[0] = 'str') or (bnm[0] = 'int') or (bnm[0] = 'float')) then bq := 1;
        h := bnm[bq];
        if not need and (not native or (bq = 1)) and (Known(h) >= 0) then
        begin
          d := Known(h);
          if (tok[d] >= 0) and (mro[d] = ':' + h + ':') and not PySubInClassBody(i, lo) then
          begin
            k := e - 5;
            while k > i + 4 do
            begin
              if PyNcIs(k, 'super') and (Tokens[k + 1].Kind = tkLParen) and (Tokens[k + 2].Kind = tkRParen) and
                 (Tokens[k + 3].Kind = tkDot) and (Tokens[k + 4].Kind = tkIdent) and (Tokens[k + 5].Kind = tkLParen) then
              begin
                at := PySubDefAround(k, lo);
                c := PySubOwnDef(tok[d], PyLexTokText(k + 4), lo);
                if (c >= 0) and (at > i) and not PyNcIs(k + 4, '__new__') and ((bq = 0) or PyNcIs(k + 4, '__init__')) then
                  if (PySubOuter(at, lo) = i) and (Tokens[c - 1].Kind in [tkNewline, tkIndent, tkDedent]) and
                     (PySubDecorated(c, lo) = c) and (PySubDecorated(at, lo) = at) and PyNcIs(c + 3, 'self') and
                     PyNcIs(at + 3, 'self') then
                  begin
                    line := Tokens[k].Line;
                    PyTbInit(b);
                    PyTbAdd(b, tkIdent, h, line);
                    PyTbTok(b, Tokens[k + 3]);
                    PyTbTok(b, Tokens[k + 4]);
                    PyTbTok(b, Tokens[k + 5]);
                    PyTbAdd(b, tkIdent, 'self', line);
                    if Tokens[k + 6].Kind <> tkRParen then PyTbAdd(b, tkComma, '', line);
                    RemoveTokens(k, 6);
                    PyTbInsert(k, b);
                  end;
              end;
              Dec(k);
            end;
          end;
        end;
        if PyMroPlan then
        begin
          if need and not fail and (Length(want) > 1) and (Pos(':' + nm[n - 1] + ':', PyMroLeft) = 0) then
          begin
            { the copies stand in front of this class, bases first }
            at := PySubDecorated(i, lo);
            rest := want;
            c := TokCount;
            while Length(rest) > 1 do
            begin
              h := PyMroHead(rest);
              rest := PyMroTail(rest);
              d := Known(h);
              if not PyMixCopy(at, lo, h, pth[d], lvl[d], want) then begin fail := True; Break; end;
            end;
            i := i + TokCount - c;
            if fail then
            begin
              RemoveTokens(at, TokCount - c);
              PyMroLeft := PyMroLeft + nm[n - 1] + ':';
            end
            else
              for k := i + 3 to PySubClose(i + 2) - 1 do
                if (Tokens[k].Kind = tkIdent) and (Pos(':' + PyLexTokText(k) + ':', want) > 0) then
                  PyNcSetName(k, '_pxxmx_' + PyLexTokText(k));
            PyMroAgain := True;
            Exit;
          end;
        end
        else if need and not fail then
        begin
          PyTbInit(b);
          cur := '';
          if native then cur := bnm[0]
          else
          begin
            { from the end: the longest tail that is some class's own order }
            rest := order;
            while (Length(rest) > 1) and (cur = '') do
            begin
              h := PyMroHead(rest);
              d := Known(h);
              if d < 0 then cur := h
              else if mro[d] = rest then cur := h
              else rest := PyMroTail(rest);
            end;
            if (cur = '') and (abcs = 1) then cur := 'ABC';
            { what stands before it, last one first }
            w := Copy(order, 1, Length(order) - Length(rest) + 1);
            while Length(w) > 1 do
            begin
              e := Length(w) - 1;
              while w[e] <> ':' do Dec(e);
              h := Copy(w, e + 1, Length(w) - e - 1);
              w := Copy(w, 1, e);
              num := '_pxxmi_' + h + '__of__' + nm[n - 1];
              CopyClass(Known(h), num);
              cur := num;
            end;
          end;
          if cur <> '' then
          begin
            line := Tokens[i].Line;
            RemoveTokens(i + 3, at - i - 2);
            PyTbInit(one);
            PyTbAdd(one, tkIdent, cur, line);
            PyTbInsert(i + 3, one);
            PyTbInsert(PySubDecorated(i, lo), b);
            i := i + b.N;
            tok[n - 1] := i;
          end;
        end;
      end;
    end;
    Inc(i);
  end;
end;

const PY_KNOWN_NAMES =
    ':ArithmeticError:AssertionError:AttributeError:BaseException:BaseExceptionGroup:BlockingIOError:BrokenPip' +
    'eError:BufferError:BytesWarning:ChildProcessError:ConnectionAbortedError:ConnectionError:ConnectionRefuse' +
    'dError:ConnectionResetError:DeprecationWarning:EOFError:Ellipsis:EncodingWarning:EnvironmentError:Excepti' +
    'on:ExceptionGroup:False:FileExistsError:FileNotFoundError:FloatingPointError:FutureWarning:GeneratorExit:' +
    'IOError:ImportError:ImportWarning:IndentationError:IndexError:InterruptedError:IsADirectoryError:KeyError' +
    ':KeyboardInterrupt:LookupError:MemoryError:ModuleNotFoundError:NameError:None:NotADirectoryError:NotImple' +
    'mented:NotImplementedError:OSError:OverflowError:PendingDeprecationWarning:PermissionError:ProcessLookupE' +
    'rror:PythonFinalizationError:RecursionError:ReferenceError:ResourceWarning:RuntimeError:RuntimeWarning:St' +
    'opAsyncIteration:StopIteration:SyntaxError:SyntaxWarning:SystemError:SystemExit:TabError:TimeoutError:Tru' +
    'e:TypeError:UnboundLocalError:UnicodeDecodeError:UnicodeEncodeError:UnicodeError:UnicodeTranslateError:Un' +
    'icodeWarning:UserWarning:ValueError:Warning:ZeroDivisionError:abs:aiter:all:anext:any:ascii:bin:bool:brea' +
    'kpoint:bytearray:bytes:callable:chr:classmethod:compile:complex:copyright:credits:delattr:dict:dir:divmod' +
    ':enumerate:eval:exec:exit:filter:float:format:frozenset:getattr:globals:hasattr:hash:help:hex:id:input:in' +
    't:isinstance:issubclass:iter:len:license:list:locals:map:max:memoryview:min:next:object:oct:open:ord:pow:' +
    'print:property:quit:range:repr:reversed:round:set:setattr:slice:sorted:staticmethod:str:sum:super:tuple:t' +
    'ype:vars:zip:__name__:__file__:__doc__:__builtins__:__debug__:__spec__:__package__:__loader__:__import__:' +
    '__build_class__:and:as:assert:async:await:break:class:continue:def:del:elif:else:except:finally:for:from:' +
    'global:if:import:in:is:lambda:nonlocal:not:or:pass:raise:return:try:while:with:yield:_:case:match:type:se' +
    'lf:';

procedure PySubSysGet(lo: Integer);
{ `getattr(sys, "frozen", False)`: the member, or the default when sys has none. }
var i, e: Integer;
begin
  for i := TokCount - 9 downto lo do
    if PyNcIs(i, 'getattr') and (Tokens[i + 1].Kind = tkLParen) and PyNcIs(i + 2, 'sys') and
       (Tokens[i + 3].Kind = tkComma) and (Tokens[i + 4].Kind = tkString) and (Tokens[i + 5].Kind = tkComma) then
    begin
      e := PyHaClose(i + 2);
      if (e < 0) or (Tokens[e].Kind <> tkRParen) then Continue;
      if PyIsStdlibMemberValue('sys', GetTokenStr(i + 4), False) or (PyStdlibCallProc('sys.' + GetTokenStr(i + 4)) <> '') then
      begin
        { sys . name }
        Tokens[i + 3].Kind := tkDot;
        PyNcSetName(i + 4, GetTokenStr(i + 4));
        Tokens[i + 4].Kind := tkIdent;
        RemoveTokens(i + 5, e - i - 5);
        RemoveTokens(i, 1);
      end
      else
      begin
        RemoveTokens(i + 2, 4);
        RemoveTokens(i, 1);
      end;
    end;
end;

procedure PySubOldNames(lo: Integer);
{ A builtin of Python 2 that the module never binds: reading it raises. Code that
  runs on both has it behind a test of the version. }
const OLD = ':basestring:unicode:long:unichr:xrange:raw_input:execfile:';
var i, k: Integer; nm, bad: AnsiString; b: TPyTokBuf;

  function Imported(k: Integer): Boolean;
  begin
    while (k > lo) and not PyNcLineStart(k, lo) do Dec(k);
    Result := (Tokens[k].Kind = tkUses) or PyNcIs(k, 'from');
  end;

begin
  bad := '';
  for i := lo + 1 to TokCount - 2 do
  begin
    if (Tokens[i].Kind = tkStar) and (Tokens[i - 1].Kind = tkUses) then Exit;
    if (Tokens[i].Kind = tkIdent) and (Tokens[i - 1].Kind <> tkDot) then
    begin
      nm := ':' + PyLexTokText(i) + ':';
      if (Pos(nm, OLD) > 0) and (Pos(nm, bad) = 0) then bad := bad + nm;
    end;
  end;
  if bad = '' then Exit;
  { bound anywhere, in whatever way, it is left alone }
  for i := lo + 1 to TokCount - 2 do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i - 1].Kind <> tkDot) then
    begin
      nm := ':' + PyLexTokText(i) + ':';
      k := Pos(nm, bad);
      if k = 0 then Continue;
      if (Tokens[i + 1].Kind in [tkAssign, tkColon]) or (Tokens[i - 1].Kind in [tkFunction, tkClass, tkUses]) or
         PyNcIs(i - 1, 'as') or PyNcIs(i - 1, 'for') or PyNcIs(i - 1, 'global') or PyNcIs(i - 1, 'del') or
         PySubBoundIn(i, lo, PyLexTokText(i)) or (PyNcLineStart(i, lo) and (Tokens[i + 1].Kind = tkComma)) or
         Imported(i) then
        Delete(bad, k, Length(nm));
    end;
  if bad = '' then Exit;
  for i := TokCount - 2 downto lo + 1 do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i - 1].Kind <> tkDot) and
       (Pos(':' + PyLexTokText(i) + ':', bad) > 0) then
    begin
      PySubSnippet('pyname_missing("' + PyLexTokText(i) + '")' + #10, Tokens[i].Line, b);
      while (b.N > 0) and (b.T[b.N - 1].Kind in [tkEOF, tkNewline]) do Dec(b.N);
      RemoveTokens(i, 1);
      PyTbInsert(i, b);
    end;
end;

procedure PySubUnbound(lo: Integer);
{ `try: unicode` / `except NameError: unicode = str`, and what a `del x` left:
  a module that names NameError can ask whether a name is bound. A read of one
  that cannot be is the raise itself. One that may be starts as a mark and has
  its reads checked (pylib, pyname_ck). }
var i, j, k, h, d, first, line: Integer; risky, nm: AnsiString; b: TPyTokBuf; star: Boolean;

  function LineAt(k: Integer): Integer;
  begin
    while (k > lo) and not PyNcLineStart(k, lo) and (Tokens[k - 1].Kind <> tkSemicolon) do Dec(k);
    Result := k;
  end;

  function Use(k: Integer): Integer;
  { of the name at k: 0 read, 1 bound, 2 neither, 3 bound as a def, a class or an import }
  var at, stop, eq: Integer;
  begin
    Result := 2;
    if (k > lo) and (Tokens[k - 1].Kind = tkDot) then Exit;
    at := LineAt(k);
    if (Tokens[at].Kind = tkUses) or PyNcIs(at, 'from') then begin Result := 3; Exit; end;
    if (k > lo) and (Tokens[k - 1].Kind in [tkFunction, tkClass]) then begin Result := 3; Exit; end;
    if PyNcIs(at, 'global') or PyNcIs(at, 'nonlocal') or PyNcIs(at, 'del') then Exit;
    if (k > lo) and PyNcIs(k - 1, 'as') then begin Result := 1; Exit; end;
    if Tokens[k + 1].Kind = tkAssign then
    begin
      if PyAssignsHere(k) then Result := 1;
      Exit;
    end;
    if (Tokens[k + 1].Kind = tkColon) and (Tokens[k + 2].Kind = tkAssign) then begin Result := 1; Exit; end;
    if PyNcCaptures(at, k) then begin Result := 1; Exit; end;
    stop := PySubLineEnd(k);
    if (k = at) and (Tokens[k + 1].Kind = tkColon) then begin Result := 1; Exit; end;
    if PySubIsFor(at) and (PySubTop(at, stop, tkIn, '') > k) then begin Result := 1; Exit; end;
    if Tokens[k + 1].Kind in [tkComma, tkRParen, tkRBrack] then
    begin
      eq := PySubTop(at, stop, tkAssign, '');
      if (eq > k) and not (Tokens[at].Kind in [tkFunction, tkClass]) then begin Result := 1; Exit; end;
    end;
    Result := 0;
  end;

  function Local(k: Integer; const nm: AnsiString): Boolean;
  { does a def, a lambda or a comprehension around k bind nm for itself }
  var g: Integer;
  begin
    g := PySubDefOf(k, lo);
    if (g >= 0) and PySubSaysGlobal(g, nm, lo) then begin Result := False; Exit; end;
    Result := PySubBoundIn(k, lo, nm);
    { ..which does not look at a def that opens the module }
    if not Result and (Tokens[lo].Kind = tkFunction) and (k > lo) and (k < PyNcEnd(lo)) then
      Result := PySubDefOwn(lo, PyNcEnd(lo), nm);
  end;

  function OfModule(k: Integer; const nm: AnsiString): Boolean;
  { is nm at k the module's, in a def because of its `global` }
  var g: Integer;
  begin
    g := PySubDefOf(k, lo);
    Result := g < 0;
    if not Result then Result := PySubSaysGlobal(g, nm, lo);
  end;

  function BoundBefore(const nm: AnsiString; stop: Integer): Integer;
  { is nm bound at module level by a token before stop: 0 no, 1 as a variable, 2 for good }
  var k, u, g: Integer;
  begin
    Result := 0;
    for k := lo to stop - 1 do
      if (Tokens[k].Kind = tkIdent) and PyNcIs(k, nm) then
      begin
        u := Use(k);
        g := PySubOuter(k, lo);
        if (u = 1) and (g >= 0) and Local(k, nm) then u := 0;
        if (u = 3) and (g >= 0) and (PySubDefOf(k, lo) >= 0) and (PySubDefOf(k, lo) <> k - 1) then u := 0;
        if u = 3 then begin Result := 2; Exit; end;
        if u = 1 then Result := 1;
      end;
  end;

  function InLoop(k: Integer): Boolean;
  begin
    Result := False;
    k := PySubOuter(k, lo);
    while (k >= 0) and not Result do
    begin
      Result := (Tokens[k].Kind = tkWhile) or PySubIsFor(k);
      k := PySubOuter(k, lo);
    end;
  end;

  procedure Missing(k: Integer);
  { the read at k raises }
  var at, q, d, line: Integer; nm: AnsiString; whole: Boolean;
  begin
    nm := PyLexTokText(k);
    line := Tokens[k].Line;
    at := LineAt(k);
    whole := (k = at) or ((Tokens[k - 1].Kind = tkAssign) and (PySubTop(at, PySubLineEnd(k), tkAssign, '') = k - 1) and
                          (Tokens[at].Kind = tkIdent) and (k - 1 = at + 1));
    { the first thing the line does, in the suite of the try itself }
    if whole and (at > lo + 2) and (Tokens[at - 1].Kind in [tkIndent, tkNewline]) and (PySubOuter(at, lo) = h) then
    begin
      { nothing behind it in the suite runs }
      q := at;
      d := 0;
      while (Tokens[q].Kind <> tkEOF) do
      begin
        if Tokens[q].Kind = tkIndent then Inc(d)
        else if Tokens[q].Kind = tkDedent then
        begin
          if d = 0 then Break;
          Dec(d);
        end;
        Inc(q);
      end;
      RemoveTokens(at, q - at);
      PySubSnippet('raise NameError("name ' + #39 + nm + #39 + ' is not defined")' + #10, line, b);
      while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
      PyTbInsert(at, b);
      Exit;
    end;
    PySubSnippet('pyname_missing("' + nm + '")' + #10, line, b);
    while (b.N > 0) and (b.T[b.N - 1].Kind in [tkEOF, tkNewline]) do Dec(b.N);
    RemoveTokens(k, 1);
    PyTbInsert(k, b);
  end;

begin
  i := lo;
  while (i < TokCount - 2) and not PyNcIs(i, 'NameError') do Inc(i);
  if i >= TokCount - 2 then Exit;
  star := False;
  for i := lo + 1 to TokCount - 2 do
    if (Tokens[i].Kind = tkStar) and (Tokens[i - 1].Kind = tkUses) then star := True;
  risky := ':';
  i := lo + 3;
  while i < TokCount - 3 do
  begin
    if (Tokens[i].Kind = tkExcept) and PyNcLineStart(i, lo) then
    begin
      j := i;
      while not (Tokens[j].Kind in [tkNewline, tkEOF]) and not PyNcIs(j, 'NameError') do Inc(j);
      if PyNcIs(j, 'NameError') then
      begin
        { the try it belongs to }
        h := i;
        repeat
          k := h - 1;
          d := 0;
          h := -1;
          while k > lo do
          begin
            if Tokens[k].Kind = tkDedent then Inc(d)
            else if Tokens[k].Kind = tkIndent then
            begin
              Dec(d);
              if d = 0 then begin h := LineAt(k - 2); Break; end;
            end;
            Dec(k);
          end;
        until (h < 0) or (Tokens[h].Kind <> tkExcept);
        if h >= 0 then
        begin
          k := h + 2;
          d := TokCount;
          while k < i + (TokCount - d) do
          begin
            if (Tokens[k].Kind = tkIdent) and (Use(k) = 0) then
            begin
              nm := PyLexTokText(k);
              if (Pos(':' + nm + ':', PY_KNOWN_NAMES) = 0) and (Copy(nm, 1, 4) <> '_pxx') and
                 not ((Copy(nm, 1, 2) = 'py') and (Pos('_', nm) > 0)) and not Local(k, nm) then
              begin
                if (PySubDefOf(k, lo) >= 0) or InLoop(k) then j := BoundBefore(nm, TokCount - 1)
                else j := BoundBefore(nm, k);
                if (j = 0) and not star then Missing(k)
                else if (j = 1) and (BoundBefore(nm, TokCount - 1) = 1) and (Pos(':' + nm + ':', risky) = 0) then
                  risky := risky + nm + ':';
              end;
            end;
            Inc(k);
          end;
          i := i + (TokCount - d);
        end;
      end;
    end
    else if PyNcIs(i, 'del') and (PyNcLineStart(i, lo) or (Tokens[i - 1].Kind = tkSemicolon)) then
    begin
      j := i + 1;
      while (Tokens[j].Kind = tkIdent) and (Tokens[j + 1].Kind in [tkComma, tkNewline, tkSemicolon]) do
      begin
        nm := PyLexTokText(j);
        if (Pos(':' + nm + ':', risky) = 0) and OfModule(i, nm) and (BoundBefore(nm, TokCount - 1) = 1) then
          risky := risky + nm + ':';
        Inc(j);
        if Tokens[j].Kind = tkComma then Inc(j);
      end;
    end;
    Inc(i);
  end;
  if risky = ':' then Exit;
  k := TokCount - 2;
  while k >= lo do
  begin
    line := Tokens[k].Line;
    if PyNcIs(k, 'del') and (PyNcLineStart(k, lo) or (Tokens[k - 1].Kind = tkSemicolon)) and
       (Tokens[k + 1].Kind = tkIdent) and
       (Tokens[k + 2].Kind in [tkNewline, tkSemicolon]) and (Pos(':' + PyLexTokText(k + 1) + ':', risky) > 0) and
       OfModule(k, PyLexTokText(k + 1)) then
    begin
      PySubSnippet(PyLexTokText(k + 1) + ' = pyname_unbound()' + #10, line, b);
      while (b.N > 0) and (b.T[b.N - 1].Kind in [tkEOF, tkNewline]) do Dec(b.N);
      RemoveTokens(k, 2);
      PyTbInsert(k, b);
    end
    else if Tokens[k].Kind = tkIdent then
    begin
      nm := PyLexTokText(k);
      if (Pos(':' + nm + ':', risky) > 0) and (Use(k) = 0) and not Local(k, nm) then
      begin
        if PyNcLineStart(k, lo) and (Tokens[k + 1].Kind <> tkNewline) then
        begin
          PySubSnippet('pyname_ck(' + nm + ', "' + nm + '")' + #10, line, b);
          while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
          PyTbInsert(k, b);
        end
        else
        begin
          PySubSnippet('pyname_ck(' + nm + ', "' + nm + '")' + #10, line, b);
          while (b.N > 0) and (b.T[b.N - 1].Kind in [tkEOF, tkNewline]) do Dec(b.N);
          RemoveTokens(k, 1);
          PyTbInsert(k, b);
        end;
      end;
    end;
    Dec(k);
  end;
  { each starts unbound, behind the docstring and the __future__ lines }
  first := lo;
  while (first < TokCount - 3) and
        ((Tokens[first].Kind in [tkNewline, tkString]) or
         (PyNcIs(first, 'from') and PyNcIs(first + 1, '__future__'))) do
    if Tokens[first].Kind = tkNewline then Inc(first) else first := PySubLineEnd(first);
  while Length(risky) > 1 do
  begin
    Delete(risky, 1, 1);
    nm := Copy(risky, 1, Pos(':', risky) - 1);
    Delete(risky, 1, Length(nm));
    PySubSnippet(nm + ' = pyname_unbound()' + #10, Tokens[first].Line, b);
    while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
    PyTbInsert(first, b);
  end;
end;

procedure PySubFromFile(lo: Integer);
{ `from 'x.pas' [as m] import A, B as C`, which CPython has not: the unit is
  imported as m, its names are in reach without one, and C is written A. }
var i, j, k, q, serial: Integer; b: TPyTokBuf; al, real: AnsiString; paren: Boolean;
begin
  i := lo;
  serial := 0;
  while i < TokCount - 3 do
  begin
    if PyNcIs(i, 'from') and (Tokens[i + 1].Kind = tkString) and PyNcLineStart(i, lo) then
    begin
      j := i + 2;
      al := '_pxxfile' + AIntToStr(serial);
      Inc(serial);
      if PyNcIs(j, 'as') and (Tokens[j + 1].Kind = tkIdent) then
      begin
        al := GetTokenStr(j + 1);
        j := j + 2;
      end;
      if Tokens[j].Kind = tkUses then
      begin
        Inc(j);
        paren := Tokens[j].Kind = tkLParen;
        if paren then Inc(j);
        if Tokens[j].Kind = tkStar then Inc(j);
        while j < TokCount do
        begin
          while paren and (Tokens[j].Kind in [tkNewline, tkIndent, tkDedent]) do Inc(j);
          if Tokens[j].Kind <> tkIdent then Break;
          if PyNcIs(j + 1, 'as') and (Tokens[j + 2].Kind = tkIdent) then
          begin
            real := GetTokenStr(j);
            for q := j + 3 to TokCount - 1 do
              if (Tokens[q].Kind = tkIdent) and (Tokens[q - 1].Kind <> tkDot) and
                 PyOwnSame(q, j + 2) then
                PyNcSetName(q, real);
            j := j + 2;
          end;
          Inc(j);
          while paren and (Tokens[j].Kind in [tkNewline, tkIndent, tkDedent]) do Inc(j);
          if Tokens[j].Kind <> tkComma then Break;
          Inc(j);
        end;
        if paren and (Tokens[j].Kind = tkRParen) then Inc(j);
        PyTbInit(b);
        PyTbAdd(b, tkIdent, 'as', Tokens[i].Line);
        PyTbAdd(b, tkIdent, al, Tokens[i].Line);
        k := i + 2;
        RemoveTokens(k, j - k);
        PyTbInsert(k, b);
        PyNcSetName(i, 'import');
        Tokens[i].Kind := tkUses;
      end;
    end;
    Inc(i);
  end;
end;

{ Does a base of the class at c have a property nm? }
function PySubPropLine(i: Integer): Boolean;
begin
  Result := (PyNcIs(i - 2, 'property') or PyNcIs(i - 2, 'cached_property')) and
            ((Tokens[i - 3].Kind = tkAt) or (Tokens[i - 3].Kind = tkDot) and (Tokens[i - 5].Kind = tkAt));
end;

function PySubBaseProp(c: Integer; const nm: AnsiString; lo, depth: Integer): Boolean;
var k, z, b, d, i: Integer;
begin
  Result := False;
  if (Tokens[c + 2].Kind <> tkLParen) or (depth > 20) then Exit;
  z := PySubClose(c + 2);
  for k := c + 3 to z - 1 do
    if (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind <> tkDot) and (Tokens[k + 1].Kind in [tkComma, tkRParen]) then
    begin
      b := PySubClassAt(PyLexTokText(k), lo);
      if (b < 0) or (b = c) then Continue;
      d := 1;
      for i := PySubBody(b) to PyNcEnd(b) - 2 do
        if Tokens[i].Kind = tkIndent then Inc(d)
        else if Tokens[i].Kind = tkDedent then Dec(d)
        else if (d = 1) and (Tokens[i].Kind = tkAt) and (PyNcIs(i + 1, 'property') or PyNcIs(i + 1, 'cached_property') or
                 (Tokens[i + 2].Kind = tkDot) and PyNcIs(i + 3, 'cached_property')) and
                (PySubDecorated(i, lo) = i) then
        begin
          z := i;
          while (Tokens[z].Kind = tkAt) do
          begin
            while Tokens[z].Kind <> tkNewline do Inc(z);
            while Tokens[z].Kind = tkNewline do Inc(z);
          end;
          if (Tokens[z].Kind = tkFunction) and PyNcIs(z + 1, nm) then begin Result := True; Exit; end;
        end;
      z := PySubClose(c + 2);
      if PySubBaseProp(b, nm, lo, depth + 1) then begin Result := True; Exit; end;
    end;
end;

{ A class attribute over a property of a base:
      name = "sq"      _pxx_pv_name = "sq"
                       @property
                       def name(self): return self._pxx_pv_name
                       @name.setter
                       def name(self, v): self._pxx_pv_name = v
  and the class's own `Sq.name` is Sq._pxx_pv_name. }
procedure PySubOverProps(lo: Integer);
const NL = #10;
var c, i, j, d, q: Integer; nm, hid, cls: AnsiString; b: TPyTokBuf; again, plain: Boolean;
begin
  c := lo;
  while c < TokCount - 5 do
  begin
    if (Tokens[c].Kind <> tkClass) or (Tokens[c + 2].Kind <> tkLParen) or not PyNcLineStart(c, lo) or
       (PySubBody(c) < 0) then begin Inc(c); Continue; end;
    repeat
      again := False;
      d := 1;
      i := PySubBody(c);
      while i < PyNcEnd(c) - 1 do
      begin
        if Tokens[i].Kind = tkIndent then Inc(d)
        else if Tokens[i].Kind = tkDedent then Dec(d)
        else if (d = 1) and (Tokens[i].Kind = tkIdent) and PyNcLineStart(i, lo) and
                (Tokens[i + 1].Kind in [tkAssign, tkColon]) then
        begin
          j := i + 1;
          if Tokens[j].Kind = tkColon then j := PySubExprEnd(i + 2);
          nm := PyLexTokText(i);
          if (Tokens[j].Kind = tkAssign) and not PyNcIs(j + 1, 'property') and
             PySubBaseProp(c, nm, lo, 0) then
          begin
            { once in the body, or it stays as it is }
            plain := True;
            for q := PySubBody(c) to PyNcEnd(c) - 2 do
              if (q <> i) and PyNcIs(q, nm) and (Tokens[q - 1].Kind <> tkDot) then plain := False;
            if plain then
            begin
              hid := '_pxx_pv_' + nm;
              cls := PyLexTokText(c + 1);
              PyNcSetName(i, hid);
              for q := lo to TokCount - 3 do
                if PyNcIs(q, cls) and (Tokens[q + 1].Kind = tkDot) and PyNcIs(q + 2, nm) then
                  if (q = lo) or (Tokens[q - 1].Kind <> tkDot) then PyNcSetName(q + 2, hid);
              PySubSnippet('class X:' + NL + '    @property' + NL + '    def ' + nm + '(self):' + NL +
                '        return self.' + hid + NL + '    @' + nm + '.setter' + NL +
                '    def ' + nm + '(self, _pxxv):' + NL + '        self.' + hid + ' = _pxxv' + NL,
                Tokens[i].Line, b);
              PySubSuiteOnly(b);
              PyTbInsert(PyNcEnd(c) - 1, b);
              again := True;
              Break;
            end;
          end;
        end;
        Inc(i);
      end;
    until not again;
    Inc(c);
  end;
end;

{ The class of this file, highest up the bases of the class at c, whose methods
  store self.nm; -1 when there is none, or one of the bases binds nm itself. }
function PySubFieldBase(c: Integer; const nm: AnsiString; lo, depth: Integer): Integer;
var i, k, a, z, e, d, up: Integer;
begin
  Result := -1;
  if (depth > 20) or (Tokens[c + 2].Kind <> tkLParen) then Exit;
  z := PySubClose(c + 2);
  for i := c + 3 to z - 1 do
  begin
    if (Tokens[i].Kind <> tkIdent) or not (Tokens[i - 1].Kind in [tkLParen, tkComma]) or
       not (Tokens[i + 1].Kind in [tkRParen, tkComma]) then Continue;
    a := PySubClassAt(PyLexTokText(i), lo);
    if (a < 0) or (a >= c) or (PySubBody(a) < 0) then Continue;
    e := PyNcEnd(a);
    d := 1;
    for k := PySubBody(a) to e - 2 do
      if Tokens[k].Kind = tkIndent then Inc(d)
      else if Tokens[k].Kind = tkDedent then Dec(d)
      else if (d = 1) and PyNcIs(k, nm) and ((Tokens[k - 1].Kind = tkFunction) or PyNcLineStart(k, lo)) then Exit;
    up := PySubFieldBase(a, nm, lo, depth + 1);
    if up >= 0 then begin Result := up; Exit; end;
    if PySubDecorated(a, lo) < a then Continue;
    for k := PySubBody(a) + 2 to e - 2 do
      if PyNcIs(k, nm) and (Tokens[k - 1].Kind = tkDot) and PyNcIs(k - 2, 'self') and (Tokens[k - 3].Kind <> tkDot) then
        if (Tokens[k + 1].Kind = tkAssign) or (Tokens[k + 1].Kind = tkColon) and PyNcLineStart(k - 2, lo) or
           (Tokens[k + 1].Kind = tkComma) and PyNcLineStart(k - 2, lo) and (PySubTop(k, PySubLineEnd(k), tkAssign, '') > k) then
        begin
          Result := a;
          Exit;
        end;
  end;
end;

{ A property over a field of a base:
      class Leaf:                        the same, and in Leaf
          def __init__(self, n):         @property
              self.name = n              def name(self): return self._pxx_pv_name
      class Option(Leaf):                @name.setter
          @property                      def name(self, v): self._pxx_pv_name = v
          def name(self): ..
  A read through Leaf, or through a value of any type, took the field. }
procedure PySubPropsOverFields(lo: Integer);
const NL = #10;
var c, i, d, a, k, e: Integer; nm, hid: AnsiString; b: TPyTokBuf;
begin
  c := lo;
  while c < TokCount - 5 do
  begin
    if (Tokens[c].Kind <> tkClass) or (Tokens[c + 2].Kind <> tkLParen) or not PyNcLineStart(c, lo) or
       (PySubBody(c) < 0) then begin Inc(c); Continue; end;
    d := 1;
    i := PySubBody(c);
    while i < PyNcEnd(c) - 1 do
    begin
      if Tokens[i].Kind = tkIndent then Inc(d)
      else if Tokens[i].Kind = tkDedent then Dec(d)
      else if (d = 1) and (Tokens[i].Kind = tkFunction) and (Tokens[i - 1].Kind = tkNewline) and
              PySubPropLine(i) then
      begin
        nm := PyLexTokText(i + 1);
        a := PySubFieldBase(c, nm, lo, 0);
        if a >= 0 then
        begin
          hid := '_pxx_pv_' + nm;
          PySubSnippet('class X:' + NL + '    @property' + NL + '    def ' + nm + '(self):' + NL +
            '        return self.' + hid + NL + '    @' + nm + '.setter' + NL +
            '    def ' + nm + '(self, _pxxv):' + NL + '        self.' + hid + ' = _pxxv' + NL,
            Tokens[a].Line, b);
          PySubSuiteOnly(b);
          PyTbInsert(PyNcEnd(a) - 1, b);
          c := c + b.N;
          i := i + b.N;
          { `self.name: str = n` would declare the field }
          k := PySubBody(a) + 2;
          while k < PyNcEnd(a) - b.N do
          begin
            if PyNcIs(k, nm) and (Tokens[k + 1].Kind = tkColon) and (Tokens[k - 1].Kind = tkDot) and PyNcIs(k - 2, 'self') and
               PyNcLineStart(k - 2, lo) then
            begin
              e := PySubExprEnd(k + 2);
              if Tokens[e].Kind = tkAssign then
              begin
                RemoveTokens(k + 1, e - k - 1);
                c := c - (e - k - 1);
                i := i - (e - k - 1);
              end;
            end;
            Inc(k);
          end;
        end;
      end;
      Inc(i);
    end;
    Inc(c);
  end;
end;

{ Does the class at c, or a base of it in this file, have `@nm.setter`? A base
  that binds nm without one ends the search. }
function PySubHasSetter(c: Integer; const nm: AnsiString; lo, depth: Integer): Boolean;
var i, k, a, d: Integer; bound: Boolean;
begin
  Result := False;
  if (depth > 20) or (PySubBody(c) < 0) then Exit;
  bound := False;
  d := 1;
  for k := PySubBody(c) to PyNcEnd(c) - 2 do
    if Tokens[k].Kind = tkIndent then Inc(d)
    else if Tokens[k].Kind = tkDedent then Dec(d)
    else if (d = 1) and PyNcIs(k, nm) then
    begin
      if (Tokens[k + 1].Kind = tkDot) and PyNcIs(k + 2, 'setter') then
      begin
        Result := True;
        Exit;
      end;
      if (Tokens[k - 1].Kind = tkFunction) or PyNcLineStart(k, lo) then bound := True;
    end;
  if bound or (Tokens[c + 2].Kind <> tkLParen) then Exit;
  for i := c + 3 to PySubClose(c + 2) - 1 do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i - 1].Kind in [tkLParen, tkComma]) and
       (Tokens[i + 1].Kind in [tkRParen, tkComma]) then
    begin
      a := PySubClassAt(PyLexTokText(i), lo);
      if (a >= 0) and (a < c) then
        if PySubHasSetter(a, nm, lo, depth + 1) then begin Result := True; Exit; end;
    end;
end;

{ A property without a setter over one of a base that has a setter: a store ran
  the setter of the base. It gets one that says what CPython says. }
procedure PySubReadOnlyProps(lo: Integer);
const NL = #10;
var c, i, d, a, k: Integer; nm: AnsiString; b: TPyTokBuf; over: Boolean;
begin
  c := TokCount - 5;
  while c > lo do
  begin
    Dec(c);
    if (Tokens[c].Kind <> tkClass) or (Tokens[c + 2].Kind <> tkLParen) or not PyNcLineStart(c, lo) or
       (PySubBody(c) < 0) then Continue;
    d := 1;
    i := PySubBody(c);
    while i < PyNcEnd(c) - 1 do
    begin
      if Tokens[i].Kind = tkIndent then Inc(d)
      else if Tokens[i].Kind = tkDedent then Dec(d)
      else if (d = 1) and (Tokens[i].Kind = tkFunction) and (Tokens[i - 1].Kind = tkNewline) and
              PyNcIs(i - 2, 'property') and (Tokens[i - 3].Kind = tkAt) then
      begin
        nm := PyLexTokText(i + 1);
        over := False;
        if not PySubHasSetter(c, nm, lo, 0) and (Pos(':' + PyLexTokText(c + 1) + '.' + nm + ':', PyInhProps) <= 0) then
          for k := c + 3 to PySubClose(c + 2) - 1 do
            if (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind in [tkLParen, tkComma]) and
               (Tokens[k + 1].Kind in [tkRParen, tkComma]) and not over then
            begin
              a := PySubClassAt(PyLexTokText(k), lo);
              if (a >= 0) and (a < c) then over := PySubHasSetter(a, nm, lo, 0);
            end;
        if over then
        begin
          PySubSnippet('class X:' + NL + '    @' + nm + '.setter' + NL + '    def ' + nm + '(self, _pxxv):' + NL +
            '        raise AttributeError("property ''' + nm + ''' of ''" + type(self).__qualname__ + "'' object has no setter")' + NL,
            Tokens[i].Line, b);
          PySubSuiteOnly(b);
          PyTbInsert(PyNcEnd(i), b);
        end;
      end;
      Inc(i);
    end;
  end;
end;

{ The '(' that the ')' at i closes, 1 when there is none. }
function PyNcOpenOf(i: Integer): Integer;
var d: Integer;
begin
  d := 0;
  Result := i;
  while Result > 1 do
  begin
    if Tokens[Result].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(d)
    else if Tokens[Result].Kind in [tkLParen, tkLBrack, tkBegin] then Dec(d);
    if d = 0 then Exit;
    Dec(Result);
  end;
end;

{ The topmost base of the class at c, in this file, that has `nm = v` in its body;
  -1 when there is none, or a base binds nm as a def. at: the statement. }
function PySubAttrBase(c: Integer; const nm: AnsiString; lo, depth: Integer; var at: Integer): Integer;
var i, k, a, d, own, up: Integer;
begin
  Result := -1;
  if (depth > 20) or (Tokens[c + 2].Kind <> tkLParen) then Exit;
  for i := c + 3 to PySubClose(c + 2) - 1 do
  begin
    if (Tokens[i].Kind <> tkIdent) or not (Tokens[i - 1].Kind in [tkLParen, tkComma]) or
       not (Tokens[i + 1].Kind in [tkRParen, tkComma]) then Continue;
    a := PySubClassAt(PyLexTokText(i), lo);
    if (a < 0) or (a >= c) or (PySubBody(a) < 0) then Continue;
    own := -1;
    d := 1;
    for k := PySubBody(a) to PyNcEnd(a) - 2 do
      if Tokens[k].Kind = tkIndent then Inc(d)
      else if Tokens[k].Kind = tkDedent then Dec(d)
      else if (d = 1) and PyNcIs(k, nm) and (Tokens[k - 1].Kind <> tkDot) then
        if Tokens[k - 1].Kind = tkFunction then Exit
        else if PyNcLineStart(k, lo) and (own < 0) and ((Tokens[k + 1].Kind = tkAssign) or
             (Tokens[k + 1].Kind = tkColon) and (Tokens[PySubExprEnd(k + 2)].Kind = tkAssign)) then own := k
        else Exit;                { used in the body, or bound twice }
    up := PySubAttrBase(a, nm, lo, depth + 1, at);
    if up >= 0 then begin Result := up; Exit; end;
    if own >= 0 then
    begin
      if (PySubDecorated(a, lo) = a) and not PyNcIs(own + 2, 'property') then begin at := own; Result := a; end;
      Exit;
    end;
  end;
end;

{ Is w the class cls of this file, or one that stands on it? }
function PySubStandsOn(const w, cls: AnsiString; lo, depth: Integer): Boolean;
var c, k: Integer;
begin
  Result := w = cls;
  if Result or (depth > 20) then Exit;
  c := PySubClassAt(w, lo);
  if c < 0 then Exit;
  if Tokens[c + 2].Kind <> tkLParen then Exit;
  for k := c + 3 to PySubClose(c + 2) - 1 do
    if (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind in [tkLParen, tkComma]) then
      if PySubStandsOn(PyLexTokText(k), cls, lo, depth + 1) then begin Result := True; Exit; end;
end;

{ A property over a class attribute of a base:
      class Node:                    class Node:
          weight = 1                     _pxx_pv_weight = 1, and a property weight
      class Dyn(Node):                   that reads and stores it
          @property
          def weight(self): ..
  and `Node.weight` is Node._pxx_pv_weight. What a class between the two assigns
  is PySubOverProps's. Not where the attribute is asked of `cls` or of a class
  that is a value. }
procedure PySubPropsOverAttrs(lo: Integer);
const NL = #10;
var c, i, d, a, at, q: Integer; nm, hid, cls, dl: AnsiString; b: TPyTokBuf; ok, dels: Boolean;
begin
  c := lo;
  while c < TokCount - 5 do
  begin
    if (Tokens[c].Kind <> tkClass) or (Tokens[c + 2].Kind <> tkLParen) or not PyNcLineStart(c, lo) or
       (PySubBody(c) < 0) then begin Inc(c); Continue; end;
    d := 1;
    i := PySubBody(c);
    while i < PyNcEnd(c) - 1 do
    begin
      if Tokens[i].Kind = tkIndent then Inc(d)
      else if Tokens[i].Kind = tkDedent then Dec(d)
      else if (d = 1) and (Tokens[i].Kind = tkFunction) and (Tokens[i - 1].Kind = tkNewline) and
              PySubPropLine(i) then
      begin
        nm := PyLexTokText(i + 1);
        a := PySubAttrBase(c, nm, lo, 0, at);
        ok := a >= 0;
        dels := False;
        if ok then
          for q := lo + 1 to TokCount - 2 do
            if (Tokens[q].Kind = tkDot) and PyNcIs(q + 1, nm) then
              if PyNcIs(q - 1, 'cls') or PyNcIs(q - 1, '__class__') or
                 (Tokens[q - 1].Kind = tkRParen) and PyNcIs(PyNcOpenOf(q - 1) - 1, 'type') then ok := False
              else if PyNcIs(PyNcLineOf(q), 'del') then dels := True;
        if ok then
        begin
          hid := '_pxx_pv_' + nm;
          cls := PyLexTokText(a + 1);
          PyNcSetName(at, hid);
          for q := lo + 1 to TokCount - 3 do
            if (Tokens[q].Kind = tkIdent) and (Tokens[q + 1].Kind = tkDot) and PyNcIs(q + 2, nm) and
               (Tokens[q - 1].Kind <> tkDot) then
              if PySubStandsOn(PyLexTokText(q), cls, lo, 0) then PyNcSetName(q + 2, hid);
          if dels then dl := '    @' + nm + '.deleter' + NL + '    def ' + nm + '(self):' + NL + '        del self.' + hid + NL
          else dl := '';
          PySubSnippet('class X:' + NL + '    @property' + NL + '    def ' + nm + '(self):' + NL +
            '        return self.' + hid + NL + '    @' + nm + '.setter' + NL +
            '    def ' + nm + '(self, _pxxv):' + NL + '        self.' + hid + ' = _pxxv' + NL + dl,
            Tokens[a].Line, b);
          PySubSuiteOnly(b);
          PyTbInsert(PyNcEnd(a) - 1, b);
          c := c + b.N;
          i := i + b.N;
        end;
      end;
      Inc(i);
    end;
    Inc(c);
  end;
end;

{ Has the class at c `@property` over a def nm in its body? }
function PySubPropAt(c: Integer; const nm: AnsiString; lo: Integer): Boolean;
var i, d: Integer;
begin
  Result := False;
  d := 1;
  for i := PySubBody(c) to PyNcEnd(c) - 2 do
    if Tokens[i].Kind = tkIndent then Inc(d)
    else if Tokens[i].Kind = tkDedent then Dec(d)
    else if (d = 1) and (Tokens[i].Kind = tkFunction) and PyNcIs(i + 1, nm) and (Tokens[i - 1].Kind = tkNewline) and
            PySubPropLine(i) then
    begin
      Result := True;
      Exit;
    end;
end;

{ A method over a property of a base, or under one of a subclass: the property
  gives the bound method.
      def p(self): ..       def _pxx_pm_p(self): ..
                            @property
                            def p(self): return self._pxx_pm_p }
procedure PySubMethodsOverProps(lo: Integer);
const NL = #10;
var c, i, d, q: Integer; nm, hid, cls, st: AnsiString; b: TPyTokBuf;

  { has a class over the one at c, in this file, a property nm }
  function UnderProp(c: Integer; const nm: AnsiString): Boolean;
  var k, x: Integer; w: AnsiString;
  begin
    Result := False;
    w := ':' + PyLexTokText(c + 1) + ':';
    if Copy(nm, 1, 2) = '__' then Exit;
    for x := PyNcEnd(c) - 1 to TokCount - 5 do
      if (Tokens[x].Kind = tkClass) and (Tokens[x + 2].Kind = tkLParen) and PyNcLineStart(x, lo) and (PySubBody(x) > 0) then
        for k := x + 3 to PySubClose(x + 2) - 1 do
          if (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind in [tkLParen, tkComma]) and
             (Pos(':' + PyLexTokText(k) + ':', w) > 0) then
          begin
            w := w + PyLexTokText(x + 1) + ':';
            if PySubPropAt(x, nm, lo) then begin Result := True; Exit; end;
            Break;
          end;
  end;

begin
  c := TokCount - 5;
  while c > lo do
  begin
    Dec(c);
    if (Tokens[c].Kind <> tkClass) or not PyNcLineStart(c, lo) or
       (PySubBody(c) < 0) then Continue;
    d := 1;
    i := PySubBody(c);
    while i < PyNcEnd(c) - 1 do
    begin
      if Tokens[i].Kind = tkIndent then Inc(d)
      else if Tokens[i].Kind = tkDedent then Dec(d)
      else if (d = 1) and (Tokens[i].Kind = tkFunction) and PyNcLineStart(i, lo) then
      begin
        nm := PyLexTokText(i + 1);
        if (PySubDecorated(i, lo) = i) and (PyNcEnd(i) > 0) and (PySubOwnDef(c, nm, lo) = i) then
          if PySubBaseProp(c, nm, lo, 0) or UnderProp(c, nm) then
          begin
            hid := '_pxx_pm_' + nm;
            cls := PyLexTokText(c + 1);
            PyNcSetName(i + 1, hid);
            for q := lo + 1 to TokCount - 3 do
              if PyNcIs(q, cls) and (Tokens[q + 1].Kind = tkDot) and PyNcIs(q + 2, nm) and
                 (Tokens[q - 1].Kind <> tkDot) then PyNcSetName(q + 2, hid);
            { `self.p = v` over a method is a field }
            st := '';
            if not PySubBaseProp(c, nm, lo, 0) then
              for q := lo + 1 to TokCount - 3 do
                if (Tokens[q].Kind = tkDot) and PyNcIs(q + 1, nm) and (Tokens[q + 2].Kind = tkAssign) then
                  st := '    @' + nm + '.setter' + NL + '    def ' + nm + '(self, _pxxv):' + NL + '        self.' + hid + ' = _pxxv' + NL;
            PySubSnippet('class X:' + NL + '    @property' + NL + '    def ' + nm + '(self):' + NL +
              '        return self.' + hid + NL + st, Tokens[i].Line, b);
            PySubSuiteOnly(b);
            PyTbInsert(PyNcEnd(i), b);
          end;
      end;
      Inc(i);
    end;
  end;
end;

{ `setattr(o, "x", v)` as a statement is `o.x = v`, which every pass that types
  an attribute reads. As a value inside a class (`lambda self, v: setattr(self,
  "x", v)`) the class gets a method nobody calls that stores an untyped x. }
procedure PySubSetattrLit(lo: Integer);
const NL = #10;
var i, z, c, k, e: Integer; nm, own, recv: AnsiString; ok, hooks: Boolean; b: TPyTokBuf;
begin
  hooks := False;
  for i := lo to TokCount - 3 do
    if Tokens[i].Kind = tkFunction then
      if PyNcIs(i + 1, 'setattr') then Exit
      else if PyNcIs(i + 1, '__setattr__') or PyNcIs(i + 1, '__getattr__') then hooks := True;
  i := lo;
  while i < TokCount - 7 do
  begin
    Inc(i);
    if not PyNcIs(i, 'setattr') or (Tokens[i + 1].Kind <> tkLParen) or (Tokens[i - 1].Kind in [tkDot, tkFunction]) or
       (Tokens[i + 2].Kind <> tkIdent) or (Tokens[i + 3].Kind <> tkComma) or (Tokens[i + 4].Kind <> tkString) or
       (Tokens[i + 5].Kind <> tkComma) then Continue;
    z := PySubClose(i + 1);
    if (z < 0) or (PySubExprEnd(i + 6) <> z) then Continue;
    nm := PyLexTokText(i + 4);
    ok := (nm <> '') and (nm[1] in ['a'..'z', 'A'..'Z', '_']) and (Copy(nm, 1, 2) <> '__');
    for k := 1 to Length(nm) do
      if not (nm[k] in ['a'..'z', 'A'..'Z', '_', '0'..'9']) then ok := False;
    { an object may have a hook: the run-time store asks }
    if not ok or hooks and (PySubClassAt(PyLexTokText(i + 2), lo) < 0) then Continue;
    PySubSnippet(nm + NL, Tokens[i].Line, b);
    if b.T[0].Kind <> tkIdent then Continue;       { a keyword }
    recv := PyLexTokText(i + 2);
    if (PyNcLineStart(i, lo) or (Tokens[i - 1].Kind = tkSemicolon)) and
       (Tokens[z + 1].Kind in [tkNewline, tkEOF, tkSemicolon]) then
    begin
      { a function or a module keeps the run-time store }
      ok := recv <> 'cls';
      for k := lo to TokCount - 3 do
        if (Tokens[k].Kind = tkFunction) and PyNcIs(k + 1, nm) then ok := False   { a property }
        else if (Tokens[k].Kind = tkFunction) and PyNcIs(k + 1, recv) then ok := False
        else if (Tokens[k].Kind = tkUses) then
        begin
          e := k + 1;
          while not (Tokens[e].Kind in [tkNewline, tkEOF]) do
          begin
            if PyNcIs(e, recv) then ok := False;
            Inc(e);
          end;
        end;
      if not ok then Continue;
      RemoveTokens(z, 1);
      PyTbInit(b);
      PyTbAdd(b, tkIdent, recv, Tokens[i].Line);
      PyTbAdd(b, tkDot, '', Tokens[i].Line);
      PyTbAdd(b, tkIdent, nm, Tokens[i].Line);
      PyTbAdd(b, tkAssign, '', Tokens[i].Line);
      RemoveTokens(i, 6);
      PyTbInsert(i, b);
      Continue;
    end;
    if recv <> 'self' then Continue;
    c := i;
    while (c > lo) and not ((Tokens[c].Kind = tkClass) and PyNcLineStart(c, lo) and (PySubBody(c) >= 0) and
                            (PyNcEnd(c) > i)) do Dec(c);
    if Tokens[c].Kind <> tkClass then Continue;
    own := '_pxx_sa_' + nm;
    ok := True;
    for k := PySubBody(c) to PyNcEnd(c) - 2 do
      if (Tokens[k].Kind = tkFunction) and PyNcIs(k + 1, own) then ok := False;
    if not ok then Continue;
    PySubSnippet('class X:' + NL + '    def ' + own + '(self, _pxxv):' + NL +
      '        self.' + nm + ' = _pxxv' + NL, Tokens[i].Line, b);
    PySubSuiteOnly(b);
    PyTbInsert(PyNcEnd(c) - 1, b);
  end;
end;

{ A class or static method that yields: the parser takes a receiver for every
  generator of a class. The body goes ahead of the class, as a function,
      @classmethod                       def _pxxg_7_lex(cls, s): yield ..
      def lex(cls, s): yield ..          class ..  def lex(cls, s): return _pxxg_7_lex(cls, s) }
procedure PySubStaticGens(lo: Integer);
var c, d, i, k, z, h, e, dep, line: Integer; ok, yields: Boolean; g, b: TPyTokBuf; nm, w: AnsiString;
begin
  c := TokCount - 4;
  while c > lo do
  begin
    Dec(c);
    if (Tokens[c].Kind <> tkClass) or not PyNcLineStart(c, lo) or (PySubBody(c) < 0) then Continue;
    d := PyNcEnd(c) - 1;
    while d > PySubBody(c) do
    begin
      Dec(d);
      if (Tokens[d].Kind <> tkFunction) or (Tokens[d + 2].Kind <> tkLParen) or not PyNcLineStart(d, lo) or
         (PySubOuter(d, lo) < 0) or not PySubInClassBody(d, lo) then Continue;
      i := PySubDecorated(d, lo);
      if (i = d) or (Tokens[i + 2].Kind <> tkNewline) or (i + 3 <> d) or
         not (PyNcIs(i + 1, 'classmethod') or PyNcIs(i + 1, 'staticmethod')) then Continue;
      { of this class, not of one inside it }
      k := d;
      while (k > c) and not ((Tokens[k].Kind = tkClass) and PyNcLineStart(k, lo) and (PyNcEnd(k) > d)) do Dec(k);
      if k <> c then Continue;
      z := PySubClose(d + 2);
      h := z;
      while (h < TokCount) and (Tokens[h].Kind <> tkIndent) do Inc(h);
      e := PyNcEnd(d) - 1;                      { its dedent }
      if (e <= h) or (Tokens[e].Kind <> tkDedent) then Continue;
      ok := True;
      yields := False;
      for k := h to e do
        if PyNcIs(k, 'yield') and (Tokens[k - 1].Kind <> tkDot) and (PySubDefOf(k, lo) = d) then yields := True
        else if PyNcIs(k, 'super') or PyNcIs(k, '__class__') then ok := False
        else if Tokens[k].Kind = tkIdent then
        begin
          w := PyLexTokText(k);
          if (Copy(w, 1, 2) = '__') and (Copy(w, Length(w) - 1, 2) <> '__') then ok := False;
        end;
      if not ok or not yields then Continue;
      line := Tokens[d].Line;
      nm := '_pxxg_' + AIntToStr(line) + '_' + PyLexTokText(d + 1);
      PyTbInit(g);
      PyTbInit(b);
      PyTbAdd(b, tkIndent, '', line);
      PyTbAdd(b, tkExit, 'return', line);
      PyTbAdd(b, tkIdent, nm, line);
      PyTbAdd(b, tkLParen, '', line);
      PyTbTok(g, Tokens[d]);
      PyTbAdd(g, tkIdent, nm, line);
      PyTbAdd(g, tkLParen, '', line);
      dep := 0;
      for k := d + 3 to z - 1 do
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(dep)
        else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(dep)
        else if (dep = 0) and (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind in [tkLParen, tkComma, tkStar]) and
                ((Tokens[k - 1].Kind <> tkStar) or (Tokens[k - 2].Kind in [tkLParen, tkComma, tkStar])) then
        begin
          PyTbTok(g, Tokens[k]);
          PyTbAdd(g, tkComma, '', line);
          PyTbTok(b, Tokens[k]);
          PyTbAdd(b, tkComma, '', line);
        end;
      if b.N > 4 then begin Dec(b.N); Dec(g.N); end;
      PyTbAdd(b, tkRParen, '', line);
      PyTbAdd(b, tkNewline, '', line);
      PyTbAdd(b, tkDedent, '', line);
      PyTbAdd(g, tkRParen, '', line);
      PyTbAdd(g, tkColon, '', line);
      PyTbAdd(g, tkNewline, '', line);
      for k := h to e do PyTbTok(g, Tokens[k]);
      RemoveTokens(h, e + 1 - h);
      PyTbInsert(h, b);
      { `-> Iterator[int]` is what a generator says; the call may stay untyped }
      for k := z + 1 to h - 1 do
        if Tokens[k].Kind = tkColon then
        begin
          if k > z + 1 then RemoveTokens(z + 1, k - z - 1);
          Break;
        end;
      { ahead of the outermost class it is in }
      i := c;
      for k := c - 1 downto lo do
        if (Tokens[k].Kind = tkClass) and PyNcLineStart(k, lo) and (PyNcEnd(k) > c) and PySubInClassBody(i, lo) then i := k;
      i := PySubDecorated(i, lo);
      PyTbInsert(i, g);
      c := c + g.N;
      d := d + g.N;
    end;
  end;
end;

{ `def __neg__(self, context=None)`: the run time calls such a method with the
  object alone, so one that takes no more goes beside it:
      def _pxxn__neg__(self): return self.__neg__(None) }
procedure PySubDunderTwins(lo: Integer);
var i, k, c, d, line: Integer; w: AnsiString; ok: Boolean; b, t: TPyTokBuf;
begin
  i := TokCount - 5;
  while i > lo do
  begin
    Dec(i);
    if (Tokens[i].Kind <> tkFunction) or (Tokens[i + 2].Kind <> tkLParen) or (Tokens[i + 3].Kind <> tkIdent) or
       (Tokens[i + 4].Kind <> tkComma) then Continue;
    w := PyLexTokText(i + 1);
    if Pos(':' + w + ':', ':__neg__:__pos__:__abs__:__invert__:__len__:__bool__:__str__:__repr__:__hash__:__int__:__float__:__index__:__iter__:__next__:') <= 0 then Continue;
    if not PyNcLineStart(i, lo) or not PySubInClassBody(i, lo) or (PySubDecorated(i, lo) <> i) then Continue;
    { every other parameter has a default or a star }
    c := PySubClose(i + 2);
    ok := True;
    d := 0;
    k := i + 5;
    while k < c do
    begin
      if (Tokens[k - 1].Kind = tkComma) and (Tokens[k].Kind = tkIdent) then
      begin
        d := PySubExprEnd(k);
        while (d < c) and not (Tokens[d].Kind in [tkComma, tkAssign]) do Inc(d);
        if Tokens[d].Kind <> tkAssign then ok := False;
        k := d;
        while (k < c) and (Tokens[k].Kind <> tkComma) do
          if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then k := PySubClose(k) + 1 else Inc(k);
      end;
      Inc(k);
    end;
    if not ok then Continue;
    line := Tokens[i].Line;
    { with the first default written out: `self.__repr__()` is repr(self) }
    d := i + 5;
    if Tokens[d].Kind <> tkIdent then Continue;
    while Tokens[d].Kind <> tkAssign do Inc(d);
    PyTbInit(b);
    if (w = '__repr__') or (w = '__str__') then
      PySubSnippet('def _pxxn' + w + '(self) -> str: return self.' + w + '(0)' + #10, line, b)
    else PySubSnippet('def _pxxn' + w + '(self): return self.' + w + '(0)' + #10, line, b);
    while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
    PyTbInit(t);
    for k := 0 to b.N - 1 do
      if b.T[k].Kind <> tkInteger then PyTbTok(t, b.T[k])
      else
      begin
        Inc(d);
        while (d < c) and (Tokens[d].Kind <> tkComma) do
        begin
          c := d;
          if Tokens[d].Kind in [tkLParen, tkLBrack, tkBegin] then c := PySubClose(d);
          while d <= c do begin PyTbTok(t, Tokens[d]); Inc(d); end;
          c := PySubClose(i + 2);
        end;
      end;
    PyTbInsert(i, t);
  end;
end;

{ `a, xs[i:] = 1, []` -> `a, _pxxsl_5 = 1, []; xs[i:] = _pxxsl_5`. }
procedure PySubSliceTargets(lo: Integer);
var i, k, a, e, eq, z, line: Integer; commas, slices: Integer; c: Integer; nm: AnsiString; b, one: TPyTokBuf;

  { the last bracket of the target [a, e) holds a colon of its own }
  function IsSlice(a, e: Integer): Boolean;
  var j, d: Integer;
  begin
    Result := False;
    if Tokens[e - 1].Kind <> tkRBrack then Exit;
    d := 0;
    j := e - 1;
    while j > a do
    begin
      if Tokens[j].Kind in [tkRBrack, tkRParen, tkEnd] then Inc(d)
      else if Tokens[j].Kind in [tkLBrack, tkLParen, tkBegin] then
      begin
        Dec(d);
        if d = 0 then Exit;
      end
      else if (d = 1) and (Tokens[j].Kind = tkColon) then begin Result := True; Exit; end;
      Dec(j);
    end;
  end;

begin
  i := TokCount - 5;
  while i > lo do
  begin
    Dec(i);
    if (i < 1) or (Tokens[i].Kind <> tkIdent) or
       not (Tokens[i - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon]) then Continue;
    { its targets, up to the first `=` }
    a := i;
    commas := 0;
    slices := 0;
    eq := -1;
    while True do
    begin
      if Tokens[a].Kind = tkStar then Inc(a);
      if Tokens[a].Kind <> tkIdent then Break;
      e := PySubExprEnd(a);
      if IsSlice(a, e) then Inc(slices);
      if Tokens[e].Kind = tkAssign then begin eq := e; Break; end;
      if Tokens[e].Kind <> tkComma then Break;
      Inc(commas);
      a := e + 1;
    end;
    if (eq < 0) or (slices = 0) or (commas = 0) then Continue;
    z := eq;
    c := 0;
    while (z < TokCount) and not ((c = 0) and (Tokens[z].Kind in [tkNewline, tkSemicolon])) do
    begin
      if Tokens[z].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(c)
      else if Tokens[z].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(c);
      Inc(z);
    end;
    line := Tokens[i].Line;
    PyTbInit(b);
    a := i;
    while a < eq do
    begin
      if Tokens[a].Kind = tkStar then Inc(a);
      e := PySubExprEnd(a);
      if IsSlice(a, e) then
      begin
        nm := '_pxxsl_' + AIntToStr(line) + '_' + AIntToStr(b.N);
        PyTbAdd(b, tkSemicolon, '', line);
        for k := a to e - 1 do PyTbTok(b, Tokens[k]);
        PyTbAdd(b, tkAssign, '', line);
        PyTbAdd(b, tkIdent, nm, line);
        PyTbInit(one);
        PyTbAdd(one, tkIdent, nm, line);
        RemoveTokens(a, e - a);
        PyTbInsert(a, one);
        eq := eq - (e - a) + 1;
        z := z - (e - a) + 1;
        e := a + 1;
      end;
      a := e + 1;
    end;
    PyTbInsert(z, b);
  end;
end;

{ `m[a:, 1]` -> `m[slice(a, None), 1]`, and `f(x).t[i, j]` -> `f(x).t[(i, j)]`. }
procedure PySubSliceKeys(lo: Integer);
var i, a, e, c, d, line, cuts: Integer; from0: Boolean; b: TPyTokBuf;
begin
  i := TokCount - 4;
  while i > lo do
  begin
    Dec(i);
    if Tokens[i].Kind <> tkLBrack then Continue;
    if PySliceInKeyTuple(i) then
    begin
    a := i + 1;
    while True do
    begin
      { one element [a, e) }
      d := 0;
      cuts := 0;
      e := a;
      while e < TokCount do
      begin
        { `[lambda a, b: x]`: that colon and those commas are the lambda's }
        if PyNcIs(e, 'lambda') then e := PyLambdaColon(e)
        else if Tokens[e].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
        else if Tokens[e].Kind in [tkRParen, tkRBrack, tkEnd] then
        begin
          if d = 0 then Break;
          Dec(d);
        end
        else if d = 0 then
          if Tokens[e].Kind = tkComma then Break
          else if Tokens[e].Kind = tkColon then
            if Tokens[e + 1].Kind <> tkAssign then Inc(cuts);
        Inc(e);
      end;
      if cuts in [1, 2] then
      begin
        line := Tokens[a].Line;
        PyTbInit(b);
        PyTbAdd(b, tkIdent, 'slice', line);
        PyTbAdd(b, tkLParen, '', line);
        d := 0;
        from0 := True;               { nothing yet since the last colon }
        for c := a to e - 1 do
        begin
          if (d = 0) and (Tokens[c].Kind = tkColon) and (Tokens[c + 1].Kind <> tkAssign) then
          begin
            if from0 then PyTbAdd(b, tkNil, 'None', line);
            PyTbAdd(b, tkComma, '', line);
            from0 := True;
            Continue;
          end;
          if Tokens[c].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
          else if Tokens[c].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d);
          PyTbTok(b, Tokens[c]);
          from0 := False;
        end;
        if from0 then PyTbAdd(b, tkNil, 'None', line);
        PyTbAdd(b, tkRParen, '', line);
        RemoveTokens(a, e - a);
        PyTbInsert(a, b);
        e := a + b.N;
      end;
      if Tokens[e].Kind <> tkComma then Break;
      a := e + 1;
    end;
    end;
    a := i - 1;
    while (a > lo + 1) and (Tokens[a].Kind = tkIdent) and (Tokens[a - 1].Kind = tkDot) do a := a - 2;
    if (a > lo) and (Tokens[a].Kind in [tkRParen, tkRBrack]) then
    begin
      e := PySubClose(i);
      if PySubExprEnd(i + 1) < e then
        if (Tokens[PySubExprEnd(i + 1)].Kind = tkComma) then
        begin
          line := Tokens[i].Line;
          PyTbInit(b);
          PyTbAdd(b, tkRParen, '', line);
          PyTbInsert(e, b);
          PyTbInit(b);
          PyTbAdd(b, tkLParen, '', line);
          PyTbInsert(i + 1, b);
        end;
    end;
  end;
end;

{ Is there an `x.nm.attr`? }
function PySubReadsThrough(const nm: AnsiString; lo: Integer): Boolean;
var i: Integer;
begin
  Result := True;
  for i := lo + 2 to TokCount - 3 do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i - 1].Kind = tkDot) and (Tokens[i + 1].Kind = tkDot) then
      if PyNcIs(i, nm) then Exit;
  Result := False;
end;

{ In `class D(dict)`, `dict.update(self, x)` -> `super().update(x)`, and
  `super().update(*a, **k)`, the same for __init__, -> `super().update(dict(*a, **k))`. }
procedure PySubOwnContainerBase(lo: Integer);
var i, d, c, k, e, line: Integer; named, star: Boolean; b: TPyTokBuf;
begin
  i := TokCount - 5;
  while i > lo do
  begin
    Dec(i);
    if (i < 1) or (Tokens[i].Kind <> tkIdent) or (Tokens[i - 1].Kind = tkDot) then Continue;
    named := (Tokens[i + 1].Kind = tkDot) and (Tokens[i + 3].Kind = tkLParen) and
             (PyNcIs(i, 'dict') or PyNcIs(i, 'list') or PyNcIs(i, 'set') or PyNcIs(i, 'tuple') or PyNcIs(i, 'bytes') or
              PyNcIs(i, 'bytearray') or PyNcIs(i, 'frozenset') or PyNcIs(i, 'deque')) and PyNcIs(i + 4, 'self') and
             (Tokens[i + 5].Kind in [tkComma, tkRParen]);
    if not named then
      if not PyNcIs(i, 'super') or (Tokens[i + 1].Kind <> tkLParen) or (Tokens[i + 2].Kind <> tkRParen) or
         (Tokens[i + 3].Kind <> tkDot) or (Tokens[i + 5].Kind <> tkLParen) then Continue;
    d := PySubOuter(i, lo);
    if d < 0 then Continue;
    if Tokens[d].Kind <> tkFunction then Continue;
    c := PySubOuter(d, lo);
    if c < 0 then Continue;
    if (Tokens[c].Kind <> tkClass) or (Tokens[c + 2].Kind <> tkLParen) or (Tokens[c + 4].Kind <> tkRParen) then Continue;
    line := Tokens[i].Line;
    if named then
    begin
      if not PyOwnSame(c + 3, i) then Continue;
      if Tokens[i + 5].Kind = tkComma then RemoveTokens(i + 4, 2) else RemoveTokens(i + 4, 1);
      PyTbInit(b);
      PyTbAdd(b, tkIdent, 'super', line);
      PyTbAdd(b, tkLParen, '', line);
      PyTbAdd(b, tkRParen, '', line);
      RemoveTokens(i, 1);
      PyTbInsert(i, b);
    end;
    if not PyNcIs(c + 3, 'dict') or not (PyNcIs(i + 4, 'update') or PyNcIs(i + 4, '__init__')) then Continue;
    e := PySubClose(i + 5);
    star := False;
    k := i + 6;
    while k < e do
    begin
      if Tokens[k].Kind = tkStar then star := True
      else if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkAssign) then star := True;
      k := PySubExprEnd(k) + 1;
    end;
    if not star then Continue;
    PyTbInit(b);
    PyTbAdd(b, tkRParen, '', line);
    PyTbInsert(e, b);
    PyTbInit(b);
    PyTbAdd(b, tkIdent, 'dict', line);
    PyTbAdd(b, tkLParen, '', line);
    PyTbInsert(i + 6, b);
  end;
end;

{ `dict(*a, **k)` -> `pydict_star([*a], {**k})`, a keyword v=1 among them as
  `"v": 1` in the braces. }
procedure PySubDictStar(lo: Integer);
var i, c, a, e, line: Integer; star: Boolean; p, kw: TPyTokBuf;
begin
  i := TokCount - 3;
  while i > lo do
  begin
    Dec(i);
    if (i < 1) or (Tokens[i].Kind <> tkIdent) or (Tokens[i + 1].Kind <> tkLParen) or
       (Tokens[i - 1].Kind in [tkDot, tkFunction]) or not PyNcIs(i, 'dict') then Continue;
    c := PySubClose(i + 1);
    line := Tokens[i].Line;
    PyTbInit(p);
    PyTbInit(kw);
    PyTbAdd(p, tkIdent, 'pydict_star', line);
    PyTbAdd(p, tkLParen, '', line);
    PyTbAdd(p, tkLBrack, '', line);
    PyTbAdd(kw, tkBegin, '', line);
    star := False;
    a := i + 2;
    while a < c do
    begin
      if (Tokens[a].Kind = tkStar) and (Tokens[a + 1].Kind = tkStar) then
      begin
        e := PySubExprEnd(a + 2);
        while a < e do begin PyTbTok(kw, Tokens[a]); Inc(a); end;
        PyTbAdd(kw, tkComma, '', line);
      end
      else if (Tokens[a].Kind = tkIdent) and (Tokens[a + 1].Kind = tkAssign) then
      begin
        e := PySubExprEnd(a + 2);
        PyTbAdd(kw, tkString, PyLexTokText(a), line);
        PyTbAdd(kw, tkColon, '', line);
        a := a + 2;
        while a < e do begin PyTbTok(kw, Tokens[a]); Inc(a); end;
        PyTbAdd(kw, tkComma, '', line);
      end
      else
      begin
        if Tokens[a].Kind = tkStar then star := True;
        e := PySubExprEnd(a + Ord(Tokens[a].Kind = tkStar));
        while a < e do begin PyTbTok(p, Tokens[a]); Inc(a); end;
        PyTbAdd(p, tkComma, '', line);
      end;
      a := e + 1;
    end;
    if not star then Continue;
    PyTbAdd(p, tkRBrack, '', line);
    PyTbAdd(p, tkComma, '', line);
    PyTbCat(p, kw);
    PyTbAdd(p, tkEnd, '', line);
    PyTbAdd(p, tkRParen, '', line);
    RemoveTokens(i, c + 1 - i);
    PyTbInsert(i, p);
  end;
end;

{ `yield e, *rest` -> `yield (e, *rest)`; the same after `return`. }
procedure PySubStarredResults(lo: Integer);
var i, k, e, line: Integer; star: Boolean; b: TPyTokBuf;
begin
  i := TokCount - 3;
  while i > lo do
  begin
    Dec(i);
    if Tokens[i].Kind = tkIdent then
    begin
      if not PyNcIs(i, 'yield') or (Tokens[i - 1].Kind = tkDot) then Continue;
    end
    else if Tokens[i].Kind <> tkExit then Continue;
    if Tokens[i + 1].Kind in [tkNewline, tkSemicolon, tkRParen, tkComma, tkAssign] then Continue;
    star := Tokens[i + 1].Kind = tkStar;
    e := i + 1;
    k := 0;
    while True do
    begin
      if Tokens[e].Kind = tkStar then Inc(e);
      e := PySubExprEnd(e);
      if Tokens[e].Kind <> tkComma then Break;
      Inc(k);
      if Tokens[e + 1].Kind = tkStar then star := True;
      if Tokens[e + 1].Kind in [tkNewline, tkSemicolon, tkRParen] then begin Inc(e); Break; end;
      Inc(e);
    end;
    if not star or (k = 0) or not (Tokens[e].Kind in [tkNewline, tkSemicolon, tkRParen]) then Continue;
    line := Tokens[i].Line;
    PyTbInit(b);
    PyTbAdd(b, tkRParen, '', line);
    PyTbInsert(e, b);
    PyTbInit(b);
    PyTbAdd(b, tkLParen, '', line);
    PyTbInsert(i + 1, b);
  end;
end;

{ In a class body `get = partialmethod(route, 1, methods=("GET",))` is
      def get(self, *_pxxa, **_pxxk):
          return App.route(self, 1, *_pxxa, **{"methods": ("GET",), **_pxxk}) }
procedure PySubPartialMethods(lo: Integer);
var i, a, f, c, e, k, line, kws: Integer; cls: AnsiString; b, kw: TPyTokBuf;
begin
  i := TokCount - 5;
  while i > lo do
  begin
    Dec(i);
    if (Tokens[i].Kind <> tkIdent) or (Tokens[i + 1].Kind <> tkAssign) then Continue;
    a := i + 2;
    if PyNcIs(a, 'functools') and (Tokens[a + 1].Kind = tkDot) then a := a + 2;
    if not PyNcIs(a, 'partialmethod') or (Tokens[a + 1].Kind <> tkLParen) or (Tokens[a + 2].Kind <> tkIdent) or
       not (Tokens[a + 3].Kind in [tkComma, tkRParen]) then Continue;
    if not (PyNcLineStart(i, lo) or (Tokens[i - 1].Kind = tkSemicolon)) or not PySubInClassBody(i, lo) then Continue;
    c := PySubClose(a + 1);
    if not (Tokens[c + 1].Kind in [tkNewline, tkSemicolon]) then Continue;
    if Tokens[i - 1].Kind = tkSemicolon then Tokens[i - 1].Kind := tkNewline;
    { the function itself, not what a subclass has under the name }
    k := PySubOuter(i, lo);
    cls := 'self';
    if k >= 0 then
      if (Tokens[k].Kind = tkClass) and (PySubOuter(k, lo) < 0) then cls := PyLexTokText(k + 1);
    line := Tokens[i].Line;
    f := a + 2;
    PyTbInit(b);
    PyTbInit(kw);
    PySubSnippet('def ' + PyLexTokText(i) + '(self, *_pxxa, **_pxxk):' + #10 + '    return ' + cls + '.' + PyLexTokText(f) + '(self, 0)' + #10, line, b);
    while b.T[b.N - 1].Kind <> tkInteger do Dec(b.N);
    Dec(b.N);
    if cls = 'self' then b.N := b.N - 2;
    kws := 0;
    e := f + 2;
    while e < c do
    begin
      a := e;
      if (Tokens[a].Kind = tkIdent) and (Tokens[a + 1].Kind = tkAssign) then
      begin
        e := PySubExprEnd(a + 2);
        PyTbAdd(kw, tkString, PyLexTokText(a), line);
        PyTbAdd(kw, tkColon, '', line);
        a := a + 2;
        while a < e do begin PyTbTok(kw, Tokens[a]); Inc(a); end;
        PyTbAdd(kw, tkComma, '', line);
        Inc(kws);
      end
      else
      begin
        e := PySubExprEnd(a);
        while a < e do begin PyTbTok(b, Tokens[a]); Inc(a); end;
        PyTbAdd(b, tkComma, '', line);
      end;
      Inc(e);
    end;
    PyTbAdd(b, tkStar, '', line);
    PyTbAdd(b, tkIdent, '_pxxa', line);
    PyTbAdd(b, tkComma, '', line);
    PyTbAdd(b, tkStar, '', line);
    PyTbAdd(b, tkStar, '', line);
    if kws > 0 then
    begin
      PyTbAdd(b, tkBegin, '', line);
      PyTbCat(b, kw);
      PyTbAdd(b, tkStar, '', line);
      PyTbAdd(b, tkStar, '', line);
    end;
    PyTbAdd(b, tkIdent, '_pxxk', line);
    if kws > 0 then PyTbAdd(b, tkEnd, '', line);
    PyTbAdd(b, tkRParen, '', line);
    PyTbAdd(b, tkNewline, '', line);
    PyTbAdd(b, tkDedent, '', line);
    RemoveTokens(i, c + 2 - i);
    PyTbInsert(i, b);
  end;
end;

{ --- what dataclasses.fields() tells, and C.x of a field with a default --------

      @dataclass                         _pxxdd_4_b = mk() + 1
      class C:                           @dataclass
          a: int                         class C:
          b: int = mk() + 1       ->         a: int
          c: str = column("n")               b: int = _pxxdd_4_b
                                             c: str = field(default_factory=lambda: _pxxdc.value(_pxxdd_5_c, "C"))
                                         _pxxdc.note(C, "b", int, _pxxdc.field(default=_pxxdd_4_b))   ..

  The notes only in a program that asks for more than a field's name; `column`
  is a def of the module with `return field(..)`. C.b is the default's name. }

{ `from dataclasses import nm`: the name comes from _pxxdc instead }
procedure PySubDcTake(lo: Integer; const nm: AnsiString);
var i, j, n: Integer; own: AnsiString; b: TPyTokBuf;
begin
  i := lo;
  while i < TokCount - 3 do
  begin
    if PyNcIs(i, 'dataclasses') and (Tokens[i + 1].Kind = tkDot) and PyNcIs(i + 2, nm) and
       ((i = lo) or (Tokens[i - 1].Kind <> tkDot)) then
      PyNcSetName(i, '_pxxdc');
    if (nm = 'fields') and PyNcIs(i, 'pydc_fields') then
    begin
      PyNcSetName(i, 'fields');
      PySubSnippet('_pxxdc.x' + #10, Tokens[i].Line, b);
      b.N := 2;
      PyTbInsert(i, b);
    end;
    if PyNcIs(i, 'from') and PyNcIs(i + 1, 'dataclasses') and (Tokens[i + 2].Kind = tkUses) and PyNcLineStart(i, lo) then
    begin
      j := i + 3;
      while (j < TokCount - 1) and ((Tokens[j].Kind in [tkIdent, tkLParen, tkComma]) or
            (Tokens[j].Kind = tkNewline) and (Tokens[j - 1].Kind in [tkLParen, tkComma])) do
      begin
        if PyNcIs(j, nm) and (Tokens[j - 1].Kind <> tkIdent) then
        begin
          own := nm;
          n := 1;
          if PyNcIs(j + 1, 'as') then begin own := PyLexTokText(j + 2); n := 3; end;
          if Tokens[j + n].Kind = tkComma then RemoveTokens(j, n + 1)
          else if Tokens[j - 1].Kind = tkComma then RemoveTokens(j - 1, n + 1)
          else
          begin
            { it was the only one }
            n := i;
            while Tokens[n].Kind <> tkNewline do Inc(n);
            RemoveTokens(i, n + 1 - i);
          end;
          PySubSnippet('from _pxxdc import ' + nm + ' as ' + own + #10, Tokens[i].Line, b);
          if own = nm then PySubSnippet('from _pxxdc import ' + nm + #10, Tokens[i].Line, b);
          PySubInsertTop(i, lo, b);
          i := i + b.N;
          Break;
        end;
        Inc(j);
      end;
    end;
    Inc(i);
  end;
end;

procedure PySubDcInfo(lo: Integer);
const NL = #10;
var i, k, c, d, d0, p, q, anE, last, line, at, nRen: Integer;
    makers, reads, w, nm, cn, ty: AnsiString;
    info, future, any, used, isField: Boolean;
    pre, notes, b, note, val, ann: TPyTokBuf;
    renCls, renNm, renTo: array of AnsiString;

  { t, with x in the place of the integer n }
  procedure Fill(var o: TPyTokBuf; const t: TPyTokBuf; n: Integer; const x: TPyTokBuf);
  var g, h: Integer;
  begin
    for g := 0 to t.N - 1 do
      if t.T[g].Kind = tkEOF then Break
      else if (t.T[g].Kind = tkInteger) and (t.T[g].IVal = n) then
        for h := 0 to x.N - 1 do PyTbTok(o, x.T[h])
      else PyTbTok(o, t.T[g]);
  end;

  { an expression as a snippet, without the end of its line }
  procedure Expr(const t: AnsiString; var o: TPyTokBuf);
  begin
    PySubSnippet(t + NL, line, o);
    while (o.N > 0) and (o.T[o.N - 1].Kind in [tkNewline, tkEOF, tkDedent]) do Dec(o.N);
  end;

  { p..e-1 worked out once, ahead of the class: its name takes its place }
  function Ahead(from, till: Integer; const pfx: AnsiString): AnsiString;
  var g: Integer; x: TPyTokBuf;
  begin
    Result := pfx + AIntToStr(line) + '_' + nm;
    PyTbAdd(pre, tkIdent, Result, line);
    PyTbAdd(pre, tkAssign, '', line);
    for g := from to till - 1 do PyTbTok(pre, Tokens[g]);
    PyTbAdd(pre, tkNewline, '', line);
    PyTbInit(x);
    PyTbAdd(x, tkIdent, Result, line);
    RemoveTokens(from, till - from);
    PyTbInsert(from, x);
  end;

  { does from..till-1 name something the class body binds? }
  function OfClass(from, till: Integer): Boolean;
  var g, h: Integer;
  begin
    Result := True;
    for g := from to till - 1 do
      if (Tokens[g].Kind = tkIdent) and (Tokens[g - 1].Kind <> tkDot) then
        for h := PySubBody(c) to from - 3 do
          if PyNcLineStart(h, lo) and (Tokens[h + 1].Kind in [tkColon, tkAssign]) and PyOwnSame(g, h) then Exit
          else if (Tokens[h].Kind = tkFunction) and PyOwnSame(g, h + 1) then Exit;
    Result := False;
  end;

  { the default at from..till-1; the name it got in w when C.nm can be that }
  procedure Default(from, till: Integer);
  var lit, rd: Boolean;
  begin
    lit := (till = from + 1) and (Tokens[from].Kind <> tkIdent) or
           (till = from + 2) and (Tokens[from].Kind = tkMinus) and (Tokens[from + 1].Kind in [tkInteger, tkFloat]);
    rd := Pos(':' + nm + ':', reads) > 0;
    if OfClass(from, till) or not (rd or info and not lit) then Exit;
    w := Ahead(from, till, '_pxxdd_');
    if rd then
    begin
      Inc(nRen);
      SetLength(renCls, nRen);
      SetLength(renNm, nRen);
      SetLength(renTo, nRen);
      renCls[nRen - 1] := cn;
      renNm[nRen - 1] := nm;
      renTo[nRen - 1] := w;
    end;
  end;

  { the end of the statement at i, its line's or a semicolon }
  function StEnd(i: Integer): Integer;
  var z: Integer;
  begin
    Result := PySubLineEnd(i);
    z := PySubTop(i, Result, tkSemicolon, '');
    if z >= 0 then Result := z;
  end;

  { the end of the argument value at from }
  function ArgEnd(from, close: Integer): Integer;
  begin
    if PyNcIs(from, 'lambda') then from := PySubTop(from + 1, close, tkColon, '') + 1;
    Result := PySubTop(from, close, tkComma, '');
    if Result < 0 then Result := close;
  end;

begin
  k := lo;
  while (k < TokCount) and not PyNcIs(k, 'dataclasses') do Inc(k);
  if k >= TokCount then Exit;
  future := False;
  info := False;
  any := False;
  nRen := 0;
  makers := ':';
  for i := lo + 1 to TokCount - 3 do
    if Tokens[i].Kind = tkDot then
    begin
      if PyNcIs(i + 1, 'default') or PyNcIs(i + 1, 'default_factory') or PyNcIs(i + 1, 'metadata') or
         PyNcIs(i + 1, 'type') or PyNcIs(i + 1, 'kw_only') or PyNcIs(i + 1, 'init') or PyNcIs(i + 1, 'compare') then any := True
      else if PyNcIs(i + 1, 'fields') and PyNcIs(i - 1, 'dataclasses') then info := True;
    end
    else if PyNcIs(i, 'fields') and PySubImports(lo, 'dataclasses', 'fields') or PyNcIs(i, 'pydc_fieldmap') then info := True
    else if PyNcIs(i, '__future__') and (Tokens[i + 1].Kind = tkUses) and PyNcIs(i + 2, 'annotations') then future := True
    else if (Tokens[i].Kind = tkExit) and
            (PyNcIs(i + 1, 'field') and (Tokens[i + 2].Kind = tkLParen) and PySubImports(lo, 'dataclasses', 'field') or
             PyNcIs(i + 1, 'dataclasses') and (Tokens[i + 2].Kind = tkDot) and PyNcIs(i + 3, 'field')) then
    begin
      d := PySubDefOf(i, lo);
      if (d >= 0) and (PySubOuter(d, lo) < 0) then
      begin
        makers := makers + PyLexTokText(d + 1) + ':';
        if PyNcIs(i + 1, 'field') then PyNcSetName(i + 1, '_pxxdf') else PyNcSetName(i + 1, '_pxxdc');
      end;
    end;
  info := info and any or (makers <> ':');
  used := info;
  for c := TokCount - 5 downto lo do
  begin
    if (Tokens[c].Kind <> tkClass) or not PyNcLineStart(c, lo) or (PyNcEnd(c) < 0) or PySubInClassBody(c, lo) then Continue;
    d0 := PySubDecorated(c, lo);
    k := d0;
    while (k < c) and not PyNcIs(k, 'dataclass') do Inc(k);
    if k >= c then Continue;
    cn := PyLexTokText(c + 1);
    reads := ':';
    for i := lo + 1 to TokCount - 4 do
      if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkDot) and (Tokens[i + 2].Kind = tkIdent) and
         (Tokens[i - 1].Kind <> tkDot) and PyOwnSame(i, c + 1) then reads := reads + PyLexTokText(i + 2) + ':';
    { a store makes it a variable }
    for i := lo + 1 to TokCount - 4 do
      if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkDot) and PyOwnSame(i, c + 1) and (Tokens[i - 1].Kind <> tkDot) and
         ((Tokens[i + 3].Kind = tkAssign) or (Tokens[i + 4].Kind = tkAssign) or PyNcIs(i - 1, 'del')) then
        while Pos(':' + PyLexTokText(i + 2) + ':', reads) > 0 do
          Delete(reads, Pos(':' + PyLexTokText(i + 2) + ':', reads), Length(PyLexTokText(i + 2)) + 1);
    if not info and (reads = ':') then Continue;
    PyTbInit(pre);
    PyTbInit(notes);
    d := 0;
    i := PySubBody(c);
    while i < PyNcEnd(c) - 1 do
    begin
      if Tokens[i].Kind = tkIndent then Inc(d)
      else if Tokens[i].Kind = tkDedent then Dec(d);
      if (d <> 0) or (Tokens[i].Kind <> tkIdent) or (Tokens[i + 1].Kind <> tkColon) or
         not (Tokens[i - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon]) then
      begin Inc(i); Continue; end;
      nm := PyLexTokText(i);
      line := Tokens[i].Line;
      last := StEnd(i);
      anE := PySubTop(i + 2, last, tkAssign, '');
      if anE < 0 then anE := last;
      isField := True;
      ty := '';
      for k := i + 2 to anE - 1 do
      begin
        if PyNcIs(k, 'ClassVar') or PyNcIs(k, 'KW_ONLY') or PyNcIs(k, 'InitVar') then isField := False;
        ty := ty + PyHdrTokText(k);
      end;
      if not isField then begin i := last; Continue; end;
      { its type: a plain name is the class, the rest the text of it }
      PyTbInit(ann);
      if not future and (anE = i + 3) and (Tokens[i + 2].Kind in [tkIdent, tkNil]) and not PyNcIs(i + 2, 'Any') and
         not PyNcIs(i + 2, 'List') and not PyNcIs(i + 2, 'Dict') and not PyNcIs(i + 2, 'Callable') then
        PyTbTok(ann, Tokens[i + 2])
      else
      begin
        if Tokens[i + 2].Kind = tkString then ty := PyLexTokText(i + 2)
        else if (ty = 'Any') and not future then ty := 'typing.Any';
        PyTbAdd(ann, tkString, ty, line);
      end;
      w := '';
      p := anE + 1;
      q := p;
      if (anE < last) and PyNcIs(q, 'dataclasses') and (Tokens[q + 1].Kind = tkDot) then q := q + 2;
      PyTbInit(val);
      if anE = last then Expr('_pxxdc.field()', val)
      else if PyNcIs(q, 'field') and (Tokens[q + 1].Kind = tkLParen) then
      begin
        k := q + 2;
        while k < PySubClose(q + 1) do
        begin
          if PyNcIs(k, 'default') then Default(k + 2, ArgEnd(k + 2, PySubClose(q + 1)))
          else if PyNcIs(k, 'default_factory') and PyNcIs(k + 2, 'lambda') and info and
                  not OfClass(k + 2, ArgEnd(k + 2, PySubClose(q + 1))) then
            Ahead(k + 2, ArgEnd(k + 2, PySubClose(q + 1)), '_pxxdl_');
          k := ArgEnd(k + 2, PySubClose(q + 1)) + 1;
        end;
        PyTbAdd(val, tkIdent, '_pxxdc', line);
        PyTbAdd(val, tkDot, '', line);
        for k := q to PySubClose(q + 1) do PyTbTok(val, Tokens[k]);
      end
      else if (Tokens[p].Kind = tkIdent) and (Tokens[p + 1].Kind = tkLParen) and (PySubClose(p + 1) = last - 1) and
              (Pos(':' + PyLexTokText(p) + ':', makers) > 0) then
      begin
        ty := Ahead(p, last, '_pxxdm_');
        RemoveTokens(p, 1);
        Expr('field(default_factory=lambda: _pxxdc.value(' + ty + ', "' + cn + '"))', b);
        PyTbInsert(p, b);
        PyTbAdd(val, tkIdent, ty, line);
      end
      else
      begin
        Default(p, last);
        Expr('_pxxdc.field(default=1)', b);
        PyTbInit(note);
        for k := p to StEnd(i) - 1 do PyTbTok(note, Tokens[k]);
        Fill(val, b, 1, note);
      end;
      if info then
      begin
        PySubSnippet('_pxxdc.note(' + cn + ', "' + nm + '", 1, 2)' + NL, line, b);
        PyTbInit(note);
        Fill(note, b, 2, val);
        { the type last: a 1 in the default is not its place }
        for k := 0 to note.N - 1 do
          if k = 8 then
            for p := 0 to ann.N - 1 do PyTbTok(notes, ann.T[p])
          else PyTbTok(notes, note.T[k]);
      end;
      i := StEnd(i);
    end;
    if notes.N > 0 then PyTbInsert(PyNcEnd(c), notes);
    if pre.N > 0 then PyTbInsert(PySubDecorated(c, lo), pre);
  end;
  { C.nm is what the default was }
  for k := 0 to nRen - 1 do
    for i := TokCount - 3 downto lo + 1 do
      if PyNcIs(i, renCls[k]) and (Tokens[i + 1].Kind = tkDot) and PyNcIs(i + 2, renNm[k]) and (Tokens[i - 1].Kind <> tkDot) then
      begin
        RemoveTokens(i + 1, 2);
        PyNcSetName(i, renTo[k]);
      end;
  PySubDcTake(lo, 'MISSING');
  PySubDcTake(lo, 'Field');
  if info then
  begin
    PyDcFieldsWanted := True;
    PySubDcTake(lo, 'fields');
  end;
  i := lo;
  while i < TokCount - 1 do
  begin
    if PyNcIs(i, '_pxxdc') then used := True
    else if info and PyNcIs(i, 'pydc_fieldmap') then
    begin
      used := True;
      PyNcSetName(i, 'fieldmap');
      Expr('_pxxdc.x', b);
      b.N := 2;
      PyTbInsert(i, b);
    end
    else if PyNcIs(i, '_pxxdf') then
    begin
      used := True;
      PyNcSetName(i, 'field');
      line := Tokens[i].Line;
      Expr('_pxxdc.x', b);
      b.N := 2;
      PyTbInsert(i, b);
    end;
    Inc(i);
  end;
  if not used then Exit;
  at := PySubTopLine(lo);
  PySubSnippet('import _pxxdc' + NL, Tokens[at].Line, b);
  PySubInsertTop(at, lo, b);
end;

{ A context manager's function as a decorator:

      @tag("a")                 (or f = tag("a")(__pxxdec1_f) behind the def)
      def f(x):          ->     def f(x):
          return x                  with tag("a"):
                                        return x                               }
procedure PySubCtxDecorators(lo: Integer);
var i, j, c, d, e, k, line: Integer; b, a: TPyTokBuf; at: Boolean;

  { is the name at t a generator function of the module? }
  function IsCtx(t: Integer): Boolean;
  var g: Integer;
  begin
    Result := False;
    for g := lo to TokCount - 4 do
      if (Tokens[g].Kind = tkFunction) and PyOwnSame(g + 1, t) and PyNcLineStart(g, lo) and (PySubOuter(g, lo) < 0) then
      begin
        Result := PySubIsGen(g);
        if Result then Exit;
      end;
  end;

begin
  for i := TokCount - 6 downto lo do
  begin
    if (Tokens[i].Kind <> tkIdent) or (Tokens[i + 1].Kind <> tkLParen) or (i < lo + 1) then Continue;
    at := (Tokens[i - 1].Kind = tkAt) and PyNcLineStart(i - 1, lo);
    if not at and not ((Tokens[i - 1].Kind = tkAssign) and (i > lo + 1) and PyNcLineStart(i - 2, lo)) then Continue;
    c := PySubClose(i + 1);
    if at then
    begin
      if (Tokens[c + 1].Kind <> tkNewline) or (Tokens[c + 2].Kind <> tkFunction) then Continue;
      d := c + 2;
    end
    else
    begin
      if (Tokens[c + 1].Kind <> tkLParen) or (Tokens[c + 2].Kind <> tkIdent) or (Tokens[c + 3].Kind <> tkRParen) or
         (Tokens[c + 4].Kind <> tkNewline) or (Copy(PyLexTokText(c + 2), 1, 8) <> '__pxxdec') then Continue;
      d := i - 2;
      while (d > lo) and not ((Tokens[d].Kind = tkFunction) and PyOwnSame(d + 1, c + 2)) do Dec(d);
      if Tokens[d].Kind <> tkFunction then Continue;
    end;
    if not IsCtx(i) or PySubIsGen(d) then Continue;
    e := PyNcEnd(d);
    if e < 0 then Continue;
    { a parameter called like something the arguments name }
    k := PySubClose(d + 2);
    for j := d + 3 to k do
      if Tokens[j].Kind = tkIdent then
        for line := i to c do
          if PyOwnSame(j, line) then k := -1;
    if k < 0 then Continue;
    line := Tokens[i].Line;
    PyTbInit(b);
    PyTbAdd(b, tkIdent, 'with', line);
    for j := i to c do PyTbTok(b, Tokens[j]);
    PyTbAdd(b, tkColon, '', line);
    PyTbAdd(b, tkNewline, '', line);
    PyTbAdd(b, tkIndent, '', line);
    PyTbInit(a);
    PyTbAdd(a, tkDedent, '', line);
    if not at then
    begin
      PyNcSetName(d + 1, PyLexTokText(i - 2));
      RemoveTokens(i - 2, c + 5 - (i - 2));
    end;
    PyTbInsert(e - 1, a);
    PyTbInsert(PySubBody(d), b);
    if at then RemoveTokens(i - 1, c + 2 - (i - 1));
  end;
end;

{ `x.__getitem__(slice(a, b))` is `x[slice(a, b)]`, and as a line of its own
  `x.__setitem__(slice(a, b), v)` is `x[slice(a, b)] = v`. }
procedure PySubSliceCalls(lo: Integer);
var i, c, e, k, at: Integer; used: Boolean; t: TRawToken; b: TPyTokBuf;
begin
  used := False;
  for i := TokCount - 5 downto lo + 2 do
  begin
    if not (PyNcIs(i, '__getitem__') or PyNcIs(i, '__setitem__')) then Continue;
    if (Tokens[i - 1].Kind <> tkDot) or (Tokens[i + 1].Kind <> tkLParen) or
       not PyNcIs(i + 2, 'slice') or (Tokens[i + 3].Kind <> tkLParen) then Continue;
    if not (Tokens[i - 2].Kind in [tkIdent, tkString, tkRParen, tkRBrack]) or PyNcIs(i - 2, 'list') or
       PyNcIs(i - 2, 'bytearray') or PyNcIs(i - 2, 'bytes') or PyNcIs(i - 2, 'str') or PyNcIs(i - 2, 'tuple') then Continue;
    if Tokens[i - 2].Kind = tkRParen then
    begin
      c := i - 3;
      while (c > lo) and (Tokens[c].Kind <> tkLParen) do Dec(c);
      if (c > lo) and PyNcIs(c - 1, 'super') then Continue;
    end;
    c := PySubClose(i + 1);
    e := PySubClose(i + 3);
    if PyNcIs(i, '__getitem__') then
    begin
      if c <> e + 1 then Continue;
      Tokens[c].Kind := tkRBrack;
    end
    else
    begin
      if Tokens[e + 1].Kind <> tkComma then Continue;
      if not (Tokens[c + 1].Kind in [tkNewline, tkEOF, tkSemicolon]) then
      begin
        { inside an expression, as `[s.__setitem__(..) for ..]`: a def does it }
        if (Tokens[i - 2].Kind <> tkIdent) or (Tokens[i - 3].Kind = tkDot) then Continue;
        PyNcSetName(i, '__pxxsetit');
        Tokens[i + 1].Kind := tkComma;
        Tokens[i - 1].Kind := tkLParen;
        t := Tokens[i];
        Tokens[i] := Tokens[i - 2];
        Tokens[i - 2] := t;
        used := True;
        Continue;
      end;
      Tokens[e + 1].Kind := tkRBrack;
      { the closing ) goes, an = comes behind the ] }
      for k := c downto e + 3 do Tokens[k] := Tokens[k - 1];
      Tokens[e + 2] := Tokens[e + 1];
      Tokens[e + 2].Kind := tkAssign;
    end;
    Tokens[i + 1].Kind := tkLBrack;
    RemoveTokens(i - 1, 2);
  end;
  if not used then Exit;
  at := PySubTopLine(lo);
  PySubSnippet('def __pxxsetit(a, b, c):' + #10 + '    a[b] = c' + #10, Tokens[at].Line, b);
  PySubInsertTop(at, lo, b);
end;

{ What a class does with self that only a class below it can do: `len(self)`,
  `for x in self`, `self[i]`, `self + o`. The method is looked up in the class
  that says it, so that one gets a def that raises, and the call goes by the
  object's own class. }
procedure PySubLateDunders(lo: Integer);
var c, k, e, q, z: Integer; need, nm, w, cn, pars, body: AnsiString; b: TPyTokBuf; foreign, iter: Boolean;

  procedure Want(const w: AnsiString);
  begin
    if Pos(':' + w + ':', need) = 0 then need := need + w + ':';
  end;

  function Below(d, depth: Integer): Boolean;
  { is the class at d below the one at c }
  var k, z, b: Integer;
  begin
    Result := False;
    if (depth > 20) or (Tokens[d + 2].Kind <> tkLParen) then Exit;
    z := PySubClose(d + 2);
    for k := d + 3 to z - 1 do
      if (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind in [tkLParen, tkComma]) and not Result then
      begin
        b := PySubClassAt(PyLexTokText(k), lo);
        if (b >= 0) and (b <> d) then Result := (b = c) or Below(b, depth + 1);
      end;
  end;

  function HasBelow(const w: AnsiString): Boolean;
  var d: Integer;
  begin
    Result := False;
    for d := lo to TokCount - 4 do
      if not Result and (Tokens[d].Kind = tkClass) and (d <> c) and PyNcLineStart(d, lo) then
        if PySubOwnDef(d, w, lo) >= 0 then Result := Below(d, 0);
  end;

  function OpName(k: TTokenKind; second: Boolean): AnsiString;
  begin
    Result := '';
    case k of
      tkPlus: Result := 'add';
      tkMinus: Result := 'sub';
      tkStar: if second then Result := 'pow' else Result := 'mul';
      tkSlash: Result := 'truediv';
      tkDiv: Result := 'floordiv';
      tkLt: Result := 'lt';
      tkGt: Result := 'gt';
      tkLe: Result := 'le';
      tkGe: Result := 'ge';
      tkPipe: Result := 'or';
      tkAmp: Result := 'and';
      tkXor: Result := 'xor';
      tkAt: Result := 'matmul';
    end;
    if Result <> '' then Result := '__' + Result + '__';
  end;

const FNS = ':len:iter:next:abs:int:float:round:hash:reversed:divmod:bool:complex:';
begin
  c := TokCount - 6;
  while c >= lo do
  begin
    if (Tokens[c].Kind <> tkClass) or not PyNcLineStart(c, lo) or (PySubBody(c) < 0) or (PySubOuter(c, lo) >= 0) then
    begin Dec(c); Continue; end;
    need := ':';
    e := PyNcEnd(c) - 1;
    for k := PySubBody(c) to e - 1 do
    begin
      if (Tokens[k].Kind <> tkIdent) or (Tokens[k].SLen <> 4) or (Tokens[k - 1].Kind = tkDot) then Continue;
      if not PyNcIs(k, 'self') or (Tokens[k - 2].Kind = tkFunction) then Continue;
      if Tokens[k + 1].Kind = tkLParen then Want('__call__')
      else if Tokens[k + 1].Kind = tkLBrack then
      begin
        z := PySubClose(k + 1);
        if (Tokens[z + 1].Kind = tkAssign) and PyNcLineStart(k, lo) then Want('__setitem__')
        else if PyNcIs(k - 1, 'del') then Want('__delitem__')
        else
        begin
          Want('__getitem__');
          if Tokens[z + 1].Kind in [tkPlusEq, tkMinusEq, tkStarEq] then Want('__setitem__');
        end;
      end
      else if Tokens[k + 1].Kind <> tkDot then
      begin
        if (Tokens[k - 1].Kind = tkIn) or PyNcIs(k - 1, 'in') then
        begin
          { of a for, or the test }
          q := k - 2;
          while (q > lo) and ((Tokens[q].Kind in [tkIdent, tkComma, tkLParen, tkRParen, tkStar])) and not PyNcIs(q, 'for') do Dec(q);
          if PyNcIs(q, 'for') then Want('__iter__') else Want('__contains__');
        end
        else if (Tokens[k - 1].Kind = tkLParen) and (Tokens[k - 2].Kind = tkIdent) and (Tokens[k + 1].Kind in [tkRParen, tkComma]) then
        begin
          w := PyLexTokText(k - 2);
          if Pos(':' + w + ':', FNS) > 0 then Want('__' + w + '__');
        end
        else if PyNcIs(k - 1, 'with') then begin Want('__enter__'); Want('__exit__'); end;
        if (Tokens[k - 1].Kind = tkMinus) and (Tokens[k - 2].Kind in [tkExit, tkAssign, tkLParen, tkComma]) then Want('__neg__');
        w := OpName(Tokens[k + 1].Kind, Tokens[k + 2].Kind = tkStar);
        if w <> '' then Want(w);
      end;
    end;
    cn := PyLexTokText(c + 1);
    PyTbInit(b);
    body := '';
    iter := False;
    while need <> ':' do
    begin
      need := Copy(need, 2, Length(need));
      nm := Copy(need, 1, Pos(':', need) - 1);
      need := Copy(need, Pos(':', need), Length(need));
      foreign := False;
      if PySubChainDef(c, nm, lo, 0, foreign) or foreign or not HasBelow(nm) then Continue;
      w := Copy(nm, 3, Length(nm) - 4);
      if Pos(':' + w + ':', ':len:iter:next:abs:int:float:hash:reversed:bool:complex:neg:enter:') > 0 then pars := ''
      else if w = 'round' then pars := ', n=None'
      else if w = 'setitem' then pars := ', a, b'
      else if w = 'exit' then pars := ', a, b, c'
      else if w = 'call' then pars := ', *a, **k'
      else pars := ', a';
      if w = 'len' then pars := pars + '):' + #10 + '    raise TypeError("object of type ' + #39 + cn + #39 + ' has no len()")'
      else if (w = 'iter') or (w = 'contains') then
      begin
        pars := pars + '):' + #10;
        if (w = 'contains') and HasBelow('__iter__') then
          pars := pars + '    for x in self.__iter__():' + #10 + '        if x is a or x == a: return True' + #10 + '    return False'
        else pars := pars + '    raise TypeError("' + #39 + cn + #39 + ' object is not iterable")';
        if w = 'contains' then iter := HasBelow('__iter__');
        if iter then Want('__iter__');
        iter := False;
      end
      else if w = 'getitem' then pars := pars + '):' + #10 + '    raise TypeError("' + #39 + cn + #39 + ' object is not subscriptable")'
      else if w = 'call' then pars := pars + '):' + #10 + '    raise TypeError("' + #39 + cn + #39 + ' object is not callable")'
      else pars := pars + '):' + #10 + '    raise TypeError("' + #39 + cn + #39 + ' object does not support ' + nm + '")';
      if Pos('def ' + nm + '(', body) = 0 then body := body + 'def ' + nm + '(self' + pars + #10;
    end;
    if Pos('def __len__(', body) > 0 then
    begin
      { what has no length is true }
      foreign := False;
      if not PySubChainDef(c, '__bool__', lo, 0, foreign) then
        body := body + 'def __bool__(self):' + #10 + '    try: return self.__len__() != 0' + #10 +
                '    except TypeError: return True' + #10;
    end;
    if body <> '' then
    begin
      PySubSnippet(body, Tokens[c].Line, b);
      PyTbInsert(PyNcEnd(c) - 1, b);
    end;
    Dec(c);
  end;
end;

{ `__getitem__ = lambda s, k: s.d[k]` in a class body is a def of the name, and
  so is another name that a class of the file has a def for. }
procedure PySubLambdaDefs(lo: Integer);
var i, c, e, k: Integer; nm: AnsiString; b: TPyTokBuf; other: Boolean;
begin
  for i := TokCount - 6 downto lo + 1 do
  begin
    if (Tokens[i].Kind <> tkIdent) or (Tokens[i + 1].Kind <> tkAssign) or not PyNcIs(i + 2, 'lambda') or
       not PyNcLineStart(i, lo) or not PySubInClassBody(i, lo) then Continue;
    nm := PyLexTokText(i);
    if (Copy(nm, 1, 2) <> '__') or (Copy(nm, Length(nm) - 1, 2) <> '__') then
    begin
      other := False;
      for k := lo to TokCount - 3 do
        if (Tokens[k].Kind = tkFunction) and PyNcIs(k + 1, nm) and PySubInClassBody(k, lo) then other := True;
      if not other then Continue;
    end;
    c := PyLambdaColon(i + 2);
    e := PySubLineEnd(i);
    if (c < 0) or (c > e) or (c = i + 3) or (PySubTop(c, e, tkSemicolon, '') >= 0) or
       (PySubTop(c, e, tkComma, '') >= 0) then Continue;
    PyTbInit(b);
    PyTbAdd(b, tkFunction, '', Tokens[i].Line);
    PyTbAdd(b, tkIdent, nm, Tokens[i].Line);
    PyTbAdd(b, tkLParen, '', Tokens[i].Line);
    for k := i + 3 to c - 1 do PyTbTok(b, Tokens[k]);
    PyTbAdd(b, tkRParen, '', Tokens[i].Line);
    PyTbTok(b, Tokens[c]);
    PyTbAdd(b, tkNewline, '', Tokens[i].Line);
    PyTbAdd(b, tkIndent, '', Tokens[i].Line);
    PyTbAdd(b, tkExit, '', Tokens[i].Line);
    for k := c + 1 to e do PyTbTok(b, Tokens[k]);
    PyTbAdd(b, tkDedent, '', Tokens[i].Line);
    RemoveTokens(i, e - i + 1);
    PyTbInsert(i, b);
  end;
end;

{ A def that its own class body calls, as a decorator or for a value:

      class C:                          _pxxcb_C_OPS = {}
          OPS = {}                      def _pxxcb_C_op(name, OPS=_pxxcb_C_OPS): ..
          def op(name, OPS=OPS): ..     class C:
          @op("a")                          OPS = _pxxcb_C_OPS
          def f(self): ..                   def f(self): ..
                                            f = _pxxcb_C_op("a")(f)

  It is a plain function there, no method. It stays in the class too when
  something says `.op`. }
procedure PySubBodyCalls(lo: Integer);
var c, k, e, f, q, z, n, line: Integer; nm, pre, w: AnsiString; b, v: TPyTokBuf; used, dotted, gone: Boolean;

  { the value of `w = ..`, `w: T = ..` in the body of the class at c }
  function Assigned(const w: AnsiString; stop: Integer): Integer;
  var k: Integer;
  begin
    Result := -1;
    k := PySubBody(c);
    while k < stop do
    begin
      if (Tokens[k].Kind = tkIndent) then
      begin
        { over a block }
        n := 1;
        Inc(k);
        while (n > 0) and (k < stop) do
        begin
          if Tokens[k].Kind = tkIndent then Inc(n) else if Tokens[k].Kind = tkDedent then Dec(n);
          Inc(k);
        end;
        Continue;
      end;
      if (Tokens[k].Kind = tkIdent) and PyNcLineStart(k, lo) and PyNcIs(k, w) then
        if Tokens[k + 1].Kind = tkAssign then Result := k + 2
        else if (Tokens[k + 1].Kind = tkColon) and (PySubTop(k + 2, PySubLineEnd(k), tkAssign, '') >= 0) then
          Result := PySubTop(k + 2, PySubLineEnd(k), tkAssign, '') + 1;
      Inc(k);
    end;
  end;

  { rename the mentions of w in the statements of the body itself }
  function Mentions(const w, neu: AnsiString; from: Integer; change: Boolean): Boolean;
  var k, d, g, h: Integer;
  begin
    Result := False;
    k := from;
    d := 0;
    h := -1;       { end of the header of a def: its defaults are the body's }
    while k < PyNcEnd(c) - 1 do
    begin
      if Tokens[k].Kind = tkIndent then Inc(d)
      else if Tokens[k].Kind = tkDedent then Dec(d);
      if (d = 0) and (Tokens[k].Kind in [tkFunction, tkClass]) and PyNcLineStart(k, lo) then
      begin
        h := k + 1;
        if Tokens[k + 2].Kind = tkLParen then h := PySubClose(k + 2);
        g := PyNcEnd(k);
        if g < 0 then g := PySubLineEnd(k);
        Inc(k, 2);
        while k < h do
        begin
          if (Tokens[k].Kind = tkIdent) and PyNcIs(k, w) and (Tokens[k - 1].Kind = tkAssign) then
          begin
            Result := True;
            if change then PyNcSetName(k, neu);
          end;
          Inc(k);
        end;
        k := g;
        Continue;
      end;
      if (d = 0) and (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind <> tkDot) and PyNcIs(k, w) and
         not (PyNcLineStart(k, lo) and (Tokens[k + 1].Kind in [tkAssign, tkColon])) and
         not ((Tokens[k + 1].Kind = tkAssign) and (Tokens[k - 1].Kind in [tkLParen, tkComma])) and
         not PyNcIs(k - 1, 'del') and not PyNcIs(k - 1, 'staticmethod') and
         ((Tokens[k + 1].Kind = tkLParen) or (Tokens[k - 1].Kind = tkAt) or change) then
      begin
        Result := True;
        if change then PyNcSetName(k, neu);
      end;
      Inc(k);
    end;
  end;

begin
  c := lo;
  while c < TokCount - 8 do
  begin
    if (Tokens[c].Kind <> tkClass) or not PyNcLineStart(c, lo) or (PySubOuter(c, lo) >= 0) or (PyNcEnd(c) < 0) then
    begin Inc(c); Continue; end;
    pre := '_pxxcb_' + PyLexTokText(c + 1) + '_';
    f := PySubBody(c);
    while f < PyNcEnd(c) - 1 do
    begin
      if (Tokens[f].Kind = tkIndent) then begin
        n := 1;
        Inc(f);
        while (n > 0) and (f < TokCount) do
        begin
          if Tokens[f].Kind = tkIndent then Inc(n) else if Tokens[f].Kind = tkDedent then Dec(n);
          Inc(f);
        end;
        Continue;
      end;
      if (Tokens[f].Kind <> tkFunction) or (Tokens[f + 1].Kind <> tkIdent) or (Tokens[f + 2].Kind <> tkLParen) or
         not PyNcLineStart(f, lo) or (PySubDecorated(f, lo) <> f) then begin Inc(f); Continue; end;
      nm := PyLexTokText(f + 1);
      e := PyNcEnd(f);
      if e < 0 then
      begin
        e := PySubLineEnd(f) + 1;
        if e > PyNcEnd(c) - 1 then begin Inc(f); Continue; end;
      end;
      used := (Copy(nm, 1, 2) <> '__') and Mentions(nm, '', e, False);
      if not used then begin f := e; Continue; end;
      line := Tokens[f].Line;
      Mentions(nm, pre + nm, e, True);
      { the names of the body in the defaults go ahead as well }
      z := PySubClose(f + 2);
      for k := f + 3 to z do
        if (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind = tkAssign) then
        begin
          w := PyLexTokText(k);
          q := Assigned(w, f);
          if q < 0 then Continue;
          if not PyNcIs(q, pre + w) then
          begin
            PyTbInit(b);
            PyTbAdd(b, tkIdent, pre + w, line);
            PyTbAdd(b, tkAssign, '', line);
            for n := q to PySubLineEnd(q) do PyTbTok(b, Tokens[n]);
            n := PySubLineEnd(q) - q;
            RemoveTokens(q, n);
            PyTbInit(v);
            PyTbAdd(v, tkIdent, pre + w, line);
            PyTbInsert(q, v);
            n := PySubDecorated(c, lo);
            if n = lo then PySubInsertTop(n, lo, b) else PyTbInsert(n, b);
            { start over: every place has moved }
            f := -1;
            Break;
          end;
          PyNcSetName(k, pre + w);
        end;
      if f < 0 then
      begin
        while (Tokens[c].Kind <> tkClass) or not PyNcLineStart(c, lo) do Inc(c);
        f := PySubBody(c);
        Mentions(pre + nm, nm, f, True);
        Continue;
      end;
      dotted := False;
      gone := False;
      for k := lo to TokCount - 2 do
        if (Tokens[k].Kind = tkIdent) and PyNcIs(k, nm) then
          if Tokens[k - 1].Kind = tkDot then dotted := True
          else if (k > c) and (k < PyNcEnd(c)) and PyNcIs(k - 1, 'del') and (Tokens[k + 1].Kind = tkNewline) then gone := True;
      PyTbInit(b);
      for k := f to e - 1 do PyTbTok(b, Tokens[k]);
      if gone or not dotted then
      begin
        PyTbInit(v);
        PyTbAdd(v, tkIdent, 'pass', line);
        PyTbAdd(v, tkNewline, '', line);
        RemoveTokens(f, e - f);
        PyTbInsert(f, v);
        e := f + 2;
        for k := e to PyNcEnd(c) - 3 do
          if gone and PyNcIs(k, 'del') and PyNcIs(k + 1, nm) and (Tokens[k + 2].Kind = tkNewline) then
          begin
            RemoveTokens(k, 2);
            PyTbInit(v);
            PyTbAdd(v, tkIdent, 'pass', line);
            PyTbInsert(k, v);
            Break;
          end;
      end;
      n := PySubDecorated(c, lo);
      if n = lo then PySubInsertTop(n, lo, b) else PyTbInsert(n, b);
      PyNcSetName(n + 1, pre + nm);
      f := e + b.N;
      c := c + b.N;
    end;
    Inc(c);
  end;
end;

{ `math.isclose(a, b, abs_tol=t)` is `math.isclose(a, b, 1e-9, t)`. }
procedure PySubIsClose(lo: Integer);
var i, o, c, r, t, first, k, line: Integer; b, v: TPyTokBuf; ma, fa: AnsiString;

  procedure Value(at: Integer; const def: AnsiString);
  var k, e: Integer;
  begin
    PyTbAdd(b, tkComma, '', line);
    if at < 0 then
    begin
      PySubSnippet(def + #10, line, v);
      PyTbTok(b, v.T[0]);
      Exit;
    end;
    e := PySubTop(at + 2, c, tkComma, '');
    if e < 0 then e := c;
    for k := at + 2 to e - 1 do PyTbTok(b, Tokens[k]);
  end;

begin
  ma := 'math';
  fa := '';
  for i := lo + 1 to TokCount - 4 do
    if PyNcIs(i + 1, 'as') and PyNcIs(i, 'math') then ma := PyLexTokText(i + 2)
    else if PyNcIs(i + 1, 'as') and PyNcIs(i, 'isclose') then fa := PyLexTokText(i + 2);
  for i := TokCount - 5 downto lo + 1 do
  begin
    if (Tokens[i].Kind <> tkIdent) or (Tokens[i + 1].Kind <> tkLParen) then Continue;
    if Tokens[i - 1].Kind = tkDot then
    begin
      if not PyNcIs(i, 'isclose') or not (PyNcIs(i - 2, 'math') or PyNcIs(i - 2, ma)) then Continue;
    end
    else if not (PyNcIs(i, 'isclose') and PySubImports(lo, 'math', 'isclose')) and ((fa = '') or not PyNcIs(i, fa)) then Continue
    else if (fa <> 'isclose') and PySubImports(lo, 'math', 'isclose') then PyNcSetName(i, 'isclose');
    o := i + 1;
    c := PySubClose(o);
    r := PySubTop(o + 1, c, tkIdent, 'rel_tol');
    t := PySubTop(o + 1, c, tkIdent, 'abs_tol');
    if (r >= 0) and (Tokens[r + 1].Kind <> tkAssign) then r := -1;
    if (t >= 0) and (Tokens[t + 1].Kind <> tkAssign) then t := -1;
    first := r;
    if (first < 0) or (t >= 0) and (t < first) then first := t;
    if (first < 0) or (Tokens[first - 1].Kind <> tkComma) then Continue;
    line := Tokens[i].Line;
    PyTbInit(b);
    for k := o + 1 to first - 2 do PyTbTok(b, Tokens[k]);
    Value(r, '1e-9');
    Value(t, '0.0');
    RemoveTokens(o + 1, c - o - 1);
    PyTbInsert(o + 1, b);
  end;
end;

{ `__x` in the body of class C is `_C__x`, whatever it names: Python's private
  names. The class is the innermost one; `__x__` stays. }
procedure PySubPrivate(lo: Integer);
const MAXD = 40;
var i, d, n, j, k: Integer; w, c: AnsiString; pend: Boolean;
    name: array[0..MAXD] of AnsiString; at: array[0..MAXD] of Integer;   { the depth its body closes at }
begin
  d := 0;
  n := 0;
  pend := False;       { a one-line class: to the end of its line }
  i := lo;
  if i < 0 then i := 0;
  while i < TokCount - 1 do
  begin
    case Tokens[i].Kind of
      tkIndent: Inc(d);
      tkDedent:
      begin
        Dec(d);
        while (n > 0) and (at[n - 1] >= d) do Dec(n);
      end;
      tkNewline:
        if pend then
        begin
          pend := False;
          if n > 0 then Dec(n);
        end;
      tkClass:
        if (Tokens[i + 1].Kind = tkIdent) and PyNcLineStart(i, lo) and (n < MAXD) then
        begin
          c := PyLexTokText(i + 1);
          j := 1;
          while (j <= Length(c)) and (c[j] = '_') do Inc(j);
          c := Copy(c, j, Length(c));
          j := i + 2;
          if Tokens[j].Kind = tkLParen then j := PySubClose(j) + 1;
          if Tokens[j].Kind = tkColon then
          begin
            { its own name and its bases are names of the class around it }
            if (n > 0) and (name[n - 1] <> '') then
              for k := i + 1 to j - 1 do
                if Tokens[k].Kind = tkIdent then
                begin
                  w := PyLexTokText(k);
                  if (Copy(w, 1, 2) = '__') and (Copy(w, Length(w) - 1, 2) <> '__') and (Copy(w, 1, 5) <> '__pxx') then
                    PyNcSetName(k, '_' + name[n - 1] + w);
                end;
            name[n] := c;
            at[n] := d;
            Inc(n);
            pend := Tokens[j + 1].Kind <> tkNewline;
            i := j;
          end;
        end;
      tkIdent:
        if (n > 0) and (Tokens[i].SLen > 2) and (TokChars[Tokens[i].SOffset] = '_') and
           (TokChars[Tokens[i].SOffset + 1] = '_') and (name[n - 1] <> '') then
        begin
          w := PyLexTokText(i);
          if (Copy(w, Length(w) - 1, 2) <> '__') and (Copy(w, 1, 5) <> '__pxx') then
            PyNcSetName(i, '_' + name[n - 1] + w);
        end;
    end;
    Inc(i);
  end;
end;

{ A call that its def cannot take, `f(1)` of `def f(a, b)`, is a TypeError when
  it runs; the parser has no such call to make. Here only what is certain: one
  def or class of that name in the file, undecorated, bound nowhere else, and
  neither `*` nor `**` in the call. The arguments are evaluated, then it raises. }
type
  TPyMfHdr = record
    n, req, star, kw, only, posonly: Integer;     { parameters; star, kw: there is a collector }
    nm: array[0..63] of AnsiString;               { positional, then from `only` on the keyword-only ones }
    dflt: array[0..63] of Boolean;
  end;

{ The header that opens at token p; False: more than this understands. }
function PyMfHeader(p: Integer; out h: TPyMfHdr): Boolean;
var k, z, e: Integer;
begin
  Result := False;
  h.n := 0; h.star := 0; h.kw := 0; h.only := -1; h.posonly := 0;
  z := PySubClose(p);
  if z < 0 then Exit;
  k := p + 1;
  while k < z do
  begin
    if h.n > 60 then Exit;
    { the end of this parameter }
    e := k;
    while (e < z) and (Tokens[e].Kind <> tkComma) do
    begin
      if Tokens[e].Kind in [tkLParen, tkLBrack, tkBegin] then e := PySubClose(e)
      else if PyNcIs(e, 'lambda') then e := PyLambdaColon(e);
      if e < 0 then Exit;
      Inc(e);
    end;
    if Tokens[k].Kind = tkStar then
    begin
      if Tokens[k + 1].Kind = tkStar then h.kw := 1
      else
      begin
        if h.only >= 0 then Exit;
        h.only := h.n;
        if e > k + 1 then h.star := 1;
      end;
    end
    else if Tokens[k].Kind = tkPow then h.kw := 1
    else
    begin
      if Tokens[k].Kind <> tkIdent then Exit;
      h.nm[h.n] := PyLexTokText(k);
      h.dflt[h.n] := PySubTop(k + 1, e, tkAssign, '') >= 0;
      Inc(h.n);
    end;
    k := e + 1;
  end;
  if h.only < 0 then h.only := h.n;
  { PySlashMarkers took the `/` out and left the count with the def }
  if (p >= 2) and (Tokens[p - 2].Kind = tkFunction) then h.posonly := Tokens[p - 2].IVal;
  if h.posonly > h.only then h.posonly := 0;
  Result := True;
end;

function PyMfNames(const l: array of AnsiString; n: Integer): AnsiString;
var i: Integer;
begin
  Result := '';
  for i := 0 to n - 1 do
  begin
    if i > 0 then
      if i < n - 1 then Result := Result + ', '
      else if n = 2 then Result := Result + ' and '
      else Result := Result + ', and ';
    Result := Result + #39 + l[i] + #39;
  end;
end;

{ What is wrong with the call whose bracket is at p, '' for nothing or for what
  is not known; self: the call hands over an object of its own. }
function PyMfWrong(p: Integer; const h: TPyMfHdr; self: Integer; const who: AnsiString): AnsiString;
var k, z, e, j, n, miss, given: Integer; w: AnsiString; have: array[0..63] of Boolean; l: array[0..63] of AnsiString; kws: Boolean;
begin
  Result := '';
  z := PySubClose(p);
  if z < 0 then Exit;
  for j := 0 to 63 do have[j] := False;
  n := self;
  given := 0;
  kws := False;
  { nothing may be starred, and the positional ones first }
  k := p + 1;
  while k < z do
  begin
    if Tokens[k].Kind in [tkStar, tkPow] then Exit;
    e := k;
    while (e < z) and (Tokens[e].Kind <> tkComma) do
    begin
      if Tokens[e].Kind in [tkLParen, tkLBrack, tkBegin] then e := PySubClose(e)
      else if PyNcIs(e, 'lambda') then e := PyLambdaColon(e);
      if e < 0 then Exit;
      Inc(e);
    end;
    if Tokens[k + 1].Kind = tkAssign then kws := True
    else
    begin
      if kws then Exit;
      Inc(n);
    end;
    k := e + 1;
  end;
  for j := 0 to n - 1 do if j < h.only then have[j] := True;
  { the keywords }
  k := p + 1;
  while k < z do
  begin
    e := k;
    while (e < z) and (Tokens[e].Kind <> tkComma) do
    begin
      if Tokens[e].Kind in [tkLParen, tkLBrack, tkBegin] then e := PySubClose(e)
      else if PyNcIs(e, 'lambda') then e := PyLambdaColon(e);
      Inc(e);
    end;
    if Tokens[k + 1].Kind = tkAssign then
    begin
      w := PyLexTokText(k);
      miss := -1;
      for j := h.posonly to h.n - 1 do if h.nm[j] = w then miss := j;
      if miss >= 0 then
      begin
        if have[miss] then
        begin
          Result := who + '() got multiple values for argument ' + #39 + w + #39;
          Exit;
        end;
        have[miss] := True;
        if miss >= h.only then Inc(given);
      end
      else if h.kw = 0 then
      begin
        for j := 0 to h.posonly - 1 do
          if h.nm[j] = w then
            Result := who + '() got some positional-only arguments passed as keyword arguments: ' + #39 + w + #39;
        if Result = '' then Result := who + '() got an unexpected keyword argument ' + #39 + w + #39;
        Exit;
      end;
    end;
    k := e + 1;
  end;
  if (n > h.only) and (h.star = 0) then
  begin
    miss := 0;                    { the required ones }
    for j := 0 to h.only - 1 do if not h.dflt[j] then Inc(miss);
    Result := who + '() takes ';
    if miss < h.only then Result := Result + 'from ' + AIntToStr(miss) + ' to ';
    Result := Result + AIntToStr(h.only) + ' positional argument';
    if h.only <> 1 then Result := Result + 's';
    Result := Result + ' but ' + AIntToStr(n);
    if given > 0 then
    begin
      Result := Result + ' positional argument';
      if n <> 1 then Result := Result + 's';
      Result := Result + ' (and ' + AIntToStr(given) + ' keyword-only argument';
      if given <> 1 then Result := Result + 's';
      Result := Result + ')';
    end;
    if (n = 1) and (given = 0) then Result := Result + ' was given' else Result := Result + ' were given';
    Exit;
  end;
  for k := 0 to 1 do
  begin
    miss := 0;
    for j := 0 to h.n - 1 do
      if ((j >= h.only) = (k = 1)) and not have[j] and not h.dflt[j] then
      begin
        l[miss] := h.nm[j];
        Inc(miss);
      end;
    if miss > 0 then
    begin
      Result := who + '() missing ' + AIntToStr(miss) + ' required ';
      if k = 0 then Result := Result + 'positional' else Result := Result + 'keyword-only';
      Result := Result + ' argument';
      if miss > 1 then Result := Result + 's';
      Result := Result + ': ' + PyMfNames(l, miss);
      Exit;
    end;
  end;
end;

procedure PySubMisfits(lo: Integer);
const MAXF = 2047;
var i, k, d, c, z, n, q, e, first, self: Integer; w, who, msg, full: AnsiString; b: TPyTokBuf;
    h: TPyMfHdr; bare, foreign: Boolean;
    names: AnsiString;

  { a def or class of the name at token t, which is the only binding of it }
  function Only(t: Integer): Boolean;
  begin
    Result := not PyNcBinds(first, TokCount - 1, t - 1, t + 1, PyLexTokText(t));
  end;

  function Qual(t: Integer): AnsiString;
  { the qualified name of the def or class at t }
  var o: Integer;
  begin
    Result := PyLexTokText(t + 1);
    if Copy(Result, 1, 11) = '_pxxpd_100_' then Result := Copy(Result, 12, Length(Result) - 11);
    o := PySubOuter(t, first);
    while o >= 0 do
    begin
      if Tokens[o].Kind = tkFunction then Result := PyLexTokText(o + 1) + '.<locals>.' + Result
      else Result := PyLexTokText(o + 1) + '.' + Result;
      o := PySubOuter(o, first);
    end;
  end;

  { the class at c: the def of nm it has or inherits, -1 none; foreign: not all is known }
  function MethOf(c, depth: Integer; const nm: AnsiString): Integer;
  var k, z, b: Integer;
  begin
    Result := PySubOwnDef(c, nm, first);
    if Result >= 0 then Exit;
    { a decorated one, or one under an `if` }
    for k := c + 3 to PyNcEnd(c) - 1 do
      if PyNcIs(k, nm) and (Tokens[k - 1].Kind <> tkDot) and
         ((Tokens[k - 1].Kind = tkFunction) and PySubInClassBody(k - 1, first) or
          (Tokens[k + 1].Kind = tkAssign) and (PySubDefOf(k, first) < 0)) then
      begin foreign := True; Exit; end;
    if depth > 20 then begin foreign := True; Exit; end;
    if Tokens[c + 2].Kind <> tkLParen then Exit;
    z := PySubClose(c + 2);
    for k := c + 3 to z - 1 do
      if (Tokens[k].Kind <> tkComma) and (Result < 0) then
      begin
        if PyNcIs(k, 'object') then Continue;
        if (Tokens[k].Kind <> tkIdent) or not (Tokens[k + 1].Kind in [tkComma, tkRParen]) then begin foreign := True; Exit; end;
        b := PySubClassAt(PyLexTokText(k), first);
        if (b < 0) or (b = c) then begin foreign := True; Exit; end;
        Result := MethOf(b, depth + 1, nm);
        if foreign then Exit;
      end;
  end;

  function Derives(d, c, depth: Integer): Boolean;
  { is the class at d below the one at c }
  var k, b: Integer;
  begin
    Result := False;
    if (depth > 20) or (Tokens[d + 2].Kind <> tkLParen) then Exit;
    for k := d + 3 to PySubClose(d + 2) - 1 do
      if (Tokens[k].Kind = tkIdent) and not Result then
      begin
        b := PySubClassAt(PyLexTokText(k), first);
        if (b >= 0) and (b <> d) then Result := (b = c) or Derives(b, c, depth + 1);
      end;
  end;

  { May an object of the class at c, or of one below it, have an nm that is not
    the def at t? }
  function Elsewhere(const nm: AnsiString; c, t: Integer; exact: Boolean): Boolean;
  var k, o: Integer;
  begin
    Result := True;
    for k := first + 1 to TokCount - 3 do
      if (Tokens[k].Kind = tkString) and (PyLexTokText(k) = nm) then Exit
      else if (Tokens[k].Kind = tkIdent) and (k <> t + 1) and PyNcIs(k, nm) then
        if (Tokens[k - 1].Kind = tkFunction) or (Tokens[k - 1].Kind = tkClass) then
        begin
          o := PySubOuter(k - 1, first);
          if (o < 0) or (Tokens[o].Kind <> tkClass) then Continue;
          if (o = c) or not exact and Derives(o, c, 0) then Exit;
        end
        else if Tokens[k + 1].Kind in [tkAssign, tkColon] then
        begin
          { `f(m=1)` is none }
          if (Tokens[k - 1].Kind = tkDot) or PyNcLineStart(k, first) then Exit;
        end
        else if (Tokens[k - 1].Kind = tkDot) and (Tokens[k + 1].Kind = tkComma) then Exit;
    Result := False;
  end;

  { the decorator of the class at c: 0 none, 1 a plain @dataclass, 2 another }
  function ClassDeco(c: Integer): Integer;
  var k: Integer;
  begin
    Result := 0;
    if (c - 2 < first) or (Tokens[c - 1].Kind <> tkNewline) then Exit;
    k := c - 2;
    while (k > first) and not (Tokens[k].Kind in [tkNewline, tkIndent, tkDedent]) do Dec(k);
    if Tokens[k].Kind <> tkAt then Inc(k);
    if Tokens[k].Kind <> tkAt then Exit;
    Result := 2;
    if not (PyNcIs(k + 1, 'dataclass') and (k + 2 = c - 1)) and
       not (PyNcIs(k + 1, 'dataclasses') and PyNcIs(k + 3, 'dataclass') and (k + 4 = c - 1)) then Exit;
    if (k - 2 > first) and (Tokens[k - 1].Kind = tkNewline) then
    begin
      e := k - 2;
      while (e > first) and not (Tokens[e].Kind in [tkNewline, tkIndent, tkDedent]) do Dec(e);
      if (Tokens[e].Kind = tkAt) or (Tokens[e + 1].Kind = tkAt) then Exit;
    end;
    Result := 1;
  end;

  { the parameters of the __init__ a dataclass gets }
  function DcHeader(c: Integer): Boolean;
  var k, e, eq: Integer;
  begin
    Result := False;
    if Tokens[c + 2].Kind <> tkColon then Exit;
    h.n := 1; h.star := 0; h.kw := 0; h.posonly := 0;
    h.nm[0] := 'self'; h.dflt[0] := False;
    k := PySubBody(c);
    if Tokens[k].Kind = tkIndent then Inc(k);
    while k < PyNcEnd(c) - 1 do
    begin
      if (Tokens[k].Kind = tkFunction) or (Tokens[k].Kind = tkClass) then
      begin
        k := PyNcEnd(k);
        if k < 0 then Exit;
        Continue;
      end;
      e := k;
      while (e < TokCount) and not (Tokens[e].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon]) do Inc(e);
      if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkColon) then
      begin
        if PyNcIs(k + 2, 'ClassVar') or PyNcIs(k + 2, 'InitVar') or PyNcIs(k + 2, 'KW_ONLY') or
           PyNcIs(k + 4, 'ClassVar') or PyNcIs(k + 4, 'InitVar') or PyNcIs(k + 4, 'KW_ONLY') or
           (Tokens[k + 2].Kind = tkString) or (h.n > 60) then Exit;
        eq := PySubTop(k + 2, e, tkAssign, '');
        if eq >= 0 then
          if PyNcIs(eq + 1, 'field') or (Tokens[eq + 2].Kind = tkDot) then Exit;
        h.nm[h.n] := PyLexTokText(k);
        h.dflt[h.n] := eq >= 0;
        Inc(h.n);
      end;
      k := e + 1;
    end;
    h.only := h.n;
    Result := True;
  end;

begin
  first := lo;
  if first < 0 then first := 0;
  { the names there are defs and classes of }
  names := ':';
  for i := first to TokCount - 4 do
    if (Tokens[i].Kind in [tkFunction, tkClass]) and (Tokens[i + 1].Kind = tkIdent) and (Length(names) < 200000) then
      names := names + PyLexTokText(i + 1) + ':';
  if names = ':' then Exit;
  i := TokCount - 3;
  while i > first do
  begin
    Dec(i);
    if (Tokens[i].Kind <> tkIdent) or (Tokens[i + 1].Kind <> tkLParen) then Continue;
    { the file may begin with the call: nothing is in front of token 0 }
    bare := i = 0;
    if not bare then
    begin
      if Tokens[i - 1].Kind in [tkFunction, tkClass, tkAt] then Continue;
      bare := Tokens[i - 1].Kind <> tkDot;
    end;
    w := PyLexTokText(i);
    if Pos(':' + w + ':', names) = 0 then Continue;
    msg := '';
    d := -1;
    self := 0;
    if bare then
    begin
      n := 0;
      for k := first to TokCount - 4 do
        if (Tokens[k].Kind in [tkFunction, tkClass]) and PyNcIs(k + 1, w) then begin d := k; Inc(n); end;
      if (n <> 1) or not PyNcLineStart(d, first) then Continue;
      if not (Tokens[d + 2].Kind in [tkLParen, tkColon]) then Continue;      { def f[T](..) }
      if (i < d) and (PySubDefOf(i, first) < 0) then Continue;               { print(..) above `def print` }
      { `case Point(x=0):` }
      k := i;
      while (k > first) and not (Tokens[k].Kind in [tkNewline, tkIndent, tkDedent, tkIf, tkSemicolon]) do Dec(k);
      if PyNcIs(k + 1, 'case') and (Tokens[k].Kind <> tkIf) then Continue;
      if Tokens[d].Kind = tkFunction then
      begin
        if PySubDecorated(d, first) <> d then Continue;
        c := PySubOuter(d, first);
        if c >= 0 then
          if (Tokens[c].Kind <> tkFunction) or (i < c) or (i > PyNcEnd(c)) then Continue;
        if not PyMfHeader(d + 2, h) then Continue;
        who := Qual(d);
      end
      else
      begin
        foreign := False;
        c := ClassDeco(d);
        if (c = 2) or (PySubOuter(d, first) >= 0) then Continue;
        q := MethOf(d, 0, '__new__');
        if (q >= 0) or foreign then Continue;
        q := MethOf(d, 0, '__init__');
        if foreign then Continue;
        self := 1;
        if q >= 0 then
        begin
          if not PyMfHeader(q + 2, h) then Continue;
          who := Qual(q);
        end
        else if c = 1 then
        begin
          if not DcHeader(d) then Continue;
          who := w + '.__init__';
        end
        else
        begin
          { does a class of the chain have a decorator that makes one? }
          if (Tokens[d + 2].Kind = tkLParen) and (Tokens[d + 3].Kind <> tkRParen) then Continue;
          if Tokens[i + 2].Kind in [tkRParen, tkStar, tkPow] then Continue;
          h.n := 0;
          msg := w + '() takes no arguments';
        end;
      end;
      if msg = '' then msg := PyMfWrong(i + 1, h, self, who)
      else if PySubTop(i + 2, PySubClose(i + 1), tkStar, '') >= 0 then msg := '';
      if msg = '' then Continue;
      if not Only(d + 1) then Continue;
    end
    else
    begin
      { self.m(..), and v.m(..) of a v that is only ever C(..) }
      if (i < 2) or (Tokens[i - 2].Kind <> tkIdent) then Continue;
      if i > 2 then if Tokens[i - 3].Kind = tkDot then Continue;
      c := -1;
      if PyNcIs(i - 2, 'self') then
      begin
        c := PySubOuter(i, first);
        while (c >= 0) and (Tokens[c].Kind <> tkClass) do c := PySubOuter(c, first);
      end
      else
      begin
        full := PyLexTokText(i - 2);
        for k := first to TokCount - 4 do
          if (c < 0) and PyNcIs(k, full) and PyNcLineStart(k, first) and (Tokens[k + 1].Kind = tkAssign) and
             (Tokens[k + 2].Kind = tkIdent) and (Tokens[k + 3].Kind = tkLParen) then
          begin
            z := PySubClose(k + 3);
            if not (Tokens[z + 1].Kind in [tkNewline, tkSemicolon]) then Continue;
            c := PySubClassAt(PyLexTokText(k + 2), first);
            if c >= 0 then
              if PyNcBinds(first, TokCount - 1, k, z, full) or not Only(c + 1) then begin c := -1; Break; end;
          end;
      end;
      if c < 0 then Continue;
      foreign := False;
      d := MethOf(c, 0, w);
      if (d < 0) or foreign then Continue;
      if Tokens[d + 2].Kind <> tkLParen then Continue;
      if not PyMfHeader(d + 2, h) then Continue;
      if h.n + h.star = 0 then Continue;
      msg := PyMfWrong(i + 1, h, 1, Qual(d));
      if msg = '' then Continue;
      if Elsewhere(w, c, d, not PyNcIs(i - 2, 'self')) then Continue;
      if not PyNcIs(d + 3, 'self') then Continue;
      Dec(i, 2);
    end;
    if PxxDbgEnabled('n.misfit') then WriteLn('PXXDBG n.misfit line ', Tokens[i].Line, ': ', msg);
    WarnAt(Tokens[i].Line, 'Nil Python: ' + msg + ' (a TypeError when the call runs)');
    { NAME(a, k=b) is pycall_misfit_l("..", [a, b]) }
    z := i + 1;
    while Tokens[z].Kind <> tkLParen do Inc(z);
    e := PySubClose(z);
    PyTbInit(b);
    PyTbAdd(b, tkRBrack, '', Tokens[i].Line);
    PyTbInsert(e, b);
    k := z + 1;
    while Tokens[k].Kind <> tkRBrack do
    begin
      if Tokens[k + 1].Kind = tkAssign then RemoveTokens(k, 2);
      while not (Tokens[k].Kind in [tkComma, tkRBrack]) do
      begin
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then k := PySubClose(k)
        else if PyNcIs(k, 'lambda') then k := PyLambdaColon(k);
        Inc(k);
      end;
      if Tokens[k].Kind = tkComma then Inc(k);
    end;
    PyTbInit(b);
    PyTbAdd(b, tkString, msg, Tokens[i].Line);
    PyTbAdd(b, tkComma, '', Tokens[i].Line);
    PyTbAdd(b, tkLBrack, '', Tokens[i].Line);
    PyTbInsert(z + 1, b);
    if z > i + 1 then RemoveTokens(i + 1, z - i - 1);
    PyNcSetName(i, 'pycall_misfit_l');
  end;
end;

{ `a, (d[i], o.x) = v` is `a, t = v` and `(d[i], o.x) = t`: a group inside the
  targets that holds more than names. }
var PySubNestN: Integer;

procedure PySubNestTargets(lo: Integer);
var i, a, z, e, k, q, g, line: Integer; hard, inl, all: Boolean; w: AnsiString; b, tail: TPyTokBuf;
begin
  i := lo;
  if i < 0 then i := 0;
  while i < TokCount - 5 do
  begin
    Inc(i);
    if not (Tokens[i].Kind in [tkIdent, tkLParen, tkLBrack, tkStar]) then Continue;
    inl := False;
    if not PyNcLineStart(i, lo) then
    begin
      { `if x: a, (b.c) = v` }
      if Tokens[i - 1].Kind <> tkColon then Continue;
      k := i - 1;
      while (k > lo) and not PyNcLineStart(k, lo) do Dec(k);
      if not ((Tokens[k].Kind in [tkIf, tkElse, tkWhile, tkTry, tkExcept, tkFinally, tkFunction, tkClass]) or
              PyNcIs(k, 'elif') or PyNcIs(k, 'for') or PyNcIs(k, 'with') or PyNcIs(k, 'case')) or
         (PySubTop(k, i, tkColon, '') <> i - 1) then Continue;
      inl := True;
    end;
    e := PySubLineEnd(i);
    if e < 0 then Continue;
    q := PySubTop(i, e, tkAssign, '');
    if q < 0 then Continue;
    k := PySubTop(i, e, tkSemicolon, '');
    if k >= 0 then begin if k < q then Continue; e := k; end;
    k := PySubTop(i, q, tkColon, '');
    if k >= 0 then Continue;
    if PySubTop(q + 1, e, tkAssign, '') >= 0 then Continue;      { a = b = v }
    { the list of targets, out of its own brackets }
    a := i;
    z := q;
    while (Tokens[a].Kind in [tkLParen, tkLBrack]) and (PySubClose(a) = z - 1) do begin Inc(a); Dec(z); end;
    if PySubTop(a, z, tkComma, '') < 0 then Continue;
    hard := False;
    k := a;
    while k < z do
    begin
      if Tokens[k].Kind in [tkLParen, tkLBrack] then
      begin
        g := PySubClose(k);
        if (g < 0) or (g >= z) or not ((g + 1 = z) or (Tokens[g + 1].Kind = tkComma)) then begin hard := False; Break; end;
        hard := True;
      end;
      k := PySubTop(k, z, tkComma, '');
      if k < 0 then Break;
      Inc(k);
    end;
    if not hard then Continue;
    line := Tokens[i].Line;
    PyTbInit(tail);
    { targets are stored from left to right: with a subscript or an attribute
      among them, what stands behind a group waits for it }
    all := False;
    for k := a to z - 1 do
      if (Tokens[k].Kind = tkDot) or
         ((Tokens[k].Kind = tkLBrack) and (Tokens[k - 1].Kind in [tkIdent, tkRBrack, tkRParen])) then all := True;
    hard := False;
    k := a;
    while k < z do
    begin
      if (Tokens[k].Kind in [tkLParen, tkLBrack]) or hard and all then
      begin
        hard := True;
        if Tokens[k].Kind = tkStar then Inc(k);
        g := PySubTop(k, z, tkComma, '');
        if g < 0 then g := z;
        Dec(g);
        Inc(PySubNestN);
        w := '_pxxnt_' + AIntToStr(PySubNestN);
        if inl then PyTbAdd(tail, tkSemicolon, '', line) else PyTbAdd(tail, tkNewline, '', line);
        for q := k to g do PyTbTok(tail, Tokens[q]);
        PyTbAdd(tail, tkAssign, '', line);
        PyTbAdd(tail, tkIdent, w, line);
        PyTbInit(b);
        PyTbAdd(b, tkIdent, w, line);
        RemoveTokens(k, g - k + 1);
        PyTbInsert(k, b);
        z := z - (g - k);
        e := e - (g - k);
      end;
      k := PySubTop(k, z, tkComma, '');
      if k < 0 then Break;
      Inc(k);
    end;
    PyTbInsert(e, tail);
  end;
end;

{ `typing.get_type_hints(X)` and `X.__dataclass_fields__` }
procedure PySubHints(lo: Integer);
var i, a, z, k: Integer; b: TPyTokBuf; imp, more: Boolean;
begin
  imp := PySubImports(lo, 'typing', 'get_type_hints');
  for i := TokCount - 3 downto lo + 1 do
    if PyNcIs(i, 'get_type_hints') and (Tokens[i + 1].Kind = tkLParen) and
       (imp and (Tokens[i - 1].Kind <> tkDot) or (Tokens[i - 1].Kind = tkDot) and PyNcIs(i - 2, 'typing')) then
    begin
      a := i;
      if Tokens[i - 1].Kind = tkDot then a := i - 2;
      z := PySubClose(i + 1);
      k := PySubTop(i + 2, z, tkComma, '');
      if k >= 0 then begin RemoveTokens(k, z - k); z := k; end;
      PySubLo[0] := i + 2;
      PySubHi[0] := z;
      PySubSnippet('pytype_hints(__a0__, (__a0__).__annotations__)'#10, Tokens[i].Line, b);
      while b.T[b.N - 1].Kind <> tkRParen do Dec(b.N);
      RemoveTokens(a, z - a + 1);
      PyTbInsert(a, b);
    end
    else if PyNcIs(i, '__dataclass_fields__') and (Tokens[i - 1].Kind = tkDot) and (Tokens[i + 1].Kind <> tkAssign) then
    begin
      { back over `a.b(..)[..]` }
      a := i - 1;
      repeat
        Dec(a);
        while (a > lo) and (Tokens[a].Kind in [tkRParen, tkRBrack]) do
        begin
          k := 0;
          repeat
            if Tokens[a].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(k)
            else if Tokens[a].Kind in [tkLParen, tkLBrack, tkBegin] then Dec(k);
            Dec(a);
          until (k = 0) or (a <= lo);
        end;
        more := (Tokens[a].Kind = tkIdent) and (Tokens[a - 1].Kind = tkDot);
        if more then Dec(a);
      until not more;
      if Tokens[a].Kind <> tkIdent then Continue;
      PySubLo[0] := a;
      PySubHi[0] := i - 1;
      PySubSnippet('pydc_fieldmap(__a0__)'#10, Tokens[i].Line, b);
      while b.T[b.N - 1].Kind <> tkRParen do Dec(b.N);
      RemoveTokens(a, i - a + 1);
      PyTbInsert(a, b);
      PyDcFieldsWanted := True;
    end
    else if (Tokens[i].Kind = tkString) and (Tokens[i - 1].Kind = tkComma) and (PyLexTokText(i) = '__dataclass_fields__') and
            (Tokens[i + 1].Kind = tkRParen) then
    begin
      { hasattr(x, "__dataclass_fields__") }
      a := i;
      k := 0;
      while (a > lo) and ((k > 0) or (Tokens[a].Kind <> tkLParen)) do
      begin
        Dec(a);
        if Tokens[a].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(k)
        else if (Tokens[a].Kind in [tkLParen, tkLBrack, tkBegin]) and (k > 0) then
        begin Dec(k); if k = 0 then Dec(a); end;
      end;
      if not PyNcIs(a - 1, 'hasattr') then Continue;
      PyNcSetName(a - 1, 'pydc_is_dataclass');
      RemoveTokens(i - 1, 2);
      PyDcFieldsWanted := True;
    end;
end;

{ `math.gcd(*xs)`, and gcd of more than the six that pylib takes one by one:
  `pymath_gcdn([*xs])`. }
procedure PySubMathMany(lo: Integer; const nm: AnsiString);
var i, z, k, n: Integer; b: TPyTokBuf; imp, star: Boolean;
begin
  imp := PySubImports(lo, 'math', nm);
  for i := TokCount - 5 downto lo + 1 do
    if PyNcIs(i, nm) and (Tokens[i + 1].Kind = tkLParen) and
       ((Tokens[i - 1].Kind = tkDot) and (i > lo + 1) and PyNcIs(i - 2, 'math') or
        imp and not (Tokens[i - 1].Kind in [tkDot, tkFunction])) then
    begin
      z := PySubClose(i + 1);
      if z < 0 then Continue;
      star := False;
      n := 1;
      k := i + 2;
      while k < z do
      begin
        if Tokens[k].Kind = tkStar then star := True;
        k := PySubTop(k, z, tkComma, '');
        if k < 0 then Break;
        Inc(n);
        Inc(k);
      end;
      if not (star or (n > 6) or (z = i + 2)) then Continue;
      PyTbInit(b);
      PyTbAdd(b, tkRBrack, '', Tokens[i].Line);
      PyTbInsert(z, b);
      PyTbInit(b);
      PyTbAdd(b, tkLBrack, '', Tokens[i].Line);
      PyTbInsert(i + 2, b);
      PyNcSetName(i, 'pymath_' + nm + 'n');
      if Tokens[i - 1].Kind = tkDot then RemoveTokens(i - 2, 2);
    end;
end;

{ `math.hypot(a, b, c)` is `math.dist((a, b, c), (0, 0, 0))`: math.pas has the
  one of two. }
procedure PySubHypot(lo: Integer);
var i, z, k, n, a: Integer; b: TPyTokBuf; imp: Boolean;
begin
  imp := PySubImports(lo, 'math', 'hypot');
  for i := TokCount - 6 downto lo + 1 do
    if PyNcIs(i, 'hypot') and (Tokens[i + 1].Kind = tkLParen) and
       ((Tokens[i - 1].Kind = tkDot) and PyNcIs(i - 2, 'math') or imp and not (Tokens[i - 1].Kind in [tkDot, tkFunction])) then
    begin
      z := PySubClose(i + 1);
      if z < 0 then Continue;
      n := 1;
      k := i + 2;
      a := 0;
      while k < z do
      begin
        if Tokens[k].Kind = tkStar then a := 1;
        k := PySubTop(k, z, tkComma, '');
        if k < 0 then Break;
        Inc(n);
        Inc(k);
      end;
      if Tokens[z - 1].Kind = tkComma then Dec(n);
      if (n = 2) or (n < 1) or (z = i + 2) or (a > 0) then Continue;
      PyTbInit(b);
      if (n = 1) and (Tokens[z - 1].Kind <> tkComma) then PyTbAdd(b, tkComma, '', Tokens[i].Line);
      PyTbAdd(b, tkRParen, '', Tokens[i].Line);
      PyTbAdd(b, tkComma, '', Tokens[i].Line);
      PyTbAdd(b, tkLParen, '', Tokens[i].Line);
      for k := 1 to n do
      begin
        if k > 1 then PyTbAdd(b, tkComma, '', Tokens[i].Line);
        PyTbAdd(b, tkInteger, '0', Tokens[i].Line);
        b.T[b.N - 1].IVal := 0;
      end;
      if n = 1 then PyTbAdd(b, tkComma, '', Tokens[i].Line);
      PyTbAdd(b, tkRParen, '', Tokens[i].Line);
      PyTbInsert(z, b);
      PyTbInit(b);
      PyTbAdd(b, tkLParen, '', Tokens[i].Line);
      PyTbInsert(i + 2, b);
      PyNcSetName(i, 'dist');
      if Tokens[i - 1].Kind <> tkDot then PyNcSetName(i, '_pxxdist');
    end;
  PySubMathMany(lo, 'hypot');
  PySubMathMany(lo, 'gcd');
  PySubMathMany(lo, 'lcm');
  { `from math import hypot`: dist with it }
  k := 0;
  for i := lo + 1 to TokCount - 3 do if PyNcIs(i, '_pxxdist') then k := 1;
  if k > 0 then
  begin
    PySubSnippet('from math import dist as _pxxdist'#10, Tokens[PySubTopLine(lo)].Line, b);
    PySubInsertTop(PySubTopLine(lo), lo, b);
  end;
end;

{ `except* T as e:` splits the group that arrives (lib/rtl/mimic__pxxeg.py):

      try: ..                      try: ..
      except* T as e:              except BaseException as _pxxeg_1:
          HANDLER                      _pxxes_1 = _pxxeg.Star(_pxxeg_1)
                                       if _pxxes_1.take(T):
                                           e = _pxxes_1.part
                                           try:
                                               HANDLER
                                           except BaseException as _pxxeg_1: _pxxes_1.threw(_pxxeg_1)
                                       _pxxes_1.end()

  A bare `raise` of the handler raises the part. }
var PySubStarN: Integer;

procedure PySubExceptStar(lo: Integer);
var i, k, c, z, d, ty0, ty1, line, first: Integer; b: TPyTokBuf; used, names: Boolean; num, nm: AnsiString;

  procedure Line_(const t: AnsiString);
  var x: TPyTokBuf;
  begin
    PySubSnippet(t + #10, line, x);
    while (x.N > 0) and (x.T[x.N - 1].Kind in [tkNewline, tkEOF]) do Dec(x.N);
    PyTbCat(b, x);
  end;

begin
  used := False;
  names := False;
  for i := lo + 1 to TokCount - 3 do
    if (PyNcIs(i, 'ExceptionGroup') or PyNcIs(i, 'BaseExceptionGroup')) and (Tokens[i - 1].Kind <> tkDot) then names := True;
  { a class of that name of the file's own }
  if (PySubClassAt('ExceptionGroup', lo) >= 0) or (PySubClassAt('BaseExceptionGroup', lo) >= 0) then names := False;
  i := TokCount - 4;
  while i > lo do
  begin
    Dec(i);
    if (Tokens[i].Kind <> tkExcept) or (Tokens[i + 1].Kind <> tkStar) or not PyNcLineStart(i, lo) then Continue;
    { the last arm: back to the first one of this try }
    first := i;
    while (Tokens[first - 1].Kind = tkDedent) do
    begin
      d := 0;
      k := first - 1;
      repeat
        if Tokens[k].Kind = tkDedent then Inc(d) else if Tokens[k].Kind = tkIndent then Dec(d);
        Dec(k);
      until (d = 0) or (k <= lo);
      while (k > lo) and not PyNcLineStart(k, lo) do Dec(k);
      if Tokens[k].Kind <> tkExcept then Break;
      first := k;
    end;
    Inc(PySubStarN);
    num := AIntToStr(PySubStarN);
    line := Tokens[first].Line;
    PyTbInit(b);
    Line_('except BaseException as _pxxeg_' + num + ': pass');
    { without the `pass`, however it was laid out }
    while b.T[b.N - 1].Kind <> tkColon do Dec(b.N);
    PyTbAdd(b, tkNewline, '', line);
    PyTbAdd(b, tkIndent, '', line);
    Line_('_pxxes_' + num + ' = _pxxeg.Star(_pxxeg_' + num + ')');
    PyTbAdd(b, tkNewline, '', line);
    k := first;
    z := k;
    while (Tokens[k].Kind = tkExcept) and (Tokens[k + 1].Kind = tkStar) do
    begin
      line := Tokens[k].Line;
      c := PySubTop(k + 2, PySubLineEnd(k), tkColon, '');
      z := PyNcEnd(k);
      if (c < 0) or (z < 0) then Exit;
      ty0 := k + 2;
      ty1 := c;
      nm := '';
      if PyNcIs(c - 2, 'as') then begin ty1 := c - 2; nm := PyLexTokText(c - 1); end;
      PyTbAdd(b, tkIf, 'if', line);
      Line_('_pxxes_' + num + '.take');
      PyTbAdd(b, tkLParen, '', line);
      for d := ty0 to ty1 - 1 do PyTbTok(b, Tokens[d]);
      PyTbAdd(b, tkRParen, '', line);
      PyTbAdd(b, tkColon, '', line);
      PyTbAdd(b, tkNewline, '', line);
      PyTbAdd(b, tkIndent, '', line);
      if nm <> '' then
      begin
        Line_(nm + ' = _pxxes_' + num + '.part');
        PyTbAdd(b, tkNewline, '', line);
      end;
      PyTbAdd(b, tkTry, 'try', line);
      PyTbAdd(b, tkColon, '', line);
      { the handler, NEWLINE INDENT .. DEDENT }
      d := c + 1;
      ty0 := 0;            { > 0: inside a handler or a def of the handler }
      ty1 := 0;
      while d < z do
      begin
        if Tokens[d].Kind = tkIndent then Inc(ty1)
        else if Tokens[d].Kind = tkDedent then begin Dec(ty1); if ty1 < ty0 then ty0 := 0; end
        else if (ty0 = 0) and (Tokens[d].Kind in [tkExcept, tkFunction]) then ty0 := ty1 + 1;
        PyTbTok(b, Tokens[d]);
        if (Tokens[d].Kind = tkRaise) and (Tokens[d + 1].Kind in [tkNewline, tkSemicolon]) and (ty0 = 0) then
          Line_('_pxxes_' + num + '.part');
        Inc(d);
      end;
      Line_('except BaseException as _pxxeg_' + num + ': pass');
      while b.T[b.N - 1].Kind <> tkColon do Dec(b.N);
      PyTbAdd(b, tkNewline, '', line);
      PyTbAdd(b, tkIndent, '', line);
      Line_('_pxxes_' + num + '.threw(_pxxeg_' + num + ')');
      PyTbAdd(b, tkNewline, '', line);
      PyTbAdd(b, tkDedent, '', line);
      PyTbAdd(b, tkDedent, '', line);
      k := z;
    end;
    Line_('_pxxes_' + num + '.end()');
    PyTbAdd(b, tkNewline, '', line);
    PyTbAdd(b, tkDedent, '', line);
    RemoveTokens(first, z - first);
    PyTbInsert(first, b);
    used := True;
    i := first + 1;
    { the arms inside the handlers, if any }
    i := i + b.N;
  end;
  if not (used or names) then Exit;
  num := '';
  if names then
  begin
    for i := lo + 1 to TokCount - 3 do
      if PyNcIs(i, 'BaseExceptionGroup') and (Tokens[i + 1].Kind = tkLParen) and not (Tokens[i - 1].Kind in [tkClass, tkDot]) then
        PyNcSetName(i, '_pxxeg_group');
    num := 'from _pxxeg import ExceptionGroup, BaseExceptionGroup, group as _pxxeg_group'#10;
  end;
  if used then num := 'import _pxxeg'#10 + num;
  i := PySubTopLine(lo);
  PySubSnippet(num, Tokens[i].Line, b);
  PySubInsertTop(i, lo, b);
end;

{ `doctest.testmod()` and `doctest.run_docstring_examples(f, globals())` run
  the examples of this file's docstrings through exec, which sees no name of a
  compiled program. The call gets what lib/rtl/mimic_doctest.py needs: each
  docstring with its qualified name and its line, and the module's names that
  the examples mention, a module among them as an object that holds what the
  examples read of it. An import that stands only in an example is added to
  the file, under a name of its own. }
procedure PySubDoctestAt(lo, callAt: Integer; var imps: AnsiString);
var i, k, c, n, at, line, depth, pend, mb, me: Integer;
    kind: array[0..63] of Byte;             { of the suite: 0 module, 1 class, 2 def }
    pre: array[0..63] of AnsiString;        { its qualified name }
    top, mods, subs, chains, names, text, nm, asn, pendName, dtName: AnsiString;
    docs, b: TPyTokBuf; hit: Boolean; endAt: Integer;

  procedure Import(const line: AnsiString);
  begin
    if Pos(#10 + line + #10, #10 + imps) = 0 then imps := imps + line + #10;
  end;

  function Word(const t: AnsiString; var p: Integer): AnsiString;
  { the dotted name at p, '' when none is there }
  var q: Integer;
  begin
    q := p;
    while (p <= Length(t)) and (t[p] in ['a'..'z', 'A'..'Z', '_', '0'..'9', '.', #128..#255]) do Inc(p);
    Word := Copy(t, q, p - q);
  end;

  procedure Blanks(const t: AnsiString; var p: Integer);
  begin
    while (p <= Length(t)) and (t[p] = ' ') do Inc(p);
  end;

  procedure Add(var list: AnsiString; const w: AnsiString);
  begin
    if (w <> '') and (Pos(':' + w + ':', list) = 0) then list := list + w + ':';
  end;

  procedure AddName(const w, v: AnsiString);
  begin
    if Pos(':' + w + ':', chains) > 0 then Exit;
    Add(chains, w);
    names := names + '"' + w + '": ' + v + ', ';
  end;

  { an import line of an example }
  procedure ExampleImport(const t: AnsiString; p: Integer);
  var m, w, a: AnsiString; isFrom: Boolean;
  begin
    isFrom := Copy(t, p, 5) = 'from ';
    if isFrom then Inc(p, 5) else Inc(p, 7);
    Blanks(t, p);
    m := Word(t, p);
    if (m = '') or (m[1] = '.') or (m = '__future__') then Exit;
    if isFrom then
    begin
      Blanks(t, p);
      if Copy(t, p, 7) <> 'import ' then Exit;
      Inc(p, 7);
    end;
    repeat
      Blanks(t, p);
      if (p <= Length(t)) and (t[p] = '(') then begin Inc(p); Blanks(t, p); end;
      if isFrom then w := Word(t, p) else w := m;
      if w = '' then Exit;
      a := w;
      Blanks(t, p);
      if Copy(t, p, 3) = 'as ' then begin Inc(p, 3); Blanks(t, p); a := Word(t, p); Blanks(t, p); end
      else if not isFrom and (Pos('.', a) > 0) then a := Copy(a, 1, Pos('.', a) - 1);
      if (Pos(':' + a + ':', top) = 0) and (Pos(':' + a + ':', mods) = 0) then
      begin
        if isFrom then
        begin
          Import('from ' + m + ' import ' + w + ' as _pxxdt_' + a);
          Add(top, a);
          AddName(a, '_pxxdt_' + a);
        end
        else
        begin
          if (a = w) or (Pos('.', w) = 0) then Import('import ' + w + ' as _pxxdt_' + a) else Import('import ' + w);
          Add(mods, a);
          if (a = w) or (Pos('.', w) = 0) then Add(subs, '=' + a);
        end;
      end;
      if (p > Length(t)) or (t[p] <> ',') then Exit;
      Inc(p);
      Blanks(t, p);
      if not isFrom then m := Word(t, p);
    until False;
  end;

  { the example lines of a docstring; round 0 its imports, 1 its names }
  procedure Examples(const doc: AnsiString; round: Integer);
  var p, e: Integer; t, w, h: AnsiString; q: AnsiChar;
  begin
    p := 1;
    while p <= Length(doc) do
    begin
      e := p;
      while (e <= Length(doc)) and (doc[e] <> #10) do Inc(e);
      t := Copy(doc, p, e - p);
      p := e + 1;
      e := 1;
      Blanks(t, e);
      if (Copy(t, e, 3) <> '>>>') and (Copy(t, e, 3) <> '...') then Continue;
      Inc(e, 3);
      Blanks(t, e);
      if (Copy(t, e, 7) = 'import ') or (Copy(t, e, 5) = 'from ') then
      begin
        if round = 0 then ExampleImport(t, e);
        Continue;
      end;
      if round = 0 then Continue;
      q := #0;
      while e <= Length(t) do
        if q <> #0 then
        begin
          if t[e] = '\' then Inc(e) else if t[e] = q then q := #0;
          Inc(e);
        end
        else if t[e] = '#' then Break
        else if t[e] in [#39, '"'] then begin q := t[e]; Inc(e); end
        else if t[e] in ['0'..'9'] then
          while (e <= Length(t)) and (t[e] in ['0'..'9', 'a'..'z', 'A'..'Z', '_', '.']) do Inc(e)
        else if t[e] = '.' then begin Inc(e); w := Word(t, e); end
        else
        begin
          w := Word(t, e);
          if w = '' then begin Inc(e); Continue; end;
          { names in an f-string count: they are read }
          if (e <= Length(t)) and (t[e] in [#39, '"']) and (Length(w) <= 2) and (w[1] in ['r', 'b', 'u', 'R', 'B', 'U']) then
          begin
            q := t[e];
            Inc(e);
            Continue;
          end;
          h := w;
          if Pos('.', w) > 0 then h := Copy(w, 1, Pos('.', w) - 1);
          if Pos(':' + h + ':', mods) > 0 then Add(subs, w)
          else if Pos(':' + h + ':', top) > 0 then AddName(h, h);
        end;
    end;
  end;

  { the object for module `path` (read as `expr`): what `subs` has below it }
  function ModObj(const path, expr: AnsiString): AnsiString;
  var p, q: Integer; w, rest, seen: AnsiString;
  begin
    Result := dtName + '._pxx_mod({';
    seen := ':';
    p := 1;
    while p < Length(subs) do
    begin
      q := p + 1;
      while subs[q] <> ':' do Inc(q);
      w := Copy(subs, p + 1, q - p - 1);
      p := q;
      if Copy(w, 1, Length(path) + 1) <> path + '.' then Continue;
      rest := Copy(w, Length(path) + 2, Length(w));
      if Pos('.', rest) > 0 then rest := Copy(rest, 1, Pos('.', rest) - 1);
      if (rest = '') or (Pos(':' + rest + ':', seen) > 0) then Continue;
      seen := seen + rest + ':';
      if ((path = 'os') and (rest = 'path')) or (Pos(':@' + path + '.' + rest + ':', subs) > 0) then
        Result := Result + '"' + rest + '": ' + ModObj(path + '.' + rest, expr + '.' + rest) + ', '
      else
        Result := Result + '"' + rest + '": ' + expr + '.' + rest + ', ';
    end;
    Result := Result + '})';
  end;

  { token of the docstring behind the header at h, or -1 }
  function DocOf(h: Integer): Integer;
  var d: Integer;
  begin
    d := 0;
    while (Tokens[h].Kind <> tkEOF) and not ((d = 0) and (Tokens[h].Kind = tkColon)) do
    begin
      if Tokens[h].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
      else if Tokens[h].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d);
      Inc(h);
    end;
    Inc(h);
    while Tokens[h].Kind in [tkNewline, tkIndent] do Inc(h);
    DocOf := -1;
    if (Tokens[h].Kind = tkString) and (Tokens[h + 1].Kind in [tkNewline, tkSemicolon, tkDedent, tkEOF]) then DocOf := h;
  end;

  procedure AddDoc(const q: AnsiString; h, line: Integer);
  begin
    PyTbAdd(docs, tkLParen, '', line);
    PyTbAdd(docs, tkString, q, line);
    PyTbAdd(docs, tkComma, '', line);
    if h >= 0 then
    begin
      PyTbAdd(docs, tkString, PyCleanDoc(PyLexTokText(h)), line);
      text := PyCleanDoc(PyLexTokText(h));
      Examples(text, 0);
      line := Tokens[h].Line;
    end
    else PyTbAdd(docs, tkNil, 'None', line);
    PyTbAdd(docs, tkComma, '', line);
    PyTbInt(docs, line - 1, line);
    PyTbAdd(docs, tkRParen, '', line);
    PyTbAdd(docs, tkComma, '', line);
  end;

begin
  { a call of the module's own sees only what is bound in front of it }
  endAt := callAt;
  if PySubDefOf(callAt, lo) >= 0 then endAt := TokCount;

  dtName := '_pxxdoctest';
  top := ':'; mods := ':'; subs := ':'; chains := ':'; names := '{';
  { first the names of the module's scope, then the docstrings }
  for n := 0 to 1 do
  begin
    if n = 1 then
    begin
      PyTbInit(docs);
      i := lo;
      while Tokens[i].Kind = tkNewline do Inc(i);
      line := Tokens[i].Line;
      PyTbAdd(docs, tkLBrack, '', line);
      k := -1;
      if (Tokens[i].Kind = tkString) and (Tokens[i + 1].Kind = tkNewline) then k := i;
      AddDoc('', k, line);
    end;
    depth := 0; kind[0] := 0; pre[0] := '';
    pend := 0; pendName := '';
    i := lo;
    while i < TokCount - 1 do
    begin
      if Tokens[i].Kind = tkIndent then
      begin
        if depth < 63 then Inc(depth);
        kind[depth] := kind[depth - 1];
        pre[depth] := pre[depth - 1];
        if pend > 0 then begin kind[depth] := pend; pre[depth] := pendName; end;
        if (kind[depth - 1] = 2) then kind[depth] := 2;
        pend := 0;
      end
      else if Tokens[i].Kind = tkDedent then begin if depth > 0 then Dec(depth); end
      else if not (Tokens[i].Kind in [tkNewline, tkSemicolon]) and
              ((i = lo) or (Tokens[i - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon])) then
      begin
        { one statement, up to c }
        pend := 0;
        c := i;
        while not (Tokens[c].Kind in [tkNewline, tkSemicolon, tkEOF, tkIndent, tkDedent]) do Inc(c);
        k := i;
        if PyNcIs(k, 'async') then Inc(k);
        if Tokens[k].Kind in [tkFunction, tkClass] then
        begin
          nm := PyLexTokText(k + 1);
          pendName := pre[depth] + '.' + nm;
          pend := 2;
          if Tokens[k].Kind = tkClass then pend := 1;
          if (n = 0) and (kind[depth] = 0) and (i < endAt) then Add(top, nm);
          if (n = 1) and (kind[depth] < 2) and (i < endAt) then AddDoc(pendName, DocOf(k), Tokens[k].Line);
        end
        else if (n = 0) and (kind[depth] = 0) and (i < endAt) then
        begin
          if (Tokens[k].Kind = tkUses) or PyNcIs(k, 'from') then
          begin
            hit := PyNcIs(k, 'from');
            while hit and (k < c) and (Tokens[k].Kind <> tkUses) do Inc(k);
            Inc(k);
            nm := ''; asn := '';
            while k <= c do
            begin
              if (Tokens[k].Kind = tkComma) or (k = c) then
              begin
                if asn = '' then
                begin
                  asn := nm;
                  if Pos('.', nm) > 0 then
                  begin
                    asn := Copy(nm, 1, Pos('.', nm) - 1);
                    Add(subs, '@' + nm);
                  end;
                end;
                if hit and (nm <> 'path') then Add(top, asn) else Add(mods, asn);
                nm := ''; asn := '';
              end
              else if PyNcIs(k, 'as') then begin asn := PyLexTokText(k + 1); Inc(k); end
              else if Tokens[k].Kind = tkDot then nm := nm + '.'
              else if not (Tokens[k].Kind in [tkLParen, tkRParen, tkNewline]) then nm := nm + PyLexTokText(k);
              Inc(k);
            end;
          end
          else
          begin
            { targets: all before the last `=` of the line, a loop's, an `as` }
            mb := i; me := i;
            if (Tokens[i].Kind = tkFor) or PyNcIs(i, 'for') then
              while (me < c) and (Tokens[me].Kind <> tkIn) do Inc(me)
            else
            begin
              line := 0;
              for k := i to c - 1 do
                if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(line)
                else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(line)
                else if (line = 0) and (Tokens[k].Kind = tkAssign) then me := k;
              if (me > i) and (Tokens[i + 1].Kind = tkColon) then me := i + 1;
            end;
            for k := mb to me - 1 do
              if (Tokens[k].Kind = tkIdent) and not PyNcIs(k, 'for') and
                 not (Tokens[k + 1].Kind in [tkDot, tkLBrack, tkLParen]) and
                 ((k = lo) or not (Tokens[k - 1].Kind in [tkDot, tkLBrack, tkLParen]) or (k = mb)) then
                Add(top, PyLexTokText(k));
          end;
        end;
        i := c;
        Continue;
      end;
      Inc(i);
    end;
  end;
  PyTbAdd(docs, tkRBrack, '', Tokens[lo].Line);
  { the names, now that every import is known }
  i := 0;
  while i < docs.N do
  begin
    if (docs.T[i].Kind = tkString) and (docs.T[i - 1].Kind = tkComma) then
    begin
      SetLength(text, docs.T[i].SLen);
      for k := 1 to docs.T[i].SLen do text[k] := TokChars[docs.T[i].SOffset + k - 1];
      Examples(text, 1);
    end;
    Inc(i);
  end;
  i := 1;
  while i < Length(mods) do
  begin
    k := i + 1;
    while mods[k] <> ':' do Inc(k);
    nm := Copy(mods, i + 1, k - i - 1);
    asn := nm;
    if Pos(':=' + nm + ':', subs) > 0 then asn := '_pxxdt_' + nm;
    if (Pos(':' + nm + '.', subs) > 0) or (Pos(':=' + nm + ':', subs) > 0) or (Pos(':' + nm + ':', subs) > 0) then
      AddName(nm, ModObj(nm, asn));
    i := k;
  end;
  names := names + '}';

  i := callAt;
  c := PySubClose(i + 1);
  line := Tokens[c].Line;
  { globals() is these names }
  for k := c - 1 downto i + 2 do
    if PyNcIs(k, 'globals') and (Tokens[k + 1].Kind = tkLParen) and (Tokens[k + 2].Kind = tkRParen) then
    begin
      RemoveTokens(k, 2);
      PyNcSetName(k, 'None');
      Tokens[k].Kind := tkNil;
      Dec(c, 2);
    end;
  PyTbInit(b);
  if not (Tokens[c - 1].Kind in [tkComma, tkLParen]) then PyTbAdd(b, tkComma, '', line);
  PyTbAdd(b, tkIdent, '_pxx_docs', line);
  PyTbAdd(b, tkAssign, '', line);
  PyTbCat(b, docs);
  PyTbInsert(c, b);
  Inc(c, b.N);
  PySubSnippet(', _pxx_names=' + names + ', _pxx_file=__file__', line, b);
  while (b.N > 0) and (b.T[b.N - 1].Kind in [tkNewline, tkEOF]) do Dec(b.N);
  PyTbInsert(c, b);
end;

procedure PySubDoctest(lo: Integer);
var i, at: Integer; hit: Boolean; imps: AnsiString; b: TPyTokBuf;
begin
  hit := False;
  for i := lo to TokCount - 3 do
    if PyNcIs(i, 'doctest') then begin hit := True; Break; end;
  if not hit then Exit;
  imps := 'import doctest as _pxxdoctest' + #10;
  hit := False;
  for i := TokCount - 3 downto lo + 1 do
    if (PyNcIs(i, 'testmod') or PyNcIs(i, 'run_docstring_examples')) and (Tokens[i + 1].Kind = tkLParen) and
       (Tokens[i - 1].Kind <> tkFunction) then
    begin
      PySubDoctestAt(lo, i, imps);
      hit := True;
    end;
  if not hit then Exit;
  at := PySubImportSpot(lo);
  PySubSnippet(imps, Tokens[at].Line, b);
  PySubInsertTop(at, lo, b);
end;

{ `list.__len__(x)` is `len(x)`, `str.__add__(a, b)` is `a + b`, and
  `object.__repr__(x)` the repr an object without one has. Not in a method over
  its own self: the class there is one below list, str (PySubSuper's ground). }
procedure PySubTypeDunders(lo: Integer);
const N = 40;
      D: array[0..N - 1] of AnsiString = ('add', 'sub', 'mul', 'truediv', 'floordiv', 'mod', 'pow', 'eq', 'ne', 'lt', 'le', 'gt', 'ge',
        'and', 'or', 'xor', 'lshift', 'rshift', 'contains', 'getitem', 'len', 'str', 'repr', 'hash', 'iter', 'bool', 'neg', 'pos',
        'invert', 'abs', 'int', 'float', 'index', 'reversed', 'format', 'divmod', 'radd', 'rmul', 'next', 'round');
      T: array[0..N - 1] of AnsiString = ('((__a0__) + (__d0__))', '((__a0__) - (__d0__))', '((__a0__) * (__d0__))', '((__a0__) / (__d0__))',
        '((__a0__) // (__d0__))', '((__a0__) % (__d0__))', '((__a0__) ** (__d0__))', '((__a0__) == (__d0__))',
        '((__a0__) != (__d0__))', '((__a0__) < (__d0__))', '((__a0__) <= (__d0__))', '((__a0__) > (__d0__))',
        '((__a0__) >= (__d0__))', '((__a0__) & (__d0__))', '((__a0__) | (__d0__))', '((__a0__) ^ (__d0__))',
        '((__a0__) << (__d0__))', '((__a0__) >> (__d0__))', '((__d0__) in (__a0__))', '((__a0__)[__d0__])',
        'len(__a0__)', 'str(__a0__)', 'repr(__a0__)', 'hash(__a0__)', 'iter(__a0__)', 'bool(__a0__)', '(-(__a0__))', '(+(__a0__))',
        '(~(__a0__))', 'abs(__a0__)', 'int(__a0__)', 'float(__a0__)', 'int(__a0__)', 'reversed(__a0__)', 'format(__a0__, __d0__)',
        'divmod(__a0__, __d0__)', '((__d0__) + (__a0__))', '((__d0__) * (__a0__))', 'next(__a0__)', 'round(__a0__)');
var i, z, k, h, d_, line: Integer; w, tx: AnsiString; b: TPyTokBuf; obj, two: Boolean;

  { Has a class over the type t its own w? `dict.__len__(d)` steps past it }
  function Overridden(const t, w: AnsiString): Boolean;
  var c, k, z: Integer;
  begin
    Result := True;
    for c := lo + 1 to TokCount - 4 do
      if (Tokens[c].Kind = tkFunction) and PyNcIs(c + 1, w) then
      begin
        k := PySubOuter(c, lo);
        if (k < 0) or (Tokens[k].Kind <> tkClass) or (Tokens[k + 2].Kind <> tkLParen) then Continue;
        z := PySubClose(k + 2);
        Inc(k, 3);
        while k < z do
        begin
          { a base that is a class of the program may have the type below it }
          if (Tokens[k].Kind = tkIdent) and (PyNcIs(k, t) or (PySubClassAt(PyLexTokText(k), lo) >= 0)) then Exit;
          Inc(k);
        end;
      end;
    Result := False;
  end;

  { `f = int.__add__`, a value: a function that does it on what the object holds }
  function Value_(const t_, w: AnsiString): AnsiString;
  var h, p, q: Integer; x, a, b: AnsiString; swap: Boolean;
  begin
    Result := '';
    if t_ = 'object' then
    begin
      if w = 'hash' then Result := '(lambda _pxxa: (id(_pxxa) >> 4))'
      else if w = 'repr' then Result := '(lambda _pxxa: pyobj_plain_repr(_pxxa))'
      else if w = 'str' then Result := '(lambda _pxxa: repr(_pxxa))'
      else if w = 'eq' then Result := '(lambda _pxxa, _pxxb: (True if _pxxa is _pxxb else NotImplemented))'
      else if w = 'ne' then Result := '(lambda _pxxa, _pxxb: (not (_pxxa == _pxxb)))'
      else if w = 'getattribute' then Result := '(lambda _pxxa, _pxxb: pyobj_getattribute(_pxxa, _pxxb))';
      Exit;
    end;
    a := t_ + '(_pxxa)';
    b := '_pxxb';
    if (t_ = 'int') and ((w = 'trunc') or (w = 'ceil') or (w = 'floor')) then x := '__a0__'
    else if (t_ = 'float') and (w = 'trunc') then x := 'int(__a0__)'
    else if (t_ = 'float') and (w = 'floor') then x := 'int(__a0__ // 1)'
    else if (t_ = 'float') and (w = 'ceil') then x := '-int(-__a0__ // 1)'
    else
    begin
      x := '';
      for h := 0 to N - 1 do if D[h] = w then x := T[h];
      swap := False;
      if (x = '') and (w[1] = 'r') then
      begin
        for h := 0 to 17 do
          if (D[h] = Copy(w, 2, Length(w))) and not (h in [7..12]) then x := T[h];
        swap := x <> '';
      end;
      if x = '' then Exit;
      if swap then begin b := a; a := '_pxxb'; end;
    end;
    h := 0;
    while h < Length(x) do
    begin
      Inc(h);
      if Copy(x, h, 6) = '__a0__' then begin Result := Result + a; h := h + 5; end
      else if Copy(x, h, 6) = '__d0__' then begin Result := Result + b; h := h + 5; end
      else Result := Result + x[h];
    end;
    if Pos('_pxxb', Result) = 0 then Result := '(lambda _pxxa: ' + Result + ')'
    else
    begin
      { a value of another type is the other operand's to answer for }
      x := '';
      if t_ = 'int' then x := 'int'
      else if t_ = 'float' then x := '(int, float)'
      else if (w = 'add') or (w = 'eq') or (w = 'ne') or (w = 'lt') or (w = 'le') or (w = 'gt') or (w = 'ge') then x := t_;
      if (w = 'format') or (w = 'divmod') then x := '';
      if x <> '' then Result := Result + ' if isinstance(_pxxb, ' + x + ') else NotImplemented';
      Result := '(lambda _pxxa, _pxxb: ' + Result + ')';
    end;
  end;

begin
  for i := TokCount - 6 downto lo + 1 do
  begin
    if (Tokens[i].Kind <> tkIdent) or (Tokens[i + 1].Kind <> tkDot) or (Tokens[i + 2].Kind <> tkIdent) then Continue;
    if i > 0 then if Tokens[i - 1].Kind = tkDot then Continue;
    w := PyLexTokText(i + 2);
    { `list.append.__name__` }
    if (Tokens[i + 3].Kind = tkDot) and (PyNcIs(i + 4, '__name__') or PyNcIs(i + 4, '__qualname__')) and
       (PyNcIs(i, 'int') or PyNcIs(i, 'str') or PyNcIs(i, 'float') or PyNcIs(i, 'list') or PyNcIs(i, 'tuple') or
        PyNcIs(i, 'dict') or PyNcIs(i, 'set') or PyNcIs(i, 'bytes')) then
    begin
      if PyNcIs(i + 4, '__qualname__') then w := PyLexTokText(i) + '.' + w;
      PyTbInit(b);
      PyTbAdd(b, tkString, w, Tokens[i].Line);
      RemoveTokens(i, 5);
      PyTbInsert(i, b);
      Continue;
    end;
    if (Length(w) >= 6) and (Copy(w, 1, 2) = '__') and (Copy(w, Length(w) - 1, 2) = '__') and
       not (Tokens[i + 3].Kind in [tkLParen, tkAssign, tkDot]) and
       (PyNcIs(i, 'object') or PyNcIs(i, 'int') or PyNcIs(i, 'float') or PyNcIs(i, 'str') or PyNcIs(i, 'tuple') or PyNcIs(i, 'bytes')) then
    begin
      tx := Value_(PyLexTokText(i), Copy(w, 3, Length(w) - 4));
      if tx <> '' then
      begin
        if (i > lo + 2) and (Tokens[i - 1].Kind = tkAssign) and PyNcIs(i - 2, PyLexTokText(i + 2)) and
           PyNcLineStart(i - 2, lo) and PySubInClassBody(i - 2, lo) and (Tokens[i + 3].Kind = tkNewline) then
        begin
          { `__hash__ = tuple.__hash__` in a class: a method }
          k := Pos(': ', tx);
          tx := Copy(tx, 9, k - 9) + '):' + #10 + '    return ' + Copy(tx, k + 2, Length(tx) - k - 2);
          repeat
            k := Pos('_pxxa', tx);
            if k > 0 then tx := Copy(tx, 1, k - 1) + 'self' + Copy(tx, k + 5, Length(tx));
          until k = 0;
          PySubSnippet('def ' + PyLexTokText(i + 2) + '(' + tx + #10, Tokens[i].Line, b);
          while b.T[b.N - 1].Kind = tkEOF do Dec(b.N);
          RemoveTokens(i - 2, 6);
          PyTbInsert(i - 2, b);
          Continue;
        end;
        PySubSnippet(tx + #10, Tokens[i].Line, b);
        while b.T[b.N - 1].Kind in [tkNewline, tkEOF] do Dec(b.N);
        RemoveTokens(i, 3);
        PyTbInsert(i, b);
        Continue;
      end;
    end;
    if (Length(w) < 6) or (Copy(w, 1, 2) <> '__') or (Copy(w, Length(w) - 1, 2) <> '__') then Continue;
    w := Copy(w, 3, Length(w) - 4);
    if Tokens[i + 3].Kind <> tkLParen then
    begin
      { `f = int.__add__`, `key=str.__len__`: a lambda that says it. Not where
        its identity counts, nor as a method of a class. }
      if not (Tokens[i + 3].Kind in [tkComma, tkRParen, tkNewline, tkSemicolon, tkRBrack, tkEnd]) or
         not (Tokens[i - 1].Kind in [tkComma, tkLParen, tkAssign, tkLBrack, tkColon, tkExit]) then Continue;
      if (Tokens[i - 1].Kind = tkLBrack) and (Tokens[i + 3].Kind = tkRBrack) and (i > 1) then
        if Tokens[i - 2].Kind in [tkIdent, tkRParen, tkRBrack] then Continue;
      if not (PyNcIs(i, 'int') or PyNcIs(i, 'str') or PyNcIs(i, 'float') or PyNcIs(i, 'list') or PyNcIs(i, 'tuple') or
         PyNcIs(i, 'dict') or PyNcIs(i, 'set') or PyNcIs(i, 'bytes') or PyNcIs(i, 'bool')) then Continue;
      if (Tokens[i - 1].Kind = tkAssign) and (i > 2) then
        if PyNcLineStart(i - 2, lo) and PySubInClassBody(i - 2, lo) then Continue;
      if Overridden(PyLexTokText(i), PyLexTokText(i + 2)) then Continue;
      tx := '';
      for h := 0 to N - 1 do
        if D[h] = w then tx := T[h];
      if tx = '' then Continue;
      line := Tokens[i].Line;
      two := Pos('__d0__', tx) > 0;
      while Pos('__a0__', tx) > 0 do
      begin
        h := Pos('__a0__', tx);
        tx := Copy(tx, 1, h - 1) + '_pxxa' + Copy(tx, h + 6, Length(tx));
      end;
      while Pos('__d0__', tx) > 0 do
      begin
        h := Pos('__d0__', tx);
        tx := Copy(tx, 1, h - 1) + '_pxxb' + Copy(tx, h + 6, Length(tx));
      end;
      if two then PySubSnippet('(lambda _pxxa, _pxxb: ' + tx + ')' + #10, line, b)
      else PySubSnippet('(lambda _pxxa: ' + tx + ')' + #10, line, b);
      while b.T[b.N - 1].Kind in [tkNewline, tkEOF] do Dec(b.N);
      RemoveTokens(i, 3);
      PyTbInsert(i, b);
      Continue;
    end;
    obj := PyNcIs(i, 'object');
    if not obj and not (PyNcIs(i, 'int') or PyNcIs(i, 'str') or PyNcIs(i, 'float') or PyNcIs(i, 'list') or PyNcIs(i, 'tuple') or
       PyNcIs(i, 'dict') or PyNcIs(i, 'set') or PyNcIs(i, 'bytes') or PyNcIs(i, 'bool')) then Continue;
    z := PySubClose(i + 3);
    if (z < 0) or (z = i + 4) then Continue;
    k := PySubTop(i + 4, z, tkComma, '');
    two := k >= 0;
    if two then if PySubTop(k + 1, z, tkComma, '') >= 0 then Continue;
    if (Tokens[i + 4].Kind = tkStar) or (Tokens[z - 1].Kind = tkComma) then Continue;
    tx := '';
    if obj then
    begin
      if two then
      begin
        if w = 'eq' then tx := '(True if (__a0__) is (__d0__) else NotImplemented)'
        else if w = 'ne' then tx := '(not ((__a0__) == (__d0__)))'
        else if w = 'getattribute' then
          if PySubInClassBody(PySubDefOf(i, lo), lo) then tx := 'pyobj_getattribute(__a0__, __d0__)' else tx := 'getattr(__a0__, __d0__)';
      end
      else if w = 'repr' then tx := 'pyobj_plain_repr(__a0__)'
      else if w = 'str' then tx := 'repr(__a0__)'
      else if w = 'hash' then tx := '(id(__a0__) >> 4)';
    end
    else
    begin
      { a method's own self }
      d_ := PySubDefOf(i, lo);
      if d_ >= 0 then
        if (Tokens[d_ + 3].Kind = tkIdent) and PySubInClassBody(d_, lo) and PyNcIs(i + 4, PyLexTokText(d_ + 3)) then Continue;
      if Overridden(PyLexTokText(i), PyLexTokText(i + 2)) then Continue;
      for h := 0 to N - 1 do
        if (D[h] = w) and (two = (Pos('__d0__', T[h]) > 0)) then tx := T[h];
    end;
    if tx = '' then Continue;
    line := Tokens[i].Line;
    PySubLo[0] := i + 4;
    if two then PySubHi[0] := k else PySubHi[0] := z;
    PySubLo[1] := k + 1;
    PySubHi[1] := z;
    PySubSnippet(tx + #10, line, b);
    while b.T[b.N - 1].Kind in [tkNewline, tkEOF] do Dec(b.N);
    RemoveTokens(i, z - i + 1);
    PyTbInsert(i, b);
  end;
end;

{ `X = type("X", (Base,), {"a": 1, "f": f})`: the class statement it stands
  for, in front of the statement; the call becomes the class's name. }
procedure PySubTypeCalls(lo: Integer);
var i, k, c1, c2, z, e, st, line, d: Integer; nm: AnsiString; b, body: TPyTokBuf; ok: Boolean;
begin
  i := TokCount - 8;
  while (i > lo) and (i > 1) do
  begin
    Dec(i);
    if not PyNcIs(i, 'type') or (Tokens[i + 1].Kind <> tkLParen) or (Tokens[i + 2].Kind <> tkString) or
       (Tokens[i + 3].Kind <> tkComma) or (Tokens[i - 1].Kind = tkDot) then Continue;
    z := PySubClose(i + 1);
    if z < 0 then Continue;
    c1 := i + 3;
    c2 := PySubTop(c1 + 1, z, tkComma, '');
    if (c2 < 0) or (Tokens[c1 + 1].Kind <> tkLParen) or (PySubClose(c1 + 1) <> c2 - 1) then Continue;
    if (Tokens[c2 + 1].Kind <> tkBegin) or (PySubClose(c2 + 1) <> z - 1) then Continue;
    nm := PyLexTokText(i + 2);
    ok := (nm <> '') and (nm[1] in ['A'..'Z', 'a'..'z', '_']);
    for k := 2 to Length(nm) do if not (nm[k] in ['A'..'Z', 'a'..'z', '_', '0'..'9']) then ok := False;
    { a simple statement, outside of a lambda or a comprehension }
    st := i;
    while (st > lo) and not PyNcLineStart(st, lo) do
    begin
      Dec(st);
      if PyNcIs(st, 'lambda') or PyNcIs(st, 'for') then ok := False;
    end;
    if (Tokens[st].Kind in [tkIf, tkWhile, tkElse, tkTry, tkExcept, tkFinally, tkFunction, tkClass]) or PyNcIs(st, 'for') or
       PyNcIs(st, 'with') or PyNcIs(st, 'elif') then ok := False;
    if not ok then Continue;
    line := Tokens[i].Line;
    PyTbInit(body);
    k := c2 + 2;
    while ok and (k < z - 1) do
    begin
      e := PySubTop(k, z - 1, tkComma, '');
      if e < 0 then e := z - 1;
      if (Tokens[k].Kind <> tkString) or (Tokens[k + 1].Kind <> tkColon) then ok := False
      else
      begin
        PyTbAdd(body, tkIdent, PyLexTokText(k), line);
        PyTbAdd(body, tkAssign, '', line);
        for d := k + 2 to e - 1 do PyTbTok(body, Tokens[d]);
        PyTbAdd(body, tkNewline, '', line);
      end;
      k := e + 1;
    end;
    if not ok then Continue;
    if body.N = 0 then
    begin
      PyTbAdd(body, tkIdent, 'pass', line);
      PyTbAdd(body, tkNewline, '', line);
    end;
    PyTbInit(b);
    PyTbAdd(b, tkClass, 'class', line);
    PyTbAdd(b, tkIdent, nm, line);
    e := c2 - 1;
    if Tokens[e - 1].Kind = tkComma then Dec(e);
    if e > c1 + 2 then
    begin
      PyTbAdd(b, tkLParen, '', line);
      for k := c1 + 2 to e - 1 do PyTbTok(b, Tokens[k]);
      PyTbAdd(b, tkRParen, '', line);
    end;
    PyTbAdd(b, tkColon, '', line);
    PyTbAdd(b, tkNewline, '', line);
    PyTbAdd(b, tkIndent, '', line);
    PyTbCat(b, body);
    PyTbAdd(b, tkDedent, '', line);
    { `X = type("X", ..)`: the statement goes }
    if (st = i - 2) and (Tokens[i - 1].Kind = tkAssign) and PyNcIs(st, nm) and (Tokens[z + 1].Kind = tkNewline) then
      RemoveTokens(st, z + 2 - st)
    else
    begin
      PyNcSetName(i, nm);
      RemoveTokens(i + 1, z - i);
    end;
    PyTbInsert(st, b);
    i := st;
  end;
end;

{ `f(x), g(y)` as a statement is `f(x); g(y)`; `@staticmethod` on a def that is
  in no class says nothing. }
procedure PySubCommaStmts(lo: Integer);
var i, k, e, br: Integer; ok: Boolean; b: TPyTokBuf;
begin
  i := lo;
  if i < 0 then i := 0;
  while i < TokCount - 3 do
  begin
    { `x = None, 1` is `x = (None, 1)` }
    if PyNcIs(i, 'print') and (Tokens[i + 1].Kind = tkLParen) and PyNcLineStart(i, lo) and
       not PySubBoundIn(i, lo, 'print') then
    begin
      { `print("a") or print("b")`: an expression, not the statement }
      k := PySubClose(i + 1);
      if (Tokens[k + 1].Kind in [tkAnd, tkOr, tkIf]) and (Tokens[k + 1].Line = Tokens[k].Line) then
      begin
        PyTbInit(b);
        PyTbAdd(b, tkIdent, '_pxxpv', Tokens[i].Line);
        PyTbAdd(b, tkAssign, '', Tokens[i].Line);
        PyTbInsert(i, b);
      end;
    end;
    if (Tokens[i].Kind = tkAssign) and (Tokens[i + 1].Kind = tkNil) and (Tokens[i + 2].Kind = tkComma) then
    begin
      br := 0;
      k := i - 1;
      ok := True;
      while ok and (k >= lo) and (k >= 0) and not (Tokens[k].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon]) do
      begin
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
        else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
        else if PyNcIs(k, 'lambda') then ok := False;
        if br > 0 then ok := False;
        Dec(k);
      end;
      if ok then
      begin
        e := PySubLineEnd(i);
        k := PySubTop(i, e, tkSemicolon, '');
        if k > i then e := k;
        PyTbInit(b);
        PyTbAdd(b, tkRParen, '', Tokens[i].Line);
        PyTbInsert(e, b);
        PyTbInit(b);
        PyTbAdd(b, tkLParen, '', Tokens[i].Line);
        PyTbInsert(i + 1, b);
      end;
    end;
    Inc(i);
  end;
  i := lo;
  if i < 0 then i := 0;
  while i < TokCount - 3 do
  begin
    if (Tokens[i].Kind = tkAt) and PyNcIs(i + 1, 'staticmethod') and (Tokens[i + 2].Kind = tkNewline) and
       (Tokens[i + 3].Kind = tkFunction) then
    begin
      if not PySubInClassBody(i + 3, lo) then RemoveTokens(i, 3);
    end
    else if (Tokens[i].Kind in [tkIdent, tkInteger, tkString, tkFloat, tkLParen]) and PyNcLineStart(i, lo) then
    begin
      ok := Tokens[i].Kind <> tkIdent;
      if not ok then
        ok := Pos(':' + PyLexTokText(i) + ':', ':from:for:elif:with:del:yield:global:nonlocal:assert:async:match:case:type:await:lambda:') = 0;
      e := i;
      br := 0;
      k := -1;
      while ok and not (Tokens[e].Kind in [tkNewline, tkEOF, tkIndent, tkDedent, tkSemicolon]) do
      begin
        if Tokens[e].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
        else if Tokens[e].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
        else if br = 0 then
          if Tokens[e].Kind = tkComma then begin if k < 0 then k := e; end
          else if (Tokens[e].Kind in [tkAssign, tkColon, tkPlusEq, tkMinusEq, tkStarEq, tkSlashEq, tkModEq, tkTrueDivEq,
                   tkAmpEq, tkPipeEq, tkXorEq, tkShlEq, tkShrEq, tkPowEq]) or
                  (Tokens[e].Kind = tkIdent) and PyNcIs(e, 'lambda') then ok := False
          else if (Tokens[e].Kind = tkStar) and (Tokens[e - 1].Kind = tkComma) then ok := False;
        Inc(e);
      end;
      if ok and (k >= 0) then
      begin
        br := 0;
        while k < e do
        begin
          if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
          else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
          else if (br = 0) and (Tokens[k].Kind = tkComma) then
            if k = e - 1 then begin RemoveTokens(k, 1); Dec(e); Continue; end
            else Tokens[k].Kind := tkSemicolon;
          Inc(k);
        end;
      end;
      if e > i then i := e - 1;
    end;
    Inc(i);
  end;
end;

{ The parameter nm of the def whose bracket closes at z is called alt in its
  body [z + 1, b), except in a def or lambda with an nm of its own. }
procedure PySubRenameIn(z, b: Integer; const nm, alt: AnsiString);
var k, p, q, j, e: Integer; own: Boolean;
begin
  k := z + 1;
  while k < b do
  begin
    p := -1;
    q := -1;
    if (Tokens[k].Kind = tkFunction) and (Tokens[k + 2].Kind = tkLParen) then
    begin
      p := k + 2;
      q := PySubClose(p);
    end
    else if PyNcIs(k, 'lambda') then
    begin
      p := k;
      q := PyLambdaColon(k);
    end;
    if (p >= 0) and (q >= 0) then
    begin
      { its header: a default value is still the outer name }
      own := False;
      j := p + 1;
      while j < q do
      begin
        e := PySubTop(j, q, tkComma, '');
        if e < 0 then e := q;
        while Tokens[j].Kind in [tkStar, tkPow] do Inc(j);
        if PyNcIs(j, nm) then own := True;
        PyNcRename(j + 1, e, -1, nm, alt);
        j := e + 1;
      end;
      if own and (Tokens[k].Kind = tkFunction) then
      begin
        e := PyNcEnd(k);
        if e > q then q := e - 1;
      end
      else if own then q := PySubExprEnd(q + 1) - 1;
      if q < k then q := k;
      k := q + 1;
      Continue;
    end;
    { a keyword of a call keeps its name }
    if PyNcIs(k, nm) and (Tokens[k - 1].Kind <> tkDot) and
       not ((Tokens[k + 1].Kind = tkAssign) and (Tokens[k - 1].Kind in [tkComma, tkLParen])) then PyNcSetName(k, alt);
    Inc(k);
  end;
end;

{ `def readable(socket): return socket.fileno()` in a module that imports socket:
  the body reads the parameter under a name that is no module. }
procedure PySubModNamed(lo: Integer);
var i, k, q, e: Integer; mods, w, alt: AnsiString; b: TPyTokBuf;
begin
  mods := ':';
  for i := lo + 1 to TokCount - 3 do
    if (Tokens[i].Kind = tkUses) and PyNcLineStart(i, lo) then
    begin
      { import a, b.c as d }
      k := i + 1;
      while not (Tokens[k].Kind in [tkNewline, tkSemicolon, tkEOF]) do
      begin
        if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind in [tkNewline, tkComma, tkSemicolon]) and
           (Tokens[k - 1].Kind <> tkDot) then mods := mods + PyLexTokText(k) + ':';
        Inc(k);
      end;
    end;
  if (lo >= 0) and (Tokens[lo].Kind = tkUses) and (Tokens[lo + 1].Kind = tkIdent) and (Tokens[lo + 2].Kind = tkNewline) then
    mods := mods + PyLexTokText(lo + 1) + ':';
  if mods = ':' then Exit;
  i := TokCount - 6;
  while i > lo do
  begin
    Dec(i);
    if (Tokens[i].Kind <> tkFunction) or (Tokens[i + 1].Kind <> tkIdent) or (Tokens[i + 2].Kind <> tkLParen) then Continue;
    q := PySubClose(i + 2);
    e := PyNcEnd(i);
    if (q < 0) or (e < 0) then Continue;
    for k := i + 3 to q - 1 do
      if (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind in [tkLParen, tkComma]) and
         (Tokens[k + 1].Kind in [tkComma, tkRParen, tkColon, tkAssign]) then
      begin
        w := PyLexTokText(k);
        if (Pos(':' + w + ':', mods) = 0) or (PySubOuter(k, i) > i) then Continue;
        e := PyNcEnd(i);
        q := PySubBody(i);
        { behind the docstring }
        if (Tokens[q].Kind = tkString) and (Tokens[q + 1].Kind = tkNewline) and (q + 2 < e - 1) then q := q + 2;
        Inc(PyDecSeq);
        alt := w + '_pxxl' + PyIntLiteralText(PyDecSeq);
        PySubRenameIn(q - 1, e, w, alt);
        PySubSnippet(alt + ' = ' + w + #10, Tokens[q].Line, b);
        while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
        PyTbInsert(q, b);
      end;
  end;
end;

{ `from ._cached import _wrapper` in one def and `from ._method import _wrapper`
  in another: an import inside a def binds the name in that def. Where the module
  has the name from somewhere else too, the def's own gets a hidden name. }
procedure PySubLocalImports(lo: Integer);
const KEEP = '_pxxkeep';
var i, f, j, k, n: Integer; w, src, alt: AnsiString; b: TPyTokBuf;

  { the statement at i, `from .. import`: its import token, or -1 }
  function FromAt(i: Integer): Integer;
  begin
    Result := -1;
    if not PyNcIs(i, 'from') or not PyNcLineStart(i, lo) then Exit;
    Inc(i);
    while (Tokens[i].Kind in [tkIdent, tkDot]) do Inc(i);
    if Tokens[i].Kind = tkUses then Result := i;
  end;

  { module and name that the bound name at j comes from; at is the import's `from` }
  function Source(at, j: Integer): AnsiString;
  begin
    Result := '';
    Inc(at);
    while Tokens[at].Kind <> tkUses do
    begin
      if Tokens[at].Kind = tkDot then Result := Result + '.' else Result := Result + PyLexTokText(at) + ' ';
      Inc(at);
    end;
    if PyNcIs(j - 1, 'as') then Result := Result + ':' + PyLexTokText(j - 2)
    else Result := Result + ':' + PyLexTokText(j);
  end;

  { the token in the import statement at `at` that binds w, or -1 }
  function BindIn(at: Integer; const w: AnsiString): Integer;
  var k: Integer;
  begin
    Result := -1;
    k := FromAt(at);
    if k < 0 then Exit;
    Inc(k);
    while not (Tokens[k].Kind in [tkNewline, tkEOF, tkSemicolon]) do
    begin
      if PyNcIs(k, w) and not PyNcIs(k + 1, 'as') then begin Result := k; Exit; end;
      Inc(k);
    end;
  end;

  { has the module w from elsewhere than src, outside a..z-1 }
  function Other(a, z: Integer; const w, src: AnsiString): Boolean;
  var k, q: Integer;
  begin
    Result := False;
    for k := lo to TokCount - 4 do
      if (k < a) or (k >= z) then
        if Tokens[k].Kind = tkIdent then
        begin
          if PyNcIs(k, 'from') then
          begin
            q := BindIn(k, w);
            if q >= 0 then
              if Source(k, q) <> src then begin Result := True; Exit; end;
          end
          else if PyNcIs(k, w) and (k > lo) then
            if (Tokens[k - 1].Kind in [tkFunction, tkClass]) and (PySubOuter(k - 1, lo) < 0) or
               (Tokens[k + 1].Kind = tkAssign) and PyNcLineStart(k, lo) and (PySubDefOf(k, lo) < 0) and
               not PySubInClassBody(k, lo) then
            begin
              Result := True;
              Exit;
            end;
        end;
  end;

  { a def inside f that reads what the import at `at` binds at j imports it as well:
    the name is no variable that it could capture }
  procedure Inner(f, at, j: Integer);
  var g, k, q, d: Integer; w: AnsiString; b: TPyTokBuf; reads: Boolean;
  begin
    if PyNcIs(j + 1, 'as') then w := PyLexTokText(j + 2) else w := PyLexTokText(j);
    if PySubSaysGlobal(f, w, lo) then Exit;
    g := f + 1;
    while g < PyNcEnd(f) do
    begin
      if (Tokens[g].Kind = tkFunction) and (Tokens[g + 2].Kind = tkLParen) then
      begin
        d := PyNcEnd(g);
        if d < 0 then d := PySubLineEnd(g);
        q := PySubClose(g + 2);
        reads := False;
        if (q > 0) and not PySubDefOwn(g, d, w) then
          for k := q to d - 1 do
            if not reads and PyNcIs(k, w) and (Tokens[k - 1].Kind <> tkDot) then
              if not ((Tokens[k + 1].Kind = tkAssign) and (Tokens[k - 1].Kind in [tkLParen, tkComma])) then
                reads := PySubDefOf(k, lo) = g;
        if reads then
        begin
          while (q < d) and (Tokens[q].Kind <> tkColon) do Inc(q);
          Inc(q);
          if Tokens[q].Kind = tkNewline then while Tokens[q].Kind in [tkNewline, tkIndent] do Inc(q);
          PyTbInit(b);
          k := at;
          while Tokens[k].Kind <> tkUses do begin PyTbTok(b, Tokens[k]); Inc(k); end;
          PyTbTok(b, Tokens[k]);
          PyTbTok(b, Tokens[j]);
          { under a name of its own: w would still be captured }
          Inc(PyDecSeq);
          PyTbAdd(b, tkIdent, 'as', Tokens[q].Line);
          PyTbAdd(b, tkIdent, w + '_pxxl' + PyIntLiteralText(PyDecSeq), Tokens[q].Line);
          PySubRenameIn(q - 1, d, w, w + '_pxxl' + PyIntLiteralText(PyDecSeq));
          if Tokens[q - 1].Kind = tkColon then PyTbAdd(b, tkSemicolon, '', Tokens[q].Line)
          else PyTbAdd(b, tkNewline, '', Tokens[q].Line);
          for k := 0 to b.N - 1 do b.T[k].Line := Tokens[q].Line;
          PyTbInsert(q, b);
          g := q;
        end;
      end;
      Inc(g);
    end;
  end;

begin
  i := lo + 1;
  while i < TokCount - 4 do
  begin
    j := -1;
    if (Tokens[i].Kind = tkIdent) and PyNcIs(i, 'from') then j := FromAt(i);
    if j >= 0 then f := PySubDefOf(i, lo) else f := -1;
    if (f < 0) or (PyNcEnd(f) < 0) then begin Inc(i); Continue; end;
    Inc(j);
    while not (Tokens[j].Kind in [tkNewline, tkEOF, tkSemicolon]) do
    begin
      { the name that it binds: `b` in `a as b` }
      if (Tokens[j].Kind = tkIdent) and not PyNcIs(j, 'as') and not PyNcIs(j + 1, 'as') then
      begin
        w := PyLexTokText(j);
        src := Source(i, j);
        if (Pos('_pxx', w) = 0) and not PySubSaysGlobal(f, w, lo) and Other(f, PyNcEnd(f), w, src) then
        begin
          Inc(PyDecSeq);
          alt := w + '_pxxl' + PyIntLiteralText(PyDecSeq);
          { every import of it in the def, then what reads it }
          k := f;
          while k < PyNcEnd(f) do
          begin
            n := -1;
            if (Tokens[k].Kind = tkIdent) and PyNcIs(k, 'from') then n := BindIn(k, w);
            if n >= 0 then
              if PyNcIs(n - 1, 'as') then PyNcSetName(n, alt)
              else
              begin
                PyTbInit(b);
                PyTbAdd(b, tkIdent, 'as', Tokens[n].Line);
                PyTbAdd(b, tkIdent, alt, Tokens[n].Line);
                PyTbInsert(n + 1, b);
                PyNcSetName(n, w + KEEP);
              end;
            Inc(k);
          end;
          k := f;
          while Tokens[k].Kind <> tkIndent do Inc(k);
          PySubRenameIn(k, PyNcEnd(f), w, alt);
          for k := f to PyNcEnd(f) - 1 do
            if PyNcIs(k, w + KEEP) then PyNcSetName(k, w);
        end;
        k := j;
        if PyNcIs(j - 1, 'as') then k := j - 2;
        Inner(f, i, k);
      end;
      Inc(j);
    end;
    i := j;
  end;
end;

{ Does a call in the program pass a keyword nm? The files that import this one
  are lexed before it. A name inside of `**{..}` counts, and a `dict(nm=..)`. }
function PySubPassesKey(const nm: AnsiString): Boolean;
var k, z: Integer;
begin
  Result := True;
  k := 1;
  while k < TokCount - 1 do
  begin
    if (Tokens[k].Kind = tkFunction) and (Tokens[k + 2].Kind = tkLParen) then
    begin
      z := PySubClose(k + 2);
      if z > k then k := z;
    end
    else if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkAssign) then
    begin
      if (Tokens[k - 1].Kind in [tkLParen, tkComma]) and PyNcIs(k, nm) then Exit;
    end
    else if (Tokens[k].Kind = tkString) and (Tokens[k + 1].Kind = tkColon) and
            (Tokens[k - 1].Kind in [tkBegin, tkComma]) then
      if PyLexTokText(k) = nm then Exit;
    Inc(k);
  end;
  Result := False;
end;

{ `def f(a, /, **kw)`: a name of the caller's keywords may be `a` too, and it
  goes to kw. The parameter takes a name that nobody passes. }
procedure PySubPosOnly(lo: Integer);
var i, p, z, k, e, e2, n: Integer; kw: Boolean; nm: AnsiString;
begin
  for i := lo to TokCount - 4 do
    if (i >= 0) and (Tokens[i].Kind = tkFunction) and (Tokens[i].IVal > 0) and (Tokens[i + 2].Kind = tkLParen) then
    begin
      p := i + 2;
      z := PySubClose(p);
      if z < 0 then Continue;
      kw := False;
      k := p + 1;
      while k < z do
      begin
        e := PySubTop(k, z, tkComma, '');
        if e < 0 then e := z;
        if (Tokens[k].Kind = tkPow) or ((Tokens[k].Kind = tkStar) and (Tokens[k + 1].Kind = tkStar)) then kw := True;
        k := e + 1;
      end;
      if not kw then Continue;
      n := 0;
      k := p + 1;
      while (k < z) and (n < Tokens[i].IVal) do
      begin
        e := PySubTop(k, z, tkComma, '');
        if e < 0 then e := z;
        nm := PyLexTokText(k);
        if (Tokens[k].Kind = tkIdent) and (nm <> 'self') and (nm <> 'cls') and PySubPassesKey(nm) then
        begin
          PyNcSetName(k, '_pxpo_' + nm);
          e2 := PyNcEnd(i);
          PySubRenameIn(z, e2, nm, '_pxpo_' + nm);
        end;
        Inc(n);
        k := e + 1;
      end;
    end;
end;

{ Two spellings of a target that the parser does not take: `(q), r = v` is
  `q, r = v`, and `d[k] = q, r = v` is `d[k] = (q, r) = v`. }
procedure PySubTargets(lo: Integer);
var i, k, e, z, eq, neq, seg, d: Integer; comma, hard: Boolean; b: TPyTokBuf;
begin
  i := lo;
  while i < TokCount - 2 do
  begin
    if not ((Tokens[i].Kind in [tkIdent, tkLParen, tkStar, tkLBrack]) and
            (PyNcLineStart(i, lo) or (Tokens[i - 1].Kind = tkSemicolon))) then
    begin Inc(i); Continue; end;
    { the `=`s of this statement }
    eq := -1; neq := 0; k := i; hard := False;
    while not (Tokens[k].Kind in [tkNewline, tkSemicolon, tkEOF, tkColon, tkIndent, tkDedent]) and (k < TokCount - 1) and
          not PyNcIs(k, 'lambda') do
    begin
      if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then
      begin
        if (eq < 0) and (Tokens[k].Kind in [tkLParen, tkLBrack]) and ((k = i) or (Tokens[k - 1].Kind in [tkComma, tkStar, tkAssign])) then hard := True;
        z := PySubClose(k);
        if z < 0 then Exit;
        k := z;
      end
      else if Tokens[k].Kind = tkAssign then begin eq := k; Inc(neq); end;
      Inc(k);
    end;
    e := k;
    if (eq < 0) or not (hard or (neq > 1)) then begin i := e; if i <= lo then i := lo; Inc(i); Continue; end;
    { `(q)` }
    if hard then
    begin
      k := i;
      while k < eq do
      begin
        if (Tokens[k].Kind = tkLParen) and ((k = i) or (Tokens[k - 1].Kind in [tkComma, tkStar, tkAssign])) then
        begin
          z := PySubClose(k);
          comma := z = k + 1;
          d := k + 1;
          while d < z do
          begin
            if Tokens[d].Kind = tkComma then comma := True;
            if Tokens[d].Kind in [tkLParen, tkLBrack, tkBegin] then d := PySubClose(d);
            Inc(d);
          end;
          if not comma and (Tokens[z + 1].Kind in [tkComma, tkAssign]) then
          begin
            RemoveTokens(z, 1);
            RemoveTokens(k, 1);
            eq := eq - 2; e := e - 2;
            Continue;
          end;
          k := z;
        end;
        Inc(k);
      end;
    end;
    { `x = a, b = v`: each later list in parentheses }
    if neq > 1 then
    begin
      k := i; seg := -1; comma := False;
      while k <= eq do
      begin
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then k := PySubClose(k)
        else if Tokens[k].Kind = tkComma then comma := True
        else if Tokens[k].Kind = tkAssign then
        begin
          if comma and (seg >= 0) then
          begin
            PyTbInit(b); PyTbAdd(b, tkRParen, '', Tokens[k].Line); PyTbInsert(k, b);
            PyTbInit(b); PyTbAdd(b, tkLParen, '', Tokens[k].Line); PyTbInsert(seg, b);
            k := k + 2; eq := eq + 2; e := e + 2;
          end;
          seg := k + 1;
          comma := False;
        end;
        Inc(k);
      end;
    end;
    i := e;
  end;
end;

{ `p = os.path`, `if os.path is posixpath:`: the module as a value }
procedure PySubOsPathValue(lo: Integer);
var i, at: Integer; b: TPyTokBuf; hit: Boolean;

  function InImport(k: Integer): Boolean;
  begin
    while (k > lo) and (Tokens[k].Kind in [tkIdent, tkDot, tkComma]) do Dec(k);
    Result := Tokens[k].Kind = tkUses;
  end;

begin
  if lo < 0 then lo := 0;
  hit := False;
  for i := TokCount - 5 downto lo + 1 do
    if PyNcIs(i, 'os') and (Tokens[i + 1].Kind = tkDot) and PyNcIs(i + 2, 'path') and
       not (Tokens[i + 3].Kind in [tkDot, tkAssign, tkUses, tkLParen]) and not PyNcIs(i + 3, 'as') and
       not (Tokens[i - 1].Kind in [tkDot, tkUses]) and not PyNcIs(i - 1, 'from') and
       not InImport(i) then
    begin
      if (i > lo + 1) and (Tokens[i - 1].Kind = tkLParen) and PyNcIs(i - 2, 'hasattr') and (Tokens[i + 3].Kind = tkComma) and
         (Tokens[i + 4].Kind = tkString) and (Tokens[i + 5].Kind = tkRParen) then
      begin
        { known here, and it needs no module }
        if Pos(':' + PyLexTokText(i + 4) + ':', ':ALLOW_MISSING:abspath:altsep:basename:commonpath:commonprefix:curdir:' +
               'defpath:devnull:dirname:exists:expanduser:expandvars:extsep:getatime:getctime:getmtime:getsize:isabs:' +
               'isdevdrive:isdir:isfile:isjunction:islink:ismount:join:lexists:normcase:normpath:os:pardir:pathsep:' +
               'realpath:relpath:samefile:sameopenfile:samestat:sep:split:splitdrive:splitext:splitroot:' +
               'supports_unicode_filenames:') > 0 then
          Tokens[i - 2].Kind := tkTrue
        else
          Tokens[i - 2].Kind := tkFalse;
        RemoveTokens(i - 1, 7);
        Continue;
      end;
      if PySubBoundIn(i, lo, 'os') then Continue;
      RemoveTokens(i + 1, 2);
      if PyNcIs(i + 1, 'is') and PyNcIs(i + 2, 'posixpath') then
        PyNcSetName(i, 'posixpath')
      else
      begin
        PyNcSetName(i, '_pxxosp');
        hit := True;
      end;
    end;
  if not hit then Exit;
  at := PySubImportSpot(lo);
  PySubSnippet('import os.path as _pxxosp' + #10, Tokens[at].Line, b);
  while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
  PySubInsertTop(at, lo, b);
end;

{ `import os.path as osp`, `from os import path as osp`: the compiler knows
  os.path itself, there is no module to name. `osp.x` is `os.path.x`. }
procedure PySubOsPathAs(lo: Integer);
var i, k, at: Integer; q: AnsiString; b: TPyTokBuf;
begin
  if lo < 0 then lo := 0;
  i := lo;
  while i < TokCount - 5 do
  begin
    at := -1;
    if PyNcIs(i, 'os') and (Tokens[i + 1].Kind = tkDot) and PyNcIs(i + 2, 'path') and PyNcIs(i + 3, 'as') and (i > lo) then
    begin
      if Tokens[i - 1].Kind in [tkUses, tkComma] then at := i + 3;
    end
    else if (Tokens[i].Kind = tkUses) and (i >= lo + 2) then
      if PyNcIs(i - 1, 'os') and PyNcIs(i - 2, 'from') then
      begin
        { among others: it goes, and `import os` stands in front }
        k := i + 1;
        while Tokens[k].Kind in [tkIdent, tkComma, tkLParen] do
        begin
          if PyNcIs(k, 'path') and PyNcIs(k + 1, 'as') and (Tokens[k + 3].Kind in [tkComma, tkNewline]) and
             ((k > i + 1) or (Tokens[k + 3].Kind = tkComma)) then
          begin
            q := PyLexTokText(k + 2);
            if k > i + 1 then RemoveTokens(k - 1, 4) else RemoveTokens(k, 4);
            PySubSnippet('from os import path as ' + q + #10, Tokens[i].Line, b);
            while b.T[b.N - 1].Kind <> tkNewline do Dec(b.N);
            PyTbInsert(i - 2, b);
            Break;
          end;
          Inc(k);
        end;
        if PyNcIs(i + 1, 'path') and PyNcIs(i + 2, 'as') and (Tokens[i + 4].Kind = tkNewline) then at := i + 2;
      end;
    if at >= 0 then
    begin
      q := PyLexTokText(at + 1);
      if at = i + 2 then
      begin
        { import os }
        RemoveTokens(i + 1, 3);
        RemoveTokens(i - 2, 2);
        PyTbInit(b);
        PyTbAdd(b, tkIdent, 'os', Tokens[i - 2].Line);
        PyTbInsert(i - 1, b);
      end
      else
      begin
        RemoveTokens(at, 2);
        RemoveTokens(i + 1, 2);
      end;
      for k := TokCount - 3 downto i do
        if PyNcIs(k, q) and (Tokens[k + 1].Kind = tkDot) and (Tokens[k - 1].Kind <> tkDot) then
        begin
          PyTbInit(b);
          PyTbAdd(b, tkIdent, 'os', Tokens[k].Line);
          PyTbAdd(b, tkDot, '', Tokens[k].Line);
          PyTbInsert(k, b);
          PyNcSetName(k + 2, 'path');
        end;
    end;
    Inc(i);
  end;
end;

function PySubRealName(s, e, lo: Integer): AnsiString; forward;

{ Is the colon at c the one of `x: T`, `self.x: T = v`? }
function PySubAnnColon(c, lo: Integer): Boolean;
begin
  Result := False;
  if (c <= lo) or (Tokens[c].Kind <> tkColon) then Exit;
  Dec(c);
  if Tokens[c].Kind <> tkIdent then Exit;
  while (c - 2 >= lo) and (Tokens[c - 1].Kind = tkDot) and (Tokens[c - 2].Kind = tkIdent) do c := c - 2;
  if PyNcIs(c, 'try') or PyNcIs(c, 'else') or PyNcIs(c, 'finally') then Exit;
  if c <= lo then Result := True
  else Result := Tokens[c - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon];
end;

function PySubThisModule(lo: Integer): AnsiString; forward;

{ Does this file use unittest.mock? }
function PySubUsesMock(lo: Integer): Boolean;
var i: Integer;
begin
  Result := False;
  if lo < 0 then lo := 0;
  for i := lo + 1 to TokCount - 3 do
    if PyNcIs(i, 'mock') then
      if ((Tokens[i - 1].Kind = tkDot) and PyNcIs(i - 2, 'unittest')) or
         ((Tokens[i - 1].Kind = tkUses) and PyNcIs(i - 2, 'unittest')) then begin Result := True; Exit; end;
end;

{ `m.__enter__.return_value = f`: of a mock, that is the mock in the place of
  the method, where an object would give its class's method. }
procedure PySubMockNames(lo: Integer);
var i: Integer; w: AnsiString;
begin
  if not PySubUsesMock(lo) then Exit;
  if lo < 0 then lo := 0;
  for i := lo + 2 to TokCount - 3 do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i - 1].Kind = tkDot) and (Tokens[i + 1].Kind in [tkDot, tkAssign]) then
    begin
      w := PyLexTokText(i);
      if Length(w) > 4 then
        if (Copy(w, 1, 2) = '__') and (Copy(w, Length(w) - 1, 2) = '__') then
          if (Tokens[i + 1].Kind = tkAssign) or PyNcIs(i + 2, 'return_value') or PyNcIs(i + 2, 'side_effect') or
             (Copy(PyLexTokText(i + 2), 1, 6) = 'assert') or (Copy(PyLexTokText(i + 2), 1, 4) = 'call') or
             PyNcIs(i + 2, 'mock_calls') then
            if (w <> '__name__') and (w <> '__doc__') and (w <> '__dict__') and (w <> '__class__') and (w <> '__module__') then
              PyNcSetName(i, '_pxxdun' + w);
    end;
end;

{ `o.read(*a)`: built-in methods that come in several shapes, read() and
  read(n), are chosen by the number of arguments, and that is known when the
  program runs: pydyn_methd(o, "read", [*a], {}) }
procedure PySubStarShapes(lo: Integer);
const NAMES = ':pop:read:readline:readlines:split:rsplit:strip:lstrip:rstrip:get:setdefault:update:index:find:' +
              'rfind:rindex:count:startswith:endswith:encode:decode:splitlines:seek:';
      TYPES = ':str:bytes:list:dict:set:tuple:int:float:bytearray:frozenset:object:cls:';
var i, j, k, s, d, e, line: Integer; ok: Boolean; w: AnsiString; b: TPyTokBuf;
begin
  if lo < 0 then lo := 0;
  i := TokCount - 3;
  while i >= lo + 2 do
  begin
    ok := (Tokens[i].Kind = tkIdent) and (Tokens[i - 1].Kind = tkDot) and (Tokens[i + 1].Kind = tkLParen);
    if ok then ok := Pos(':' + PyLexTokText(i) + ':', NAMES) > 0;
    e := 0;
    if ok then
    begin
      { a star at the front of an argument, and no keyword }
      e := PySubClose(i + 1);
      ok := False;
      k := i + 2;
      while k < e do
      begin
        if (Tokens[k].Kind = tkStar) and (Tokens[k - 1].Kind in [tkLParen, tkComma]) then
        begin
          if Tokens[k + 1].Kind = tkStar then begin ok := False; Break; end;
          ok := True;
        end
        else if (Tokens[k].Kind = tkAssign) or (Tokens[k].Kind = tkFor) then begin ok := False; Break; end;
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then k := PySubClose(k);
        k := PyLambdaColon(k) + 1;
      end;
    end;
    if ok then
    begin
      { the start of what the method is of }
      s := i - 2;
      while ok do
      begin
        if Tokens[s].Kind in [tkRParen, tkRBrack, tkEnd] then
        begin
          d := 0;
          j := s;
          while j >= lo do
          begin
            if Tokens[j].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(d)
            else if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then Dec(d);
            if d = 0 then Break;
            Dec(j);
          end;
          if j <= lo then begin ok := False; Break; end;
          s := j;
          if (Tokens[j].Kind <> tkBegin) and (Tokens[j - 1].Kind in [tkIdent, tkRParen, tkRBrack, tkString]) and
             not (PyNcIs(j - 1, 'is') or PyNcIs(j - 1, 'yield') or PyNcIs(j - 1, 'assert') or PyNcIs(j - 1, 'raise') or
                  PyNcIs(j - 1, 'del') or PyNcIs(j - 1, 'lambda') or PyNcIs(j - 1, 'await')) then
          begin
            s := j - 1;
            Continue;
          end;
          Break;
        end;
        if not (Tokens[s].Kind in [tkIdent, tkString]) then begin ok := False; Break; end;
        if s <= lo then Break;
        if Tokens[s - 1].Kind <> tkDot then
        begin
          if (Tokens[s].Kind = tkString) and (Tokens[s - 1].Kind = tkString) then ok := False;
          Break;
        end;
        s := s - 2;
      end;
      if ok and (Tokens[s].Kind = tkIdent) then
      begin
        w := PyLexTokText(s);
        if (w = 'super') or PyNameIsImportedModule(w, lo, TokCount) then ok := False
        else if (s = i - 2) and ((Pos(':' + w + ':', TYPES) > 0) or (w = 'self')) then ok := False;
      end;
    end;
    if ok then
    begin
      line := Tokens[s].Line;
      w := PyLexTokText(i);
      PyTbInit(b);
      PyTbAdd(b, tkRBrack, '', line);
      PyTbAdd(b, tkComma, '', line);
      PyTbAdd(b, tkBegin, '', line);
      PyTbAdd(b, tkEnd, '', line);
      PyTbInsert(e, b);
      PyTbInit(b);
      PyTbAdd(b, tkComma, '', line);
      PyTbAdd(b, tkString, w, line);
      PyTbAdd(b, tkComma, '', line);
      PyTbAdd(b, tkLBrack, '', line);
      RemoveTokens(i - 1, 3);
      PyTbInsert(i - 1, b);
      PyTbInit(b);
      PyTbAdd(b, tkIdent, 'pydyn_methd', line);
      PyTbAdd(b, tkLParen, '', line);
      PyTbInsert(s, b);
    end;
    Dec(i);
  end;
end;

{ `spec.loader.exec_module(m)`: the interpreter that runs the file comes along }
procedure PySubExecModule(lo: Integer);
var i: Integer; b: TPyTokBuf; named: Boolean;
begin
  if lo < 0 then lo := 0;
  named := False;
  for i := lo + 1 to TokCount - 3 do
    if PyNcIs(i, 'exec_module') and (Tokens[i - 1].Kind = tkDot) and (Tokens[i + 1].Kind = tkLParen) then named := True;
  { "x".encode("idna"): that one is in codecs }
  for i := lo + 1 to TokCount - 3 do
    if (Tokens[i].Kind = tkString) and (Tokens[i - 1].Kind in [tkLParen, tkAssign]) and (Tokens[i].SLen <= 9) then
      if (PyLexTokText(i) = 'idna') or (PyLexTokText(i) = 'punycode') or (PyLexTokText(i) = 'utf-7') or (PyLexTokText(i) = 'utf7') then
        if (Tokens[i - 1].Kind = tkAssign) or PyNcIs(i - 2, 'encode') or PyNcIs(i - 2, 'decode') then
        begin
          PySubSnippet('import codecs as _pxxcodecs' + #10, Tokens[lo].Line, b);
          while b.T[b.N - 1].Kind <> tkNewline do Dec(b.N);
          PySubInsertTop(PySubTopLine(lo), lo, b);
          Break;
        end;
  if not named or (Pos('/lib/rtl/', PasSrcOfTok(lo)) > 0) then Exit;
  PySubSnippet('import _pxximpexec' + #10, Tokens[lo].Line, b);
  while b.T[b.N - 1].Kind <> tkNewline do Dec(b.N);
  PySubInsertTop(PySubTopLine(lo), lo, b);
end;

{ A program with unittest.mock hands its mocks to code whose parameters name a
  class. An annotation that does is Any in all of the program's own files. }
procedure PySubMockProgram(lo: Integer);
const KEEP = ':int:str:float:bool:bytes:bytearray:list:dict:set:tuple:frozenset:None:List:Dict:Set:Tuple:Optional:Union:' +
             'Any:Callable:Iterator:Iterable:Generator:Sequence:Mapping:MutableMapping:Type:Literal:object:typing:t:' +
             'collections:abc:ClassVar:InitVar:Final:deque:Deque:DefaultDict:defaultdict:self:complex:type:FrozenSet:';
var i, j, e, d: Integer; src: AnsiString; own: Boolean; b: TPyTokBuf;

  { the annotation at a..b-1 }
  procedure Relax(a, b: Integer);
  var q: Integer; own: Boolean;
  begin
    if (b <= a) or (b - a > 60) then Exit;
    own := False;
    for q := a to b - 1 do
      if Tokens[q].Kind = tkIdent then
      begin
        if Pos(':' + PyLexTokText(q) + ':', KEEP) = 0 then own := True;
        if PyNcIs(q, 'ClassVar') or PyNcIs(q, 'InitVar') then Exit;
      end
      else if (Tokens[q].Kind = tkString) and (b = a + 1) then own := True;
    if not own then Exit;
    if b > a + 1 then RemoveTokens(a + 1, b - a - 1);
    Tokens[a].Kind := tkIdent;
    PyNcSetName(a, 'Any');
  end;

begin
  if not PyMockUsed then PyMockUsed := PySubUsesMock(lo);
  if not PyMockUsed then Exit;
  if lo < 0 then lo := 0;
  src := PasSrcOfTok(lo);
  if Pos('/lib/rtl/', src) > 0 then Exit;
  { isinstance(m, K): a mock with K for its spec passes for one }
  own := False;
  for i := TokCount - 4 downto lo + 1 do
    if PyNcIs(i, 'isinstance') and (Tokens[i + 1].Kind = tkLParen) and not (Tokens[i - 1].Kind in [tkDot, tkFunction]) then
    begin
      e := PySubClose(i + 1);
      j := i + 2;
      while (j < e) and (Tokens[j].Kind <> tkComma) do
        if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then j := PySubClose(j) + 1 else Inc(j);
      for d := j + 1 to e - 1 do
        if Tokens[d].Kind = tkIdent then
          if Pos(':' + PyLexTokText(d) + ':', KEEP) = 0 then
          begin
            PyNcSetName(i, '_pxxmkisi');
            own := True;
            Break;
          end;
    end;
  if own then
  begin
    PySubSnippet('from unittest.mock import _isinst as _pxxmkisi' + #10, Tokens[lo].Line, b);
    while b.T[b.N - 1].Kind <> tkNewline do Dec(b.N);
    PySubInsertTop(PySubTopLine(lo), lo, b);
  end;
  i := TokCount - 3;
  while i >= lo do
  begin
    if (Tokens[i].Kind = tkFunction) and (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkLParen) then
    begin
      { from the end: the result, then the parameters }
      e := PySubClose(i + 2);
      j := e + 1;
      while not (Tokens[j].Kind in [tkColon, tkNewline, tkEOF]) do
        if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then j := PySubClose(j) + 1 else Inc(j);
      if (j > e + 3) and (Tokens[j].Kind = tkColon) then Relax(e + 3, j)
      else if (j = e + 3) and (Tokens[j].Kind = tkColon) then Relax(e + 2, j);
      d := i + 3;
      while d < PySubClose(i + 2) do
      begin
        if Tokens[d].Kind = tkColon then
        begin
          j := d + 1;
          while not (Tokens[j].Kind in [tkComma, tkAssign, tkRParen]) do
            if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then j := PySubClose(j) + 1 else Inc(j);
          Relax(d + 1, j);
          d := d + 1;
        end
        else if Tokens[d].Kind = tkAssign then
          while not (Tokens[d + 1].Kind in [tkComma, tkRParen]) do
            if Tokens[d + 1].Kind in [tkLParen, tkLBrack, tkBegin] then d := PySubClose(d + 1)
            else if PyLambdaColon(d + 1) > d + 1 then d := PyLambdaColon(d + 1)
            else Inc(d);
        Inc(d);
      end;
    end
    else if (Tokens[i].Kind = tkIdent) and PyNcLineStart(i, lo) then
    begin
      { x: T, self.x: T = v }
      j := i;
      while (Tokens[j + 1].Kind = tkDot) and (Tokens[j + 2].Kind = tkIdent) do j := j + 2;
      if Tokens[j + 1].Kind = tkColon then
      begin
        e := j + 2;
        while not (Tokens[e].Kind in [tkAssign, tkNewline, tkSemicolon, tkEOF]) do
          if Tokens[e].Kind in [tkLParen, tkLBrack, tkBegin] then e := PySubClose(e) + 1 else Inc(e);
        if Tokens[j + 2].Kind = tkIdent then Relax(j + 2, e);
      end;
    end;
    Dec(i);
  end;
end;

{ The module that the source t calls x, by a line `import x`, `import a, m as x`;
  '' when none does. }
function PySubTextImport(const t, x: AnsiString): AnsiString;
var i, j: Integer; w, l: AnsiString;
begin
  Result := '';
  i := 1;
  while i < Length(t) do
  begin
    j := i;
    while (j <= Length(t)) and (t[j] <> #10) do Inc(j);
    if Copy(t, i, 7) = 'import ' then
    begin
      l := Copy(t, i + 7, j - i - 7) + ',';
      w := '';
      for i := 1 to Length(l) do
        if l[i] = ',' then
        begin
          if (w = x) or (Copy(w, 1, Length(x) + 1) = x + '.') then begin Result := x; Exit; end;
          if Pos(' as ' + x + '|', w + '|') > 0 then begin Result := Copy(w, 1, Pos(' as ', w) - 1); Exit; end;
          w := '';
        end
        else if (l[i] <> ' ') or (w <> '') then
          if (l[i] <> #13) and (l[i] <> '#') then w := w + l[i];
    end;
    i := j + 1;
  end;
end;

{ `patch("a.b.f")` names its target in a text. At the head of the file stand
      import a.b as _pxxpm1
      def _pxxpg1(): return _pxxpm1.f
      def _pxxps1(v): _pxxpm1.f = v
  and the text is _pxxmkT("a.b.f", _pxxpg1, _pxxps1). `patch.object(m, "f")` of
  a module is the same; of a class or an object, the store makes the name one
  that is looked up (PyStoredNames). }
procedure PySubMockPatch(lo: Integer);
var i, k, n, a, e, line, at, p: Integer; w, nm, md, rest, head, num, f: AnsiString; b: TPyTokBuf; isDict, isObj, own, again: Boolean; rnm: AnsiString;
begin
  if not PySubUsesMock(lo) then Exit;
  if lo < 0 then lo := 0;
  if Pos('/lib/rtl/', PasSrcOfTok(lo)) > 0 then Exit;
  n := 0;
  head := '';
  line := Tokens[lo].Line;
  i := TokCount - 5;
  while i >= lo do
  begin
    if PyNcIs(i, 'patch') then
    begin
      isDict := False; isObj := False;
      a := i + 1;
      if Tokens[a].Kind = tkDot then
      begin
        isDict := PyNcIs(a + 1, 'dict');
        isObj := PyLexTokText(a + 1) = 'object';     { a word of Pascal's }
        if isDict or isObj then a := a + 2;
      end;
      if Tokens[a].Kind = tkLParen then
      begin
        nm := '';
        e := a + 1;
        if isObj then
        begin
          { the thing, and its attribute }
          k := e;
          while not (Tokens[k].Kind in [tkComma, tkRParen, tkEOF]) do
            if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then k := PySubClose(k) + 1 else Inc(k);
          if (Tokens[k].Kind = tkComma) and (Tokens[k + 1].Kind = tkString) then
          begin
            w := PyLexTokText(k + 1);
            if Tokens[e].Kind = tkIdent then nm := PySubRealName(e, k - 1, lo);
            if nm <> '' then
            begin
              md := nm;
              for p := 1 to Length(md) do if md[p] = '.' then md[p] := '/';
              if (md <> 'sys') and not PySubFindModule(md, 0) then nm := '';
            end;
            if nm <> '' then nm := nm + '.' + w
            else if PySubTop(e, k, tkString, '') < 0 then
            begin
              Inc(n);
              num := PyIntLiteralText(n);
              head := head + 'def _pxxpn' + num + '(o, _pxxfn):' + #10 + ' o.' + w + ' = _pxxfn' + #10;
              { patch.object(_pxxmkO(thing, _pxxpn1), "f") }
              PyTbInit(b);
              PyTbAdd(b, tkComma, '', Tokens[e].Line);
              PyTbAdd(b, tkIdent, '_pxxpn' + num, Tokens[e].Line);
              PyTbAdd(b, tkRParen, '', Tokens[e].Line);
              PyTbInsert(k, b);
              PyTbInit(b);
              PyTbAdd(b, tkIdent, '_pxxmkO', Tokens[e].Line);
              PyTbAdd(b, tkLParen, '', Tokens[e].Line);
              PyTbInsert(e, b);
            end;
            { the thing itself stays, behind the text, for no one }
            if nm <> '' then RemoveTokens(e + 1, k - 1 - e);
          end;
        end
        else if (Tokens[e].Kind = tkString) and (Tokens[e + 1].Kind in [tkComma, tkRParen]) then
          nm := PyLexTokText(e);
        rnm := nm;
        repeat
          again := False;
          if (nm = '') or (Pos('.', nm) < 2) or (Pos(' ', nm) > 0) then Break;
          { "app.time.sleep" is time.sleep; the longest part that is a module: }
          md := nm; rest := '';
          repeat
            p := 0;
            for k := 1 to Length(md) do if md[k] = '.' then p := k;
            if p = 0 then Break;
            if rest = '' then rest := Copy(md, p + 1, Length(md)) else rest := Copy(md, p + 1, Length(md)) + '.' + rest;
            md := Copy(md, 1, p - 1);
            f := md;
            for k := 1 to Length(f) do if f[k] = '.' then f[k] := '/';
          until PySubFindModule(f, 0);
          k := Pos('.', rest);
          if (p > 0) and (k > 0) and not PyMvPas then
          begin
            w := PySubTextImport(PyMvText, Copy(rest, 1, k - 1));
            if (w <> '') and (w <> md) then
            begin
              nm := w + Copy(rest, k, Length(rest));
              again := True;
            end;
          end;
        until not again;
        if (nm <> '') and (Pos('.', nm) > 1) and (Pos(' ', nm) = 0) then
        begin
          { the longest part that is a module }
          md := nm; rest := ''; own := False;
          repeat
            p := 0;
            for k := 1 to Length(md) do if md[k] = '.' then p := k;
            if p = 0 then Break;
            if rest = '' then rest := Copy(md, p + 1, Length(md)) else rest := Copy(md, p + 1, Length(md)) + '.' + rest;
            md := Copy(md, 1, p - 1);
            f := md;
            for k := 1 to Length(f) do if f[k] = '.' then f[k] := '/';
            own := (md = '__main__') or (md = 'sys') or (md = 'builtins') or PySubFindModule(f, 0);
          until own;
          if own then
          begin
            Inc(n);
            num := PyIntLiteralText(n);
            if md = '__main__' then
            begin
              head := head + 'def _pxxpg' + num + '():' + #10 + ' return ' + rest + #10;
              if not isDict then
                if Pos('.', rest) = 0 then
                  head := head + 'def _pxxps' + num + '(_pxxfn):' + #10 + ' global ' + rest + #10 + ' ' + rest + ' = _pxxfn' + #10
                else head := head + 'def _pxxps' + num + '(_pxxfn):' + #10 + ' ' + rest + ' = _pxxfn' + #10;
            end
            else if md = 'builtins' then
            begin
              if PyLibStores = '' then PyLibStores := ':';
              if Pos(':' + nm + ':', PyLibStores) = 0 then PyLibStores := PyLibStores + nm + ':';
              head := head + '_pxxpo' + num + ' = ' + rest + #10 + 'def _pxxpg' + num + '():' + #10 +
                      ' return pylibpatch_get("' + nm + '") if pylibpatch_has("' + nm + '") else _pxxpo' + num + #10 +
                      'def _pxxps' + num + '(_pxxfn):' + #10 + ' pylibpatch_set("' + nm + '", _pxxfn)' + #10;
            end
            else
            begin
              if (md = 'sys') or (md = 'os') then begin head := head + 'import ' + md + #10; f := md; end
              else
              begin
                f := '_pxxpm' + num;
                head := head + 'import ' + md + ' as ' + f + #10;
              end;
              head := head + 'def _pxxpg' + num + '():' + #10 + ' return ' + f + '.' + rest + #10;
              if not isDict then head := head + 'def _pxxps' + num + '(_pxxfn):' + #10 + ' ' + f + '.' + rest + ' = _pxxfn' + #10;
            end;
            if isDict then w := '_pxxmkT("' + rnm + '", _pxxpg' + num + ', None)'
            else w := '_pxxmkT("' + rnm + '", _pxxpg' + num + ', _pxxps' + num + ')';
            PySubSnippet(w + #10, Tokens[e].Line, b);
            while b.T[b.N - 1].Kind <> tkRParen do Dec(b.N);
            RemoveTokens(e, 1);
            PyTbInsert(e, b);
          end;
        end;
      end;
    end;
    Dec(i);
  end;
  if head = '' then Exit;
  head := 'from unittest.mock import _Target as _pxxmkT, _Object as _pxxmkO' + #10 + head;
  PySubSnippet(head, line, b);
  while not (b.T[b.N - 1].Kind in [tkNewline, tkDedent]) do Dec(b.N);
  at := PySubImportSpot(lo);
  PySubInsertTop(at, lo, b);
end;

{ Does the source t say `from x import nm`, or `.. import y as nm`? }
function PySubTextFrom(const t, nm: AnsiString): Boolean;
var i, j: Integer; w: AnsiString; imp, par: Boolean;
begin
  Result := False;
  i := 1;
  while i < Length(t) do
  begin
    if Copy(t, i, 5) = 'from ' then
    begin
      imp := False; par := False; w := '';
      j := i + 5;
      while j <= Length(t) + 1 do
      begin
        if (j <= Length(t)) and (t[j] in ['a'..'z', 'A'..'Z', '0'..'9', '_', #128..#255]) then w := w + t[j]
        else
        begin
          if w = 'import' then imp := True
          else if imp and (w = nm) then begin Result := True; Exit; end;
          w := '';
          if j > Length(t) then Break;
          if t[j] = '(' then par := True;
          if t[j] = ')' then Break;
          if (t[j] = #10) and not par then Break;
        end;
        Inc(j);
      end;
      i := j;
    end;
    while (i <= Length(t)) and (t[i] <> #10) do Inc(i);
    Inc(i);
  end;
end;

{ `mod.K = v` where K is a class of mod, or a name mod imports: calls of K there, and of mod.K, go
  through a variable, `_pxxcv_K = K` behind the class, and the store is to it. }
procedure PySubClassStores(lo: Integer);
var i, k, s, e, line: Integer; nm, md, this: AnsiString; b: TPyTokBuf; ok: Boolean;
begin
  if lo < 0 then lo := 0;
  for i := lo + 2 to TokCount - 3 do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i - 1].Kind = tkDot) and (Tokens[i + 1].Kind = tkAssign) and
       (Tokens[i - 2].Kind = tkIdent) then
    begin
      s := i;
      while (s - 2 >= lo) and (Tokens[s - 1].Kind = tkDot) and (Tokens[s - 2].Kind = tkIdent) do s := s - 2;
      if s > lo then
        if (Tokens[s - 1].Kind in [tkLParen, tkComma]) or PySubAnnColon(s - 1, lo) then Continue;
      md := PySubRealName(s, i - 2, lo);
      if md = '' then Continue;
      nm := md;
      for k := 1 to Length(nm) do if nm[k] = '.' then nm[k] := '/';
      if not PySubFindModule(nm, 0) then Continue;
      if PyMvPas or (PyMvText = '') then Continue;
      nm := PyLexTokText(i);
      if (Pos(#10 + 'class ' + nm + ':', PyMvText) = 0) and (Pos(#10 + 'class ' + nm + '(', PyMvText) = 0) and
         (Copy(PyMvText, 1, Length(nm) + 7) <> 'class ' + nm + ':') and (Copy(PyMvText, 1, Length(nm) + 7) <> 'class ' + nm + '(') and
         not PySubTextFrom(PyMvText, nm) then Continue;
      if PyClsStores = '' then PyClsStores := ':';
      nm := PyLexTokText(i - 2) + '.' + nm;
      { by the module's own last name }
      for k := Length(md) downto 1 do if md[k] = '.' then begin md := Copy(md, k + 1, Length(md)); Break; end;
      nm := md + '.' + PyLexTokText(i);
      if Pos(':' + nm + ':', PyClsStores) = 0 then PyClsStores := PyClsStores + nm + ':';
    end;
  if PyClsStores = '' then Exit;
  this := PySubThisModule(lo);
  i := TokCount - 3;
  while i >= lo do
  begin
    if Tokens[i].Kind = tkIdent then
    begin
      nm := PyLexTokText(i);
      if Pos('.' + nm + ':', PyClsStores) > 0 then
      begin
        ok := False;
        if i >= lo + 2 then
          if (Tokens[i - 1].Kind = tkDot) and (Tokens[i - 2].Kind = tkIdent) then
          begin
            s := i;
            while (s - 2 >= lo) and (Tokens[s - 1].Kind = tkDot) and (Tokens[s - 2].Kind = tkIdent) do s := s - 2;
            md := PySubRealName(s, i - 2, lo);
            for k := Length(md) downto 1 do if md[k] = '.' then begin md := Copy(md, k + 1, Length(md)); Break; end;
            ok := (md <> '') and (Pos(':' + md + '.' + nm + ':', PyClsStores) > 0);
            if ok and (s > lo) then
              if (Tokens[s - 1].Kind in [tkClass, tkUses, tkExcept]) or PyNcIs(s - 1, 'from') then ok := False;
          end;
        if not ok and (Pos(':' + this + '.' + nm + ':', PyClsStores) > 0) then
        begin
          { in the module itself: calls, and K.make(..) }
          ok := (Tokens[i + 1].Kind in [tkLParen, tkDot]);
          if not ok and (i > lo) then
            ok := (Tokens[i - 1].Kind in [tkAssign, tkExit]) and (Tokens[i + 1].Kind in [tkNewline, tkSemicolon]);
          if ok and (i > lo) then
            ok := not (Tokens[i - 1].Kind in [tkClass, tkDot, tkUses, tkFunction, tkExcept]) and not PyNcIs(i - 1, 'from');
        end;
        if ok then
        begin
          { a base class, and the class isinstance asks for, stay }
          k := i - 1;
          while (k > lo) and not (Tokens[k].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon]) do
          begin
            if Tokens[k].Kind = tkClass then ok := False;
            Dec(k);
          end;
        end;
        if ok then PyNcSetName(i, '_pxxcv_' + nm);
      end;
    end
    else if (Tokens[i].Kind = tkUses) and (i >= lo + 2) and not PyNcLineStart(i, lo) then
    begin
      { from x import K, y as z }
      e := i + 1;
      while not (Tokens[e].Kind in [tkNewline, tkSemicolon, tkEOF]) or (Tokens[i + 1].Kind = tkLParen) and
            (Tokens[e].Kind = tkNewline) and (PySubClose(i + 1) > e) do Inc(e);
      md := '';
      for k := i + 1 to e - 1 do
        if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind in [tkComma, tkRParen, tkNewline, tkSemicolon]) then
          if Pos(':' + this + '.' + PyLexTokText(k) + ':', PyClsStores) > 0 then
            md := md + '_pxxcv_' + PyLexTokText(k) + ' = [' + PyLexTokText(k) + '][0]' + #10;
      if (md <> '') and (Tokens[e].Kind = tkNewline) then
      begin
        PySubSnippet(md, Tokens[i].Line, b);
        while b.T[b.N - 1].Kind <> tkNewline do Dec(b.N);
        PyTbInsert(e + 1, b);
      end;
    end
    else if (Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) and PyNcLineStart(i, lo) then
    begin
      nm := PyLexTokText(i + 1);
      if Pos(':' + this + '.' + nm + ':', PyClsStores) > 0 then
        if PySubOuter(i, lo) < 0 then
        begin
          e := PyNcEnd(i);
          line := Tokens[i].Line;
          PySubSnippet('_pxxcv_' + nm + ' = [' + nm + '][0]' + #10, line, b);
          while b.T[b.N - 1].Kind <> tkNewline do Dec(b.N);
          if e >= 0 then PyTbInsert(e, b);
        end;
    end;
    Dec(i);
  end;
end;

{ The last word of the name of the module at lo: `c` for a/b/c.py, for
  a/b/c/__init__.py and for mimic_a_b_c.py. }
function PySubThisModule(lo: Integer): AnsiString;
var i, a: Integer; p: AnsiString;
begin
  p := PasSrcOfTok(lo);
  if p = '' then p := DbgSrcName;
  i := Length(p);
  while (i > 0) and (p[i] <> '.') and (p[i] <> '/') do Dec(i);
  if (i > 0) and (p[i] = '.') then p := Copy(p, 1, i - 1);
  if Copy(p, Length(p) - 8, 9) = '/__init__' then p := Copy(p, 1, Length(p) - 9);
  a := 1;
  for i := 1 to Length(p) do if p[i] = '/' then a := i + 1;
  p := Copy(p, a, Length(p));
  if Copy(p, 1, 6) = 'mimic_' then
  begin
    a := 7;
    for i := 8 to Length(p) - 1 do if (p[i] = '_') and (p[7] <> '_') then a := i + 1;
    p := Copy(p, a, Length(p));
  end;
  Result := p;
end;

{ The last word of the module that q is in this file, or '' }
function PySubModOfName(const q: AnsiString; lo: Integer): AnsiString;
var i, k: Integer;
begin
  Result := '';
  for i := lo to TokCount - 2 do
    if Tokens[i].Kind = tkUses then
    begin
      k := i + 1;
      if Tokens[k].Kind = tkLParen then Inc(k);
      while Tokens[k].Kind in [tkIdent, tkDot, tkComma] do
      begin
        if PyNcIs(k, 'as') then
        begin
          if PyNcIs(k + 1, q) then begin Result := PyLexTokText(k - 1); Exit; end;
          Inc(k);
        end
        else if PyNcIs(k, q) and not PyNcIs(k + 1, 'as') and (Tokens[k + 1].Kind <> tkDot) then
        begin Result := q; Exit; end;
        Inc(k);
      end;
    end;
end;

{ The dotted name of a.b.c at s..e by the imports of this file: `t.sleep` is
  time.sleep after `import time as t`. '' when a is no module. }
function PySubRealName(s, e, lo: Integer): AnsiString;
var i, k, n: Integer; q, full, pkg: AnsiString;
begin
  Result := '';
  q := PyLexTokText(s);
  full := '';
  if lo < 0 then lo := 0;
  i := lo;
  while (i < TokCount - 2) and (full = '') do
  begin
    if Tokens[i].Kind = tkUses then
    begin
      pkg := '';
      k := i - 1;
      while (k > lo) and (Tokens[k].Kind in [tkIdent, tkDot]) and not PyNcIs(k, 'from') do Dec(k);
      if k >= lo then
        if (k < i - 1) and PyNcIs(k, 'from') then
          for n := k + 1 to i - 1 do
            if Tokens[n].Kind = tkDot then pkg := pkg + '.' else pkg := pkg + PyLexTokText(n);
      k := i + 1;
      if Tokens[k].Kind = tkLParen then Inc(k);
      while (Tokens[k].Kind = tkIdent) and (full = '') do
      begin
        n := k;
        while (Tokens[n + 1].Kind = tkDot) and (Tokens[n + 2].Kind = tkIdent) do n := n + 2;
        if PyNcIs(n + 1, 'as') then
        begin
          if PyNcIs(n + 2, q) then
            while k <= n do
            begin
              if Tokens[k].Kind = tkDot then full := full + '.' else full := full + PyLexTokText(k);
              Inc(k);
            end;
          n := n + 2;
        end
        else if PyNcIs(k, q) then full := q;
        k := n + 1;
        if Tokens[k].Kind = tkComma then Inc(k) else Break;
      end;
      if (full <> '') and (pkg <> '') then full := pkg + '.' + full;
    end;
    Inc(i);
  end;
  if full = '' then Exit;
  for k := s + 1 to e do
    if Tokens[k].Kind = tkDot then full := full + '.' else full := full + PyLexTokText(k);
  Result := full;
end;

{ Is the dotted name nm a function of a library module in Pascal, or of one the
  compiler knows by itself? }
function PySubPasFunc(const nm: AnsiString): Boolean;
var i, p: Integer; md, f, t: AnsiString;
begin
  Result := False;
  p := 0;
  for i := 1 to Length(nm) do if nm[i] = '.' then p := i;
  if p < 2 then Exit;
  md := Copy(nm, 1, p - 1);
  f := Copy(nm, p + 1, Length(nm));
  if (md = 'sys') or (f = 'environ') or (f = 'path') or (f = 'name') or (f = 'sep') or (f = 'linesep') or
     (f = 'pathsep') or (f = 'devnull') or (f = 'pi') or (f = 'tau') or (f = 'inf') or (f = 'nan') or (f = 'e') then Exit;
  for i := 1 to Length(md) do if md[i] = '.' then md[i] := '/';
  if not PySubFindModule(md, 0) then Exit;
  if PyMvText[1] = ':' then
  begin
    Result := Pos(':' + f + ':', PyMvText) > 0;
    Exit;
  end;
  if not PyMvPas then
  begin
    { `random.random`, `glob.glob`: a variable of that name would hide the module }
    p := 0;
    for i := 1 to Length(md) do if md[i] = '/' then p := i;
    if Copy(md, p + 1, Length(md)) = f then
      Result := (Pos(#10 + 'def ' + f + '(', PyMvText) > 0) or (Pos(#10 + f + ' = ', PyMvText) > 0);
    Exit;
  end;
  t := LowerCase(PyMvText);
  f := LowerCase(f);
  p := Pos(#10 + 'implementation', t);
  if p > 0 then t := Copy(t, 1, p);
  Result := (Pos('function ' + f + '(', t) > 0) or (Pos('function ' + f + ':', t) > 0) or
            (Pos('procedure ' + f + '(', t) > 0) or (Pos('procedure ' + f + ';', t) > 0);
end;

{ `sys.argv[i] = v` is a store into what a call gives: written as one. }
procedure PySubSysArgv(lo: Integer);
var i, h: Integer; b: TPyTokBuf;
begin
  i := lo;
  while i + 1 < TokCount do
  begin
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkLBrack) and PyNcIs(i, 'argv') then
    begin
      h := i;
      if i - 2 >= lo then
        if (Tokens[i - 1].Kind = tkDot) and (Tokens[i - 2].Kind = tkIdent) then h := i - 2;
      if ((h = lo) or (Tokens[h - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon, tkColon])) and
         ((h < i) or (PySubDefOf(i, lo) < 0)) then
        if PySubRealName(h, i, lo) = 'sys.argv' then
        begin
          if h < i then
          begin
            Tokens[i - 1].Kind := tkLParen;
            Tokens[i].Kind := tkRParen;
          end
          else
          begin
            PyTbInit(b);
            PyTbAdd(b, tkLParen, '', Tokens[i].Line);
            PyTbAdd(b, tkRParen, '', Tokens[i].Line);
            PyTbInsert(i + 1, b);
          end;
          PyNcSetName(h, 'pysys_argv');
        end;
    end;
    Inc(i);
  end;
end;

{ `time.sleep = f`. The library is compiled as it is, so the store goes to a
  table, `pylibpatch_set("time.sleep", f)`, and each use of time.sleep in this
  file and in those read after it looks there first. }
procedure PySubLibStores(lo: Integer);
const NOARG = ':getcwd:getpid:cpu_count:getppid:getlogin:times:';
      TWO = ':rename:replace:kill:link:symlink:chmod:samefile:relpath:atan2:copysign:fmod:pow:';
var i, s, e, k, line: Integer; nm, w: AnsiString; b: TPyTokBuf;

  procedure Key(const f: AnsiString);
  begin
    PyTbAdd(b, tkIdent, f, line);
    PyTbAdd(b, tkLParen, '', line);
    PyTbAdd(b, tkString, nm, line);
    PyTbAdd(b, tkRParen, '', line);
  end;

  procedure Orig;
  var q: Integer;
  begin
    for q := s to i do PyTbTok(b, Tokens[q]);
  end;

begin
  if lo < 0 then lo := 0;
  for i := lo + 2 to TokCount - 3 do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i - 1].Kind = tkDot) and (Tokens[i + 1].Kind = tkAssign) and
       (Tokens[i - 2].Kind = tkIdent) then
    begin
      s := i;
      while (s - 2 >= lo) and (Tokens[s - 1].Kind = tkDot) and (Tokens[s - 2].Kind = tkIdent) do s := s - 2;
      if s > lo then
        if not (Tokens[s - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon, tkColon]) then Continue;
      if s > lo then
        if PySubAnnColon(s - 1, lo) then Continue;
      nm := PySubRealName(s, i, lo);
      if nm = '' then Continue;
      if Pos(':' + nm + ':', PyLibStores) = 0 then
        if PySubPasFunc(nm) then
        begin
          if PyLibStores = '' then PyLibStores := ':';
          PyLibStores := PyLibStores + nm + ':';
        end;
    end;
  if PyLibStores = '' then Exit;
  i := TokCount - 2;
  while i >= lo + 2 do
  begin
    if (Tokens[i].Kind = tkIdent) and (Tokens[i - 1].Kind = tkDot) and (Tokens[i - 2].Kind = tkIdent) and
       (Pos('.' + PyLexTokText(i) + ':', PyLibStores) > 0) then
    begin
      s := i;
      while (s - 2 >= lo) and (Tokens[s - 1].Kind = tkDot) and (Tokens[s - 2].Kind = tkIdent) do s := s - 2;
      nm := '';
      if s = lo then nm := PySubRealName(s, i, lo)
      else if not (Tokens[s - 1].Kind in [tkDot, tkUses, tkFunction]) and not PyNcIs(s - 1, 'from') then nm := PySubRealName(s, i, lo);
      if nm <> '' then
        if Pos(':' + nm + ':', PyLibStores) = 0 then nm := '';
      if (nm <> '') and (Tokens[i + 1].Kind in [tkUses, tkDot]) then nm := '';
      if nm <> '' then
      begin
        line := Tokens[s].Line;
        PyTbInit(b);
        if Tokens[i + 1].Kind = tkAssign then
        begin
          e := i + 2;
          while not (Tokens[e].Kind in [tkNewline, tkSemicolon, tkEOF]) do
            if Tokens[e].Kind in [tkLParen, tkLBrack, tkBegin] then e := PySubClose(e) + 1 else Inc(e);
          if (PySubTop(i + 2, e, tkAssign, '') < 0) and (PySubTop(i + 2, e, tkComma, '') < 0) and
             ((s = lo) or (Tokens[s - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon, tkColon]) and
              not PySubAnnColon(s - 1, lo)) then
          begin
            PyTbAdd(b, tkRParen, '', line);
            PyTbInsert(e, b);
            PyTbInit(b);
            PyTbAdd(b, tkIdent, 'pylibpatch_set', line);
            PyTbAdd(b, tkLParen, '', line);
            PyTbAdd(b, tkString, nm, line);
            PyTbAdd(b, tkComma, '', line);
            RemoveTokens(s, i + 2 - s);
            PyTbInsert(s, b);
          end;
        end
        else
        begin
          PyTbAdd(b, tkLParen, '', line);
          Key('pylibpatch_get');
          e := i;
          if Tokens[i + 1].Kind = tkLParen then
          begin
            e := PySubClose(i + 1);
            for k := i + 1 to e do PyTbTok(b, Tokens[k]);
          end;
          PyTbAdd(b, tkIf, '', line);
          Key('pylibpatch_has');
          PyTbAdd(b, tkElse, '', line);
          if e > i then
          begin
            Orig;
            for k := i + 1 to e do PyTbTok(b, Tokens[k]);
          end
          else if (Copy(nm, 1, 3) = 'os.') or (Copy(nm, 1, 5) = 'math.') then
          begin
            { those can only be called }
            w := ':' + PyLexTokText(i) + ':';
            PyTbAdd(b, tkIdent, 'lambda', line);
            if Pos(w, NOARG) = 0 then PyTbAdd(b, tkIdent, '_pxxa', line);
            if Pos(w, TWO) > 0 then
            begin
              PyTbAdd(b, tkComma, '', line);
              PyTbAdd(b, tkIdent, '_pxxb', line);
            end;
            PyTbAdd(b, tkColon, '', line);
            Orig;
            PyTbAdd(b, tkLParen, '', line);
            if Pos(w, NOARG) = 0 then PyTbAdd(b, tkIdent, '_pxxa', line);
            if Pos(w, TWO) > 0 then
            begin
              PyTbAdd(b, tkComma, '', line);
              PyTbAdd(b, tkIdent, '_pxxb', line);
            end;
            PyTbAdd(b, tkRParen, '', line);
          end
          else Orig;
          PyTbAdd(b, tkRParen, '', line);
          RemoveTokens(s, e + 1 - s);
          PyTbInsert(s, b);
        end;
        i := s;
      end;
    end;
    { open(..), when builtins.open is }
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkLParen) and (Pos(':builtins.', PyLibStores) > 0) then
      if not (Tokens[i - 1].Kind in [tkDot, tkFunction, tkClass]) and (Pos('/lib/rtl/', PasSrcOfTok(lo)) = 0) then
        if Pos(':builtins.' + PyLexTokText(i) + ':', PyLibStores) > 0 then
        begin
          line := Tokens[i].Line;
          nm := 'builtins.' + PyLexTokText(i);
          s := i;
          e := PySubClose(i + 1);
          PyTbInit(b);
          PyTbAdd(b, tkLParen, '', line);
          Key('pylibpatch_get');
          for k := i + 1 to e do PyTbTok(b, Tokens[k]);
          PyTbAdd(b, tkIf, '', line);
          Key('pylibpatch_has');
          PyTbAdd(b, tkElse, '', line);
          for k := i to e do PyTbTok(b, Tokens[k]);
          PyTbAdd(b, tkRParen, '', line);
          RemoveTokens(i, e + 1 - i);
          PyTbInsert(i, b);
        end;
    Dec(i);
  end;
end;

{ `mod.f = g`, where f is a def of mod, or a name that mod imports: calls in
  mod, and of mod.f, were bound to the def when compiling and the store changed
  nothing. In the module, read after the file that stores,
      def f(..): ..      is   def __pxxdec..f(..): ..
                              f = __pxxdec..f
  and `from m import f` is `from m import f as g`, `f = g`. }
procedure PySubModStores(lo: Integer);
var i, k, e, n, line: Integer; m, nm, this, num: AnsiString; b: TPyTokBuf;
begin
  if lo < 0 then lo := 0;
  for i := lo to TokCount - 7 do
  begin
    m := '';
    if i < 0 then Continue;
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkDot) and (Tokens[i + 2].Kind = tkIdent) and
       (Tokens[i + 3].Kind = tkAssign) then
    begin
      if i > lo then
        if not (Tokens[i - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon, tkColon, tkDot, tkComma, tkAssign]) then Continue;
      k := i;
      while (k - 2 >= lo) and (Tokens[k - 1].Kind = tkDot) and (Tokens[k - 2].Kind = tkIdent) do k := k - 2;
      if k > lo then
        if PySubAnnColon(k - 1, lo) then Continue;
      { a parameter, `def f(a: t.Any = None)` }
      if k > lo + 2 then
        if (Tokens[k - 1].Kind = tkColon) and (Tokens[k - 2].Kind = tkIdent) and
           (Tokens[k - 3].Kind in [tkLParen, tkComma, tkStar, tkPow, tkNewline]) and not PyNcIs(k - 2, 'else') and
           not PyNcIs(k - 2, 'try') then Continue;
      nm := PyLexTokText(i + 2);
      if i > lo then
        if Tokens[i - 1].Kind = tkDot then
        begin
          { a.b.f = g }
          k := i;
          while (k - 2 >= lo) and (Tokens[k - 1].Kind = tkDot) and (Tokens[k - 2].Kind = tkIdent) do k := k - 2;
          if (Tokens[k].Kind = tkIdent) and PyNameIsImportedModule(PyLexTokText(k), lo, TokCount) then m := PyLexTokText(i);
        end;
      if m = '' then m := PySubModOfName(PyLexTokText(i), lo);
    end
    else if PyNcIs(i, 'setattr') and (Tokens[i + 1].Kind = tkLParen) and (Tokens[i + 2].Kind = tkIdent) and
            (Tokens[i + 3].Kind = tkComma) and (Tokens[i + 4].Kind = tkString) and (Tokens[i + 5].Kind = tkComma) then
    begin
      nm := PyLexTokText(i + 4);
      m := PySubModOfName(PyLexTokText(i + 2), lo);
    end;
    if (m = '') or (m = nm) then Continue;
    if PyModStores = '' then PyModStores := ':';
    if Pos(':' + m + '.' + nm + ':', PyModStores) = 0 then PyModStores := PyModStores + m + '.' + nm + ':';
  end;
  if PyModStores = '' then Exit;
  this := PySubThisModule(lo);
  n := 0;
  for i := TokCount - 4 downto lo do
  begin
    if i < 0 then Break;
    line := Tokens[i].Line;
    if (Tokens[i].Kind = tkFunction) and (Tokens[i + 1].Kind = tkIdent) and PyNcLineStart(i, lo) then
    begin
      nm := PyLexTokText(i + 1);
      if Pos(':' + this + '.' + nm + ':', PyModStores) = 0 then Continue;
      if (PySubOuter(i, lo) >= 0) or (PySubDecorated(i, lo) <> i) then Continue;
      e := PyNcEnd(i);
      if e < 0 then Continue;
      Inc(n);
      num := PyIntLiteralText(n);
      PySubSnippet(nm + ' = __pxxdec9200' + num + '_' + nm + #10, line, b);
      while b.T[b.N - 1].Kind <> tkNewline do Dec(b.N);
      PyTbInsert(e, b);
      PyNcSetName(i + 1, '__pxxdec9200' + num + '_' + nm);
    end
    else if (Tokens[i].Kind = tkUses) and (i >= lo + 2) and (Tokens[i - 1].Kind = tkIdent) and not PyNcLineStart(i, lo) then
    begin
      { from a.m import f, g as h }
      k := i - 1;
      while (k > lo) and (Tokens[k].Kind in [tkIdent, tkDot]) and not PyNcIs(k, 'from') do Dec(k);
      if not PyNcIs(k, 'from') then Continue;
      if PySubOuter(k, lo) >= 0 then Continue;
      m := PyLexTokText(i - 1);
      e := i + 1;
      while not (Tokens[e].Kind in [tkNewline, tkSemicolon, tkEOF]) or (Tokens[i + 1].Kind = tkLParen) and
            (Tokens[e].Kind = tkNewline) and (PySubClose(i + 1) > e) do Inc(e);
      num := '';
      k := e - 1;
      while k > i do
      begin
        if (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind in [tkUses, tkComma, tkLParen, tkNewline]) and
           not PyNcIs(k + 1, 'as') then
        begin
          nm := PyLexTokText(k);
          if (Pos(':' + this + '.' + nm + ':', PyModStores) > 0) or (Pos(':' + m + '.' + nm + ':', PyModStores) > 0) then
          begin
            num := num + nm + ' = _pxxfi_' + nm + #10;
            PyTbInit(b);
            PyTbAdd(b, tkIdent, 'as', line);
            PyTbAdd(b, tkIdent, '_pxxfi_' + nm, line);
            PyTbInsert(k + 1, b);
            e := e + 2;
          end;
        end;
        Dec(k);
      end;
      if num = '' then Continue;
      PySubSnippet(num, line, b);
      while b.T[b.N - 1].Kind <> tkNewline do Dec(b.N);
      if Tokens[e].Kind = tkSemicolon then Continue;
      PyTbInsert(e + 1, b);
    end;
  end;
end;

{ Fills PyRebindLocals and PyRebindShared (defs.inc) from this module. }
procedure PySubRebinds(lo: Integer);
var i, j, k, d, initD: Integer; init, all: Boolean;

  procedure Note(var names: AnsiString; const nm: AnsiString);
  begin
    if names = '' then names := ':';
    if Pos(':' + nm + ':', names) <= 0 then names := names + nm + ':';
  end;

begin
  if lo < 0 then lo := 0;
  d := 0; initD := 0; init := False;
  for i := lo to TokCount - 2 do
  begin
    if Tokens[i].Kind = tkIndent then Inc(d)
    else if Tokens[i].Kind = tkDedent then
    begin
      Dec(d);
      if init and (d <= initD) then init := False;
    end;
    if (i > lo) and not (Tokens[i - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon, tkColon]) then Continue;
    if (Tokens[i].Kind = tkFunction) and not init and PyNcIs(i + 1, '__init__') then
    begin
      init := True; initD := d;
    end;
    if PyNcIs(i, 'global') or PyNcIs(i, 'nonlocal') then
    begin
      j := i + 1;
      while (j < TokCount) and (Tokens[j].Kind in [tkIdent, tkComma]) do
      begin
        if Tokens[j].Kind = tkIdent then
          if PyNcIs(i, 'global') then Note(PyRebindShared, GetTokenStr(j))
          else Note(PyRebindLocals, GetTokenStr(j));
        Inc(j);
      end;
      Continue;
    end;
    if init then Continue;
    { the attributes among a statement's targets: up to its last `=` }
    k := -1; j := i;
    all := PyNcIs(i, 'del') or (Tokens[i].Kind = tkFor);
    while (j < TokCount) and not (Tokens[j].Kind in [tkNewline, tkSemicolon, tkIndent, tkDedent, tkEOF]) do
    begin
      if Tokens[j].Kind in [tkAssign, tkPlusEq, tkMinusEq, tkStarEq, tkSlashEq, tkModEq, tkTrueDivEq] then k := j;
      Inc(j);
    end;
    if all then k := j;
    for j := i + 2 to k - 1 do
      if (Tokens[j].Kind = tkIdent) and (Tokens[j - 1].Kind = tkDot) and
         not (Tokens[j + 1].Kind in [tkDot, tkLParen, tkLBrack]) then
        Note(PyRebindShared, GetTokenStr(j));
  end;
end;

{ `t.cast(T, v)(1)`, `cast(T, v).x`: the value, with what follows it. A cast
  that stands alone is the parser's. }
procedure PySubCastSuffix(lo: Integer);
var i, k, z, d, a: Integer; own: Boolean; w: AnsiString;
begin
  for i := TokCount - 6 downto lo + 1 do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkLParen) and PyNcIs(i, 'cast') then
    begin
      z := PySubClose(i + 1);
      if (z < 0) or not (Tokens[z + 1].Kind in [tkLParen, tkLBrack, tkDot]) then Continue;
      own := False;
      a := i;
      if Tokens[i - 1].Kind = tkDot then
      begin
        if (i - 2 < lo) or (Tokens[i - 2].Kind <> tkIdent) then Continue;
        a := i - 2;
        if (a > 0) and (Tokens[a - 1].Kind = tkDot) then Continue;
        w := PyLexTokText(a);
        own := w = 'typing';
        for k := lo to TokCount - 5 do
          if (Tokens[k].Kind = tkUses) and PyNcIs(k + 1, 'typing') and PyNcIs(k + 2, 'as') and PyNcIs(k + 3, w) then own := True;
      end
      else own := (Tokens[i - 1].Kind <> tkFunction) and PySubImports(lo, 'typing', 'cast');
      if not own then Continue;
      k := i + 2;
      d := 0;
      while (k < z) and ((d > 0) or (Tokens[k].Kind <> tkComma)) do
      begin
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
        else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d);
        Inc(k);
      end;
      if k + 1 >= z then Continue;
      if Tokens[z - 1].Kind = tkComma then RemoveTokens(z - 1, 1);
      { `cast(Any, n).kind = 5` stores into n }
      if (k + 2 = z) and (Tokens[k + 1].Kind = tkIdent) then
      begin
        RemoveTokens(z, 1);
        RemoveTokens(a, k + 1 - a);
        Continue;
      end;
      RemoveTokens(i + 2, k - i - 1);
      RemoveTokens(a, i + 1 - a);
    end;
end;

{ `from collections import abc, deque` is `import collections.abc as abc` and
  `from collections import deque`. }
procedure PySubFromAbc(lo: Integer);
var i, k, n: Integer; nm: AnsiString; b: TPyTokBuf;
begin
  i := lo;
  if i < 0 then i := 0;
  while i < TokCount - 4 do
  begin
    if (Tokens[i].Kind = tkIdent) and PyNcIs(i, 'from') and PyNcIs(i + 1, 'collections') and
       (Tokens[i + 2].Kind = tkUses) and PyNcLineStart(i, lo) then
    begin
      k := i + 3;
      while not (Tokens[k].Kind in [tkNewline, tkSemicolon, tkEOF]) and not PyNcIs(k, 'abc') do Inc(k);
      if PyNcIs(k, 'abc') and not PyNcIs(k - 1, 'as') then
      begin
        nm := 'abc';
        n := 1;
        if PyNcIs(k + 1, 'as') then
        begin
          nm := PyLexTokText(k + 2);
          n := 3;
        end;
        PyTbInit(b);
        PyTbAdd(b, tkUses, 'import', Tokens[i].Line);
        PyTbAdd(b, tkIdent, 'collections', Tokens[i].Line);
        PyTbAdd(b, tkDot, '', Tokens[i].Line);
        PyTbAdd(b, tkIdent, 'abc', Tokens[i].Line);
        PyTbAdd(b, tkIdent, 'as', Tokens[i].Line);
        PyTbAdd(b, tkIdent, nm, Tokens[i].Line);
        if (Tokens[k + n].Kind = tkComma) and (Tokens[k + n + 1].Kind = tkIdent) then
        begin
          RemoveTokens(k, n + 1);
          PyTbAdd(b, tkNewline, '', Tokens[i].Line);
        end
        else if Tokens[k - 1].Kind = tkComma then
        begin
          RemoveTokens(k - 1, n + 1);
          PyTbAdd(b, tkNewline, '', Tokens[i].Line);
        end
        else
        begin
          { the only name, perhaps in parentheses }
          n := k;
          while not (Tokens[n].Kind in [tkNewline, tkSemicolon, tkEOF]) do Inc(n);
          RemoveTokens(i, n - i);
        end;
        PyTbInsert(i, b);
        Inc(i, b.N);
      end;
    end;
    Inc(i);
  end;
end;

{ `Union[int, str,]`, `Callable[[int, str,], str,]`: the last comma of a type
  says nothing. }
procedure PySubAnnCommas(lo: Integer);
var i, k, d: Integer;
begin
  for i := TokCount - 3 downto lo + 3 do
    if (Tokens[i].Kind = tkComma) and (Tokens[i + 1].Kind = tkRBrack) then
    begin
      d := 0;
      k := i - 1;
      while (k > lo + 1) and ((d > 0) or (Tokens[k].Kind <> tkLBrack)) do
      begin
        if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(d)
        else if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Dec(d);
        if d < 0 then Break;
        Dec(k);
      end;
      if (d <> 0) or (k <= lo + 1) then Continue;
      if (Tokens[k - 1].Kind = tkLBrack) and PyNcIs(k - 2, 'Callable') then Dec(k);
      if (Tokens[k - 1].Kind = tkIdent) and
         (Pos(':' + PyLexTokText(k - 1) + ':', ':Union:Optional:Callable:Dict:dict:Tuple:tuple:List:list:Mapping:MutableMapping:' +
              'Set:FrozenSet:Type:Literal:Generator:Iterator:Iterable:Sequence:MutableSequence:Generic:Annotated:Awaitable:Coroutine:') > 0) then
        RemoveTokens(i, 1);
    end;
end;

{ `commands = {"add": do_add}` in a class body, do_add a method above it: the
  methods are not values there. The table is made behind the class,
  `Shell.commands = {"add": Shell.do_add}`. And `__class_getitem__ =
  classmethod(types.GenericAlias)` is a method that gives the class. }
procedure PySubBodyTables(lo: Integer);
var c, e, k, le, r, j: Integer; cls, x, defs, names, w: AnsiString; b, t: TPyTokBuf; uses_, later, calls: Boolean;
begin
  if lo < 0 then lo := 0;
  c := TokCount - 4;
  while c >= lo do
  begin
    if (Tokens[c].Kind = tkClass) and (Tokens[c + 1].Kind = tkIdent) and
       ((c = lo) or (Tokens[c - 1].Kind in [tkNewline, tkDedent])) and (PySubOuter(c, lo) < 0) and
       (PySubDecorated(c, lo) = c) then
    begin
      cls := PyLexTokText(c + 1);
      e := PyNcEnd(c);
      k := c + 2;
      while (k < e) and (Tokens[k].Kind <> tkIndent) do Inc(k);
      Inc(k);
      defs := ':';
      names := ':';
      PyTbInit(b);
      while k < e do
      begin
        if Tokens[k].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon] then begin Inc(k); Continue; end;
        if Tokens[k].Kind in [tkFunction, tkClass] then
        begin
          if Tokens[k].Kind = tkFunction then defs := defs + PyLexTokText(k + 1) + ':';
          names := names + PyLexTokText(k + 1) + ':';
          le := PyNcEnd(k);
          if le <= k then le := PySubLineEnd(k);
          k := le;
          Continue;
        end;
        le := PySubLineEnd(k);
        j := PySubTop(k, le, tkSemicolon, '');
        if j > k then le := j;
        if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind in [tkAssign, tkColon]) then
        begin
          x := PyLexTokText(k);
          r := PySubTop(k, le, tkAssign, '');
          if (x = '__class_getitem__') and (r = k + 1) and PyNcIs(k + 2, 'classmethod') and
             (Tokens[k + 3].Kind = tkLParen) and not PyNcIs(k + 4, 'lambda') then
          begin
            PySubSnippet('def __class_getitem__(cls, _pxxk): return cls'#10, Tokens[k].Line, t);
            while (t.N > 0) and (t.T[t.N - 1].Kind in [tkNewline, tkEOF]) do Dec(t.N);
            RemoveTokens(k, le - k);
            PyTbInsert(k, t);
            e := e + t.N - (le - k);
            k := k + t.N;
            Continue;
          end;
          { `b = c = a_method`, `b = c = lambda self: ..`: one line for each }
          if (r = k + 1) and (Tokens[k + 2].Kind = tkIdent) and (Tokens[k + 3].Kind = tkAssign) then
          begin
            r := k + 3;
            while (Tokens[r + 1].Kind = tkIdent) and (Tokens[r + 2].Kind = tkAssign) do r := r + 2;
            if PyNcIs(r + 1, 'lambda') or
               (r + 2 = le) and (Pos(':' + PyLexTokText(r + 1) + ':', defs) > 0) then
            begin
              PyTbInit(t);
              for j := r - 1 to le - 1 do PyTbTok(t, Tokens[j]);
              j := r - 3;
              while j >= k do
              begin
                PyTbAdd(t, tkNewline, '', Tokens[k].Line);
                PyTbTok(t, Tokens[j]);
                PyTbAdd(t, tkAssign, '', Tokens[k].Line);
                if PyNcIs(r + 1, 'lambda') then PyTbTok(t, Tokens[r - 1]) else PyTbTok(t, Tokens[r + 1]);
                j := j - 2;
              end;
              RemoveTokens(k, le - k);
              PyTbInsert(k, t);
              e := e + t.N - (le - k);
              Continue;
            end;
            r := k + 1;
          end;
          uses_ := False;
          calls := False;
          if (r > k) and ((Tokens[r + 1].Kind in [tkLParen, tkLBrack, tkBegin]) or
             (Tokens[r + 2].Kind = tkLParen) and (PyNcIs(r + 1, 'dict') or PyNcIs(r + 1, 'list') or PyNcIs(r + 1, 'tuple') or
              PyNcIs(r + 1, 'OrderedDict'))) then
            for j := r + 1 to le - 1 do
              if (Tokens[j].Kind = tkIdent) and (Tokens[j - 1].Kind <> tkDot) and (Tokens[j + 1].Kind <> tkAssign) and
                 (Pos(':' + PyLexTokText(j) + ':', defs) > 0) and not PySubBoundIn(j, c, PyLexTokText(j)) then
                { `[_conv(4)]`: a call in the body, which has its own way }
                if Tokens[j + 1].Kind = tkLParen then calls := True else uses_ := True;
          if calls then uses_ := False;
          later := False;
          if uses_ then
            for j := le to e - 1 do
              if PyNcIs(j, x) and (Tokens[j - 1].Kind <> tkDot) and not later then
                later := PySubOuter(j, lo) = c;
          if uses_ and not later then
          begin
            PyTbAdd(b, tkIdent, cls, Tokens[k].Line);
            PyTbAdd(b, tkDot, '', Tokens[k].Line);
            PyTbAdd(b, tkIdent, x, Tokens[k].Line);
            for j := r to le - 1 do
            begin
              if (Tokens[j].Kind = tkIdent) and (Tokens[j - 1].Kind <> tkDot) and (Tokens[j + 1].Kind <> tkAssign) then
              begin
                w := PyLexTokText(j);
                if (Pos(':' + w + ':', names) > 0) and not PySubBoundIn(j, c, w) then
                begin
                  PyTbAdd(b, tkIdent, cls, Tokens[j].Line);
                  PyTbAdd(b, tkDot, '', Tokens[j].Line);
                end;
              end;
              PyTbTok(b, Tokens[j]);
            end;
            PyTbAdd(b, tkNewline, '', Tokens[k].Line);
            if Tokens[le].Kind in [tkNewline, tkSemicolon] then Inc(le);
            RemoveTokens(k, le - k);
            e := e - (le - k);
            Continue;
          end;
          names := names + x + ':';
        end;
        k := le;
      end;
      if b.N > 0 then
      begin
        while (e < TokCount - 1) and (Tokens[e].Kind = tkDedent) do Inc(e);
        PyTbInsert(e, b);
      end;
    end;
    Dec(c);
  end;
end;

{ `with open(p) as f: f = f.read()`: f is the file and then something else. The
  file gets a name of its own, and the body starts with `f = <that>`. }
procedure PySubWithRebound(lo: Integer);
var i, k, c, e, j: Integer; nm, own: AnsiString; b: TPyTokBuf; again: Boolean;
begin
  if lo < 0 then lo := 0;
  i := lo;
  while i < TokCount - 5 do
  begin
    if PyNcIs(i, 'with') and PyNcLineStart(i, lo) then
    begin
      e := PyNcEnd(i);
      c := i;
      while (c < e) and (Tokens[c].Kind <> tkIndent) do Inc(c);
      if c < e then
        for k := i + 1 to c - 2 do
          if PyNcIs(k, 'as') and (Tokens[k + 1].Kind = tkIdent) and (Tokens[k + 2].Kind in [tkColon, tkComma, tkRParen]) then
          begin
            nm := PyLexTokText(k + 1);
            again := False;
            for j := c + 1 to e - 2 do
              if PyNcIs(j, nm) and (Tokens[j + 1].Kind = tkAssign) and PyNcLineStart(j, lo) then again := True;
            if not again then Continue;
            Str(k, own);
            own := '_pxxwt_' + own;
            PyNcSetName(k + 1, own);
            PyTbInit(b);
            PyTbAdd(b, tkIdent, nm, Tokens[k].Line);
            PyTbAdd(b, tkAssign, '', Tokens[k].Line);
            PyTbAdd(b, tkIdent, own, Tokens[k].Line);
            PyTbAdd(b, tkNewline, '', Tokens[k].Line);
            PyTbInsert(c + 1, b);
          end;
    end;
    Inc(i);
  end;
end;

{ re.RegexFlag: a flag is an int here. `re.RegexFlag.I` is `re.I`. }
procedure PySubRegexFlag(lo: Integer);
var i: Integer;
begin
  if lo < 0 then lo := 0;
  for i := TokCount - 4 downto lo do
    if PyNcIs(i, 're') and (Tokens[i + 1].Kind = tkDot) and PyNcIs(i + 2, 'RegexFlag') and
       ((i = lo) or (Tokens[i - 1].Kind <> tkDot)) then
      if Tokens[i + 3].Kind = tkDot then RemoveTokens(i + 1, 2)
      else
      begin
        RemoveTokens(i + 1, 2);
        PyNcSetName(i, 'int');
      end;
end;

{ `exit(1)`, `quit()`: site's two names, which are sys.exit }
procedure PySubExit(lo: Integer);
var i, at: Integer; b: TPyTokBuf; hit: Boolean; nm: AnsiString;

  function Own(const w: AnsiString): Boolean;
  { does the module bind it, or a `global` in a def? }
  var k: Integer;
  begin
    Result := True;
    for k := lo to TokCount - 2 do
      if PyNcIs(k, w) and (k > lo) then
        if (Tokens[k - 1].Kind in [tkFunction, tkClass]) and (PySubOuter(k - 1, lo) < 0) or
           PyNcIs(k - 1, 'global') or PyNcIs(k - 1, 'as') or
           (Tokens[k + 1].Kind = tkAssign) and PyNcLineStart(k, lo) and (PySubOuter(k, lo) < 0) or
           PyNcIs(PyNcLineOf(k), 'from') then Exit;
    Result := False;
  end;

begin
  if lo < 0 then lo := 0;
  hit := False;
  for i := TokCount - 3 downto lo do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkLParen) and (PyNcIs(i, 'exit') or PyNcIs(i, 'quit')) then
    begin
      if (i > lo) and (Tokens[i - 1].Kind in [tkDot, tkFunction, tkClass]) then Continue;
      nm := PyLexTokText(i);
      if Own(nm) or PySubBoundIn(i, lo, nm) then Continue;
      PyTbInit(b);
      PyTbAdd(b, tkIdent, '_pxxsx', Tokens[i].Line);
      PyTbAdd(b, tkDot, '', Tokens[i].Line);
      PyNcSetName(i, 'exit');
      PyTbInsert(i, b);
      hit := True;
    end;
  if not hit then Exit;
  at := PySubImportSpot(lo);
  PySubSnippet('import sys as _pxxsx' + #10, Tokens[at].Line, b);
  while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
  PySubInsertTop(at, lo, b);
end;

{ `from os import getcwd` and further on `getcwd = lambda: "q"`: a def calls
  what the name holds then. The import gets a hidden name and getcwd is a
  variable from the start. }
procedure PySubImpRebound(lo: Integer);
var i, k, e, j, u: Integer; nm, own: AnsiString; b: TPyTokBuf; stored, called: Boolean;
begin
  if lo < 0 then lo := 0;
  i := lo;
  while i < TokCount - 4 do
  begin
    if not (PyNcIs(i, 'from') and PyNcLineStart(i, lo) and (Tokens[i + 1].Kind = tkIdent) and
            (PySubOuter(i, lo) < 0)) then begin Inc(i); Continue; end;
    e := PySubLineEnd(i);
    k := PySubTop(i, e, tkUses, '');
    if (k < 0) or (Tokens[e].Kind <> tkNewline) then begin i := e; Continue; end;
    Inc(k);
    while k < e do
    begin
      if (Tokens[k].Kind <> tkIdent) or PyNcIs(k, 'as') then begin Inc(k); Continue; end;
      u := k;
      if PyNcIs(k + 1, 'as') then u := k + 2;
      nm := PyLexTokText(u);
      stored := False;
      called := False;
      if (nm <> '') and (nm[1] in ['a'..'z']) then
        for j := e + 1 to TokCount - 2 do
          if PyNcIs(j, nm) and (Tokens[j - 1].Kind <> tkDot) then
            if (Tokens[j + 1].Kind = tkAssign) and PyNcLineStart(j, lo) and (PySubOuter(j, lo) < 0) then stored := True
            else if (Tokens[j + 1].Kind = tkLParen) and (PySubOuter(j, lo) >= 0) then called := True;
      if stored and called then
      begin
        own := '_pxxim_' + nm;
        PyTbInit(b);
        PyTbAdd(b, tkIdent, nm, Tokens[k].Line);
        PyTbAdd(b, tkAssign, '', Tokens[k].Line);
        PyTbAdd(b, tkIdent, own, Tokens[k].Line);
        PyTbAdd(b, tkNewline, '', Tokens[k].Line);
        PyTbInsert(e + 1, b);
        if u > k then PyNcSetName(u, own)
        else
        begin
          PyTbInit(b);
          PyTbAdd(b, tkIdent, 'as', Tokens[k].Line);
          PyTbAdd(b, tkIdent, own, Tokens[k].Line);
          PyTbInsert(k + 1, b);
          u := k + 2;
          e := e + 2;
        end;
      end;
      k := u + 1;
    end;
    i := e;
  end;
end;

{ A module's own `def filter(a, b)`: the parser knows the built-in's name in a
  dozen places, and a def above it called the built-in. So the def and what
  reads it are called _pxxpd_100_filter, and other modules find `filter`.
  A line of the module that runs before the def means the built-in, and so does
  a def above it when the module uses one of those before the def is reached. A
  library module is left alone unless a def above reads the name. }
procedure PySubOwnBuiltins(lo: Integer);
const NAMES = ':abs:aiter:all:anext:any:ascii:bin:bool:breakpoint:bytearray:bytes:callable:chr:compile:' +
              'complex:delattr:dict:dir:divmod:enumerate:eval:exec:filter:float:format:frozenset:getattr:' +
              'globals:hasattr:hash:hex:id:input:int:isinstance:issubclass:iter:len:list:locals:map:max:' +
              'memoryview:min:next:oct:open:ord:pow:print:range:repr:reversed:round:set:setattr:slice:' +
              'sorted:str:sum:tuple:type:vars:zip:';
var i, k, e, z, body: Integer; nm, own: AnsiString; b: TPyTokBuf; early, above: Boolean;

  { the outermost def that token k is in the body of; -1: the module runs it }
  function InDef(k: Integer): Integer;
  var o: Integer;
  begin
    Result := -1;
    o := PyNcLineOf(k);
    if (Tokens[o].Kind = tkFunction) and (o < k) and (Tokens[o + 2].Kind = tkLParen) and (k > PySubClose(o + 2)) then Result := o;
    o := PySubOuter(k, lo);
    while o >= lo do
    begin
      if Tokens[o].Kind = tkFunction then Result := o;
      o := PySubOuter(o, lo);
    end;
  end;

  { does a line that runs before token z name a def or a class from above it? }
  function UsedEarly(z: Integer): Boolean;
  var j, m: Integer; w: AnsiString;
  begin
    Result := True;
    for j := lo to z - 1 do
      if (Tokens[j].Kind in [tkFunction, tkClass]) and (Tokens[j + 1].Kind = tkIdent) and PyNcLineStart(j, lo) and
         (PySubOuter(j, lo) < 0) then
      begin
        w := PyLexTokText(j + 1);
        for m := j + 2 to z - 1 do
          if PyNcIs(m, w) and (Tokens[m - 1].Kind <> tkDot) and (Tokens[m + 1].Kind <> tkAssign) and (InDef(m) < 0) and
             { a parameter is no use }
             not ((Tokens[PyNcLineOf(m)].Kind = tkFunction) and (Tokens[m - 1].Kind <> tkAssign)) then Exit;
      end;
    Result := False;
  end;

  { does the module bind w in [a, z)? The attributes of its classes and the
    locals of its defs are others }
  function Bound(a, z: Integer; const w: AnsiString): Boolean;
  var e, j: Integer;

    function Suite(k: Integer): Boolean;
    begin
      Result := (Tokens[k].Kind in [tkClass, tkFunction]) and PyNcLineStart(k, lo);
    end;

  begin
    Result := False;
    while (a < z) and not Result do
    begin
      if Suite(a) then
      begin
        Result := PyNcIs(a + 1, w);
        e := PyNcEnd(a);
        if e <= a then e := PySubLineEnd(a);
        { `global w` }
        for j := a + 1 to e - 1 do
          if PyNcIs(j, w) and (Tokens[j - 1].Kind in [tkIdent, tkComma]) and not Result then
          begin
            k := j - 1;
            while (Tokens[k].Kind = tkComma) and (Tokens[k - 1].Kind = tkIdent) do k := k - 2;
            Result := PyNcIs(k, 'global') and PyNcLineStart(k, lo);
          end;
        a := e;
      end
      else
      begin
        e := a;
        while (e < z) and not Suite(e) do Inc(e);
        Result := PyNcBinds(a, e, -1, -1, w);
        a := e;
      end;
    end;
  end;

begin
  if lo < 0 then lo := 0;
  i := TokCount - 4;
  while i >= lo do
  begin
    if (Tokens[i].Kind = tkFunction) and (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkLParen) and
       ((i = lo) or (Tokens[i - 1].Kind in [tkNewline, tkDedent, tkSemicolon])) then
    begin
      nm := PyLexTokText(i + 1);
      if (Pos(':' + nm + ':', NAMES) > 0) and (PySubOuter(i, lo) < 0) and (PySubDecorated(i, lo) = i) then
      begin
        body := i;
        e := PyDefBlockEnd(i, body);
        if (e > i) and (Tokens[e].Kind in [tkNewline, tkDedent]) and
           not Bound(lo, i, nm) and not Bound(e + 1, TokCount - 1, nm) then
        begin
          own := '_pxxpd_100_' + nm;
          early := UsedEarly(i);
          above := False;
          if PyLexAppending then
          begin
            if not early then
              for k := lo to i - 1 do
                if PyNcIs(k, nm) and ((k = lo) or not (Tokens[k - 1].Kind in [tkDot, tkFunction, tkClass, tkUses])) and
                   (Tokens[k + 1].Kind <> tkAssign) and not above then
                  above := (InDef(k) >= 0) and not PySubBoundIn(k, lo, nm);
            if not above then
            begin
              Dec(i);
              Continue;
            end;
          end;
          for k := lo to TokCount - 2 do
            if PyNcIs(k, nm) and (k <> i + 1) then
            begin
              if (k > lo) and (Tokens[k - 1].Kind in [tkDot, tkFunction, tkClass, tkUses]) then Continue;
              { a keyword, a parameter }
              if (Tokens[k + 1].Kind = tkAssign) and (k > lo) and (Tokens[k - 1].Kind in [tkLParen, tkComma]) then
              begin
                z := PySubTop(k, TokCount - 1, tkRParen, '');
                if z < PySubLineEnd(k) then Continue;
              end;
              { an attribute that a class body binds }
              if (Tokens[k + 1].Kind in [tkAssign, tkColon]) and PySubInClassBody(k, lo) then Continue;
              if (k > lo) and PySubBoundIn(k, lo, nm) then Continue;
              if k < i then
                if early or (InDef(k) < 0) then Continue;
              PyNcSetName(k, own);
            end;
          PyNcSetName(i + 1, own);
          if PyLexAppending then
          begin
            PyTbInit(b);
            PyTbAdd(b, tkIdent, nm, Tokens[e].Line);
            PyTbAdd(b, tkAssign, '', Tokens[e].Line);
            PyTbAdd(b, tkIdent, own, Tokens[e].Line);
            PyTbAdd(b, tkNewline, '', Tokens[e].Line);
            PyTbInsert(e + 1, b);
          end;
        end;
      end;
    end;
    Dec(i);
  end;
end;

{ `print = partial(print, flush=True)`, `max = lambda ..` in the module, or in a
  def that says `global max`: the parser takes a call of the name for the
  built-in. The variable gets a name of its own; lines of the module that run
  before it is bound mean the built-in, and where a def may run first the
  variable starts as the built-in. `try: range = xrange` raises, as Python 3
  has no xrange. }
procedure PySubVarBuiltins(lo: Integer);
const NAMES = ':all:any:bin:bool:breakpoint:bytearray:bytes:callable:complex:dict:dir:getattr:hasattr:hex:' +
              'isinstance:issubclass:iter:len:list:max:memoryview:min:next:oct:pow:print:repr:reversed:' +
              'sorted:sum:tuple:zip:';
      OLD = ':raw_input:xrange:unicode:basestring:long:unichr:reduce:file:cmp:execfile:intern:reload:';
var i, k, n, first, firstEnd, at: Integer; where: array of Integer; nm, own, done: AnsiString; b: TPyTokBuf; called, start, other: Boolean;

  { the innermost def around token k that has k in its body, or -1 }
  function DefOf(k: Integer): Integer;
  var o: Integer;
  begin
    o := PyNcLineOf(k);
    if (Tokens[o].Kind = tkFunction) and (o < k) and (Tokens[o + 2].Kind = tkLParen) and (k > PySubClose(o + 2)) then begin Result := o; Exit; end;
    Result := PySubOuter(k, lo);
    while (Result >= lo) and (Tokens[Result].Kind <> tkFunction) do Result := PySubOuter(Result, lo);
  end;

  { does the def at d say `global nm`? }
  function Globals(d: Integer): Boolean;
  var j, g: Integer;
  begin
    Result := False;
    if d < lo then Exit;
    for j := d + 3 to PyNcEnd(d) - 1 do
      if PyNcIs(j, nm) and (Tokens[j - 1].Kind in [tkIdent, tkComma]) and not Result then
      begin
        g := j - 1;
        while (Tokens[g].Kind = tkComma) and (Tokens[g - 1].Kind = tkIdent) do g := g - 2;
        Result := PyNcIs(g, 'global') and PyNcLineStart(g, lo);
      end;
  end;

  { is token k the module's variable, as far as names go? }
  function Mine(k: Integer): Boolean;
  var z: Integer;
  begin
    Result := False;
    if (k > lo) and (Tokens[k - 1].Kind in [tkDot, tkFunction, tkClass, tkUses]) then Exit;
    if (Tokens[k + 1].Kind = tkAssign) and (k > lo) and (Tokens[k - 1].Kind in [tkLParen, tkComma]) then
    begin
      z := PySubTop(k, TokCount - 1, tkRParen, '');
      if z < PySubLineEnd(k) then Exit;
    end;
    if (Tokens[k + 1].Kind in [tkAssign, tkColon]) and PySubInClassBody(k, lo) then Exit;
    Result := Globals(DefOf(k)) or not ((k > lo) and PySubBoundIn(k, lo, nm));
  end;

begin
  if lo < 0 then lo := 0;
  done := ':';
  i := lo;
  while i < TokCount - 3 do
  begin
    if not ((Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkAssign) and PyNcLineStart(i, lo)) then begin Inc(i); Continue; end;
    nm := PyLexTokText(i);
    { Python 2's names }
    if (Tokens[i + 2].Kind = tkIdent) and (Tokens[i + 3].Kind = tkNewline) and (Pos(':' + PyLexTokText(i + 2) + ':', OLD) > 0) and
       (Pos(':' + nm + ':', ':input:range:str:chr:open:map:zip:filter:int:') > 0) and (PySubOuter(i, lo) >= lo) and
       (Tokens[PySubOuter(i, lo)].Kind = tkTry) then
    begin
      own := PyLexTokText(i + 2);
      other := False;
      for k := lo to TokCount - 3 do
        if PyNcIs(k, own) and (k <> i + 2) and
           ((Tokens[k + 1].Kind = tkAssign) or (k > lo) and (Tokens[k - 1].Kind in [tkUses, tkFunction, tkClass, tkComma])) then other := True;
      if not other then
      begin
        PySubSnippet('raise NameError("name ''' + own + ''' is not defined")'#10, Tokens[i].Line, b);
        while (b.N > 0) and (b.T[b.N - 1].Kind in [tkNewline, tkEOF]) do Dec(b.N);
        RemoveTokens(i, 3);
        PyTbInsert(i, b);
        i := i + b.N;
        Continue;
      end;
    end;
    if (Pos(':' + nm + ':', NAMES) = 0) or (Pos(':' + nm + ':', done) > 0) or not Mine(i) or
       PySubInClassBody(i, lo) then begin Inc(i); Continue; end;
    done := done + nm + ':';
    first := i;
    firstEnd := PySubLineEnd(i);
    called := False;
    start := (DefOf(i) >= lo) or (PySubOuter(i, lo) >= lo);
    other := False;
    for k := lo to TokCount - 3 do
      if PyNcIs(k, nm) then
      begin
        if (k > lo) and (Tokens[k - 1].Kind in [tkFunction, tkClass, tkUses]) or PyNcIs(k - 1, 'as') and (k > lo) or
           (k > lo) and PySubIsFor(k - 1) and PyNcLineStart(k - 1, lo) then other := other or (PySubOuter(k, lo) < lo);
        if Mine(k) then
          if DefOf(k) >= lo then
          begin
            if Tokens[k + 1].Kind = tkLParen then called := True;
            if k < first then start := True;
          end
          else if (k > firstEnd) and (Tokens[k + 1].Kind = tkLParen) then called := True;
      end;
    if other or not called then begin Inc(i); Continue; end;
    own := '_pxxpv_' + nm;
    n := 0;
    for k := lo to TokCount - 3 do
      if PyNcIs(k, nm) and Mine(k) then
        if (DefOf(k) >= lo) or (k = first) or (k >= firstEnd) or
           (Tokens[k + 1].Kind = tkAssign) and PyNcLineStart(k, lo) then
        begin
          { all of them first: a renamed `global max` says no more what a def means }
          if n > High(where) then SetLength(where, n * 2 + 32);
          where[n] := k;
          Inc(n);
        end;
    for k := 0 to n - 1 do PyNcSetName(where[k], own);
    if start then
    begin
      at := PySubTopLine(lo);
      PySubSnippet(own + ' = ' + nm + #10, Tokens[at].Line, b);
      while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
      PySubInsertTop(at, lo, b);
      i := i + b.N;
    end;
    Inc(i);
  end;
end;

{ `from enum import Enum` and further on a `class Enum:` of the program's own:
  the lines before that class mean the imported one, which gets a hidden name. }
procedure PySubImpClass(lo: Integer);
var i, k, e, j, u, c, m, o: Integer; nm, own: AnsiString; b: TPyTokBuf; inDef: Boolean;
begin
  if lo < 0 then lo := 0;
  i := lo;
  while i < TokCount - 4 do
  begin
    if not (PyNcIs(i, 'from') and PyNcLineStart(i, lo) and (Tokens[i + 1].Kind = tkIdent) and
            (PySubOuter(i, lo) < 0)) then begin Inc(i); Continue; end;
    e := PySubLineEnd(i);
    k := PySubTop(i, e, tkUses, '');
    if (k < 0) or (Tokens[e].Kind <> tkNewline) then begin i := e; Continue; end;
    Inc(k);
    while k < e do
    begin
      if (Tokens[k].Kind <> tkIdent) or PyNcIs(k, 'as') then begin Inc(k); Continue; end;
      u := k;
      if PyNcIs(k + 1, 'as') then u := k + 2;
      nm := PyLexTokText(u);
      c := -1;
      for j := e + 1 to TokCount - 3 do
        if (c < 0) and (Tokens[j].Kind = tkClass) and PyNcIs(j + 1, nm) and (PySubOuter(j, lo) < 0) then c := j;
      if c >= 0 then
      begin
        own := '_pxxic_' + nm;
        m := e + 1;
        while m <= c + 1 do
        begin
          { the class's own bases may name the imported one }
          if (m = c + 1) and (Tokens[c + 2].Kind = tkLParen) then
          begin
            for j := c + 3 to PySubClose(c + 2) - 1 do
              if PyNcIs(j, nm) and (Tokens[j - 1].Kind <> tkDot) then PyNcSetName(j, own);
          end
          else if (m < c) and PyNcIs(m, nm) and not (Tokens[m - 1].Kind in [tkDot, tkFunction, tkClass]) and
                  not PySubBoundIn(m, lo, nm) then
          begin
            inDef := False;
            o := PySubOuter(m, lo);
            while o >= lo do
            begin
              if Tokens[o].Kind = tkFunction then inDef := True;
              o := PySubOuter(o, lo);
            end;
            if not inDef then PyNcSetName(m, own);
          end;
          Inc(m);
        end;
        if u > k then PyNcSetName(u, own)
        else
        begin
          PyTbInit(b);
          PyTbAdd(b, tkIdent, 'as', Tokens[k].Line);
          PyTbAdd(b, tkIdent, own, Tokens[k].Line);
          PyTbInsert(k + 1, b);
          u := k + 2;
          e := e + 2;
        end;
      end;
      k := u + 1;
    end;
    i := e;
  end;
end;

{ `from collections import Counter as X` and `class My(X)`: the base says which
  collection it is, by the module's own name for it (PySubCollBases). }
procedure PySubCollAliasBases(lo: Integer);
var i, k, e, j, z: Integer; nm, own: AnsiString;
begin
  if lo < 0 then lo := 0;
  for i := lo to TokCount - 6 do
    if PyNcIs(i, 'from') and PyNcIs(i + 1, 'collections') and (Tokens[i + 2].Kind = tkUses) then
    begin
      e := PySubLineEnd(i);
      for k := i + 3 to e - 2 do
        if (Tokens[k].Kind = tkIdent) and PyNcIs(k + 1, 'as') and (Tokens[k + 2].Kind = tkIdent) and
           (Pos(':' + PyLexTokText(k) + ':', ':Counter:OrderedDict:deque:defaultdict:') > 0) then
        begin
          nm := PyLexTokText(k);
          own := PyLexTokText(k + 2);
          for j := e to TokCount - 5 do
            if (Tokens[j].Kind = tkClass) and (Tokens[j + 1].Kind = tkIdent) and (Tokens[j + 2].Kind = tkLParen) then
              for z := j + 3 to PySubClose(j + 2) - 1 do
                if PyNcIs(z, own) and (Tokens[z - 1].Kind in [tkLParen, tkComma]) and
                   (Tokens[z + 1].Kind in [tkRParen, tkComma]) then PyNcSetName(z, nm);
        end;
    end;
end;

{ `from collections import namedtuple as _nt`: these are known to the parser by
  their own names, their keywords and base-class use included. }
procedure PySubCollNames(lo: Integer);
var i, k, j, q: Integer; nm, own, names: AnsiString; ok: Boolean;
begin
  if lo < 0 then lo := 0;
  i := lo;
  while i < TokCount - 6 do
  begin
    names := '';
    if PyNcIs(i, 'from') and (Tokens[i + 2].Kind = tkUses) then
      if PyNcIs(i + 1, 'collections') then names := ':Counter:OrderedDict:deque:defaultdict:namedtuple:ChainMap:'
      else if PyNcIs(i + 1, 'typing') then names := ':NamedTuple:TypedDict:Protocol:Generic:'
      else if PyNcIs(i + 1, 'enum') then names := ':Enum:IntEnum:StrEnum:Flag:IntFlag:auto:unique:'
      else if PyNcIs(i + 1, 'abc') then names := ':ABC:ABCMeta:abstractmethod:';
    if names <> '' then
      if PySubTopLevelLine(i, lo) then
      begin
        k := i + 3;
        while k < PySubLineEnd(i) - 2 do
        begin
          if (Tokens[k].Kind = tkIdent) and PyNcIs(k + 1, 'as') and (Tokens[k + 2].Kind = tkIdent) and
             (Pos(':' + PyLexTokText(k) + ':', names) > 0) then
          begin
            nm := PyLexTokText(k);
            own := PyLexTokText(k + 2);
            ok := nm <> own;
            { neither name means anything else in the file }
            for j := lo to TokCount - 2 do
              if ok and (j <> k) and (j <> k + 2) then
                if PyNcIs(j, nm) then
                begin
                  if j = lo then ok := False else ok := Tokens[j - 1].Kind = tkDot;
                end
                else if PyNcIs(j, own) and (j > lo) then
                begin
                  q := j - 1;
                  if Tokens[q].Kind in [tkDot, tkFunction, tkClass, tkFor] then ok := False
                  else if (Tokens[j + 1].Kind in [tkAssign, tkColon]) and (Tokens[q].Kind in [tkNewline, tkIndent, tkDedent, tkLParen, tkComma]) then ok := False
                  else if PyNcIs(q, 'as') then ok := False;
                end;
            if ok then
            begin
              for j := lo to TokCount - 2 do
                if PyNcIs(j, own) then PyNcSetName(j, nm);
              RemoveTokens(k + 1, 2);
            end;
          end;
          Inc(k);
        end;
      end;
    Inc(i);
  end;
end;

{ `parent = super()` and then `parent.m()`: super is a form of the parser, not a
  value, so the name is written out where it is read. }
procedure PySubSuperNames(lo: Integer);
var i, k, c, d, e, n: Integer; nm: AnsiString; ok: Boolean; b: TPyTokBuf;
begin
  if lo < 0 then lo := 0;
  for i := TokCount - 6 downto lo + 1 do
    if PyNcIs(i + 2, 'super') and (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkAssign) and
       (Tokens[i + 3].Kind = tkLParen) and PyNcLineStart(i, lo) then
    begin
      c := PySubClose(i + 3);
      d := PySubDefOf(i, lo);
      if (d < 0) or not (Tokens[c + 1].Kind in [tkNewline, tkSemicolon]) then Continue;
      nm := PyLexTokText(i);
      e := PyNcEnd(d);
      ok := True;
      n := 0;
      for k := d + 2 to e - 1 do
        if ok and (k <> i) and PyNcIs(k, nm) and (Tokens[k - 1].Kind <> tkDot) then
        begin
          ok := (k > c) and (Tokens[k + 1].Kind = tkDot) and (PySubDefOf(k, lo) = d) and (Tokens[k - 1].Kind <> tkFor);
          Inc(n);
        end;
      if not ok or (n = 0) then Continue;
      for k := e - 1 downto c + 1 do
        if PyNcIs(k, nm) and (Tokens[k - 1].Kind <> tkDot) then
        begin
          PyTbInit(b);
          for n := i + 2 to c do PyTbTok(b, Tokens[n]);
          for n := 0 to b.N - 1 do b.T[n].Line := Tokens[k].Line;
          RemoveTokens(k, 1);
          PyTbInsert(k, b);
        end;
      RemoveTokens(i + 1, c - i);
      PyNcSetName(i, 'pass');
    end;
end;

{ `ast` with more than literal_eval is lib/rtl/mimic_ast.py; lib/rtl/ast.pas
  has that one alone, and is small. }
procedure PySubAstModule(lo: Integer);
var i, k, e: Integer; nm: AnsiString; full: Boolean; b: TPyTokBuf;
begin
  if lo < 0 then lo := 0;
  for i := TokCount - 3 downto lo do
  begin
    if PyNcIs(i, 'from') and PyNcIs(i + 1, 'ast') and (Tokens[i + 2].Kind = tkUses) and PyNcLineStart(i, lo) then
    begin
      full := False;
      for k := i + 3 to PySubLineEnd(i) - 1 do
        if Tokens[k].Kind = tkStar then full := True
        else if (Tokens[k].Kind = tkIdent) and (Tokens[k - 1].Kind in [tkUses, tkComma, tkLParen]) and
                not PyNcIs(k, 'literal_eval') then full := True;
      if full and not (PySubFindModule('ast', 0) and PyMvOwn) then PyNcSetName(i + 1, 'mimic_ast');
      Continue;
    end;
    if (Tokens[i].Kind <> tkUses) or not PyNcLineStart(i, lo) then Continue;
    e := PySubLineEnd(i);
    for k := i + 1 to e - 1 do
      if PyNcIs(k, 'ast') and (Tokens[k - 1].Kind in [tkUses, tkComma]) and (Tokens[k + 1].Kind <> tkDot) then
      begin
        nm := 'ast';
        if PyNcIs(k + 1, 'as') then nm := PyLexTokText(k + 2);
        full := False;
        for e := lo to TokCount - 3 do
          if PyNcIs(e, nm) and ((e < i) or (e > k + 2)) then
            if Tokens[e - 1].Kind <> tkDot then
              if (Tokens[e + 1].Kind <> tkDot) or not PyNcIs(e + 2, 'literal_eval') then full := True;
        if not full or (PySubFindModule('ast', 0) and PyMvOwn) then Break;
        PyNcSetName(k, 'mimic_ast');
        if nm = 'ast' then
          if not PyNcIs(k + 1, 'as') then
          begin
            PyTbInit(b);
            PyTbAdd(b, tkIdent, 'as', Tokens[k].Line);
            PyTbAdd(b, tkIdent, 'ast', Tokens[k].Line);
            PyTbInsert(k + 1, b);
          end;
        Break;
      end;
  end;
end;

{ `@warnings.deprecated("..")`: the def warns first thing; a class, in its
  __init__. The text is `__deprecated__` of both. }
procedure PySubDeprecated(lo: Integer);
var i, k, c, d, e, body, at, first: Integer; hit, wanted: Boolean; b, args: TPyTokBuf; nm: AnsiString;

  procedure Call;
  var j: Integer;
  begin
    PyTbAdd(b, tkIdent, '_pxxdepr', Tokens[c].Line);
    PyTbAdd(b, tkLParen, '', Tokens[c].Line);
    for j := 0 to args.N - 1 do PyTbTok(b, args.T[j]);
    PyTbAdd(b, tkRParen, '', Tokens[c].Line);
    PyTbAdd(b, tkNewline, '', Tokens[c].Line);
  end;

  { `__deprecated__ = "text"`, of nm when it has one }
  procedure Text(const nm: AnsiString);
  var j, d: Integer;
  begin
    if nm <> '' then
    begin
      PyTbAdd(b, tkIdent, nm, Tokens[c].Line);
      PyTbAdd(b, tkDot, '', Tokens[c].Line);
    end;
    PyTbAdd(b, tkIdent, '__deprecated__', Tokens[c].Line);
    PyTbAdd(b, tkAssign, '', Tokens[c].Line);
    d := 0;
    j := 0;
    while j < args.N do
    begin
      if (d = 0) and (args.T[j].Kind = tkComma) then Break;
      if args.T[j].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
      else if args.T[j].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d);
      PyTbTok(b, args.T[j]);
      Inc(j);
    end;
    PyTbAdd(b, tkNewline, '', Tokens[c].Line);
  end;

begin
  if lo < 0 then lo := 0;
  hit := False;
  wanted := False;
  for i := lo to TokCount - 1 do
    if (Tokens[i].SLen = 14) and (Tokens[i].Kind in [tkIdent, tkString]) then
      if PyLexTokText(i) = '__deprecated__' then wanted := True;
  for i := TokCount - 6 downto lo do
  begin
    if (Tokens[i].Kind <> tkAt) or not PyNcLineStart(i, lo) then Continue;
    k := i + 1;
    if PyNcIs(k, 'warnings') and (Tokens[k + 1].Kind = tkDot) then k := k + 2;
    if not PyNcIs(k, 'deprecated') or (Tokens[k + 1].Kind <> tkLParen) then Continue;
    if (k = i + 1) and not PyLexDeprecatedIs(i) then Continue;
    e := PySubClose(k + 1);
    if Tokens[e + 1].Kind <> tkNewline then Continue;
    PyTbInit(args);
    first := k + 2;
    for d := first to e - 1 do PyTbTok(args, Tokens[d]);
    { what it decorates, below other decorators }
    c := e + 2;
    while Tokens[c].Kind = tkAt do c := PySubLineEnd(c) + 1;
    if not (Tokens[c].Kind in [tkFunction, tkClass]) then Continue;
    hit := True;
    nm := PyLexTokText(c + 1);
    body := PySubBody(c);
    d := PyNcEnd(c);
    PyTbInit(b);
    if Tokens[c].Kind = tkFunction then
    begin
      if wanted and not PySubInClassBody(c, lo) then
      begin
        Text(nm);
        PyTbInsert(d, b);
        PyTbInit(b);
      end;
      Call;
      PyTbInsert(body, b);
    end
    else
    begin
      at := -1;
      for k := body to d - 1 do
        if (Tokens[k].Kind = tkFunction) and PyNcIs(k + 1, '__init__') then
          if PySubOuter(k, lo) = c then at := k;
      if at >= 0 then
      begin
        Call;
        PyTbInsert(PySubBody(at), b);
        PyTbInit(b);
      end
      else
      begin
        PyTbAdd(b, tkFunction, '', Tokens[c].Line);
        PyTbAdd(b, tkIdent, '__init__', Tokens[c].Line);
        PyTbAdd(b, tkLParen, '', Tokens[c].Line);
        PyTbAdd(b, tkIdent, 'self', Tokens[c].Line);
        if Tokens[c + 2].Kind = tkLParen then
        begin
          PyTbAdd(b, tkComma, '', Tokens[c].Line);
          PyTbAdd(b, tkStar, '', Tokens[c].Line);
          PyTbAdd(b, tkIdent, 'a', Tokens[c].Line);
          PyTbAdd(b, tkComma, '', Tokens[c].Line);
          PyTbAdd(b, tkStar, '', Tokens[c].Line);
          PyTbAdd(b, tkStar, '', Tokens[c].Line);
          PyTbAdd(b, tkIdent, 'k', Tokens[c].Line);
        end;
        PyTbAdd(b, tkRParen, '', Tokens[c].Line);
        PyTbAdd(b, tkColon, '', Tokens[c].Line);
        PyTbAdd(b, tkNewline, '', Tokens[c].Line);
        PyTbAdd(b, tkIndent, '', Tokens[c].Line);
        Call;
        if Tokens[c + 2].Kind = tkLParen then
        begin
          PySubSnippet('super().__init__(*a, **k)' + #10, Tokens[c].Line, args);
          while args.T[args.N - 1].Kind = tkEOF do Dec(args.N);
          PyTbCat(b, args);
          PyTbInit(args);
          for d := first to e - 1 do PyTbTok(args, Tokens[d]);
        end;
        PyTbAdd(b, tkDedent, '', Tokens[c].Line);
      end;
      if wanted then Text('');
      if b.N > 0 then PyTbInsert(body, b);
    end;
    RemoveTokens(i, e - i + 2);
  end;
  if not hit then Exit;
  k := PySubImportSpot(lo);
  PySubSnippet('from warnings import _deprecated_use as _pxxdepr' + #10, Tokens[k].Line, b);
  PySubInsertTop(k, lo, b);
end;

{ `a = b = name` in a class body, `name` a property without a setter: the
  getter once more under each name. }
procedure PySubPropAliases(lo: Integer);
var i, k, p, e, z, h, line: Integer; nm: AnsiString; ok: Boolean; b: TPyTokBuf;
begin
  if lo < 0 then lo := 0;
  for i := TokCount - 4 downto lo do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkAssign) and (Tokens[i + 2].Kind = tkIdent) and
       PyNcLineStart(i, lo) then
    begin
      e := i;
      while (Tokens[e].Kind = tkIdent) and (Tokens[e + 1].Kind = tkAssign) do e := e + 2;
      if (Tokens[e].Kind <> tkIdent) or (Tokens[e + 1].Kind <> tkNewline) then Continue;
      if not PySubInClassBody(i, lo) then Continue;
      nm := PyLexTokText(e);
      { the def above it, in the same body }
      p := -1;
      ok := True;
      for k := PySubOuter(i, lo) + 3 to TokCount - 4 do
        if (Tokens[k].Kind = tkFunction) and PyNcIs(k + 1, nm) then
          if PySubOuter(k, lo) = PySubOuter(i, lo) then
          begin
            if (p >= 0) or (k > i) then ok := False;
            p := k;
          end;
      if not ok or (p < 0) then Continue;
      h := PySubDecorated(p, lo);
      if (h <> p - 3) or not PyNcIs(h + 1, 'property') then Continue;
      z := PyNcEnd(p);
      if (z < 0) or (z > i) then Continue;
      line := Tokens[i].Line;
      PyTbInit(b);
      k := i;
      while k < e do
      begin
        for p := h to z - 1 do
          if p = h + 4 then PyTbTok(b, Tokens[k]) else PyTbTok(b, Tokens[p]);
        k := k + 2;
      end;
      RemoveTokens(i, e - i + 2);
      PyTbInsert(i, b);
    end;
end;

{ `utc = tz.utc = tz._create(0)`, `x = T.cc = 5`: a chain with an attribute of a
  class in it. The statements it is short for, from left to right. }
procedure PySubClassChains(lo: Integer);
var i, k, e, d, n, st, last, a: Integer; hit: Boolean; tmp: AnsiString; b: TPyTokBuf;
begin
  if lo < 0 then lo := 0;
  for i := TokCount - 6 downto lo do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind in [tkDot, tkAssign]) and PyNcLineStart(i, lo) then
    begin
      e := i;
      d := 0;
      n := 0;
      last := -1;
      st := i;
      hit := False;
      while (e < TokCount - 1) and not (Tokens[e].Kind in [tkNewline, tkSemicolon]) do
      begin
        if Tokens[e].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
        else if Tokens[e].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
        else if (d = 0) and (Tokens[e].Kind = tkAssign) then
        begin
          Inc(n);
          if (e > st + 2) and (Tokens[st].Kind = tkIdent) and (Tokens[st + 1].Kind = tkDot) then
            if PySubClassNamed(lo, PyLexTokText(st)) then hit := True;
          st := e + 1;
          last := e;
        end;
        Inc(e);
      end;
      if not hit or (n < 2) then Continue;
      PyTbInit(b);
      tmp := '';
      if e > last + 2 then
      begin
        tmp := '_pxxch' + AIntToStr(i);
        PyTbAdd(b, tkIdent, tmp, Tokens[i].Line);
        for k := last to e - 1 do PyTbTok(b, Tokens[k]);
        PyTbAdd(b, tkSemicolon, '', Tokens[i].Line);
      end;
      d := 0;
      a := 0;
      for k := i to last do
      begin
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
        else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d);
        PyTbTok(b, Tokens[k]);
        if (d = 0) and (Tokens[k].Kind = tkAssign) then
        begin
          if tmp <> '' then PyTbAdd(b, tkIdent, tmp, Tokens[k].Line) else PyTbTok(b, Tokens[last + 1]);
          Inc(a);
          if a < n then PyTbAdd(b, tkSemicolon, '', Tokens[k].Line);
        end;
      end;
      RemoveTokens(i, e - i);
      PyTbInsert(i, b);
    end;
end;

{ `del register, helper` at the end of a module: a def or a class that nothing
  mentions afterwards is gone either way. }
procedure PySubDelDefs(lo: Integer);
var i, k, j, e: Integer; nm: AnsiString; own: Boolean;
begin
  if lo < 0 then lo := 0;
  for i := TokCount - 3 downto lo + 1 do
    if PyNcIs(i, 'del') and (Tokens[i + 1].Kind = tkIdent) and PyNcLineStart(i, lo) then
    begin
      if not PySubTopLevelLine(i, lo) then Continue;
      e := i + 1;
      while (Tokens[e].Kind = tkIdent) and (Tokens[e + 1].Kind = tkComma) do e := e + 2;
      if (Tokens[e].Kind <> tkIdent) or not (Tokens[e + 1].Kind in [tkNewline, tkSemicolon]) then Continue;
      k := e;
      while k > i do
      begin
        nm := PyLexTokText(k);
        own := False;
        for j := lo + 1 to i - 1 do
          if PyNcIs(j, nm) and (Tokens[j - 1].Kind in [tkFunction, tkClass]) then own := True;
        if own then
          for j := e + 1 to TokCount - 2 do
            if PyNcIs(j, nm) and (Tokens[j - 1].Kind <> tkDot) then own := False
            else if (Tokens[j].Kind = tkString) and (PyLexTokText(j) = nm) then own := False;  { "A" in globals() }
        if own then
        begin
          if e = i + 1 then
          begin
            RemoveTokens(k, 1);
            PyNcSetName(i, 'pass');
          end
          else if k > i + 1 then RemoveTokens(k - 1, 2)
          else RemoveTokens(k, 2);
          e := e - 2;
        end;
        k := k - 2;
      end;
    end;
end;


{ `class A():` has no base }
procedure PySubNoBases(lo: Integer);
var i: Integer;
begin
  i := lo;
  if i < 0 then i := 0;
  while i < TokCount - 4 do
  begin
    if (Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkLParen) and
       (Tokens[i + 3].Kind = tkRParen) and (Tokens[i + 4].Kind = tkColon) then RemoveTokens(i + 2, 2);
    Inc(i);
  end;
end;

{ `Callable[Concatenate[T, P], R]` says no more than `Callable[..., R]` here }
procedure PySubConcatenate(lo: Integer);
var i, a: Integer; b: TPyTokBuf;
begin
  i := lo + 1;
  while i < TokCount - 4 do
  begin
    if PyNcIs(i, 'Concatenate') and (Tokens[i + 1].Kind = tkLBrack) then
    begin
      a := i;
      if (a > lo + 2) and (Tokens[a - 1].Kind = tkDot) then a := a - 2;
      if Tokens[a - 1].Kind = tkLBrack then
      begin
        PyTbInit(b);
        PyTbAdd(b, tkDot, '.', Tokens[i].Line);
        PyTbAdd(b, tkDot, '.', Tokens[i].Line);
        PyTbAdd(b, tkDot, '.', Tokens[i].Line);
        RemoveTokens(a, PySubClose(i + 1) + 1 - a);
        PyTbInsert(a, b);
      end;
    end;
    Inc(i);
  end;
end;

{ `Exception.__str__(self)` in a class whose bases are exceptions of Python's own
  is super()'s; `array.array.tobytes` as a value is a lambda that calls it. }
procedure PySubBaseCalls(lo: Integer);
var i, c, k, e: Integer; w: AnsiString; ok: Boolean; b: TPyTokBuf;

  function OwnExc(k: Integer): Boolean;
  var w: AnsiString; j: Integer;
  begin
    w := PyLexTokText(k);
    Result := (Copy(w, Length(w) - 4, 5) = 'Error') or (w = 'Exception') or (Copy(w, Length(w) - 6, 7) = 'Warning');
    for j := lo + 1 to TokCount - 2 do
      if Result and PyNcIs(j, w) then
        if (Tokens[j - 1].Kind in [tkClass, tkUses, tkDot]) or (Tokens[j + 1].Kind = tkAssign) or PyNcIs(j - 1, 'as') then
          Result := False;
  end;

begin
  i := lo + 1;
  while i < TokCount - 6 do
  begin
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkDot) and (Tokens[i - 1].Kind <> tkDot) then
    begin
      if (PyNcIs(i + 2, '__str__') or PyNcIs(i + 2, '__repr__')) and (Tokens[i + 3].Kind = tkLParen) and
         (Tokens[i + 4].Kind = tkIdent) and (Tokens[i + 5].Kind = tkRParen) and OwnExc(i) then
      begin
        c := PySubDefOf(i, lo);
        ok := False;
        if c >= 0 then ok := PyNcIs(c + 3, PyLexTokText(i + 4));
        if ok then
        begin
          c := PySubOuter(c, lo);
          ok := c >= 0;
          if ok then ok := (Tokens[c].Kind = tkClass) and (Tokens[c + 2].Kind = tkLParen);
        end;
        if ok then
          for k := c + 3 to PySubClose(c + 2) - 1 do
            if Tokens[k].Kind <> tkComma then
              if Tokens[k].Kind <> tkIdent then ok := False else if not OwnExc(k) then ok := False;
        if ok then
        begin
          PyNcSetName(i, 'super');
          PyTbInit(b);
          PyTbAdd(b, tkLParen, '(', Tokens[i].Line);
          PyTbAdd(b, tkRParen, ')', Tokens[i].Line);
          RemoveTokens(i + 4, 1);
          PyTbInsert(i + 1, b);
        end;
      end
      else if PyNcIs(i, 'array') and PyNcIs(i + 2, 'array') and (Tokens[i + 3].Kind = tkDot) and
              (Tokens[i + 4].Kind = tkIdent) and (Tokens[i + 5].Kind <> tkLParen) then
      begin
        w := PyLexTokText(i + 4);
        if (w = 'tobytes') or (w = 'tolist') or (w = 'byteswap') or (w = 'reverse') then
          PySubSnippet('(lambda a: a.' + w + '())' + #10, Tokens[i].Line, b)
        else
          PySubSnippet('(lambda a, b: a.' + w + '(b))' + #10, Tokens[i].Line, b);
        while b.T[b.N - 1].Kind in [tkNewline, tkEOF] do Dec(b.N);
        RemoveTokens(i, 5);
        PyTbInsert(i, b);
      end;
    end
    { `d.get(k, lambda x, y: 0)` }
    else if (Tokens[i].Kind = tkDot) and (Tokens[i + 2].Kind = tkLParen) and
            (PyNcIs(i + 1, 'get') or PyNcIs(i + 1, 'pop') or PyNcIs(i + 1, 'setdefault')) then
    begin
      e := PySubClose(i + 2);
      c := PySubTop(i + 3, e, tkComma, '') + 1;
      if c > 0 then
        if PyNcIs(c, 'lambda') and (Tokens[c + 1].Kind <> tkColon) then
        begin
          PyTbInit(b);
          PyTbAdd(b, tkRParen, ')', Tokens[c].Line);
          PyTbInsert(e, b);
          PyTbInit(b);
          PyTbAdd(b, tkLParen, '(', Tokens[c].Line);
          PyTbInsert(c, b);
        end;
    end;
    Inc(i);
  end;
end;

{ `namedtuple("R", FIELDS)` with `FIELDS = ["a", "b"]` in this file, or in the
  module it is imported from: the names are written out. p is the '('. }
procedure PySubSpellNames(p, lo: Integer);
var i, k, n, q, z: Integer; m, nm, w, src: AnsiString; b: TPyTokBuf;

  { the text of `nm = [..]` at the top of t, '' }
  function Listed(const t: AnsiString): AnsiString;
  var a, e: Integer; c: AnsiChar;
  begin
    Result := '';
    a := Pos(#10 + nm + ' = ', #10 + t);
    if a = 0 then Exit;
    a := a + Length(nm) + 3;
    if (a > Length(t)) or not (t[a] in ['[', '(']) then Exit;
    if t[a] = '[' then c := ']' else c := ')';
    e := a + 1;
    while (e < Length(t)) and (t[e] in ['a'..'z', 'A'..'Z', '0'..'9', '_', '"', '''', ',', ' ', #9, #10, #13]) do Inc(e);
    if t[e] = c then Result := Copy(t, a, e - a + 1);
  end;

begin
  if (Tokens[p + 1].Kind <> tkString) or (Tokens[p + 2].Kind <> tkComma) then Exit;
  i := p + 3;
  if PyNcIs(i, 'field_names') and (Tokens[i + 1].Kind = tkAssign) then i := i + 2;
  if Tokens[i].Kind <> tkIdent then Exit;
  nm := PyLexTokText(i);
  m := '';
  z := i + 1;
  if (Tokens[z].Kind = tkDot) and (Tokens[z + 1].Kind = tkIdent) then
  begin
    m := nm;
    nm := PyLexTokText(z + 1);
    z := z + 2;
  end;
  if not (Tokens[z].Kind in [tkComma, tkRParen]) then Exit;
  src := '';
  n := 0;
  k := lo;
  if k < 0 then k := 0;
  while k < p do
  begin
    if m = '' then
      if PyNcIs(k, nm) and (Tokens[k + 1].Kind = tkAssign) and PyNcLineStart(k, lo) then
      begin
        Inc(n);
        src := '';
        if (PySubOuter(k, lo) < 0) and (Tokens[k + 2].Kind in [tkLBrack, tkLParen]) then
        begin
          PyTbInit(b);
          for q := k + 2 to PySubClose(k + 2) do
          begin
            if (q > k + 2) and (q < PySubClose(k + 2)) and not (Tokens[q].Kind in [tkString, tkComma, tkNewline]) then Exit;
            if Tokens[q].Kind <> tkNewline then PyTbTok(b, Tokens[q]);
          end;
          if (b.N > 3) or (Tokens[k + 2].Kind = tkLBrack) then src := '*';
        end;
      end;
    if (PyNcIs(k, 'from') or (Tokens[k].Kind = tkUses)) and PyNcLineStart(k, lo) and (src = '') then
    begin
      w := '';
      n := 0;
      q := k + 1;
      while Tokens[q].Kind = tkDot do begin Inc(n); Inc(q); end;
      while Tokens[q].Kind in [tkIdent, tkDot] do
      begin
        if Tokens[q].Kind = tkDot then w := w + '/'
        else if (Tokens[q - 1].Kind = tkIdent) and (q > k + 1) and not PyNcIs(q - 1, 'from') then Break
        else w := w + PyLexTokText(q);
        Inc(q);
      end;
      if Tokens[k].Kind = tkUses then
      begin
        if (m <> '') and (w = m) and PySubFindModule(w, 0) then src := Listed(PyMvText);
      end
      else if Tokens[q].Kind = tkUses then
        while not (Tokens[q].Kind in [tkNewline, tkEOF, tkSemicolon]) and (src = '') do
        begin
          if (m = '') and PyNcIs(q, nm) then
          begin
            if PySubFindModule(w, n) then src := Listed(PyMvText);
          end
          else if (m <> '') and PyNcIs(q, m) then
          begin
            if w = '' then begin if PySubFindModule(m, n) then src := Listed(PyMvText); end
            else if PySubFindModule(w + '/' + m, n) then src := Listed(PyMvText);
          end;
          Inc(q);
        end;
      if src = '' then n := 0;
    end;
    Inc(k);
  end;
  if (src = '') or (src = '*') and (n <> 1) then Exit;
  if src <> '*' then
  begin
    PySubSnippet(src + #10, Tokens[i].Line, b);
    while b.T[b.N - 1].Kind in [tkNewline, tkEOF] do Dec(b.N);
    n := 0;
    for q := 0 to b.N - 1 do
      if b.T[q].Kind <> tkNewline then begin b.T[n] := b.T[q]; Inc(n); end;
    b.N := n;
  end;
  for q := 0 to b.N - 1 do b.T[q].Line := Tokens[i].Line;
  RemoveTokens(i, z - i);
  PyTbInsert(i, b);
end;

{ `global f` and then `def f` in a def; and a def in an `if` or `try` of the module
  whose name is assigned as well, `try: f = bytearray` / `except NameError: def
  f(..)`: the def gets another name, and the module's f is assigned from it. }
procedure PySubGlobalDefs(lo: Integer);
var i, d, k: Integer; nm, w: AnsiString; b: TPyTokBuf; hit: Boolean;
begin
  i := TokCount - 5;
  while i > lo + 1 do
  begin
    Dec(i);
    if (i > 0) and (Tokens[i].Kind = tkFunction) and (Tokens[i + 1].Kind = tkIdent) then
      if (PyNcEnd(i) > 0) and PyNcLineStart(i, lo) then
      begin
        nm := PyLexTokText(i + 1);
        d := PySubOuter(i, lo);
        if d < 0 then Continue;
        if Tokens[d].Kind = tkClass then Continue;
        d := PySubDecorated(i, lo);
        if d > lo then d := PySubDefOf(d - 1, lo);
        { the token in front may be the indent of the block, of the def that owns it }
        if d = i then d := -1;
        if d >= 0 then hit := PySubSaysGlobal(d, nm, lo)
        else
        begin
          hit := False;
          if not PySubInClassBody(i, lo) then
            for k := lo + 1 to TokCount - 3 do
              if PyNcIs(k, nm) and (Tokens[k + 1].Kind = tkAssign) then
                if PyNcLineStart(k, lo) and (PySubDefOf(k, lo) < 0) and not PySubInClassBody(k, lo) then hit := True;
        end;
        if not hit then Continue;
        w := PyNcAltName(nm);
        PyNcSetName(i + 1, w);
        PySubSnippet(nm + ' = ' + w + #10, Tokens[i].Line, b);
        while b.T[b.N - 1].Kind = tkEOF do Dec(b.N);
        PyTbInsert(PyNcEnd(i), b);
      end;
  end;
end;

{ Is k in the second argument of an isinstance or issubclass call? }
function PySubInIsinstance(k, lo: Integer): Boolean;
var d: Integer;
begin
  Result := False;
  d := 0;
  while k > lo + 1 do
  begin
    Dec(k);
    if Tokens[k].Kind in [tkNewline, tkIndent, tkDedent] then Exit;
    if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(d)
    else if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then
      if d > 0 then Dec(d)
      else if PyNcIs(k - 1, 'isinstance') or PyNcIs(k - 1, 'issubclass') then begin Result := True; Exit; end
      else if Tokens[k - 1].Kind <> tkComma then Exit;
  end;
end;

{ `zip` as a value, `{zip: 1}[op]`: one function of the file, so that it is
  itself wherever it is compared. }
procedure PySubZipValues(lo: Integer);
var i, d: Integer; n: Integer; b: TPyTokBuf;
begin
  n := 0;
  for i := lo + 1 to TokCount - 2 do
    if PyNcIs(i, 'zip') then
    begin
      if (Tokens[i - 1].Kind in [tkFunction, tkClass, tkUses, tkFor]) or PyNcIs(i - 1, 'for') or PyNcIs(i - 1, 'as') or
         (Tokens[i + 1].Kind = tkAssign) and PyNcLineStart(i, lo) then Exit;
      if (Tokens[i - 1].Kind in [tkAssign, tkLParen, tkLBrack, tkBegin, tkComma, tkExit, tkEq, tkNeq]) or PyNcIs(i - 1, 'is') or
         PyNcIs(i - 1, 'return') then
        if (Tokens[i + 1].Kind in [tkRParen, tkRBrack, tkEnd, tkComma, tkColon, tkNewline, tkSemicolon, tkIf, tkElse]) then Inc(n);
    end;
  if n = 0 then Exit;
  for i := lo + 1 to TokCount - 2 do
    if PyNcIs(i, 'zip') and not (Tokens[i - 1].Kind in [tkDot, tkUses]) and (Tokens[i + 1].Kind <> tkLParen) and
       not PySubInIsinstance(i, lo) and
       not ((Tokens[i + 1].Kind = tkAssign) and (Tokens[i - 1].Kind in [tkComma, tkLParen])) then
      PyNcSetName(i, '_pxxzip');
  d := PySubTopLine(lo);
  PySubSnippet('def _pxxzip(*a, strict=False):' + #10 + '    return zip(*a, strict=strict)' + #10, Tokens[d].Line, b);
  PySubInsertTop(d, lo, b);
end;

{ `@property` on a def of the module: the property is a member of the classes
  that get it, `C.p = _p` or `p = _p` in a class. }
procedure PySubLooseProps(lo: Integer);
var i, k, c, j: Integer; nm, w: AnsiString; b: TPyTokBuf;

  procedure Put(c, line: Integer; const w: AnsiString);
  var q: Integer; b: TPyTokBuf;
  begin
    q := PySubBody(c);
    if Tokens[q].Kind = tkString then begin while Tokens[q].Kind <> tkNewline do Inc(q); Inc(q); end;
    PySubSnippet('@property' + #10 + 'def ' + w + '(self):' + #10 + '    return ' + nm + '(self)' + #10, line, b);
    while b.T[b.N - 1].Kind = tkEOF do Dec(b.N);
    PyTbInsert(q, b);
  end;

begin
  i := lo;
  if i < 0 then i := 0;
  while i < TokCount - 6 do
  begin
    if (Tokens[i].Kind = tkAt) and PyNcIs(i + 1, 'property') and (Tokens[i + 2].Kind = tkNewline) and
       (Tokens[i + 3].Kind = tkFunction) and (PySubOuter(i, lo) < 0) then
    begin
      nm := PyLexTokText(i + 4);
      RemoveTokens(i, 3);
      k := i;
      while k < TokCount - 5 do
      begin
        if (Tokens[k].Kind = tkAssign) and PyNcIs(k + 1, nm) and (Tokens[k + 2].Kind in [tkNewline, tkSemicolon]) then
          if (Tokens[k - 2].Kind = tkDot) and (Tokens[k - 3].Kind = tkIdent) and PyNcLineStart(k - 3, lo) and
             (PySubOuter(k - 3, lo) < 0) then
          begin
            c := -1;
            for j := i to k do
              if (Tokens[j].Kind = tkClass) and PyNcIs(j + 1, PyLexTokText(k - 3)) and PyNcLineStart(j, lo) then c := j;
            if c >= 0 then
            begin
              j := Tokens[k].Line;
              w := PyLexTokText(k - 1);
              RemoveTokens(k - 3, 5);
              PyTbInit(b);
              PyTbAdd(b, tkIdent, 'pass', j);
              PyTbInsert(k - 3, b);
              Put(c, j, w);
            end;
          end
          else if (Tokens[k - 1].Kind = tkIdent) and PyNcLineStart(k - 1, lo) and PySubInClassBody(k - 1, lo) then
          begin
            j := Tokens[k].Line;
            PySubSnippet('@property' + #10 + 'def ' + PyLexTokText(k - 1) + '(self):' + #10 + '    return ' + nm + '(self)' + #10, j, b);
            while b.T[b.N - 1].Kind = tkEOF do Dec(b.N);
            RemoveTokens(k - 1, 4);
            PyTbInsert(k - 1, b);
          end;
        Inc(k);
      end;
    end;
    Inc(i);
  end;
end;

{ typing_extensions is typing, whichever of the two has a name first }
procedure PySubTypingExt(lo: Integer);
var i, k, n: Integer; names: AnsiString; b: TPyTokBuf;
begin
  names := ':';
  i := lo;
  if i < 0 then i := 0;
  while i < TokCount - 1 do
  begin
    if PyNcIs(i, 'typing_extensions') then
    begin
      { `try: from typing_extensions import Doc` / `except ImportError:` has its
        own answer for a program without the module }
      k := i;
      while (k > lo) and (k > 0) and not (Tokens[k].Kind in [tkIndent, tkDedent, tkColon]) do Dec(k);
      n := k;
      while (n > lo) and (n > 0) and (Tokens[n].Kind in [tkIndent, tkNewline]) do Dec(n);
      if (Tokens[n].Kind = tkColon) and (n > 0) and (Tokens[n - 1].Kind = tkTry) then PyNcSetName(i, '_pxxnotyping')
      else PyNcSetName(i, 'typing');
    end;
    if PyNcIs(i, 'typing') and (i > 0) then
      if Tokens[i - 1].Kind = tkUses then
        if PyNcIs(i + 1, 'as') then names := names + PyLexTokText(i + 2) + ':' else names := names + 'typing:';
    { `typing.TYPE_CHECKING` as a value }
    if PyNcIs(i, 'TYPE_CHECKING') and (i > 2) and (names <> ':') then
      if (Tokens[i - 1].Kind = tkDot) and (Tokens[i - 2].Kind = tkIdent) and
         not (Tokens[i - 3].Kind in [tkIf, tkNot, tkDot]) then
        if Pos(':' + PyLexTokText(i - 2) + ':', names) > 0 then
        begin
          PyTbInit(b);
          PyTbAdd(b, tkFalse, 'False', Tokens[i].Line);
          i := i - 2;
          RemoveTokens(i, 3);
          PyTbInsert(i, b);
        end;
    Inc(i);
  end;
end;

{ A `try:` that asks ctypes for what only Windows has, with a handler for the
  AttributeError or ImportError of that, is its handler. }
procedure PySubWinCtypes(lo: Integer);
const WIN = ':WinDLL:windll:OleDLL:oledll:WINFUNCTYPE:WinError:FormatError:GetLastError:get_last_error:';
var i, e, h, z, k, d, line: Integer; hit, ok: Boolean; b: TPyTokBuf;
begin
  i := lo;
  if i < 0 then i := 0;
  while i < TokCount - 8 do
  begin
    if (Tokens[i].Kind = tkTry) and PyNcLineStart(i, lo) then
    begin
      e := PyNcEnd(i);
      hit := False;
      d := 0;
      k := i;
      while k < e - 1 do
      begin
        if Tokens[k].Kind = tkIndent then Inc(d) else if Tokens[k].Kind = tkDedent then Dec(d);
        if (d = 1) and PyNcIs(k, 'ctypes') then
          if (Tokens[k + 1].Kind = tkDot) and (Tokens[k - 1].Kind <> tkUses) then
          begin
            if Pos(':' + PyLexTokText(k + 2) + ':', WIN) > 0 then hit := True;
          end
          else if PyNcIs(k - 1, 'from') and (Tokens[k + 1].Kind = tkUses) then
            for h := k + 2 to PySubLineEnd(k) - 1 do
              if Tokens[h].Kind = tkIdent then if Pos(':' + PyLexTokText(h) + ':', WIN) > 0 then hit := True;
        Inc(k);
      end;
      if hit and (e > 0) and (Tokens[e].Kind = tkExcept) then
      begin
        h := e;
        ok := False;
        k := h + 1;
        while not (Tokens[k].Kind in [tkColon, tkNewline, tkEOF]) do
        begin
          if PyNcIs(k, 'AttributeError') or PyNcIs(k, 'ImportError') or PyNcIs(k, 'Exception') then ok := True;
          Inc(k);
        end;
        if k = h + 1 then ok := True;
        if PyNcIs(k - 2, 'as') then ok := False;
        z := PyNcEnd(h);
        if ok and (z > 0) and (Tokens[z].Kind <> tkFinally) then
        begin
          { the other handlers and the else }
          while (Tokens[z].Kind in [tkExcept, tkElse]) and (PyNcEnd(z) > 0) do RemoveTokens(z, PyNcEnd(z) - z);
          line := Tokens[i].Line;
          RemoveTokens(i, h - i);
          { `except (..):` is `if True:` }
          PyTbInit(b);
          PyTbAdd(b, tkIf, 'if', line);
          PyTbAdd(b, tkTrue, 'True', line);
          RemoveTokens(i, k - h);
          PyTbInsert(i, b);
          PySubUnwrap(i);
        end;
      end;
    end;
    Inc(i);
  end;
end;

{ Classes of other modules that a class of this file needs in another order than
  they were written in: see PyMixCopy. }
procedure PySubMixins(lo: Integer);
var i, n: Integer;
begin
  i := lo;
  if i < 0 then i := 0;
  while (i < TokCount - 4) and not ((Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) and
        (Tokens[i + 2].Kind = tkLParen) and (PySubTop(i + 3, PySubClose(i + 2), tkComma, '') > 0)) do Inc(i);
  if i >= TokCount - 4 then Exit;
  PySubOneLineSuites(lo);
  PyMroPlan := True;
  PyMroLeft := ':';
  n := 0;
  repeat
    PyMroAgain := False;
    PySubMro(lo);
    Inc(n);
  until not PyMroAgain or (n > 40);
  PyMroPlan := False;
end;

{ Does the source of the module qual bind nm, in a part that does not count here
  (the `else:` of a try that failed, an arm for another system)? }
function PyModuleSaysElsewhere(const qual, nm: AnsiString): Boolean;
var level: Integer;
begin
  Result := False;
  for level := 0 to 1 do
    if not Result and PySubFindModule(qual, level) and not PyMvPas and PyMvOwn then
      Result := (Pos('    def ' + nm + '(', PyMvText) > 0) or (Pos('    ' + nm + ' = ', PyMvText) > 0) or
                (Pos('    class ' + nm, PyMvText) > 0);
end;

{ Is the name at k bound by nothing in its module, and none of Python's own? }
function PyNameBoundNowhere(k: Integer): Boolean;
var i, d: Integer; w: AnsiString;
begin
  Result := False;
  w := PyLexTokText(k);
  if (Pos(':' + w + ':', PY_KNOWN_NAMES) > 0) or (Copy(w, 1, 4) = '_pxx') or (Copy(w, 1, 2) = 'py') then Exit;
  for i := PyScanLo to MainProgramTokCount - 1 do
  begin
    if (Tokens[i].Kind = tkStar) and (i > 0) then
      if Tokens[i - 1].Kind = tkUses then Exit;
    if PyNcIs(i, w) and (i > 0) then
      if Tokens[i - 1].Kind <> tkDot then
      begin
        { a local of a def that is not around k }
        d := PySubDefOf(i, PyScanLo);
        if (d >= 0) and not PyNcIs(PyNcLineOf(i), 'global') then
          if (k < d) or (k >= PyNcEnd(d)) then Continue;
        if (Tokens[i - 1].Kind in [tkFunction, tkClass, tkUses, tkFor]) or PyNcIs(i - 1, 'for') or PyNcIs(i - 1, 'as') or
           PyNcIs(i - 1, 'global') or PyNcIs(i - 1, 'nonlocal') or (Tokens[i + 1].Kind = tkAssign) or
           PyNcIs(PyNcLineOf(i), 'from') or (Tokens[PyNcLineOf(i)].Kind = tkUses) then Exit;
        { a name among the targets of an unpacking, a parameter }
        if (Tokens[i - 1].Kind in [tkComma, tkLParen, tkStar, tkLBrack]) or (Tokens[i + 1].Kind = tkComma) then
          if (Tokens[PyNcLineOf(i)].Kind = tkFunction) or PyNcIs(PyNcLineOf(i), 'for') or
             (PySubTop(i, PySubLineEnd(i), tkAssign, '') > 0) then Exit;
      end;
  end;
  Result := True;
end;

{ `table = {"x": meth}` in a class body, meth a def above it: the def is read
  as Q.meth. `b = meth` alone, property(meth) and the like are other passes'. }
procedure PySubBodyNames(lo: Integer);
var i, j, k, e, z, d, q, m: Integer; nm, w: AnsiString; b: TPyTokBuf; skip, other: Boolean;
begin
  i := lo;
  while i < TokCount - 5 do
  begin
    if (Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) and PyNcLineStart(i, lo) and (PySubOuter(i, lo) < 0) then
    begin
      nm := PyLexTokText(i + 1);
      j := PySubBody(i);
      e := PyNcEnd(i);
      d := 1;
      k := j;
      if (j > 0) and (e > 0) then
      while k < e - 1 do
      begin
        if Tokens[k].Kind = tkIndent then Inc(d)
        else if Tokens[k].Kind = tkDedent then Dec(d)
        else if (d = 1) and PyNcLineStart(k, lo) and (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind in [tkAssign, tkColon]) then
        begin
          z := k;
          skip := False;
          while not (Tokens[z].Kind in [tkNewline, tkEOF]) do
          begin
            if (Tokens[z].Kind in [tkFor]) or PyNcIs(z, 'for') or PyNcIs(z, 'lambda') or PyNcIs(z, 'property') or
               PyNcIs(z, 'staticmethod') or PyNcIs(z, 'classmethod') or PyNcIs(z, 'partialmethod') or
               PyNcIs(z, 'cached_property') then skip := True;
            Inc(z);
          end;
          q := k + 1;
          while (q < z) and (Tokens[q].Kind <> tkAssign) do Inc(q);
          { `b = c = meth` as well }
          while (Tokens[q + 1].Kind = tkIdent) and (Tokens[q + 2].Kind = tkAssign) and (q + 2 < z) do q := q + 2;
          if (q >= z) or (Tokens[q + 1].Kind = tkIdent) and (q + 2 = z) then skip := True;
          Inc(q);
          while not skip and (q < z) do
          begin
            if (Tokens[q].Kind = tkIdent) and (Tokens[q - 1].Kind <> tkDot) and
               not (Tokens[q + 1].Kind in [tkDot, tkAssign, tkLParen]) then
            begin
              w := PyLexTokText(q);
              m := PySubOwnDef(i, w, lo);
              if (m >= 0) and (m < k) then
              begin
                other := False;
                for m := j to k - 1 do
                  if PyNcIs(m, w) and PyNcLineStart(m, lo) and (Tokens[m + 1].Kind in [tkAssign, tkColon]) and
                     (PySubDefOf(m, lo) < 0) then other := True;
                if not other then
                begin
                  PyTbInit(b);
                  PyTbAdd(b, tkIdent, nm, Tokens[q].Line);
                  PyTbAdd(b, tkDot, '', Tokens[q].Line);
                  PyTbInsert(q, b);
                  Inc(q, 2);
                  Inc(z, 2);
                  Inc(e, 2);
                end;
              end;
            end;
            Inc(q);
          end;
          k := z - 1;
        end;
        Inc(k);
      end;
    end;
    Inc(i);
  end;
end;

{ `@global_enum` above an enum: the members are names of the module too, and
  print with the module's name. }
procedure PySubGlobalEnum(lo: Integer);
var i, k, c, e, j, d, line: Integer; nm, w, t: AnsiString; b: TPyTokBuf;
begin
  i := lo;
  while i < TokCount - 6 do
  begin
    k := i + 1;
    if (Tokens[i].Kind = tkAt) and PyNcIs(k, 'enum') and (Tokens[k + 1].Kind = tkDot) then k := k + 2;
    if (Tokens[i].Kind = tkAt) and PyNcIs(k, 'global_enum') and (Tokens[k + 1].Kind = tkNewline) and (PySubOuter(i, lo) < 0) then
    begin
      c := k + 2;
      while Tokens[c].Kind = tkAt do begin c := PySubLineEnd(c); Inc(c); end;
      j := -1;
      if Tokens[c].Kind = tkClass then j := PySubBody(c);
      if j >= 0 then
      begin
        line := Tokens[c].Line;
        nm := PyLexTokText(c + 1);
        e := PyNcEnd(c);
        t := '';
        d := 1;
        for k := j to e - 2 do
          if Tokens[k].Kind = tkIndent then Inc(d)
          else if Tokens[k].Kind = tkDedent then Dec(d)
          else if (d = 1) and PyNcLineStart(k, lo) and (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkAssign) then
          begin
            w := PyLexTokText(k);
            if w[1] <> '_' then t := t + w + ' = ' + nm + '.' + w + #10;
          end;
        if t <> '' then
        begin
          PySubSnippet(t, line, b);
          while (b.N > 0) and (b.T[b.N - 1].Kind = tkEOF) do Dec(b.N);
          PyTbInsert(e, b);
        end;
        if PySubOwnDef(c, '__repr__', lo) < 0 then
        begin
          PySubSnippet('def __repr__(self):' + #10 + '    return __name__.split(".")[-1] + "." + self.name' + #10, line, b);
          while b.T[b.N - 1].Kind = tkEOF do Dec(b.N);
          PyTbInsert(e - 1, b);
        end;
        RemoveTokens(i, PySubLineEnd(i) + 1 - i);
        Continue;
      end;
    end;
    Inc(i);
  end;
end;

{ `super().m(..)` in `class C(B, A)`, classes of this file, where B has no m
  and A has: A.m(self, ..). B alone is C's parent, A is copied in. The same in
  `class C(A, int)`, where the value class is the parent. }
procedure PySubLaterSuper(lo: Integer);
var i, k, p, c, e, d, r, z: Integer; w, ms, me: AnsiString; b: TPyTokBuf; val: Boolean;

  function IsVal(k: Integer): Boolean;
  begin
    Result := PyNcIs(k, '_pxxint') or PyNcIs(k, '_pxxstr') or PyNcIs(k, '_pxxfloat');
  end;

  { the class of this file that gives w its m, '' none, '?' not to be said }
  function Giver(w: AnsiString): AnsiString;
  var a, m, n: Integer;
  begin
    Result := '?';
    for n := 0 to 20 do
    begin
      if w = 'object' then begin Result := ''; Exit; end;
      a := PySubClassAt(w, lo);
      if a < 0 then Exit;
      if PySubOuter(a, lo) >= 0 then Exit;
      for m := PySubBody(a) to PyNcEnd(a) - 3 do
        if (Tokens[m].Kind = tkFunction) and PyNcIs(m + 1, ms) and PySubInClassBody(m, lo) then
        begin
          if PySubDecorated(m, lo) = m then Result := w;
          Exit;
        end
        else if PyNcIs(m, ms) and (Tokens[m + 1].Kind in [tkAssign, tkColon]) and PyNcLineStart(m, lo) and
                PySubInClassBody(m, lo) then Exit;
      if (Tokens[a + 2].Kind <> tkLParen) or (Tokens[a + 3].Kind = tkRParen) then begin Result := ''; Exit; end;
      if (Tokens[a + 3].Kind <> tkIdent) or (Tokens[a + 4].Kind <> tkRParen) then Exit;
      w := PyLexTokText(a + 3);
    end;
  end;

begin
  for i := TokCount - 6 downto lo do
    if (Tokens[i].Kind = tkClass) and PyNcLineStart(i, lo) and (Tokens[i + 2].Kind = tkLParen) and
       (Tokens[i + 3].Kind = tkIdent) and (Tokens[i + 4].Kind = tkComma) then
    begin
      c := PySubClose(i + 2);
      val := False;
      for k := i + 5 to c - 1 do if IsVal(k) then val := True;
      if IsVal(i + 3) then Continue;
      e := PyNcEnd(i);
      k := PySubBody(i);
      if k < 0 then Continue;
      while k < e - 6 do
      begin
        z := 0;
        if PyNcIs(k, 'super') and (Tokens[k + 1].Kind = tkLParen) then
          if Tokens[k + 2].Kind = tkRParen then z := k + 2
          else if PyNcIs(k + 2, PyLexTokText(i + 1)) and (Tokens[k + 3].Kind = tkComma) and
                  (Tokens[k + 4].Kind = tkIdent) and (Tokens[k + 5].Kind = tkRParen) then z := k + 5;
        if z > 0 then
          if (Tokens[z + 1].Kind = tkDot) and (Tokens[z + 2].Kind = tkIdent) and (Tokens[z + 3].Kind = tkLParen) then
          begin
            ms := PyLexTokText(z + 2);
            d := PySubDefOf(k, lo);
            p := i + 3;
            r := 0;                           { bases without it }
            while (p < c) and (ms <> '__new__') and (ms <> '__init_subclass__') and (d >= 0) do
            begin
              if PySubDecorated(d, lo) <> d then Break;
              if (Tokens[d + 2].Kind <> tkLParen) or (Tokens[d + 3].Kind <> tkIdent) then Break;
              w := Giver(PyLexTokText(p));
              if w = '?' then Break;
              if w <> '' then
              begin
                if (r = 0) and not val then Break;     { the parent's, as ever }
                me := PyLexTokText(d + 3);
                RemoveTokens(k + 1, z - k);
                PyNcSetName(k, w);
                PyTbInit(b);
                PyTbAdd(b, tkIdent, me, Tokens[k].Line);
                if Tokens[k + 4].Kind <> tkRParen then PyTbAdd(b, tkComma, '', Tokens[k].Line);
                PyTbInsert(k + 4, b);
                e := PyNcEnd(i);
                Break;
              end;
              Inc(r);
              if Tokens[p + 1].Kind <> tkComma then Break;
              p := p + 2;
            end;
          end;
        Inc(k);
      end;
    end;
end;

{ `P.__new__.__defaults__ = (None,) * len(P._fields)` under `P = namedtuple(..)`,
  from before Python 3.7: the `defaults=` of the call. }
procedure PySubNtDefaults(lo: Integer);
var i, k, p, c, e, n, q: Integer; nm, w: AnsiString; b: TPyTokBuf; ok, inW: Boolean;
begin
  i := lo + 1;
  while i < TokCount - 8 do
  begin
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkDot) and PyNcIs(i + 2, '__new__') and
       (Tokens[i + 3].Kind = tkDot) and PyNcIs(i + 4, '__defaults__') and (Tokens[i + 5].Kind = tkAssign) and
       PyNcLineStart(i, lo) then
    begin
      nm := PyLexTokText(i);
      p := -1;
      for k := lo to i - 4 do
        if PyNcLineStart(k, lo) then
          if PyNcIs(k, nm) and (Tokens[k + 1].Kind = tkAssign) then p := PySubCallAt(k + 2, lo, 'namedtuple', 'collections')
          else if (Tokens[k].Kind = tkClass) and PyNcIs(k + 1, nm) and (Tokens[k + 2].Kind = tkLParen) then
            p := PySubCallAt(k + 3, lo, 'namedtuple', 'collections');
      if p >= 0 then if Tokens[p].Kind <> tkLParen then p := -1;
      if p >= 0 then
      begin
        c := PySubClose(p);
        { how many fields }
        n := 0;
        k := PySubTop(p + 1, c, tkComma, '');
        if k > 0 then
          if Tokens[k + 1].Kind = tkString then
          begin
            w := GetTokenStr(k + 1);
            inW := False;
            for q := 1 to Length(w) do
              if w[q] in [' ', ',', #10, #9] then inW := False
              else begin if not inW then Inc(n); inW := True; end;
          end
          else if Tokens[k + 1].Kind in [tkLParen, tkLBrack] then
            for q := k + 2 to PySubClose(k + 1) - 1 do
              if Tokens[q].Kind = tkString then Inc(n) else if Tokens[q].Kind <> tkComma then n := -1000;
        e := PySubLineEnd(i);
        ok := n > 0;
        PyTbInit(b);
        if Tokens[c - 1].Kind <> tkComma then PyTbAdd(b, tkComma, '', Tokens[c].Line);
        PyTbAdd(b, tkIdent, 'defaults', Tokens[c].Line);
        PyTbAdd(b, tkAssign, '', Tokens[c].Line);
        k := i + 6;
        while (k < e) and not (Tokens[k].Kind in [tkNewline, tkSemicolon]) do
        begin
          if PyNcIs(k, 'len') and (Tokens[k + 1].Kind = tkLParen) and PyNcIs(k + 2, nm) and (Tokens[k + 3].Kind = tkDot) and
             PyNcIs(k + 4, '_fields') and (Tokens[k + 5].Kind = tkRParen) then
          begin
            PyTbInt(b, n, Tokens[c].Line);
            k := k + 6;
            Continue;
          end;
          if (Tokens[k].Kind = tkIdent) and (PyNcIs(k, nm) or (Pos(':' + PyLexTokText(k) + ':', PY_KNOWN_NAMES) = 0)) then ok := False;
          PyTbTok(b, Tokens[k]);
          Inc(k);
        end;
        if ok then
        begin
          RemoveTokens(i, k - i);
          PyTbInsert(c, b);
          i := i + b.N;
          PyTbInit(b);
          PyTbAdd(b, tkIdent, 'pass', Tokens[i].Line);
          PyTbInsert(i, b);
        end;
      end;
    end;
    Inc(i);
  end;
end;

{ `from pkg import tags` where the package itself says `from pkg.tags import tags`:
  the member and not the submodule, so `from pkg.tags import tags`. }
procedure PySubMemberOfSub(lo: Integer);
var i, k, n, level, q: Integer; w, path, dots, line: AnsiString; b: TPyTokBuf; again: Boolean;

  { does a line of the package import w from its submodule w }
  function Says(const head: AnsiString): Boolean;
  var e: Integer;
  begin
    q := Pos(#10 + head, #10 + PyMvText);
    Result := False;
    if q = 0 then Exit;
    q := q + Length(head);
    e := q;
    while (e <= Length(PyMvText)) and (PyMvText[e] <> #10) do Inc(e);
    line := ' ' + Copy(PyMvText, q, e - q) + ',';
    for e := 1 to Length(line) do if line[e] in ['(', ')'] then line[e] := ' ';
    Result := (Pos(' ' + w + ',', line) > 0) or (Pos(' ' + w + ' ,', line) > 0);
  end;

begin
  i := lo;
  if i < 0 then i := 0;
  while i < TokCount - 4 do
  begin
    if PyNcIs(i, 'from') and PyNcLineStart(i, lo) and (Tokens[i + 1].Kind in [tkDot, tkIdent]) then
      repeat
        again := False;
        k := i + 1;
        level := 0;
        path := '';
        dots := '';
        while Tokens[k].Kind in [tkDot, tkIdent] do
        begin
          if Tokens[k].Kind = tkIdent then begin path := path + PyLexTokText(k); dots := dots + PyLexTokText(k); end
          else
          begin
            dots := dots + '.';
            if path = '' then Inc(level) else path := path + '/';
          end;
          Inc(k);
        end;
        if (path = '') or (Tokens[k].Kind <> tkUses) then Break;
        n := k + 1;
        while not again and not (Tokens[n].Kind in [tkNewline, tkSemicolon, tkEOF]) do
        begin
          if (Tokens[n].Kind = tkIdent) and (Tokens[n - 1].Kind in [tkUses, tkComma, tkLParen]) then
          begin
            w := PyLexTokText(n);
            if PySubFindModule(path + '/' + w, level) and PyMvOwn and not PyMvPas then
              if PySubFindModule(path, level) and PyMvOwn and not PyMvPas then
                again := Says('from .' + w + ' import ') or (level = 0) and Says('from ' + dots + '.' + w + ' import ');
          end;
          if not again then Inc(n);
        end;
        if again then
        begin
          line := 'from ' + dots + '.' + w + ' import ' + w;
          q := 1;
          if PyNcIs(n + 1, 'as') then begin line := line + ' as ' + PyLexTokText(n + 2); q := 3; end;
          if (Tokens[n + q].Kind = tkComma) and (Tokens[n + q + 1].Kind <> tkRParen) then RemoveTokens(n, q + 1)
          else if Tokens[n - 1].Kind = tkComma then RemoveTokens(n - 1, q + 1)
          else
          begin
            { the only one }
            n := i;
            while not (Tokens[n].Kind in [tkNewline, tkSemicolon, tkEOF]) do Inc(n);
            RemoveTokens(i, n - i);
            again := False;
          end;
          PySubSnippet(line + #10, Tokens[i].Line, b);
          while b.T[b.N - 1].Kind in [tkEOF, tkNewline] do Dec(b.N);
          if again then PyTbAdd(b, tkNewline, '', Tokens[i].Line);
          PyTbInsert(i, b);
          i := i + b.N;
        end;
      until not again;
    Inc(i);
  end;
end;

{ `map = map` at the top of a module that has names for two Pythons: the builtin
  itself, so nothing; and `from compat import map` brings nothing either. }
procedure PySubSelfNames(lo: Integer);
const NAMES = ':map:zip:filter:range:open:input:chr:print:next:sorted:reversed:enumerate:min:max:sum:len:iter:str:int:bytes:' +
              'float:bool:list:dict:set:tuple:object:type:repr:isinstance:callable:any:all:abs:round:';
var i, k, n, level: Integer; w, path: AnsiString; b: TPyTokBuf; hit: Boolean;
begin
  i := lo;
  if i < 0 then i := 0;
  while i < TokCount - 4 do
  begin
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkAssign) and (Tokens[i + 2].Kind = tkIdent) and
       (Tokens[i + 3].Kind = tkNewline) and PyNcLineStart(i, lo) then
    begin
      w := PyLexTokText(i);
      if PyNcIs(i + 2, w) and (Pos(':' + w + ':', NAMES) > 0) and (PySubDefOf(i, lo) < 0) and not PySubInClassBody(i, lo) and
         not PyNcBinds(lo, TokCount, i, i + 4, w) then
      begin
        PyTbInit(b);
        PyTbAdd(b, tkIdent, 'pass', Tokens[i].Line);
        RemoveTokens(i, 3);
        PyTbInsert(i, b);
      end;
    end
    else if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkDot) and (Tokens[i + 2].Kind = tkIdent) and
            (Tokens[i + 3].Kind = tkLParen) and ((i = 0) or (Tokens[i - 1].Kind <> tkDot)) and
            (Pos(':' + PyLexTokText(i + 2) + ':', NAMES) > 0) then
    begin
      { `compat.map(f, x)` }
      w := PyLexTokText(i + 2);
      if PyNameIsImportedModule(PyLexTokText(i), lo, TokCount) then
        for level := 0 to 1 do
          if (Tokens[i + 1].Kind = tkDot) and PySubFindModule(PyLexTokText(i), level) and PyMvOwn and not PyMvPas then
            if Pos(' ' + w + ' = ' + w + #10, PyMvText) > 0 then RemoveTokens(i, 2);
    end
    else if PyNcIs(i, 'from') and PyNcLineStart(i, lo) then
    begin
      k := i + 1;
      level := 0;
      path := '';
      while (Tokens[k].Kind in [tkDot, tkIdent]) and not (Tokens[k].Kind in [tkNewline, tkEOF]) do
      begin
        if Tokens[k].Kind = tkIdent then path := path + PyLexTokText(k)
        else if path = '' then Inc(level)
        else path := path + '/';
        Inc(k);
      end;
      if Tokens[k].Kind = tkUses then
      begin
        n := k;
        hit := False;
        while not (Tokens[n].Kind in [tkNewline, tkSemicolon, tkEOF]) do
        begin
          hit := hit or (Tokens[n].Kind = tkIdent) and (Pos(':' + PyLexTokText(n) + ':', NAMES) > 0);
          Inc(n);
        end;
        if hit then
          if PySubFindModule(path, level) and PyMvOwn and not PyMvPas then
          begin
            n := k + 1;
            while not (Tokens[n].Kind in [tkNewline, tkSemicolon, tkEOF]) do
            begin
              w := '';
              if (Tokens[n].Kind = tkIdent) and (Tokens[n - 1].Kind in [tkUses, tkComma, tkLParen]) and
                 (Tokens[n + 1].Kind in [tkComma, tkRParen, tkNewline, tkSemicolon]) then w := PyLexTokText(n);
              if (w <> '') and (Pos(':' + w + ':', NAMES) > 0) and (Pos(' ' + w + ' = ' + w + #10, PyMvText) > 0) then
              begin
                { the last one leaves a statement behind }
                if Tokens[n + 1].Kind = tkComma then RemoveTokens(n, 2)
                else if Tokens[n - 1].Kind = tkComma then begin RemoveTokens(n - 1, 2); Dec(n); end
                else
                begin
                  while not (Tokens[n].Kind in [tkNewline, tkSemicolon, tkEOF]) do Inc(n);
                  PyTbInit(b);
                  PyTbAdd(b, tkIdent, 'pass', Tokens[i].Line);
                  RemoveTokens(i, n - i);
                  PyTbInsert(i, b);
                  Break;
                end;
              end
              else Inc(n);
            end;
          end;
      end;
    end;
    Inc(i);
  end;
end;

{ `f = staticmethod(f)` under `def f` in a class is the decorator's older
  spelling, as with classmethod and property; `Info = TypedDict("Info", {..})` is
  a class of no fields: the value is a dict. }
procedure PySubOldDecos(lo: Integer);
var i, c, k, d: Integer; w, nm: AnsiString; b: TPyTokBuf;
begin
  i := lo + 1;
  while i < TokCount - 6 do
  begin
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkAssign) and (Tokens[i + 2].Kind = tkIdent) then
    begin
      w := PyLexTokText(i + 2);
      nm := PyLexTokText(i);
      if (Tokens[i + 3].Kind = tkLParen) and PyNcIs(i + 4, nm) and (Tokens[i + 5].Kind = tkRParen) and
         (Tokens[i + 6].Kind = tkNewline) and ((w = 'staticmethod') or (w = 'classmethod') or (w = 'property')) and
         PyNcLineStart(i, lo) and PySubInClassBody(i, lo) then
      begin
        c := PySubOuter(i, lo);
        d := -1;
        if c >= 0 then
          if Tokens[c].Kind = tkClass then
            for k := c + 2 to i - 1 do
              if (Tokens[k].Kind = tkFunction) and PyNcIs(k + 1, nm) then if PySubOuter(k, lo) = c then d := k;
        if d >= 0 then
        begin
          PySubSnippet('@' + w + #10, Tokens[d].Line, b);
          while b.T[b.N - 1].Kind = tkEOF do Dec(b.N);
          if PyNcIs(i + 7, 'pass') or not (Tokens[i + 7].Kind = tkDedent) or (Tokens[i - 1].Kind <> tkIndent) then RemoveTokens(i, 7);
          PyTbInsert(PySubDecorated(d, lo), b);
        end;
      end
      else if (w = 'TypedDict') and (Tokens[i + 3].Kind = tkLParen) and (Tokens[i + 4].Kind = tkString) and
              (Tokens[i + 5].Kind = tkComma) and (Tokens[i + 6].Kind = tkBegin) and PyNcLineStart(i, lo) then
      begin
        c := PySubClose(i + 3);
        if Tokens[c + 1].Kind = tkNewline then
        begin
          PySubSnippet('class ' + nm + '(TypedDict, total=False):' + #10 + '    pass' + #10, Tokens[i].Line, b);
          while b.T[b.N - 1].Kind = tkEOF do Dec(b.N);
          RemoveTokens(i, c + 2 - i);
          PyTbInsert(i, b);
        end;
      end;
    end;
    Inc(i);
  end;
end;

{ A class in a def whose name another class of the file has as well, `class C`
  in one test function after the other: what is noted about classes goes by
  name, so it gets one of its own for the passes. The hoist drops it again
  (PyNcPlainLeaf): its def is part of the name by then. }
procedure PySubLocalNames(lo: Integer);
var c, d, k, g, x, br, dEnd: Integer; nm, alt: AnsiString; twice, hidden: Boolean;

  function Owner(k: Integer): Integer;
  begin
    k := PySubOuter(k, lo);
    while (k >= 0) and not (Tokens[k].Kind in [tkFunction, tkClass]) do k := PySubOuter(k, lo);
    Result := k;
  end;

begin
  for c := TokCount - 4 downto lo + 1 do
  begin
    if (Tokens[c].Kind <> tkClass) or (Tokens[c + 1].Kind <> tkIdent) or not PyNcLineStart(c, lo) then Continue;
    d := Owner(c);
    if d < 0 then Continue;
    if Tokens[d].Kind <> tkFunction then Continue;
    dEnd := PyNcEnd(d);
    nm := PyLexTokText(c + 1);
    if (dEnd < 0) or (Pos('__pxx', nm) > 0) then Continue;
    twice := False;
    for k := lo to TokCount - 4 do
      if (Tokens[k].Kind = tkClass) and (k <> c) and PyNcIs(k + 1, nm) then
        if Owner(k) = d then begin twice := False; Break; end
        else twice := True;
    if not twice or PyNcBinds(d, dEnd, c, c + 2, nm) then Continue;
    Inc(PyDecSeq);
    alt := nm + PY_LOCAL_ALT + PyIntLiteralText(PyDecSeq);
    br := 0;
    for k := d + 3 to dEnd - 1 do
    begin
      if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
      else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br);
      if not PyNcIs(k, nm) or (Tokens[k - 1].Kind = tkDot) or (br > 0) and (Tokens[k + 1].Kind = tkAssign) then Continue;
      hidden := False;
      g := PySubDefOf(k, lo);
      x := 0;
      while (g > d) and not hidden and (x < 50) do
      begin
        hidden := PySubDefOwn(g, PyNcEnd(g), nm);
        g := PySubDefAround(g, lo);
        Inc(x);
      end;
      if not hidden then PyNcSetName(k, alt);
    end;
  end;
end;

procedure PySubLower(lo: Integer);
begin
  if not PySubBusy then
  begin
    PySubStdDecos(lo);
    PySubAstModule(lo);
    PySubDeprecated(lo);
    PySubCollNames(lo);
    PySubSuperNames(lo);
    PySubClassChains(lo);
    PySubPropAliases(lo);
    PySubDelDefs(lo);
  end;
  { before the passes that write down what a def shares with the module }
  if not PySubBusy and not PyLexAppending then
  begin
    PySubKnownIfs(lo);
    PySubVarBuiltins(lo);
  end;
  if not PySubBusy then PySubImpClass(lo);
  if not PySubBusy then PySubCollAliasBases(lo);
  if not PySubBusy then PySubOwnBuiltins(lo);
  if not PySubBusy then PySubRebinds(lo);
  if not PySubBusy then PySubLocalNames(lo);
  PySubNoBases(lo);
  PySubTypingExt(lo);
  if not PySubBusy then PySubMixins(lo);
  PySubOldDecos(lo);
  PySubBodyNames(lo);
  PySubGlobalEnum(lo);
  if not PySubBusy then PySubDoctest(lo);
  if not PySubBusy then PySubMockProgram(lo);
  PySubFromFile(lo);
  PySubPrivate(lo);
  if not PySubBusy then PySubLocalMakers(lo);
  if not PySubBusy then PySubMisfits(lo);
  if PxxDbgEnabled('n.misfit.only') then Halt(0);
  PySubOverloads(lo);
  PySubDcAlias(lo);
  PySubAnnBrackets(lo);
  PySubNumUnbound(lo);
  PySubDirSuper(lo);
  PySubNoneAnn(lo);
  PySubDcAgain(lo);
  PySubDcNoInit(lo);
  PySubHints(lo);
  PySubBaseAccessors(lo);
  PySubAnnCommas(lo);
  PySubFromAbc(lo);
  PySubKnownIfs(lo);
  PySubSelfNames(lo);
  PySubMemberOfSub(lo);
  PySubNtDefaults(lo);
  PySubMixedImports(lo);
  PySubAliasAfterVar(lo);
  PySubModAlias(lo);
  if not PySubBusy then
  begin
    PySubBusy := True;
    PySubDcInfo(lo);
    PySubCtxDecorators(lo);
    PySubBusy := False;
  end;
  PySubCastSuffix(lo);
  PySubConcatenate(lo);
  PySubTypingNames(lo);
  PySubTypeAliases(lo);
  PySubTypeVars(lo);
  PySubAnnWrappers(lo);
  PySubProtocolAnns(lo);
  PySubIsUnions(lo);
  PySubLateAnns(lo);
  PySubTypedDicts(lo);
  if PySubBusy then Exit;
  PySubBusy := True;
  PySubMockPatch(lo);
  PySubOneLineSuites(lo);
  PySubLocalDefsIn(lo);
  PySubDcOwnInit(lo);
  PySubOsPathValue(lo);
  PySubBodyTables(lo);
  PySubExit(lo);
  PySubRegexFlag(lo);
  PySubImpRebound(lo);
  PySubWinCtypes(lo);
  PySubModNamed(lo);
  PySubModValues(lo);
  PySubTargets(lo);
  PySubOsPathAs(lo);
  PySubExecModule(lo);
  PySubStarShapes(lo);
  PySubMockNames(lo);
  PySubClassStores(lo);
  PySubModStores(lo);
  PySubSysArgv(lo);
  PySubLibStores(lo);
  PySubAnnTuples(lo);
  PySubInvert(lo);
  PySubOsNames(lo);
  PySubModSplit(lo, 'sys', '_pxxsys');
  PySubModSplit(lo, 'shutil', '_pxxarchive');
  PySubModSplit(lo, 'time', '_pxxtz');
  PySubModSplit(lo, 'zipfile', '_pxxzippath');
  PySubModSplit(lo, 'os', '_pxxosx');
  PySubWholeMod(lo, 'urllib', 'request', '_pxxopener', True);
  PySubWholeMod(lo, 'http', 'client', '_pxxhttps', False);
  PySubTlsMod(lo, 'smtplib', '_pxxsmtps', 'SMTP_SSL', 'starttls');
  { sqlite3's dates bring the datetime module along }
  PySubTlsMod(lo, 'sqlite3', '_pxxsqltypes', ':detect_types:PARSE_DECLTYPES:PARSE_COLNAMES:Date:Time:Timestamp:' +
              'DateFromTicks:TimeFromTicks:TimestampFromTicks:converters:', '');
  PySubLogHandlers(lo);
  PySubTlsMod(lo, 'poplib', '_pxxpops', 'POP3_SSL', 'stls');
  PySubTlsMod(lo, 'ftplib', '_pxxftps', 'FTP_TLS', 'prot_p');
  PySubTlsMod(lo, 'imaplib', '_pxximaps', ':IMAP4_SSL:IMAP4_stream:', 'starttls');
  PySubBuiltinsMod(lo);
  PySubImportlib(lo);
  PySubArgParens(lo);
  PySubViews(lo);
  PySubOneLineSuites(lo);
  PySubWithRebound(lo);
  PySubGlobalDefs(lo);
  PySubZipValues(lo);
  PySubBaseCalls(lo);
  PySubLocalImports(lo);
  PySubPosOnly(lo);
  PySubCommaStmts(lo);
  PySubExceptStar(lo);
  PySubTypeCalls(lo);
  PySubTypeDunders(lo);
  PySubNestTargets(lo);
  PySubLambdaDefs(lo);
  PySubBodyCalls(lo);
  PySubLateDunders(lo);
  PySubSliceCalls(lo);
  PySubSliceTargets(lo);
  PySubSliceKeys(lo);
  PySubSetattrLit(lo);
  PySubOwnContainerBase(lo);
  PySubDictStar(lo);
  PySubStarredResults(lo);
  PySubPartialMethods(lo);
  PySubStaticGens(lo);
  PySubDunderTwins(lo);
  PySubOldNames(lo);
  PySubSysGet(lo);
  PySubUnbound(lo);
  PySubFieldLines(lo);
  PySubTypeMethods(lo);
  PySubClassVars(lo);
  PySubGlobalUnder(lo);
  PySubGlobalOnly(lo);
  PySubPropertyCalls(lo);
  PySubWalrusFirst(lo);
  PySubBareGen(lo);
  PySubSortedKw(lo);
  PySubStarCalls(lo);
  PySubCollections(lo);
  PySubClassLocals(lo);
  PySubClassMethodOf(lo);
  PySubClassStmts(lo);
  PySubEllipsis(lo);
  PySubLambdaSemis(lo);
  PySubHoleTuples(lo);
  PySubBuiltinPars(lo);
  PySubDeadImports(lo);
  PySubTopValues(lo);
  PySubTopHas(lo);
  PySubDelNames(lo);
  PySubTypingAbc(lo);
  PySubIsColl(lo);
  PySubDels(lo);
  PySubListTargets(lo);
  PySubLateDefs(lo);
  PySubWraps(lo);
  PySubFnAttrs(lo);
  PySubClassDocs(lo);
  PySubStarAnns(lo);
  PySubGenerics(lo);
  PySubImportedGenerics(lo);
  PySubClassItems(lo);
  PySubBareTuples(lo);
  PySubTupleKeys(lo);
  PySubInstOps(lo);
  PySubSelfLambdas(lo);
  PySubTotalOrder(lo);
  PySubExceptValues(lo);
  PySubDispatch(lo);
  PySubGettextInstall(lo);
  PySubChainFrom(lo);
  PySubPropsOverAttrs(lo);
  PySubMethodsOverProps(lo);
  PySubOverProps(lo);
  PySubMethodsOverProps(lo);
  PySubPropsOverFields(lo);
  PySubReadOnlyProps(lo);
  PySubDataFields(lo);
  PySubMaxKey(lo);
  PySubBuiltinAttrs(lo);
  PySubKwStarMethods(lo);
  PySubBuiltinValues(lo);
  PySubReverseArg(lo);
  PySubReassigned(lo);
  PySubPolls(lo);
  PySubMro(lo);
  PySubExcInit(lo);
  PySubValues(lo);
  PySubDottedBases(lo);
  PySubPlainImports(lo);
  PySubLaterSuper(lo);
  PySubNew(lo);
  PySubSuper(lo);
  PySubCmpMix(lo);
  PySubSliceAug(lo);
  PySubBuiltinNe(lo);
  PySubCallChain(lo);
  PySubParamDefs(lo);
  PySubModTargets(lo);
  PySubYieldValues(lo);
  PySubClassDecos(lo);
  PySubInitSub(lo);
  PySubDescriptors(lo);
  PySubAccessors(lo);
  PySubDecos(lo);
  PySubNotImpl(lo);
  PySubCmpObj(lo);
  PySubFuncAttrs(lo);
  PySubImportLines(lo);
  PySubWith(lo);
  PySubIsClose(lo);
  PySubHypot(lo);
  PySubMathValues(lo);
  PySubNamedTuples(lo);
  PySubLooseProps(lo);
  PySubLateTuples(lo);
  PySubDisplayKeys(lo);
  PySubClassNonlocals(lo);
  PySubLocalStatics(lo);
  PySubLocalAlts(lo);
  PySubClassCounters(lo);
  PySubLocalVals(lo);
  PySubCaptures(lo);
  PySubBuiltins(lo);
  PySubKwItems(lo);
  PySubCallCommas(lo);
  PySubCallTargets(lo);
  PySubSelfAnn(lo);
  PySubNotWindows(lo);
  PySubZipStrict(lo);
  PySubMemberNames(lo);
  PySubBuiltinNames(lo);
  PySubSetattr(lo);
  PySubOpenFields(lo);
  PySubMethodValues(lo);
  PySubKwLambdas(lo);
  PySubGenExprs(lo);
  PySubGenCells(lo);
  PySubGenWide(lo);
  PySubOsSystem(lo);
  PySubVars(lo);
  PySubClassNames(lo);
  PySubMaketrans(lo);
  PySubDelHook(lo);
  PySubDelattr(lo);
  PySubEnums(lo);
  PySubExcChain(lo);
  PySubTypeAttr(lo);
  PySubPow(lo);
  PySubExec(lo);
  PySubGenMethods(lo);
  PySubBusy := False;
end;
