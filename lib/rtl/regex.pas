{ SPDX-License-Identifier: Zlib }
unit regex;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ Regular expressions: a pattern compiler and a backtracking matcher, with the
  syntax and the answers of Python's `re`.

  Language-neutral: the Nil-Python `re` module (re.pas) is a thin layer over it,
  and it is equally callable from Pascal.

  A pattern is parsed into a tree, the tree becomes a small program, and the
  program runs over the subject. What to try next when a branch fails lies on an
  explicit stack, together with what must be put back (a group's bounds, a
  loop's count), so a long subject does not nest calls. Calls nest only for
  lookaround and atomic groups, as deep as the pattern writes them.

  A repeat of ONE character (`[a-z]+`, `.*`) is one instruction with one stack
  entry, however long it runs; a repeat of a group counts in a loop register.

  Strings are UTF-8: `.` and a class take a whole code point. RE_BYTES makes
  every byte a character. Offsets are BYTE offsets, 1-based.

  Case and character classes beyond ASCII come from the four hooks below. A
  program that sets none gets ASCII letters, digits and spaces, with every code
  point from 128 up counted as a letter.

  Not here: \N{NAME}, and matching by locale (RE_LOCALE is accepted, ignored). }

interface

const
  { Compile flags, combined with `or`; Python's values. }
  RE_NONE       = 0;
  RE_IGNORECASE = 2;
  RE_LOCALE     = 4;
  RE_MULTILINE  = 8;       { ^ and $ at every line }
  RE_DOTALL     = 16;      { `.` also matches a line end }
  RE_UNICODE    = 32;
  RE_VERBOSE    = 64;      { skip whitespace and # comments }
  RE_ASCII      = 256;     { \w \d \s \b know ASCII only }
  RE_BYTES      = 65536;   { a character is a byte }

type
  TReInstr = record
    op, x, y, z, w, v: Integer;
  end;

  { A character class: ranges of code points and categories, with the answer
    for ASCII worked out beforehand. }
  TReClass = record
    bits: array[0..3] of Integer;
    lo, hi: array of Integer;
    cats: Integer;
    negate, icase, ascii: Boolean;
  end;

  TRegex = record
    prog: array of TReInstr;
    progLen: Integer;
    classes: array of TReClass;
    classCount: Integer;
    groupCount: Integer;   { including group 0 }
    loopCount: Integer;
    flags: Integer;        { with those the pattern itself set, (?i) }
    names: array of AnsiString;       { the named groups, in order }
    nameGroup: array of Integer;
    first: array[0..7] of Integer;    { the bytes a match can start with }
    hasFirst: Boolean;
    ok: Boolean;
    error: AnsiString;     { Python's words, without the position }
    errorPos: Integer;     { 0-based, in characters; -1 when there is none }
  end;

  { Capture offsets, 1-based into the subject like every Pascal string index.
    starts[i] = 0 means group i did not participate. stops[i] is one past the
    last character, so the length is stops - starts. }
  TReMatch = record
    matched: Boolean;
    count: Integer;
    lastIndex: Integer;    { the group closed last, 0 for none }
    starts: array of Integer;
    stops: array of Integer;     { both empty when not matched }
  end;

  TReMapHook = function(cp: Int64): Int64;
  TReTestHook = function(cp: Int64): Boolean;

var
  ReLowerHook: TReMapHook = nil;     { for code points from 128 up }
  ReUpperHook: TReMapHook = nil;
  ReWordHook: TReTestHook = nil;
  ReDigitHook: TReTestHook = nil;

{ Compile a pattern. Check `.ok`; on failure `.error` says why and every match
  call reports no match. }
function ReCompile(const pattern: AnsiString; flags: Integer): TRegex;

{ Anchored at the start of the subject (Python re.match). }
function ReMatch(const re: TRegex; const s: AnsiString): TReMatch;

{ Anchored at the start AND required to reach the end (Python re.fullmatch). }
function ReFullMatch(const re: TRegex; const s: AnsiString): TReMatch;

{ First match at or after `from` (1-based). Python re.search. }
function ReSearchFrom(const re: TRegex; const s: AnsiString; from: Integer): TReMatch;
function ReSearch(const re: TRegex; const s: AnsiString): TReMatch;

{ All of the above in one. The subject ends before `stop`; an empty match at
  `notEmptyAt` is refused, which is how a scan goes on after an empty one. }
const
  RE_SEARCH = 0;
  RE_ANCHOR = 1;           { at `from` only }
  RE_FULL   = 2;           { from `from` up to `stop` }
function ReExec(const re: TRegex; const s: AnsiString; from, stop, how,
                notEmptyAt: Integer): TReMatch;

{ Text of a group, '' when it did not participate. }
function ReGroup(const m: TReMatch; const s: AnsiString; n: Integer): AnsiString;

{ All non-overlapping matches. An empty match may follow another match at once,
  as in Python. Returns how many were written to outMatches. }
function ReFindAll(const re: TRegex; const s: AnsiString;
                   var outMatches: array of TReMatch; maxOut: Integer): Integer;

{ Replace non-overlapping matches. `repl` may contain \1..\9 group references
  and \\ for a literal backslash. count < 0 replaces every match. }
function ReReplace(const re: TRegex; const s, repl: AnsiString;
                   count: Integer): AnsiString;

{ A string built from many pieces: `s := s + piece` copies all of s each time }
type
  TReText = record
    s: AnsiString;
    n: Integer;
  end;
procedure ReTextAdd(var t: TReText; const s: AnsiString; from, count: Integer);
function ReTextDone(var t: TReText): AnsiString;

{ Convenience for one-shot call sites: compile, match anchored, discard. }
function ReQuickMatch(const pattern, s: AnsiString; flags: Integer): Boolean;

implementation

const
  { program }
  oChar = 1;       { x = code point }
  oCharI = 2;      { x = it folded, y = that in upper case, z = 1: ASCII }
  oAny = 3;        { all but a line end }
  oAnyNL = 4;
  oSet = 5;        { x = class }
  oSplit = 6;      { x first, then y }
  oJmp = 7;
  oSave = 8;       { x = slot }
  oBos = 9;        { \A }
  oBol = 10;       { ^ with MULTILINE }
  oEos = 11;       { \Z }
  oEol = 12;       { $ }
  oEolM = 13;
  oWordB = 14;     { x = 1: \B; y = 1: ASCII }
  oRef = 15;       { x = group, y = 1: ignore case }
  oLook = 16;      { x = 1: negative; y = where it goes on; z = width behind, -1 ahead }
  oAtomic = 17;    { y = where it goes on }
  oCond = 18;      { x = group, y = else }
  oRep1 = 19;      { x..y times the next instruction, y = -1: any; z = mode }
  oInit = 20;      { x = loop }
  oLoop = 21;      { x = loop, y = exit, z..w times, v = mode }
  oOk = 22;        { end of a lookaround or an atomic group }
  oMatch = 23;
  oFail = 24;

  { tree }
  nEmpty = 0;
  nChar = 1;       { a = code point, b = 1: ignore case }
  nAny = 2;
  nAnyNL = 3;
  nSet = 4;        { a = class }
  nCat = 5;        { a = first child }
  nAlt = 6;        { a = first branch }
  nGroup = 7;      { a = child, b = group }
  nRep = 8;        { a = child, b..c times, d = mode }
  nAssert = 9;     { a = opcode, b, c = its x, y }
  nRef = 10;       { a = group, b = 1: ignore case }
  nLook = 11;      { a = child, b = 1: negative, c = 1: behind }
  nAtomic = 12;
  nCond = 13;      { a = group, b = yes, c = no or -1 }

  mGreedy = 0;
  mLazy = 1;
  mPossessive = 2;

  { categories }
  cDigit = 1;
  cNotDigit = 2;
  cSpace = 4;
  cNotSpace = 8;
  cWord = 16;
  cNotWord = 32;

  { stack entries, four numbers each: kind, a, b, c }
  uCap = 1;        { slot a was b }
  uCnt = 2;        { loop a had count b, last position c }
  kBranch = 3;     { go to a at b }
  kGreedy = 4;     { oRep1 before a, now at b, not below c }
  kLazy = 5;       { oRep1 at a, now at b, c times }
  kLoop = 6;       { enter the body of the loop at a, at b }

type
  TReNode = record
    kind, a, b, c, d, next, pos0: Integer;
  end;

  TReParser = record
    pat: AnsiString;
    i: Integer;                 { 1-based }
    bytes: Boolean;
    nodes: array of TReNode;
    n: Integer;
    open: array of Boolean;     { is group g still open? }
    condPos: array of Integer;  { (?(2)..) read before group 2 }
    condGroup: array of Integer;
    again: Boolean;             { (?x) found: once more, now verbose }
    err: AnsiString;
    errPos: Integer;
  end;

  TReState = record
    { two per group, then the last closed group; then two per loop: its count
      and where its last round began. One block, as a match often is over
      before four would have been allocated. }
    caps: array of Integer;
    loops: Integer;             { where the loops start in it }
    stk: array of Integer;
    top: Integer;
    start, stop: Integer;
    full: Boolean;
    notEmptyAt: Integer;
  end;

{ ---- characters ---------------------------------------------------------- }

{ The code point at s[i], i <= stop - 1, and how many bytes it takes. A byte
  that starts no valid sequence stands for itself. }
function CpAt(const s: AnsiString; i, stop: Integer; bytes: Boolean; var len: Integer): Integer;
var b, n, k, cp: Integer;
begin
  b := Ord(s[i]);
  len := 1;
  Result := b;
  if (b < $C2) or bytes or (b > $F4) then Exit;
  if b < $E0 then begin n := 2; cp := b and $1F; end
  else if b < $F0 then begin n := 3; cp := b and $0F; end
  else begin n := 4; cp := b and $07; end;
  if i + n > stop then Exit;
  for k := 1 to n - 1 do
  begin
    b := Ord(s[i + k]);
    if (b and $C0) <> $80 then Exit;
    cp := (cp shl 6) or (b and $3F);
  end;
  len := n;
  Result := cp;
end;

{ Where the character before position i starts; i > from. }
function CpBefore(const s: AnsiString; i, from: Integer; bytes: Boolean): Integer;
var k, len: Integer;
begin
  Result := i - 1;
  if bytes or (Ord(s[Result]) < $80) then Exit;
  k := Result;
  while (k > from) and (i - k < 4) and ((Ord(s[k]) and $C0) = $80) do Dec(k);
  CpAt(s, k, i, False, len);
  if k + len = i then Result := k;
end;

function LowerCp(cp: Integer; ascii: Boolean): Integer;
begin
  Result := cp;
  if cp < 128 then
  begin
    if (cp >= 65) and (cp <= 90) then Result := cp + 32;
  end
  else if (not ascii) and (ReLowerHook <> nil) then Result := ReLowerHook(cp);
end;

function UpperCp(cp: Integer; ascii: Boolean): Integer;
begin
  Result := cp;
  if cp < 128 then
  begin
    if (cp >= 97) and (cp <= 122) then Result := cp - 32;
  end
  else if (not ascii) and (ReUpperHook <> nil) then Result := ReUpperHook(cp);
end;

{ Two characters are the same but for case when this is equal: by way of the
  upper case, so that the long s is an s and a final sigma a sigma. The last
  four have no single upper or lower case to meet at. }
function FoldCp(cp: Integer; ascii: Boolean): Integer;
begin
  Result := LowerCp(cp, ascii);
  if (cp < 128) or ascii then Exit;
  Result := LowerCp(UpperCp(Result, False), False);
  case Result of
    $130: Result := 105;
    $1FD3: Result := $390;
    $1FE3: Result := $3B0;
    $FB05: Result := $FB06;
  end;
end;

function IsDigitCp(cp: Integer; ascii: Boolean): Boolean;
begin
  if cp < 128 then Result := (cp >= 48) and (cp <= 57)
  else Result := (not ascii) and (ReDigitHook <> nil) and ReDigitHook(cp);
end;

function IsWordCp(cp: Integer; ascii: Boolean): Boolean;
begin
  if cp < 128 then
    Result := ((cp >= 97) and (cp <= 122)) or ((cp >= 65) and (cp <= 90)) or
              ((cp >= 48) and (cp <= 57)) or (cp = 95)
  else if ascii then Result := False
  else if ReWordHook <> nil then Result := ReWordHook(cp)
  else Result := True;
end;

function IsSpaceCp(cp: Integer; ascii: Boolean): Boolean;
begin
  if cp < 128 then
    Result := (cp = 32) or ((cp >= 9) and (cp <= 13)) or
              ((not ascii) and (cp >= 28) and (cp <= 31))
  else
    Result := (not ascii) and
              ((cp = $85) or (cp = $A0) or (cp = $1680) or ((cp >= $2000) and (cp <= $200A)) or
               (cp = $2028) or (cp = $2029) or (cp = $202F) or (cp = $205F) or (cp = $3000));
end;

function ClassRaw(const c: TReClass; cp: Integer): Boolean;
var i: Integer;
begin
  Result := True;
  for i := 0 to Length(c.lo) - 1 do
    if (cp >= c.lo[i]) and (cp <= c.hi[i]) then Exit;
  if c.cats <> 0 then
  begin
    if ((c.cats and cDigit) <> 0) and IsDigitCp(cp, c.ascii) then Exit;
    if ((c.cats and cNotDigit) <> 0) and not IsDigitCp(cp, c.ascii) then Exit;
    if ((c.cats and cSpace) <> 0) and IsSpaceCp(cp, c.ascii) then Exit;
    if ((c.cats and cNotSpace) <> 0) and not IsSpaceCp(cp, c.ascii) then Exit;
    if ((c.cats and cWord) <> 0) and IsWordCp(cp, c.ascii) then Exit;
    if ((c.cats and cNotWord) <> 0) and not IsWordCp(cp, c.ascii) then Exit;
  end;
  Result := False;
end;

function ClassFull(const c: TReClass; cp: Integer): Boolean;
var f, u, i: Integer;
begin
  Result := ClassRaw(c, cp);
  if c.icase and not Result then
  begin
    f := FoldCp(cp, c.ascii);
    u := UpperCp(f, c.ascii);
    if f <> cp then Result := ClassRaw(c, f);
    if (u <> cp) and not Result then Result := ClassRaw(c, u);
    if not c.ascii then
      for i := 0 to Length(c.lo) - 1 do
        if (c.lo[i] = c.hi[i]) and (c.lo[i] >= 128) and not Result then
          Result := FoldCp(c.lo[i], False) = f;
  end;
  Result := Result <> c.negate;
end;

function ClassHas(const c: TReClass; cp: Integer): Boolean;
begin
  if cp < 128 then
    Result := ((c.bits[cp shr 5] shr (cp and 31)) and 1) = 1
  else
    Result := ClassFull(c, cp);
end;

{ ---- the parser ---------------------------------------------------------- }

procedure Fail(var p: TReParser; const msg: AnsiString; at: Integer);
var k, c: Integer;
begin
  if p.err <> '' then Exit;
  p.err := msg;
  { a position counts characters }
  c := 0;
  for k := 1 to at - 1 do
    if p.bytes or (k > Length(p.pat)) or ((Ord(p.pat[k]) and $C0) <> $80) then Inc(c);
  p.errPos := c;
end;

function NewNode(var p: TReParser; kind, a, b, c: Integer): Integer;
begin
  if p.n >= Length(p.nodes) then SetLength(p.nodes, p.n * 2 + 16);
  Result := p.n;
  Inc(p.n);
  p.nodes[Result].kind := kind;
  p.nodes[Result].a := a;
  p.nodes[Result].b := b;
  p.nodes[Result].c := c;
  p.nodes[Result].d := 0;
  p.nodes[Result].next := -1;
  p.nodes[Result].pos0 := p.i;
end;

function At(const p: TReParser; k: Integer): Char;
begin
  if (k >= 1) and (k <= Length(p.pat)) then Result := p.pat[k] else Result := #0;
end;

function Left(const p: TReParser): Boolean;
begin
  Result := (p.i <= Length(p.pat)) and (p.err = '');
end;

function IntStr(n: Integer): AnsiString;
begin
  Str(n, Result);
end;

function DigitOf(c: Char; base: Integer): Integer;
begin
  Result := -1;
  if (c >= '0') and (c <= '9') then Result := Ord(c) - 48
  else if (c >= 'a') and (c <= 'f') then Result := Ord(c) - 87
  else if (c >= 'A') and (c <= 'F') then Result := Ord(c) - 55;
  if Result >= base then Result := -1;
end;

function NewClass(var re: TRegex; flags: Integer): Integer;
begin
  Result := re.classCount;
  Inc(re.classCount);
  SetLength(re.classes, re.classCount);
  SetLength(re.classes[Result].lo, 0);
  SetLength(re.classes[Result].hi, 0);
  re.classes[Result].cats := 0;
  re.classes[Result].negate := False;
  re.classes[Result].icase := (flags and RE_IGNORECASE) <> 0;
  re.classes[Result].ascii := (flags and (RE_ASCII or RE_BYTES)) <> 0;
end;

procedure ClassAdd(var re: TRegex; c, lo, hi: Integer);
var k: Integer;
begin
  k := Length(re.classes[c].lo);
  SetLength(re.classes[c].lo, k + 1);
  SetLength(re.classes[c].hi, k + 1);
  re.classes[c].lo[k] := lo;
  re.classes[c].hi[k] := hi;
end;

procedure ClassDone(var re: TRegex; c: Integer);
var k: Integer;
begin
  for k := 0 to 3 do re.classes[c].bits[k] := 0;
  for k := 0 to 127 do
    if ClassFull(re.classes[c], k) then
      re.classes[c].bits[k shr 5] := re.classes[c].bits[k shr 5] or (Integer(1) shl (k and 31));
end;

function CatOf(c: Char): Integer;
begin
  case c of
    'd': Result := cDigit;
    'D': Result := cNotDigit;
    's': Result := cSpace;
    'S': Result := cNotSpace;
    'w': Result := cWord;
    'W': Result := cNotWord;
  else Result := 0;
  end;
end;

{ \x41, \u0041, \U00000041: the digits after the letter at p.i }
function HexEscape(var p: TReParser; at0, n: Integer): Integer;
var k, d: Integer;
begin
  Result := 0;
  Inc(p.i);
  for k := 1 to n do
  begin
    d := DigitOf(At(p, p.i), 16);
    if d < 0 then
    begin
      Fail(p, 'incomplete escape ' + Copy(p.pat, at0, p.i - at0), at0);
      Exit;
    end;
    Result := Result * 16 + d;
    Inc(p.i);
  end;
  if (Result < 0) or (Result > $10FFFF) then
    Fail(p, 'bad escape ' + Copy(p.pat, at0, p.i - at0), at0);
end;

{ The character an escape stands for that means the same inside and outside a
  class; p.i is at the letter. -1 when it is none of these. }
function PlainEscape(var p: TReParser; at0: Integer): Integer;
var c: Char; len: Integer;
begin
  c := At(p, p.i);
  Result := -1;
  case c of
    'a': Result := 7;
    'f': Result := 12;
    'n': Result := 10;
    'r': Result := 13;
    't': Result := 9;
    'v': Result := 11;
    '\': Result := 92;
    'x': begin Result := HexEscape(p, at0, 2); Exit; end;
    'u': if not p.bytes then begin Result := HexEscape(p, at0, 4); Exit; end;
    'U': if not p.bytes then begin Result := HexEscape(p, at0, 8); Exit; end;
  end;
  if Result >= 0 then begin Inc(p.i); Exit; end;
  if ((c >= 'a') and (c <= 'z')) or ((c >= 'A') and (c <= 'Z')) or
     ((c >= '0') and (c <= '9')) then Exit;
  Result := CpAt(p.pat, p.i, Length(p.pat) + 1, p.bytes, len);
  p.i := p.i + len;
end;

{ up to n octal digits at p.i }
function Octal(var p: TReParser; n: Integer): Integer;
begin
  Result := 0;
  while (n > 0) and (DigitOf(At(p, p.i), 8) >= 0) do
  begin
    Result := Result * 8 + DigitOf(At(p, p.i), 8);
    Inc(p.i);
    Dec(n);
  end;
end;

{ One end of a range in a class: a code point, or -1 with the category in cat }
function ClassItem(var p: TReParser; var cat: Integer): Integer;
var at0, len: Integer; c: Char;
begin
  cat := 0;
  at0 := p.i;
  if At(p, p.i) <> '\' then
  begin
    Result := CpAt(p.pat, p.i, Length(p.pat) + 1, p.bytes, len);
    p.i := p.i + len;
    Exit;
  end;
  Inc(p.i);
  Result := -1;
  if p.i > Length(p.pat) then begin Fail(p, 'bad escape (end of pattern)', at0); Exit; end;
  c := At(p, p.i);
  cat := CatOf(c);
  if cat <> 0 then begin Inc(p.i); Exit; end;
  if c = 'b' then begin Result := 8; Inc(p.i); Exit; end;
  if DigitOf(c, 8) >= 0 then
  begin
    Result := Octal(p, 3);
    if Result > 255 then
      Fail(p, 'octal escape value ' + Copy(p.pat, at0, p.i - at0) + ' outside of range 0-0o377', at0);
    Exit;
  end;
  Result := PlainEscape(p, at0);
  if Result < 0 then Fail(p, 'bad escape ' + Copy(p.pat, at0, 2), at0);
end;

function ParseClass(var p: TReParser; var re: TRegex; flags: Integer): Integer;
var open0, item0, c, lo, hi, cat, cat2: Integer; first: Boolean;
begin
  Result := -1;
  open0 := p.i;
  Inc(p.i);
  c := NewClass(re, flags);
  if At(p, p.i) = '^' then
  begin
    re.classes[c].negate := True;
    Inc(p.i);
  end;
  first := True;
  while True do
  begin
    if p.err <> '' then Exit;
    if p.i > Length(p.pat) then
    begin
      Fail(p, 'unterminated character set', open0);
      Exit;
    end;
    if (At(p, p.i) = ']') and not first then begin Inc(p.i); Break; end;
    first := False;
    item0 := p.i;
    lo := ClassItem(p, cat);
    if p.err <> '' then Exit;
    if (At(p, p.i) = '-') and (p.i <= Length(p.pat)) then
    begin
      if p.i + 1 > Length(p.pat) then
      begin
        Fail(p, 'unterminated character set', open0);
        Exit;
      end;
      if At(p, p.i + 1) <> ']' then
      begin
        Inc(p.i);
        hi := ClassItem(p, cat2);
        if p.err <> '' then Exit;
        if (cat <> 0) or (cat2 <> 0) or (hi < lo) then
        begin
          Fail(p, 'bad character range ' + Copy(p.pat, item0, p.i - item0), item0);
          Exit;
        end;
        ClassAdd(re, c, lo, hi);
        Continue;
      end;
    end;
    if cat <> 0 then re.classes[c].cats := re.classes[c].cats or cat
    else ClassAdd(re, c, lo, lo);
  end;
  ClassDone(re, c);
  if (Length(re.classes[c].lo) = 1) and (re.classes[c].lo[0] = re.classes[c].hi[0]) and
     (re.classes[c].cats = 0) and not re.classes[c].negate then
    Result := NewNode(p, nChar, re.classes[c].lo[0], (flags and RE_IGNORECASE) shr 1, 0)
  else
    Result := NewNode(p, nSet, c, 0, 0);
end;

function CatNode(var p: TReParser; var re: TRegex; flags, cat: Integer): Integer;
var c: Integer;
begin
  c := NewClass(re, flags and not RE_IGNORECASE);
  re.classes[c].cats := cat;
  ClassDone(re, c);
  Result := NewNode(p, nSet, c, 0, 0);
end;

function FindName(const re: TRegex; const nm: AnsiString): Integer;
var k: Integer;
begin
  Result := -1;
  for k := 0 to Length(re.names) - 1 do
    if re.names[k] = nm then begin Result := re.nameGroup[k]; Exit; end;
end;

{ A name in an error message, as repr() writes it }
function Quoted(const s: AnsiString): AnsiString;
var k: Integer; q: Char;
begin
  q := '''';
  if (Pos('''', s) > 0) and (Pos('"', s) = 0) then q := '"';
  Result := q;
  for k := 1 to Length(s) do
    case s[k] of
      #10: Result := Result + '\n';
      #13: Result := Result + '\r';
      #9: Result := Result + '\t';
      '\': Result := Result + '\\';
    else
      if s[k] = q then Result := Result + '\';
      Result := Result + s[k];
    end;
  Result := Result + q;
end;

{ What the pattern has at k, for an error message: an escape is one thing }
function Token(const p: TReParser; k: Integer): AnsiString;
var len: Integer;
begin
  Result := '';
  if k > Length(p.pat) then Exit;
  if p.pat[k] = '\' then Inc(k);
  if k > Length(p.pat) then begin Result := '\'; Exit; end;
  CpAt(p.pat, k, Length(p.pat) + 1, p.bytes, len);
  Result := Copy(p.pat, k, len);
  if p.pat[k - 1] = '\' then Result := '\' + Result;
end;

{ A group name up to `close`; p.i is at its first character. }
function ReadName(var p: TReParser; close: Char): AnsiString;
var at0, k: Integer; c: Char; good: Boolean;
begin
  at0 := p.i;
  while (p.i <= Length(p.pat)) and (At(p, p.i) <> close) do
    if At(p, p.i) = '\' then p.i := p.i + 2 else Inc(p.i);
  Result := Copy(p.pat, at0, p.i - at0);
  if p.i > Length(p.pat) then
  begin
    if Result = '' then Fail(p, 'missing group name', at0)
    else Fail(p, 'missing ' + close + ', unterminated name', at0);
    Exit;
  end;
  Inc(p.i);
  if Result = '' then begin Fail(p, 'missing group name', at0); Exit; end;
  good := True;
  for k := 1 to Length(Result) do
  begin
    c := Result[k];
    if not (((c >= 'a') and (c <= 'z')) or ((c >= 'A') and (c <= 'Z')) or (c = '_') or
            (Ord(c) >= 128) or ((k > 1) and (c >= '0') and (c <= '9'))) then good := False;
  end;
  { (?(1)...) names its group by number }
  if (not good) and (p.pat[at0 - 1] = '(') then
  begin
    good := True;
    for k := 1 to Length(Result) do
      if (Result[k] < '0') or (Result[k] > '9') then good := False;
  end;
  if not good then
    Fail(p, 'bad character in group name ' + Quoted(Result), at0);
end;

function ParseAlt(var p: TReParser; var re: TRegex; var flags: Integer; depth: Integer): Integer; forward;

{ The escape at p.i, outside a class }
function ParseEscape(var p: TReParser; var re: TRegex; flags: Integer): Integer;
var at0, v, ascii: Integer; c, d: Char;
begin
  Result := -1;
  at0 := p.i;
  Inc(p.i);
  if p.i > Length(p.pat) then begin Fail(p, 'bad escape (end of pattern)', at0); Exit; end;
  c := At(p, p.i);
  ascii := 0;
  if (flags and (RE_ASCII or RE_BYTES)) <> 0 then ascii := 1;
  v := CatOf(c);
  if v <> 0 then begin Inc(p.i); Result := CatNode(p, re, flags, v); Exit; end;
  case c of
    'A': begin Inc(p.i); Result := NewNode(p, nAssert, oBos, 0, 0); Exit; end;
    'Z', 'z': begin Inc(p.i); Result := NewNode(p, nAssert, oEos, 0, 0); Exit; end;
    'b': begin Inc(p.i); Result := NewNode(p, nAssert, oWordB, 0, ascii); Exit; end;
    'B': begin Inc(p.i); Result := NewNode(p, nAssert, oWordB, 1, ascii); Exit; end;
  end;
  if c = '0' then
    v := Octal(p, 3)
  else if (c >= '1') and (c <= '9') then
  begin
    d := At(p, p.i + 1);
    if (DigitOf(c, 8) >= 0) and (DigitOf(d, 8) >= 0) and (DigitOf(At(p, p.i + 2), 8) >= 0) then
    begin
      v := Octal(p, 3);
      if v > 255 then
      begin
        Fail(p, 'octal escape value ' + Copy(p.pat, at0, p.i - at0) + ' outside of range 0-0o377', at0);
        Exit;
      end;
    end
    else
    begin
      v := Ord(c) - 48;
      Inc(p.i);
      if (d >= '0') and (d <= '9') then begin v := v * 10 + Ord(d) - 48; Inc(p.i); end;
      if v >= re.groupCount then
      begin
        Fail(p, 'invalid group reference ' + IntStr(v), at0 + 1);
        Exit;
      end;
      if p.open[v] then begin Fail(p, 'cannot refer to an open group', at0); Exit; end;
      Result := NewNode(p, nRef, v, (flags and RE_IGNORECASE) shr 1, ascii);
      Exit;
    end;
  end
  else
  begin
    v := PlainEscape(p, at0);
    if v < 0 then begin Fail(p, 'bad escape ' + Copy(p.pat, at0, 2), at0); Exit; end;
  end;
  if p.err <> '' then Exit;
  Result := NewNode(p, nChar, v, (flags and RE_IGNORECASE) shr 1, 0);
end;

function IsLetter(c: Char): Boolean;
begin
  Result := ((c >= 'a') and (c <= 'z')) or ((c >= 'A') and (c <= 'Z'));
end;

function FlagOf(c: Char): Integer;
begin
  case c of
    'i': Result := RE_IGNORECASE;
    'L': Result := RE_LOCALE;
    'm': Result := RE_MULTILINE;
    's': Result := RE_DOTALL;
    'x': Result := RE_VERBOSE;
    'a': Result := RE_ASCII;
    'u': Result := RE_UNICODE;
  else Result := 0;
  end;
end;

{ (?imsx) and (?im-sx:...); p.i is at the first letter or the `-`. A node, or
  -2 for flags that now hold for the whole pattern. }
function ParseFlags(var p: TReParser; var re: TRegex; var flags: Integer; depth, open0: Integer): Integer;
var add, del, f, sub: Integer; c: Char;
begin
  Result := -1;
  add := 0; del := 0;
  while FlagOf(At(p, p.i)) <> 0 do
  begin
    add := add or FlagOf(At(p, p.i));
    Inc(p.i);
  end;
  c := At(p, p.i);
  if p.i > Length(p.pat) then begin Fail(p, 'missing -, : or )', p.i); Exit; end;
  if c = ')' then
  begin
    Inc(p.i);
    if open0 <> 1 then
    begin
      Fail(p, 'global flags not at the start of the expression', open0);
      Exit;
    end;
    if ((add and RE_VERBOSE) <> 0) and ((flags and RE_VERBOSE) = 0) then p.again := True;
    flags := flags or add;
    re.flags := re.flags or add;
    Result := -2;
    Exit;
  end;
  if c = '-' then
  begin
    Inc(p.i);
    if FlagOf(At(p, p.i)) = 0 then 
    begin
      if IsLetter(At(p, p.i)) then Fail(p, 'unknown flag', p.i) else Fail(p, 'missing flag', p.i);
      Exit;
    end;
    while FlagOf(At(p, p.i)) <> 0 do
    begin
      del := del or FlagOf(At(p, p.i));
      Inc(p.i);
    end;
    c := At(p, p.i);
  end;
  if c <> ':' then
  begin
    if IsLetter(c) then Fail(p, 'unknown flag', p.i)
    else if del <> 0 then Fail(p, 'missing :', p.i)
    else Fail(p, 'missing -, : or )', p.i);
    Exit;
  end;
  if (add and del) <> 0 then
  begin
    Fail(p, 'bad inline flags: flag turned on and off', p.i);
    Exit;
  end;
  Inc(p.i);
  f := flags;
  if (add and RE_ASCII) <> 0 then f := f and not RE_UNICODE;
  if (add and RE_UNICODE) <> 0 then f := f and not RE_ASCII;
  f := (f or add) and not del;
  sub := ParseAlt(p, re, f, depth + 1);
  if p.err <> '' then Exit;
  if At(p, p.i) <> ')' then begin Fail(p, 'missing ), unterminated subpattern', open0); Exit; end;
  Inc(p.i);
  Result := NewNode(p, nGroup, sub, 0, 0);
end;

{ The group at p.i. A node, or -2 when it leaves none: a comment, flags. }
function ParseGroup(var p: TReParser; var re: TRegex; var flags: Integer; depth: Integer): Integer;
var open0, name0, g, sub, no, k: Integer; c: Char; nm: AnsiString; behind, neg: Boolean;
begin
  Result := -1;
  open0 := p.i;
  Inc(p.i);
  g := 0;
  nm := '';
  if At(p, p.i) <> '?' then g := 1
  else
  begin
    Inc(p.i);
    if p.i > Length(p.pat) then begin Fail(p, 'unexpected end of pattern', p.i); Exit; end;
    c := At(p, p.i);
    if c = 'P' then
    begin
      Inc(p.i);
      c := At(p, p.i);
      if p.i > Length(p.pat) then begin Fail(p, 'unexpected end of pattern', p.i); Exit; end;
      if c = '<' then
      begin
        Inc(p.i);
        name0 := p.i;
        nm := ReadName(p, '>');
        if p.err <> '' then Exit;
        k := FindName(re, nm);
        if k >= 0 then
        begin
          Fail(p, 'redefinition of group name ' + Quoted(nm) + ' as group ' + IntStr(re.groupCount) +
                  '; was group ' + IntStr(k), name0);
          Exit;
        end;
        g := 1;
      end
      else if c = '=' then
      begin
        Inc(p.i);
        name0 := p.i;
        nm := ReadName(p, ')');
        if p.err <> '' then Exit;
        k := FindName(re, nm);
        if k < 0 then begin Fail(p, 'unknown group name ' + Quoted(nm), name0); Exit; end;
        if p.open[k] then begin Fail(p, 'cannot refer to an open group', name0); Exit; end;
        k := NewNode(p, nRef, k, (flags and RE_IGNORECASE) shr 1, 0);
        if (flags and (RE_ASCII or RE_BYTES)) <> 0 then p.nodes[k].c := 1;
        Result := k;
        Exit;
      end
      else
      begin
        Fail(p, 'unknown extension ?P' + Token(p, p.i), open0 + 1);
        Exit;
      end;
    end
    else if c = ':' then Inc(p.i)
    else if c = '#' then
    begin
      while (p.i <= Length(p.pat)) and (At(p, p.i) <> ')') do
        if At(p, p.i) = '\' then p.i := p.i + 2 else Inc(p.i);
      if p.i > Length(p.pat) then begin Fail(p, 'missing ), unterminated comment', open0); Exit; end;
      Inc(p.i);
      Result := -2;
      Exit;
    end
    else if (c = '=') or (c = '!') or
            ((c = '<') and ((At(p, p.i + 1) = '=') or (At(p, p.i + 1) = '!'))) then
    begin
      behind := c = '<';
      if behind then Inc(p.i);
      neg := At(p, p.i) = '!';
      Inc(p.i);
      k := flags;
      sub := ParseAlt(p, re, k, depth + 1);
      if p.err <> '' then Exit;
      if At(p, p.i) <> ')' then
      begin
        Fail(p, 'missing ), unterminated subpattern', open0);
        Exit;
      end;
      Inc(p.i);
      Result := NewNode(p, nLook, sub, Ord(neg), Ord(behind));
      Exit;
    end
    else if c = '<' then
    begin
      if p.i + 1 > Length(p.pat) then Fail(p, 'unexpected end of pattern', p.i + 1)
      else Fail(p, 'unknown extension ?<' + Token(p, p.i + 1), open0 + 1);
      Exit;
    end
    else if c = '>' then
    begin
      Inc(p.i);
      k := flags;
      sub := ParseAlt(p, re, k, depth + 1);
      if p.err <> '' then Exit;
      if At(p, p.i) <> ')' then
      begin
        Fail(p, 'missing ), unterminated subpattern', open0);
        Exit;
      end;
      Inc(p.i);
      Result := NewNode(p, nAtomic, sub, 0, 0);
      Exit;
    end
    else if c = '(' then
    begin
      Inc(p.i);
      name0 := p.i;
      nm := ReadName(p, ')');
      if p.err <> '' then Exit;
      k := 0;
      for no := 1 to Length(nm) do
        if (k >= 0) and (nm[no] >= '0') and (nm[no] <= '9') and (k < 100000) then
          k := k * 10 + Ord(nm[no]) - 48
        else k := -1;
      if k < 0 then
      begin
        k := FindName(re, nm);
        if k < 0 then begin Fail(p, 'unknown group name ' + Quoted(nm), name0); Exit; end;
      end
      else if k = 0 then begin Fail(p, 'bad group number', name0); Exit; end
      else
      begin
        { group k may still come: looked at when the pattern has been read }
        no := Length(p.condPos);
        SetLength(p.condPos, no + 1);
        SetLength(p.condGroup, no + 1);
        p.condPos[no] := name0;
        p.condGroup[no] := k;
      end;
      sub := flags;
      { yes|no: read as an alternation, which may have two branches at most }
      sub := ParseAlt(p, re, sub, depth + 1);
      if p.err <> '' then Exit;
      no := -1;
      if p.nodes[sub].kind = nAlt then
      begin
        name0 := p.nodes[sub].a;
        no := p.nodes[name0].next;
        p.nodes[name0].next := -1;
        if p.nodes[no].next >= 0 then
        begin
          Fail(p, 'conditional backref with more than two branches', p.nodes[p.nodes[no].next].pos0 - 1);
          Exit;
        end;
        sub := name0;
      end;
      if At(p, p.i) <> ')' then
      begin
        Fail(p, 'missing ), unterminated subpattern', open0);
        Exit;
      end;
      Inc(p.i);
      Result := NewNode(p, nCond, k, sub, no);
      Exit;
    end
    else if (c = '-') or (FlagOf(c) <> 0) then
    begin
      Result := ParseFlags(p, re, flags, depth, open0);
      Exit;
    end
    else
    begin
      Fail(p, 'unknown extension ?' + Token(p, p.i), open0 + 1);
      Exit;
    end;
  end;
  if g = 1 then
  begin
    g := re.groupCount;
    Inc(re.groupCount);
    SetLength(p.open, re.groupCount);
    p.open[g] := True;
    if nm <> '' then
    begin
      k := Length(re.names);
      SetLength(re.names, k + 1);
      SetLength(re.nameGroup, k + 1);
      re.names[k] := nm;
      re.nameGroup[k] := g;
    end;
  end;
  k := flags;
  sub := ParseAlt(p, re, k, depth + 1);
  if p.err <> '' then Exit;
  if At(p, p.i) <> ')' then
  begin
    Fail(p, 'missing ), unterminated subpattern', open0);
    Exit;
  end;
  Inc(p.i);
  if g > 0 then p.open[g] := False;
  Result := NewNode(p, nGroup, sub, g, 0);
end;

{ {m}, {m,}, {,n}, {m,n} at p.i: True and past it, or False when the brace is a
  character }
function ReadBraces(var p: TReParser; var lo, hi: Integer): Boolean;
var k, a, b: Integer; hasA, hasB, comma: Boolean;
begin
  Result := False;
  k := p.i + 1;
  if At(p, k) = '}' then Exit;
  a := 0; b := 0; hasA := False; hasB := False; comma := False;
  while (At(p, k) >= '0') and (At(p, k) <= '9') do
  begin
    if a < 100000000 then a := a * 10 + Ord(At(p, k)) - 48;
    hasA := True;
    Inc(k);
  end;
  if At(p, k) = ',' then
  begin
    comma := True;
    Inc(k);
    while (At(p, k) >= '0') and (At(p, k) <= '9') do
    begin
      if b < 100000000 then b := b * 10 + Ord(At(p, k)) - 48;
      hasB := True;
      Inc(k);
    end;
  end;
  if At(p, k) <> '}' then Exit;
  Result := True;
  lo := a;
  if not comma then hi := a
  else if hasB then hi := b
  else hi := -1;
  if (hi >= 0) and (hi < lo) then
    Fail(p, 'min repeat greater than max repeat', p.i + 1);
  p.i := k + 1;
end;

function ParseSeq(var p: TReParser; var re: TRegex; var flags: Integer; depth: Integer): Integer;
var head, tail, prevTail, item, lo, hi, mode, at0, len, v: Integer; c: Char;
begin
  head := -1; tail := -1; prevTail := -1;
  Result := -1;
  while Left(p) do
  begin
    c := At(p, p.i);
    if (c = '|') or (c = ')') then Break;
    if (flags and RE_VERBOSE) <> 0 then
    begin
      if (c = ' ') or ((c >= #9) and (c <= #13)) then begin Inc(p.i); Continue; end;
      if c = '#' then
      begin
        while (p.i <= Length(p.pat)) and (At(p, p.i) <> #10) do
          if At(p, p.i) = '\' then p.i := p.i + 2 else Inc(p.i);
        Continue;
      end;
    end;
    at0 := p.i;
    item := -1;
    if (c = '*') or (c = '+') or (c = '?') or (c = '{') then
    begin
      if c = '*' then begin lo := 0; hi := -1; Inc(p.i); end
      else if c = '+' then begin lo := 1; hi := -1; Inc(p.i); end
      else if c = '?' then begin lo := 0; hi := 1; Inc(p.i); end
      else if not ReadBraces(p, lo, hi) then
      begin
        Inc(p.i);
        item := NewNode(p, nChar, Ord('{'), 0, 0);
      end;
      if p.err <> '' then Exit;
      if item < 0 then
      begin
        if (tail < 0) or (p.nodes[tail].kind = nAssert) then
        begin
          Fail(p, 'nothing to repeat', at0);
          Exit;
        end;
        if p.nodes[tail].kind = nRep then
        begin
          Fail(p, 'multiple repeat', at0);
          Exit;
        end;
        mode := mGreedy;
        if At(p, p.i) = '?' then begin mode := mLazy; Inc(p.i); end
        else if At(p, p.i) = '+' then begin mode := mPossessive; Inc(p.i); end;
        item := NewNode(p, nRep, tail, lo, hi);
        p.nodes[item].d := mode;
        if prevTail >= 0 then p.nodes[prevTail].next := item else head := item;
        tail := item;
        Continue;
      end;
    end
    else if c = '[' then item := ParseClass(p, re, flags)
    else if c = '(' then
    begin
      item := ParseGroup(p, re, flags, depth);
      if p.again then Exit;
      if item = -2 then Continue;
    end
    else if c = '\' then item := ParseEscape(p, re, flags)
    else if c = '.' then
    begin
      Inc(p.i);
      if (flags and RE_DOTALL) <> 0 then item := NewNode(p, nAnyNL, 0, 0, 0)
      else item := NewNode(p, nAny, 0, 0, 0);
    end
    else if c = '^' then
    begin
      Inc(p.i);
      if (flags and RE_MULTILINE) <> 0 then item := NewNode(p, nAssert, oBol, 0, 0)
      else item := NewNode(p, nAssert, oBos, 0, 0);
    end
    else if c = '$' then
    begin
      Inc(p.i);
      if (flags and RE_MULTILINE) <> 0 then item := NewNode(p, nAssert, oEolM, 0, 0)
      else item := NewNode(p, nAssert, oEol, 0, 0);
    end
    else
    begin
      v := CpAt(p.pat, p.i, Length(p.pat) + 1, p.bytes, len);
      p.i := p.i + len;
      item := NewNode(p, nChar, v, (flags and RE_IGNORECASE) shr 1, 0);
    end;
    if p.err <> '' then Exit;
    { the case-blind character's flags travel with it: \w's ASCII rule }
    if (p.nodes[item].kind = nChar) and (p.nodes[item].b = 1) and
       ((flags and (RE_ASCII or RE_BYTES)) <> 0) then p.nodes[item].c := 1;
    prevTail := tail;
    if tail >= 0 then p.nodes[tail].next := item else head := item;
    tail := item;
  end;
  if p.err <> '' then Exit;
  if head < 0 then Result := NewNode(p, nEmpty, 0, 0, 0)
  else if head = tail then Result := head
  else Result := NewNode(p, nCat, head, 0, 0);
end;

function ParseAlt(var p: TReParser; var re: TRegex; var flags: Integer; depth: Integer): Integer;
var head, tail, item, at0: Integer;
begin
  Result := -1;
  if depth > 200 then begin Fail(p, 'pattern nested too deeply', p.i); Exit; end;
  head := ParseSeq(p, re, flags, depth);
  if (p.err <> '') or p.again then Exit;
  if At(p, p.i) <> '|' then begin Result := head; Exit; end;
  { a branch is linked through `next`, so it must be a node of its own }
  if p.nodes[head].next >= 0 then head := NewNode(p, nCat, head, 0, 0);
  tail := head;
  while (At(p, p.i) = '|') and (p.i <= Length(p.pat)) do
  begin
    Inc(p.i);
    at0 := p.i;
    item := ParseSeq(p, re, flags, depth);
    if (p.err <> '') or p.again then Exit;
    p.nodes[item].pos0 := at0;
    p.nodes[tail].next := item;
    tail := item;
  end;
  Result := NewNode(p, nAlt, head, 0, 0);
end;

{ ---- from tree to program ------------------------------------------------ }

function Emit(var re: TRegex; op, x, y: Integer): Integer;
begin
  Result := re.progLen;
  if Result >= Length(re.prog) then SetLength(re.prog, Result * 2 + 16);
  Inc(re.progLen);
  re.prog[Result].op := op;
  re.prog[Result].x := x;
  re.prog[Result].y := y;
  re.prog[Result].z := 0;
  re.prog[Result].w := 0;
  re.prog[Result].v := 0;
end;

const
  WIDE = 1000000000;

{ How many characters a node takes, at least and at most }
procedure WidthOf(const p: TReParser; const re: TRegex; n: Integer; var lo, hi: Integer);
var k, l, h: Integer;
begin
  lo := 0; hi := 0;
  if n < 0 then Exit;
  case p.nodes[n].kind of
    nChar, nAny, nAnyNL, nSet: begin lo := 1; hi := 1; end;
    nCat:
      begin
        k := p.nodes[n].a;
        while k >= 0 do
        begin
          WidthOf(p, re, k, l, h);
          lo := lo + l; hi := hi + h;
          if lo > WIDE then lo := WIDE;
          if hi > WIDE then hi := WIDE;
          k := p.nodes[k].next;
        end;
      end;
    nAlt:
      begin
        k := p.nodes[n].a;
        lo := WIDE;
        while k >= 0 do
        begin
          WidthOf(p, re, k, l, h);
          if l < lo then lo := l;
          if h > hi then hi := h;
          k := p.nodes[k].next;
        end;
      end;
    nGroup, nAtomic: WidthOf(p, re, p.nodes[n].a, lo, hi);
    nRep:
      begin
        WidthOf(p, re, p.nodes[n].a, l, h);
        if (l > 0) and (p.nodes[n].b > WIDE div l) then lo := WIDE else lo := l * p.nodes[n].b;
        if h = 0 then hi := 0
        else if (p.nodes[n].c < 0) or (p.nodes[n].c > WIDE div h) then hi := WIDE
        else hi := h * p.nodes[n].c;
      end;
    nCond:
      begin
        WidthOf(p, re, p.nodes[n].b, lo, hi);
        WidthOf(p, re, p.nodes[n].c, l, h);
        if l < lo then lo := l;
        if h > hi then hi := h;
      end;
    { as wide as what its group took }
    nRef: hi := WIDE;
  end;
end;

procedure Gen(var p: TReParser; var re: TRegex; n: Integer);
var k, a, b, lo, hi, r: Integer; ends: array of Integer;
begin
  if (n < 0) or (p.err <> '') then Exit;
  case p.nodes[n].kind of
    nChar:
      if p.nodes[n].b = 1 then
      begin
        a := FoldCp(p.nodes[n].a, p.nodes[n].c = 1);
        b := UpperCp(a, p.nodes[n].c = 1);
        k := Emit(re, oCharI, a, b);
        re.prog[k].z := p.nodes[n].c;
      end
      else Emit(re, oChar, p.nodes[n].a, 0);
    nAny: Emit(re, oAny, 0, 0);
    nAnyNL: Emit(re, oAnyNL, 0, 0);
    nSet: Emit(re, oSet, p.nodes[n].a, 0);
    nCat:
      begin
        k := p.nodes[n].a;
        while k >= 0 do begin Gen(p, re, k); k := p.nodes[k].next; end;
      end;
    nAlt:
      begin
        k := p.nodes[n].a;
        SetLength(ends, 0);
        while p.nodes[k].next >= 0 do
        begin
          a := Emit(re, oSplit, re.progLen + 1, 0);
          Gen(p, re, k);
          SetLength(ends, Length(ends) + 1);
          ends[Length(ends) - 1] := Emit(re, oJmp, 0, 0);
          re.prog[a].y := re.progLen;
          k := p.nodes[k].next;
        end;
        Gen(p, re, k);
        for a := 0 to Length(ends) - 1 do re.prog[ends[a]].x := re.progLen;
      end;
    nGroup:
      begin
        if p.nodes[n].b > 0 then Emit(re, oSave, 2 * p.nodes[n].b, 0);
        Gen(p, re, p.nodes[n].a);
        if p.nodes[n].b > 0 then Emit(re, oSave, 2 * p.nodes[n].b + 1, 0);
      end;
    nAssert: Emit(re, p.nodes[n].a, p.nodes[n].b, p.nodes[n].c);
    nRef:
      begin
        a := Emit(re, oRef, p.nodes[n].a, p.nodes[n].b);
        re.prog[a].z := p.nodes[n].c;
      end;
    nLook:
      begin
        a := Emit(re, oLook, p.nodes[n].b, 0);
        re.prog[a].z := -1;
        if p.nodes[n].c = 1 then
        begin
          WidthOf(p, re, p.nodes[n].a, lo, hi);
          if lo <> hi then
          begin
            p.err := 'look-behind requires fixed-width pattern';
            p.errPos := -1;
            Exit;
          end;
          re.prog[a].z := lo;
        end;
        Gen(p, re, p.nodes[n].a);
        Emit(re, oOk, 0, 0);
        re.prog[a].y := re.progLen;
      end;
    nAtomic:
      begin
        a := Emit(re, oAtomic, 0, 0);
        Gen(p, re, p.nodes[n].a);
        Emit(re, oOk, 0, 0);
        re.prog[a].y := re.progLen;
      end;
    nCond:
      begin
        a := Emit(re, oCond, p.nodes[n].a, 0);
        Gen(p, re, p.nodes[n].b);
        b := Emit(re, oJmp, 0, 0);
        re.prog[a].y := re.progLen;
        Gen(p, re, p.nodes[n].c);
        re.prog[b].x := re.progLen;
      end;
    nRep:
      begin
        k := p.nodes[n].a;
        while (p.nodes[k].kind = nGroup) and (p.nodes[k].b = 0) do k := p.nodes[k].a;
        if p.nodes[k].kind in [nChar, nAny, nAnyNL, nSet] then
        begin
          a := Emit(re, oRep1, p.nodes[n].b, p.nodes[n].c);
          re.prog[a].z := p.nodes[n].d;
          Gen(p, re, k);
          Exit;
        end;
        if p.nodes[n].d = mPossessive then a := Emit(re, oAtomic, 0, 0) else a := -1;
        if (p.nodes[n].b = 0) and (p.nodes[n].c = 1) then
        begin
          b := Emit(re, oSplit, 0, 0);
          Gen(p, re, k);
          if p.nodes[n].d = mLazy then
          begin re.prog[b].x := re.progLen; re.prog[b].y := b + 1; end
          else
          begin re.prog[b].x := b + 1; re.prog[b].y := re.progLen; end;
        end
        else
        begin
          r := re.loopCount;
          Inc(re.loopCount);
          Emit(re, oInit, r, 0);
          b := Emit(re, oLoop, r, 0);
          re.prog[b].z := p.nodes[n].b;
          re.prog[b].w := p.nodes[n].c;
          re.prog[b].v := Ord(p.nodes[n].d = mLazy);
          Gen(p, re, k);
          Emit(re, oJmp, b, 0);
          re.prog[b].y := re.progLen;
        end;
        if a >= 0 then
        begin
          Emit(re, oOk, 0, 0);
          re.prog[a].y := re.progLen;
        end;
      end;
  end;
end;

procedure FirstAdd(var re: TRegex; b: Integer);
begin
  re.first[b shr 5] := re.first[b shr 5] or (Integer(1) shl (b and 31));
end;

procedure FirstHigh(var re: TRegex);
var k: Integer;
begin
  for k := 4 to 7 do re.first[k] := -1;
end;

{ Adds the bytes a match of n can start with; True when it may take nothing, so
  that what follows it counts as well. }
function FirstOf(const p: TReParser; var re: TRegex; n: Integer): Boolean;
var k, c: Integer;
begin
  Result := True;
  if n < 0 then Exit;
  case p.nodes[n].kind of
    nChar:
      begin
        Result := False;
        c := p.nodes[n].a;
        if (c >= 128) and not p.bytes then FirstHigh(re)
        else FirstAdd(re, c and 255);
        if p.nodes[n].b = 1 then
        begin
          FirstHigh(re);
          if c < 128 then
          begin
            FirstAdd(re, LowerCp(c, True));
            FirstAdd(re, UpperCp(c, True));
          end
          else for k := 0 to 3 do re.first[k] := -1;
        end;
      end;
    nAny, nAnyNL:
      begin
        Result := False;
        for k := 0 to 7 do re.first[k] := -1;
      end;
    nSet:
      begin
        Result := False;
        for k := 0 to 3 do
          re.first[k] := re.first[k] or re.classes[p.nodes[n].a].bits[k];
        FirstHigh(re);
      end;
    nCat:
      begin
        k := p.nodes[n].a;
        while k >= 0 do
        begin
          if not FirstOf(p, re, k) then begin Result := False; Exit; end;
          k := p.nodes[k].next;
        end;
      end;
    nAlt:
      begin
        Result := False;
        k := p.nodes[n].a;
        while k >= 0 do
        begin
          if FirstOf(p, re, k) then Result := True;
          k := p.nodes[k].next;
        end;
      end;
    nGroup, nAtomic: Result := FirstOf(p, re, p.nodes[n].a);
    nRep:
      begin
        Result := FirstOf(p, re, p.nodes[n].a);
        if p.nodes[n].b = 0 then Result := True;
      end;
    nRef:
      for k := 0 to 7 do re.first[k] := -1;
    nCond:
      begin
        Result := FirstOf(p, re, p.nodes[n].b);
        if FirstOf(p, re, p.nodes[n].c) then Result := True;
      end;
  end;
end;

function ReCompile(const pattern: AnsiString; flags: Integer): TRegex;
var p: TReParser; root, f, k, rounds: Integer;
begin
  f := flags;
  rounds := 0;
  repeat
    Result.progLen := 0;
    Result.classCount := 0;
    Result.groupCount := 1;
    Result.loopCount := 0;
    Result.flags := f;
    Result.hasFirst := False;
    Result.ok := False;
    Result.error := '';
    Result.errorPos := -1;
    SetLength(Result.prog, 0);
    SetLength(Result.classes, 0);
    SetLength(Result.names, 0);
    SetLength(Result.nameGroup, 0);
    p.pat := pattern;
    p.i := 1;
    p.bytes := (f and RE_BYTES) <> 0;
    p.n := 0;
    SetLength(p.nodes, 0);
    SetLength(p.open, 1);
    p.open[0] := True;
    SetLength(p.condPos, 0);
    SetLength(p.condGroup, 0);
    p.again := False;
    p.err := '';
    p.errPos := -1;
    k := f;
    root := ParseAlt(p, Result, k, 0);
    if p.again then f := Result.flags;
    Inc(rounds);
  until (not p.again) or (rounds > 2);
  if (p.err = '') and (p.i <= Length(pattern)) then Fail(p, 'unbalanced parenthesis', p.i);
  for k := 0 to Length(p.condPos) - 1 do
    if p.condGroup[k] >= Result.groupCount then
      Fail(p, 'invalid group reference ' + IntStr(p.condGroup[k]), p.condPos[k]);
  if p.err = '' then
  begin
    Gen(p, Result, root);
    Emit(Result, oMatch, 0, 0);
  end;
  if p.err <> '' then
  begin
    Result.error := p.err;
    Result.errorPos := p.errPos;
    Exit;
  end;
  for k := 0 to 7 do Result.first[k] := 0;
  Result.hasFirst := not FirstOf(p, Result, root);
  Result.ok := True;
end;

{ ---- the matcher --------------------------------------------------------- }

procedure Push(var st: TReState; kind, a, b, c: Integer);
var t: Integer;
begin
  t := st.top;
  if t + 4 > Length(st.stk) then SetLength(st.stk, t * 2 + 64);
  st.stk[t] := kind;
  st.stk[t + 1] := a;
  st.stk[t + 2] := b;
  st.stk[t + 3] := c;
  st.top := t + 4;
end;

{ Does the one-character instruction at pc take the character at sp? }
function OneAt(const re: TRegex; const s: AnsiString; pc, sp, stop: Integer;
               bytes: Boolean; var nx: Integer): Boolean;
var cp, len: Integer;
begin
  Result := False;
  if sp >= stop then Exit;
  cp := Ord(s[sp]);
  if (cp < 128) or bytes then nx := sp + 1
  else
  begin
    cp := CpAt(s, sp, stop, False, len);
    nx := sp + len;
  end;
  case re.prog[pc].op of
    oChar: Result := cp = re.prog[pc].x;
    oCharI:
      Result := (cp = re.prog[pc].x) or (cp = re.prog[pc].y) or
                ((cp >= 128) and (FoldCp(cp, re.prog[pc].z = 1) = re.prog[pc].x));
    oAny: Result := cp <> 10;
    oAnyNL: Result := True;
    oSet: Result := ClassHas(re.classes[re.prog[pc].x], cp);
  end;
end;

{ Is there a word character at sp? }
function WordAt(const re: TRegex; const s: AnsiString; sp, stop: Integer; ascii: Boolean): Boolean;
var len: Integer;
begin
  if (sp < 1) or (sp >= stop) then Result := False
  else Result := IsWordCp(CpAt(s, sp, stop, (re.flags and RE_BYTES) <> 0, len), ascii);
end;

{ Keep what a finished lookahead or atomic group must put back when an earlier
  choice is taken up again, and forget its own choices. }
procedure CutChoices(var st: TReState; mark: Integer);
var i, o, k: Integer;
begin
  o := mark;
  i := mark;
  while i < st.top do
  begin
    if st.stk[i] <= uCnt then
    begin
      if o <> i then
        for k := 0 to 3 do st.stk[o + k] := st.stk[i + k];
      o := o + 4;
    end;
    i := i + 4;
  end;
  st.top := o;
end;

procedure Unwind(var st: TReState; mark: Integer);
var t: Integer;
begin
  while st.top > mark do
  begin
    st.top := st.top - 4;
    t := st.top;
    if st.stk[t] = uCap then st.caps[st.stk[t + 1]] := st.stk[t + 2]
    else if st.stk[t] = uCnt then
    begin
      st.caps[st.stk[t + 1]] := st.stk[t + 2];
      st.caps[st.stk[t + 1] + 1] := st.stk[t + 3];
    end;
  end;
end;

{ Run from pc at sp. Where it ended, or 0 with everything put back. }
function Run(const re: TRegex; const s: AnsiString; var st: TReState; pc, sp: Integer): Integer;
var base, op, a, b, c, n, q, nx, r, t, low, stop: Integer; ok, bytes, x1, x2: Boolean;
begin
  base := st.top;
  stop := st.stop;
  bytes := (re.flags and RE_BYTES) <> 0;
  while True do
  begin
    ok := True;
    op := re.prog[pc].op;
    case op of
      oChar, oCharI, oAny, oAnyNL, oSet:
        if OneAt(re, s, pc, sp, stop, bytes, nx) then begin sp := nx; Inc(pc); end
        else ok := False;
      oSplit:
        begin
          Push(st, kBranch, re.prog[pc].y, sp, 0);
          pc := re.prog[pc].x;
        end;
      oJmp: pc := re.prog[pc].x;
      oSave:
        begin
          a := re.prog[pc].x;
          Push(st, uCap, a, st.caps[a], 0);
          st.caps[a] := sp;
          if (a and 1) = 1 then
          begin
            n := 2 * re.groupCount;
            Push(st, uCap, n, st.caps[n], 0);
            st.caps[n] := a shr 1;
          end;
          Inc(pc);
        end;
      oBos: begin ok := sp = 1; Inc(pc); end;
      oBol: begin ok := (sp = 1) or (s[sp - 1] = #10); Inc(pc); end;
      oEos: begin ok := sp = stop; Inc(pc); end;
      oEol: begin ok := (sp = stop) or ((sp = stop - 1) and (s[sp] = #10)); Inc(pc); end;
      oEolM: begin ok := (sp = stop) or (s[sp] = #10); Inc(pc); end;
      oWordB:
        begin
          x1 := False;
          if sp > 1 then
            x1 := WordAt(re, s, CpBefore(s, sp, 1, bytes), stop, re.prog[pc].y = 1);
          x2 := WordAt(re, s, sp, stop, re.prog[pc].y = 1);
          ok := (x1 <> x2) <> (re.prog[pc].x = 1);
          Inc(pc);
        end;
      oRef:
        begin
          a := st.caps[2 * re.prog[pc].x];
          b := st.caps[2 * re.prog[pc].x + 1];
          if (a = 0) or (b = 0) then ok := False
          else if re.prog[pc].y = 0 then
          begin
            n := b - a;
            if sp + n > stop then ok := False
            else
            begin
              q := 0;
              while (q < n) and (s[a + q] = s[sp + q]) do Inc(q);
              ok := q = n;
              sp := sp + n;
            end;
          end
          else
          begin
            x1 := re.prog[pc].z = 1;
            while ok and (a < b) do
              if sp >= stop then ok := False
              else
              begin
                n := CpAt(s, a, b, bytes, q);
                c := CpAt(s, sp, stop, bytes, r);
                ok := (n = c) or (LowerCp(n, x1) = LowerCp(c, x1));
                a := a + q;
                sp := sp + r;
              end;
          end;
          Inc(pc);
        end;
      oLook:
        begin
          t := st.top;
          q := sp;
          n := re.prog[pc].z;
          while (n > 0) and (q > 1) do begin q := CpBefore(s, q, 1, bytes); Dec(n); end;
          if n > 0 then r := 0
          else r := Run(re, s, st, pc + 1, q);
          if re.prog[pc].x = 1 then
          begin
            if r > 0 then begin Unwind(st, t); ok := False; end;
          end
          else if r > 0 then CutChoices(st, t)
          else ok := False;
          pc := re.prog[pc].y;
        end;
      oAtomic:
        begin
          t := st.top;
          r := Run(re, s, st, pc + 1, sp);
          if r > 0 then begin CutChoices(st, t); sp := r; pc := re.prog[pc].y; end
          else ok := False;
        end;
      oCond:
        { a group being matched again has a start past its old end: not matched }
        if (st.caps[2 * re.prog[pc].x] > 0) and
           (st.caps[2 * re.prog[pc].x + 1] >= st.caps[2 * re.prog[pc].x]) then Inc(pc)
        else pc := re.prog[pc].y;
      oRep1:
        begin
          n := 0;
          a := re.prog[pc].x;
          b := re.prog[pc].y;
          low := sp;
          if re.prog[pc].z = mLazy then b := a;
          while ((b < 0) or (n < b)) and OneAt(re, s, pc + 1, sp, stop, bytes, nx) do
          begin
            sp := nx;
            Inc(n);
            if n = a then low := sp;
          end;
          if n < a then ok := False
          else
          begin
            if re.prog[pc].z = mLazy then
            begin
              if (re.prog[pc].y < 0) or (n < re.prog[pc].y) then Push(st, kLazy, pc, sp, n);
            end
            else if (re.prog[pc].z = mGreedy) and (sp > low) then
              Push(st, kGreedy, pc + 2, sp, low);
            pc := pc + 2;
          end;
        end;
      oInit:
        begin
          a := st.loops + 2 * re.prog[pc].x;
          Push(st, uCnt, a, st.caps[a], st.caps[a + 1]);
          st.caps[a] := 0;
          st.caps[a + 1] := 0;
          Inc(pc);
        end;
      oLoop:
        begin
          a := st.loops + 2 * re.prog[pc].x;
          n := st.caps[a];
          if (n >= re.prog[pc].z) and
             (((re.prog[pc].w >= 0) and (n >= re.prog[pc].w)) or (st.caps[a + 1] = sp)) then
            pc := re.prog[pc].y
          else if (n >= re.prog[pc].z) and (re.prog[pc].v = 1) then
          begin
            Push(st, kLoop, pc, sp, 0);
            pc := re.prog[pc].y;
          end
          else
          begin
            if n >= re.prog[pc].z then Push(st, kBranch, re.prog[pc].y, sp, 0);
            Push(st, uCnt, a, n, st.caps[a + 1]);
            st.caps[a] := n + 1;
            { a round that has to be made does not stop one after it from
              starting at the same place; one made by choice does }
            if n >= re.prog[pc].z then st.caps[a + 1] := sp;
            Inc(pc);
          end;
        end;
      oOk: begin Result := sp; Exit; end;
      oMatch:
        if (st.full and (sp <> stop)) or ((sp = st.notEmptyAt) and (st.start = sp)) then ok := False
        else begin Result := sp; Exit; end;
    else
      ok := False;
    end;
    if ok then Continue;
    { take up the last choice }
    while True do
    begin
      if st.top <= base then begin Result := 0; Exit; end;
      st.top := st.top - 4;
      t := st.top;
      a := st.stk[t + 1];
      b := st.stk[t + 2];
      c := st.stk[t + 3];
      case st.stk[t] of
        uCap: st.caps[a] := b;
        uCnt: begin st.caps[a] := b; st.caps[a + 1] := c; end;
        kBranch: begin pc := a; sp := b; Break; end;
        kGreedy:
          begin
            b := CpBefore(s, b, 1, bytes);
            { when a plain character must follow, go to where there is one }
            if (re.prog[a].op = oChar) and (re.prog[a].x < 128) then
              while (b > c) and (Ord(s[b]) <> re.prog[a].x) do b := CpBefore(s, b, 1, bytes);
            if b > c then Push(st, kGreedy, a, b, c);
            pc := a;
            sp := b;
            Break;
          end;
        kLazy:
          if OneAt(re, s, a + 1, b, stop, bytes, nx) then
          begin
            Inc(c);
            if (re.prog[a].y < 0) or (c < re.prog[a].y) then Push(st, kLazy, a, nx, c);
            pc := a + 2;
            sp := nx;
            Break;
          end;
        kLoop:
          begin
            n := st.loops + 2 * re.prog[a].x;
            Push(st, uCnt, n, st.caps[n], st.caps[n + 1]);
            st.caps[n] := st.caps[n] + 1;
            st.caps[n + 1] := b;
            pc := a + 1;
            sp := b;
            Break;
          end;
      end;
    end;
  end;
end;

function ReExec(const re: TRegex; const s: AnsiString; from, stop, how,
                notEmptyAt: Integer): TReMatch;
var st: TReState; k, r, sp, b: Integer; bytes: Boolean;
begin
  Result.matched := False;
  Result.count := re.groupCount;
  Result.lastIndex := 0;
  if (not re.ok) or (from > stop) then Exit;
  bytes := (re.flags and RE_BYTES) <> 0;
  st.loops := 2 * re.groupCount + 1;
  SetLength(st.caps, st.loops + 2 * re.loopCount);
  for k := 0 to st.loops + 2 * re.loopCount - 1 do st.caps[k] := 0;
  st.top := 0;
  st.stop := stop;
  st.full := how = RE_FULL;
  st.notEmptyAt := notEmptyAt;
  sp := from;
  r := 0;
  while True do
  begin
    if re.hasFirst then
    begin
      if how = RE_SEARCH then
        while sp < stop do
        begin
          b := Ord(s[sp]);
          if ((re.first[b shr 5] shr (b and 31)) and 1) = 1 then Break;
          Inc(sp);
        end;
      if sp >= stop then Exit;
    end;
    st.start := sp;
    r := Run(re, s, st, 0, sp);
    if (r > 0) or (how <> RE_SEARCH) or (sp >= stop) then Break;
    { a pattern that starts with \A can match nowhere further on }
    if re.prog[0].op = oBos then Break;
    Inc(sp);
    if not bytes then
      while (sp < stop) and ((Ord(s[sp]) and $C0) = $80) do Inc(sp);
  end;
  if r = 0 then Exit;
  Result.matched := True;
  SetLength(Result.starts, re.groupCount);
  SetLength(Result.stops, re.groupCount);
  for k := 1 to re.groupCount - 1 do
  begin
    Result.starts[k] := 0;
    Result.stops[k] := 0;
  end;
  Result.starts[0] := sp;
  Result.stops[0] := r;
  Result.lastIndex := st.caps[2 * re.groupCount];
  for k := 1 to re.groupCount - 1 do
    if (st.caps[2 * k] > 0) and (st.caps[2 * k + 1] > 0) then
    begin
      Result.starts[k] := st.caps[2 * k];
      Result.stops[k] := st.caps[2 * k + 1];
    end;
end;

function ReMatch(const re: TRegex; const s: AnsiString): TReMatch;
begin
  Result := ReExec(re, s, 1, Length(s) + 1, RE_ANCHOR, 0);
end;

function ReFullMatch(const re: TRegex; const s: AnsiString): TReMatch;
begin
  Result := ReExec(re, s, 1, Length(s) + 1, RE_FULL, 0);
end;

function ReSearchFrom(const re: TRegex; const s: AnsiString; from: Integer): TReMatch;
begin
  if from < 1 then from := 1;
  Result := ReExec(re, s, from, Length(s) + 1, RE_SEARCH, 0);
end;

function ReSearch(const re: TRegex; const s: AnsiString): TReMatch;
begin
  Result := ReExec(re, s, 1, Length(s) + 1, RE_SEARCH, 0);
end;

function ReGroup(const m: TReMatch; const s: AnsiString; n: Integer): AnsiString;
begin
  Result := '';
  if (not m.matched) or (n < 0) or (n >= m.count) or (m.starts[n] = 0) then Exit;
  Result := Copy(s, m.starts[n], m.stops[n] - m.starts[n]);
end;

function ReFindAll(const re: TRegex; const s: AnsiString;
                   var outMatches: array of TReMatch; maxOut: Integer): Integer;
var m: TReMatch; from, bar: Integer;
begin
  Result := 0;
  from := 1;
  bar := 0;
  while Result < maxOut do
  begin
    m := ReExec(re, s, from, Length(s) + 1, RE_SEARCH, bar);
    if not m.matched then Exit;
    outMatches[Result] := m;
    Inc(Result);
    from := m.stops[0];
    if m.stops[0] = m.starts[0] then bar := from else bar := 0;
  end;
end;

procedure ReTextAdd(var t: TReText; const s: AnsiString; from, count: Integer);
var room: Integer;
begin
  if count <= 0 then Exit;
  room := Length(t.s);
  if t.n + count > room then
  begin
    room := (t.n + count) * 2 + 32;
    SetLength(t.s, room);
  end;
  Move(s[from], t.s[t.n + 1], count);
  t.n := t.n + count;
end;

function ReTextDone(var t: TReText): AnsiString;
begin
  Result := Copy(t.s, 1, t.n);
end;

function ReReplace(const re: TRegex; const s, repl: AnsiString;
                   count: Integer): AnsiString;
var m: TReMatch; from, bar, pos, k, g, done: Integer; o: TReText;
begin
  o.s := ''; o.n := 0;
  from := 1; bar := 0; pos := 1; done := 0;
  while (count < 0) or (done < count) do
  begin
    m := ReExec(re, s, from, Length(s) + 1, RE_SEARCH, bar);
    if not m.matched then Break;
    Inc(done);
    ReTextAdd(o, s, pos, m.starts[0] - pos);
    k := 1;
    while k <= Length(repl) do
    begin
      if (repl[k] = '\') and (k < Length(repl)) then
      begin
        Inc(k);
        if (repl[k] >= '0') and (repl[k] <= '9') then
        begin
          g := Ord(repl[k]) - 48;
          if (g < re.groupCount) and (m.starts[g] > 0) then
            ReTextAdd(o, s, m.starts[g], m.stops[g] - m.starts[g]);
        end
        else if repl[k] = '\' then ReTextAdd(o, repl, k, 1)
        else ReTextAdd(o, repl, k - 1, 2);
      end
      else ReTextAdd(o, repl, k, 1);
      Inc(k);
    end;
    pos := m.stops[0];
    from := pos;
    if m.stops[0] = m.starts[0] then bar := from else bar := 0;
  end;
  ReTextAdd(o, s, pos, Length(s) - pos + 1);
  Result := ReTextDone(o);
end;

function ReQuickMatch(const pattern, s: AnsiString; flags: Integer): Boolean;
var re: TRegex; m: TReMatch;
begin
  re := ReCompile(pattern, flags);
  if not re.ok then begin Result := False; Exit; end;
  m := ReMatch(re, s);
  Result := m.matched;
end;

end.
