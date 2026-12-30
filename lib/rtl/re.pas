{ SPDX-License-Identifier: Zlib }
unit re;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ Python's `re` module for the Nil-Python frontend.

  Deliberately named `re` so `import re` needs NO frontend change: NilPy turns
  `import X` into the Pascal unit resolver's `uses X`, and both the qualified
  spelling `re.match(p, s)` and the flat `match(p, s)` then resolve through
  ordinary unit scoping. The engine underneath is language-neutral
  ([[regex]] / lib/rtl/regex.pas); this unit is the Python shape: str and bytes,
  offsets in characters, None for a group that took no part, tuples, templates.

  Differences from CPython:

  * finditer() finds all matches first and then hands them out; the order and
    the matches are the same.
  * a flag is a plain int, so print(re.I) says 2 and not re.IGNORECASE.
  * the classes cannot be named: `re.Match` and the function `re.match` are one
    name to a Pascal unit. type(m) says TPyReMatch, and TPyRePattern.
  * not here: \N(NAME) in a pattern, re.DEBUG, re.Scanner, and matching by
    locale. IGNORECASE compares a letter's lower and upper case, without the
    extra pairs CPython adds (the Kelvin sign and k, the long s and s). }

interface

uses regex, pylib;

const
  NOFLAG = 0;
  I = 2;
  IGNORECASE = 2;
  L = 4;
  LOCALE = 4;
  M = 8;
  MULTILINE = 8;
  S = 16;
  DOTALL = 16;
  U = 32;
  UNICODE = 32;
  X = 64;
  VERBOSE = 64;
  A = 256;
  ASCII = 256;

type
  { Raised by compile(), and so by every module-level function, for a pattern
    or a template that is not valid. }
  PatternError = class(Exception)
    msg: AnsiString;
    pattern, pos, lineno, colno: Variant;
  end;
  error = PatternError;

  TPyReMatch = class
    &string: Variant;            { the subject, as it was given }
    &re: Variant;                { the pattern }
    FText: AnsiString;
    FBytes: Boolean;
    FM: TReMatch;
    FPos, FStop: Integer;        { where the search was allowed, 0-based bytes }
    FBaseB, FBaseC: Integer;     { byte FBaseB is character FBaseC }
    function Num(const g: Variant): Integer;
    function GroupText(n: Integer; const &default: Variant): Variant;
    function CharPos(b: Integer): Integer;
    function group: Variant;
    function group(const g: Variant): Variant; overload;
    function group(const g, g2: Variant): Variant; overload;
    function group(const g, g2, g3: Variant): Variant; overload;
    function group(const g, g2, g3, g4: Variant): Variant; overload;
    function group(const g, g2, g3, g4, g5: Variant): Variant; overload;
    function group(const g, g2, g3, g4, g5, g6: Variant): Variant; overload;
    function groups: TPyList;
    function groups(const &default: Variant): TPyList; overload;
    function groupdict: TPyDict;
    function groupdict(const &default: Variant): TPyDict; overload;
    function start: Integer;
    function start(const g: Variant): Integer; overload;
    { `end` is a keyword in Pascal; `stop` is the older name for it here }
    function &end: Integer;
    function &end(const g: Variant): Integer; overload;
    function stop: Integer;
    function stop(const g: Variant): Integer; overload;
    function span: TPyList;
    function span(const g: Variant): TPyList; overload;
    function expand(const template: Variant): Variant;
    function __getitem__(const g: Variant): Variant;
    function __repr__: AnsiString;
    { __prop_get_ is the name the runtime getattr looks for }
    function __prop_get_pos: Integer;
    function __prop_get_endpos: Integer;
    function __prop_get_lastindex: Variant;
    function __prop_get_lastgroup: Variant;
    property pos: Integer read __prop_get_pos;
    property endpos: Integer read __prop_get_endpos;
    property lastindex: Variant read __prop_get_lastindex;
    property lastgroup: Variant read __prop_get_lastgroup;
  end;

  TPyRePattern = class
    pattern: Variant;
    flags: Integer;
    groups: Integer;
    FRe: TRegex;
    FBytes: Boolean;
    function match(const &string: Variant; pos: Integer = 0; endpos: Integer = 2147483647): TPyReMatch;
    function search(const &string: Variant; pos: Integer = 0; endpos: Integer = 2147483647): TPyReMatch;
    function fullmatch(const &string: Variant; pos: Integer = 0; endpos: Integer = 2147483647): TPyReMatch;
    function findall(const &string: Variant; pos: Integer = 0; endpos: Integer = 2147483647): TPyList;
    function finditer(const &string: Variant; pos: Integer = 0; endpos: Integer = 2147483647): TPyIter;
    function split(const &string: Variant; maxsplit: Integer = 0): TPyList;
    function sub(const repl, &string: Variant; count: Integer = 0): Variant;
    function subn(const repl, &string: Variant; count: Integer = 0): TPyList;
    function __repr__: AnsiString;
    function __prop_get_groupindex: TPyDict;
    property groupindex: TPyDict read __prop_get_groupindex;
  end;

{ `pattern` is a str, a bytes, or a compiled pattern everywhere. }
function compile(const pattern: Variant; flags: Integer = 0): TPyRePattern;
function match(const pattern, &string: Variant; flags: Integer = 0): TPyReMatch;
function search(const pattern, &string: Variant; flags: Integer = 0): TPyReMatch;
function fullmatch(const pattern, &string: Variant; flags: Integer = 0): TPyReMatch;
function findall(const pattern, &string: Variant; flags: Integer = 0): TPyList;
function finditer(const pattern, &string: Variant; flags: Integer = 0): TPyIter;
function split(const pattern, &string: Variant; maxsplit: Integer = 0; flags: Integer = 0): TPyList;
{ repl is a template or a function of the match }
function sub(const pattern, repl, &string: Variant; count: Integer = 0; flags: Integer = 0): Variant;
function subn(const pattern, repl, &string: Variant; count: Integer = 0; flags: Integer = 0): TPyList;
function escape(const pattern: Variant): Variant;
procedure purge;

implementation

type
  { A template taken apart: text, group, text, group, ..., text }
  TTemplate = record
    n: Integer;                    { how many groups }
    text: array of AnsiString;     { n + 1 }
    group: array of Integer;
  end;

  { Where a scan over a subject stands }
  TScan = record
    from, stop, bar: Integer;      { as ReExec takes them }
  end;

{ ---- str and bytes ------------------------------------------------------- }

{ The text in v and whether it is bytes; False when it is neither. }
function TakeText(const v: Variant; var s: AnsiString; var isBytes: Boolean): Boolean;
var o: TObject; b: TPyBytes;
begin
  Result := False;
  isBytes := False;
  if (pyvartag(v) = 6) or (pyvartag(v) = 5) {$if declared(pyvalue_on)} or pyvar_is_strtag(v) {$endif} then
  begin
    s := AnsiString(v);
    Result := True;
  end
  else if pyvar_is_objtag(v) then
  begin
    o := TObject(pyvarobj(v));
    if o is TPyBytes then
    begin
      b := TPyBytes(o);
      SetLength(s, b.FLen);
      if b.FLen > 0 then Move(PByte(b.FData)^, s[1], b.FLen);
      isBytes := True;
      Result := True;
    end;
  end;
end;

function Give(const s: AnsiString; isBytes: Boolean): Variant;
begin
  if isBytes then Result := bytes(s) else Result := s;
end;

procedure TakeSubject(const v: Variant; patBytes: Boolean; var s: AnsiString);
var b: Boolean;
begin
  if not TakeText(v, s, b) then
    raise TypeError.Create('expected string or bytes-like object, got ''' +
                           pytype_name_v(v) + '''');
  if b and not patBytes then
    raise TypeError.Create('cannot use a string pattern on a bytes-like object');
  if patBytes and not b then
    raise TypeError.Create('cannot use a bytes pattern on a string-like object');
end;

{ Bytes before character c of s, c counted from 0; all of them past the end }
function ByteOf(const s: AnsiString; c: Integer; isBytes: Boolean): Integer;
begin
  Result := 0;
  if c <= 0 then Exit;
  if isBytes or (c >= Length(s)) then
  begin
    Result := c;
    if Result > Length(s) then Result := Length(s);
    Exit;
  end;
  {$if declared(PyStrByteOfChar)}
  Result := PyStrByteOfChar(s, c) - 1;
  Exit;
  {$endif}
  while (Result < Length(s)) and (c > 0) do
  begin
    Inc(Result);
    while (Result < Length(s)) and ((Ord(s[Result + 1]) and $C0) = $80) do Inc(Result);
    Dec(c);
  end;
end;

{ Characters that start in bytes from .. till-1 of s, counted from 0 }
function CharsIn(const s: AnsiString; from, till: Integer): Integer;
var k: Integer;
begin
  Result := 0;
  {$if declared(PyStrByteOfChar)}
  if till - from > 64 then
  begin
    Result := PyStrCharOfByte(s, till + 1);
    if from > 0 then Result := Result - PyStrCharOfByte(s, from + 1);
    Exit;
  end;
  {$endif}
  for k := from + 1 to till do
    if (Ord(s[k]) and $C0) <> $80 then Inc(Result);
end;

procedure Complain(const msg: AnsiString; const pat: Variant; const s: AnsiString; at: Integer);
var e: PatternError; k, c, line, col: Integer; t, u: AnsiString;
begin
  t := msg;
  line := 1; col := 1;
  if at >= 0 then
  begin
    Str(at, u);
    t := t + ' at position ' + u;
    c := 0;
    for k := 1 to Length(s) do
    begin
      if c >= at then Break;
      if (Ord(s[k]) and $C0) <> $80 then Inc(c);
      if s[k] = #10 then begin Inc(line); col := 1; end
      else if (Ord(s[k]) and $C0) <> $80 then Inc(col);
    end;
    k := 1;
    while (k <= Length(s)) and (s[k] <> #10) do Inc(k);
    if k <= Length(s) then
    begin
      Str(line, u);
      t := t + ' (line ' + u;
      Str(col, u);
      t := t + ', column ' + u + ')';
    end;
  end;
  e := PatternError.Create(t);
  e.msg := msg;
  e.pattern := pat;
  if at >= 0 then
  begin
    e.pos := at;
    e.lineno := line;
    e.colno := col;
  end
  else
  begin
    e.pos := pynone;
    e.lineno := pynone;
    e.colno := pynone;
  end;
  raise e;
end;

{ ---- TPyReMatch -------------------------------------------------------------- }

function TPyReMatch.Num(const g: Variant): Integer;
var k, t: Int64; nm: AnsiString; p: TPyRePattern;
begin
  k := -1;
  t := pyvartag(g);
  if (t = 6) or (t = 5) then
  begin
    p := TPyRePattern(pyvarobj(Self.&re));
    nm := AnsiString(g);
    for t := 0 to Length(p.FRe.names) - 1 do
      if p.FRe.names[t] = nm then k := p.FRe.nameGroup[t];
  end
  else if (not pyvar_is_objtag(g)) and (t <> 0) then k := pyint_v(g);
  if (k < 0) or (k >= FM.count) then raise IndexError.Create('no such group');
  Result := k;
end;

function TPyReMatch.GroupText(n: Integer; const &default: Variant): Variant;
begin
  if FM.starts[n] <= 0 then Result := &default
  else Result := Give(Copy(FText, FM.starts[n], FM.stops[n] - FM.starts[n]), FBytes);
end;

function TPyReMatch.CharPos(b: Integer): Integer;
begin
  if (b < 0) or FBytes then Result := b
  else if b >= FBaseB then Result := FBaseC + CharsIn(FText, FBaseB, b)
  else Result := CharsIn(FText, 0, b);
end;

function TPyReMatch.group: Variant;
begin
  Result := GroupText(0, pynone);
end;

function TPyReMatch.group(const g: Variant): Variant;
begin
  Result := GroupText(Num(g), pynone);
end;

function TPyReMatch.group(const g, g2: Variant): Variant;
var r: TPyList;
begin
  r := TPyList.Create;
  r.FKind := PYSEQ_TUPLE;
  r.append(GroupText(Num(g), pynone));
  r.append(GroupText(Num(g2), pynone));
  Result := r;
  PXXObjRelease(Pointer(r));
end;

function TPyReMatch.group(const g, g2, g3: Variant): Variant;
var r: TPyList;
begin
  r := TPyList.Create;
  r.FKind := PYSEQ_TUPLE;
  r.append(GroupText(Num(g), pynone));
  r.append(GroupText(Num(g2), pynone));
  r.append(GroupText(Num(g3), pynone));
  Result := r;
  PXXObjRelease(Pointer(r));
end;

function TPyReMatch.group(const g, g2, g3, g4: Variant): Variant;
var r: TPyList;
begin
  r := TPyList.Create;
  r.FKind := PYSEQ_TUPLE;
  r.append(GroupText(Num(g), pynone));
  r.append(GroupText(Num(g2), pynone));
  r.append(GroupText(Num(g3), pynone));
  r.append(GroupText(Num(g4), pynone));
  Result := r;
  PXXObjRelease(Pointer(r));
end;

function TPyReMatch.group(const g, g2, g3, g4, g5: Variant): Variant;
var r: TPyList;
begin
  r := TPyList.Create;
  r.FKind := PYSEQ_TUPLE;
  r.append(GroupText(Num(g), pynone));
  r.append(GroupText(Num(g2), pynone));
  r.append(GroupText(Num(g3), pynone));
  r.append(GroupText(Num(g4), pynone));
  r.append(GroupText(Num(g5), pynone));
  Result := r;
  PXXObjRelease(Pointer(r));
end;

function TPyReMatch.group(const g, g2, g3, g4, g5, g6: Variant): Variant;
var r: TPyList;
begin
  r := TPyList.Create;
  r.FKind := PYSEQ_TUPLE;
  r.append(GroupText(Num(g), pynone));
  r.append(GroupText(Num(g2), pynone));
  r.append(GroupText(Num(g3), pynone));
  r.append(GroupText(Num(g4), pynone));
  r.append(GroupText(Num(g5), pynone));
  r.append(GroupText(Num(g6), pynone));
  Result := r;
  PXXObjRelease(Pointer(r));
end;

function TPyReMatch.__getitem__(const g: Variant): Variant;
begin
  Result := GroupText(Num(g), pynone);
end;

function TPyReMatch.groups(const &default: Variant): TPyList;
var k: Integer;
begin
  Result := TPyList.Create;
  Result.FKind := PYSEQ_TUPLE;
  for k := 1 to FM.count - 1 do Result.append(GroupText(k, &default));
end;

function TPyReMatch.groups: TPyList;
begin
  Result := groups(pynone);
end;

function TPyReMatch.groupdict(const &default: Variant): TPyDict;
var k: Integer; p: TPyRePattern;
begin
  Result := TPyDict.Create;
  p := TPyRePattern(pyvarobj(Self.&re));
  for k := 0 to Length(p.FRe.names) - 1 do
    Result.store(p.FRe.names[k], GroupText(p.FRe.nameGroup[k], &default));
end;

function TPyReMatch.groupdict: TPyDict;
begin
  Result := groupdict(pynone);
end;

{ -1 for a group that took no part }
function TPyReMatch.start(const g: Variant): Integer;
begin
  Result := CharPos(FM.starts[Num(g)] - 1);
end;

function TPyReMatch.start: Integer;
begin
  Result := CharPos(FM.starts[0] - 1);
end;

function TPyReMatch.&end(const g: Variant): Integer;
begin
  Result := CharPos(FM.stops[Num(g)] - 1);
end;

function TPyReMatch.&end: Integer;
begin
  Result := CharPos(FM.stops[0] - 1);
end;

function TPyReMatch.stop(const g: Variant): Integer;
begin
  Result := CharPos(FM.stops[Num(g)] - 1);
end;

function TPyReMatch.stop: Integer;
begin
  Result := CharPos(FM.stops[0] - 1);
end;

function TPyReMatch.span(const g: Variant): TPyList;
var n: Integer;
begin
  n := Num(g);
  Result := TPyList.Create;
  Result.FKind := PYSEQ_TUPLE;
  Result.append(CharPos(FM.starts[n] - 1));
  Result.append(CharPos(FM.stops[n] - 1));
end;

function TPyReMatch.span: TPyList;
begin
  Result := span(0);
end;

function TPyReMatch.__prop_get_pos: Integer;
begin
  Result := CharPos(FPos);
end;

function TPyReMatch.__prop_get_endpos: Integer;
begin
  Result := CharPos(FStop);
end;

function TPyReMatch.__prop_get_lastindex: Variant;
begin
  if FM.lastIndex = 0 then Result := pynone else Result := FM.lastIndex;
end;

function TPyReMatch.__prop_get_lastgroup: Variant;
var k: Integer; p: TPyRePattern;
begin
  Result := pynone;
  p := TPyRePattern(pyvarobj(Self.&re));
  for k := 0 to Length(p.FRe.names) - 1 do
    if p.FRe.nameGroup[k] = FM.lastIndex then Result := p.FRe.names[k];
end;

{ A repr cut off after n characters, as "%.50R" does }
function ShortRepr(const v: Variant; n: Integer): AnsiString;
begin
  Result := pyrepr_of(v);
  Result := Copy(Result, 1, ByteOf(Result, n, False));
end;

function TPyReMatch.__repr__: AnsiString;
var a, b: AnsiString;
begin
  Str(start, a);
  Str(&end, b);
  Result := '<re.Match object; span=(' + a + ', ' + b + '), match=' +
            ShortRepr(group, 50) + '>';
end;

{ ---- templates ----------------------------------------------------------- }

procedure ParseTemplate(const v: Variant; p: TPyRePattern; var t: TTemplate);
var s, cur, nm: AnsiString; i, g, at0, k, j: Integer; c: Char; isBytes, digits: Boolean;

  function Dig(k: Integer; top: Char): Boolean;
  begin
    Dig := (k <= Length(s)) and (s[k] >= '0') and (s[k] <= top);
  end;

  procedure AddGroup(g, at0: Integer);
  var u: AnsiString;
  begin
    if g >= p.FRe.groupCount then
    begin
      Str(g, u);
      Complain('invalid group reference ' + u, v, s, at0);
    end;
    SetLength(t.text, t.n + 2);
    SetLength(t.group, t.n + 1);
    t.text[t.n] := cur;
    t.group[t.n] := g;
    Inc(t.n);
    cur := '';
  end;

begin
  t.n := 0;
  if not TakeText(v, s, isBytes) then
    raise TypeError.Create('decoding to str: need a bytes-like object, ' +
                           pytype_name_v(v) + ' found');
  SetLength(t.text, 1);
  SetLength(t.group, 0);
  cur := '';
  i := 1;
  while i <= Length(s) do
  begin
    if s[i] <> '\' then begin cur := cur + s[i]; Inc(i); Continue; end;
    at0 := CharsIn(s, 0, i - 1);
    if i = Length(s) then Complain('bad escape (end of pattern)', v, s, at0);
    c := s[i + 1];
    i := i + 2;
    if c = 'g' then
    begin
      if (i > Length(s)) or (s[i] <> '<') then Complain('missing <', v, s, at0 + 2);
      k := i + 1;
      while (k <= Length(s)) and (s[k] <> '>') do Inc(k);
      nm := Copy(s, i + 1, k - i - 1);
      if k > Length(s) then
      begin
        if nm = '' then Complain('missing group name', v, s, at0 + 3);
        Complain('missing >, unterminated name', v, s, at0 + 3);
      end;
      if nm = '' then Complain('missing group name', v, s, at0 + 3);
      i := k + 1;
      digits := True;
      g := 0;
      for j := 1 to Length(nm) do
        if (nm[j] < '0') or (nm[j] > '9') then digits := False
        else if g < 100000000 then g := g * 10 + Ord(nm[j]) - 48;
      if not digits then
      begin
        g := -1;
        for j := 0 to Length(p.FRe.names) - 1 do
          if p.FRe.names[j] = nm then g := p.FRe.nameGroup[j];
        if g < 0 then
        begin
          if not pystr_isidentifier(nm) then
            Complain('bad character in group name ' + pyrepr_of(nm), v, s, at0 + 3);
          raise IndexError.Create('unknown group name ' + pyrepr_of(nm));
        end;
      end;
      AddGroup(g, at0 + 3);
    end
    else if c = '0' then
    begin
      g := 0;
      k := 0;
      while (k < 2) and Dig(i, '7') do begin g := g * 8 + Ord(s[i]) - 48; Inc(i); Inc(k); end;
      if isBytes then cur := cur + Chr(g and 255) else cur := cur + pychr_s(g and 255);
    end
    else if (c >= '1') and (c <= '9') then
    begin
      g := Ord(c) - 48;
      if Dig(i, '9') then
      begin
        if (c <= '7') and Dig(i, '7') and Dig(i + 1, '7') then
        begin
          g := (g * 8 + Ord(s[i]) - 48) * 8 + Ord(s[i + 1]) - 48;
          i := i + 2;
          if g > 255 then
            Complain('octal escape value ' + Copy(s, i - 4, 4) + ' outside of range 0-0o377', v, s, at0);
          if isBytes then cur := cur + Chr(g) else cur := cur + pychr_s(g);
          Continue;
        end;
        g := g * 10 + Ord(s[i]) - 48;
        Inc(i);
      end;
      AddGroup(g, at0 + 1);
    end
    else
      case c of
        'a': cur := cur + #7;
        'b': cur := cur + #8;
        'f': cur := cur + #12;
        'n': cur := cur + #10;
        'r': cur := cur + #13;
        't': cur := cur + #9;
        'v': cur := cur + #11;
        '\': cur := cur + '\';
      else
        if ((c >= 'a') and (c <= 'z')) or ((c >= 'A') and (c <= 'Z')) then
          Complain('bad escape \' + c, v, s, at0);
        cur := cur + '\' + c;
      end;
  end;
  t.text[t.n] := cur;
end;

procedure ExpandInto(const t: TTemplate; const m: TReMatch; const s: AnsiString; var o: TReText);
var k, g: Integer;
begin
  for k := 0 to t.n - 1 do
  begin
    ReTextAdd(o, t.text[k], 1, Length(t.text[k]));
    g := t.group[k];
    if m.starts[g] > 0 then ReTextAdd(o, s, m.starts[g], m.stops[g] - m.starts[g]);
  end;
  ReTextAdd(o, t.text[t.n], 1, Length(t.text[t.n]));
end;

function TPyReMatch.expand(const template: Variant): Variant;
var t: TTemplate; o: TReText;
begin
  ParseTemplate(template, TPyRePattern(pyvarobj(Self.&re)), t);
  o.s := ''; o.n := 0;
  ExpandInto(t, FM, FText, o);
  Result := Give(ReTextDone(o), FBytes);
end;

{ ---- TPyRePattern ------------------------------------------------------------ }

{ nil, which is None, when there is no match }
function MakeMatch(p: TPyRePattern; const raw: TReMatch; const subj: Variant; const s: AnsiString;
                   from, stop: Integer): TPyReMatch;
begin
  if not raw.matched then begin Result := nil; Exit; end;
  Result := TPyReMatch.Create;
  Result.&string := subj;
  Result.&re := p;
  Result.FText := s;
  Result.FBytes := p.FBytes;
  Result.FM := raw;
  Result.FPos := from;
  Result.FStop := stop;
  Result.FBaseB := 0;
  Result.FBaseC := 0;
end;

{ from and stop as ReExec takes them, for the characters pos .. endpos-1 }
procedure Bounds(const s: AnsiString; pos, endpos: Integer; isBytes: Boolean; var sc: TScan);
begin
  sc.stop := ByteOf(s, endpos, isBytes) + 1;
  sc.from := ByteOf(s, pos, isBytes) + 1;
  if endpos < 0 then sc.stop := 1;
  sc.bar := 0;
end;

function NextMatch(p: TPyRePattern; const s: AnsiString; var sc: TScan; var m: TReMatch): Boolean;
begin
  m := ReExec(p.FRe, s, sc.from, sc.stop, RE_SEARCH, sc.bar);
  Result := m.matched;
  if not Result then Exit;
  sc.from := m.stops[0];
  if m.stops[0] = m.starts[0] then sc.bar := sc.from else sc.bar := 0;
end;

function One(p: TPyRePattern; const subj: Variant; pos, endpos, how: Integer): TPyReMatch;
var s: AnsiString; sc: TScan;
begin
  TakeSubject(subj, p.FBytes, s);
  Bounds(s, pos, endpos, p.FBytes, sc);
  Result := MakeMatch(p, ReExec(p.FRe, s, sc.from, sc.stop, how, 0), subj, s, sc.from - 1, sc.stop - 1);
end;

function TPyRePattern.match(const &string: Variant; pos: Integer; endpos: Integer): TPyReMatch;
begin
  Result := One(Self, &string, pos, endpos, RE_ANCHOR);
end;

function TPyRePattern.search(const &string: Variant; pos: Integer; endpos: Integer): TPyReMatch;
begin
  Result := One(Self, &string, pos, endpos, RE_SEARCH);
end;

function TPyRePattern.fullmatch(const &string: Variant; pos: Integer; endpos: Integer): TPyReMatch;
begin
  Result := One(Self, &string, pos, endpos, RE_FULL);
end;

function TPyRePattern.findall(const &string: Variant; pos: Integer; endpos: Integer): TPyList;
var s: AnsiString; sc: TScan; m: TReMatch; g: Integer; row: TPyList;
begin
  TakeSubject(&string, FBytes, s);
  Bounds(s, pos, endpos, FBytes, sc);
  Result := TPyList.Create;
  while NextMatch(Self, s, sc, m) do
    if FRe.groupCount <= 2 then
      Result.append(Give(ReGroup(m, s, FRe.groupCount - 1), FBytes))
    else
    begin
      row := TPyList.Create;
      row.FKind := PYSEQ_TUPLE;
      for g := 1 to FRe.groupCount - 1 do row.append(Give(ReGroup(m, s, g), FBytes));
      Result.append(row);
      PXXObjRelease(Pointer(row));    { the list has its own reference }
    end;
end;

function TPyRePattern.finditer(const &string: Variant; pos: Integer; endpos: Integer): TPyIter;
var s: AnsiString; sc: TScan; m: TReMatch; all: TPyList; one: TPyReMatch; from, b, c: Integer;
begin
  TakeSubject(&string, FBytes, s);
  Bounds(s, pos, endpos, FBytes, sc);
  from := sc.from - 1;
  all := TPyList.Create;
  b := 0; c := 0;
  while NextMatch(Self, s, sc, m) do
  begin
    one := MakeMatch(Self, m, &string, s, from, sc.stop - 1);
    { so that .start() need not count from the beginning every time }
    if not FBytes then c := c + CharsIn(s, b, m.starts[0] - 1);
    b := m.starts[0] - 1;
    one.FBaseB := b;
    one.FBaseC := c;
    all.append(one);
    PXXObjRelease(Pointer(one));
  end;
  Result := pyiter_of_list(all);
  PXXObjRelease(Pointer(all));
end;

function TPyRePattern.split(const &string: Variant; maxsplit: Integer): TPyList;
var s: AnsiString; sc: TScan; m: TReMatch; g, done, pos: Integer;
begin
  TakeSubject(&string, FBytes, s);
  Bounds(s, 0, Length(s), FBytes, sc);
  Result := TPyList.Create;
  pos := 1;
  done := 0;
  while ((maxsplit = 0) or (done < maxsplit)) and NextMatch(Self, s, sc, m) do
  begin
    Result.append(Give(Copy(s, pos, m.starts[0] - pos), FBytes));
    { the groups are part of the answer }
    for g := 1 to FRe.groupCount - 1 do
      if m.starts[g] <= 0 then Result.append(pynone)
      else Result.append(Give(ReGroup(m, s, g), FBytes));
    pos := m.stops[0];
    Inc(done);
  end;
  Result.append(Give(Copy(s, pos, Length(s) - pos + 1), FBytes));
end;

{ count: 0 is every match, less than 0 none }
function Replace(p: TPyRePattern; const repl, subj: Variant; count: Integer; var done: Integer): AnsiString;
var s, r, u: AnsiString; sc: TScan; m: TReMatch; t: TTemplate; pos, piece: Integer;
    call, b: Boolean; mv, rv: Variant; o: TReText;
begin
  TakeSubject(subj, p.FBytes, s);
  Bounds(s, 0, Length(s), p.FBytes, sc);
  call := callable(repl);
  if not call then ParseTemplate(repl, p, t);
  o.s := ''; o.n := 0;
  pos := 1;
  done := 0;
  piece := 0;
  while ((count = 0) or (done < count)) and NextMatch(p, s, sc, m) do
  begin
    ReTextAdd(o, s, pos, m.starts[0] - pos);
    if m.starts[0] > pos then Inc(piece);
    if call then
    begin
      mv := MakeMatch(p, m, subj, s, 0, Length(s));
      rv := PyCallKeyVar(repl, mv);
      if pyvartag(rv) <> 0 then
      begin
        if (not TakeText(rv, r, b)) or (b <> p.FBytes) then
        begin
          Str(piece, u);
          if p.FBytes then r := 'a bytes-like object' else r := 'str instance';
          raise TypeError.Create('sequence item ' + u + ': expected ' + r + ', ' +
                                 pytype_name_v(rv) + ' found');
        end;
        Inc(piece);
        ReTextAdd(o, r, 1, Length(r));
      end;
    end
    else ExpandInto(t, m, s, o);
    pos := m.stops[0];
    Inc(done);
  end;
  if done = 0 then Result := s
  else
  begin
    ReTextAdd(o, s, pos, Length(s) - pos + 1);
    Result := ReTextDone(o);
  end;
end;

function TPyRePattern.sub(const repl, &string: Variant; count: Integer): Variant;
var n: Integer;
begin
  Result := Give(Replace(Self, repl, &string, count, n), FBytes);
end;

function TPyRePattern.subn(const repl, &string: Variant; count: Integer): TPyList;
var n: Integer; s: AnsiString;
begin
  s := Replace(Self, repl, &string, count, n);
  Result := TPyList.Create;
  Result.FKind := PYSEQ_TUPLE;
  Result.append(Give(s, FBytes));
  Result.append(n);
end;

function TPyRePattern.__prop_get_groupindex: TPyDict;
var k: Integer;
begin
  Result := TPyDict.Create;
  for k := 0 to Length(FRe.names) - 1 do Result.store(FRe.names[k], FRe.nameGroup[k]);
end;

function TPyRePattern.__repr__: AnsiString;
var f: AnsiString;

  procedure Flag(bit: Integer; const nm: AnsiString);
  begin
    if (flags and bit) = 0 then Exit;
    if f <> '' then f := f + '|';
    f := f + 're.' + nm;
  end;

begin
  f := '';
  Flag(RE_IGNORECASE, 'IGNORECASE');
  Flag(RE_LOCALE, 'LOCALE');
  Flag(RE_MULTILINE, 'MULTILINE');
  Flag(RE_DOTALL, 'DOTALL');
  Flag(RE_VERBOSE, 'VERBOSE');
  Flag(RE_ASCII, 'ASCII');
  Result := 're.compile(' + ShortRepr(pattern, 200);
  if f <> '' then Result := Result + ', ' + f;
  Result := Result + ')';
end;

{ ---- module level -------------------------------------------------------- }

{ Compiled patterns are kept, as CPython keeps them: a module-level function
  compiles on every call otherwise. Nothing is ever thrown out, so what this
  holds is the number of DIFFERENT patterns a program mentions, not the number
  of calls. CPython empties its cache now and then; there a pattern in use
  survives that, being counted, and here a TPyReMatch would be left with nothing. }
var
  PatCacheSrc: array of AnsiString;
  PatCacheFlg: array of Integer;
  PatCacheVal: array of TPyRePattern;
  PatLast: Integer;

function MakePattern(const pattern: Variant; flags: Integer): TPyRePattern;
var k, n, key: Integer; o: TObject; s: AnsiString; b: Boolean;
begin
  if pyvar_is_objtag(pattern) then
  begin
    o := TObject(pyvarobj(pattern));
    if o is TPyRePattern then
    begin
      if flags <> 0 then
        raise ValueError.Create('cannot process flags argument with a compiled pattern');
      Result := TPyRePattern(o);
      Exit;
    end;
  end;
  if not TakeText(pattern, s, b) then
    raise TypeError.Create('first argument must be string or compiled pattern');
  key := flags;
  if b then key := key or RE_BYTES;
  {$ifdef PXX_THREADSAFE}
  if PyThreadsOn then if PyCacheEnter then begin try Result := MakePattern(pattern, flags); finally PyCacheLeave; end; Exit; end;
  {$endif}
  n := Length(PatCacheSrc);
  if (PatLast < n) and (PatCacheFlg[PatLast] = key) and (PatCacheSrc[PatLast] = s) then
  begin
    Result := PatCacheVal[PatLast];
    Exit;
  end;
  for k := 0 to n - 1 do
    if (PatCacheFlg[k] = key) and (PatCacheSrc[k] = s) then
    begin
      PatLast := k;
      Result := PatCacheVal[k];
      Exit;
    end;
  Result := TPyRePattern.Create;
  Result.pattern := pattern;
  Result.FBytes := b;
  Result.FRe := ReCompile(s, key);
  if not Result.FRe.ok then
    Complain(Result.FRe.error, pattern, s, Result.FRe.errorPos);
  Result.flags := Result.FRe.flags and not RE_BYTES;
  if (not b) and ((Result.flags and RE_ASCII) = 0) then
    Result.flags := Result.flags or RE_UNICODE;
  Result.groups := Result.FRe.groupCount - 1;
  SetLength(PatCacheSrc, n + 1);
  SetLength(PatCacheFlg, n + 1);
  SetLength(PatCacheVal, n + 1);
  PatCacheSrc[n] := s;
  PatCacheFlg[n] := key;
  PatCacheVal[n] := Result;
  PatLast := n;
end;

function compile(const pattern: Variant; flags: Integer): TPyRePattern;
begin
  Result := MakePattern(pattern, flags);
end;

function match(const pattern, &string: Variant; flags: Integer): TPyReMatch;
begin
  Result := One(MakePattern(pattern, flags), &string, 0, 2147483647, RE_ANCHOR);
end;

function search(const pattern, &string: Variant; flags: Integer): TPyReMatch;
begin
  Result := One(MakePattern(pattern, flags), &string, 0, 2147483647, RE_SEARCH);
end;

function fullmatch(const pattern, &string: Variant; flags: Integer): TPyReMatch;
begin
  Result := One(MakePattern(pattern, flags), &string, 0, 2147483647, RE_FULL);
end;

function findall(const pattern, &string: Variant; flags: Integer): TPyList;
begin
  Result := MakePattern(pattern, flags).findall(&string);
end;

function finditer(const pattern, &string: Variant; flags: Integer): TPyIter;
begin
  Result := MakePattern(pattern, flags).finditer(&string);
end;

function split(const pattern, &string: Variant; maxsplit: Integer; flags: Integer): TPyList;
begin
  Result := MakePattern(pattern, flags).split(&string, maxsplit);
end;

function sub(const pattern, repl, &string: Variant; count: Integer; flags: Integer): Variant;
begin
  Result := MakePattern(pattern, flags).sub(repl, &string, count);
end;

function subn(const pattern, repl, &string: Variant; count: Integer; flags: Integer): TPyList;
begin
  Result := MakePattern(pattern, flags).subn(repl, &string, count);
end;

function escape(const pattern: Variant): Variant;
var s, r: AnsiString; k: Integer; b: Boolean;
begin
  if not TakeText(pattern, s, b) then
    raise TypeError.Create('expected string or bytes-like object, got ''' +
                           pytype_name_v(pattern) + '''');
  r := '';
  for k := 1 to Length(s) do
  begin
    case s[k] of
      '(', ')', '[', ']', '{', '}', '?', '*', '+', '-', '|', '^', '$', '\',
      '.', '&', '~', '#', ' ', #9..#13: r := r + '\';
    end;
    r := r + s[k];
  end;
  Result := Give(r, b);
end;

{ Nothing to do: see the cache above. }
procedure purge;
begin
end;

initialization
  ReLowerHook := @PyCpLower;
  ReUpperHook := @PyCpUpper;
  ReWordHook := @pycp_isalnum;
  ReDigitHook := @pycp_isdecimal;
end.
