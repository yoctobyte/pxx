{ attrs (the packages attr and attrs), as far as a class statement says it.

      @define                       class P:
      class P:                          _pxxaf_y = field(default=2)
          x: int                        def __init__(self, x, y=_pxxat_N): ..
          y = field(default=2)          def __repr__(self): ..
                                    P.__attrs_attrs__ = _pxxat_reg(P, "define", ..)

  The package writes these methods as text and compiles that when the program
  runs. Here they are written before the program is parsed, and what they call
  is in lib/rtl/mimic__pxxats.py and its sisters, which stand in for the package.
  Where a base comes from another module its fields are not known here: the
  construction then takes anything and binds it when it runs. }

const
  PYAT_MAXF = 120;     { fields of one class }
  PYAT_PLAIN = ':object:ABC:Generic:Protocol:Hashable:Sized:Iterable:Iterator:Container:Collection:Sequence:Mapping:Callable:';

type
  TPyAtField = record
    Nm, Alias, Ty: AnsiString;
    Kw, Dflt, Init, Plain: Boolean;    { Plain: the parameter is the value }
  end;
  TPyAtClass = record
    Nm: AnsiString;
    Far, Exc, Raw, Chk, Post: Boolean;
    { Far: a base of another module; Raw: stores go round __setattr__;
      Chk: a field has a validator }
    N: Integer;
    F: array of TPyAtField;
  end;

var
  PyAtC: array of TPyAtClass;
  PyAtN: Integer = 0;
  PyAtMods: AnsiString;       { local names of the packages, `:attr:` }
  PyAtNames: AnsiString;      { names from them, `:field=field:` }

{ What the name of an attrs function at k stands for, '' when it is none. e:
  behind it. }
function PyAtMember(k: Integer; var e: Integer): AnsiString;
var w: AnsiString; p: Integer;
begin
  Result := '';
  if (Tokens[k].Kind <> tkIdent) or (Tokens[k - 1].Kind = tkDot) then Exit;
  w := PyLexTokText(k);
  if (Tokens[k + 1].Kind = tkDot) and (Tokens[k + 2].Kind = tkIdent) then
  begin
    if Pos(':' + w + ':', PyAtMods) = 0 then Exit;
    e := k + 3;
    Result := PyLexTokText(k + 2);
    Exit;
  end;
  p := Pos(':' + w + '=', PyAtNames);
  if p = 0 then Exit;
  e := k + 1;
  p := p + Length(w) + 2;
  while PyAtNames[p] <> ':' do begin AppendChar(Result, PyAtNames[p]); Inc(p); end;
end;

{ Is there a call of field() at k? open: its bracket; old: attr.ib, whose first
  argument may be the default }
function PyAtFieldCall(k: Integer; var open: Integer; var old: Boolean): Boolean;
var w: AnsiString;
begin
  w := PyAtMember(k, open);
  old := (w = 'ib') or (w = 'attrib') or (w = 'attr');
  Result := (old or (w = 'field')) and (Tokens[open].Kind = tkLParen);
end;

{ The value of `nm=..` in the call whose bracket is at `open`: 0 not there,
  1 True, 2 False, 3 something else. at: where it is }
function PyAtOpt(open: Integer; const nm: AnsiString; var at: Integer): Integer;
var k, z: Integer;
begin
  Result := 0;
  if open < 0 then Exit;
  z := PySubClose(open);
  k := open + 1;
  while k < z do
  begin
    if PyNcIs(k, nm) and (Tokens[k + 1].Kind = tkAssign) then
    begin
      at := k + 2;
      Result := 3;
      if Tokens[k + 3].Kind in [tkComma, tkRParen] then
        if Tokens[k + 2].Kind = tkTrue then Result := 1
        else if Tokens[k + 2].Kind = tkFalse then Result := 2
        else if Tokens[k + 2].Kind = tkNil then Result := 0;
      Exit;
    end;
    k := PySubTop(k, z, tkComma, '');
    if k < 0 then Exit;
    Inc(k);
  end;
end;

{ the source of the tokens from a to e, for a text in quotes }
function PyAtText(a, e: Integer): AnsiString;
var k: Integer; w: AnsiString;
begin
  Result := '';
  for k := a to e - 1 do
  begin
    w := '';
    case Tokens[k].Kind of
      tkDot: w := '.';
      tkLBrack: w := '[';
      tkRBrack: w := ']';
      tkComma: w := ', ';
      tkPipe: w := ' | ';
      tkNil: w := 'None';
      tkIdent: w := PyLexTokText(k);
      tkString: if e = a + 1 then w := PyLexTokText(k);
    end;
    Result := Result + w;
  end;
  for k := 1 to Length(Result) do
    if Result[k] in ['"', '\', #10] then begin Result := '...'; Exit; end;
end;

{ `import attr` and its like: the names, and the module that stands in }
function PyAtFace(const w: AnsiString): AnsiString;
begin
  Result := '';
  if w = 'attr' then Result := '_pxxats' else if w = 'attrs' then Result := '_pxxatn';
end;

function PyAtSub(const w: AnsiString): Boolean;
begin
  PyAtSub := (w = 'validators') or (w = 'converters') or (w = 'setters') or (w = 'filters') or (w = 'exceptions');
end;

procedure PyAtScan(lo: Integer; var any: Boolean);
var i, k: Integer; w: AnsiString;
begin
  any := False;
  PyAtMods := ':';
  PyAtNames := ':';
  i := lo;
  while i < TokCount - 3 do
  begin
    if PyNcIs(i, 'from') and (PyAtFace(PyLexTokText(i + 1)) <> '') and PyNcLineStart(i, lo) then
    begin
      any := True;
      if Tokens[i + 2].Kind = tkUses then
      begin
        k := i + 3;
        if Tokens[k].Kind = tkLParen then Inc(k);
        while Tokens[k].Kind in [tkIdent, tkComma, tkNewline] do
        begin
          if (Tokens[k].Kind = tkNewline) and (Tokens[i + 3].Kind <> tkLParen) then Break;
          if Tokens[k].Kind = tkIdent then
          begin
            w := PyLexTokText(k);
            if PyNcIs(k + 1, 'as') then k := k + 2;
            PyAtNames := PyAtNames + PyLexTokText(k) + '=' + w + ':';
          end;
          Inc(k);
        end;
      end;
    end
    else if (Tokens[i].Kind = tkUses) and PyNcLineStart(i, lo) then
    begin
      k := i + 1;
      while Tokens[k].Kind = tkIdent do
      begin
        w := PyLexTokText(k);
        if PyAtFace(w) <> '' then
        begin
          any := True;
          if PyNcIs(k + 1, 'as') then PyAtMods := PyAtMods + PyLexTokText(k + 2) + ':'
          else if Pos(':' + w + ':', PyAtMods) = 0 then PyAtMods := PyAtMods + w + ':';
        end;
        while not (Tokens[k].Kind in [tkComma, tkNewline, tkSemicolon, tkEOF]) do Inc(k);
        if Tokens[k].Kind = tkComma then Inc(k);
      end;
    end;
    Inc(i);
  end;
end;

{ The imports, and `attr.validators.x`, go to what stands in for the package. }
procedure PyAtImports(lo: Integer);
var i, k, s: Integer; w, f, subs, t: AnsiString; b: TPyTokBuf; paren: Boolean;
begin
  subs := ':';
  i := lo;
  while i < TokCount - 3 do
  begin
    if PyNcIs(i, 'from') and (Tokens[i + 1].Kind = tkIdent) and PyNcLineStart(i, lo) then
    begin
      f := PyAtFace(PyLexTokText(i + 1));
      if (f <> '') and (Tokens[i + 2].Kind = tkDot) and (Tokens[i + 3].Kind = tkIdent) then
      begin
        w := PyLexTokText(i + 3);
        RemoveTokens(i + 2, 2);
        if PyAtSub(w) then PyNcSetName(i + 1, '_pxxats_' + w) else PyNcSetName(i + 1, f);
      end
      else if (f <> '') and (Tokens[i + 2].Kind = tkUses) then
      begin
        { `from attr import validators` names a module }
        t := '';
        k := i + 3;
        paren := Tokens[k].Kind = tkLParen;
        if paren then Inc(k);
        while Tokens[k].Kind in [tkIdent, tkComma, tkNewline] do
        begin
          if (Tokens[k].Kind = tkNewline) and not paren then Break;
          if (Tokens[k].Kind = tkIdent) and PyAtSub(PyLexTokText(k)) then
          begin
            w := PyLexTokText(k);
            s := k + 1;
            if PyNcIs(s, 'as') then s := k + 3;
            t := t + 'import _pxxats_' + w + ' as ' + PyLexTokText(s - 1) + #10;
            if Tokens[s].Kind = tkNewline then if Tokens[s + 1].Kind in [tkIdent, tkRParen] then Inc(s);
            if Tokens[s].Kind = tkComma then Inc(s)
            else if not paren and (Tokens[k - 1].Kind = tkComma) then Dec(k);
            RemoveTokens(k, s - k);
            Continue;
          end;
          if PyNcIs(k + 1, 'as') then k := k + 2;
          Inc(k);
        end;
        PyNcSetName(i + 1, f);
        if t <> '' then
        begin
          k := i + 3;
          if paren then Inc(k);
          while Tokens[k].Kind = tkNewline do Inc(k);
          PySubSnippet(t, Tokens[i].Line, b);
          while b.T[b.N - 1].Kind = tkEOF do Dec(b.N);
          if Tokens[k].Kind in [tkRParen, tkNewline] then
          begin
            { nothing is left of it }
            RemoveTokens(i, PySubLineEnd(k) + 1 - i);
          end;
          PyTbInsert(i, b);
          i := i + b.N;
          Continue;
        end;
      end;
    end
    else if (Tokens[i].Kind = tkUses) and PyNcLineStart(i, lo) then
    begin
      k := i + 1;
      while Tokens[k].Kind = tkIdent do
      begin
        w := PyLexTokText(k);
        f := PyAtFace(w);
        if f <> '' then
        begin
          if (Tokens[k + 1].Kind = tkDot) and (Tokens[k + 2].Kind = tkIdent) then
          begin
            if PyNcIs(k + 3, 'as') then f := '_pxxats_' + PyLexTokText(k + 2);
            RemoveTokens(k + 1, 2);
          end;
          PyNcSetName(k, f);
          if not PyNcIs(k + 1, 'as') then
          begin
            PyTbInit(b);
            PyTbAdd(b, tkIdent, 'as', Tokens[k].Line);
            PyTbAdd(b, tkIdent, w, Tokens[k].Line);
            PyTbInsert(k + 1, b);
          end;
        end;
        while not (Tokens[k].Kind in [tkComma, tkNewline, tkSemicolon, tkEOF]) do Inc(k);
        if Tokens[k].Kind = tkComma then Inc(k);
      end;
      i := k;
      Continue;
    end
    else if (Tokens[i].Kind = tkIdent) and (Tokens[i - 1].Kind <> tkDot) and (Tokens[i + 1].Kind = tkDot) and
            (Tokens[i + 2].Kind = tkIdent) and (Tokens[i + 3].Kind = tkDot) then
      if PyAtSub(PyLexTokText(i + 2)) and (Pos(':' + PyLexTokText(i) + ':', PyAtMods) > 0) then
      begin
        w := PyLexTokText(i + 2);
        if Pos(':' + w + ':', subs) = 0 then subs := subs + w + ':';
        RemoveTokens(i, 2);
        PyNcSetName(i, '_pxxats_' + w);
      end;
    Inc(i);
  end;
  t := 'from _pxxats import NOTHING as _pxxat_N, reg as _pxxat_reg, value as _pxxat_v, bind as _pxxat_bind, check as _pxxat_check, ' +
       'text as _pxxat_text, eqkey as _pxxat_eq, orderkey as _pxxat_ord, hashkey as _pxxat_hash, store as _pxxat_store, ' +
       'frozen_store as _pxxat_frz, frozen_del as _pxxat_fdel, excargs as _pxxat_exc' + #10;
  k := 2;
  while k <= Length(subs) do
  begin
    w := '';
    while subs[k] <> ':' do begin AppendChar(w, subs[k]); Inc(k); end;
    t := t + 'import _pxxats_' + w + #10;
    Inc(k);
  end;
  k := PySubImportSpot(lo);
  PySubSnippet(t, Tokens[k].Line, b);
  while b.T[b.N - 1].Kind = tkEOF do Dec(b.N);
  PySubInsertTop(k, lo, b);
end;

{ the def nm in the body of the class at c, decorated or not; -1 }
function PyAtDef(c: Integer; const nm: AnsiString; lo: Integer): Integer;
var k, d: Integer;
begin
  Result := -1;
  d := 1;
  for k := PySubBody(c) to PyNcEnd(c) - 2 do
    if Tokens[k].Kind = tkIndent then Inc(d)
    else if Tokens[k].Kind = tkDedent then Dec(d)
    else if (d = 1) and PyNcIs(k + 1, nm) and PyNcLineStart(k, lo) and
            ((Tokens[k].Kind = tkFunction) or (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkAssign)) then Result := k
    else if (d = 1) and PyNcIs(k, nm) and (Tokens[k + 1].Kind = tkAssign) and PyNcLineStart(k, lo) then Result := k;
end;

{ Does the class take its own def nm instead of the one attrs has? A def that
  attrs replaces gets out of the way. }
function PyAtOwn(c: Integer; const nm: AnsiString; detect: Boolean; lo: Integer): Boolean;
var k: Integer;
begin
  k := PyAtDef(c, nm, lo);
  Result := (k >= 0) and detect;
  if (k >= 0) and not detect and (Tokens[k].Kind = tkFunction) then PyNcSetName(k + 1, '_pxxao_' + nm);
end;

procedure PyAtAdd(var r: TPyAtClass; const f: TPyAtField);
var i, j: Integer;
begin
  j := 0;
  for i := 0 to r.N - 1 do
    if r.F[i].Nm <> f.Nm then
    begin
      r.F[j] := r.F[i];
      Inc(j);
    end;
  if j >= PYAT_MAXF then Error('attrs: more than ' + PyIntLiteralText(PYAT_MAXF) + ' fields in ' + r.Nm);
  r.F[j] := f;
  r.N := j + 1;
end;

{ What the bases of the class at c give it. bases: their names, each with a comma }
procedure PyAtBases(c: Integer; var r: TPyAtClass; var bases: AnsiString);
var k, z, q, e, j: Integer; w, t, rest: AnsiString;
begin
  r.Nm := PyLexTokText(c + 1);
  r.N := 0;
  r.Far := False; r.Exc := False; r.Raw := False; r.Chk := False; r.Post := False;
  SetLength(r.F, PYAT_MAXF);
  bases := '';
  if Tokens[c + 2].Kind <> tkLParen then Exit;
  z := PySubClose(c + 2);
  e := z;
  { from the last to the first }
  while e > c + 3 do
  begin
    k := c + 3;
    repeat
      q := PySubTop(k, e, tkComma, '');
      if q >= 0 then k := q + 1;
    until q < 0;
    if (k < e) and (Tokens[k].Kind = tkIdent) and (PySubTop(k, e, tkAssign, '') < 0) then
    begin
      q := k;
      while (Tokens[q + 1].Kind = tkDot) and (Tokens[q + 2].Kind = tkIdent) do q := q + 2;
      w := PyLexTokText(q);
      t := PyAtText(k, q + 1);
      j := -1;
      if q = k then
      begin
        j := PyAtN - 1;
        while (j >= 0) and (PyAtC[j].Nm <> w) do Dec(j);
      end;
      if j >= 0 then
      begin
        bases := t + ', ' + bases;
        if PyAtC[j].Far then r.Far := True;
        if PyAtC[j].Exc then r.Exc := True;
        if PyAtC[j].Raw then r.Raw := True;
        if PyAtC[j].Chk then r.Chk := True;
        if PyAtC[j].Post then r.Post := True;
        for q := 0 to PyAtC[j].N - 1 do PyAtAdd(r, PyAtC[j].F[q]);
      end
      else if Pos(':' + w + ':', PyExcNames) > 0 then r.Exc := True
      else if Pos(':' + w + ':', PYAT_PLAIN) = 0 then
      begin
        r.Far := True;
        bases := t + ', ' + bases;
      end;
    end;
    e := k - 1;
  end;
end;

{ `P.__attrs_attrs__` where the methods of the class at c can say so }
function PyAtRef(c, lo: Integer; const nm: AnsiString): AnsiString;
begin
  if (PySubDefAround(c, lo) >= 0) or PySubInClassBody(PySubDecorated(c, lo), lo) then Result := 'self.__attrs_attrs__'
  else Result := nm + '.__attrs_attrs__';
end;

{ The class at c, decorated with kind, whose arguments are at open (-1: none);
  the decorator itself is gone. }
procedure PyAtClassAt(c, lo: Integer; const kind: AnsiString; const args: TPyTokBuf);
var outer, i, k, e, v, d, nf, open, x, line, eq, ord_, ini, rep, hs, fz: Integer;
    r: TPyAtClass; f: TPyAtField;
    nm, bases, t, ref, notes, flds, params, kwp, body, hdr, set2, w, mt: AnsiString;
    isDef, frozen, detect, kwAll, auto, allAnn, bare, old, hook, chk, raw: Boolean;
    fAt, fVal, fTyE: array of Integer;
    fCall: array of Boolean;
    b, b2, ab: TPyTokBuf;

begin
  nm := PyLexTokText(c + 1);
  line := Tokens[c].Line;
  PyAtBases(c, r, bases);
  outer := c;
  while PySubInClassBody(PySubDecorated(outer, lo), lo) do
  begin
    k := outer - 1;
    while not ((Tokens[k].Kind = tkClass) and PyNcLineStart(k, lo) and (PyNcEnd(k) > c)) do Dec(k);
    outer := k;
    nm := PyLexTokText(k + 1) + '.' + nm;
  end;
  { `a = field(); b = field()` }
  d := 0;
  for i := PySubBody(c) to PyNcEnd(c) - 2 do
    if Tokens[i].Kind = tkIndent then Inc(d)
    else if Tokens[i].Kind = tkDedent then Dec(d)
    else if (d = 0) and (Tokens[i].Kind = tkSemicolon) then Tokens[i].Kind := tkNewline;
  { the options, read off the arguments: they stand behind the tokens for a moment }
  isDef := (kind = 'define') or (kind = 'frozen');
  open := -1;
  if args.N > 0 then
  begin
    open := TokCount;
    PyTbInsert(TokCount, args);
  end;
  x := 0;
  fz := PyAtOpt(open, 'frozen', x);
  frozen := (kind = 'frozen') and (fz <> 2) or (fz = 1);
  detect := isDef and (PyAtOpt(open, 'auto_detect', x) <> 2) or (PyAtOpt(open, 'auto_detect', x) = 1);
  kwAll := PyAtOpt(open, 'kw_only', x) = 1;
  ini := PyAtOpt(open, 'init', x);
  rep := PyAtOpt(open, 'repr', x);
  eq := PyAtOpt(open, 'eq', x);
  if eq = 0 then eq := PyAtOpt(open, 'cmp', x);
  ord_ := PyAtOpt(open, 'order', x);
  if ord_ = 0 then
    if isDef then ord_ := 2
    else if PyAtOpt(open, 'cmp', x) <> 0 then ord_ := PyAtOpt(open, 'cmp', x)
    else if eq = 2 then ord_ := 2;
  hs := PyAtOpt(open, 'unsafe_hash', x);
  if hs = 0 then hs := PyAtOpt(open, 'hash', x);
  hook := PyAtOpt(open, 'on_setattr', x) <> 0;
  k := PyAtOpt(open, 'auto_attribs', x);
  auto := (kind = 'dataclass') and (k <> 2) or (k = 1);
  allAnn := isDef and (k = 0) or auto;
  if isDef and (PyAtOpt(open, 'auto_exc', x) <> 2) or (PyAtOpt(open, 'auto_exc', x) = 1) then
    if r.Exc then
    begin
      if eq = 0 then eq := 2;
      if hs = 0 then hs := 4;
      ord_ := 2;
    end;
  if PyAtOpt(open, 'str', x) = 1 then set2 := '    def __str__(self):' + #10 + '        return self.__repr__()' + #10 else set2 := '';
  if open >= 0 then RemoveTokens(open, args.N);

  { the statements of the body }
  SetLength(fAt, PYAT_MAXF); SetLength(fVal, PYAT_MAXF); SetLength(fTyE, PYAT_MAXF); SetLength(fCall, PYAT_MAXF);
  nf := 0;
  notes := '';
  bare := False;
  i := PySubBody(c);
  d := 1;
  while i < PyNcEnd(c) - 1 do
  begin
    if Tokens[i].Kind = tkIndent then Inc(d)
    else if Tokens[i].Kind = tkDedent then Dec(d)
    else if (d = 1) and PyNcLineStart(i, lo) then
    begin
      if (Tokens[i].Kind = tkAt) and (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkDot) and
         (PyNcIs(i + 3, 'validator') or PyNcIs(i + 3, 'default')) and (Tokens[i + 4].Kind = tkNewline) then
      begin
        w := PyLexTokText(i + 1);
        k := i + 5;
        while Tokens[k].Kind = tkAt do k := PySubLineEnd(k) + 1;
        for x := 0 to nf - 1 do
          if PyNcIs(fAt[x], w) and (Tokens[k].Kind = tkFunction) then
          begin
            notes := notes + '("' + w + '", "' + PyLexTokText(i + 3) + '", ' + nm + '.' + PyLexTokText(k + 1) + '), ';
            RemoveTokens(i, 5);
            Dec(i);
            Break;
          end;
      end
      else if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind in [tkColon, tkAssign]) and (nf < PYAT_MAXF) then
      begin
        fAt[nf] := i;
        fTyE[nf] := i + 1;
        v := i + 1;
        if Tokens[v].Kind = tkColon then
        begin
          e := PySubLineEnd(i);
          v := PySubTop(i + 2, e, tkAssign, '');
          if v < 0 then fTyE[nf] := e else fTyE[nf] := v;
        end;
        fVal[nf] := v + 1;
        fCall[nf] := False;
        if v >= 0 then fCall[nf] := PyAtFieldCall(v + 1, e, old);
        if v < 0 then fVal[nf] := -1;
        if Tokens[i + 1].Kind = tkAssign then
        begin
          if fCall[nf] then begin bare := True; Inc(nf); end;
        end
        else
        begin
          e := 0;
          for k := i + 2 to fTyE[nf] - 1 do if PyNcIs(k, 'ClassVar') then e := 1;
          if (e = 0) and (Tokens[i + 2].Kind = tkString) then
            if Pos('ClassVar', PyLexTokText(i + 2)) > 0 then e := 1;
          if e = 0 then Inc(nf);
        end;
      end;
    end;
    Inc(i);
  end;
  if isDef and bare and not auto then allAnn := False;

  { its own fields }
  flds := '';
  chk := r.Chk or (Pos('"validator"', notes) > 0);
  for i := 0 to nf - 1 do
    if fCall[i] or allAnn then
    begin
      f.Nm := PyLexTokText(fAt[i]);
      f.Alias := f.Nm;
      while (Length(f.Alias) > 1) and (f.Alias[1] = '_') do f.Alias := Copy(f.Alias, 2, Length(f.Alias) - 1);
      f.Kw := kwAll;
      f.Init := True;
      f.Dflt := (fVal[i] >= 0) and not fCall[i];
      f.Plain := fVal[i] < 0;
      if fCall[i] then
      begin
        old := False;
        PyAtFieldCall(fVal[i], open, old);
        f.Plain := True;
        if (PyAtOpt(open, 'default', x) <> 0) or (PyAtOpt(open, 'factory', x) <> 0) then f.Dflt := True;
        if PyAtOpt(open, 'default', x) = 3 then
          if PyAtMember(x, e) = 'NOTHING' then f.Dflt := False;
        { `default=None` }
        for k := open + 1 to PySubClose(open) do
          if PyNcIs(k, 'default') and (Tokens[k + 1].Kind = tkAssign) and (Tokens[k + 2].Kind = tkNil) and
             (Tokens[k - 1].Kind in [tkLParen, tkComma]) then f.Dflt := True;
        if old and (Tokens[open + 1].Kind <> tkRParen) and
           not ((Tokens[open + 1].Kind = tkIdent) and (Tokens[open + 2].Kind = tkAssign)) then f.Dflt := True;
        for k := open + 1 to PySubClose(open) - 1 do
          if (Tokens[k].Kind in [tkPow, tkStar]) and (Tokens[k - 1].Kind in [tkLParen, tkComma]) then f.Dflt := True;
        if f.Dflt or (PyAtOpt(open, 'converter', x) <> 0) then f.Plain := False;
        if PyAtOpt(open, 'init', x) = 2 then f.Init := False;
        k := PyAtOpt(open, 'kw_only', x);
        if k = 1 then f.Kw := True else if k = 2 then f.Kw := False;
        if PyAtOpt(open, 'validator', x) <> 0 then chk := True;
        if (PyAtOpt(open, 'converter', x) <> 0) and isDef or (PyAtOpt(open, 'on_setattr', x) <> 0) then hook := True;
        if PyAtOpt(open, 'alias', x) = 3 then
          if Tokens[x].Kind = tkString then f.Alias := PyLexTokText(x);
      end;
      if Pos('("' + f.Nm + '", "default"', notes) > 0 then begin f.Dflt := True; f.Plain := False; end;
      mt := 'None';
      if Tokens[fAt[i] + 1].Kind = tkColon then
      begin
        mt := PyAtText(fAt[i] + 2, fTyE[i]);
        if Pos(':' + mt + ':', ':int:str:float:bool:bytes:list:dict:tuple:set:frozenset:') = 0 then mt := '"' + mt + '"';
      end;
      if fVal[i] >= 0 then flds := flds + '("' + f.Nm + '", ' + nm + '._pxxaf_' + f.Nm + ', ' + mt + '), '
      else flds := flds + '("' + f.Nm + '", _pxxat_N, ' + mt + '), ';
      { a field of a base that this class has again moves to the end }
      PyAtAdd(r, f);
    end;
  if chk and isDef then hook := True;
  { ...and the statements, last to first }
  for i := nf - 1 downto 0 do
    if fCall[i] or allAnn then
      if fVal[i] < 0 then
      begin
        { its line }
        RemoveTokens(fAt[i], PySubLineEnd(fAt[i]) + 1 - fAt[i]);
      end
      else
      begin
        w := PyLexTokText(fAt[i]);
        if Tokens[fAt[i] + 1].Kind = tkColon then RemoveTokens(fAt[i] + 1, fTyE[i] - fAt[i] - 1);
        PyNcSetName(fAt[i], '_pxxaf_' + w);
      end;

  { the methods }
  if frozen or (PyAtDef(c, '__setattr__', lo) >= 0) then hook := False;
  if PyAtDef(c, '__attrs_post_init__', lo) >= 0 then r.Post := True;
  raw := r.Raw or r.Far or frozen or hook;
  r.Raw := raw;
  r.Chk := chk;
  ref := PyAtRef(c, lo, nm);
  t := 'class X:' + #10 + '    __attrs_attrs__ = None' + #10;
  hdr := '';
  if (ini = 2) or PyAtOwn(c, '__init__', detect, lo) then hdr := '__attrs_init__' else hdr := '__init__';
  body := '        _pxxat_f = ' + ref + #10;
  if PyAtDef(c, '__attrs_pre_init__', lo) >= 0 then body := body + '        self.__attrs_pre_init__()' + #10;
  if r.Far then
  begin
    t := t + '    def ' + hdr + '(self, *_pxxat_a, **_pxxat_k):' + #10;
    body := body + '        _pxxat_bind(self, _pxxat_f, _pxxat_a, _pxxat_k)' + #10 +
            '        _pxxat_check(self, _pxxat_f)' + #10;
    if r.Post then body := body + '        self.__attrs_post_init__()' + #10
    else body := body + '        if hasattr(self, "__attrs_post_init__"):' + #10 + '            self.__attrs_post_init__()' + #10;
  end
  else
  begin
    params := '';
    kwp := '';
    for i := 0 to r.N - 1 do
    begin
      f := r.F[i];
      if f.Init then
      begin
        w := ', ' + f.Alias;
        if f.Dflt then w := w + '=_pxxat_N';
        if f.Kw then kwp := kwp + w else params := params + w;
      end;
      if f.Init or f.Dflt then
      begin
        if f.Init and f.Plain then w := f.Alias
        else if f.Init then w := '_pxxat_v(self, _pxxat_f[' + PyIntLiteralText(i) + '], ' + f.Alias + ')'
        else w := '_pxxat_v(self, _pxxat_f[' + PyIntLiteralText(i) + '], _pxxat_N)';
        if raw then body := body + '        object.__setattr__(self, "' + f.Nm + '", ' + w + ')' + #10
        else body := body + '        self.' + f.Nm + ' = ' + w + #10;
      end;
    end;
    if kwp <> '' then params := params + ', *' + kwp;
    t := t + '    def ' + hdr + '(self' + params + '):' + #10;
    if chk then body := body + '        _pxxat_check(self, _pxxat_f)' + #10;
    if r.Post then body := body + '        self.__attrs_post_init__()' + #10;
    if PyAtDef(c, '__match_args__', lo) < 0 then
    begin
      w := '';
      for i := 0 to r.N - 1 do
        if r.F[i].Init and not r.F[i].Kw then w := w + '"' + r.F[i].Nm + '", ';
      set2 := set2 + '    __match_args__ = (' + w + ')' + #10;
    end;
  end;
  if r.Exc then body := body + '        BaseException.__init__(self, *_pxxat_exc(self, _pxxat_f))' + #10;
  t := t + body;
  if (rep <> 2) and not PyAtOwn(c, '__repr__', detect, lo) then
    t := t + '    def __repr__(self):' + #10 + '        return _pxxat_text(self, ' + ref + ')' + #10;
  if (eq = 0) and detect then
    if (PyAtDef(c, '__eq__', lo) >= 0) or (PyAtDef(c, '__ne__', lo) >= 0) then eq := 2;
  if eq <> 2 then
  begin
    if PyAtOwn(c, '__eq__', False, lo) then ;
    t := t + '    def __eq__(self, other):' + #10 + '        if other.__class__ is not self.__class__:' + #10 +
         '            return NotImplemented' + #10 +
         '        return _pxxat_eq(self, ' + ref + ') == _pxxat_eq(other, ' + ref + ')' + #10;
  end;
  if ord_ <> 2 then
    for i := 0 to 3 do
    begin
      case i of
        0: begin w := '__lt__'; mt := '<'; end;
        1: begin w := '__le__'; mt := '<='; end;
        2: begin w := '__gt__'; mt := '>'; end;
      else begin w := '__ge__'; mt := '>='; end;
      end;
      if not PyAtOwn(c, w, detect, lo) then
        t := t + '    def ' + w + '(self, other):' + #10 + '        if other.__class__ is not self.__class__:' + #10 +
             '            return NotImplemented' + #10 +
             '        return _pxxat_ord(self, ' + ref + ') ' + mt + ' _pxxat_ord(other, ' + ref + ')' + #10;
    end;
  if PyAtDef(c, '__hash__', lo) < 0 then
    if (hs = 1) or (hs = 0) and (eq <> 2) and (frozen or (kind = 'frozen')) then
      t := t + '    def __hash__(self):' + #10 + '        return _pxxat_hash(self, ' + ref + ')' + #10
    else if (hs = 2) and (eq <> 2) then
      t := t + '    def __hash__(self):' + #10 + '        return object.__hash__(self)' + #10;
  if frozen then
    t := t + '    def __setattr__(self, name, val):' + #10 + '        _pxxat_frz(self, name, val)' + #10 +
         '    def __delattr__(self, name):' + #10 + '        _pxxat_fdel(self, name)' + #10
  else if hook then
    t := t + '    def __setattr__(self, name, val):' + #10 +
         '        object.__setattr__(self, name, _pxxat_store(self, ' + ref + ', name, val))' + #10;
  t := t + set2;
  PySubSnippet(t, line, b);
  PySubSuiteOnly(b);

  { what is told of the class behind it }
  w := kind;
  if w = 'dataclass' then w := 's';
  t := nm + '.__attrs_attrs__ = _pxxat_reg(' + nm + ', "' + w + '", (' + bases + '), [' + flds + '], [' + notes + ']' ;
  e := PyNcEnd(outer);
  PyTbInit(ab);
  k := args.N;
  if k > 2 then
  begin
    { ( a=1, b=2 ) without its brackets }
    PyTbAdd(ab, tkComma, '', line);
    for i := 1 to k - 2 do PyTbTok(ab, args.T[i]);
    if ab.T[ab.N - 1].Kind = tkComma then Dec(ab.N);
  end;
  PySubSnippet(t + ')' + #10, line, b2);
  while b2.T[b2.N - 1].Kind = tkEOF do Dec(b2.N);
  { the last bracket and the line's end }
  if ab.N > 0 then
  begin
    b2.N := b2.N - 2;
    PyTbCat(b2, ab);
    PyTbAdd(b2, tkRParen, '', line);
    PyTbAdd(b2, tkNewline, '', line);
  end;
  PyTbInsert(e, b2);
  PyTbInsert(PyNcEnd(c) - 1, b);
  if PyAtN > High(PyAtC) then SetLength(PyAtC, PyAtN * 2 + 16);
  PyAtC[PyAtN] := r;
  Inc(PyAtN);
end;

procedure PySubAttrs(lo: Integer);
var c, k, d0, e, z: Integer; any: Boolean; kind, w, bases: AnsiString; args: TPyTokBuf; r: TPyAtClass;
begin
  if lo < 0 then lo := 0;
  PyAtScan(lo, any);
  if not any then Exit;
  { a module of the program that has this name is not the package }
  if PySubFindModule('attr', 0) then
    if Pos('Classes Without Boilerplate', PyMvText) = 0 then Exit;
  PyAtN := 0;
  if PyExcNames = '' then PyExcNames := PY_EXC_BASES;
  c := lo + 1;
  while c < TokCount - 4 do
  begin
    if (Tokens[c].Kind = tkClass) and (Tokens[c + 1].Kind = tkIdent) and PyNcLineStart(c, lo) and (PyNcEnd(c) > 0) then
    begin
      d0 := PySubDecorated(c, lo);
      kind := '';
      PyTbInit(args);
      k := d0;
      while k < c do
      begin
        w := PyAtMember(k + 1, e);
        if (w = 's') or (w = 'attrs') or (w = 'attributes') then kind := 's'
        else if (w = 'define') or (w = 'mutable') then kind := 'define'
        else if (w = 'frozen') or (w = 'dataclass') then kind := w;
        if kind <> '' then
        begin
          z := e;
          if Tokens[e].Kind = tkLParen then
          begin
            z := PySubClose(e) + 1;
            PyTbPool(args, e, z);
          end;
          if Tokens[z].Kind <> tkNewline then begin kind := ''; Break; end;
          RemoveTokens(k, z + 1 - k);
          c := c - (z + 1 - k);
          Break;
        end;
        k := PySubLineEnd(k) + 1;
      end;
      if kind <> '' then PyAtClassAt(c, lo, kind, args)
      else
      begin
        PyAtBases(c, r, bases);
        if PyAtN > High(PyAtC) then SetLength(PyAtC, PyAtN * 2 + 16);
        PyAtC[PyAtN] := r;
        Inc(PyAtN);
      end;
    end;
    Inc(c);
  end;
  PyAtImports(lo);
end;
