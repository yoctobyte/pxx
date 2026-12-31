{ Enumerations: `class Color(Enum): RED = 1`.

  A token pass over every Python module of the program, after the import closure
  is lexed and before anything is parsed, so an enumeration and its uses may sit
  in different files. The class of the source becomes an ordinary class whose
  members are instances of it, made right behind the class statement:

      class Color(Enum):            class Color(Enum):
          RED = 1                       RED = None
          def low(self): ..             def low(self): ..
                                        <the routines of PyEnumClassText>
                                    Color.RED = Color._enum_add_(Color("RED", (1)))

  and what Python asks of the CLASS -- `for c in Color`, `Color(1)`,
  `Color["RED"]`, `len(Color)`, `x in Color`, `Color.__members__` -- becomes a
  call of one of those routines. The base classes are lib/rtl/mimic_enum.py. }

const
  MAX_PYENUM = 256;
var
  PyEnumCount: Integer = 0;
  PyEnumName: array[0..MAX_PYENUM - 1] of AnsiString;
  PyEnumMembers: array[0..MAX_PYENUM - 1] of Boolean;   { it has members }
  PyEnumMissing: array[0..MAX_PYENUM - 1] of Boolean;   { a _missing_, its own or a base's }
  PyEnumInit: array[0..MAX_PYENUM - 1] of Boolean;      { ..and its own __init__ }
  PyEnumFlag: array[0..MAX_PYENUM - 1] of Boolean;
  PyEnumParent: array[0..MAX_PYENUM - 1] of Integer;    { the memberless one it extends, or -1 }
  PyEnumPath: array[0..MAX_PYENUM - 1] of AnsiString;   { the file it is in }

function PyEnumFind(const nm: AnsiString): Integer;
var i: Integer;
begin
  Result := -1;
  for i := 0 to PyEnumCount - 1 do
    if PyEnumName[i] = nm then begin Result := i; Exit; end;
end;

{ ..and of the file path }
function PyEnumIn(const nm, path: AnsiString): Integer;
var i: Integer;
begin
  Result := -1;
  for i := 0 to PyEnumCount - 1 do
    if (PyEnumName[i] = nm) and (PyEnumPath[i] = path) then begin Result := i; Exit; end;
end;

{ `pkg/shapes.py` and `shapes/__init__.py` are the module shapes. }
function PyEnumModule(const path: AnsiString): AnsiString;
var i, e: Integer;
begin
  e := Length(path);
  if Copy(path, e - 11, 12) = '/__init__.py' then e := e - 12
  else
    for i := 1 to Length(path) do if path[i] = '.' then e := i - 1;
  i := e;
  while (i > 0) and (path[i] <> '/') do Dec(i);
  Result := Copy(path, i + 1, e - i);
end;

{ The enumeration that nm, a class of module m, is; -1 none of that name comes
  of it, -2 its class is no enumeration (or not one yet). }
function PyEnumOfModule(const nm, m: AnsiString; depth: Integer): Integer;
var idx, lo, hi: Integer;
begin
  Result := -1;
  if (m = '') or (depth > 5) then Exit;
  idx := 0;
  while (Result = -1) and PyPyRangeAt(idx, lo, hi) do
  begin
    if PyEnumModule(PasSrcOfTok(lo + 1)) = m then Result := PyEnumRow(nm, lo, hi, depth + 1);
    Inc(idx);
  end;
end;

{ The enumeration that the name nm is in the module [lo, hi): two modules may
  have one of the same name each. -1: the name is not known there; -2: known to
  be something else. }
function PyEnumRow(const nm: AnsiString; lo, hi, depth: Integer): Integer;
var i, k, r: Integer; m: AnsiString; imported: Boolean;
begin
  Result := -1;
  for i := lo to hi - 3 do
    if (Tokens[i].Kind = tkClass) and PyNcIs(i + 1, nm) then
    begin
      Result := PyEnumIn(nm, PasSrcOfTok(i));
      if Result < 0 then Result := -2;
      Exit;
    end;
  imported := False;
  i := lo;
  while i < hi - 3 do
  begin
    if PyNcIs(i, 'from') and PyNcLineStart(i, lo) then
    begin
      m := '';
      k := i + 1;
      while (k < hi) and (Tokens[k].Kind in [tkIdent, tkDot]) do
      begin
        if Tokens[k].Kind = tkIdent then m := PyLexTokText(k);
        Inc(k);
      end;
      if Tokens[k].Kind = tkUses then
      begin
        Inc(k);
        while (k < hi) and (Tokens[k].Kind <> tkNewline) do
        begin
          if (Tokens[k].Kind = tkStar) or PyNcIs(k, nm) then
          begin
            r := PyEnumOfModule(nm, m, depth);
            if (r >= 0) or ((r = -2) and (Tokens[k].Kind <> tkStar)) then begin Result := r; Exit; end;
            if Tokens[k].Kind <> tkStar then imported := True;
            if (r = -1) and (Tokens[k].Kind = tkStar) and (depth = 0) then imported := True;
          end;
          Inc(k);
        end;
      end;
      i := k;
    end
    else Inc(i);
  end;
  if imported then Result := PyEnumFind(nm);
end;

{ ..and the one that `M.nm` is, M at k }
function PyEnumDotted(const nm: AnsiString; k, lo, hi: Integer): Integer;
var i: Integer; m: AnsiString;
begin
  m := PyLexTokText(k);
  for i := lo + 1 to hi - 2 do
    if PyNcIs(i, 'as') and PyNcIs(i + 1, m) and (Tokens[i - 1].Kind = tkIdent) then begin m := PyLexTokText(i - 1); Break; end;
  Result := PyEnumOfModule(nm, m, 0);
  if Result = -1 then Result := PyEnumFind(nm);
end;

{ `shop.kinds.Size(3)`, the name at i, with an `import shop.kinds`? }
function PyEnumPathImported(i, lo: Integer): Boolean;
var a, n, k, j: Integer;
begin
  Result := False;
  a := i - 2;
  while (a > lo + 1) and (Tokens[a - 1].Kind = tkDot) and (Tokens[a - 2].Kind = tkIdent) do a := a - 2;
  n := i - 1 - a;                { tokens of the path }
  if n < 3 then Exit;
  k := lo;
  while (k < PyLexedRangeEnd(lo) - n) and not Result do
  begin
    if (Tokens[k].Kind in [tkUses, tkComma]) and PyNcIs(k + 1, PyLexTokText(a)) and (k + 1 <> a) then
    begin
      j := 0;
      while (j < n) and (Tokens[k + 1 + j].Kind = Tokens[a + j].Kind) and
            ((Tokens[a + j].Kind = tkDot) or PyNcIs(k + 1 + j, PyLexTokText(a + j))) do Inc(j);
      if (j = n) and (Tokens[k + 1 + n].Kind in [tkNewline, tkComma, tkSemicolon]) then
      begin
        j := PyNcLineOf(k + 1);
        Result := Tokens[j].Kind = tkUses;
      end;
    end;
    Inc(k);
  end;
end;

function PyEnumIsBase(const nm: AnsiString): Boolean;
begin
  Result := (nm = 'Enum') or (nm = 'IntEnum') or (nm = 'StrEnum') or
            (nm = 'Flag') or (nm = 'IntFlag');
end;

procedure PyEnumError(at: Integer; const msg: AnsiString);
begin
  CurTok.Line := Tokens[at].Line;
  TokPos := at;
  Error('Nil Python: enum: ' + msg);
end;

{ Python source to tokens, all of them on `line`, without the final EOF. }

procedure PyLexSnippet(const text: AnsiString; line: Integer; var b: TPyTokBuf);
var savedSource: AnsiString; savedLine, start, i: Integer; savedApp: Boolean;
begin
  savedSource := Source;
  savedLine := SrcLine;
  Source := text;
  SrcLine := line;
  start := TokCount;
  savedApp := PyLexAppending;
  PyLexAppending := True;
  Inc(PySnippetDepth);
  PyLexAll(False);
  Dec(PySnippetDepth);
  PyLexAppending := savedApp;
  PyTbInit(b);
  for i := start to TokCount - 1 do
    if Tokens[i].Kind <> tkEOF then
    begin
      Tokens[i].Line := line;
      PyTbTok(b, Tokens[i]);
    end;
  TokCount := start;
  Source := savedSource;
  SrcLine := savedLine;
end;

procedure PyTbInsert(at: Integer; const b: TPyTokBuf);
var i: Integer;
begin
  if b.N <= 0 then Exit;
  InsertTokens(at, b.T, b.N);
  { in front of the file's first token: still in this file }
  if (at <> PyTbLo) or (at < 0) then Exit;
  for i := 0 to PasSrcRangeCount - 1 do
    if PasSrcRangeStart[i] = at + b.N then PasSrcRangeStart[i] := at;
  for i := 0 to DbgRangeCount - 1 do
    if DbgRangeStart[i] = at + b.N then DbgRangeStart[i] := at;
end;

{ `$` becomes the class, a placeholder until PyEnumSnippet: the name of a nested
  class is ONE token, `Outer.Color`. `@` is its name for a message. }
function PyEnumSubst(const text, cls: AnsiString): AnsiString;
var i, p: Integer; shown: AnsiString;
begin
  shown := cls;
  p := Pos(PY_LOCAL_CLS, shown);
  if p > 0 then
    shown := Copy(shown, 1, p - 1) + '.<locals>.' + Copy(shown, p + Length(PY_LOCAL_CLS), Length(shown));
  Result := '';
  for i := 1 to Length(text) do
    if text[i] = '$' then Result := Result + '_pxxcls_'
    else if text[i] = '@' then Result := Result + shown
    else if text[i] = '~' then
    begin
      { ~staticmethod, a decorator; ~ in front of a value is itself }
      if Copy(text, i, 13) = '~staticmethod' then Result := Result + '@' else Result := Result + '~';
    end
    else AppendChar(Result, text[i]);
end;

{ The tokens of a template, about the class cls. }
procedure PyEnumSnippet(const text, cls: AnsiString; line: Integer; var b: TPyTokBuf);
var i, off: Integer;
begin
  PyLexSnippet(PyEnumSubst(text, cls), line, b);
  PyEmitToken(tkIdent, 0, line, cls);
  Dec(TokCount);
  off := Tokens[TokCount].SOffset;
  for i := 0 to b.N - 1 do
    if (b.T[i].Kind = tkIdent) and (b.T[i].SLen = 8) and (TokChars[b.T[i].SOffset] = '_') and
       (TokChars[b.T[i].SOffset + 1] = 'p') and (TokChars[b.T[i].SOffset + 7] = '_') then
    begin
      b.T[i].SOffset := off;
      b.T[i].SLen := Length(cls);
    end;
end;

{ The routines an enumeration with members gets, as a template. }
{ bound is what a flag does with bits no member has: STRICT refuses them, KEEP
  keeps them, CONFORM drops them, EJECT answers the plain int. }
function PyEnumClassText(flag: Boolean; const bound: AnsiString; missing: Boolean): AnsiString;
const NL = #10;
var s, res, mask: AnsiString;
begin
  res := '$';
  if bound = 'EJECT' then res := 'Any';
  mask := 'int($._enum_top_())';
  if bound = 'KEEP' then mask := '-1';
  s := 'class X:' + NL +
    '    _enum_list_ = []' + NL +
    '    _enum_all_ = []' + NL +
    '    _enum_names_ = {}' + NL +
    '    ~staticmethod' + NL +
    '    def _enum_add_(m: $) -> $:' + NL +
    '        for k in $._enum_all_:' + NL +
    '            if k._value_ == m._value_:' + NL +
    '                $._enum_names_[m._name_] = k' + NL +
    '                return k' + NL +
    '        $._enum_all_.append(m)' + NL +
    '        if $._enum_in_list_(m._value_):' + NL +
    '            $._enum_list_.append(m)' + NL +
    '        $._enum_names_[m._name_] = m' + NL +
    '        return m' + NL +
    '    ~staticmethod' + NL +
    '    def _enum_iter_() -> List[$]:' + NL +
    '        return list($._enum_list_)' + NL +
    '    ~staticmethod' + NL +
    '    def _enum_has_():' + NL +
    '        r = []' + NL +
    '        for m in $._enum_all_:' + NL +
    '            r.append(m)' + NL +
    '            r.append(m._value_)' + NL +
    '        return r' + NL +
    '    ~staticmethod' + NL +
    '    def _enum_item_(k) -> $:' + NL +
    '        return $._enum_names_[k]' + NL +
    '    ~staticmethod' + NL +
    '    def _enum_unique_():' + NL +
    '        dup = []' + NL +
    '        for k in $._enum_names_:' + NL +
    '            if $._enum_names_[k]._name_ != k:' + NL +
    '                dup.append(k + " -> " + $._enum_names_[k]._name_)' + NL +
    '        if dup:' + NL +
    '            raise ValueError("duplicate values found in <enum ''@''>: " + ", ".join(dup))' + NL +
    '    ~staticmethod' + NL +
    '    def _enum_call_(v) -> ' + res + ':' + NL +
    '        for m in $._enum_all_:' + NL +
    '            if m is v or m._value_ == v:' + NL +
    '                return m' + NL;
  if flag then
  begin
    s := s +
    '        if isinstance(v, int):' + NL +
    '            top = $._enum_top_()' + NL;
    if bound = 'EJECT' then
      s := s +
    '            if (v if v >= 0 else ~v) & ~top:' + NL +
    '                return v' + NL
    else if bound = 'CONFORM' then
      s := s +
    '            v = v & top' + NL
    else if bound = 'STRICT' then
      s := s +
    '            if (v if v >= 0 else ~v) & ~top:' + NL +
    '                $._enum_bad_("@", v, top)' + NL;
    s := s +
    '            if v < 0:' + NL;
    if bound = 'KEEP' then
      { the bits below the highest one that has a name, named or not }
      s := s +
    '                b = 1' + NL +
    '                for k in $._enum_names_:' + NL +
    '                    while b <= $._enum_names_[k]._value_:' + NL +
    '                        b = b * 2' + NL +
    '                while b <= -v:' + NL +
    '                    b = b * 2' + NL +
    '                v = b + v' + NL
    else s := s +
    '                v = top & v' + NL;
    s := s +
    '                return $._enum_call_(v)' + NL +
    '            rest = v' + NL +
    '            names = []' + NL +
    '            for m in $._enum_list_:' + NL +
    '                if v & m._value_:' + NL +
    '                    names.append(m._name_)' + NL +
    '                    rest = rest & ~m._value_' + NL;
    if bound = 'KEEP' then
      s := s +
    '            if rest and names:' + NL +
    '                names.append(str(rest))' + NL;
    s := s +
    '            if names:' + NL +
    '                m = $("|".join(names), v)' + NL +
    '            else:' + NL +
    '                m = $(None, v)' + NL +
    '            $._enum_all_.append(m)' + NL +
    '            return m' + NL;
  end;
  if missing then
    s := s +
    '        r = $._missing_(v)' + NL +
    '        if r is not None:' + NL +
    '            return r' + NL;
  s := s +
    '        raise ValueError(repr(v) + " is not a valid @")' + NL;
  if missing then
    s := s +
    '    ~staticmethod' + NL +
    '    def _enum_fresh_(v):' + NL +
    '        r = [$(None, v)]' + NL +
    '        return r[0]' + NL;
  if flag then
    s := s +
    '    ~staticmethod' + NL +
    '    def _enum_top_():' + NL +
    '        r = 0' + NL +
    '        for m in $._enum_list_:' + NL +
    '            r = r | m._value_' + NL +
    '        return r' + NL +
    '    def _enum_make_(self, v):' + NL +
    '        r = [$._enum_call_(v)]' + NL +       { a variant, as in the base }
    '        return r[0]' + NL +
    '    def _enum_mask_(self):' + NL +
    '        return ' + mask + NL;
  Result := s;
end;

{ `from enum import Enum` in the module [lo, hi) gets `nm` as well. Answers the
  tokens added in front of the caller's position. }
function PyEnumAddImport(lo, hi: Integer; const nm: AnsiString): Integer;
var i, line: Integer; b: TPyTokBuf;
begin
  Result := 0;
  i := lo;
  while i + 3 < hi do
  begin
    if PyNcIs(i, 'from') and PyNcIs(i + 1, 'enum') and (Tokens[i + 2].Kind = tkUses) then
    begin
      line := Tokens[i].Line;
      i := i + 3;
      if Tokens[i].Kind = tkLParen then Inc(i);
      PyTbInit(b);
      PyTbAdd(b, tkIdent, nm, line);
      PyTbAdd(b, tkComma, '', line);
      PyTbInsert(i, b);
      Result := b.N;
      Exit;
    end;
    Inc(i);
  end;
end;

{ Does the module [lo, hi) import `nm` by name, or everything from somewhere? }
function PyEnumImported(lo, hi: Integer; const nm: AnsiString): Boolean;
var i: Integer; inFrom: Boolean;
begin
  Result := False;
  inFrom := False;
  i := lo;
  while (i < hi) and not Result do
  begin
    if PyNcIs(i, 'from') and PyNcLineStart(i, lo) then inFrom := True
    else if (Tokens[i].Kind = tkNewline) and inFrom then inFrom := False
    else if inFrom and (Tokens[i].Kind = tkUses) then
    begin
      Inc(i);
      while (i < hi) and (Tokens[i].Kind <> tkNewline) do
      begin
        if (Tokens[i].Kind = tkStar) or PyNcIs(i, nm) then Result := True;
        Inc(i);
      end;
      inFrom := False;
    end;
    Inc(i);
  end;
end;

{ The enum module's name for the base class spelled at k, or ''. Through
  `import enum as E` and `from enum import Enum as Base` too. }
function PyEnumCanon(k, lo, hi: Integer): AnsiString;
var i: Integer; nm: AnsiString; inFrom: Boolean;
begin
  Result := '';
  nm := PyLexTokText(k);
  if Tokens[k - 1].Kind = tkDot then
  begin
    if not PyEnumIsBase(nm) then Exit;
    { not of `dns.enum.IntEnum` }
    if PyNcIs(k - 2, 'enum') and (Tokens[k - 3].Kind <> tkDot) then begin Result := nm; Exit; end;
    for i := lo to hi - 3 do
      if PyNcIs(i, 'enum') and PyNcIs(i + 1, 'as') and PyNcIs(i + 2, PyLexTokText(k - 2)) then Result := nm;
    Exit;
  end;
  inFrom := False;
  for i := lo to hi - 3 do
  begin
    if PyNcIs(i, 'from') and PyNcLineStart(i, lo) then inFrom := PyNcIs(i + 1, 'enum')
    else if Tokens[i].Kind = tkNewline then inFrom := False
    else if inFrom and (Tokens[i].Kind = tkIdent) and PyEnumIsBase(PyLexTokText(i)) then
    begin
      if PyNcIs(i + 1, 'as') then
      begin
        if PyNcIs(i + 2, nm) then Result := PyLexTokText(i);
      end
      else if PyNcIs(i, nm) then Result := nm;
    end
    else if inFrom and (Tokens[i].Kind = tkStar) and PyEnumIsBase(nm) then Result := nm;
    if Result <> '' then Exit;
  end;
end;

{ The end of the logical line at k (its tkNewline), brackets respected. }
function PyEnumLineEnd(k: Integer): Integer;
begin
  while (k < TokCount) and not (Tokens[k].Kind in [tkNewline, tkEOF, tkDedent]) do Inc(k);
  Result := k;
end;

{ A member's value, copied out of the class body, where the members and class
  attributes above it are plain names and hold plain values. }
procedure PyEnumValue(a, e: Integer; const cls, nm: AnsiString; gen: Boolean;
                      const mem, attr: array of AnsiString; nMem, nAttr: Integer;
                      var b: TPyTokBuf);
var i, j, line: Integer; hit: Boolean; g: TPyTokBuf;
begin
  i := a;
  while i < e do
  begin
    line := Tokens[i].Line;
    if ((PyNcIs(i, 'auto') and (Tokens[i - 1].Kind <> tkDot)) or
        (PyNcIs(i, 'enum') and (Tokens[i + 1].Kind = tkDot) and PyNcIs(i + 2, 'auto'))) then
    begin
      if PyNcIs(i, 'enum') then Inc(i, 2);
      if (Tokens[i + 1].Kind <> tkLParen) or (Tokens[i + 2].Kind <> tkRParen) then
        PyEnumError(i, 'auto takes no arguments');
      Inc(i, 3);
      if gen then
      begin
        { the enumeration's own _generate_next_value_ }
        PyEnumSnippet('$._enum_gen_("' + nm + '", 1, len($._enum_all_), [m._value_ for m in $._enum_all_])'#10, cls, line, g);
        j := 0;
        while (j < g.N) and (g.T[j].Kind <> tkNewline) do begin PyTbTok(b, g.T[j]); Inc(j); end;
        Continue;
      end;
      PyTbAdd(b, tkIdent, cls, line);
      PyTbAdd(b, tkDot, '', line);
      PyTbAdd(b, tkIdent, '_enum_next_', line);
      PyTbAdd(b, tkLParen, '', line);
      PyTbAdd(b, tkIdent, cls, line);
      PyTbAdd(b, tkDot, '', line);
      PyTbAdd(b, tkIdent, '_enum_all_', line);
      PyTbAdd(b, tkComma, '', line);
      PyTbAdd(b, tkString, nm, line);
      PyTbAdd(b, tkRParen, '', line);
      Continue;
    end;
    hit := False;
    if (Tokens[i].Kind = tkIdent) and (Tokens[i - 1].Kind <> tkDot) and
       (Tokens[i + 1].Kind <> tkAssign) then
    begin
      for j := 0 to nMem - 1 do
        if not hit and PyNcIs(i, mem[j]) then
        begin
          hit := True;
          PyTbAdd(b, tkIdent, cls, line);
          PyTbAdd(b, tkDot, '', line);
          PyTbTok(b, Tokens[i]);
          PyTbAdd(b, tkDot, '', line);
          PyTbAdd(b, tkIdent, '_value_', line);
        end;
      for j := 0 to nAttr - 1 do
        if not hit and PyNcIs(i, attr[j]) then
        begin
          hit := True;
          PyTbAdd(b, tkIdent, cls, line);
          PyTbAdd(b, tkDot, '', line);
          PyTbTok(b, Tokens[i]);
        end;
    end;
    if not hit then PyTbTok(b, Tokens[i]);
    Inc(i);
  end;
end;

{ src behind dst, its `__v__` replaced by val }
procedure PyTbSplice(var dst: TPyTokBuf; const src, val: TPyTokBuf);
var i, j: Integer; mark: Boolean;
begin
  for i := 0 to src.N - 1 do
  begin
    mark := (src.T[i].Kind = tkIdent) and (src.T[i].SLen = 5);
    if mark then
      for j := 0 to 4 do
        if TokChars[src.T[i].SOffset + j] <> '__v__'[j + 1] then mark := False;
    if mark then PyTbCat(dst, val) else PyTbTok(dst, src.T[i]);
  end;
end;

{ Is [a, e) one parenthesised tuple, `(1, "x")`? }
function PyEnumIsTuple(a, e: Integer): Boolean;
var i, br: Integer; comma: Boolean;
begin
  Result := False;
  if (a >= e) or (Tokens[a].Kind <> tkLParen) or (Tokens[e - 1].Kind <> tkRParen) then Exit;
  br := 0;
  comma := False;
  for i := a to e - 1 do
  begin
    if Tokens[i].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
    else if Tokens[i].Kind in [tkRParen, tkRBrack, tkEnd] then
    begin
      Dec(br);
      if (br = 0) and (i < e - 1) then Exit;
    end
    else if (Tokens[i].Kind = tkComma) and (br = 1) then comma := True;
  end;
  Result := comma;
end;

{ `__new__(cls, code, text)` of an enumeration, whose def is at k, as a method that
  the member made without it is given to: its first parameter is the o of
  `o = object.__new__(cls)`, which goes, as `return o` does. }
function PyEnumNew(k: Integer): Boolean;
var e, i, j: Integer; o, cp: AnsiString;
begin
  Result := False;
  e := PyNcEnd(k);
  if (e < 0) or (Tokens[k + 3].Kind <> tkIdent) then Exit;
  cp := PyLexTokText(k + 3);
  i := k + 4;
  while (i < e) and not PyNcIs(i, '__new__') and not PyNcIs(i, 'pynew_raw') do Inc(i);
  j := i;
  while (j > k) and not (Tokens[j].Kind in [tkNewline, tkIndent]) do Dec(j);
  if (i >= e) or (Tokens[j + 1].Kind <> tkIdent) or (Tokens[j + 2].Kind <> tkAssign) then Exit;
  o := PyLexTokText(j + 1);
  while Tokens[i].Kind <> tkNewline do Inc(i);
  RemoveTokens(j + 1, i - j);
  e := PyNcEnd(k);
  i := j + 1;
  while i < e - 1 do
  begin
    if (Tokens[i].Kind = tkExit) and PyNcIs(i + 1, o) and (Tokens[i + 2].Kind = tkNewline) then
      RemoveTokens(i + 1, 1);
    if PyNcIs(i, cp) and (Tokens[i - 1].Kind <> tkDot) then Exit;
    if PyNcIs(i, o) and (Tokens[i - 1].Kind <> tkDot) then PyNcSetName(i, 'self');
    Inc(i);
  end;
  PyNcSetName(k + 3, 'self');
  PyNcSetName(k + 1, '_enum_new_');
  Result := True;
end;

{ The classmethods of the memberless enumerations above go into the one with
  members too: there `for m in cls` can be told which class that is. Those the
  body [lo, hi) defines itself stay its own. }
procedure PyEnumInherit(row, lo, hi: Integer; var b: TPyTokBuf);
var c, k, e, m, i: Integer; own: Boolean;
begin
  while row >= 0 do
  begin
    c := 0;
    while (c < TokCount - 1) and not ((Tokens[c].Kind = tkClass) and
          PyNcIs(c + 1, PyEnumName[row]) and (Tokens[c + 2].Kind = tkLParen) and
          (PasSrcOfTok(c) = PyEnumPath[row])) do Inc(c);
    if c >= TokCount - 1 then Exit;
    e := PyNcEnd(c);
    k := c;
    while k < e - 3 do
    begin
      if (Tokens[k].Kind = tkAt) and PyNcIs(k + 1, 'classmethod') and
         (Tokens[k + 2].Kind = tkNewline) and (Tokens[k + 3].Kind = tkFunction) then
      begin
        m := PyNcEnd(k + 3);
        if m < 0 then Exit;
        own := False;
        for i := lo to hi - 1 do
          if (Tokens[i].Kind = tkFunction) and PyNcIs(i + 1, PyLexTokText(k + 4)) then own := True;
        for i := 0 to b.N - 2 do
          if (b.T[i].Kind = tkFunction) and (b.T[i + 1].SLen = Tokens[k + 4].SLen) and
             (b.T[i + 1].SOffset = Tokens[k + 4].SOffset) then own := True;
        if not own then PyTbPool(b, k, m);
        k := m;
      end
      else Inc(k);
    end;
    row := PyEnumParent[row];
  end;
end;

{ Rewrite the enumeration whose `class` token is c, in the module that starts at
  lo. base is the token of its Enum base (or of the memberless enumeration it
  extends, `parent` then being that one's row). }
procedure PyEnumRewrite(c, lo, base, parent: Integer);
var cls, nm, bnm, mix, bound, checks: AnsiString; line, e, k, le, eq, d, row, i, bodyStart, colon: Integer;
    nMem, nAttr: Integer; unique, missing, own, gen, hasNew: Boolean;
    mem, attr: array of AnsiString;
    after, val, one, vb: TPyTokBuf;
begin
  cls := PyLexTokText(c + 1);
  line := Tokens[c].Line;
  if PyEnumCount >= MAX_PYENUM then PyEnumError(c, 'too many enumerations');
  row := PyEnumCount;
  PyEnumName[row] := cls;
  PyEnumPath[row] := PasSrcOfTok(c);
  PyEnumMembers[row] := False;
  PyEnumInit[row] := False;
  PyEnumMissing[row] := False;
  PyEnumFlag[row] := False;
  PyEnumParent[row] := parent;
  if parent >= 0 then bnm := PyLexTokText(base)
  else bnm := PyEnumCanon(base, lo, PyLexedRangeEnd(lo));
  if parent >= 0 then
  begin
    if PyEnumMembers[parent] then
      PyEnumError(c, cls + ' cannot extend ' + bnm + ', an enumeration with members');
    PyEnumInit[row] := PyEnumInit[parent];
    PyEnumMissing[row] := PyEnumMissing[parent];
    PyEnumFlag[row] := PyEnumFlag[parent];
  end
  else
    PyEnumFlag[row] := (bnm = 'Flag') or (bnm = 'IntFlag');
  Inc(PyEnumCount);

  { `class C(str, Enum)`: the mixed-in type picks another base class }
  mix := '';
  k := c + 3;
  while (Tokens[k].Kind <> tkRParen) and (k < TokCount) do
  begin
    if PyNcIs(k, 'str') and (k <> base) then mix := '_StrMix'
    else if PyNcIs(k, 'float') and (k <> base) then mix := '_FloatMix'
    else if PyNcIs(k, 'int') and (k <> base) then mix := '_IntMix'
    else if PyNcIs(k, 'bytes') then
      PyEnumError(k, 'only int, float and str can be mixed into an enumeration');
    if (mix <> '') and (k < base) and (Tokens[k + 1].Kind = tkComma) and
       (PyNcIs(k, 'str') or PyNcIs(k, 'int') or PyNcIs(k, 'float')) then
    begin
      RemoveTokens(k, 2);
      Dec(base, 2);
      Continue;
    end;
    Inc(k);
  end;
  if (mix <> '') or (bnm = 'IntEnum') or (bnm = 'StrEnum') or (bnm = 'IntFlag') then PyEnumMixed := True;
  if (mix <> '') and (parent < 0) and (bnm = 'Enum') then
  begin
    PyNcSetName(base, mix);
    if Tokens[base - 1].Kind <> tkDot then
    begin
      i := PyEnumAddImport(lo, c, mix);
      if i = 0 then PyEnumError(c, 'no `from enum import` above ' + cls);
      Inc(c, i);
    end;
  end;

  bound := 'STRICT';
  if bnm = 'IntFlag' then bound := 'KEEP';
  k := c + 3;
  while (Tokens[k].Kind <> tkRParen) and (k < TokCount) do
  begin
    if PyNcIs(k, 'boundary') and (Tokens[k + 1].Kind = tkAssign) then
    begin
      i := k + 2;
      while not (Tokens[i].Kind in [tkComma, tkRParen]) do Inc(i);
      bound := PyLexTokText(i - 1);
      if Tokens[k - 1].Kind = tkComma then Dec(k);
      RemoveTokens(k, i - k);
      Continue;
    end;
    Inc(k);
  end;

  { `@unique` and `@verify(UNIQUE, CONTINUOUS)` are asked behind the members }
  unique := False;
  checks := '';
  k := c;
  while (k - 3 >= lo) and (Tokens[k - 1].Kind = tkNewline) do
  begin
    i := k - 2;
    while (i > lo) and not (Tokens[i - 1].Kind in [tkNewline, tkIndent, tkDedent]) do Dec(i);
    if Tokens[i].Kind <> tkAt then Break;
    if PyNcIs(k - 2, 'unique') then
    begin
      unique := True;
      d := k - i;
      RemoveTokens(i, d);
      Dec(c, d);
    end
    else if ((PyNcIs(i + 1, 'verify') and (Tokens[i + 2].Kind = tkLParen)) or
             (PyNcIs(i + 1, 'enum') and PyNcIs(i + 3, 'verify') and (Tokens[i + 4].Kind = tkLParen))) then
    begin
      for d := i + 2 to k - 2 do
        if PyNcIs(d, 'UNIQUE') or PyNcIs(d, 'CONTINUOUS') or PyNcIs(d, 'NAMED_FLAGS') then
          checks := checks + '$._enum_check_($._enum_names_, "@", "' + PyLexTokText(d) + '")'#10;
      d := k - i;
      RemoveTokens(i, d);
      Dec(c, d);
    end;
    k := i;
  end;

  e := PyNcEnd(c);
  if e < 0 then
  begin
    { `class E(Enum): pass` keeps no body to rewrite }
    Exit;
  end;
  colon := c;
  while Tokens[colon].Kind <> tkColon do Inc(colon);
  bodyStart := colon + 3;
  { is there a member at all? }
  SetLength(mem, 0); SetLength(attr, 0);
  nMem := 0; nAttr := 0;
  missing := PyEnumMissing[row];
  d := 0;
  for k := bodyStart to e - 2 do
    if Tokens[k].Kind = tkIndent then Inc(d)
    else if Tokens[k].Kind = tkDedent then Dec(d)
    else if (d = 0) and (Tokens[k].Kind = tkFunction) and PyNcIs(k + 1, '__init__') then
      PyEnumInit[row] := True;
  { `OK = 200, "fine"`: with its brackets. `self._value_ = v` is .value too, _name_ .name. }
  k := bodyStart;
  d := 0;
  while k < e - 2 do
  begin
    if Tokens[k].Kind = tkIndent then Inc(d)
    else if Tokens[k].Kind = tkDedent then Dec(d)
    else if (d = 0) and (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkAssign) and PyNcLineStart(k, c) then
    begin
      le := PyEnumLineEnd(k);
      i := k + 2;
      while (i < le) and (Tokens[i].Kind <> tkComma) do
        if Tokens[i].Kind in [tkLParen, tkLBrack, tkBegin] then i := PySubClose(i) + 1 else Inc(i);
      if i < le then
      begin
        PyTbInit(one);
        PyTbAdd(one, tkRParen, '', Tokens[k].Line);
        PyTbInsert(le, one);
        PyTbInit(one);
        PyTbAdd(one, tkLParen, '', Tokens[k].Line);
        PyTbInsert(k + 2, one);
        Inc(e, 2);
      end;
    end
    else if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkDot) and (PyNcIs(k + 2, '_value_') or PyNcIs(k + 2, '_name_')) and
            (Tokens[k + 3].Kind = tkAssign) and PyNcLineStart(k, c) then
    begin
      PyTbInit(one);
      PyTbTok(one, Tokens[k]);
      PyTbAdd(one, tkDot, '', Tokens[k].Line);
      if PyNcIs(k + 2, '_name_') then PyTbAdd(one, tkIdent, 'name', Tokens[k].Line)
      else PyTbAdd(one, tkIdent, 'value', Tokens[k].Line);
      PyTbAdd(one, tkAssign, '', Tokens[k].Line);
      PyTbInsert(k, one);
      Inc(e, 4);
      Inc(k, 7);
    end;
    Inc(k);
  end;
  { before the members are read: auto() asks for it }
  gen := False;
  hasNew := False;
  k := bodyStart;
  d := 0;
  while k < e - 2 do
  begin
    if Tokens[k].Kind = tkIndent then Inc(d)
    else if Tokens[k].Kind = tkDedent then Dec(d)
    else if (d = 0) and (Tokens[k].Kind = tkFunction) and PyNcIs(k + 1, '_generate_next_value_') then
    begin
      gen := True;
      PyNcSetName(k + 1, '_enum_gen_');
      if not ((Tokens[k - 1].Kind = tkNewline) and PyNcIs(k - 2, 'staticmethod')) then
      begin
        PyTbInit(one);
        PyTbAdd(one, tkAt, '', Tokens[k].Line);
        PyTbAdd(one, tkIdent, 'staticmethod', Tokens[k].Line);
        PyTbAdd(one, tkNewline, '', Tokens[k].Line);
        PyTbInsert(k, one);
        Inc(k, 3);
        Inc(e, 3);
      end;
    end
    else if (d = 0) and (Tokens[k].Kind = tkFunction) and PyNcIs(k + 1, '__new__') then
    begin
      i := TokCount;
      if PyNcIs(k - 2, 'staticmethod') and (Tokens[k - 3].Kind = tkAt) then
      begin
        Dec(k, 3);
        RemoveTokens(k, 3);
      end;
      if not PyEnumNew(k) then
        PyEnumError(k, 'this __new__ in an enumeration is not supported: `o = object.__new__(cls)`, stores into o, `return o` is');
      Inc(e, TokCount - i);
      hasNew := True;
    end;
    Inc(k);
  end;
  PyTbInit(after);
  k := bodyStart;
  while k < e - 1 do
  begin
    if Tokens[k].Kind in [tkNewline, tkIndent] then begin Inc(k); Continue; end;
    if Tokens[k].Kind in [tkFunction, tkClass] then
    begin
      own := Tokens[k].Kind = tkFunction;
      if own and PyNcIs(k + 1, '__init__') then
        PyNcSetName(k + 1, '_enum_init_')
      else if own and PyNcIs(k + 1, '_missing_') then
      begin
        missing := True;
        PyEnumMissing[row] := True;
        { `m = int.__new__(cls, value)`: a member without a name }
        i := k + 2;
        while (i < e - 6) and (i < PyNcEnd(k)) do
        begin
          if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkDot) and PyNcIs(i + 2, '__new__') and
             (Tokens[i + 3].Kind = tkLParen) and PyNcIs(i + 4, 'cls') and
             (PyNcIs(i, 'int') or PyNcIs(i, 'str') or PyNcIs(i, 'object')) then
          begin
            PyNcSetName(i, 'cls');
            PyNcSetName(i + 2, '_enum_fresh_');
            if Tokens[i + 5].Kind = tkComma then begin RemoveTokens(i + 4, 2); Dec(e, 2); end
            else PyNcSetName(i + 4, 'None');
          end;
          Inc(i);
        end;
      end;
      i := PyNcEnd(k);
      if i < 0 then k := PyEnumLineEnd(k) else k := i;
      Continue;
    end;
    le := PyEnumLineEnd(k);
    eq := -1;
    if Tokens[k].Kind = tkIdent then
    begin
      if Tokens[k + 1].Kind = tkAssign then eq := k + 1
      else if (Tokens[k + 1].Kind = tkColon) then
      begin
        i := PyNcAnnColon(k, le);
        while (i < le) and (Tokens[i].Kind <> tkAssign) do Inc(i);
        if i < le then eq := i;
      end
      else if Tokens[k + 1].Kind = tkComma then
        PyEnumError(k, 'a member needs its own line, `NAME = value`');
    end;
    if eq < 0 then begin k := le + 1; Continue; end;
    nm := PyLexTokText(k);
    { `B = nonmember(3)` stays the attribute it says, `D = member(4)` is one }
    i := eq + 1;
    if PyNcIs(i, 'enum') and (Tokens[i + 1].Kind = tkDot) then Inc(i, 2);
    if (PyNcIs(i, 'nonmember') or PyNcIs(i, 'member')) and (Tokens[i + 1].Kind = tkLParen) and
       (PySubClose(i + 1) = le - 1) then
    begin
      own := PyNcIs(i, 'nonmember');
      RemoveTokens(eq + 1, i - eq);          { its brackets stay }
      Dec(e, i - eq);
      Dec(le, i - eq);
      if own then
      begin
        if nAttr > High(attr) then SetLength(attr, nAttr * 2 + 8);
        attr[nAttr] := nm;
        Inc(nAttr);
        k := le + 1;
        Continue;
      end;
    end;
    if (Length(nm) > 2) and (nm[1] = '_') and
       ((nm[2] = '_') or (nm[Length(nm)] = '_') or (Pos('__', nm) > 2)) then
    begin
      { __slots__, _ignore_, __private (by now _Cls__private): no member }
      if nAttr > High(attr) then SetLength(attr, nAttr * 2 + 8);
      attr[nAttr] := nm;
      Inc(nAttr);
      k := le + 1;
      Continue;
    end;
    for i := eq + 1 to le - 1 do
      if (Tokens[i].Kind = tkAssign) and (Tokens[i - 1].Kind = tkIdent) and
         (Tokens[i - 2].Kind = tkAssign) then
        PyEnumError(k, 'a member needs its own line, `NAME = value`');
    if PyNcIs(eq + 1, 'property') or PyNcIs(eq + 1, 'staticmethod') or
       PyNcIs(eq + 1, 'classmethod') or PyNcIs(eq + 1, 'lambda') then
    begin
      k := le + 1;
      Continue;
    end;
    PyEnumMembers[row] := True;

    { behind the class: Cls.NM = Cls._enum_add_(Cls("NM", (value))) }
    line := Tokens[k].Line;
    PyTbInit(val);
    PyEnumValue(eq + 1, le, cls, nm, gen, mem, attr, nMem, nAttr, val);
    PyEnumSnippet('$.' + nm + ' = $._enum_add_($("' + nm + '", (__v__)))'#10, cls, line, one);
    PyTbSplice(after, one, val);
    if hasNew then
    begin
      PyTbInit(vb);
      if PyEnumIsTuple(eq + 1, le) then
        for i := 1 to val.N - 2 do PyTbTok(vb, val.T[i])
      else PyTbCat(vb, val);
      PyEnumSnippet('$.' + nm + '._enum_new_(__v__)'#10, cls, line, one);
      PyTbSplice(after, one, vb);
    end;
    if PyEnumInit[row] then
    begin
      if PyEnumIsTuple(eq + 1, le) then
      begin
        { __init__(self, mass, radius) gets the tuple's items }
        PyTbInit(vb);
        for i := 1 to val.N - 2 do PyTbTok(vb, val.T[i]);
        PyEnumSnippet('$.' + nm + '._enum_init_(__v__)'#10, cls, line, one);
        PyTbSplice(after, one, vb);
      end
      else
      begin
        PyEnumSnippet('$.' + nm + '._enum_init_($.' + nm + '._value_)'#10, cls, line, one);
        PyTbCat(after, one);
      end;
    end;
    if nMem > High(mem) then SetLength(mem, nMem * 2 + 16);
    mem[nMem] := nm;
    Inc(nMem);
    { ..and in the class a slot for it: NM = None }
    Tokens[k + 1].Kind := tkAssign;
    Tokens[k + 2].Kind := tkNil;
    Tokens[k + 2].IVal := 0;
    Tokens[k + 2].SLen := 0;
    d := le - (k + 3);
    if d > 0 then RemoveTokens(k + 3, d);
    Dec(e, d);
    k := k + 4;
  end;
  if not PyEnumMembers[row] then Exit;
  if unique then
  begin
    PyEnumSnippet('$._enum_unique_()'#10, cls, Tokens[c].Line, one);
    PyTbCat(after, one);
  end;
  if checks <> '' then
  begin
    PyEnumSnippet(checks, cls, Tokens[c].Line, one);
    PyTbCat(after, one);
  end;
  PyTbInsert(e, after);
  PyEnumSnippet(PyEnumClassText(PyEnumFlag[row], bound, missing), cls, Tokens[c].Line, one);
  { the body of the snippet's class: past its INDENT, short of its DEDENT }
  i := 0;
  while one.T[i].Kind <> tkIndent do Inc(i);
  PyTbInit(vb);
  Inc(i);
  while i < one.N - 1 do begin PyTbTok(vb, one.T[i]); Inc(i); end;
  PyEnumInherit(parent, bodyStart, e, vb);
  PyTbInsert(e - 1, vb);
end;

{ The enumerations of one module. True when it found one that was unknown. }
function PyEnumClassesOf(lo: Integer): Boolean;
var i, k, hi, base, parent, br: Integer; nm: AnsiString;
begin
  Result := False;
  i := lo;
  while i < PyLexedRangeEnd(lo) - 3 do
  begin
    if (Tokens[i].Kind = tkClass) and PyNcLineStart(i, lo) and (Tokens[i + 1].Kind = tkIdent) and
       (Tokens[i + 2].Kind = tkLParen) and (PyEnumIn(PyLexTokText(i + 1), PasSrcOfTok(i)) < 0) then
    begin
      hi := PyLexedRangeEnd(lo);
      base := -1; parent := -1;
      br := 1;
      k := i + 3;
      while (k < hi) and (br > 0) do
      begin
        if Tokens[k].Kind = tkLParen then Inc(br)
        else if Tokens[k].Kind = tkRParen then Dec(br)
        else if (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind in [tkComma, tkRParen]) then
        begin
          nm := PyLexTokText(k);
          if PyEnumCanon(k, lo, hi) <> '' then base := k
          else if PyEnumFind(nm) >= 0 then
          begin
            if Tokens[k - 1].Kind = tkDot then parent := PyEnumDotted(nm, k - 2, lo, hi)
            else parent := PyEnumRow(nm, lo, hi, 0);
            if parent >= 0 then base := k else parent := -1;
          end;
        end;
        Inc(k);
      end;
      if base >= 0 then
      begin
        PyEnumRewrite(i, lo, base, parent);
        Result := True;
      end;
    end;
    Inc(i);
  end;
end;

{ A builtin or library routine that walks its argument. }
function PyEnumWalks(k: Integer): Boolean;
begin
  Result := PyNcIs(k, 'list') or PyNcIs(k, 'tuple') or PyNcIs(k, 'set') or
    PyNcIs(k, 'frozenset') or PyNcIs(k, 'sorted') or PyNcIs(k, 'len') or
    PyNcIs(k, 'enumerate') or PyNcIs(k, 'iter') or PyNcIs(k, 'reversed') or
    PyNcIs(k, 'zip') or PyNcIs(k, 'map') or PyNcIs(k, 'filter') or PyNcIs(k, 'min') or
    PyNcIs(k, 'max') or PyNcIs(k, 'any') or PyNcIs(k, 'all') or PyNcIs(k, 'sum') or
    PyNcIs(k, 'choice') or PyNcIs(k, 'sample') or PyNcIs(k, 'extend') or
    PyNcIs(k, 'update') or PyNcIs(k, 'chain') or PyNcIs(k, 'cycle') or
    PyNcIs(k, 'fromkeys') or PyNcIs(k, 'product') or PyNcIs(k, 'combinations');
end;

{ How is the class named at i asked? 0 as a class, 1 walked, 2 `x in Cls`,
  3 called with a value, 4 subscripted, 5 Cls.__members__ }
function PyEnumUse(i, lo: Integer): Integer;
var k, br: Integer; comma: Boolean;
begin
  Result := 0;
  if Tokens[i - 1].Kind in [tkClass, tkFunction, tkUses] then Exit;
  if (Tokens[i + 1].Kind = tkDot) and PyNcIs(i + 2, '__members__') then
  begin
    Result := 5;
    Exit;
  end;
  if Tokens[i + 1].Kind = tkLBrack then begin Result := 4; Exit; end;
  if Tokens[i + 1].Kind = tkLParen then
  begin
    { the pass's own Cls("NAME", (value)) }
    br := 0;
    comma := False;
    k := i + 1;
    repeat
      if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
      else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
      else if (Tokens[k].Kind = tkComma) and (br = 1) then comma := True;
      Inc(k);
    until (br = 0) or (k >= TokCount);
    if not comma then Result := 3;
    Exit;
  end;
  if not (Tokens[i + 1].Kind in [tkColon, tkComma, tkRParen, tkRBrack, tkEnd, tkNewline, tkAnd,
          tkOr, tkIf]) and not ((Tokens[i + 1].Kind = tkIdent) and
          (PyNcIs(i + 1, 'for') or PyNcIs(i + 1, 'if') or PyNcIs(i + 1, 'else'))) then Exit;
  k := i;
  { past `shapes.` of shapes.Color }
  while (Tokens[k - 1].Kind = tkDot) and (Tokens[k - 2].Kind = tkIdent) do Dec(k, 2);
  if Tokens[k - 1].Kind = tkIn then
  begin
    Result := 2;
    Dec(k, 2);
    while (k > lo) and (Tokens[k].Kind in [tkIdent, tkComma, tkLParen, tkRParen, tkDot]) do
    begin
      if PyNcIs(k, 'for') then begin Result := 1; Exit; end;
      if PyNcIs(k, 'if') or PyNcIs(k, 'return') then Exit;
      Dec(k);
    end;
    Exit;
  end;
  if (Tokens[k - 1].Kind = tkStar) and (Tokens[k - 2].Kind in [tkComma, tkLParen, tkLBrack, tkBegin]) then
  begin
    Result := 1;
    Exit;
  end;
  { an argument of a routine that walks it, but not a keyword's value }
  if not (Tokens[k - 1].Kind in [tkLParen, tkComma]) then Exit;
  br := 0;
  Dec(k);
  while (k > lo) and not (Tokens[k].Kind in [tkNewline, tkIndent, tkDedent]) do
  begin
    if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(br)
    else if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then
    begin
      if br = 0 then
      begin
        if (Tokens[k].Kind = tkLParen) and PyEnumWalks(k - 1) then Result := 1;
        Exit;
      end;
      Dec(br);
    end;
    Dec(k);
  end;
end;

procedure PyEnumCallTail(at: Integer; const nm: AnsiString; call: Boolean);
var b: TPyTokBuf; line: Integer;
begin
  line := Tokens[at - 1].Line;
  PyTbInit(b);
  PyTbAdd(b, tkDot, '', line);
  PyTbAdd(b, tkIdent, nm, line);
  if call then
  begin
    PyTbAdd(b, tkLParen, '', line);
    PyTbAdd(b, tkRParen, '', line);
  end;
  PyTbInsert(at, b);
end;

{ What the module at lo asks of the enumerations it can name. }
procedure PyEnumUsesOf(lo: Integer);
var i, k, r, br, u, hi, cEnd: Integer; inCls: AnsiString; known: array of Integer;
begin
  hi := PyLexedRangeEnd(lo);
  { by the first enumeration of the name: 0 not asked yet, -1 no enumeration
    here, else the row of the one it is here, + 1 }
  SetLength(known, PyEnumCount);
  for i := 0 to PyEnumCount - 1 do known[i] := 0;
  inCls := '';
  cEnd := -1;
  i := lo + 1;
  while i < PyLexedRangeEnd(lo) - 1 do
  begin
    if (Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) then
    begin
      r := PyEnumFind(PyLexTokText(i + 1));
      if r >= 0 then r := PyEnumIn(PyLexTokText(i + 1), PasSrcOfTok(i));
      if r >= 0 then if PyEnumMembers[r] then
      begin
        inCls := PyEnumName[r];
        cEnd := PyNcEnd(i);
      end;
    end;
    if i >= cEnd then inCls := '';
    if Tokens[i].Kind = tkIdent then
    begin
      { `cls` in an enumeration with members is that class: nothing derives from it }
      if (inCls <> '') and PyNcIs(i, 'cls') and not (Tokens[i + 1].Kind in [tkComma, tkRParen, tkColon]) and
         (Tokens[i - 1].Kind <> tkDot) then PyNcSetName(i, inCls)
      else if (inCls <> '') and PyNcIs(i, 'cls') and (Tokens[i - 1].Kind = tkIn) then
        PyNcSetName(i, inCls)
      else if (inCls <> '') and PyNcIs(i, 'cls') and
              (Tokens[i - 1].Kind = tkLParen) and PyEnumWalks(i - 2) then
        PyNcSetName(i, inCls);
      if PyEnumIsBase(PyLexTokText(i)) and (Tokens[i + 1].Kind = tkLParen) and
         (Tokens[i - 1].Kind in [tkAssign, tkDot]) and (Tokens[i + 2].Kind = tkString) and
         (Tokens[i + 3].Kind = tkComma) and (PyEnumCanon(i, lo, hi) <> '') then
        PyEnumError(i, 'the functional form ' + PyLexTokText(i) + '("Name", ..) is not supported; '
                       + 'write a class');
      r := PyEnumFind(PyLexTokText(i));
      if r >= 0 then
        if Tokens[i - 1].Kind <> tkDot then
        begin
          if known[r] = 0 then
          begin
            known[r] := PyEnumRow(PyEnumName[r], lo, PyLexedRangeEnd(lo), 0) + 1;
            if known[r] <= 0 then known[r] := -1;
          end;
          r := known[r] - 1;
        end
        else if (Tokens[i - 2].Kind = tkIdent) and (PyNameIsImportedModule(PyLexTokText(i - 2), lo, PyLexedRangeEnd(lo)) or
                PyEnumPathImported(i, lo)) then
          r := PyEnumDotted(PyEnumName[r], i - 2, lo, PyLexedRangeEnd(lo))
        else r := -1;
      if r >= 0 then
      begin
        if PyEnumMembers[r] then
        begin
          u := PyEnumUse(i, lo);
          case u of
            1: PyEnumCallTail(i + 1, '_enum_iter_', True);
            2: PyEnumCallTail(i + 1, '_enum_has_', True);
            3: begin
                 { `Color(value=2)` }
                 if PyNcIs(i + 2, 'value') and (Tokens[i + 3].Kind = tkAssign) then RemoveTokens(i + 2, 2);
                 PyEnumCallTail(i + 1, '_enum_call_', False);
               end;
            4:
              begin
                br := 0;
                k := i + 1;
                repeat
                  if Tokens[k].Kind = tkLBrack then Inc(br)
                  else if Tokens[k].Kind = tkRBrack then Dec(br);
                  Inc(k);
                until (br = 0) or (k >= TokCount);
                Tokens[k - 1].Kind := tkRParen;
                Tokens[i + 1].Kind := tkLParen;
                PyEnumCallTail(i + 1, '_enum_item_', False);
              end;
            5: PyNcSetName(i + 2, '_enum_names_');
          end;
        end;
      end;
    end;
    Inc(i);
  end;
end;

procedure PyEnumIsInst(lo: Integer);
{ `isinstance(x, int)` where a member of an IntEnum may turn up: the run time
  looks at the object. With other types in the tuple, x a name or a path, it is
  `(isinstance(x, (int, C)) or pyis_mix(x, " int "))`. }
var i, k, c, m, hi: Integer; nms, nm: AnsiString; path, only: Boolean; b: TPyTokBuf;
begin
  hi := PyLexedRangeEnd(lo);
  for i := lo + 1 to hi - 1 do
    if (Tokens[i].Kind = tkClass) and PyNcIs(i + 1, '_IntMix') then Exit;
  for i := hi - 4 downto lo + 1 do
    if PyNcIs(i, 'isinstance') and (Tokens[i + 1].Kind = tkLParen) and (Tokens[i - 1].Kind <> tkDot) then
    begin
      c := PySubClose(i + 1);
      m := PySubTop(i + 2, c, tkComma, '');
      if m < 0 then Continue;
      nms := ' ';
      only := True;
      for k := m + 1 to c - 1 do
        if Tokens[k].Kind = tkIdent then
        begin
          nm := PyLexTokText(k);
          if ((nm = 'int') or (nm = 'str') or (nm = 'float')) and (Tokens[k - 1].Kind <> tkDot) then nms := nms + nm + ' '
          else only := False;
        end;
      if nms = ' ' then Continue;
      PyTbInit(b);
      if only then
      begin
        PyTbAdd(b, tkString, nms, Tokens[i].Line);
        RemoveTokens(m + 1, c - m - 1);
        PyTbInsert(m + 1, b);
        PyNcSetName(i, 'pyis_mix');
        Continue;
      end;
      path := True;
      for k := i + 2 to m - 1 do
        if not (Tokens[k].Kind in [tkIdent, tkDot]) then path := False;
      if not path then Continue;
      PyTbAdd(b, tkOr, '', Tokens[i].Line);
      PyTbAdd(b, tkIdent, 'pyis_mix', Tokens[i].Line);
      PyTbAdd(b, tkLParen, '', Tokens[i].Line);
      for k := i + 2 to m - 1 do PyTbTok(b, Tokens[k]);
      PyTbAdd(b, tkComma, '', Tokens[i].Line);
      PyTbAdd(b, tkString, nms, Tokens[i].Line);
      PyTbAdd(b, tkRParen, '', Tokens[i].Line);
      PyTbAdd(b, tkRParen, '', Tokens[i].Line);
      PyTbInsert(c + 1, b);
      PyTbInit(b);
      PyTbAdd(b, tkLParen, '', Tokens[i].Line);
      PyTbInsert(i, b);
    end;
end;

procedure PyEnumLateUses(lo: Integer);
{ The same for a library module lexed at its import, after PyEnumLower. }
begin
  if (PyEnumCount = 0) and not PyEnumMixed then Exit;
  if PyEnumCount > 0 then PyEnumUsesOf(lo);
  if PyEnumMixed then PyEnumIsInst(lo);
end;

procedure PyEnumLower;
{ Nothing to do unless some module imports enum and the program has no enum.py
  of its own. }
var m, idx, lo, hi, mainEnd: Integer; found: Boolean; path: AnsiString;
begin
  for m := 0 to PasSrcRangeCount - 1 do
  begin
    path := KeyStrs[PasSrcRangeId[m]];
    if (path = 'enum.py') or
       ((Length(path) >= 8) and (Copy(path, Length(path) - 7, 8) = '/enum.py')) then
      { dns/enum.py is dns.enum, which imports the real one }
      if (path = 'enum.py') or not PySourceExists(Copy(path, 1, Length(path) - 7) + '__init__.py') then Exit;
  end;
  found := False;
  idx := 0;
  while PyPyRangeAt(idx, lo, hi) and not found do
  begin
    for m := lo + 1 to hi - 1 do
      if PyNcIs(m, 'enum') and ((Tokens[m - 1].Kind in [tkUses, tkComma]) or PyNcIs(m - 1, 'from')) then
        found := True
      { its header objects are classes over str, in modules lexed after this }
      else if PyNcIs(m, 'email') and ((Tokens[m - 1].Kind in [tkUses, tkComma]) or PyNcIs(m - 1, 'from')) then
        PyEnumMixed := True;
    Inc(idx);
  end;
  mainEnd := PyLexedRangeEnd(0);
  if not found then
  begin
    if not PyEnumMixed then Exit;
    idx := 0;                          { a class over str, int or float (PySubValues) }
    while PyPyRangeAt(idx, lo, hi) do
    begin
      PyEnumIsInst(lo);
      Inc(idx);
    end;
    Inc(MainProgramTokCount, PyLexedRangeEnd(0) - mainEnd);
    Exit;
  end;
  { a class may extend a memberless enumeration of a module lexed after its own }
  repeat
    found := False;
    idx := 0;
    while PyPyRangeAt(idx, lo, hi) do
    begin
      if PyEnumClassesOf(lo) then found := True;
      Inc(idx);
    end;
  until not found;
  idx := 0;
  while PyPyRangeAt(idx, lo, hi) do
  begin
    PyEnumUsesOf(lo);
    if PyEnumMixed then PyEnumIsInst(lo);
    Inc(idx);
  end;
  Inc(MainProgramTokCount, PyLexedRangeEnd(0) - mainEnd);
  if PxxDbgEnabled('n.enum') then
    for m := 0 to MainProgramTokCount - 1 do
      if Tokens[m].Kind = tkNewline then WriteLn('PXXDBG n.enum ', m, ' ', Tokens[m].Line, ' NEWLINE')
      else WriteLn('PXXDBG n.enum ', m, ' ', Tokens[m].Line, ' ', Ord(Tokens[m].Kind), ' ', PyLexTokText(m));
end;
