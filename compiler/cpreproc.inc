{ SPDX-License-Identifier: MPL-2.0 }
{ ===== C Preprocessor =====
  Text rewriting only: directives and macros are removed before C lexing. }

function CPIsIdentStart(c: Char): Boolean;
begin
  Result := (c in ['a'..'z']) or (c in ['A'..'Z']) or (c = '_');
end;

function CPIsIdentChar(c: Char): Boolean;
begin
  Result := CPIsIdentStart(c) or (c in ['0'..'9']);
end;

procedure CPAppendRange(var dst: AnsiString; const src: AnsiString; a, b: Integer);
var i: Integer;
begin
  i := a;
  while i <= b do
  begin
    AppendChar(dst, src[i]);
    Inc(i);
  end;
end;

procedure CPConcat2(const a, b: AnsiString; var dst: AnsiString);
var i: Integer;
begin
  SetLength(dst, 0);
  for i := 1 to Length(a) do AppendChar(dst, a[i]);
  for i := 1 to Length(b) do AppendChar(dst, b[i]);
end;

{ Amortized append to the main preprocessor output CPrepOut. CPrepOut holds
  geometric spare capacity (physical Length); CPrepOutLen is the live byte count.
  Ensures the per-char SetLength(len+1) O(n^2) reallocation storm is replaced by
  doubling growth — one realloc per ~log2(n) appends. CPreprocess trims CPrepOut
  back to CPrepOutLen before handing it out. }
{ ===== -g line markers ======================================================
  The preprocessor inlines every #include into ONE buffer and the C lexer counts
  lines in that buffer, so an 18-line prog.c reported `dbgc.c:2068` — a real
  line, of the preprocessed text, most of which came from stdio.h.

  Fix: emit gcc-style `# <line> "<path>"` markers so the lexer can recover the
  ORIGIN of each line. Emitted only when they would actually change the answer
  (an include spliced lines in, a continuation join swallowed some), which keeps
  the output close to what it was and costs nothing on the common path.

  NO LONGER only under -g, and this header said so for longer than it was true:
  CPSyncLine emits the markers in every build, because the marker is the only
  record of which source the following text came from and the C lexer needs that
  ungated to attribute a file-scope `static` to its own MODULE
  (bug-c-static-functions-in-different-crtl-modules-collide). See CPSyncLine's
  own note. What stays gated on DebugInfo is everything DWARF does with them at
  the CONSUMING end -- DbgMarkTokFile / DbgFileId return early without -g, which
  is why a C diagnostic can name the `.c` module it is in but not the HEADER:
  the header-accurate table is the one that is still -g-only. }
var
  CPOutLine    : Integer;   { line number the NEXT emitted content lands on }
  CPAsmSource  : Boolean;   { see its note above CPreprocess; set by gasfront.inc }
  { path of the file being processed at each recursion depth (0 = the main
    translation unit); CPProcessText reads its own depth's entry }
  { Sized to the include limit, not to a literal 17. It was array[0..17] while
    the buffers capped nesting at 16, so the bound was never reachable and the
    `<= 17` clamp at its write site was dead. Raising the include limit without
    this would have made CPProcessText's `CPPathAtDepth[depth]` read OUT OF
    BOUNDS at depth 18 — a bound correct only by the accident of a smaller bound
    elsewhere. Raising the cap was the trigger, not the bug. One limit, spelled
    once. }
  CPPathAtDepth: array[0..MAX_CPREP_INCLUDES] of AnsiString;
  { `#include_next` (the GCC extension every libc wrapper header uses: gcc's
    own <stdint.h> is `# include_next <stdint.h>` to reach newlib's). It needs
    WHERE on the search list each open file was found: k for -I dir k,
    CIncludeDirCount + k for host system dir k, -1 for anything not found by
    a list walk (the TU itself, a quoted include beside its includer, an
    absolute path). CPIncNextFrom is the list index a search starts at, -1 for
    an ordinary include; CPLastFoundIdx is what the last search answered. }
  CPFoundIdx    : array[0..MAX_CPREP_INCLUDES] of Integer;
  CPIncNextFrom : Integer;
  CPLastFoundIdx: Integer;
  CPCurFileId  : Integer;   { .debug_line id of the file being read }
  CPCurPath    : AnsiString;
  CPCurLine    : Integer;   { line within that file — the last one CONSUMED }
  { WHICH PHYSICAL LINE EACH PART OF A JOINED LOGICAL LINE CAME FROM. A
    function-like invocation spread over lines is collected into one CPrepLine
    (the parenthesis join below), and CPCurLine is then its LAST line, so
    `__LINE__` in it -- every multi-line log macro -- said the closing
    parenthesis's line where gcc and clang say the macro name's. CPJoinOff[i]
    is the CPrepLine offset where physical line CPJoinLn[i] starts; while the
    top-level expansion of CPrepLine runs (CPLineMapOn), each identifier it
    reaches sets CPTokLine from the table and __LINE__ reads that, nested
    expansions included. bug-c-line-in-a-multi-line-macro-call-is-its-last-line }
  CPJoinOff    : array[0..1023] of Integer;
  CPJoinLn     : array[0..1023] of Integer;
  CPJoinCount  : Integer;
  { The physical lines CPReadLine swallowed into the line it returned: a
    backslash-newline (or a newline inside a directive's comment) at line
    offset CPSplOff[i] starts the next physical line. The join map takes
    them in, so `__LINE__` after a splice is the line its token starts on. }
  CPSplOff     : array[0..255] of Integer;
  CPSplCount   : Integer;
  CPLineMapOn  : Boolean;
  CPTokLine    : Integer;
  { gcc's rule, which the line map follows: __LINE__ in a macro BODY is the
    line of the macro's NAME (also when its `(` is on a later line); one
    written in an ARGUMENT keeps its own
    line (clang differs: the closing parenthesis, which is what pxx said).
    So the map applies to the text that IS CPrepLine: the top-level pass and
    the pre-expansion of arguments taken from it. CPCurMapped says whether
    the CPExpandRange running now reads such text; CPNextMapped hands that to
    the next call; an argument's pre-expansion puts CPTokLine back after. }
  CPCurMapped  : Boolean;
  CPNextMapped : Boolean;
  CPStmtLine   : Integer;   { line the logical line being emitted STARTED on;
                              a 3-line macro invocation is labelled with its
                              first line, as gcc does, not its last }
  CPMarkFile   : Integer;   { state of the last marker emitted }
  CPMarkPath   : AnsiString;  { ...and its PATH, which is the identity that
    survives a build without -g. CPMarkFile holds a DWARF file id, and
    DbgFileId answers 1 for EVERY path when DebugInfo is off -- so keying the
    suppression below on it made every file transition look like no transition
    in an ordinary build, and no return marker was ever emitted -- so the marker
    stream carried ENTER edges only and a header's range never closed. Found and
    fixed under
    bug-a-c-diagnostics-cannot-name-a-header-only-the-module-that-included-it,
    whose own diagnosis named the wrong layer: it said the missing piece was an
    ungated per-token table for C, and that table (PasMarkTokFile) is shared and
    already had a C caller. The missing piece was here. }
  CPMarkLine   : Integer;
  CPMarkOutLine: Integer;
  { Where the file currently being processed would look for an `#include`.
    `__has_include` is evaluated inside a `#if`, i.e. from the expression
    evaluator, which is handed a line and nothing else — but the question it
    asks ("would an #include of this name find a file?") is only answerable
    against the SAME search this file's #include would run. Saved and restored
    across recursion by CPProcessText, exactly like CPCurPath/CPCurLine. }
  CPCurDepth   : Integer;
  CPCurBaseDir : AnsiString;
  { gcc's __COUNTER__: 0, 1, 2, ... one per use in the translation unit, in
    text and in #if alike. NetBSD's __CTASSERT names its struct with it (or,
    without it, with __INCLUDE_LEVEL__ and __LINE__). }
  CPCounter    : Integer;

procedure CPrepOutEnsure(extra: NativeInt);
var need, cap: NativeInt;
begin
  need := CPrepOutLen + extra;
  cap := Length(CPrepOut);
  if need <= cap then Exit;
  if cap < 256 then cap := 256;
  while cap < need do cap := cap * 2;
  SetLength(CPrepOut, cap);
end;

procedure CPrepOutAppendStr(const s: AnsiString);
var i, n: NativeInt;
begin
  n := Length(s);
  if n <= 0 then Exit;
  CPrepOutEnsure(n);
  for i := 1 to n do
  begin
    CPrepOut[CPrepOutLen + i] := s[i];
    if s[i] = #10 then Inc(CPOutLine);
  end;
  CPrepOutLen := CPrepOutLen + n;
end;

procedure CPrepOutAppendCh(c: Char);
begin
  CPrepOutEnsure(1);
  CPrepOut[CPrepOutLen + 1] := c;
  CPrepOutLen := CPrepOutLen + 1;
  if c = #10 then Inc(CPOutLine);   { -g: CPSyncLine tracks output line numbers }
end;

function CPStoreRange(const src: AnsiString; a, b: Integer): Integer;
var i: Integer;
begin
  Result := CPrepCharLen;
  i := a;
  while i <= b do
  begin
    if CPrepCharLen >= CPrepCharCap then
    begin
      if CPrepCharCap = 0 then CPrepCharCap := 262144
      else CPrepCharCap := CPrepCharCap * 2;
      SetLength(CPrepChars, CPrepCharCap);
    end;
    CPrepChars[CPrepCharLen] := src[i];
    Inc(CPrepCharLen);
    Inc(i);
  end;
end;

function CPStoreLiteral(const src: AnsiString): Integer;
begin
  Result := CPStoreRange(src, 1, Length(src));
end;

function CPPoolEquals(off, len: Integer; const src: AnsiString; a, b: Integer): Boolean;
var i: Integer;
begin
  Result := False;
  if len <> b - a + 1 then Exit;
  i := 0;
  while i < len do
  begin
    if CPrepChars[off + i] <> src[a + i] then Exit;
    Inc(i);
  end;
  Result := True;
end;

function CPPoolNameEquals(off, len, off2, len2: Integer): Boolean;
var i: Integer;
begin
  Result := False;
  if len <> len2 then Exit;
  i := 0;
  while i < len do
  begin
    if CPrepChars[off + i] <> CPrepChars[off2 + i] then Exit;
    Inc(i);
  end;
  Result := True;
end;

function CPRangeIsLiteral(const src: AnsiString; a, b: Integer;
  const lit: AnsiString): Boolean;
var i: Integer;
begin
  Result := False;
  if b - a + 1 <> Length(lit) then Exit;
  i := 1;
  while i <= Length(lit) do
  begin
    if src[a + i - 1] <> lit[i] then Exit;
    Inc(i);
  end;
  Result := True;
end;

{ Macro-name hash (case-sensitive, over the raw name bytes). Two entry points —
  one hashing a source-string range, one hashing the CPrepChars pool — use the
  identical mix so a name hashes the same whether looked up from source text or
  from its stored pool copy. Mask every step to stay in [0, SIZE). }
function CPHashRangeSrc(const src: AnsiString; a, b: Integer): Integer;
var i, h: Integer;
begin
  h := 0;
  for i := a to b do
    h := (h * 31 + Ord(src[i])) and (CPREP_MACRO_HASH_SIZE - 1);
  Result := h;
end;

function CPHashRangePool(off, len: Integer): Integer;
var i, h: Integer;
begin
  h := 0;
  for i := 0 to len - 1 do
    h := (h * 31 + Ord(CPrepChars[off + i])) and (CPREP_MACRO_HASH_SIZE - 1);
  Result := h;
end;

{ 1-based index of `sub' in `s', or 0. Lives up here rather than beside its
  other callers because CPDefine needs it -- see CPDefinedInCrtlHeader. }
function CPFindSub(const s, sub: AnsiString): Integer;
var i, j, n, m: Integer; ok: Boolean;
begin
  Result := 0;
  n := Length(s); m := Length(sub);
  if (m = 0) or (m > n) then Exit;
  for i := 1 to n - m + 1 do
  begin
    ok := True;
    for j := 1 to m do
      if s[i + j - 1] <> sub[j] then begin ok := False; Break; end;
    if ok then begin Result := i; Exit; end;
  end;
end;

{ Is the file currently being preprocessed one of crtl's own headers? Stamped
  onto every macro at #define time (CPMFromCrtl) because the ANSWER CHANGES and
  the question cannot be asked later: by the time a crtl impl is pulled, the
  path that defined a macro is long gone. }
function CPDefinedInCrtlHeader: Boolean;
begin
  { <tgmath.h> redefines the functions' own names, for the program only }
  CPDefinedInCrtlHeader := (CPFindSub(CPCurPath, 'crtl/include/') > 0) and
                           (CPFindSub(CPCurPath, 'crtl/include/tgmath.h') <= 0);
end;

{ Link macro mi onto its name bucket, newest-first (call right after its
  CPMNameOff/CPMNameLen are set). }
procedure CPHashAddMacro(mi: Integer);
var bucket: Integer;
begin
  bucket := CPHashRangePool(CPMNameOff[mi], CPMNameLen[mi]);
  CPMHashNext[mi] := CPMHashHead[bucket];
  CPMHashHead[bucket] := mi;
end;

{ Is macro `mi` still visible while a crtl impl is being preprocessed?

  Hiding the program's macros wholesale was WRONG in one specific way, and it
  showed up as busybox failing on strncasecmp two steps later. FEATURE-TEST
  macros are not the program's private business -- they select which API surface
  the SHARED headers expose. crtl's <string.h> forwards to <strings.h> only
  `#if defined(_GNU_SOURCE) || ...`, exactly as glibc gates it. Hide _GNU_SOURCE
  from a crtl impl pull and, if that pull is what first reaches <string.h>, the
  header's include guard makes the narrower decision PERMANENT -- the program's
  own later `#include <string.h>` expands to nothing and strncasecmp is
  undeclared in the PROGRAM. Order-dependent, and invisible until some crtl
  module happens to include the header first.

  The rule: a name in the IMPLEMENTATION'S RESERVED NAMESPACE (leading `_`)
  stays visible, because that namespace is precisely the channel through which a
  program configures the implementation. An ordinary identifier is the program's
  own and is hidden -- busybox's `#define isprint(a) isprint_is_ambiguous_dont_use(a)`
  is the case this all exists for. NDEBUG is the one conventional configuration
  macro that is not underscore-prefixed, so it is named explicitly. }
function CPMacroVisibleInCrtl(mi: Integer): Boolean;
begin
  CPMacroVisibleInCrtl := True;
  if CPMNameLen[mi] <= 0 then Exit;
  if CPrepChars[CPMNameOff[mi]] = '_' then Exit;
  if (CPMNameLen[mi] = 6) and
     (CPrepChars[CPMNameOff[mi]    ] = 'N') and
     (CPrepChars[CPMNameOff[mi] + 1] = 'D') and
     (CPrepChars[CPMNameOff[mi] + 2] = 'E') and
     (CPrepChars[CPMNameOff[mi] + 3] = 'B') and
     (CPrepChars[CPMNameOff[mi] + 4] = 'U') and
     (CPrepChars[CPMNameOff[mi] + 5] = 'G') then Exit;
  CPMacroVisibleInCrtl := False;
end;

{ The row of crtl header `path`, -1 for any other file or when add is off and
  no pull has met it. }
function CPHdrRow(const path: AnsiString; add: Boolean): Integer;
var i: Integer; key: AnsiString;
begin
  Result := -1;
  { by the name under crtl/include/: -Ilib/crtl/include and the compiler's own
    absolute path are the same header }
  i := CPFindSub(path, 'crtl/include/');
  if i <= 0 then Exit;
  key := Copy(path, i, Length(path) - i + 1);
  for i := 0 to CPHdrCount - 1 do
    if CPHdrName[i] = key then begin Result := i; Exit; end;
  if not add then Exit;
  if CPHdrCount >= Length(CPHdrName) then
  begin
    SetLength(CPHdrName, 2 * CPHdrCount + 64);
    SetLength(CPHdrShown, 2 * CPHdrCount + 64);
  end;
  CPHdrName[CPHdrCount] := key;
  CPHdrShown[CPHdrCount] := False;
  Result := CPHdrCount;
  Inc(CPHdrCount);
end;

procedure CPAddLink(hdr, kind, target: Integer);
begin
  if hdr < 0 then Exit;
  if CPLinkCount >= Length(CPLinkHdr) then
  begin
    SetLength(CPLinkHdr, 2 * CPLinkCount + 256);
    SetLength(CPLinkTo, 2 * CPLinkCount + 256);
    SetLength(CPLinkKind, 2 * CPLinkCount + 256);
  end;
  CPLinkHdr[CPLinkCount] := hdr;
  CPLinkTo[CPLinkCount] := target;
  CPLinkKind[CPLinkCount] := kind;
  Inc(CPLinkCount);
end;

function CPFindMacroPool(off, len: Integer): Integer; forward;
{ The program includes a crtl header that a pull has read already. Its guard
  skips the body, so what it defines, and what the headers it includes
  define, becomes visible here instead. }
procedure CPRevealHeader(hdr: Integer);
var i: Integer;

  { A definition behind #ifndef gives way to one the program made itself:
    `#define NULL 0L`, then <string.h> and <stdio.h>. }
  procedure Show(mi: Integer);
  begin
    if CPMGuarded[mi] and (CPFindMacroPool(CPMNameOff[mi], CPMNameLen[mi]) >= 0) then Exit;
    CPMHidden[mi] := False;
  end;

begin
  if (hdr < 0) or CPHdrShown[hdr] then Exit;
  CPHdrShown[hdr] := True;
  for i := CPMUserBase to CPMCount - 1 do
    if CPMHidden[i] and (CPMOwner[i] = hdr) then Show(i);
  for i := 0 to CPLinkCount - 1 do
    if CPLinkHdr[i] = hdr then
      if CPLinkKind[i] = 1 then Show(CPLinkTo[i])
      else CPRevealHeader(CPLinkTo[i]);
end;

{ The program includes the library SOURCE (`#include "stdio.c"`), which does
  not include its own header: it is one text with the program, so nothing is
  hidden from here on. }
procedure CPShowAllMacros;
var i: Integer;
begin
  CPNoHide := True;
  for i := CPMUserBase to CPMCount - 1 do CPMHidden[i] := False;
end;

{ a macro row was just defined: whose is it? }
procedure CPStampMacro(mi: Integer);
begin
  { defined again, by a second header: it is still the first one's too
    (SEEK_CUR is in <stdio.h> and in <unistd.h>) }
  if (CPPullDepth > 0) and CPMHidden[mi] then CPAddLink(CPMOwner[mi], 1, mi);
  CPMHidden[mi] := (CPPullDepth > 0) and not CPNoHide;
  CPMOwner[mi] := -1;
  CPMGuarded[mi] := False;
  if CPPullDepth > 0 then
  begin
    CPMOwner[mi] := CPHdrRow(CPCurPath, True);
    CPMGuarded[mi] := (CPLastUndef <> '') and
      CPPoolEquals(CPMNameOff[mi], CPMNameLen[mi], CPLastUndef, 1, Length(CPLastUndef));
  end;
end;

function CPFindMacro(const src: AnsiString; a, b: Integer): Integer;
var i: Integer;
begin
  Result := -1;
  i := CPMHashHead[CPHashRangeSrc(src, a, b)];
  while i >= 0 do
  begin
    if ((CPMHideHi <= CPMHideLo) or (i < CPMHideLo) or (i >= CPMHideHi) or
        CPMFromCrtl[i] or CPMacroVisibleInCrtl(i)) and
       ((CPPullDepth > 0) or not CPMHidden[i]) and
       CPPoolEquals(CPMNameOff[i], CPMNameLen[i], src, a, b) then
    begin
      Result := i;    { newest-first chain → first live match wins; a tombstoned
                        entry (NameLen=-1) fails the length check and is skipped.
                        Entries inside CPMHideLo..CPMHideHi are the user
                        program's and are invisible while a crtl impl is pulled. }
      Exit;
    end;
    i := CPMHashNext[i];
  end;
end;

function CPFindMacroPool(off, len: Integer): Integer;
var i: Integer;
begin
  Result := -1;
  i := CPMHashHead[CPHashRangePool(off, len)];
  while i >= 0 do
  begin
    if ((CPMHideHi <= CPMHideLo) or (i < CPMHideLo) or (i >= CPMHideHi) or
        CPMFromCrtl[i] or CPMacroVisibleInCrtl(i)) and
       ((CPPullDepth > 0) or not CPMHidden[i]) and
       CPPoolNameEquals(CPMNameOff[i], CPMNameLen[i], off, len) then
    begin
      Result := i;
      Exit;
    end;
    i := CPMHashNext[i];
  end;
end;

function CPMacroDefined(const src: AnsiString; a, b: Integer): Boolean;
var mi: Integer;
begin
  { `__has_include` is an OPERATOR, not a macro — but gcc and clang both make it
    answer true to `#ifdef` / `defined()`, and real headers test it that way
    before using it. pdfgen wraps its whole endian probe in
    `#ifdef __has_include`; reporting it undefined skipped the probe, and the
    fallback below it then selected BIG endian on x86-64.

    Answered here rather than by registering a real macro named
    `__has_include`: a registered macro would also be expanded in ordinary
    text and in the `#if` operand itself, where `(<endian.h>)` is not something
    macro expansion can survive. }
  if CPRangeIsLiteral(src, a, b, '__has_include') or
     CPRangeIsLiteral(src, a, b, '__has_c_attribute') or
     CPRangeIsLiteral(src, a, b, '__has_builtin') then
    Result := True
  else if CSourceIsCxx and (CPRangeIsLiteral(src, a, b, '__has_feature') or
     CPRangeIsLiteral(src, a, b, '__has_extension')) then
    Result := True
  { the dynamic predefines (CPExpandRange makes them at each use, they have
    no table entry) are defined to #ifdef as to gcc; NetBSD's cdefs.h picks
    its __CTASSERT by `#ifdef __COUNTER__`. }
  else if CPRangeIsLiteral(src, a, b, '__LINE__') or
     CPRangeIsLiteral(src, a, b, '__FILE__') or
     CPRangeIsLiteral(src, a, b, '__COUNTER__') or
     CPRangeIsLiteral(src, a, b, '__DATE__') or
     CPRangeIsLiteral(src, a, b, '__TIME__') or
     CPRangeIsLiteral(src, a, b, '__BASE_FILE__') or
     CPRangeIsLiteral(src, a, b, '__FILE_NAME__') or
     CPRangeIsLiteral(src, a, b, '__INCLUDE_LEVEL__') then
    Result := True
  else
  begin
    mi := CPFindMacro(src, a, b);
    Result := mi >= 0;
    if (CPPullDepth > 0) and Result and CPMHidden[mi] then
      CPAddLink(CPHdrRow(CPCurPath, True), 1, mi);
    if (CPPullDepth > 0) and not Result then CPLastUndef := Copy(src, a, b - a + 1);
  end;
end;

{ the __GNUC__ major version the preprocessor ended up claiming (2 by
  default, a -D__GNUC__=15 overrides it); 0 when it is not defined }
function CPGnucMajor: Integer;
var mi, j: Integer;
begin
  Result := 0;
  mi := CPFindMacro('__GNUC__', 1, 8);
  if mi < 0 then Exit;
  for j := 0 to CPMValueLen[mi] - 1 do
  begin
    if not (CPrepChars[CPMValueOff[mi] + j] in ['0'..'9']) then Break;
    Result := Result * 10 + (Ord(CPrepChars[CPMValueOff[mi] + j]) - 48);
  end;
end;

procedure CPAddLiteral(const name, value: AnsiString);
var mi: Integer;
begin
  if CPMCount >= MAX_CPREP_MACROS then Error('too many C macros');
  mi := CPMCount;
  Inc(CPMCount);
  CPMNameOff[mi] := CPStoreLiteral(name);
  CPMNameLen[mi] := Length(name);
  CPMFromCrtl[mi] := CPDefinedInCrtlHeader;
  CPStampMacro(mi);
  CPMValueOff[mi] := CPStoreLiteral(value);
  CPMValueLen[mi] := Length(value);
  CPMFunction[mi] := False;
  CPMVariadic[mi] := False;
  CPMParamBase[mi] := CPPCount;
  CPMParamCount[mi] := 0;
  CPHashAddMacro(mi);
end;

{ The slot a #define of line[a..b] may overwrite in place, or -1 for a fresh one.

  Every #define used to take a NEW slot, the old one left live (newest wins) or
  tombstoned by #undef. A redefinition therefore leaked a slot each time, and
  ESP-IDF's FreeRTOS portmacro.h chain (headers that #undef/#define the same
  names on every inclusion) ran out of MAX_CPREP_MACROS where gcc counts 3576
  live macros. Overwriting is only safe for the NEWEST entry of the name (the
  first in its newest-first bucket, live or #undef'd), in the slot zone a fresh
  entry would get (not a predefine below CPMUserBase, not inside the range a
  crtl pull is hiding), and not one a #pragma push_macro still holds: pop
  restores from that slot's fields. }
function CPReusableMacroSlot(const line: AnsiString; a, b: Integer): Integer;
var i, len, k: Integer;
begin
  Result := -1;
  i := CPMHashHead[CPHashRangeSrc(line, a, b)];
  while i >= 0 do
  begin
    len := CPMNameLen[i];
    if len < 0 then len := CPMDeadLen[i];
    if (len = b - a + 1) and CPPoolEquals(CPMNameOff[i], len, line, a, b) then
    begin
      if i < CPMUserBase then Exit;
      if (CPMHideHi > CPMHideLo) and (i < CPMHideHi) then Exit;
      if (CPPullDepth = 0) and CPMHidden[i] then Exit;
      for k := 0 to CPPushCount - 1 do
        if CPPushMi[k] = i then Exit;
      Result := i;
      Exit;
    end;
    i := CPMHashNext[i];
  end;
end;

{ `text` with every whole identifier `from` (outside string and character
  literals and pp-numbers) replaced by `into`. }
{ A quote after s[1..e] and before nextc is a digit separator (C++14, C23:
  0x0001'E235, 1'000'000), not a character literal's opening quote, when it
  sits inside a pp-number: the token it continues starts with a digit and an
  alphanumeric follows. u8'x', L'x' and ,'x' stay character literals. Read as
  a literal, the rest of the line was "inside" it and a macro argument such as
  EXPECT_EQ(0x0001'CFA1, ...) swallowed the closing parenthesis. }
function CPDigitSepAfter(const s: AnsiString; e: Integer; nextc: Char): Boolean;
var i: Integer;
begin
  Result := False;
  if (e < 1) or (e > Length(s)) then Exit;
  if not (nextc in ['0'..'9', 'A'..'Z', 'a'..'z']) then Exit;
  i := e;
  while (i >= 1) and (s[i] in ['0'..'9', 'A'..'Z', 'a'..'z', '_', '.', #39]) do Dec(i);
  if i + 1 > e then Exit;
  if s[i + 1] in ['0'..'9'] then Result := True
  else if (s[i + 1] = '.') and (i + 2 <= e) and (s[i + 2] in ['0'..'9']) then Result := True;
end;

function CPDigitSepAt(const s: AnsiString; q: Integer): Boolean;
begin
  Result := (q > 1) and (q < Length(s)) and CPDigitSepAfter(s, q - 1, s[q + 1]);
end;

{ the same for a macro body in CPrepChars[lo..hi]: is the quote at p a
  digit separator? }
function CPDigitSepInChars(p, lo, hi: Integer): Boolean;
var i, j: Integer; s: AnsiString;
begin
  Result := False;
  if (p <= lo) or (p >= hi) then Exit;
  i := p - 1;
  while (i >= lo) and (CPrepChars[i] in ['0'..'9', 'A'..'Z', 'a'..'z', '_', '.', #39]) do Dec(i);
  if i + 1 > p - 1 then Exit;
  s := '';
  for j := i + 1 to p - 1 do s := s + CPrepChars[j];
  Result := CPDigitSepAfter(s, Length(s), CPrepChars[p + 1]);
end;

function CPRenameIdent(const text, from, into: AnsiString): AnsiString;
var i, j: Integer; q: Char;
begin
  Result := '';
  i := 1;
  while i <= Length(text) do
  begin
    if ((text[i] = '"') or (text[i] = #39)) and not ((text[i] = #39) and CPDigitSepAt(text, i)) then
    begin
      q := text[i];
      j := i + 1;
      while (j <= Length(text)) and (text[j] <> q) do
      begin
        if (text[j] = #92) and (j < Length(text)) then Inc(j);
        Inc(j);
      end;
      Result := Result + Copy(text, i, j - i + 1);
      i := j + 1;
    end
    else if CPIsIdentStart(text[i]) then
    begin
      j := i;
      while (j <= Length(text)) and CPIsIdentChar(text[j]) do Inc(j);
      if Copy(text, i, j - i) = from then Result := Result + into
      else Result := Result + Copy(text, i, j - i);
      i := j;
    end
    else if (text[i] >= '0') and (text[i] <= '9') then
    begin
      j := i;
      while (j <= Length(text)) and (CPIsIdentChar(text[j]) or (text[j] = '.')) do Inc(j);
      Result := Result + Copy(text, i, j - i);
      i := j;
    end
    else
    begin
      Result := Result + text[i];
      Inc(i);
    end;
  end;
end;

procedure CPDefine(const line: AnsiString; p, last: Integer);
var
  mi, nameStart, nameEnd, valueStart, valueEnd, paramStart, paramEnd, j: Integer;
  reuse, oldBase, oldCnt: Integer;
  vaName, body: AnsiString;   { GNU named variadic `args...`: its name, the renamed body }
  q: Integer;
  oldCrtl, oldFn: Boolean;   { a redefinition of a live crtl macro keeps its flag }
begin
  vaName := '';
  oldCrtl := False; oldFn := False;
  while (p <= last) and (line[p] in [' ', #9]) do Inc(p);
  if (p > last) or not CPIsIdentStart(line[p]) then Exit;
  nameStart := p;
  while (p <= last) and CPIsIdentChar(line[p]) do Inc(p);
  nameEnd := p - 1;
  reuse := CPReusableMacroSlot(line, nameStart, nameEnd);
  oldBase := 0; oldCnt := 0;
  if reuse >= 0 then
  begin
    mi := reuse;
    oldBase := CPMParamBase[mi]; oldCnt := CPMParamCount[mi];
    { live (not #undef'd: a tombstone has NameLen < 0) and crtl's }
    oldCrtl := CPMFromCrtl[mi] and (CPMNameLen[mi] >= 0); oldFn := CPMFunction[mi];
    CPMNameLen[mi] := nameEnd - nameStart + 1;   { same name text, same bucket }
  end
  else
  begin
    if CPMCount >= MAX_CPREP_MACROS then Error('too many C macros');
    mi := CPMCount;
    Inc(CPMCount);
    CPMNameOff[mi] := CPStoreRange(line, nameStart, nameEnd);
    CPMNameLen[mi] := nameEnd - nameStart + 1;
    CPHashAddMacro(mi);
  end;
  CPMFromCrtl[mi] := CPDefinedInCrtlHeader;
  CPStampMacro(mi);
  CPMParamBase[mi] := CPPCount;
  CPMParamCount[mi] := 0;
  CPMFunction[mi] := False;
  CPMVariadic[mi] := False;

  { The opening parenthesis must immediately follow a function-like name. }
  if (p <= last) and (line[p] = '(') then
  begin
    CPMFunction[mi] := True;
    Inc(p);
    while (p <= last) and (line[p] <> ')') do
    begin
      while (p <= last) and (line[p] in [' ', #9, ',']) do Inc(p);
      { A space BEFORE the closing paren -- `#define K( c )`, sqlite's
        shell.c B85 macros -- lands the skip above ON the ')'. Falling to the
        `else Inc(p)` below stepped over it, and the scan went on reading the
        macro BODY as parameters, up to its first ')': `K( x ) ((x)+1)` got
        parameters x, x and an empty body, and every use was "expected C
        expression". `K( x)` and `K(x)` never reached here with p on ')'. }
      if (p <= last) and (line[p] = ')') then Break;
      if (p <= last) and CPIsIdentStart(line[p]) then
      begin
        paramStart := p;
        while (p <= last) and CPIsIdentChar(line[p]) do Inc(p);
        paramEnd := p - 1;
        if CPPCount >= MAX_CPREP_PARAMS then Error('too many C macro parameters');
        CPPNameOff[CPPCount] := CPStoreRange(line, paramStart, paramEnd);
        CPPNameLen[CPPCount] := paramEnd - paramStart + 1;
        Inc(CPPCount);
        CPMParamCount[mi] := CPMParamCount[mi] + 1;
        { GNU `name...`: a NAMED variadic parameter. It is __VA_ARGS__ under
          another name -- not a parameter of its own -- so it comes off the
          list and the body says __VA_ARGS__ wherever it says `name`; then
          `, ## name` with no variadic arguments drops the comma like
          `, ## __VA_ARGS__` (NetBSD SPPP_LOG). It was bound as an ordinary
          parameter, and omitted it was "undeclared identifier".
          rump-pxx g33. bug-c-gnu-named-variadic-macro-parameter }
        q := p;
        while (q <= last) and (line[q] in [' ', #9]) do Inc(q);
        if (q + 2 <= last) and (line[q] = '.') and (line[q + 1] = '.') and (line[q + 2] = '.') then
        begin
          vaName := Copy(line, paramStart, paramEnd - paramStart + 1);
          Dec(CPPCount);
          CPMParamCount[mi] := CPMParamCount[mi] - 1;
          CPMVariadic[mi] := True;
          p := q + 3;
        end;
      end
      else if (p <= last) and (line[p] = '.') then
      begin
        { `...` -> variadic macro; the tail args bind to __VA_ARGS__. }
        CPMVariadic[mi] := True;
        while (p <= last) and (line[p] = '.') do Inc(p);
      end
      else
        Inc(p);
    end;
    if (p <= last) and (line[p] = ')') then Inc(p);
    { a reused slot's parameter names go back where its old ones were, when
      they fit, so a repeated function-like #define does not grow the pool }
    if (reuse >= 0) and (CPMParamCount[mi] <= oldCnt) then
    begin
      for j := 0 to CPMParamCount[mi] - 1 do
      begin
        CPPNameOff[oldBase + j] := CPPNameOff[CPMParamBase[mi] + j];
        CPPNameLen[oldBase + j] := CPPNameLen[CPMParamBase[mi] + j];
      end;
      CPPCount := CPMParamBase[mi];
      CPMParamBase[mi] := oldBase;
    end;
  end;
  while (p <= last) and (line[p] in [' ', #9]) do Inc(p);
  valueStart := p;
  valueEnd := last;
  while (valueEnd >= valueStart) and (line[valueEnd] in [' ', #9]) do Dec(valueEnd);
  if (vaName <> '') and (valueEnd >= valueStart) then
  begin
    body := CPRenameIdent(Copy(line, valueStart, valueEnd - valueStart + 1), vaName, '__VA_ARGS__');
    CPMValueOff[mi] := CPStoreRange(body, 1, Length(body));
    CPMValueLen[mi] := Length(body);
  end
  else
  begin
    CPMValueOff[mi] := CPStoreRange(line, valueStart, valueEnd);
    if valueEnd >= valueStart then
      CPMValueLen[mi] := valueEnd - valueStart + 1
    else
      CPMValueLen[mi] := 0;
  end;
  { A REDEFINITION of a live crtl macro stays crtl's. crtl's <sys/stat.h>
    includes <linux/stat.h>; systemd's -I puts its own uapi copy first, which
    repeats S_ISDIR, S_IFMT and friends (S_IFMT spelled 00170000 there,
    0170000 in crtl). The repeat came from a non-crtl path and cleared the
    flag, so every crtl impl pulled later (glob.c) had them hidden, and the
    header's guard kept them from being defined again: `call to undeclared
    function: S_ISDIR` in glob.c. C allows redefining a live macro only with
    the same body (6.10.3p2), so a redefinition is the same macro and the
    flag stays; a program that wants its own must #undef first, and a
    tombstoned slot does not keep the flag. Object-like vs function-like, or a
    different parameter count, is not the same macro and is the program's.
    bug-crtl-a-macro-redefinition-hides-a-crtl-macro-from-crtl }
  if oldCrtl and not CPMFromCrtl[mi] and (oldFn = CPMFunction[mi]) and
     (oldCnt = CPMParamCount[mi]) then
    CPMFromCrtl[mi] := True;
  if DebugTrace then
  begin
    write('C preprocessor: define #', mi, ' name=');
    for j := 0 to CPMNameLen[mi] - 1 do write(CPrepChars[CPMNameOff[mi] + j]);
    write(' value=');
    for j := 0 to CPMValueLen[mi] - 1 do write(CPrepChars[CPMValueOff[mi] + j]);
    writeln(' function=', Ord(CPMFunction[mi]));
  end;
end;

{ One predefine given as a `#define` body, `NAME VALUE` or `NAME(args) VALUE`. }
procedure CPPredefLine(const s: AnsiString);
begin
  CPDefine(s, 1, Length(s));
end;

{ The integer type families gcc predefines on hosted x86-64 and i386
  (`gcc -dM -E` and `gcc -m32 -dM -E`, gcc 15.2 on plexus: every *_TYPE__,
  *_MAX__/_MIN__, *_WIDTH__, *_C(c) and __SIZEOF_SIZE_T__ and kin
  line, minus floating point). NetBSD's sys/common_ansi.h #errors without
  __PTRDIFF_TYPE__ and builds its own stdint on the rest, so rump-pxx stopped
  at its first header (g01). The ESP block above is the same idea for newlib.
  bug-c-gcc-predefined-type-macros-and-pragma-operator-missing }
{ x86-64 (LP64) }
procedure CPAddHostedGccTypePredefs64;
begin
  CPPredefLine('__CHAR16_TYPE__ short unsigned int');
  CPPredefLine('__CHAR32_TYPE__ unsigned int');
  CPPredefLine('__CHAR8_TYPE__ unsigned char');
  CPPredefLine('__INT16_C(c) c');
  CPPredefLine('__INT16_MAX__ 0x7fff');
  CPPredefLine('__INT16_TYPE__ short int');
  CPPredefLine('__INT32_C(c) c');
  CPPredefLine('__INT32_MAX__ 0x7fffffff');
  CPPredefLine('__INT32_TYPE__ int');
  CPPredefLine('__INT64_C(c) c ## L');
  CPPredefLine('__INT64_MAX__ 0x7fffffffffffffffL');
  CPPredefLine('__INT64_TYPE__ long int');
  CPPredefLine('__INT8_C(c) c');
  CPPredefLine('__INT8_MAX__ 0x7f');
  CPPredefLine('__INT8_TYPE__ signed char');
  CPPredefLine('__INTMAX_C(c) c ## L');
  CPPredefLine('__INTMAX_MAX__ 0x7fffffffffffffffL');
  CPPredefLine('__INTMAX_TYPE__ long int');
  CPPredefLine('__INTMAX_WIDTH__ 64');
  CPPredefLine('__INTPTR_MAX__ 0x7fffffffffffffffL');
  CPPredefLine('__INTPTR_TYPE__ long int');
  CPPredefLine('__INTPTR_WIDTH__ 64');
  CPPredefLine('__INT_FAST16_MAX__ 0x7fffffffffffffffL');
  CPPredefLine('__INT_FAST16_TYPE__ long int');
  CPPredefLine('__INT_FAST16_WIDTH__ 64');
  CPPredefLine('__INT_FAST32_MAX__ 0x7fffffffffffffffL');
  CPPredefLine('__INT_FAST32_TYPE__ long int');
  CPPredefLine('__INT_FAST32_WIDTH__ 64');
  CPPredefLine('__INT_FAST64_MAX__ 0x7fffffffffffffffL');
  CPPredefLine('__INT_FAST64_TYPE__ long int');
  CPPredefLine('__INT_FAST64_WIDTH__ 64');
  CPPredefLine('__INT_FAST8_MAX__ 0x7f');
  CPPredefLine('__INT_FAST8_TYPE__ signed char');
  CPPredefLine('__INT_FAST8_WIDTH__ 8');
  CPPredefLine('__INT_LEAST16_MAX__ 0x7fff');
  CPPredefLine('__INT_LEAST16_TYPE__ short int');
  CPPredefLine('__INT_LEAST16_WIDTH__ 16');
  CPPredefLine('__INT_LEAST32_MAX__ 0x7fffffff');
  CPPredefLine('__INT_LEAST32_TYPE__ int');
  CPPredefLine('__INT_LEAST32_WIDTH__ 32');
  CPPredefLine('__INT_LEAST64_MAX__ 0x7fffffffffffffffL');
  CPPredefLine('__INT_LEAST64_TYPE__ long int');
  CPPredefLine('__INT_LEAST64_WIDTH__ 64');
  CPPredefLine('__INT_LEAST8_MAX__ 0x7f');
  CPPredefLine('__INT_LEAST8_TYPE__ signed char');
  CPPredefLine('__INT_LEAST8_WIDTH__ 8');
  CPPredefLine('__INT_MAX__ 0x7fffffff');
  CPPredefLine('__INT_WIDTH__ 32');
  CPPredefLine('__LONG_LONG_MAX__ 0x7fffffffffffffffLL');
  CPPredefLine('__LONG_LONG_WIDTH__ 64');
  CPPredefLine('__LONG_MAX__ 0x7fffffffffffffffL');
  CPPredefLine('__LONG_WIDTH__ 64');
  CPPredefLine('__PTRDIFF_MAX__ 0x7fffffffffffffffL');
  CPPredefLine('__PTRDIFF_TYPE__ long int');
  CPPredefLine('__PTRDIFF_WIDTH__ 64');
  CPPredefLine('__SCHAR_MAX__ 0x7f');
  CPPredefLine('__SCHAR_WIDTH__ 8');
  CPPredefLine('__SHRT_MAX__ 0x7fff');
  CPPredefLine('__SHRT_WIDTH__ 16');
  CPPredefLine('__SIG_ATOMIC_MAX__ 0x7fffffff');
  CPPredefLine('__SIG_ATOMIC_MIN__ (-__SIG_ATOMIC_MAX__ - 1)');
  CPPredefLine('__SIG_ATOMIC_TYPE__ int');
  CPPredefLine('__SIG_ATOMIC_WIDTH__ 32');
  CPPredefLine('__SIZEOF_PTRDIFF_T__ 8');
  CPPredefLine('__SIZEOF_SIZE_T__ 8');
  CPPredefLine('__SIZEOF_WCHAR_T__ 4');
  CPPredefLine('__SIZEOF_WINT_T__ 4');
  CPPredefLine('__SIZE_MAX__ 0xffffffffffffffffUL');
  CPPredefLine('__SIZE_TYPE__ long unsigned int');
  CPPredefLine('__SIZE_WIDTH__ 64');
  CPPredefLine('__UINT16_C(c) c');
  CPPredefLine('__UINT16_MAX__ 0xffff');
  CPPredefLine('__UINT16_TYPE__ short unsigned int');
  CPPredefLine('__UINT32_C(c) c ## U');
  CPPredefLine('__UINT32_MAX__ 0xffffffffU');
  CPPredefLine('__UINT32_TYPE__ unsigned int');
  CPPredefLine('__UINT64_C(c) c ## UL');
  CPPredefLine('__UINT64_MAX__ 0xffffffffffffffffUL');
  CPPredefLine('__UINT64_TYPE__ long unsigned int');
  CPPredefLine('__UINT8_C(c) c');
  CPPredefLine('__UINT8_MAX__ 0xff');
  CPPredefLine('__UINT8_TYPE__ unsigned char');
  CPPredefLine('__UINTMAX_C(c) c ## UL');
  CPPredefLine('__UINTMAX_MAX__ 0xffffffffffffffffUL');
  CPPredefLine('__UINTMAX_TYPE__ long unsigned int');
  CPPredefLine('__UINTPTR_MAX__ 0xffffffffffffffffUL');
  CPPredefLine('__UINTPTR_TYPE__ long unsigned int');
  CPPredefLine('__UINT_FAST16_MAX__ 0xffffffffffffffffUL');
  CPPredefLine('__UINT_FAST16_TYPE__ long unsigned int');
  CPPredefLine('__UINT_FAST32_MAX__ 0xffffffffffffffffUL');
  CPPredefLine('__UINT_FAST32_TYPE__ long unsigned int');
  CPPredefLine('__UINT_FAST64_MAX__ 0xffffffffffffffffUL');
  CPPredefLine('__UINT_FAST64_TYPE__ long unsigned int');
  CPPredefLine('__UINT_FAST8_MAX__ 0xff');
  CPPredefLine('__UINT_FAST8_TYPE__ unsigned char');
  CPPredefLine('__UINT_LEAST16_MAX__ 0xffff');
  CPPredefLine('__UINT_LEAST16_TYPE__ short unsigned int');
  CPPredefLine('__UINT_LEAST32_MAX__ 0xffffffffU');
  CPPredefLine('__UINT_LEAST32_TYPE__ unsigned int');
  CPPredefLine('__UINT_LEAST64_MAX__ 0xffffffffffffffffUL');
  CPPredefLine('__UINT_LEAST64_TYPE__ long unsigned int');
  CPPredefLine('__UINT_LEAST8_MAX__ 0xff');
  CPPredefLine('__UINT_LEAST8_TYPE__ unsigned char');
  CPPredefLine('__WCHAR_MAX__ 0x7fffffff');
  CPPredefLine('__WCHAR_MIN__ (-__WCHAR_MAX__ - 1)');
  CPPredefLine('__WCHAR_TYPE__ int');
  CPPredefLine('__WCHAR_WIDTH__ 32');
  CPPredefLine('__WINT_MAX__ 0xffffffffU');
  CPPredefLine('__WINT_MIN__ 0U');
  CPPredefLine('__WINT_TYPE__ unsigned int');
  CPPredefLine('__WINT_WIDTH__ 32');
end;

{ i386 (ILP32) }
procedure CPAddHostedGccTypePredefs32;
begin
  CPPredefLine('__CHAR16_TYPE__ short unsigned int');
  CPPredefLine('__CHAR32_TYPE__ unsigned int');
  CPPredefLine('__CHAR8_TYPE__ unsigned char');
  CPPredefLine('__INT16_C(c) c');
  CPPredefLine('__INT16_MAX__ 0x7fff');
  CPPredefLine('__INT16_TYPE__ short int');
  CPPredefLine('__INT32_C(c) c');
  CPPredefLine('__INT32_MAX__ 0x7fffffff');
  CPPredefLine('__INT32_TYPE__ int');
  CPPredefLine('__INT64_C(c) c ## LL');
  CPPredefLine('__INT64_MAX__ 0x7fffffffffffffffLL');
  CPPredefLine('__INT64_TYPE__ long long int');
  CPPredefLine('__INT8_C(c) c');
  CPPredefLine('__INT8_MAX__ 0x7f');
  CPPredefLine('__INT8_TYPE__ signed char');
  CPPredefLine('__INTMAX_C(c) c ## LL');
  CPPredefLine('__INTMAX_MAX__ 0x7fffffffffffffffLL');
  CPPredefLine('__INTMAX_TYPE__ long long int');
  CPPredefLine('__INTMAX_WIDTH__ 64');
  CPPredefLine('__INTPTR_MAX__ 0x7fffffff');
  CPPredefLine('__INTPTR_TYPE__ int');
  CPPredefLine('__INTPTR_WIDTH__ 32');
  CPPredefLine('__INT_FAST16_MAX__ 0x7fffffff');
  CPPredefLine('__INT_FAST16_TYPE__ int');
  CPPredefLine('__INT_FAST16_WIDTH__ 32');
  CPPredefLine('__INT_FAST32_MAX__ 0x7fffffff');
  CPPredefLine('__INT_FAST32_TYPE__ int');
  CPPredefLine('__INT_FAST32_WIDTH__ 32');
  CPPredefLine('__INT_FAST64_MAX__ 0x7fffffffffffffffLL');
  CPPredefLine('__INT_FAST64_TYPE__ long long int');
  CPPredefLine('__INT_FAST64_WIDTH__ 64');
  CPPredefLine('__INT_FAST8_MAX__ 0x7f');
  CPPredefLine('__INT_FAST8_TYPE__ signed char');
  CPPredefLine('__INT_FAST8_WIDTH__ 8');
  CPPredefLine('__INT_LEAST16_MAX__ 0x7fff');
  CPPredefLine('__INT_LEAST16_TYPE__ short int');
  CPPredefLine('__INT_LEAST16_WIDTH__ 16');
  CPPredefLine('__INT_LEAST32_MAX__ 0x7fffffff');
  CPPredefLine('__INT_LEAST32_TYPE__ int');
  CPPredefLine('__INT_LEAST32_WIDTH__ 32');
  CPPredefLine('__INT_LEAST64_MAX__ 0x7fffffffffffffffLL');
  CPPredefLine('__INT_LEAST64_TYPE__ long long int');
  CPPredefLine('__INT_LEAST64_WIDTH__ 64');
  CPPredefLine('__INT_LEAST8_MAX__ 0x7f');
  CPPredefLine('__INT_LEAST8_TYPE__ signed char');
  CPPredefLine('__INT_LEAST8_WIDTH__ 8');
  CPPredefLine('__INT_MAX__ 0x7fffffff');
  CPPredefLine('__INT_WIDTH__ 32');
  CPPredefLine('__LONG_LONG_MAX__ 0x7fffffffffffffffLL');
  CPPredefLine('__LONG_LONG_WIDTH__ 64');
  CPPredefLine('__LONG_MAX__ 0x7fffffffL');
  CPPredefLine('__LONG_WIDTH__ 32');
  CPPredefLine('__PTRDIFF_MAX__ 0x7fffffff');
  CPPredefLine('__PTRDIFF_TYPE__ int');
  CPPredefLine('__PTRDIFF_WIDTH__ 32');
  CPPredefLine('__SCHAR_MAX__ 0x7f');
  CPPredefLine('__SCHAR_WIDTH__ 8');
  CPPredefLine('__SHRT_MAX__ 0x7fff');
  CPPredefLine('__SHRT_WIDTH__ 16');
  CPPredefLine('__SIG_ATOMIC_MAX__ 0x7fffffff');
  CPPredefLine('__SIG_ATOMIC_MIN__ (-__SIG_ATOMIC_MAX__ - 1)');
  CPPredefLine('__SIG_ATOMIC_TYPE__ int');
  CPPredefLine('__SIG_ATOMIC_WIDTH__ 32');
  CPPredefLine('__SIZEOF_PTRDIFF_T__ 4');
  CPPredefLine('__SIZEOF_SIZE_T__ 4');
  CPPredefLine('__SIZEOF_WCHAR_T__ 4');
  CPPredefLine('__SIZEOF_WINT_T__ 4');
  CPPredefLine('__SIZE_MAX__ 0xffffffffU');
  CPPredefLine('__SIZE_TYPE__ unsigned int');
  CPPredefLine('__SIZE_WIDTH__ 32');
  CPPredefLine('__UINT16_C(c) c');
  CPPredefLine('__UINT16_MAX__ 0xffff');
  CPPredefLine('__UINT16_TYPE__ short unsigned int');
  CPPredefLine('__UINT32_C(c) c ## U');
  CPPredefLine('__UINT32_MAX__ 0xffffffffU');
  CPPredefLine('__UINT32_TYPE__ unsigned int');
  CPPredefLine('__UINT64_C(c) c ## ULL');
  CPPredefLine('__UINT64_MAX__ 0xffffffffffffffffULL');
  CPPredefLine('__UINT64_TYPE__ long long unsigned int');
  CPPredefLine('__UINT8_C(c) c');
  CPPredefLine('__UINT8_MAX__ 0xff');
  CPPredefLine('__UINT8_TYPE__ unsigned char');
  CPPredefLine('__UINTMAX_C(c) c ## ULL');
  CPPredefLine('__UINTMAX_MAX__ 0xffffffffffffffffULL');
  CPPredefLine('__UINTMAX_TYPE__ long long unsigned int');
  CPPredefLine('__UINTPTR_MAX__ 0xffffffffU');
  CPPredefLine('__UINTPTR_TYPE__ unsigned int');
  CPPredefLine('__UINT_FAST16_MAX__ 0xffffffffU');
  CPPredefLine('__UINT_FAST16_TYPE__ unsigned int');
  CPPredefLine('__UINT_FAST32_MAX__ 0xffffffffU');
  CPPredefLine('__UINT_FAST32_TYPE__ unsigned int');
  CPPredefLine('__UINT_FAST64_MAX__ 0xffffffffffffffffULL');
  CPPredefLine('__UINT_FAST64_TYPE__ long long unsigned int');
  CPPredefLine('__UINT_FAST8_MAX__ 0xff');
  CPPredefLine('__UINT_FAST8_TYPE__ unsigned char');
  CPPredefLine('__UINT_LEAST16_MAX__ 0xffff');
  CPPredefLine('__UINT_LEAST16_TYPE__ short unsigned int');
  CPPredefLine('__UINT_LEAST32_MAX__ 0xffffffffU');
  CPPredefLine('__UINT_LEAST32_TYPE__ unsigned int');
  CPPredefLine('__UINT_LEAST64_MAX__ 0xffffffffffffffffULL');
  CPPredefLine('__UINT_LEAST64_TYPE__ long long unsigned int');
  CPPredefLine('__UINT_LEAST8_MAX__ 0xff');
  CPPredefLine('__UINT_LEAST8_TYPE__ unsigned char');
  CPPredefLine('__WCHAR_MAX__ 0x7fffffffL');
  CPPredefLine('__WCHAR_MIN__ (-__WCHAR_MAX__ - 1)');
  CPPredefLine('__WCHAR_TYPE__ long int');
  CPPredefLine('__WCHAR_WIDTH__ 32');
  CPPredefLine('__WINT_MAX__ 0xffffffffU');
  CPPredefLine('__WINT_MIN__ 0U');
  CPPredefLine('__WINT_TYPE__ unsigned int');
  CPPredefLine('__WINT_WIDTH__ 32');
end;

{ The integer type families gcc predefines for the ESP toolchains
  (riscv32-esp-elf and xtensa-esp-elf 15.2, ilp32: their -dM dumps agree on
  every line here). newlib's <stdint.h>, <inttypes.h> and sys/_intsup.h are
  built on them and #error without them ("Unable to determine type definition
  of intptr_t"), and a Pascal `uses` of an IDF header has no way to add a
  prefix file. Generated from `riscv32-esp-elf-gcc -mabi=ilp32 -dM -E -`,
  minus what is set above (__SIZEOF_INT__ ...), floating point, and
  wchar_t/long double, where the two ISAs differ and pxx's own layout is the
  authority. Note __INT32_TYPE__ is `long int`: that is newlib-on-ilp32, and
  why a hosted riscv32 Linux build does not take this block.
  bug-b-riscv32-c-preprocessor-lacks-gcc-type-predefines-newlib-needs }
procedure CPAddEspGccTypePredefs;
begin
  CPPredefLine('__UINT_LEAST16_MAX__ 0xffff');
  CPPredefLine('__UINT_LEAST8_TYPE__ unsigned char');
  CPPredefLine('__INTMAX_C(c) c ## LL');
  CPPredefLine('__UINT8_MAX__ 0xff');
  CPPredefLine('__WINT_MAX__ 0xffffffffU');
  CPPredefLine('__UINT_FAST64_MAX__ 0xffffffffffffffffULL');
  CPPredefLine('__SIG_ATOMIC_TYPE__ int');
  CPPredefLine('__UINT_FAST8_MAX__ 0xffffffffU');
  CPPredefLine('__INT8_C(c) c');
  CPPredefLine('__INT_LEAST8_WIDTH__ 8');
  CPPredefLine('__UINT_LEAST64_MAX__ 0xffffffffffffffffULL');
  CPPredefLine('__SHRT_MAX__ 0x7fff');
  CPPredefLine('__UINT_LEAST8_MAX__ 0xff');
  CPPredefLine('__UINTMAX_TYPE__ long long unsigned int');
  CPPredefLine('__UINT32_MAX__ 0xffffffffUL');
  CPPredefLine('__WINT_MIN__ 0U');
  CPPredefLine('__INT_LEAST16_WIDTH__ 16');
  CPPredefLine('__SCHAR_MAX__ 0x7f');
  CPPredefLine('__INT64_C(c) c ## LL');
  CPPredefLine('__INT_LEAST64_MAX__ 0x7fffffffffffffffLL');
  CPPredefLine('__SHRT_WIDTH__ 16');
  CPPredefLine('__CHAR8_TYPE__ unsigned char');
  CPPredefLine('__INT_WIDTH__ 32');
  CPPredefLine('__INT_FAST32_MAX__ 0x7fffffff');
  CPPredefLine('__INT64_MAX__ 0x7fffffffffffffffLL');
  CPPredefLine('__INTPTR_WIDTH__ 32');
  CPPredefLine('__UINT_LEAST32_MAX__ 0xffffffffUL');
  CPPredefLine('__INT_FAST16_TYPE__ int');
  CPPredefLine('__PTRDIFF_MAX__ 0x7fffffff');
  CPPredefLine('__LONG_LONG_MAX__ 0x7fffffffffffffffLL');
  CPPredefLine('__SIZEOF_SIZE_T__ 4');
  CPPredefLine('__SIZEOF_WINT_T__ 4');
  CPPredefLine('__LONG_LONG_WIDTH__ 64');
  CPPredefLine('__INT16_MAX__ 0x7fff');
  CPPredefLine('__INT_FAST64_TYPE__ long long int');
  CPPredefLine('__SIZE_TYPE__ unsigned int');
  CPPredefLine('__UINT16_MAX__ 0xffff');
  CPPredefLine('__UINT8_TYPE__ unsigned char');
  CPPredefLine('__UINT64_C(c) c ## ULL');
  CPPredefLine('__INT_LEAST32_MAX__ 0x7fffffffL');
  CPPredefLine('__SCHAR_WIDTH__ 8');
  CPPredefLine('__INT32_C(c) c ## L');
  CPPredefLine('__INT_FAST32_TYPE__ int');
  CPPredefLine('__UINT_LEAST16_TYPE__ short unsigned int');
  CPPredefLine('__UINT64_MAX__ 0xffffffffffffffffULL');
  CPPredefLine('__INT8_TYPE__ signed char');
  CPPredefLine('__INT_LEAST16_TYPE__ short int');
  CPPredefLine('__UINTMAX_C(c) c ## ULL');
  CPPredefLine('__SIG_ATOMIC_MAX__ 0x7fffffff');
  CPPredefLine('__SIZEOF_PTRDIFF_T__ 4');
  CPPredefLine('__INT_FAST16_MAX__ 0x7fffffff');
  CPPredefLine('__UINT_FAST32_MAX__ 0xffffffffU');
  CPPredefLine('__UINT_LEAST64_TYPE__ long long unsigned int');
  CPPredefLine('__LONG_MAX__ 0x7fffffffL');
  CPPredefLine('__UINT_FAST16_TYPE__ unsigned int');
  CPPredefLine('__INT_FAST32_WIDTH__ 32');
  CPPredefLine('__CHAR16_TYPE__ short unsigned int');
  CPPredefLine('__SIZE_WIDTH__ 32');
  CPPredefLine('__INT_LEAST16_MAX__ 0x7fff');
  CPPredefLine('__SIG_ATOMIC_WIDTH__ 32');
  CPPredefLine('__INT_LEAST64_TYPE__ long long int');
  CPPredefLine('__INT16_TYPE__ short int');
  CPPredefLine('__INT_LEAST8_TYPE__ signed char');
  CPPredefLine('__INT_FAST8_MAX__ 0x7fffffff');
  CPPredefLine('__INTPTR_MAX__ 0x7fffffff');
  CPPredefLine('__UINT16_C(c) c');
  CPPredefLine('__PTRDIFF_WIDTH__ 32');
  CPPredefLine('__INT_FAST16_WIDTH__ 32');
  CPPredefLine('__SIG_ATOMIC_MIN__ (-__SIG_ATOMIC_MAX__ - 1)');
  CPPredefLine('__INTPTR_TYPE__ int');
  CPPredefLine('__UINT16_TYPE__ short unsigned int');
  CPPredefLine('__UINTPTR_MAX__ 0xffffffffU');
  CPPredefLine('__INT_FAST64_WIDTH__ 64');
  CPPredefLine('__INT_FAST64_MAX__ 0x7fffffffffffffffLL');
  CPPredefLine('__UINT_FAST64_TYPE__ long long unsigned int');
  CPPredefLine('__INT_MAX__ 0x7fffffff');
  CPPredefLine('__INT64_TYPE__ long long int');
  CPPredefLine('__WINT_TYPE__ unsigned int');
  CPPredefLine('__UINT_LEAST32_TYPE__ long unsigned int');
  CPPredefLine('__WINT_WIDTH__ 32');
  CPPredefLine('__INT_LEAST8_MAX__ 0x7f');
  CPPredefLine('__INT_LEAST64_WIDTH__ 64');
  CPPredefLine('__INT_LEAST32_TYPE__ long int');
  CPPredefLine('__UINT8_C(c) c');
  CPPredefLine('__UINT64_TYPE__ long long unsigned int');
  CPPredefLine('__INTMAX_MAX__ 0x7fffffffffffffffLL');
  CPPredefLine('__INT_FAST8_TYPE__ int');
  CPPredefLine('__INT_FAST8_WIDTH__ 32');
  CPPredefLine('__INTMAX_WIDTH__ 64');
  CPPredefLine('__UINT32_C(c) c ## UL');
  CPPredefLine('__INT8_MAX__ 0x7f');
  CPPredefLine('__LONG_WIDTH__ 32');
  CPPredefLine('__INT32_MAX__ 0x7fffffffL');
  CPPredefLine('__UINT_FAST32_TYPE__ unsigned int');
  CPPredefLine('__CHAR32_TYPE__ long unsigned int');
  CPPredefLine('__INT32_TYPE__ long int');
  CPPredefLine('__INT_LEAST32_WIDTH__ 32');
  CPPredefLine('__INTMAX_TYPE__ long long int');
  CPPredefLine('__UINTMAX_MAX__ 0xffffffffffffffffULL');
  CPPredefLine('__INT16_C(c) c');
  CPPredefLine('__PTRDIFF_TYPE__ int');
  CPPredefLine('__UINT32_TYPE__ long unsigned int');
  CPPredefLine('__UINTPTR_TYPE__ unsigned int');
  CPPredefLine('__UINT_FAST16_MAX__ 0xffffffffU');
  CPPredefLine('__SIZE_MAX__ 0xffffffffU');
  CPPredefLine('__UINT_FAST8_TYPE__ unsigned int');
end;

procedure CPUndef(const line: AnsiString; p, last: Integer);
var mi, a, b: Integer;
begin
  while (p <= last) and (line[p] in [' ', #9]) do Inc(p);
  a := p;
  while (p <= last) and CPIsIdentChar(line[p]) do Inc(p);
  b := p - 1;
  { Kill EVERY live entry with this name: repeated #define of the same macro
    stacks entries (newest-wins lookup), so a single tombstone would just
    re-expose the previous definition. tcc re-includes tcc.h per file, each
    pass re-defining `_tcc_error`; its `#undef _tcc_error` must clear them all
    or the real function definition gets renamed by a stale macro. }
  mi := CPFindMacro(line, a, b);
  while mi >= 0 do
  begin
    CPMDeadLen[mi] := CPMNameLen[mi];
    CPMNameLen[mi] := -1;
    if DebugTrace then writeln('C preprocessor: undef #', mi);
    mi := CPFindMacro(line, a, b);
  end;
end;

{ Restore macro `name` (line[nameA..nameB]) to snapshot `mi`: append a fresh
  macro entry cloning mi's value/params (newest-wins, so it becomes active), or
  tombstone the name when the snapshot was "undefined" (mi < 0). mi's value
  fields survive an intervening #undef (which only sets NameLen := -1). }
function CPSmallIntStr(n: Integer): AnsiString;
{ Decimal text of a small non-negative int (pack ops/values) — the self-build
  has no IntToStr in this unit's dialect surface. }
var r: AnsiString;
begin
  if n <= 0 then begin Result := '0'; Exit; end;
  r := '';
  while n > 0 do
  begin
    r := Chr(Ord('0') + (n mod 10)) + r;
    n := n div 10;
  end;
  Result := r;
end;

{ Emit a marker iff the consumer would otherwise infer the wrong origin.
  It infers  line = CPMarkLine + (outLine - CPMarkOutLine), so a marker is
  needed exactly when that disagrees with where we really are. }
function CPEnclosingCModule: AnsiString;
{ The innermost `.c` the include stack is currently inside, or '' when it is
  inside none. The LEXER cannot work this out: it sees only the marker paths,
  and those are not a well-formed stack trace -- an include-guarded header that
  was already pulled produces an enter marker with no matching return, so
  `stdio.c -> stdarg.h -> stddef.h -> errno.h` appears with no returns between
  them (measured with a probe on the marker handler). Only the preprocessor
  knows the real stack, so only the preprocessor can say this.
  bug-a-c-module-attribution-is-sticky-after-a-crtl-impl-pull }
var d: Integer;
begin
  Result := '';
  for d := CPCurDepth downto 0 do
    if CPathIsCModule(CPPathAtDepth[d]) then
    begin
      Result := CPPathAtDepth[d];
      { A USER .c that another .c #includes is part of THAT translation unit,
        not a module of its own: bzip2.c includes libarchive/bz/*.c, whose
        `static` functions are prototyped in a header the includer read.
        Attributed to the inner file, the definition and the prototype were
        two different static functions in two modules, and the object called
        an undefined `f` (busybox's BZ2_* and xz_dec_* at link). So keep
        walking out while the file found is the user's; crtl's own .c files
        stay modules, which is what the module map exists for.
        bug-c-a-static-defined-in-an-included-c-file-is-never-emitted }
      if (CPFindSub(Result, 'lib/crtl/') > 0) or (CPFindSub(Result, '<crtl-') > 0) then
        Exit;
    end;
end;

procedure CPSyncLine;
var encl: AnsiString;
begin
  { Emitted even WITHOUT -g now. The marker is the only record of which source
    file the following text came from, and the C lexer needs that to attribute a
    file-scope `static` to its own MODULE — without it, crtl's fcntl.c and
    unistd.c are indistinguishable and two legal statics read as a redefinition
    (bug-c-static-functions-in-different-crtl-modules-collide). One short line
    per file transition; the lexer already skips markers, and everything DWARF
    does with them stays gated on DebugInfo at the consuming end. }
  { PATH, not CPCurFileId: see CPMarkPath. The id is a DWARF file id and is 1
    for everything without -g, which made this test `1 = 1` at every include
    boundary and silently turned the marker stream into enter-markers only. }
  if (CPCurPath = CPMarkPath) and
     (CPStmtLine = CPMarkLine + (CPOutLine - CPMarkOutLine)) then Exit;
  { A SECOND quoted field: the innermost enclosing `.c`, or absent when there is
    none. The first field alone only ever moved the attribution FORWARD into a
    module -- a `.h` deliberately left it alone -- so returning from crtl's
    stdio.c into the header that pulled it never reset it and every following
    token still reported stdio.c. This field is what lets the lexer mark the
    RETURN edge as well as the entry.
    bug-a-c-module-attribution-is-sticky-after-a-crtl-impl-pull }
  encl := CPEnclosingCModule;
  if (encl <> '') and (encl <> CPCurPath) then
    CPrepOutAppendStr('# ' + CPSmallIntStr(CPStmtLine) + ' "' + CPCurPath +
                      '" "' + encl + '"')
  else
    CPrepOutAppendStr('# ' + CPSmallIntStr(CPStmtLine) + ' "' + CPCurPath + '"');
  CPrepOutAppendCh(#10);
  CPMarkFile := CPCurFileId;
  CPMarkPath := CPCurPath;
  CPMarkLine := CPStmtLine;
  CPMarkOutLine := CPOutLine;
end;

procedure CPPragmaRestore(mi: Integer; const line: AnsiString; nameA, nameB: Integer);
var ni, cur: Integer;
begin
  if mi < 0 then
  begin
    cur := CPFindMacro(line, nameA, nameB);
    if cur >= 0 then CPMNameLen[cur] := -1;
    Exit;
  end;
  if CPMCount >= MAX_CPREP_MACROS then Error('too many C macros');
  ni := CPMCount; Inc(CPMCount);
  CPMNameOff[ni]    := CPStoreRange(line, nameA, nameB);
  CPMNameLen[ni]    := nameB - nameA + 1;
  { a restore re-registers mi's definition, so it carries mi's ORIGIN too }
  CPMFromCrtl[ni]   := CPMFromCrtl[mi];
  CPMHidden[ni]     := CPMHidden[mi];
  CPMOwner[ni]      := CPMOwner[mi];
  CPMGuarded[ni]    := CPMGuarded[mi];
  CPHashAddMacro(ni);
  CPMValueOff[ni]   := CPMValueOff[mi];
  CPMValueLen[ni]   := CPMValueLen[mi];
  CPMFunction[ni]   := CPMFunction[mi];
  CPMVariadic[ni]   := CPMVariadic[mi];
  CPMParamBase[ni]  := CPMParamBase[mi];
  CPMParamCount[ni] := CPMParamCount[mi];
end;

{ `#pragma push_macro("NAME")` / `pop_macro("NAME")` (GCC/MSVC). Other pragmas
  are ignored. Handled at directive level (before macro expansion), so a user
  macro also named push_macro/pop_macro — c-testsuite 00206 defines both — does
  not interfere. }
{ #pragma once. A file that says it is recorded by its path with `.`, `..`
  and repeated slashes folded, and a later #include that resolves to the same
  path is skipped. pxx had no #pragma once at all: a header guarded only by
  it (libxkbcommon's utils.h, reached through test.h and keymap.h) was
  spliced twice and its static inline functions defined twice. Symlinks are
  not resolved (gcc compares the files themselves); two spellings through a
  symlink still include twice. feature-c-pragma-once }
var
  CPOnceCount: Integer;
  CPOncePath: array of AnsiString;

function CPNormPath(const path: AnsiString): AnsiString;
var parts: array of AnsiString; n, i, j: Integer; seg: AnsiString; abs: Boolean;
begin
  abs := (Length(path) > 0) and (path[1] = '/');
  n := 0;
  SetLength(parts, 0);
  i := 1;
  while i <= Length(path) + 1 do
  begin
    j := i;
    while (j <= Length(path)) and (path[j] <> '/') do Inc(j);
    seg := Copy(path, i, j - i);
    if (seg = '') or (seg = '.') then
    else if (seg = '..') and (n > 0) and (parts[n - 1] <> '..') then
      Dec(n)
    else if (seg = '..') and abs then
    else
    begin
      if n >= Length(parts) then SetLength(parts, n + 16);
      parts[n] := seg;
      Inc(n);
    end;
    i := j + 1;
  end;
  if abs then Result := '/' else Result := '';
  for i := 0 to n - 1 do
  begin
    if i > 0 then Result := Result + '/';
    Result := Result + parts[i];
  end;
end;

function CPOnceSeen(const path: AnsiString): Boolean;
var k: Integer; np: AnsiString;
begin
  Result := False;
  np := CPNormPath(path);
  for k := 0 to CPOnceCount - 1 do
    if CPOncePath[k] = np then begin Result := True; Exit; end;
end;

procedure CPOnceMark(const path: AnsiString);
begin
  if CPOnceSeen(path) then Exit;
  if CPOnceCount >= Length(CPOncePath) then SetLength(CPOncePath, CPOnceCount + 64);
  CPOncePath[CPOnceCount] := CPNormPath(path);
  Inc(CPOnceCount);
end;

procedure CPPragma(const line: AnsiString; p, last: Integer);
var a, b, nameA, nameB, mi, k, kk, packOp, packN: Integer; isPush, isPop: Boolean;
begin
  while (p <= last) and (line[p] in [' ', #9]) do Inc(p);
  a := p;
  while (p <= last) and CPIsIdentChar(line[p]) do Inc(p);
  b := p - 1;
  if CPRangeIsLiteral(line, a, b, 'once') then
  begin
    if (CPCurDepth >= 0) and (CPCurDepth <= MAX_CPREP_INCLUDES) then
      CPOnceMark(CPPathAtDepth[CPCurDepth]);
    Exit;
  end;
  isPush := CPRangeIsLiteral(line, a, b, 'push_macro');
  isPop  := CPRangeIsLiteral(line, a, b, 'pop_macro');
  { #pragma pack(N) / pack() / pack(push[,N]) / pack(pop): layout happens at
    PARSE time, so rewrite the directive into a `__PXX_PACK(op,n);` marker at
    this exact source position; the C parser maintains the pack stack and
    ParseCStructInto caps member alignment (bug-c-pragma-pack-ignored).
    op: 0 = set (n=0 -> default), 1 = push (n=0 -> keep current), 2 = pop. }
  if CPRangeIsLiteral(line, a, b, 'pack') then
  begin
    packOp := 0; packN := 0;
    while (p <= last) and (line[p] in [' ', #9]) do Inc(p);
    if (p <= last) and (line[p] = '(') then
    begin
      Inc(p);
      while (p <= last) and (line[p] in [' ', #9]) do Inc(p);
      { push/pop keyword only when the argument does not START with a digit —
        digits are identifier chars, so an ident scan would swallow a bare
        `pack(1)`'s number and leave n = 0. }
      if (p <= last) and not (line[p] in ['0'..'9']) then
      begin
        a := p;
        while (p <= last) and CPIsIdentChar(line[p]) do Inc(p);
        b := p - 1;
        if b >= a then
        begin
          if CPRangeIsLiteral(line, a, b, 'push') then packOp := 1
          else if CPRangeIsLiteral(line, a, b, 'pop') then packOp := 2;
        end;
      end;
      while (p <= last) and (line[p] in [' ', #9, ',']) do Inc(p);
      while (p <= last) and (line[p] in ['0'..'9']) do
      begin
        packN := packN * 10 + (Ord(line[p]) - Ord('0'));
        Inc(p);
      end;
    end;
    CPrepOutAppendStr(' __PXX_PACK(');
    CPrepOutAppendStr(CPSmallIntStr(packOp));
    CPrepOutAppendStr(',');
    CPrepOutAppendStr(CPSmallIntStr(packN));
    CPrepOutAppendStr('); ');
    Exit;
  end;
  if not (isPush or isPop) then Exit;
  while (p <= last) and (line[p] <> '"') do Inc(p);
  if p > last then Exit;
  Inc(p);                    { past opening quote }
  nameA := p;
  while (p <= last) and (line[p] <> '"') do Inc(p);
  nameB := p - 1;
  if nameB < nameA then Exit;
  if isPush then
  begin
    if CPPushCount > High(CPPushMi) then Error('C #pragma push_macro stack overflow');
    mi := CPFindMacro(line, nameA, nameB);
    CPPushNameOff[CPPushCount] := CPStoreRange(line, nameA, nameB);
    CPPushNameLen[CPPushCount] := nameB - nameA + 1;
    CPPushMi[CPPushCount]      := mi;
    Inc(CPPushCount);
  end
  else
  begin
    { pop the topmost stack entry for this name (per-name LIFO) }
    k := -1;
    for kk := CPPushCount - 1 downto 0 do
      if CPPoolEquals(CPPushNameOff[kk], CPPushNameLen[kk], line, nameA, nameB) then
      begin k := kk; Break; end;
    if k < 0 then Exit;      { pop without matching push — ignore }
    mi := CPPushMi[k];
    for kk := k to CPPushCount - 2 do
    begin
      CPPushNameOff[kk] := CPPushNameOff[kk + 1];
      CPPushNameLen[kk] := CPPushNameLen[kk + 1];
      CPPushMi[kk]      := CPPushMi[kk + 1];
    end;
    Dec(CPPushCount);
    CPPragmaRestore(mi, line, nameA, nameB);
  end;
end;

function CPActive: Boolean;
begin
  if CPCondCount = 0 then Result := True
  else Result := CPCondActive[CPCondCount - 1];
end;

procedure CPSkipExprSpace;
begin
  while (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] in [' ', #9, #1, #2]) do
    Inc(CPExprPos);
end;

function CPParsePoolNumber(mi: Integer): Int64;
var p, last: Integer; negative: Boolean;
begin
  Result := 0;
  p := CPMValueOff[mi];
  last := p + CPMValueLen[mi] - 1;
  while (p <= last) and (CPrepChars[p] in [' ', #9]) do Inc(p);
  negative := False;
  if (p <= last) and (CPrepChars[p] = '-') then
  begin
    negative := True;
    Inc(p);
  end;
  if (p < last) and (CPrepChars[p] = '0') and
     ((CPrepChars[p+1] = 'x') or (CPrepChars[p+1] = 'X')) then
  begin
    { hexadecimal macro value `#define M 0x...` }
    Inc(p); Inc(p);
    while (p <= last) and (CPrepChars[p] in ['0'..'9','a'..'f','A'..'F']) do
    begin
      if CPrepChars[p] in ['0'..'9'] then Result := (Result * 16) + Ord(CPrepChars[p]) - Ord('0')
      else if CPrepChars[p] in ['a'..'f'] then Result := (Result * 16) + Ord(CPrepChars[p]) - Ord('a') + 10
      else Result := (Result * 16) + Ord(CPrepChars[p]) - Ord('A') + 10;
      Inc(p);
    end;
  end
  else if (p < last) and (CPrepChars[p] = '0') and (CPrepChars[p+1] in ['0'..'7']) then
  begin
    { octal macro value }
    Inc(p);
    while (p <= last) and (CPrepChars[p] in ['0'..'7']) do
    begin
      Result := (Result * 8) + Ord(CPrepChars[p]) - Ord('0');
      Inc(p);
    end;
  end
  else
    while (p <= last) and (CPrepChars[p] in ['0'..'9']) do
    begin
      Result := (Result * 10) + Ord(CPrepChars[p]) - Ord('0');
      Inc(p);
    end;
  if negative then Result := -Result;
end;

{ Unsigned views of the 64-bit bit patterns the `#if` evaluator carries. C99
  6.10.1 evaluates a preprocessor expression in intmax_t/uintmax_t under the
  usual arithmetic conversions, so ONE unsigned operand makes the comparison,
  division and right shift unsigned -- and those are the only operators whose
  RESULT BITS differ by signedness; +, -, *, &, |, ^ and << are identical
  either way and are left alone.

  FOUND BY BUSYBOX, and the symptom points nowhere near signedness.
  include/platform.h asks `#if ULONG_MAX > 0xffffffff` to decide whether a
  64-bit byte swap can be a builtin. ULONG_MAX was correct at RUNTIME
  (18446744073709551615) and the preprocessor compared it as -1, took the
  32-bit arm, and emitted a call to bb_bswap_64 -- a function gcc never
  references, so it is not in the build at all and the link fails on an
  undefined symbol. }
function CPUGT(a, b: Int64): Boolean; begin CPUGT := QWord(a) >  QWord(b); end;
function CPUGE(a, b: Int64): Boolean; begin CPUGE := QWord(a) >= QWord(b); end;
function CPULT(a, b: Int64): Boolean; begin CPULT := QWord(a) <  QWord(b); end;
function CPULE(a, b: Int64): Boolean; begin CPULE := QWord(a) <= QWord(b); end;
function CPUDiv(a, b: Int64): Int64;  begin CPUDiv := Int64(QWord(a) div QWord(b)); end;
function CPUMod(a, b: Int64): Int64;  begin CPUMod := Int64(QWord(a) mod QWord(b)); end;

function CPExprOr: Int64; forward;
function CPExprCond: Int64; forward;   { `?:` level, above Or — see its body }
{ The include search itself, shared with `#include` — see its body, far below,
  for why `__has_include` must not get a search of its own. }
function CPCrtlHeaderAbs(const name: AnsiString): AnsiString; forward;
function CPSearchInclude(const nm, baseDir: AnsiString;
                         depth: Integer; probe, angled: Boolean): Boolean; forward;

{ Forward decls for the recursive macro expander, hoisted above CPExprAtom
  which calls them at #if-eval time. pascal26 sees these via whole-section
  forward-visibility regardless of position; FPC needs them before first use. }
procedure CPSetTempStrLength(level: Integer; len: Integer); forward;
procedure CPExpandObjectForLevel(mi, level: Integer); forward;
procedure CPExpandRangeForLevel(level: Integer; var dst: AnsiString); forward;
procedure CPExpandFunctionForLevel(mi: Integer; const src: AnsiString; argCount, level: Integer); forward;
procedure CPSetExpandedArgLength(level, len: Integer); forward;
procedure CPExpandRangeForArgLevel(level: Integer; const src: AnsiString; first, last: Integer); forward;
procedure CPAppendExpandedArgToDst(level: Integer; var dst: AnsiString); forward;

{ `__has_include(<name>)` / `__has_include("name")`, evaluated here in the `#if`
  expression rather than by macro expansion — which is what the C standard
  (C23 6.10.1) and both gcc and clang do, and it is not a stylistic choice: the
  operand `<endian.h>` is not a token sequence ordinary macro rules can survive
  (`<`, an identifier, `.`, an identifier, `>` — division and comparison,
  followed by a macro-expandable `endian`).

  The answer is produced by the SAME CPSearchInclude that `#include` runs. That
  matters more than it looks: `__has_include` does not mean "does this file
  exist on the system", it means "would my #include of this name find one", and
  pxx's search is not gcc's (no `<>`-vs-`""` split, a crtl anchor, a `-nostdinc`
  rule of its own). A probe with a search of its own would answer a question
  nobody asked and drift the moment either search changed.

  A MACRO operand, `__has_include(HDR)`, is handled too, and it is the standard's
  own rule rather than a bonus: when the operand does not already look like a
  header-name, it is macro-expanded FIRST and the result re-read as one. The two
  facts sit oddly together only until you see which way each points -- the
  operator must not be reached BY expansion (a `<a.h>` operand cannot survive
  ordinary macro rules), and its operand must be expanded WHEN it is not already
  a header-name. Same paragraph of C23 6.10.1. }
function CPHeaderNameIsAngled(const s: AnsiString): Boolean;
{ Which BRACKET a header-name operand used, for the one caller that has only the
  expanded text. Kept beside CPHeaderNameOf and reading the same leading
  character, because "what is the name" and "which search does it ask for" must
  answer about the same operand. }
var i, n: Integer;
begin
  Result := False;
  i := 1; n := Length(s);
  while (i <= n) and ((s[i] = ' ') or (s[i] = #9)) do Inc(i);
  Result := (i <= n) and (s[i] = '<');
end;

function CPHeaderNameOf(const s: AnsiString): AnsiString;
{ `<foo/bar.h>` or `"foo.h"` -> `foo/bar.h`; anything else -> ''.

  One reader for both the literal operand and the macro-expanded one, so the two
  cannot drift: a header-name that works spelled out is the same header-name when
  a macro produced it, and that identity is the whole content of the fix. An
  UNTERMINATED operand answers '' rather than everything-to-the-end -- a macro
  expanding to `<stdio.h` is not a header-name, and guessing one would turn a
  typo into a silent wrong include. }
var i, n: Integer; closer: Char;
begin
  Result := '';
  i := 1; n := Length(s);
  while (i <= n) and ((s[i] = ' ') or (s[i] = #9)) do Inc(i);
  if i > n then Exit;
  if s[i] = '<' then closer := '>'
  else if s[i] = '"' then closer := '"'
  else Exit;
  Inc(i);
  while (i <= n) and (s[i] <> closer) do
  begin
    AppendChar(Result, s[i]);
    Inc(i);
  end;
  if i > n then Result := '';   { no closer: not a header-name }
end;

function CPExprHasInclude: Int64;
var a, closer, opEnd: Integer; nm, savedPath, raw, expanded: AnsiString;
    hiAngled: Boolean;
begin
  Result := 0;
  CPSkipExprSpace;
  if (CPExprPos > CPExprEnd) or (CPExprText[CPExprPos] <> '(') then Exit;
  Inc(CPExprPos);
  CPSkipExprSpace;
  if CPExprPos > CPExprEnd then Exit;
  nm := '';
  hiAngled := False;
  if (CPExprText[CPExprPos] = '<') or (CPExprText[CPExprPos] = '"') then
  begin
    if CPExprText[CPExprPos] = '<' then
      begin closer := Ord('>'); hiAngled := True; end
    else closer := Ord('"');
    Inc(CPExprPos);
    a := CPExprPos;
    while (CPExprPos <= CPExprEnd) and (Ord(CPExprText[CPExprPos]) <> closer) do
      Inc(CPExprPos);
    while a < CPExprPos do
    begin
      AppendChar(nm, CPExprText[a]);
      Inc(a);
    end;
    if CPExprPos <= CPExprEnd then Inc(CPExprPos);   { the > or " }
  end
  else
  begin
    { Not a header-name yet, so it is a macro. Take the operand text up to the
      closing paren, expand it, and read the result as a header-name.

      Expanded at ARG level 0, which is free here by construction: the arg
      buffers are indexed by the expander's own recursion level, and that level
      is 1 or more for every call the normal path makes (CPExpandRangeForLevel
      passes level+1). Nothing else can be using slot 0 while an `#if` operand
      is being read.

      Anything that does not expand to a header-name still answers 0 -- no
      error, no loop -- which is the behaviour every non-macro nonsense operand
      had before, kept deliberately: `#if __has_include(x)` is a question, and
      the honest answer to a malformed one is "no". }
    a := CPExprPos;
    while (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] <> ')') do Inc(CPExprPos);
    opEnd := CPExprPos - 1;
    if opEnd >= a then
    begin
      SetLength(raw, 0);
      CPSetExpandedArgLength(0, 0);
      CPExpandRangeForArgLevel(0, CPExprText, a, opEnd);
      SetLength(expanded, 0);
      CPAppendExpandedArgToDst(0, expanded);
      nm := CPHeaderNameOf(expanded);
      { A macro operand carries its own form: `#define HDR <a.h>` asks the
        angled question, `"a.h"` the quoted one. Reading it off the expansion
        keeps the probe answering the same question the directive would ask,
        which is the whole reason the two share one search. }
      hiAngled := CPHeaderNameIsAngled(expanded);
    end;
  end;
  CPSkipExprSpace;
  if (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] = ')') then Inc(CPExprPos);
  if Length(nm) = 0 then Exit;
  { The probe loads into this depth's include slot — free at this point, since
    it is the slot our own #include directives load INTO, not the one holding
    the text we are reading. Above the slot table it cannot probe at all, and
    0 is then the honest answer rather than a read of an unwritten Result. }
  if (CPCurDepth < 0) or (CPCurDepth > 15) then Exit;
  savedPath := CPrepPath;
  if CPSearchInclude(nm, CPCurBaseDir, CPCurDepth, True, hiAngled) then Result := 1;
  CPrepPath := savedPath;
end;

{ gcc's `__has_builtin(name)` (gcc 10, clang): 1 when the compiler implements
  the builtin. Headers choose their code paths by asking: libstdc++'s
  std::__is_constant_evaluated() returns plain `false` when the answer is no,
  glibc and gnulib pick their overflow and bit helpers the same way. pxx had
  no __has_builtin at all, so `#ifdef __has_builtin` was false and
  `#if __has_builtin(x)` read 0 for every x, even __builtin_expect.

  The table is MEASURED, not read off the parser: each name is one that
  compiled AND linked in a call with no implicit declaration and no undefined
  __builtin_ symbol left (343 candidates: the census of what libstdc++ 15
  uses, every `'__builtin_...'` literal in compiler/, the overflow and bit
  families). __builtin_offsetof, __builtin_types_compatible_p and
  __builtin_va_start take a type or a variadic frame, which a probe call
  cannot give them, and gcc answers 1 for them; __builtin_va_list is a type
  and gcc answers 0. Answering yes to a builtin pxx then refuses would turn a
  header's probe into a compile error; answering no only takes the header's
  portable fallback, so a name is added here when a row shows it working.
  Keep it sorted. test/c_has_builtin.c calls every entry.
  feature-cpp17-libstdcxx-15-header-census }
const
  { C++ only: gcc's type-trait builtins the C++17 frontend EVALUATES
    (cxx_traits.inc value traits, cxx_template.inc CxtTypeTrait type
    traits), each one g++ 15's own __has_builtin answers 1 for. A yes
    sends libstdc++ down its _GLIBCXX_USE_BUILTIN_TRAIT path, so a name
    goes here only when the frontend computes it -- never one it would
    refuse. In C they are identifiers and the answer stays 0, as gcc's C
    compiler says.
    Searched as ' name ', so every entry has a space on each side. }
  CP_HAS_BUILTIN_CXX =
    ' __add_lvalue_reference __add_pointer __add_rvalue_reference __builtin_launder ' +
    ' __decay __has_virtual_destructor __is_abstract __is_aggregate ' +
    ' __is_array __is_assignable __is_base_of __is_bounded_array ' +
    ' __is_class __is_const __is_constructible __is_convertible ' +
    ' __is_empty __is_enum __is_final __is_function ' +
    ' __is_member_function_pointer __is_member_object_pointer ' +
    ' __is_member_pointer __is_nothrow_assignable ' +
    ' __is_nothrow_constructible __is_object __is_pod __is_pointer ' +
    ' __is_polymorphic __is_reference __is_same __is_same_as ' +
    ' __is_scoped_enum __is_standard_layout __is_trivial ' +
    ' __is_trivially_assignable __is_trivially_constructible ' +
    ' __is_trivially_copyable __is_unbounded_array __is_union ' +
    ' __is_volatile __remove_all_extents __remove_cv __remove_cvref ' +
    ' __remove_extent __remove_pointer __remove_reference ' +
    ' __underlying_type ';
  CP_HAS_BUILTIN_COUNT = 107;
  CPHasBuiltinNames: array[0..CP_HAS_BUILTIN_COUNT - 1] of AnsiString = (
    '__builtin_abort', '__builtin_abs', '__builtin_add_overflow',
    '__builtin_add_overflow_p', '__builtin_alloca', '__builtin_assume_aligned',
    '__builtin_bswap16', '__builtin_bswap32', '__builtin_bswap64',
    '__builtin_calloc', '__builtin_choose_expr', '__builtin_clz',
    '__builtin_clzl', '__builtin_clzll', '__builtin_complex', '__builtin_constant_p',
    '__builtin_ctz', '__builtin_ctzl', '__builtin_ctzll',
    '__builtin_dynamic_object_size', '__builtin_exit', '__builtin_expect',
    '__builtin_ffs', '__builtin_ffsl', '__builtin_ffsll',
    '__builtin_frame_address', '__builtin_free', '__builtin_ia32_pause',
    '__builtin_imaxabs', '__builtin_inf', '__builtin_isnan', '__builtin_labs',
    '__builtin_isinf', '__builtin_isfinite', '__builtin_isgreater', '__builtin_isgreaterequal',
    '__builtin_isless', '__builtin_islessequal', '__builtin_islessgreater', '__builtin_isunordered',
    '__builtin_signbit', '__builtin_signbitf', '__builtin_signbitl',
    '__builtin_inff', '__builtin_infl', '__builtin_huge_val', '__builtin_huge_valf', '__builtin_huge_vall',
    '__builtin_isinf_sign', '__builtin_isnormal', '__builtin_fpclassify',
    '__builtin_nan', '__builtin_nanf', '__builtin_nanl',
    '__builtin_llabs', '__builtin_malloc', '__builtin_memcmp',
    '__builtin_memcpy', '__builtin_memmove', '__builtin_memset',
    '__builtin_mul_overflow', '__builtin_mul_overflow_p',
    '__builtin_object_size', '__builtin_offsetof', '__builtin_parity',
    '__builtin_parityl', '__builtin_parityll', '__builtin_popcount',
    '__builtin_popcountl', '__builtin_popcountll', '__builtin_prefetch',
    '__builtin_return_address', '__builtin_sadd_overflow',
    '__builtin_saddl_overflow', '__builtin_saddll_overflow',
    '__builtin_smul_overflow', '__builtin_smull_overflow',
    '__builtin_smulll_overflow', '__builtin_ssub_overflow',
    '__builtin_ssubl_overflow', '__builtin_ssubll_overflow',
    '__builtin_strcat', '__builtin_strchr', '__builtin_strcmp',
    '__builtin_strcpy', '__builtin_strlen', '__builtin_strncmp',
    '__builtin_strncpy', '__builtin_strrchr', '__builtin_sub_overflow',
    '__builtin_sub_overflow_p', '__builtin_trap', '__builtin_types_compatible_p',
    '__builtin_uadd_overflow', '__builtin_uaddl_overflow',
    '__builtin_uaddll_overflow', '__builtin_umul_overflow',
    '__builtin_umull_overflow', '__builtin_umulll_overflow',
    '__builtin_unreachable', '__builtin_usub_overflow',
    '__builtin_usubl_overflow', '__builtin_usubll_overflow',
    '__builtin_va_arg', '__builtin_va_copy', '__builtin_va_end',
    '__builtin_va_start');

function CPExprHasBuiltin: Int64;
var depth, k: Integer; name: AnsiString;
begin
  Result := 0;
  CPSkipExprSpace;
  if (CPExprPos > CPExprEnd) or (CPExprText[CPExprPos] <> '(') then Exit;
  Inc(CPExprPos);
  depth := 1;
  name := '';
  while (CPExprPos <= CPExprEnd) and (depth > 0) do
  begin
    if CPExprText[CPExprPos] = '(' then Inc(depth)
    else if CPExprText[CPExprPos] = ')' then Dec(depth)
    else if CPExprText[CPExprPos] in ['a'..'z', 'A'..'Z', '0'..'9', '_'] then
      AppendChar(name, CPExprText[CPExprPos]);
    Inc(CPExprPos);
  end;
  for k := 0 to CP_HAS_BUILTIN_COUNT - 1 do
    if CPHasBuiltinNames[k] = name then begin Result := 1; Exit; end;
  if (Copy(name, 1, 10) = '__builtin_') and
     ((CLibBltProto(Copy(name, 11, Length(name))) <> '') or
      (CStaticBltBody(Copy(name, 11, Length(name))) <> '') or (name = '__builtin_trap') or
      ((not CSourceIsCxx) and ((name = '__builtin_LINE') or (name = '__builtin_FILE') or (name = '__builtin_FUNCTION'))) or
      (name = '__builtin_expect_with_probability') or (name = '__builtin_speculation_safe_value')) then
  begin
    Result := 1;
    Exit;
  end;
  if CSourceIsCxx and (name <> '') and (Pos(' ' + name + ' ', CP_HAS_BUILTIN_CXX) > 0) then
    Result := 1;
end;

{ g++'s `__has_feature(name)` / `__has_extension(name)` (gcc 14), C++ only:
  the names g++ 15 answers 1 for in C++17 (strict and GNU alike), cxx_rtti
  and cxx_exceptions as -frtti / -fexceptions are; __has_extension adds the
  asm goto ones. `__name__` is name. Undefined, `#ifdef __has_feature` was
  false and fmt's FMT_HAS_FEATURE (cxx_strong_enums) 0: format-test lost
  its strong_enum test (155 tests, g++ 156). C keeps neither. }
const CP_HAS_FEATURE_CXX =
  ' attribute_deprecated_with_message attribute_unavailable_with_message ' +
  'cxx_access_control_sfinae cxx_aggregate_nsdmi cxx_alias_templates ' +
  'cxx_alignas cxx_alignof cxx_attributes cxx_auto_type ' +
  'cxx_binary_literals cxx_constexpr cxx_contextual_conversions ' +
  'cxx_decltype cxx_decltype_auto cxx_decltype_incomplete_return_types ' +
  'cxx_default_function_template_args cxx_defaulted_functions ' +
  'cxx_delegating_constructors cxx_deleted_functions ' +
  'cxx_explicit_conversions cxx_generalized_initializers ' +
  'cxx_generic_lambdas cxx_implicit_moves cxx_inheriting_constructors ' +
  'cxx_init_captures cxx_inline_namespaces cxx_lambdas ' +
  'cxx_local_type_template_args cxx_noexcept cxx_nonstatic_member_init ' +
  'cxx_nullptr cxx_override_control cxx_range_for cxx_raw_string_literals ' +
  'cxx_reference_qualified_functions cxx_relaxed_constexpr ' +
  'cxx_return_type_deduction cxx_rvalue_references cxx_static_assert ' +
  'cxx_strong_enums cxx_thread_local cxx_trailing_return ' +
  'cxx_unicode_literals cxx_unrestricted_unions cxx_user_literals ' +
  'cxx_variable_templates cxx_variadic_templates enumerator_attributes ';

function CPExprHasFeature(ext: Boolean): Int64;
var depth: Integer; name: AnsiString;
begin
  Result := 0;
  CPSkipExprSpace;
  if (CPExprPos > CPExprEnd) or (CPExprText[CPExprPos] <> '(') then Exit;
  Inc(CPExprPos);
  depth := 1;
  name := '';
  while (CPExprPos <= CPExprEnd) and (depth > 0) do
  begin
    if CPExprText[CPExprPos] = '(' then Inc(depth)
    else if CPExprText[CPExprPos] = ')' then Dec(depth)
    else if CPExprText[CPExprPos] in ['a'..'z', 'A'..'Z', '0'..'9', '_'] then
      AppendChar(name, CPExprText[CPExprPos]);
    Inc(CPExprPos);
  end;
  if (Length(name) > 4) and (Copy(name, 1, 2) = '__') and (Copy(name, Length(name) - 1, 2) = '__') then
    name := Copy(name, 3, Length(name) - 4);
  if name = '' then Exit;
  if Pos(' ' + name + ' ', CP_HAS_FEATURE_CXX) > 0 then Result := 1
  else if (name = 'cxx_rtti') and not CxxNoRTTI then Result := 1
  else if (name = 'cxx_exceptions') and not CxxNoExceptions then Result := 1
  else if ext and ((name = 'gnu_asm_goto_with_outputs') or (name = 'gnu_asm_goto_with_outputs_full')) then
    Result := 1;
end;

{ C23 `__has_c_attribute(name)` / `(ns::name)` (6.10.1): what CLexSkipStdAttr
  will accept -- the standard attributes answer 202311 (gcc 15's value: the
  standard's, the year C23 was published, for each of them),
  the gnu:: ones it drops answer 1, anything else 0, and every name 0 outside
  -std=c23/gnu23, where `[[...]]` is not read at all. Answering yes to an
  attribute the lexer then refuses would turn a probe into an error.
  feature-c-std-c23 }
function CPExprHasCAttribute: Int64;
var depth: Integer; item, name: AnsiString; k: Integer;
begin
  Result := 0;
  CPSkipExprSpace;
  if (CPExprPos > CPExprEnd) or (CPExprText[CPExprPos] <> '(') then Exit;
  Inc(CPExprPos);
  depth := 1;
  item := '';
  while (CPExprPos <= CPExprEnd) and (depth > 0) do
  begin
    if CPExprText[CPExprPos] = '(' then Inc(depth)
    else if CPExprText[CPExprPos] = ')' then Dec(depth)
    else if CPExprText[CPExprPos] in ['a'..'z', 'A'..'Z', '0'..'9', '_', ':'] then
      AppendChar(item, CPExprText[CPExprPos]);
    Inc(CPExprPos);
  end;
  if not CStdC23 then Exit;
  k := Pos('::', item);
  if k > 0 then name := Copy(item, k + 2, Length(item)) else name := item;
  if (Length(name) > 4) and (Copy(name, 1, 2) = '__') and (Copy(name, Length(name) - 1, 2) = '__') then
    name := Copy(name, 3, Length(name) - 4);
  if k = 0 then
  begin
    if (name = 'deprecated') or (name = 'fallthrough') or (name = 'maybe_unused') or
       (name = 'nodiscard') or (name = 'noreturn') or (name = '_Noreturn') or
       (name = 'unsequenced') or (name = 'reproducible') then
      Result := 202311;
  end
  else if CStdAttrIgnorable(name) then
    Result := 1;
end;

function CPExprAtom: Int64;
{ Sets CPExprUnsigned for the value it produces. Signed is the default: an
  undefined identifier is 0, and `defined(X)` is an int. }
var a, b, mi, p, q, depth, argc, argBase, ai, hd: Integer;
    hc: Char;
    savedText, expanded: AnsiString; savedPos, savedEnd: Integer;
begin
  CPSkipExprSpace;
  Result := 0;
  CPExprUnsigned := False;          { signed unless this atom says otherwise }
  if CPExprPos > CPExprEnd then Exit;
  if CPExprText[CPExprPos] = '(' then
  begin
    Inc(CPExprPos);
    { The sub-expression sets CPExprUnsigned for its own value; a parenthesis
      does not change signedness, so nothing is reset after this returns. }
    Result := CPExprCond;   { a parenthesised sub-expression may be a ternary }
    CPSkipExprSpace;
    if (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] = ')') then Inc(CPExprPos);
    Exit;
  end;
  if CPExprText[CPExprPos] in ['0'..'9'] then
  begin
    if (CPExprText[CPExprPos] = '0') and (CPExprPos < CPExprEnd) and
       ((CPExprText[CPExprPos + 1] = 'x') or (CPExprText[CPExprPos + 1] = 'X')) then
    begin
      { hexadecimal `0x...` — decimal-only parsing here silently yielded 0, so
        `#if 0x7fff0000 > 0` (sqlite SQLITE_MAX_MMAP_SIZE) was FALSE and dropped
        the guarded struct fields while KEEPING the guarded code (offset-0 field
        access -> garbage). }
      Inc(CPExprPos); Inc(CPExprPos);              { skip 0x }
      while (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] in ['0'..'9','a'..'f','A'..'F']) do
      begin
        hc := CPExprText[CPExprPos];
        if hc in ['0'..'9'] then hd := Ord(hc) - Ord('0')
        else if hc in ['a'..'f'] then hd := Ord(hc) - Ord('a') + 10
        else hd := Ord(hc) - Ord('A') + 10;
        Result := (Result * 16) + hd;
        Inc(CPExprPos);
      end;
    end
    else if (CPExprText[CPExprPos] = '0') and (CPExprPos + 1 < CPExprEnd) and
            (CPExprText[CPExprPos + 1] in ['b','B']) and
            (CPExprText[CPExprPos + 2] in ['0','1']) then
    begin
      { binary `0b101` (GNU C, C23) -- bug-c-binary-integer-literals-are-not-lexed }
      Inc(CPExprPos); Inc(CPExprPos);              { skip 0b }
      while (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] in ['0','1']) do
      begin
        Result := (Result * 2) + Ord(CPExprText[CPExprPos]) - Ord('0');
        Inc(CPExprPos);
      end;
    end
    else if (CPExprText[CPExprPos] = '0') and (CPExprPos < CPExprEnd) and
            (CPExprText[CPExprPos + 1] in ['0'..'7']) then
    begin
      { octal `0NNN` (C 6.4.4.1) }
      Inc(CPExprPos);                              { skip leading 0 }
      while (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] in ['0'..'7']) do
      begin
        Result := (Result * 8) + Ord(CPExprText[CPExprPos]) - Ord('0');
        Inc(CPExprPos);
      end;
    end
    else
      while (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] in ['0'..'9']) do
      begin
        Result := (Result * 10) + Ord(CPExprText[CPExprPos]) - Ord('0');
        Inc(CPExprPos);
      end;
    while (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] in ['u','U','l','L']) do
    begin
      if CPExprText[CPExprPos] in ['u','U'] then CPExprUnsigned := True;
      Inc(CPExprPos);
    end;
    { A literal too large for intmax_t is unsigned in C whether or not it is
      suffixed, and after parsing a POSITIVE literal that shows up as the top
      bit being set. This is the arm ULONG_MAX (18446744073709551615) takes. }
    if Result < 0 then CPExprUnsigned := True;
    Exit;
  end;
  { A character constant: 'x', '\n', '\x41', and the prefixed forms L'x',
    u'x', U'x'. It is an int in #if (C 6.10.1p4), valued exactly as the lexer
    values it, by the same routine. }
  b := 0;
  if (CPExprText[CPExprPos] in ['L', 'u', 'U']) and (CPExprPos < CPExprEnd) and
     (CPExprText[CPExprPos + 1] = '''') then
  begin Inc(CPExprPos); b := 1; end;
  if CPExprText[CPExprPos] = '''' then
  begin
    Inc(CPExprPos);
    Result := CDecodeCharBody(CPExprText, CPExprPos, CPExprEnd);
    if (b = 0) and (Result > 127) and (Result < 256) and CPlainCharSigned then
      Result := Result - 256;
    if (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] = '''') then Inc(CPExprPos);
    Exit;
  end;
  if CPIsIdentStart(CPExprText[CPExprPos]) then
  begin
    a := CPExprPos;
    while (CPExprPos <= CPExprEnd) and CPIsIdentChar(CPExprText[CPExprPos]) do Inc(CPExprPos);
    b := CPExprPos - 1;
    if (b - a + 1 = 7) and
       (CPExprText[a] = 'd') and (CPExprText[a+1] = 'e') and
       (CPExprText[a+2] = 'f') and (CPExprText[a+3] = 'i') and
       (CPExprText[a+4] = 'n') and (CPExprText[a+5] = 'e') and
       (CPExprText[a+6] = 'd') then
    begin
      CPSkipExprSpace;
      depth := 0;   { 1 when this is `defined(X)`: only then is a `)` its own }
      if (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] = '(') then
      begin
        Inc(CPExprPos);
        depth := 1;
      end;
      CPSkipExprSpace;
      a := CPExprPos;
      while (CPExprPos <= CPExprEnd) and CPIsIdentChar(CPExprText[CPExprPos]) do Inc(CPExprPos);
      b := CPExprPos - 1;
      if CPMacroDefined(CPExprText, a, b) then Result := 1 else Result := 0;
      { `defined X` without parentheses must NOT take the `)` that follows: it
        closes the enclosing group. `(1 || defined X) && 0` lost its `)` and
        read as `(1 || defined X && 0)`, true -- gnulib's fcntl.h then
        included <io.h> (its `(... || defined GNULIB_POSIXCHECK) &&
        (defined _WIN32 ...)` test), 58 GRUB host-tool compiles. }
      if depth = 1 then
      begin
        CPSkipExprSpace;
        if (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] = ')') then Inc(CPExprPos);
      end;
    end
    { __LINE__ is synthesised during macro EXPANSION (CPExpandRange), a path the
      #if evaluator never takes — so here it read as an undefined identifier,
      i.e. 0, and `#if __LINE__ == N` was false for every N including the right
      one. Silent, like every wrong #if: it just takes the other branch.
      c-testsuite 00152. bug-cfront-line-directive-unimplemented }
    else if CPRangeIsLiteral(CPExprText, a, b, '__LINE__') then
      Result := CPCurLine
    else if CPRangeIsLiteral(CPExprText, a, b, '__COUNTER__') then
    begin
      Result := CPCounter;
      Inc(CPCounter);
    end
    else if CPRangeIsLiteral(CPExprText, a, b, '__INCLUDE_LEVEL__') then
      Result := CPCurDepth
    else if CPRangeIsLiteral(CPExprText, a, b, '__has_include') then
      Result := CPExprHasInclude
    else if CPRangeIsLiteral(CPExprText, a, b, '__has_c_attribute') then
      Result := CPExprHasCAttribute
    else if CPRangeIsLiteral(CPExprText, a, b, '__has_builtin') then
      Result := CPExprHasBuiltin
    else if CSourceIsCxx and CPRangeIsLiteral(CPExprText, a, b, '__has_feature') then
      Result := CPExprHasFeature(False)
    else if CSourceIsCxx and CPRangeIsLiteral(CPExprText, a, b, '__has_extension') then
      Result := CPExprHasFeature(True)
    { C23 6.10.1p11: in #if, `true` is 1 and `false` 0 (they are keywords,
      not the undefined identifiers that would read as 0). feature-c-std-c23 }
    else if CStdC23 and CPRangeIsLiteral(CPExprText, a, b, 'true') then
      Result := 1
    else if CStdC23 and CPRangeIsLiteral(CPExprText, a, b, 'false') then
      Result := 0
    else
    begin
      mi := CPFindMacro(CPExprText, a, b);
      if mi < 0 then
        Result := 0
      else if CPMFunction[mi] then
      begin
        q := CPExprPos;
        CPSkipExprSpace;
        q := CPExprPos;
        if (q <= CPExprEnd) and (CPExprText[q] = '(') then
        begin
          Inc(q);
          argc := 0;
          depth := 0;
          argBase := CPREP_ARGS_PER_LEVEL;
          { C99 6.10.3p4: `m()` on a macro that HAS parameters supplies ONE
            argument whose token sequence is EMPTY -- not zero arguments. Read
            as zero, the sole parameter stayed UNBOUND, so `#define pfx(r)
            base##r` expanded `pfx()` to the literal `baser`: a plausible
            identifier, no diagnostic, and the definition simply went missing.
            busybox's xatonum_template.c is written entirely in this idiom
            (`xatou()` -> `xatoull`), which is how five of its symbols were
            reported as "crtl does not define". }
          if ((q <= CPExprEnd) and (CPExprText[q] <> ')')) or
             (CPMParamCount[mi] > 0) then
          begin
            CPArgStart[argBase] := q;
            argc := 1;
          end;
          while (q <= CPExprEnd) and ((depth > 0) or (CPExprText[q] <> ')')) do
          begin
            if CPExprText[q] = '(' then Inc(depth)
            else if CPExprText[q] = ')' then Dec(depth)
            else if (CPExprText[q] = ',') and (depth = 0) then
            begin
              if argc >= CPREP_ARGS_PER_LEVEL then
                Error('C #if: macro call has more than '
                      + AIntToStr(CPREP_ARGS_PER_LEVEL) + ' arguments');
              CPArgEnd[argBase + argc - 1] := q - 1;
              CPArgStart[argBase + argc] := q + 1;
              Inc(argc);
            end;
            Inc(q);
          end;
          if argc > 0 then CPArgEnd[argBase + argc - 1] := q - 1;
          for ai := 0 to argc - 1 do
          begin
            while (CPArgStart[argBase + ai] <= CPArgEnd[argBase + ai]) and
                  (CPExprText[CPArgStart[argBase + ai]] in [' ', #9]) do
              Inc(CPArgStart[argBase + ai]);
            while (CPArgEnd[argBase + ai] >= CPArgStart[argBase + ai]) and
                  (CPExprText[CPArgEnd[argBase + ai]] in [' ', #9]) do
              Dec(CPArgEnd[argBase + ai]);
          end;
          if (q <= CPExprEnd) and (CPExprText[q] = ')') then Inc(q);
          CPExprPos := q;

          if CPExprDepth >= 64 then
            Result := 0
          else
          begin
            SetLength(expanded, 0);
            if CPActiveMacroCount > High(CPActiveMacros) then Error('C macro nesting too deep');
            CPActiveMacros[CPActiveMacroCount] := mi;
            Inc(CPActiveMacroCount);
            CPSetTempStrLength(0, 0);
            CPExpandFunctionForLevel(mi, CPExprText, argc, 0);
            CPExpandRangeForLevel(0, expanded);
            Dec(CPActiveMacroCount);

            savedText := CPExprText; savedPos := CPExprPos; savedEnd := CPExprEnd;
            CPExprText := expanded;
            CPExprPos := 1; CPExprEnd := Length(CPExprText);
            Inc(CPExprDepth);
            if CPExprEnd >= 1 then Result := CPExprOr else Result := 0;
            Dec(CPExprDepth);
            CPExprText := savedText; CPExprPos := savedPos; CPExprEnd := savedEnd;
          end;
        end
        else
          Result := 0;
      end
      else
      begin
        { Recursively EVALUATE the macro's body as a sub-expression, so a chained
          object macro (`T -> DEF -> LL -> 3`, the lua LUA_INT_TYPE/LUA_INTEGER
          pattern) and an arithmetic body both resolve — not just a literal number.
          Depth-guarded against self-referential `#define X X`. }
        if CPExprDepth >= 64 then
          Result := CPParsePoolNumber(mi)
        else
        begin
          savedText := CPExprText; savedPos := CPExprPos; savedEnd := CPExprEnd;
          CPExprText := '';
          for p := CPMValueOff[mi] to CPMValueOff[mi] + CPMValueLen[mi] - 1 do
            CPExprText := CPExprText + CPrepChars[p];
          CPExprPos := 1; CPExprEnd := Length(CPExprText);
          Inc(CPExprDepth);
          if CPExprEnd >= 1 then Result := CPExprOr else Result := 0;
          Dec(CPExprDepth);
          CPExprText := savedText; CPExprPos := savedPos; CPExprEnd := savedEnd;
        end;
      end;
    end;
  end;
end;

function CPExprUnary: Int64;
begin
  CPSkipExprSpace;
  if (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] = '!') and
     not ((CPExprPos < CPExprEnd) and (CPExprText[CPExprPos + 1] = '=')) then
  begin
    Inc(CPExprPos);
    if CPExprUnary() = 0 then Result := 1 else Result := 0;
    CPExprUnsigned := False;        { `!x` is an int, whatever x was }
  end
  else if (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] = '~') then
  begin
    Inc(CPExprPos);
    Result := not CPExprUnary();
  end
  else if (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] = '-') then
  begin
    Inc(CPExprPos);
    Result := -CPExprUnary();
  end
  else if (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] = '+') then
  begin
    Inc(CPExprPos);
    Result := CPExprUnary();
  end
  else
    Result := CPExprAtom;
end;

{ The C `#if` constant-expression grammar, high precedence (innermost) to low:
  unary -> * / % -> + - -> << >> -> < <= > >= -> == != -> & -> ^ -> | -> && -> ||.
  Each level parses the next-higher level then folds its own left-associative
  operators. Without the arithmetic/bitwise/shift levels, `defined(A)+defined(B)
  ==0` (sqlite's SQLITE_SYSTEM_MALLOC auto-select) and `FLAGS&MASK` / `1<<n`
  directives mis-evaluated — the trailing operators were silently dropped. }
function CPExprMul: Int64;
var v: Int64; op: Char; u: Boolean;
begin
  Result := CPExprUnary;
  u := CPExprUnsigned;
  CPSkipExprSpace;
  while (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] in ['*', '/', '%']) do
  begin
    op := CPExprText[CPExprPos];
    Inc(CPExprPos);
    v := CPExprUnary;
    u := u or CPExprUnsigned;       { one unsigned operand converts the other }
    if op = '*' then Result := Result * v          { same bits either way }
    else if op = '/' then
    begin
      if v = 0 then Result := 0
      else if u then Result := CPUDiv(Result, v)
      else Result := Result div v;
    end
    else
    begin
      if v = 0 then Result := 0
      else if u then Result := CPUMod(Result, v)
      else Result := Result mod v;
    end;
    CPSkipExprSpace;
  end;
  CPExprUnsigned := u;
end;

function CPExprAdd: Int64;
var v: Int64; op: Char; u: Boolean;
begin
  Result := CPExprMul;
  u := CPExprUnsigned;
  CPSkipExprSpace;
  { A leading-position `+`/`-` was handled by CPExprUnary; here both sides exist. }
  while (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] in ['+', '-']) do
  begin
    op := CPExprText[CPExprPos];
    Inc(CPExprPos);
    v := CPExprMul;
    u := u or CPExprUnsigned;
    { + and - produce the same BITS signed or unsigned; only the flag travels. }
    if op = '+' then Result := Result + v else Result := Result - v;
    CPSkipExprSpace;
  end;
  CPExprUnsigned := u;
end;

function CPExprShift: Int64;
var v: Int64; op: Char; u: Boolean;
begin
  Result := CPExprAdd;
  u := CPExprUnsigned;
  CPSkipExprSpace;
  while (CPExprPos < CPExprEnd) and
        (((CPExprText[CPExprPos] = '<') and (CPExprText[CPExprPos + 1] = '<')) or
         ((CPExprText[CPExprPos] = '>') and (CPExprText[CPExprPos + 1] = '>'))) do
  begin
    op := CPExprText[CPExprPos];
    Inc(CPExprPos); Inc(CPExprPos);
    v := CPExprAdd;
    { A shift takes its signedness from the LEFT operand only -- the right one
      is just a count and does not convert it. `shl` is the same bits either
      way. A signed `>>` of a negative value is implementation-defined in C
      and gcc defines it as arithmetic (sign-extending), as pxx's own codegen
      does; Pascal's `shr` is logical, so `#if (-8 >> 1) != -4` was true and
      libxkbcommon's state.c hit its `#error` (INT32_MIN >> 2).
      bug-c-if-right-shift-of-a-negative-value-is-logical }
    if op = '<' then Result := Result shl v
    else if u then Result := Int64(QWord(Result) shr v)
    else if Result < 0 then Result := not ((not Result) shr v)
    else Result := Result shr v;
    CPSkipExprSpace;
  end;
  CPExprUnsigned := u;
end;

function CPExprRel: Int64;
var right: Int64; op1, op2: Char; u: Boolean;
begin
  Result := CPExprShift;
  u := CPExprUnsigned;
  CPSkipExprSpace;
  { `<` / `<=` / `>` / `>=`, but a `<<`/`>>` belongs to the shift operand already
    consumed below us — guard against grabbing one half of it. }
  while (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] in ['<', '>']) do
  begin
    op1 := CPExprText[CPExprPos];
    op2 := #0;
    if CPExprPos < CPExprEnd then op2 := CPExprText[CPExprPos + 1];
    if op2 = op1 then Break;        { `<<` / `>>` — not relational }
    Inc(CPExprPos);
    if op2 = '=' then Inc(CPExprPos);
    right := CPExprShift;
    u := u or CPExprUnsigned;
    if (op1 = '<') and (op2 = '=') then begin if (u and CPULE(Result, right)) or ((not u) and (Result <= right)) then Result := 1 else Result := 0; end
    else if (op1 = '>') and (op2 = '=') then begin if (u and CPUGE(Result, right)) or ((not u) and (Result >= right)) then Result := 1 else Result := 0; end
    else if op1 = '<' then begin if (u and CPULT(Result, right)) or ((not u) and (Result < right)) then Result := 1 else Result := 0; end
    else begin if (u and CPUGT(Result, right)) or ((not u) and (Result > right)) then Result := 1 else Result := 0; end;
    { The comparison RESULT is an int, so the next level up compares signed
      again unless its own operand says otherwise. }
    u := False;
    CPExprUnsigned := False;
    CPSkipExprSpace;
  end;
  CPExprUnsigned := u;
end;

function CPExprEq: Int64;
var right: Int64; op1, op2: Char;
begin
  Result := CPExprRel;
  CPSkipExprSpace;
  while (CPExprPos < CPExprEnd) and
        ((CPExprText[CPExprPos] in ['=', '!']) and (CPExprText[CPExprPos + 1] = '=')) do
  begin
    op1 := CPExprText[CPExprPos];
    op2 := CPExprText[CPExprPos + 1];
    Inc(CPExprPos); Inc(CPExprPos);
    right := CPExprRel;
    { `==` and `!=` are the one comparison pair that does NOT need the flag:
      equality of the bit patterns is the same question signed or unsigned.
      The RESULT is an int, so clear it for whoever is above us. }
    if op1 = '=' then begin if Result = right then Result := 1 else Result := 0; end
    else begin if Result <> right then Result := 1 else Result := 0; end;
    CPExprUnsigned := False;
    CPSkipExprSpace;
  end;
end;

function CPExprBitAnd: Int64;
var v: Int64; u: Boolean;
begin
  Result := CPExprEq;
  u := CPExprUnsigned;
  CPSkipExprSpace;
  { single `&` only — `&&` belongs to the logical level above. }
  while (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] = '&') and
        not ((CPExprPos < CPExprEnd) and (CPExprText[CPExprPos + 1] = '&')) do
  begin
    Inc(CPExprPos);
    v := CPExprEq;
    u := u or CPExprUnsigned;
    Result := Result and v;
    CPSkipExprSpace;
  end;
  CPExprUnsigned := u;
end;

function CPExprBitXor: Int64;
var v: Int64; u: Boolean;
begin
  Result := CPExprBitAnd;
  u := CPExprUnsigned;
  CPSkipExprSpace;
  while (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] = '^') do
  begin
    Inc(CPExprPos);
    v := CPExprBitAnd;
    u := u or CPExprUnsigned;
    Result := Result xor v;
    CPSkipExprSpace;
  end;
  CPExprUnsigned := u;
end;

function CPExprBitOr: Int64;
var v: Int64; u: Boolean;
begin
  Result := CPExprBitXor;
  u := CPExprUnsigned;
  CPSkipExprSpace;
  { single `|` only — `||` belongs to the logical level above. }
  while (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] = '|') and
        not ((CPExprPos < CPExprEnd) and (CPExprText[CPExprPos + 1] = '|')) do
  begin
    Inc(CPExprPos);
    v := CPExprBitXor;
    u := u or CPExprUnsigned;
    Result := Result or v;
    CPSkipExprSpace;
  end;
  CPExprUnsigned := u;
end;

function CPExprAnd: Int64;
var v: Int64;
begin
  Result := CPExprBitOr;
  CPSkipExprSpace;
  while (CPExprPos < CPExprEnd) and (CPExprText[CPExprPos] = '&') and
        (CPExprText[CPExprPos + 1] = '&') do
  begin
    Inc(CPExprPos); Inc(CPExprPos);
    v := CPExprBitOr;
    { `&&`/`||` test against zero -- signedness cannot change that -- and yield
      an int. }
    if (Result <> 0) and (v <> 0) then Result := 1 else Result := 0;
    CPExprUnsigned := False;
    CPSkipExprSpace;
  end;
end;

function CPExprOr: Int64;
var v: Int64;
begin
  Result := CPExprAnd;
  CPSkipExprSpace;
  while (CPExprPos < CPExprEnd) and (CPExprText[CPExprPos] = '|') and
        (CPExprText[CPExprPos + 1] = '|') do
  begin
    Inc(CPExprPos); Inc(CPExprPos);
    v := CPExprAnd;
    if (Result <> 0) or (v <> 0) then Result := 1 else Result := 0;
    CPExprUnsigned := False;
    CPSkipExprSpace;
  end;
end;

{ `?:` — the one precedence level the #if evaluator never had. Without it the
  parse simply ABANDONED at the `?`, so the condition's own value became the
  whole expression's: `#if (1 ? 3 : 1) == 3` was true for every right-hand side
  and `#if (0 ? 1 : 3) == 3` was true for none. Silent, because a wrong #if just
  takes the other branch — it surfaced only once `#error` started firing
  (c-testsuite 00075, 00145).

  Both arms are evaluated, matching what `&&` and `||` already do here. C says
  the untaken arm is not evaluated, but an #if expression cannot have side
  effects, and the one trap that matters — division by zero, which is exactly
  what these tests guard the untaken arm with — is already benign above
  (`0/0` yields 0 rather than faulting). Right-associative, so
  `a ? b : c ? d : e` groups as `a ? b : (c ? d : e)`.

  The recursive calls need explicit `()`: inside a function's own body a bare
  parameterless function name is the RESULT VARIABLE (standard Pascal, and what
  FPC does), so `t := CPExprCond` silently read the result-so-far instead of
  recursing — it consumed no input and returned 0, and the only symptom was a
  bogus "expected ':'" pointing at a colon that was right there.
  bug-cfront-if-ternary-unimplemented }
function CPExprCond: Int64;
var t, f: Int64; ut: Boolean;
begin
  Result := CPExprOr;
  CPSkipExprSpace;
  if (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] = '?') then
  begin
    Inc(CPExprPos);
    t := CPExprCond();
    { The CONDITION's signedness is spent; the type of a `?:` comes from its two
      ARMS, both of which are converted to their common type -- so the answer is
      unsigned when EITHER arm is, regardless of which one was taken. Capturing
      the true arm's flag before evaluating the false one is the whole reason
      this needs a local. }
    ut := CPExprUnsigned;
    CPSkipExprSpace;
    if (CPExprPos <= CPExprEnd) and (CPExprText[CPExprPos] = ':') then
      Inc(CPExprPos)
    else
      { NAME THE EXPRESSION. This message used to say only that a ':' was
        missing, and `#if' lines are macro-EXPANDED before they get here, so
        neither the header nor the text was recoverable from it -- localising
        one cost a bisect over a 40-header include chain. The expanded text is
        the only identifying thing this function has; print it with a caret at
        the position that failed. }
      Error('C #if: expected '':'' in conditional expression, at offset ' +
            CPSmallIntStr(CPExprPos - 1) + ' of the EXPANDED condition: ' +
            Copy(CPExprText, 1, CPExprEnd));
    f := CPExprCond();
    CPExprUnsigned := ut or CPExprUnsigned;
    if Result <> 0 then Result := t else Result := f;
  end;
end;

function CPEvalExpr(const line: AnsiString; p, last: Integer): Boolean;
begin
  CPExprText := line;
  CPExprPos := p;
  CPExprEnd := last;
  CPExprDepth := 0;
  CPExprUnsigned := False;
  Result := CPExprCond <> 0;
end;

procedure CPExpandRange(const src: AnsiString; first, last, level: Integer;
  var dst: AnsiString); forward;

function CPMacroIsActive(mi: Integer): Boolean;
var i: Integer;
begin
  Result := False;
  if DebugTrace then
  begin
    write('Active macros (count=', CPActiveMacroCount, '): ');
    for i := 0 to CPActiveMacroCount - 1 do
      write(CPActiveMacros[i], ' ');
    writeln;
  end;
  for i := 0 to CPActiveMacroCount - 1 do
    if CPActiveMacros[i] = mi then
    begin
      Result := True;
      Exit;
    end;
end;

procedure CPExpandObject(mi, level: Integer; var dst: AnsiString);
var p, last: Integer;
begin
  if DebugTrace then writeln('C preprocessor: expand object #', mi, ' level=', level);
  p := CPMValueOff[mi];
  last := p + CPMValueLen[mi] - 1;
  while p <= last do
  begin
    AppendChar(dst, CPrepChars[p]);
    Inc(p);
  end;
end;

function CPParamIndex(mi, off, len: Integer): Integer;
var i, procIdx: Integer;
begin
  Result := -1;
  for i := 0 to CPMParamCount[mi] - 1 do
  begin
    procIdx := CPMParamBase[mi] + i;
    if CPPoolNameEquals(CPPNameOff[procIdx], CPPNameLen[procIdx], off, len) then
    begin
      Result := i;
      Exit;
    end;
  end;
end;

function CPRangeIsVaArgs(a, b: Integer): Boolean;
const VA = '__VA_ARGS__';
var i: Integer;
begin
  Result := (b - a + 1) = Length(VA);
  if not Result then Exit;
  for i := 1 to Length(VA) do
    if CPrepChars[a + i - 1] <> VA[i] then begin Result := False; Exit; end;
end;

function CPCharsAre(a: Integer; const w: AnsiString): Boolean;
{ CPrepChars[a..] spells w }
var i: Integer;
begin
  Result := a + Length(w) - 1 <= High(CPrepChars);
  if not Result then Exit;
  for i := 1 to Length(w) do
    if CPrepChars[a + i - 1] <> w[i] then begin Result := False; Exit; end;
end;

{ An expansion spliced into the output text must not glue onto the
  punctuator before it: `#define K -1` then `-K` is the two tokens `-` `-1`,
  but as text it read back as `--1`, a pre-decrement ("++/-- operand is not
  an lvalue"; systemd's `[-KEY_SPEC_THREAD_KEYRING] = ..` designators). Called
  with the output length from before the splice: when the characters either
  side of that junction are both punctuators that can combine, a space goes
  between them -- what gcc's avoid_paste does. Only the junction is checked;
  pasting that `##` asks for never comes through here. The separator is #2,
  not a space: gcc's separator is not white space to `#x` (XSTR(-K1) is
  "--1"), so stringification and `##` strip it as they strip the #1 paint
  marker, and the C lexer skips it like white space.
  bug-c-a-macro-expansion-pastes-onto-the-punctuator-before-it }
function CPPasteProne(c: Char): Boolean;
begin
  Result := c in ['+', '-', '&', '|', '<', '>', '=', '!', '*', '/', '%', '^', '#', ':', '.'];
end;

{ ...and the other end of the splice: the expansion's last character
  against the source character that follows it (`#define EQ =` then
  `z EQ= 5` is `=` `=`, not `==`). }
procedure CPAvoidPasteNext(var dst: AnsiString; next: Char);
begin
  if (Length(dst) > 0) and CPPasteProne(dst[Length(dst)]) and CPPasteProne(next) then
    AppendChar(dst, #2);
end;

procedure CPAvoidPasteAt(var dst: AnsiString; oldLen: Integer);
begin
  if (oldLen > 0) and (Length(dst) > oldLen) and
     CPPasteProne(dst[oldLen]) and CPPasteProne(dst[oldLen + 1]) then
    dst := Copy(dst, 1, oldLen) + #2 + Copy(dst, oldLen + 1, Length(dst) - oldLen);
end;

procedure CPExpandFunction(mi: Integer; const src: AnsiString;
  argCount, level: Integer; var dst: AnsiString);
var p, last, a, b, ai, argBase, argP, k, savedSlot, q, pasteAt: Integer;
    pasteNext: Boolean;   { previous body token was `##` — next operand is pasted }
    vaEmpty: Boolean;     { `, ## __VA_ARGS__` with no variadic arguments }
    vaSp, vaAny: Boolean; litQ: Char; { `#__VA_ARGS__`: white space seen since the last character }
    vaOptClose, vaDepth: Integer; { `__VA_OPT__(`: where its `)` is, to drop it }
    vaHas: Boolean;
    { An argument is pre-expanded ONCE per call in C (6.10.3.1), but this
      expands it again at each use of the parameter. That is the same text
      unless the expansion has a side effect: __COUNTER__. The expansion that
      consumed counter values is kept here and reused, so LinuxKPI's
      `__typeof(*p) *n = ...; n;` (n = rcu_check_<__COUNTER__>) names one
      variable. bug-c-a-macro-argument-with-counter-expands-once-per-use }
    ctrText: array of AnsiString;
    ctrHave: array of Boolean;
    ctrBefore: Integer;
begin
  SetLength(ctrText, argCount);
  SetLength(ctrHave, argCount);
  for k := 0 to argCount - 1 do ctrHave[k] := False;
  pasteNext := False;
  vaOptClose := -1;
  if DebugTrace then writeln('C preprocessor: expand function #', mi, ' level=', level);
  argBase := level * CPREP_ARGS_PER_LEVEL;
  p := CPMValueOff[mi];
  last := p + CPMValueLen[mi] - 1;
  while p <= last do
  begin
    { A string/char literal in the body is ONE token: copy it wholesale
      (honoring `\` escapes) so a parameter name that happens to appear inside
      — `n` in "a\n" for a macro with parameter n — is NOT substituted. }
    if ((CPrepChars[p] = '"') or (CPrepChars[p] = '''')) and
       not ((CPrepChars[p] = '''') and CPDigitSepInChars(p, CPMValueOff[mi], last)) then
    begin
      pasteNext := False;
      k := Ord(CPrepChars[p]);   { quote char }
      AppendChar(dst, CPrepChars[p]); Inc(p);
      while (p <= last) and (Ord(CPrepChars[p]) <> k) do
      begin
        if (CPrepChars[p] = '\') and (p < last) then
        begin AppendChar(dst, CPrepChars[p]); Inc(p); end;
        AppendChar(dst, CPrepChars[p]); Inc(p);
      end;
      if p <= last then begin AppendChar(dst, CPrepChars[p]); Inc(p); end;
      Continue;
    end;
    { `__VA_OPT__(content)` (C23 6.10.5.1; gcc reads it in every C mode):
      the content, its parameters substituted as anywhere else in the body,
      when the variadic arguments hold a token, and nothing when they are
      omitted or blank. Present: step past `__VA_OPT__(` and drop the
      matching `)` when the walk reaches it. Absent: skip the group. wlroots'
      wlr_log is `fmt, __FILE__, __LINE__ __VA_OPT__(,) __VA_ARGS__`, so a
      wrong answer either way is a stray or a missing comma.
      feature-c-std-c23 }
    if p = vaOptClose then
    begin
      vaOptClose := -1;
      Inc(p);
      Continue;
    end;
    if CPMVariadic[mi] and (CPrepChars[p] = '_') and (p + 9 <= last) and
       ((p = CPMValueOff[mi]) or not CPIsIdentChar(CPrepChars[p - 1])) and
       CPCharsAre(p, '__VA_OPT__') and
       ((p + 10 > last) or not CPIsIdentChar(CPrepChars[p + 10])) then
    begin
      q := p + 10;
      while (q <= last) and (CPrepChars[q] in [' ', #9]) do Inc(q);
      if (q > last) or (CPrepChars[q] <> '(') then
        Error('C preprocessor: __VA_OPT__ must be followed by (');
      k := q;
      vaDepth := 0;
      while k <= last do
      begin
        if CPrepChars[k] = '(' then Inc(vaDepth)
        else if CPrepChars[k] = ')' then
        begin
          Dec(vaDepth);
          if vaDepth = 0 then Break;
        end;
        Inc(k);
      end;
      if k > last then Error('C preprocessor: __VA_OPT__( without its )');
      vaHas := False;
      if argCount > CPMParamCount[mi] then
        for ai := CPArgStart[argBase + CPMParamCount[mi]] to CPArgEnd[argBase + argCount - 1] do
          if not (src[ai] in [' ', #9, #10, #13, #1, #2]) then begin vaHas := True; Break; end;
      if vaHas then
      begin
        vaOptClose := k;
        p := q + 1;
      end
      else
      begin
        p := k + 1;
        { the group was a placemarker: its neighbours must not glue (`+`
          and `+` stay two tokens), so a space goes between them -- unless
          either side already ends a token (a bracket, a comma, white space),
          where a space would only show in a stringized result as gcc's does not }
        if (Length(dst) > 0) and not (dst[Length(dst)] in [' ', #9, '(', '[', '{', ',']) and
           (p <= last) and not (CPrepChars[p] in [' ', #9, ')', ']', '}', ',', ';']) then
          AppendChar(dst, ' ');
      end;
      Continue;
    end;
    { Token-paste operator `a ## b`: drop the `##` (and whitespace around it) so the
      left operand's last token abuts the right operand's first token. The pasted
      result is re-scanned by the caller, so `DBL_ ## n` -> `DBL_MANT_DIG` then
      expands as an object macro (lua's l_mathlim). }
    if (CPrepChars[p] = '#') and (p < last) and (CPrepChars[p + 1] = '#') then
    begin
      while (Length(dst) > 0) and (dst[Length(dst)] in [' ', #9]) do
        SetLength(dst, Length(dst) - 1);
      p := p + 2;
      while (p <= last) and (CPrepChars[p] in [' ', #9]) do Inc(p);
      { GNU `, ## __VA_ARGS__`: when the variadic arguments are OMITTED OR
        EMPTY, the preceding comma is deleted. Not the C99 placemarker rule one
        block down -- that one keeps the tokens either side and only stops them
        gluing; this one removes a token that was already emitted, and nothing
        else in the expander walks backwards over `dst`.

        It is an extension, and it is not optional in practice: busybox's
        include/libbb.h:1354 is

            #define getopt32long(argv,optstring,longopts,...) \
                    getopt32(argv,optstring,##__VA_ARGS__)

        and `ls` and `mkdir` both call it with no trailing arguments, so
        without this the expansion is `getopt32(argv,"m:pv",)` and the parser
        stops at `expected C expression` -- pointing at the CALL SITE, several
        hundred lines from the macro, which is why this reads as a busybox
        oddity rather than a preprocessor gap until you reduce it.

        OMITTED and EMPTY are two different states here and both must count:
        `P("x")` gives argCount = the named count, while `P("x",)` gives one
        more argument whose text is empty. gcc deletes the comma for both. }
      if CPMVariadic[mi] and (p <= last) and CPIsIdentStart(CPrepChars[p]) then
      begin
        q := p;
        while (q <= last) and CPIsIdentChar(CPrepChars[q]) do Inc(q);
        if CPRangeIsVaArgs(p, q - 1) then
        begin
          vaEmpty := argCount <= CPMParamCount[mi];
          if not vaEmpty then
            vaEmpty := CPArgStart[argBase + CPMParamCount[mi]] >
                       CPArgEnd[argBase + argCount - 1];
          { The whitespace trim above already ran, so a comma is the last
            character of dst if it is there at all. }
          if vaEmpty and (Length(dst) > 0) and (dst[Length(dst)] = ',') then
            SetLength(dst, Length(dst) - 1);
        end;
      end;
      { Right operand is a parameter with an EMPTY argument (C99 placemarker):
        `a ## <empty>` yields just `a`, and the NEXT body token must stay a
        SEPARATE token — emit a space so `A ## B+` with B empty gives `+ +`,
        not `++` (00202). A following `##` re-trims the space, so paste
        chains like `a##b##c` with an empty middle stay glued. }
      if (p <= last) and CPIsIdentStart(CPrepChars[p]) then
      begin
        a := p;
        q := p;
        while (q <= last) and CPIsIdentChar(CPrepChars[q]) do Inc(q);
        ai := CPParamIndex(mi, a, q - a);
        if (ai >= 0) and (ai < argCount) and
           (CPArgStart[argBase + ai] > CPArgEnd[argBase + ai]) then
        begin
          AppendChar(dst, ' ');
          p := q;
        end;
      end;
      pasteNext := True;
      Continue;
    end;
    { Stringize `#param` -> a string literal of the parameter's RAW (unexpanded)
      argument text, e.g. lua's `#t` for a type name. Only fires when a parameter
      name follows; a bare `#` otherwise falls through as a normal char. }
    if CPrepChars[p] = '#' then
    begin
      q := p + 1;
      while (q <= last) and (CPrepChars[q] in [' ', #9]) do Inc(q);
      a := q;
      while (q <= last) and CPIsIdentChar(CPrepChars[q]) do Inc(q);
      b := q - 1;
      { `#__VA_ARGS__` (also what `#args` of a GNU named variadic becomes):
        the variadic arguments' text, commas included, with each run of
        white space one space (C 6.10.3.2). It was left as literal text, so
        `#__VA_ARGS__` swallowed the rest of the file into a string.
        bug-c-gnu-named-variadic-macro-parameter }
      if (b >= a) and CPMVariadic[mi] and CPRangeIsVaArgs(a, b) then
      begin
        AppendChar(dst, '"');
        if argCount > CPMParamCount[mi] then
        begin
          { as for one parameter below: white space in a literal stays, and
            a backslash is escaped only inside a string or character literal
            (C 6.10.3.2). Linux's __stringify(x...) of
            __FILL_RETURN_BUFFER(\reg,\nr) must give gas `\nr`, not `\\nr`.
            bug-c-stringize-escapes-a-backslash-outside-a-literal }
          vaSp := False; vaAny := False; litQ := #0;
          k := CPArgStart[argBase + CPMParamCount[mi]];
          while k <= CPArgEnd[argBase + argCount - 1] do
          begin
            if (src[k] = #1) or (src[k] = #2) then begin Inc(k); Continue; end;
            if (litQ = #0) and (src[k] in [' ', #9, #10, #13]) then begin vaSp := True; Inc(k); Continue; end;
            if vaSp and vaAny then AppendChar(dst, ' ');
            vaSp := False; vaAny := True;
            if litQ <> #0 then
            begin
              if (src[k] = '\') and (k < CPArgEnd[argBase + argCount - 1]) then
              begin
                AppendChar(dst, '\'); AppendChar(dst, '\');
                Inc(k);
                if (src[k] = '"') or (src[k] = '\') then AppendChar(dst, '\');
                AppendChar(dst, src[k]);
                Inc(k);
                Continue;
              end;
              if src[k] = litQ then litQ := #0;
            end
            else if ((src[k] = '"') or (src[k] = #39)) and not ((src[k] = #39) and CPDigitSepAt(src, k)) then litQ := src[k];
            if (src[k] = '"') or ((src[k] = '\') and (litQ <> #0)) then AppendChar(dst, '\');
            AppendChar(dst, src[k]);
            Inc(k);
          end;
        end;
        AppendChar(dst, '"');
        p := q;
        Continue;
      end;
      if b >= a then
      begin
        ai := CPParamIndex(mi, a, b - a + 1);
        if (ai >= 0) and (ai < argCount) then
        begin
          AppendChar(dst, '"');
          { each run of white space one space, none at either end (C
            6.10.3.2): gcc genmodes stringizes an ADJUST_FLOAT_FORMAT argument
            spread over tab-indented lines, and its tabs reached
            insn-modes.cc. Inside a string or character literal the text
            stays as written. }
          vaSp := False; vaAny := False; litQ := #0;
          k := CPArgStart[argBase + ai];
          while k <= CPArgEnd[argBase + ai] do
          begin
            if (src[k] = #1) or (src[k] = #2) then begin Inc(k); Continue; end;   { strip paint and no-paste markers }
            if (litQ = #0) and (src[k] in [' ', #9, #10, #13]) then begin vaSp := True; Inc(k); Continue; end;
            if vaSp and vaAny then AppendChar(dst, ' ');
            vaSp := False; vaAny := True;
            if litQ <> #0 then
            begin
              if (src[k] = '\') and (k < CPArgEnd[argBase + ai]) then
              begin
                AppendChar(dst, '\'); AppendChar(dst, '\');
                Inc(k);
                if (src[k] = '"') or (src[k] = '\') then AppendChar(dst, '\');
                AppendChar(dst, src[k]);
                Inc(k);
                Continue;
              end;
              if src[k] = litQ then litQ := #0;
            end
            else if ((src[k] = '"') or (src[k] = #39)) and not ((src[k] = #39) and CPDigitSepAt(src, k)) then litQ := src[k];
            { a backslash outside a literal is not escaped (C 6.10.3.2)
              bug-c-stringize-escapes-a-backslash-outside-a-literal }
            if (src[k] = '"') or ((src[k] = '\') and (litQ <> #0)) then AppendChar(dst, '\');
            AppendChar(dst, src[k]);
            Inc(k);
          end;
          AppendChar(dst, '"');
          p := q;
          Continue;
        end;
      end;
    end;
    if CPIsIdentStart(CPrepChars[p]) then
    begin
      a := p;
      while (p <= last) and CPIsIdentChar(CPrepChars[p]) do Inc(p);
      b := p - 1;
      if CPMVariadic[mi] and CPRangeIsVaArgs(a, b) then
      begin
        { __VA_ARGS__ -> the comma-joined tail arguments (indices
          namedCount..argCount-1), MACRO-EXPANDED, exactly as a named parameter
          is a few lines below. C99 6.10.3.1p1 makes no distinction between the
          two: every argument is fully expanded before substitution unless it is
          an operand of # or ##.

          It used to be copied RAW, with "the caller rescans and expands" as the
          reason -- and the rescan does expand it, EXCEPT where the substituted
          text lands inside an invocation of the macro's own name. There the
          rescan paints the name and copies the whole `name(args)' through
          verbatim, so the arguments are never looked at again. That is the
          shape of the C idiom for wrapping a function in a same-named macro:

              static BC_STATUS zbc_parse_stmt_allow_NLINE_before(const char *s);
              #define zbc_parse_stmt_allow_NLINE_before(...) \
                  (zbc_parse_stmt_allow_NLINE_before(__VA_ARGS__) COMMA_SUCCESS)

          busybox's miscutils/bc.c, which called it as
          `zbc_parse_stmt_allow_NLINE_before(STRING_if)' where STRING_if is
          `(bc_lex_kws[9].name8)'. STRING_if reached the parser unexpanded, and
          the diagnostic was "undeclared identifier passed as argument 1" --
          pointing at the call site, with nothing wrong there. The same file with
          a NAMED parameter compiled, and so did the same body with the call
          written `(name)(__VA_ARGS__)': two spellings of one construct, one of
          them broken.

          The blue-paint copy is a second defect and is left alone: with the
          argument already expanded here, the tokens it copies are final, and
          fixing it means expanding INSIDE a painted invocation, which is a
          change to the rescan rather than to substitution. }
        if argCount > CPMParamCount[mi] then
        begin
          { ## exemption, same look-ahead the named-parameter path does below.
            pasteNext is already True when a `##' preceded (the GNU
            `, ## __VA_ARGS__' branch above leaves it set), so this only has to
            catch __VA_ARGS__ as the LEFT operand of a following `##'. }
          if not pasteNext then
          begin
            q := p;
            while (q < last) and (CPrepChars[q] in [' ', #9]) do Inc(q);
            if (q < last) and (CPrepChars[q] = '#') and (CPrepChars[q + 1] = '#') then
              pasteNext := True;
          end;
          if pasteNext then
            for k := CPArgStart[argBase + CPMParamCount[mi]] to CPArgEnd[argBase + argCount - 1] do
              begin if (src[k] <> #1) and (src[k] <> #2) then AppendChar(dst, src[k]); end
          else
          begin
            CPSetExpandedArgLength(level, 0);
            { mi de-activated across the expansion, for the reason the named
              path states: a macro's arguments are expanded OUTSIDE its own
              replacement, so a nested call to the same macro in an argument
              must expand. }
            savedSlot := -1;
            for k := CPActiveMacroCount - 1 downto 0 do
              if CPActiveMacros[k] = mi then begin savedSlot := k; CPActiveMacros[k] := -1; Break; end;
            CPExpandRangeForArgLevel(level, src,
              CPArgStart[argBase + CPMParamCount[mi]],
              CPArgEnd[argBase + argCount - 1]);
            if savedSlot >= 0 then CPActiveMacros[savedSlot] := mi;
            pasteAt := Length(dst);
            CPAppendExpandedArgToDst(level, dst);
            CPAvoidPasteAt(dst, pasteAt);
          end;
        end;
        pasteNext := False;
        Continue;
      end;
      ai := CPParamIndex(mi, a, b - a + 1);
      { A parameter that is an operand of `##` (right: previous token was ##;
        left: the next body token is ##) substitutes its RAW argument — C99
        6.10.3.1 exempts ##/# operands from argument pre-expansion. Without
        this, `#define DEF(name) JS_ATOM_ ## name` + `DEF(true)` under
        stdbool's `#define true 1` pasted JS_ATOM_1 (quickjs atom enum). }
      if (ai >= 0) and (ai < argCount) and (not pasteNext) then
      begin
        q := p;
        while (q < last) and (CPrepChars[q] in [' ', #9]) do Inc(q);
        if (q < last) and (CPrepChars[q] = '#') and (CPrepChars[q + 1] = '#') then
          pasteNext := True;   { left operand of a following ## }
      end;
      if (ai >= 0) and (ai < argCount) and pasteNext then
      begin
        for k := CPArgStart[argBase + ai] to CPArgEnd[argBase + ai] do
          if (src[k] <> #1) and (src[k] <> #2) then AppendChar(dst, src[k]);   { raw, paint stripped }
        pasteNext := False;
        Continue;
      end;
      pasteNext := False;
      if (ai >= 0) and (ai < argCount) and ctrHave[ai] then
      begin
        pasteAt := Length(dst);
        dst := dst + ctrText[ai];
        CPAvoidPasteAt(dst, pasteAt);
      end
      else if (ai >= 0) and (ai < argCount) then
      begin
        ctrBefore := CPCounter;
        CPSetExpandedArgLength(level, 0);
        { Expand this argument with the CURRENT macro (mi) de-activated: per C, a
          macro's arguments are macro-expanded outside its own replacement, so a
          nested call to the SAME macro inside an argument (lua's `check_exp`
          inside `check_exp` via `gco2ccl`) must expand. Enclosing active macros
          stay active; nested arg macros push above, leaving mi's slot intact. }
        savedSlot := -1;
        for k := CPActiveMacroCount - 1 downto 0 do
          if CPActiveMacros[k] = mi then begin savedSlot := k; CPActiveMacros[k] := -1; Break; end;
        CPExpandRangeForArgLevel(level, src, CPArgStart[argBase + ai], CPArgEnd[argBase + ai]);
        if savedSlot >= 0 then CPActiveMacros[savedSlot] := mi;
        pasteAt := Length(dst);
        CPAppendExpandedArgToDst(level, dst);
        if CPCounter <> ctrBefore then
        begin
          ctrText[ai] := Copy(dst, pasteAt + 1, Length(dst) - pasteAt);
          ctrHave[ai] := True;
        end;
        CPAvoidPasteAt(dst, pasteAt);
      end
      else
      begin
        pasteNext := False;
        while a <= b do
        begin
          AppendChar(dst, CPrepChars[a]);
          Inc(a);
        end;
      end;
    end
    else
    begin
      if not (CPrepChars[p] in [' ', #9]) then pasteNext := False;
      AppendChar(dst, CPrepChars[p]);
      Inc(p);
    end;
  end;
end;

{ True iff s (after trimming trailing whitespace) ends in an identifier that
  names a FUNCTION macro; returns its index in mi. Used for the C99 6.10.3.4
  rescan where a macro's fully-expanded output ends in a function-like macro
  name and the call's '(...)' follows in the source, e.g. CAT(A,B)(x) or tcc's
  ELFW(ST_VISIBILITY)(sym->st_other). }
function CPStrTailFuncMacro(const s: AnsiString; var mi: Integer): Boolean;
var e, a: Integer;
begin
  Result := False;
  e := Length(s);
  while (e >= 1) and (s[e] in [' ', #9]) do Dec(e);
  if (e < 1) or (not CPIsIdentChar(s[e])) then Exit;
  a := e;
  while (a > 1) and CPIsIdentChar(s[a - 1]) do Dec(a);
  if not CPIsIdentStart(s[a]) then Exit;
  if (a > 1) and (s[a - 1] = #1) then Exit;   { blue-painted — not a callee }
  mi := CPFindMacro(s, a, e);
  if (mi >= 0) and CPMFunction[mi] then Result := True;
end;

{ src[start] must be '('. Returns the index just past the matching ')',
  honoring nesting and skipping string/char literals; 0 if unbalanced. }
function CPBalancedGroupEnd(const src: AnsiString; start, last: Integer): Integer;
var q, depth: Integer;
    quote: Char;
begin
  Result := 0;
  q := start;
  depth := 0;
  while q <= last do
  begin
    if ((src[q] = '"') or (src[q] = '''')) and not ((src[q] = '''') and CPDigitSepAt(src, q)) then
    begin
      quote := src[q];
      Inc(q);
      while (q <= last) and (src[q] <> quote) do
      begin
        if (src[q] = '\') and (q < last) then Inc(q);
        Inc(q);
      end;
      Inc(q);
    end
    else
    begin
      if src[q] = '(' then Inc(depth)
      else if src[q] = ')' then
      begin
        Dec(depth);
        if depth = 0 then
        begin
          Result := q + 1;
          Exit;
        end;
      end;
      Inc(q);
    end;
  end;
end;

{ __FILE__ through the -ffile-prefix-map / -fmacro-prefix-map list: an OLD
  that starts the path is replaced by its NEW. gcc's order: the -ffile- maps
  first, then the -fmacro- ones, each kind last-given first.
  feature-c-ffile-prefix-map }
function CPFileNameOf(const path: AnsiString): AnsiString;
var i: Integer;
begin
  i := Length(path);
  while (i > 0) and (path[i] <> '/') do Dec(i);
  CPFileNameOf := Copy(path, i + 1, Length(path) - i);
end;

{ __DATE__ as C writes it, `Jan  2 2027`, from PasBuildDate's 2027/01/02 }
function CPBuildDate: AnsiString;
var m: Integer; d: AnsiString;
begin
  m := (Ord(PasBuildDate[6]) - 48) * 10 + Ord(PasBuildDate[7]) - 48;
  d := Copy(PasBuildDate, 9, 2);
  if d[1] = '0' then d := ' ' + Copy(d, 2, 1);
  CPBuildDate := Copy('JanFebMarAprMayJunJulAugSepOctNovDec', m * 3 - 2, 3) + ' ' + d + ' ' + Copy(PasBuildDate, 1, 4);
end;

{ gcc's names for the limits of float, double and long double, the ones
  lib/crtl/include/float.h gives. They read as 0 before; in C++ the standard
  library's own predefines file has them.
  bug-c-predefined-limits-and-dates-were-zero }
procedure CPAddFloatPredefs;

  procedure One(const pfx, suf, maxv, minv, eps, denorm: AnsiString; mant, dig, minE, min10, maxE, max10, decDig: Integer);
  begin
    CPAddLiteral(pfx + 'MANT_DIG__', AIntToStr(mant));
    CPAddLiteral(pfx + 'DIG__', AIntToStr(dig));
    CPAddLiteral(pfx + 'MIN_EXP__', '(' + AIntToStr(minE) + ')');
    CPAddLiteral(pfx + 'MIN_10_EXP__', '(' + AIntToStr(min10) + ')');
    CPAddLiteral(pfx + 'MAX_EXP__', AIntToStr(maxE));
    CPAddLiteral(pfx + 'MAX_10_EXP__', AIntToStr(max10));
    CPAddLiteral(pfx + 'DECIMAL_DIG__', AIntToStr(decDig));
    CPAddLiteral(pfx + 'MAX__', maxv + suf);
    CPAddLiteral(pfx + 'NORM_MAX__', maxv + suf);
    CPAddLiteral(pfx + 'MIN__', minv + suf);
    CPAddLiteral(pfx + 'EPSILON__', eps + suf);
    CPAddLiteral(pfx + 'DENORM_MIN__', denorm + suf);
    CPAddLiteral(pfx + 'HAS_DENORM__', '1');
    CPAddLiteral(pfx + 'HAS_INFINITY__', '1');
    CPAddLiteral(pfx + 'HAS_QUIET_NAN__', '1');
  end;

begin
  One('__FLT_', 'F', '3.40282346638528859811704183484516925e+38', '1.17549435082228750796873653722224568e-38',
      '1.19209289550781250000000000000000000e-7', '1.40129846432481707092372958328991613e-45', 24, 6, -125, -37, 128, 38, 9);
  One('__DBL_', '', '1.79769313486231570814527423731704357e+308', '2.22507385850720138309023271733240406e-308',
      '2.22044604925031308084726333618164062e-16', '4.94065645841246544176568792868221372e-324', 53, 15, -1021, -307, 1024, 308, 17);
  if TargetArch = TARGET_X86_64 then
  begin
    One('__LDBL_', 'L', '1.18973149535723176502126385303097021e+4932', '3.36210314311209350626267781732175260e-4932',
        '1.08420217248550443400745280086994171e-19', '3.64519953188247460252840593361941982e-4951', 64, 18, -16381, -4931, 16384, 4932, 21);
    CPAddLiteral('__DECIMAL_DIG__', '21');
  end
  else
  begin
    { what a long double holds on the other targets, as in float.h }
    One('__LDBL_', 'L', '1.79769313486231570814527423731704357e+308', '2.22507385850720138309023271733240406e-308',
        '2.22044604925031308084726333618164062e-16', '4.94065645841246544176568792868221372e-324', 53, 15, -1021, -307, 1024, 308, 17);
    CPAddLiteral('__DECIMAL_DIG__', '17');
  end;
  CPAddLiteral('__FLT_RADIX__', '2');
  CPAddLiteral('__FLT_EVAL_METHOD__', '0');
  CPAddLiteral('__FINITE_MATH_ONLY__', '0');
end;

function CPMapPrefix(const path: AnsiString): AnsiString;
var k, pass: Integer;
begin
  Result := path;
  for pass := 0 to 1 do
    for k := CPrefixMapCount - 1 downto 0 do
      if (CPrefixMapIsFile[k] = (pass = 0)) and
         (Length(CPrefixMapOld[k]) <= Length(path)) and
         (Copy(path, 1, Length(CPrefixMapOld[k])) = CPrefixMapOld[k]) then
      begin
        Result := CPrefixMapNew[k] + Copy(path, Length(CPrefixMapOld[k]) + 1, Length(path));
        Exit;
      end;
end;

function CPRangeIsLit(const src: AnsiString; a, b: Integer; const lit: AnsiString): Boolean;
{ Does src[a..b] spell exactly `lit`? For the small, fixed set of dynamic
  predefines (__LINE__/__FILE__) that must be re-evaluated at every use
  rather than looked up once in the macro table like an ordinary #define. }
var i: Integer;
begin
  Result := False;
  if b - a + 1 <> Length(lit) then Exit;
  for i := 1 to Length(lit) do
    if src[a + i - 1] <> lit[i] then Exit;
  Result := True;
end;

procedure CPJoinReset;
begin
  CPJoinOff[0] := 1;
  CPJoinLn[0] := CPCurLine;
  CPJoinCount := 1;
end;

{ the physical lines spliced into the text CPReadLine just returned, placed
  at base + its offsets in CPrepLine; that text's last line is CPCurLine }
procedure CPJoinAddSplices(base: Integer);
var i: Integer;
begin
  for i := 0 to CPSplCount - 1 do
    if CPJoinCount <= High(CPJoinOff) then
    begin
      CPJoinOff[CPJoinCount] := base + CPSplOff[i];
      CPJoinLn[CPJoinCount] := CPCurLine - CPSplCount + i + 1;
      Inc(CPJoinCount);
    end;
end;

{ a fresh map for the line CPReadLine just returned: it STARTED before its
  splices }
procedure CPJoinResetRead;
begin
  CPJoinOff[0] := 1;
  CPJoinLn[0] := CPCurLine - CPSplCount;
  CPJoinCount := 1;
  CPJoinAddSplices(0);
end;

{ CPrepLine := CPrepLine + ' ' + cont, remembering that cont ENDS on
  CPCurLine and started CPSplCount lines before }
procedure CPJoinAppend(const cont: AnsiString);
var base: Integer;
begin
  base := Length(CPrepLine) + 1;
  if CPJoinCount <= High(CPJoinOff) then
  begin
    CPJoinOff[CPJoinCount] := base + 1;
    CPJoinLn[CPJoinCount] := CPCurLine - CPSplCount;
    Inc(CPJoinCount);
  end;
  CPJoinAddSplices(base);
  CPrepLine := CPrepLine + ' ' + cont;
end;

function CPJoinLineAt(pos: Integer): Integer;
var i: Integer;
begin
  Result := CPCurLine;
  if CPJoinCount = 0 then Exit;
  Result := CPJoinLn[0];
  for i := 1 to CPJoinCount - 1 do
    if CPJoinOff[i] <= pos then Result := CPJoinLn[i] else Exit;
end;

{ the top-level expansion of the collected line, with the line map on }
procedure CPExpandPrepLine;
begin
  CPLineMapOn := True;
  CPNextMapped := True;
  CPTokLine := CPJoinLineAt(1);
  CPExpandRange(CPrepLine, 1, Length(CPrepLine), 0, CPrepLineExp);
  CPLineMapOn := False;
end;

procedure CPExpandRange(const src: AnsiString; first, last, level: Integer;
  var dst: AnsiString);
var
  p, a, b, mi, q, depth, argc, argBase, ai: Integer;
  q2, grpEnd, tailMi, pasteAt: Integer;
  paintedOnly: Boolean;   { an active (painted) function-like name: resume after it }
  expanded, combined: AnsiString;
  quote: Char;
  quotedDone, dynMacroHit: Boolean;
  savedMapped: Boolean;
begin
  savedMapped := CPCurMapped;
  CPCurMapped := CPNextMapped;
  CPNextMapped := False;
  paintedOnly := False;
  if level > CP_MAX_EXPAND_LEVEL then Error('C macro nesting too deep');
  p := first;
  while p <= last do
  begin
    if ((src[p] = '"') or (src[p] = '''')) and not ((src[p] = '''') and CPDigitSepAt(src, p)) then
    begin
      quote := src[p];
      AppendChar(dst, src[p]);
      Inc(p);
      quotedDone := False;
      while (p <= last) and not quotedDone do
      begin
        AppendChar(dst, src[p]);
        if (src[p] = '\') and (p < last) then
        begin
          Inc(p);
          AppendChar(dst, src[p]);
        end
        else if src[p] = quote then
        begin
          Inc(p);
          quotedDone := True;
        end;
        if not quotedDone then Inc(p);
      end;
    end
    else if src[p] = #1 then
    begin
      { Blue-paint marker: the identifier that follows was produced by its own
        macro's expansion (C 6.10.3.4 non-replacement) — copy verbatim, never
        re-expand. Without this, `#define x s1->x` re-expands on every rescan
        of an enclosing macro's output (tcc's section shorthands gave
        `s1->s1->x`). The marker survives rescans; the C lexer skips it. }
      AppendChar(dst, src[p]);
      Inc(p);
      while (p <= last) and CPIsIdentChar(src[p]) do
      begin
        AppendChar(dst, src[p]);
        Inc(p);
      end;
    end
    else if CPIsIdentStart(src[p]) then
    begin
      a := p;
      if CPCurMapped then CPTokLine := CPJoinLineAt(a);
      while (p <= last) and CPIsIdentChar(src[p]) do Inc(p);
      b := p - 1;
      mi := CPFindMacro(src, a, b);
      { __LINE__/__FILE__ (C 6.10.8.1): dynamic predefines that must carry the
        CURRENT line/file at each point of use, not a fixed value looked up
        once — unlike every other predefine (__STDC__, __x86_64__, ...), which
        really are constant for the whole translation unit and so live as
        ordinary CPAddLiteral entries in CPreprocess. Neither was defined at
        all before this fix: an identifier the macro table has no entry for
        falls through to plain text below and the C parser reads it as an
        undefined identifier, silently treated as 0 / empty
        (bug-c-line-file-func-and-predefined-macros-missing). Checked only
        when no user #define/#undef shadows the name, same precedence a real
        macro table entry would have. }
      dynMacroHit := True;
      if (mi < 0) and CPRangeIsLit(src, a, b, '__LINE__') then
      begin
        if CPLineMapOn then dst := dst + AIntToStr(CPTokLine)
        else dst := dst + AIntToStr(CPCurLine);
      end
      else if (mi < 0) and CPRangeIsLit(src, a, b, '__FILE__') then
        dst := dst + '"' + CPMapPrefix(CPCurPath) + '"'
      { gcc's call forms of the two: `__builtin_LINE()`. In C++ they mean the
        caller's place in a default argument and stay for the front end }
      else if (mi < 0) and (not CSourceIsCxx) and (p + 1 <= last) and (src[p] = '(') and (src[p + 1] = ')') and
              CPRangeIsLit(src, a, b, '__builtin_LINE') then
      begin
        if CPLineMapOn then dst := dst + AIntToStr(CPTokLine)
        else dst := dst + AIntToStr(CPCurLine);
        p := p + 2;
      end
      else if (mi < 0) and (not CSourceIsCxx) and (p + 1 <= last) and (src[p] = '(') and (src[p + 1] = ')') and
              CPRangeIsLit(src, a, b, '__builtin_FILE') then
      begin
        dst := dst + '"' + CPMapPrefix(CPCurPath) + '"';
        p := p + 2;
      end
      else if (mi < 0) and (not CSourceIsCxx) and (p + 1 <= last) and (src[p] = '(') and (src[p + 1] = ')') and
              CPRangeIsLit(src, a, b, '__builtin_FUNCTION') then
      begin
        dst := dst + '__func__';
        p := p + 2;
      end
      { gcc's __COUNTER__ and __INCLUDE_LEVEL__ (0 in the main file, 1 in what
        it includes or what -include names, ...): NetBSD's __CTASSERT made
        its struct names from __INCLUDE_LEVEL__ and __LINE__, and with the
        name left as text two asserts on one line number of two headers
        collided (the 2026-12-04 rump re-measure, 39 files). }
      else if (mi < 0) and CPRangeIsLit(src, a, b, '__COUNTER__') then
      begin
        dst := dst + AIntToStr(CPCounter);
        Inc(CPCounter);
      end
      else if (mi < 0) and CPRangeIsLit(src, a, b, '__INCLUDE_LEVEL__') then
        dst := dst + AIntToStr(CPCurDepth)
      else if (mi < 0) and CPRangeIsLit(src, a, b, '__BASE_FILE__') then
        dst := dst + '"' + CPMapPrefix(CPPathAtDepth[0]) + '"'
      else if (mi < 0) and CPRangeIsLit(src, a, b, '__FILE_NAME__') then
        dst := dst + '"' + CPFileNameOf(CPCurPath) + '"'
      { the build clock of Pascal's DATE macro: UTC, or SOURCE_DATE_EPOCH. Without a
        clock the name stays and is refused as undeclared }
      else if (mi < 0) and CPRangeIsLit(src, a, b, '__DATE__') and PasBuildClock(CPCurLine) then
        dst := dst + '"' + CPBuildDate + '"'
      else if (mi < 0) and CPRangeIsLit(src, a, b, '__TIME__') and PasBuildClock(CPCurLine) then
        dst := dst + '"' + PasBuildTime + '"'
      else
        dynMacroHit := False;
      if not dynMacroHit then
      begin
      if (mi < 0) then
        CPAppendRange(dst, src, a, b)
      else if not CPMFunction[mi] then
      begin
        if CPMacroIsActive(mi) then
        begin
          AppendChar(dst, #1);   { paint: never re-expand on later rescans }
          CPAppendRange(dst, src, a, b);
        end
        else
        begin
          if CPActiveMacroCount > High(CPActiveMacros) then Error('C macro nesting too deep');
          CPActiveMacros[CPActiveMacroCount] := mi;
          Inc(CPActiveMacroCount);
          
          CPSetTempStrLength(level, 0);
          CPExpandObjectForLevel(mi, level);
          expanded := '';
          CPExpandRangeForLevel(level, expanded);

          Dec(CPActiveMacroCount);
          { The same C99 6.10.3.4 rescan the function-macro arm does below: an
            object macro whose FULLY expanded output ends in a function-like
            macro name takes the '(...)' that follows in the source. This is
            what makes an alias chain work at any depth -- `#define B F`,
            `#define A B`, `A(x)` -> B -> F, then F(x) -- and also lua's
            `#define setsvalue2n setsvalue` and a body like `#define A B + F`.
            There used to be a special case that redirected only an object
            macro whose body was exactly a function-macro name, one level
            deep, so `A(x)` above reached the parser as `F (x)`: "call to
            undeclared function: F" (stb_ds.h's shlen -> stbds_shlen ->
            stbds_hmlen(t)). }
          q2 := p;
          while (q2 <= last) and (src[q2] in [' ', #9]) do Inc(q2);
          grpEnd := 0;
          if (q2 <= last) and (src[q2] = '(') and
             CPStrTailFuncMacro(expanded, tailMi) and
             (not CPMacroIsActive(tailMi)) then
            grpEnd := CPBalancedGroupEnd(src, q2, last);
          pasteAt := Length(dst);
          if grpEnd > 0 then
          begin
            combined := expanded + Copy(src, q2, grpEnd - q2);
            CPExpandRange(combined, 1, Length(combined), level + 1, dst);
            p := grpEnd;
          end
          else
            dst := dst + expanded;
          CPAvoidPasteAt(dst, pasteAt);
          if p <= last then CPAvoidPasteNext(dst, src[p]);
        end;
      end
      else
      begin
        q := p;
        while (q <= last) and (src[q] in [' ', #9]) do Inc(q);
        if (q > last) or (src[q] <> '(') then
          CPAppendRange(dst, src, a, b)
        else
        begin
          { the level arrays hold CP_MAX_EXPAND_LEVEL; a fixed 32 here was
            left behind when they grew, and nlohmann's
            NLOHMANN_DEFINE_TYPE_INTRUSIVE (NLOHMANN_JSON_PASTE64 calls
            PASTE63, ... one level each) stopped with "C macro recursion" }
          if level >= CP_MAX_EXPAND_LEVEL then Error('C macro nesting too deep');
          Inc(q);
          argc := 0;
          depth := 0;
          argBase := (level + 1) * CPREP_ARGS_PER_LEVEL;
          { C99 6.10.3p4: `m()` on a macro that HAS parameters supplies ONE
            argument whose token sequence is EMPTY -- not zero arguments. Read
            as zero, the sole parameter stayed UNBOUND, so `#define pfx(r)
            base##r` expanded `pfx()` to the literal `baser`: a plausible
            identifier, no diagnostic, and the definition simply went missing.
            busybox's xatonum_template.c is written entirely in this idiom
            (`xatou()` -> `xatoull`), which is how five of its symbols were
            reported as "crtl does not define". }
          if ((q <= last) and (src[q] <> ')')) or (CPMParamCount[mi] > 0) then
          begin
            CPArgStart[argBase] := q;
            argc := 1;
          end;
          while (q <= last) and ((depth > 0) or (src[q] <> ')')) do
          begin
            if ((src[q] = '"') or (src[q] = '''')) and not ((src[q] = '''') and CPDigitSepAt(src, q)) then
            begin
              { Skip string/char literals so a '(', ')', or ',' inside them does
                not corrupt argument matching, e.g. duk_push_literal(thr,
                "Symbol("). Honour backslash escapes. }
              quote := src[q];
              Inc(q);
              while (q <= last) and (src[q] <> quote) do
              begin
                if (src[q] = '\') and (q < last) then Inc(q);
                Inc(q);
              end;
            end
            else if src[q] = '(' then Inc(depth)
            else if src[q] = ')' then Dec(depth)
            else if (src[q] = ',') and (depth = 0) then
            begin
              { LOUD, not silent. At the old cap of 16 the comma simply stopped
                being a separator: the remaining arguments fused into the last
                one, the expansion came out malformed, and what surfaced was a
                stray-token error in an unrelated place -- or, on
                coreutils/factor.c's 20-argument macro called from inside
                another 20-argument macro, a compiler that never returned.
                bug-c-a-macro-call-with-more-than-16-arguments-is-silently-mis-expanded }
              if argc >= CPREP_ARGS_PER_LEVEL then
                Error('macro call has more than '
                      + AIntToStr(CPREP_ARGS_PER_LEVEL) + ' arguments');
              CPArgEnd[argBase + argc - 1] := q - 1;
              CPArgStart[argBase + argc] := q + 1;
              Inc(argc);
            end;
            Inc(q);
          end;
          if argc > 0 then CPArgEnd[argBase + argc - 1] := q - 1;
          { Trim leading/trailing whitespace of each argument (standard C), so a
            spaced call like `CAT(1, 7)` pastes `17`, not `1 7`. }
          for ai := 0 to argc - 1 do
          begin
            while (CPArgStart[argBase + ai] <= CPArgEnd[argBase + ai]) and
                  (src[CPArgStart[argBase + ai]] in [' ', #9]) do
              Inc(CPArgStart[argBase + ai]);
            while (CPArgEnd[argBase + ai] >= CPArgStart[argBase + ai]) and
                  (src[CPArgEnd[argBase + ai]] in [' ', #9]) do
              Dec(CPArgEnd[argBase + ai]);
          end;

          if CPMacroIsActive(mi) then
          begin
            { 6.10.3.4p2: only the NAME is painted. What follows is rescanned
              as usual, so a macro in the arguments still expands. Copying the
              arguments as-is left FreeBSD's self-referential
              `#define malloc(size, type, flags) ({ ... malloc(_size, type,
              (flags) &~ M_ZERO); ... })` with M_ZERO undeclared (1287 GPU-driver
              compiles). bug-cpp-a-self-referential-macro-call-leaves-its-arguments-unexpanded }
            AppendChar(dst, #1);
            CPAppendRange(dst, src, a, b);
            q := b + 1;
            paintedOnly := True;
          end
          else
          begin
            if CPActiveMacroCount > High(CPActiveMacros) then Error('C macro nesting too deep');
            CPActiveMacros[CPActiveMacroCount] := mi;
            Inc(CPActiveMacroCount);

            CPSetTempStrLength(level, 0);
            CPExpandFunctionForLevel(mi, src, argc, level);
            expanded := '';
            CPExpandRangeForLevel(level, expanded);

            Dec(CPActiveMacroCount);
            { C99 6.10.3.4 rescan across the expansion boundary: if the FULLY
              expanded output ends in a function-like macro name and the next
              source token is '(', the trailing '(...)' belongs to that macro —
              splice and re-expand (CAT(A,B)(x) -> AB(x) -> 42; tcc's ELFW).
              mi is popped above so the trailing rescan is not blue-painted by
              the macro that produced the name.

              tailMi <> mi is 6.10.3.4p2 pulling the other way: "if the name of
              the macro being replaced is found during this scan, it is not
              replaced". A macro whose expansion is its OWN name -- busybox's
              `#define xstrtou(rest) xstrtou##rest`, invoked as `xstrtou()` --
              must therefore NOT swallow the parameter list that follows it.
              Without this, `unsigned int xstrtou()(const char *n, int b)`
              spliced into `xstrtou(const char *n, int b)`, re-expanded, and
              came out as `unsigned int xstrtouconst char *n` -- the
              declaration silently destroyed. CAT(A,B)(x) is unaffected: the
              name AB came from PASTING, not from CAT itself. }
            q2 := q;
            if (q2 <= last) and (src[q2] = ')') then Inc(q2);
            while (q2 <= last) and (src[q2] in [' ', #9]) do Inc(q2);
            grpEnd := 0;
            if (q2 <= last) and (src[q2] = '(') and
               CPStrTailFuncMacro(expanded, tailMi) and
               (tailMi <> mi) and
               (not CPMacroIsActive(tailMi)) then
              grpEnd := CPBalancedGroupEnd(src, q2, last);
            pasteAt := Length(dst);
            if grpEnd > 0 then
            begin
              combined := expanded + Copy(src, q2, grpEnd - q2);
              CPExpandRange(combined, 1, Length(combined), level + 1, dst);
              q := grpEnd - 1; { at the group's ')'; consumed below }
            end
            else
              dst := dst + expanded;
            CPAvoidPasteAt(dst, pasteAt);
          end;
          
          if paintedOnly then
            paintedOnly := False   { resume right after the name }
          else if (q <= last) and (src[q] = ')') then Inc(q);
          p := q;
          if p <= last then CPAvoidPasteNext(dst, src[p]);
        end;
      end;
      end;   { if not dynMacroHit }
    end
    else
    begin
      AppendChar(dst, src[p]);
      Inc(p);
    end;
  end;
  CPCurMapped := savedMapped;
end;

{ The per-level scratch strings: one of each per expansion level, so a
  nested expansion never overwrites its caller's. They were 33 separate
  globals behind a `case level of` with no branch past 32: deeper, an
  argument expanded into nothing (gcc insn-extract.cc, seven XEXP around an
  XVECEXP, `u.fld[]`), and CPArgStart's per-level slots past level 17 were
  written out of bounds. bug-c-deep-macro-nesting-loses-arguments }
procedure CPCheckLevel(level: Integer);
begin
  if (level < 0) or (level > CP_MAX_EXPAND_LEVEL) then Error('C macro nesting too deep');
end;

procedure CPSetTempStrLength(level: Integer; len: Integer);
begin
  CPCheckLevel(level);
  SetLength(CPTempStrs[level], len);
end;

procedure CPExpandObjectForLevel(mi, level: Integer);
begin
  CPCheckLevel(level);
  CPExpandObject(mi, level + 1, CPTempStrs[level]);
end;

procedure CPExpandRangeForLevel(level: Integer; var dst: AnsiString);
begin
  CPCheckLevel(level);
  CPExpandRange(CPTempStrs[level], 1, Length(CPTempStrs[level]), level + 1, dst);
end;

procedure CPExpandFunctionForLevel(mi: Integer; const src: AnsiString; argCount, level: Integer);
begin
  CPCheckLevel(level);
  CPExpandFunction(mi, src, argCount, level + 1, CPTempStrs[level]);
end;

procedure CPSetExpandedArgLength(level, len: Integer);
begin
  CPCheckLevel(level);
  SetLength(CPExpandedArgs[level], len);
end;

procedure CPExpandRangeForArgLevel(level: Integer; const src: AnsiString; first, last: Integer);
var savedTok: Integer;
    mapArg: Boolean;
begin
  CPCheckLevel(level);
  { an argument read from CPrepLine: its tokens keep their own lines, and the
    body's __LINE__ goes back to the invocation's afterwards }
  mapArg := CPCurMapped;
  savedTok := CPTokLine;
  CPNextMapped := mapArg;
  CPExpandRange(src, first, last, level + 1, CPExpandedArgs[level]);
  CPNextMapped := False;
  if mapArg then CPTokLine := savedTok;
end;

procedure CPAppendExpandedArgToDst(level: Integer; var dst: AnsiString);
var argP: Integer;
begin
  CPCheckLevel(level);
  for argP := 1 to Length(CPExpandedArgs[level]) do AppendChar(dst, CPExpandedArgs[level][argP]);
end;

{ The logical line read so far is a directive: `#` first, after blanks. }
function CPLineIsDirective(const line: AnsiString): Boolean;
var i: Integer;
begin
  i := 1;
  while (i <= Length(line)) and ((line[i] = ' ') or (line[i] = #9)) do Inc(i);
  Result := (i <= Length(line)) and (line[i] = '#');
end;

{ CPReadLine swallowed a physical line; the text after it starts at line
  offset len + 1 }
procedure CPNoteSplice(len: Integer);
begin
  if CPSplCount <= High(CPSplOff) then
  begin
    CPSplOff[CPSplCount] := len + 1;
    Inc(CPSplCount);
  end;
end;

{ C++11 raw string literals: line ends in R, LR, uR, UR or u8R as a whole
  token, and a `"` comes next }
function CPRawPrefixEnds(const line: AnsiString): Boolean;
var n, b: Integer;
begin
  Result := False;
  n := Length(line);
  if (n = 0) or (line[n] <> 'R') then Exit;
  b := n - 1;
  if (b >= 2) and (line[b] = '8') and (line[b - 1] = 'u') then b := b - 2
  else if (b >= 1) and ((line[b] = 'L') or (line[b] = 'u') or (line[b] = 'U')) then b := b - 1;
  Result := (b < 1) or not ((line[b] in ['A'..'Z', 'a'..'z', '0'..'9', '_', '$']));
end;

{ pos is at the `"` of R"delim( ... )delim": the literal goes into line as an
  ordinary one, its prefix kept and R dropped, every byte that would need it
  escaped, so the rest of the preprocessor (comments, splices, macro names)
  and the lexer see a plain string. A raw newline becomes \n and counts as a
  swallowed physical line, which keeps the line numbers after it. }
procedure CPReadRawString(const src: AnsiString; var pos: Integer; var line: AnsiString);
var delim, term: AnsiString; p, q: Integer; c: Char;
begin
  SetLength(line, Length(line) - 1);   { the R }
  p := pos + 1;
  delim := '';
  while (p <= Length(src)) and (src[p] <> '(') and (Length(delim) < 16) do
  begin
    AppendChar(delim, src[p]);
    Inc(p);
  end;
  if (p > Length(src)) or (src[p] <> '(') then
  begin
    { not a raw string after all: the R and the quote stay as they were }
    AppendChar(line, 'R'); AppendChar(line, '"');
    Inc(pos);
    Exit;
  end;
  term := ')' + delim + '"';
  q := p + 1;
  AppendChar(line, '"');
  while (q <= Length(src)) and (Copy(src, q, Length(term)) <> term) do
  begin
    c := src[q];
    if c = #10 then
    begin
      AppendChar(line, '\'); AppendChar(line, 'n');
      Inc(CPCurLine);
      CPNoteSplice(Length(line));
    end
    else if (c = '"') or (c = '\') then
    begin
      AppendChar(line, '\'); AppendChar(line, c);
    end
    else if c = #13 then
    else AppendChar(line, c);
    Inc(q);
  end;
  AppendChar(line, '"');
  pos := q + Length(term);
end;

function CPathIsUserC(const path: AnsiString): Boolean;
{ One of the user's C files, as opposed to crtl or an installed header }
begin
  Result := (CPFindSub(path, 'lib/crtl/') = 0) and (CPFindSub(path, '<crtl-') = 0) and
            (Copy(path, 1, 13) <> '/usr/include/') and (Copy(path, 1, 9) <> '/usr/lib/');
end;

{ A line splice at src[pos]: a backslash and a newline, 2 characters, or a
  backslash and CR LF, 3 -- a file with DOS line endings, which gcc reads as
  LF in phase 1 (jq's vendored decNumber/decContext.h continues its macros
  that way, and the rest of the `#define` became stray tokens). 0 if none. }
function CPSpliceLen(const src: AnsiString; pos: Integer): Integer;
begin
  Result := 0;
  if (pos < 1) or (pos >= Length(src)) or (src[pos] <> '\') then Exit;
  if src[pos + 1] = #10 then Result := 2
  else if (src[pos + 1] = #13) and (pos + 1 < Length(src)) and (src[pos + 2] = #10) then Result := 3;
end;

procedure CPReadLine(const src: AnsiString; var pos: Integer;
  var inComment: Boolean; var line: AnsiString);
var inString, inChar, done: Boolean; c: Char; wln, wk: Integer;
begin
  SetLength(line, 0);
  CPSplCount := 0;
  inString := False;
  inChar := False;
  done := False;
  while (pos <= Length(src)) and not done do
  begin
    c := src[pos];
    if inComment then
    begin
      if (c = '*') and (pos < Length(src)) and (src[pos + 1] = '/') then
      begin
        inComment := False;
        Inc(pos); Inc(pos);
        AppendChar(line, ' ');
      end
      else if (c = '/') and (pos < Length(src)) and (src[pos + 1] = '*') then
      begin
        { -Wcomment (gcc/clang): a `/*` inside a block comment is a likely
          mistake — C comments do not nest, so it is ignored. Warn at the
          physical line (counted up to here; only on the rare hit). }
        wln := 1;
        for wk := 1 to pos - 1 do if src[wk] = #10 then Inc(wln);
        writeln('pascal26:', wln, ': warning: "/*" within comment');
        Inc(pos); Inc(pos);
      end
      else if CPSpliceLen(src, pos) > 0 then
      begin
        if CPSpliceLen(src, pos) = 3 then Inc(pos);
        { Phase-2 line splicing (`\`<newline>) happens BEFORE comment
          recognition, so a backslash-continued line inside a block comment
          still joins the logical line — as it does in every line of a
          multi-line block comment within a `#define` body (duktape's refzero
          macros). Splice without ending the line. }
        Inc(pos); Inc(pos);
        Inc(CPCurLine);   { -g: a PHYSICAL line vanished into this logical one }
        CPNoteSplice(Length(line));
      end
      else if (c = #10) and CPLineIsDirective(line) then
      begin
        { A comment is ONE space (phase 3) and directives end only at the
          next newline AFTER it, so a block comment that spans lines inside
          a `#define`, with no backslashes, keeps the directive going: what
          follows the `*/` is still the body (libxkbcommon's keymap.h,
          xkb_keys_foreach). Ordinary lines still end here, which keeps their
          line numbers. bug-c-a-multi-line-comment-ends-a-define-early }
        Inc(pos);
        Inc(CPCurLine);
        CPNoteSplice(Length(line));
      end
      else
      begin
        if c = #10 then done := True;
        Inc(pos);
      end;
    end
    else if (not inString) and (not inChar) and (c = '/') and
            (pos < Length(src)) and (src[pos + 1] = '*') then
    begin
      inComment := True;
      Inc(pos); Inc(pos);
      AppendChar(line, ' ');
    end
    else if CPSpliceLen(src, pos) > 0 then
    begin
      if CPSpliceLen(src, pos) = 3 then Inc(pos);
      { PHASE 2 DELETES THE BACKSLASH-NEWLINE, and phase 3 forms tokens only
        afterwards: `ma\<newline>in` is `main`, `__LI\<newline>NE__` is
        `__LINE__`, and a string or character constant continues on the next
        line. This branch used to append a space and only ran outside a
        string, so the identifier split in two (`near: ma >>> in`) and a
        spliced string kept a raw newline. A directive's continuation needs no
        space of its own: gcc joins `#define X a\<newline>b` to `ab` too.
        bug-c-backslash-newline-inside-a-token-splits-it }
      Inc(pos); Inc(pos);
      Inc(CPCurLine);     { -g: ditto — see the in-comment splice above }
      CPNoteSplice(Length(line));
    end
    else if (not inString) and (not inChar) and (c = '/') and
            (pos < Length(src)) and (src[pos + 1] = '/') and
            CStdC89 and CGccStrictAnsi and CPathIsUserC(CPCurPath) then
    begin
      { strict C90 has no // comment: one `/`, and the next may open a block
        comment. The space keeps the lexer from joining two. }
      AppendChar(line, '/'); AppendChar(line, ' ');
      Inc(pos);
    end
    else if (not inString) and (not inChar) and (c = '/') and
            (pos < Length(src)) and (src[pos + 1] = '/') then
    begin
      { a `//` comment ends at a newline that phase 2 left standing: a
        backslash-newline continues it onto the next line (gcc -Wcomment's
        "multi-line comment") }
      while (pos <= Length(src)) and (src[pos] <> #10) do
      begin
        if CPSpliceLen(src, pos) > 0 then
        begin
          if CPSpliceLen(src, pos) = 3 then Inc(pos);
          Inc(pos);
          Inc(CPCurLine);
          CPNoteSplice(Length(line));
        end;
        Inc(pos);
      end;
      done := True;
      if pos <= Length(src) then Inc(pos);
    end
    else if c = #10 then
    begin
      Inc(pos);
      done := True;
    end
    else if (c = '"') and not inString and not inChar and (Cxx17 or Cxx17Ast) and
            CPRawPrefixEnds(line) then
      CPReadRawString(src, pos, line)
    else
    begin
      AppendChar(line, c);
      if (c = '"') and not inChar then inString := not inString
      else if (c = '''') and not inString and (inChar or (pos >= Length(src)) or
              not CPDigitSepAfter(line, Length(line) - 1, src[pos + 1])) then inChar := not inChar;
      if (c = '\') and (inString or inChar) and (pos < Length(src)) then
      begin
        Inc(pos);
        AppendChar(line, src[pos]);
      end;
      Inc(pos);
    end;
  end;
end;

procedure CPProcessText(const src, baseDir: AnsiString; depth: Integer); forward;

{ One line each, because the buffer is `CPrepInclude[depth]`.

  These three were `case depth of 0..15` ladders over sixteen separate globals,
  and the ladders are the whole story of the bug that preceded this.
  `CPIncludeLength` fell off the end of its case with `Result` never assigned,
  and the include search read that: non-zero meant "found, empty content" and the
  17th nested header vanished with no diagnostic (measured — `LEVEL16` came back
  0 where gcc says 16); zero would have meant not-found for a header that exists.
  Which one you got was not a property of the program.

  Neither is reachable now, and not because a guard was added — because there is
  nothing left to disagree. One array, one bound, three expressions.
  `normalise-dont-special-case.md`: a dispatch written out N times is a defect
  that stays hidden exactly as long as the copies happen to agree. }
procedure CPLoadInclude(depth: Integer);
var fd, n: Integer; one: array[0..0] of Byte;
begin
  LoadInput(CPrepPath, CPrepInclude[depth]);
  { AN EMPTY HEADER IS A HEADER. Every caller tests "found" as a non-empty
    slot, so a 0-byte file read as "not found": FreeBSD's LinuxKPI ships its
    placeholder headers (compat/linuxkpi/dummy/include/linux/kgdb.h and some
    forty more) as empty files, and drm-kmod's DRM core failed on them. When
    the load is empty, ask whether the file opens and reads 0 bytes (a
    directory opens too, but its read fails: EISDIR); if so the slot holds one
    newline, which means the same thing to the preprocessor.
    bug-cpp-an-empty-include-file-is-reported-not-found }
  if Length(CPrepInclude[depth]) = 0 then
  begin
    fd := sysopen(CPrepPath, 0);
    if fd >= 0 then
    begin
      n := sysread(fd, one, 1);
      sysclose(fd);
      if n = 0 then CPrepInclude[depth] := #10;
    end;
  end;
end;

function CPIncludeLength(depth: Integer): Integer;
begin
  Result := Length(CPrepInclude[depth]);
end;

procedure CPProcessInclude(depth: Integer; const baseDir: AnsiString);
begin
  { -g: the file just loaded is processed one level down; record its path there
    so CPProcessText can name it in a line marker. CPrepPath holds whatever the
    include search finally resolved to. }
  CPPathAtDepth[depth + 1] := CPrepPath;   { array is sized to the limit; depth+1 cannot exceed it }
  CPProcessText(CPrepInclude[depth], baseDir, depth + 1);
end;

{ Register a `-I` C include search root. Normalised to a trailing '/'. }
procedure AddCIncludeDir(const dir: AnsiString);
var s: AnsiString; j: Integer;
begin
  if CIncludeDirCount >= MAX_C_INCLUDE_DIRS then Error('too many -I include directories');
  s := '';
  for j := 1 to Length(dir) do AppendChar(s, dir[j]);
  if (Length(s) > 0) and (s[Length(s)] <> '/') then AppendChar(s, '/');
  CIncludeDirs[CIncludeDirCount] := s;
  Inc(CIncludeDirCount);
end;

{ Register a `-include <file>` forced include. Order is preserved: gcc
  preprocesses them in command-line order, before the primary source. }
procedure AddCmdInclude(const path: AnsiString);
begin
  if CCmdIncludeCount >= MAX_C_CMD_INCLUDES then Error('too many -include files');
  CCmdIncludeFile[CCmdIncludeCount] := path;
  Inc(CCmdIncludeCount);
end;

{ ---- the host system `<>` fallback search list ----------------------------

  Tier 4, below `-I` roots and below pxx's own crtl headers: the host's own
  headers, searched only for a NATIVE build and only without -nostdinc.

  Built once into a table so the `#include` fallback is one loop instead of the
  sixteen copy-pasted blocks it used to be, and so the list is a DATA structure
  a config file can extend (feature-dynamic-include-paths-config).

  The GTK/GLib family is here because pxx's PCL binds GTK2 directly; those roots
  are ordinary system library headers with no pxx-shipped twin. The multiarch
  triple stays spelled out, which is honest rather than tidy: the whole block is
  already gated on TARGET_X86_64, so a wrong triple cannot be reached. }
procedure AddCSysIncludeDir(const d: AnsiString);
begin
  if Length(d) = 0 then Exit;
  if CSysIncludeCount >= MAX_C_SYS_INCLUDE_DIRS then Exit;
  CSysIncludeDirs[CSysIncludeCount] := d;
  Inc(CSysIncludeCount);
end;

{ …and the two entries that must NOT be literals. gcc's and clang's own
  freestanding headers (stddef.h, stdarg.h, the __builtin shims) live under a
  VERSION directory, and the version was written into the source as `13` and
  `18`. Both were already stale on the box this was found on — gcc is 15 there,
  so `/usr/lib/gcc/x86_64-linux-gnu/13/include` did not exist and that entry had
  been searching nothing for however long. A hardcoded version number is a
  fallback that expires silently.

  So: scan the parent and take whatever versions are actually installed. Every
  one of them, not the newest — these are freestanding headers, near-identical
  across versions, and picking a winner would need a version COMPARE (string
  compare puts "9" after "15") for no gain. Names are copied out of DirEntNames
  before the nested scan, because PxxListDir writes one global buffer. }
procedure AddCSysVersionedIncludeDirs(const parent, tail: AnsiString);
var i: Integer;
begin
  PxxListDir(parent);
  if DirEntTruncated then Exit;
  for i := 0 to DirEntCount - 1 do
  begin
    if DirEntNames[i] = '.' then Continue;
    if DirEntNames[i] = '..' then Continue;
    AddCSysIncludeDir(parent + DirEntNames[i] + tail);
  end;
end;

procedure BuildCSysIncludeDirs;
var i, n: Integer;
    llvm: array[0..15] of AnsiString;
begin
  if CSysIncludeBuilt then Exit;
  CSysIncludeBuilt := True;
  CSysIncludeCount := 0;
  { entry 0 is the bare system root, and the warning above is keyed on that }
  AddCSysIncludeDir('/usr/include/');
  { GTK 3 is what a bare <gtk/gtk.h> means -- decide-which-gtk-a-bare-gtk-gtk-h-means,
    ruled 2026-08-31. Everything in the tree already targets it (lib/pcl/gtk3.pas,
    gtk3widgets.pas, gtk3gl.pas all bind libgtk-3.so.0); GTK 2 was the anomaly.
    The include list is flat and global, so whichever gtk root comes first decides
    the version for EVERY C consumer at once -- which is why this is one line and
    not a per-unit search path.
    THE ROOT AND THE SONAME COME FROM ONE VARIABLE. CGtkIncludeRoot here and
    CGtkStem in pasparser_proc.inc both read CGtkVersion, so they cannot
    disagree -- GTK 3 headers against a GTK 2 library is exactly what doing half
    this change produces, and it is the hazard the decision ticket names.
    --gtk=2|3|4 selects; 3 is the default.
    feature-a-gtk-version-selection-at-the-header-and-soname-layer }
  AddCSysIncludeDir(CGtkIncludeRoot);
  { GTK 2 ALONE needs a second, ARCH-SPECIFIC root: its gdkconfig.h lives in
    /usr/lib/<triplet>/gtk-2.0/include/, while GTK 3 and 4 keep theirs inside
    /usr/include/gtk-N.0/gdk/. So this is not a line that moves with the version
    -- it exists only for the 2 arm, which is why the default path adds one root
    and not two.
    The triplet is spelled literally, and that is a KNOWN pre-existing wart
    shared with its neighbours below (glib's arch root, /usr/include/<triplet>/,
    the gcc include dirs) rather than something this feature introduces: it is
    wrong on every non-x86-64 host for all of them at once, so it is one job
    across the block and not a special case here. Recorded rather than silently
    reintroduced -- the GTK 3 default reaches no literal triplet at all. }
  if CGtkVersion = 2 then
    AddCSysIncludeDir('/usr/lib/x86_64-linux-gnu/gtk-2.0/include/');
  AddCSysIncludeDir('/usr/include/glib-2.0/');
  AddCSysIncludeDir('/usr/lib/x86_64-linux-gnu/glib-2.0/include/');
  AddCSysIncludeDir('/usr/include/pango-1.0/');
  AddCSysIncludeDir('/usr/include/cairo/');
  AddCSysIncludeDir('/usr/include/gdk-pixbuf-2.0/');
  AddCSysIncludeDir('/usr/include/atk-1.0/');
  AddCSysIncludeDir('/usr/include/x86_64-linux-gnu/');
  AddCSysIncludeDir('/usr/include/harfbuzz/');
  AddCSysIncludeDir('/usr/include/freetype2/');
  AddCSysIncludeDir('/usr/include/pixman-1/');
  AddCSysIncludeDir('/usr/include/fontconfig/');
  { …and the versioned compiler-internal roots, discovered rather than guessed }
  AddCSysVersionedIncludeDirs('/usr/lib/gcc/x86_64-linux-gnu/', '/include/');
  PxxListDir('/usr/lib/');
  n := 0;
  if not DirEntTruncated then
    for i := 0 to DirEntCount - 1 do
      if (Length(DirEntNames[i]) > 5) and (Copy(DirEntNames[i], 1, 5) = 'llvm-') and
         (n < 16) then
      begin
        llvm[n] := DirEntNames[i];
        Inc(n);
      end;
  for i := 0 to n - 1 do
    AddCSysVersionedIncludeDirs('/usr/lib/' + llvm[i] + '/lib/clang/', '/include/');
end;

{ Auto-register pxx's own C headers (lib/crtl/include) as a default `<>` search
  root, like a real C compiler searching its own freestanding/hosted headers.
  Anchored to the compiler binary (ExeDir = <root>/compiler/) so it resolves
  regardless of CWD; falls back CWD-relative when ExeDir is empty (bare name).
  These map <stdarg.h> etc to pxx's __builtin_va_* helpers — without them the
  /usr/include fallback grabs host headers with the wrong ABI. Appended AFTER
  user -I roots (registered at option-parse time), so -I still wins. Suppressed
  by -nostdinc. }
{ Is this `-I` root one of the host's STANDARD system include directories:
  /usr/include, /usr/local/include, or a multiarch /usr/include/<triple>? Those
  hold the host libc's own sys/ and bits/ headers. }
function CIsStdSystemRoot(const s: AnsiString): Boolean;
var rest: AnsiString; j: Integer;
begin
  Result := (s = '/usr/include/') or (s = '/usr/local/include/');
  if Result then Exit;
  if (Length(s) <= 13) or (Copy(s, 1, 13) <> '/usr/include/') then Exit;
  rest := Copy(s, 14, Length(s) - 13);          { '<one segment>/' or deeper }
  for j := 1 to Length(rest) - 1 do
    if rest[j] = '/' then Exit;                  { deeper than one segment }
  Result := Pos('-linux-', rest) > 0;
end;

{ A `-I` naming a standard system directory is IGNORED, as gcc ignores it ("If
  a standard system include directory ... is also specified with -I, the -I
  option is ignored"). Only on a native build, where the host fallback below
  crtl still searches it. A -I root is searched BEFORE pxx's crtl headers, so
  honouring it put the host libc's sys/types.h ahead of crtl's, and the two
  sets of typedefs collided ("conflicting types for typedef '__pid_t'",
  "... 'int64_t'"). `pkg-config --cflags gtk+-3.0` emits
  -I/usr/include/x86_64-linux-gnu on some distros (Ubuntu 24.04: borg) and not
  on others (plexus), so seven lib/pcl units failed on one box only. }
procedure DropStdSystemIncludeRoots;
var i, n: Integer;
begin
  if TargetArch <> TARGET_X86_64 then Exit;
  n := 0;
  for i := 0 to CIncludeDirCount - 1 do
    if not CIsStdSystemRoot(CIncludeDirs[i]) then
    begin
      CIncludeDirs[n] := CIncludeDirs[i];
      Inc(n);
    end;
  CIncludeDirCount := n;
end;

{ gcc's `-idirafter DIR`: a root searched after every -I root AND after the
  compiler's own headers, so a tree like FreeBSD's sys/ can supply a header
  nobody else has (x86/pci/pci_early_quirks.h) without its sys/types.h
  shadowing the C library's. Rainyday's drivers/gpu host/istolen.c is built
  this way. pxx's own headers are crtl/include, so the roots go right after
  those, still above the host /usr/include fallback (tier 4). Appended once.
  feature-c-idirafter }
procedure AddAfterCIncludeDirs;
var k: Integer;
begin
  if CAfterIncAdded then Exit;
  CAfterIncAdded := True;
  for k := 0 to CAfterIncCount - 1 do
    AddCIncludeDir(CAfterIncDirs[k]);
end;

procedure AddDefaultCIncludeDirs;
var d, hdir: AnsiString; ci: Integer;
begin
  { the environment form of --no-host-include, so it reaches every pxx a
    build runs (make's, a recipe's nested scripts) without editing them }
  if PxxGetEnv('PXX_NO_HOST_INCLUDE') = '1' then NoHostInc := True;
  if NoStdInc then
  begin
    AddAfterCIncludeDirs;
    Exit;
  end;
  { Idempotent: a C source pulled as a UNIT calls this too (the main program may
    be Pascal or NilPy, in which case nothing registered these yet), and it may
    be pulled many times over one compile. }
  if DefaultCIncludeDirsAdded then Exit;
  DefaultCIncludeDirsAdded := True;
  DropStdSystemIncludeRoots;
  { Tier 3: pxx.cfg `incpath` lines — below any user -I (registered already, at
    option-parse time) and above the defaults below. }
  PxxCfgLoad;
  for ci := 0 to PxxCfgIncCount - 1 do
    AddCIncludeDir(PxxCfgIncPaths[ci]);
  { Tier 2: PXX_HOME, the same explicit install root ResolveToolchainDirs and
    AddDefaultPasUnitDirs honour, and with the same all-or-nothing rule — an
    override that is half-applied is the one nobody can read. pxx.cfg's `home`
    is the same switch one tier down. }
  hdir := PxxGetEnv('PXX_HOME');
  if Length(hdir) = 0 then hdir := PxxCfgHome;   { tier 3, same all-or-nothing }
  if Length(hdir) > 0 then
  begin
    if hdir[Length(hdir)] <> '/' then hdir := hdir + '/';
    ConcatThree(hdir, 'lib/crtl/include/', '', d);
    AddCIncludeDir(d);
    AddAfterCIncludeDirs;
    Exit;
  end;
  { ExeDir-anchored (installed/normal: ExeDir = <root>/compiler/) ... }
  if ExeDir <> '' then
  begin
    ConcatThree(ExeDir, '../lib/crtl/include/', '', d);
    AddCIncludeDir(d);
    { ... and the STABLE/PINNED layout everyone actually runs:
      <root>/stable_linux_amd64/<variant>/pxx, one directory deeper than the
      in-place `compiler/pascal26` this procedure's ExeDir comment describes.
      `../lib/crtl/include/` from there resolves to
      `<root>/stable_linux_amd64/lib/crtl/include/`, which does not exist, so
      the anchor silently missed for the ONE binary users invoke and fell
      through all the way to a bare CWD-relative check below — which only
      matches when run from the repo root. Any OTHER cwd (a real user's own
      project directory) got pxx's own <stdarg.h>/<math.h>/... replaced by
      whatever /usr/include ships, with the wrong ABI, no error, sometimes not
      even a warning (bug-crtl-headers-lost-when-cwd-is-not-the-repo-root).
      Registering both anchors is harmless when only one resolves (AddCIncludeDir
      does not check existence — a miss here is just an unproductive search
      entry, same as the CWD-relative one below when run elsewhere). }
    ConcatThree(ExeDir, '../../lib/crtl/include/', '', d);
    AddCIncludeDir(d);
  end;
  { ... and CWD-relative (run from repo root), like the Pascal PAL dir auto-add.
    Both are appended after user -I, so -I still wins; harmless if absent. }
  AddCIncludeDir('lib/crtl/include/');
  AddAfterCIncludeDirs;
end;

{ Register a Pascal-unit (`uses`) search root (`-Fu`, also fed by `-I`).
  Normalised to a trailing '/'. Deduped so `-I` + `-Fu` of the same dir, or a
  repeated flag, do not bloat the list. }
{ AddPasUnitDir / AddPasIncDir used to live HERE. They are generic Pascal
  search-path helpers -- `-Fu` and `-Fi` -- and nothing about them belongs to
  the C preprocessor; they sat here only because the C include-path code needed
  a directory list first. Moved to lexer.inc so a compiler built without the C
  frontend still handles its own unit search path
  (refactor-a-search-path-helpers-live-in-the-c-preprocessor). AddCIncludeDir
  and AddDefaultCIncludeDirs stay: those really are the C include path. }


{ 1-based index of the first occurrence of `sub` in `s`, else 0. }
{ If `hdr` is a crtl include header (path contains `crtl/include/` and ends
  `.h`), build the sibling impl path `crtl/src/<name>.c` into `src` and return
  True. The auto-pull "link" target — see CrtlSrcPulled in defs.inc. }
function CPCrtlSrcOf(const hdr: AnsiString; var src: AnsiString): Boolean;
var idx, i, n: Integer;
begin
  Result := False;
  src := '';
  n := Length(hdr);
  if (n < 2) or (hdr[n] <> 'h') or (hdr[n-1] <> '.') then Exit;
  idx := CPFindSub(hdr, 'crtl/include/');
  if idx = 0 then Exit;
  { prefix up to (not including) 'crtl/include/' }
  for i := 1 to idx - 1 do AppendChar(src, hdr[i]);
  AppendString(src, 'crtl/src/');
  { the part after 'crtl/include/', with the trailing '.h' rewritten to '.c' }
  for i := idx + 13 to n - 1 do AppendChar(src, hdr[i]);   { 13 = Length('crtl/include/') }
  AppendChar(src, 'c');
  Result := True;
end;

{ Extract the crtl header module name (`math`, `sys/socket`, ...), without .h. }
function CPCrtlHeaderName(const hdr: AnsiString; var name: AnsiString): Boolean;
var idx, i, n: Integer;
begin
  Result := False;
  name := '';
  n := Length(hdr);
  if (n < 2) or (hdr[n] <> 'h') or (hdr[n-1] <> '.') then Exit;
  idx := CPFindSub(hdr, 'crtl/include/');
  if idx = 0 then Exit;
  for i := idx + 13 to n - 2 do AppendChar(name, hdr[i]);
  Result := Length(name) > 0;
end;

{ True if `path` is a crtl impl source (`.../crtl/src/<name>.c`). Such a file is
  pulled at most once per compile whether reached by the auto-pull or by an
  explicit `#include "...c"` (a unity build like lua's runner.c), so the two
  never double-define the same functions. }
function CPIsCrtlSrcPath(const path: AnsiString): Boolean;
var n: Integer;
begin
  n := Length(path);
  Result := (n >= 2) and (path[n] = 'c') and (path[n-1] = '.') and
            (CPFindSub(path, 'crtl/src/') > 0);
end;

{ True if this crtl impl path was already pulled in this compile. }
function CPCrtlSrcPulled(const src: AnsiString): Boolean;
var i: Integer;
begin
  Result := False;
  for i := 0 to CrtlSrcPulledCount - 1 do
    if CrtlSrcPulled[i] = src then begin Result := True; Exit; end;
end;

{ Record a crtl impl path as pulled (dedup register). }
procedure CPMarkCrtlSrcPulled(const src: AnsiString);
begin
  if CrtlSrcPulledCount < MAX_CRTL_PULLS then
  begin
    CrtlSrcPulled[CrtlSrcPulledCount] := src;
    Inc(CrtlSrcPulledCount);
  end;
end;

{ Is `hdr` an OUTER include of a header whose body we are still inside? True
  means the current include of it was skipped by its guard, so its macros are
  incomplete and its impl must not be pulled yet -- see CrtlHdrInFlight. }
function CPCrtlHdrInFlight(const hdr: AnsiString): Boolean;
var i: Integer;
begin
  Result := False;
  for i := 0 to CrtlHdrInFlightCount - 1 do
    if CrtlHdrInFlight[i] = hdr then begin Result := True; Exit; end;
end;

{ Push/pop the header whose body is about to be / has just been processed. The
  push is unconditional so the pop is too; overflow simply stops recording (the
  include depth limit fires first, at MAX_CPREP_INCLUDES). }
procedure CPPushCrtlHdrInFlight(const hdr: AnsiString);
begin
  if CrtlHdrInFlightCount < MAX_CPREP_INCLUDES then
    CrtlHdrInFlight[CrtlHdrInFlightCount] := hdr;
  Inc(CrtlHdrInFlightCount);
end;

procedure CPPopCrtlHdrInFlight;
begin
  if CrtlHdrInFlightCount > 0 then Dec(CrtlHdrInFlightCount);
end;

{ Queue a header whose impl pull must wait for the outermost header to finish
  -- see CrtlPendingPull. Deduped: the same header re-included while the queue
  is still pending would otherwise ask twice, and the second ask is a no-op
  only because CPCrtlSrcPulled catches it later. }
procedure CPQueuePendingPull(const hdr: AnsiString);
var i: Integer;
begin
  for i := 0 to CrtlPendingPullCount - 1 do
    if CrtlPendingPull[i] = hdr then Exit;
  if CrtlPendingPullCount >= MAX_CRTL_PULLS then
    Error('too many deferred crtl impl pulls');
  CrtlPendingPull[CrtlPendingPullCount] := hdr;
  Inc(CrtlPendingPullCount);
end;

{ After a crtl `<header>` is processed, auto-pull its sibling `src/<name>.c`
  impl once (the missing link step). `depth`/`hdrPath` are the just-processed
  header's include slot and resolved path; the impl reuses the same depth slot
  (the header's buffer is already consumed). No-op under --system-libs, when the
  header is not a crtl header, when the impl file is absent, or when already
  pulled. The impl's own `#include <name.h>` re-resolves the header (guarded,
  empty) and finds the impl already pulled, so there is no recursion. }
procedure CPAutoPullCrtlImpl(depth: Integer; const hdrPath: AnsiString);
var src, srcDir, hdrName: AnsiString;
    savedLo, savedHi: Integer;
begin
  { the whole C runtime in one object is about 1 MB of xtensa code, and a
    forward call there reaches 512 KiB. bug-c-printf-traps-on-wasm32 }
  if CPFindSub(hdrPath, 'pxx/runtime_all.h') > 0 then XtensaLongCalls := True;
  { --freestanding: a header declares, nothing is pulled. The program (a
    kernel) brings its own memcpy and friends, as under gcc -ffreestanding,
    and a crtl impl would drag in run-time-initialised tables (strsignal's)
    that nothing in a freestanding image would ever initialise.
    Except stdarg: va_arg is compiler support, not libc (gcc's is a builtin),
    and pxx's lowers to calls to the __pxx_va_arg_* helpers in stdarg.c, which
    are pure functions with no state. stdarg.h is one of C's freestanding
    headers, the only one with an impl file. Gibux's kprintf.c. }
  if FreestandingMode then
    if not (CPCrtlHeaderName(hdrPath, hdrName) and (hdrName = 'stdarg')) then Exit;
  { --shared-runtime: the runtime object supplies every crtl impl, once.
    Except the two that are compiler support rather than library (gcc's
    libgcc, not its libc): stdarg's __pxx_va_* and setjmp's __pxx_sigjmp_*
    are called by code the compiler GENERATES, are stateless, and stay in
    the object like the freestanding stdarg exception above. }
  if SharedRuntime and EmitObjMode then
    if not (CPCrtlHeaderName(hdrPath, hdrName) and
            ((hdrName = 'stdarg') or (hdrName = 'setjmp'))) then Exit;
  if CPCrtlHeaderName(hdrPath, hdrName) and CHeaderUsesSystemLib(hdrName) then Exit;
  if not CPCrtlSrcOf(hdrPath, src) then Exit;
  if CPCrtlSrcPulled(src) then Exit;
  { Re-entered through its own guard: the outer instance owns this pull. }
  if CPCrtlHdrInFlight(hdrPath) then Exit;
  CPrepPath := src;
  CPLoadInclude(depth);
  if CPIncludeLength(depth) = 0 then Exit;   { no sibling impl — pure-header module }
  CPMarkCrtlSrcPulled(src);
  if DebugTrace then writeln('C preprocessor: auto-pull crtl impl ', src);
  srcDir := GetFilePath(src);
  { Preprocess the impl WITHOUT the program's macros. Only the outermost pull
    sets the window: a crtl impl includes crtl headers which auto-pull further
    impls, and those nested pulls must keep hiding the same range rather than
    also hiding the macros the outer impl has legitimately defined. }
  savedLo := CPMHideLo;
  savedHi := CPMHideHi;
  if CPMHideHi <= CPMHideLo then
  begin
    CPMHideLo := CPMUserBase;
    CPMHideHi := CPMCount;
  end;
  Inc(CPPullDepth);
  { crtl's own macros stay visible to the impl, the header guards with them,
    so a NULL the PROGRAM defined (or #undef'd) before crtl's stddef.h left
    that guard set with stddef's `#ifndef NULL` body skipped: the impl saw
    the guard and no NULL (GRUB's mm.h; strerrordesc_np's `return NULL`).
    It gets crtl's own NULL. Defined in the pull, so hidden from the program
    until it includes a header that found it defined.
    bug-c-a-program-defined-null-hides-null-from-a-pulled-crtl-impl }
  if not CPMacroDefined('NULL', 1, 4) then CPDefine('NULL 0', 1, 6);
  CPProcessInclude(depth, srcDir);
  Dec(CPPullDepth);
  CPMHideLo := savedLo;
  CPMHideHi := savedHi;
end;

{ Run the queued pulls, in request order, now that no header is in flight.
  A pull can queue nothing further (its own includes run with CrtlHdrInFlight
  back at zero and pull directly), but the count is re-read each round anyway
  so a future change cannot lose an entry appended mid-drain. }
procedure CPDrainPendingPulls(depth: Integer);
var i: Integer;
    hdr: AnsiString;
begin
  i := 0;
  while i < CrtlPendingPullCount do
  begin
    hdr := CrtlPendingPull[i];
    Inc(i);
    CPAutoPullCrtlImpl(depth, hdr);
  end;
  CrtlPendingPullCount := 0;
end;

{ Does the `#include` operand spanning line[a..e] name a PASCAL UNIT, i.e. end
  in `.pas`? Compared case-insensitively on the extension alone; the unit name
  itself keeps its case, because that case is what the mangled C identifier is
  built from. }
function CPIncIsPascalUnit(const line: AnsiString; a, e: Integer): Boolean;
begin
  CPIncIsPascalUnit :=
    (e - a + 1 > 4) and (line[e - 3] = '.') and
    (UpCase(line[e - 2]) = 'P') and (UpCase(line[e - 1]) = 'A') and
    (UpCase(line[e]) = 'S');
end;

{ THE include search — one copy, run by both `#include` and `__has_include`.

  Two callers asking "where does this header live?" must not each own a search.
  This one is three tiers (including file's directory, `-I` roots, host system
  fallbacks) with a `-nostdinc` rule and a crtl anchor, and the tiers are not
  the same as gcc's; whichever of the two copies was not being read while the
  order changed would be the one that answered wrong, silently, by finding a
  different file or none. `__has_include` means "would my #include find one",
  so sharing is not a tidiness argument — it is the definition of the operator.

  `probe` = answer only, do not report. A probe that finds a header does not
  include it, so the host-fallback warning belongs to the include that follows,
  not to the question; and a probe that finds nothing is a legitimate 0, never
  the fatal "include file not found" (that diagnostic stays in CPInclude, where
  the search list can be built).

  Existence is decided by LOADING, as it always was: there is no file-exists
  primitive here, LoadFile leaves the buffer empty on a miss, and reusing the
  real load is what makes the two answers identical by construction. }
{ an x86 intrinsics header: <*intrin.h> at the top level }
function CPIsX86IntrinHeader(const nm: AnsiString): Boolean;
var n: Integer;
begin
  n := Length(nm);
  Result := (n > 8) and (Pos('/', nm) = 0) and (Copy(nm, n - 7, 8) = 'intrin.h');
end;

function CPSearchInclude(const nm, baseDir: AnsiString;
                         depth: Integer; probe, angled: Boolean): Boolean;
var k: Integer;
begin
  CPLastFoundIdx := -1;
  { 0. An ABSOLUTE path is already a complete path: use it, search nothing.
       `#include "/abs/x.h"` is legal C and every compiler resolves it
       directly -- and it is not an exotic spelling, it is what a generated
       build file writes when it knows where its config header lives. Without
       this the name went through CPConcat2 against baseDir and became
       `/dir//abs/x.h`, which does not exist, so the diagnostic reported the
       absolute path as "not found" while listing search roots that could never
       have contained it. Found via `-include /abs/cfg.h`, where the forced
       include is the same code path. }
  if (Length(nm) > 0) and (nm[1] = '/') then
  begin
    CPrepPath := nm;
    CPLoadInclude(depth);
    Result := CPIncludeLength(depth) > 0;
    Exit;
  end;
  { 1. The including file's own directory (baseDir is threaded as the resolved
       dir of each nested include via CPProcessInclude) -- for a QUOTED include
       only. C 6.10.2 gives `"..."` the including file's directory and `<...>`
       only the implementation's own places, and the difference is not
       cosmetic: glibc ships one-line forwarding headers, and
       /usr/include/sys/signal.h is exactly `#include <signal.h>`. Searching
       baseDir for that angled name finds sys/signal.h again -- itself -- and
       the preprocessor recurses until it runs out of include buffers,
       reporting "nesting too deep" at whatever the cap happens to be (level 17
       with sixteen, level 129 with 128; the depth tracking the cap is the
       signature). It is what blocked the whole busybox corpus, reached from
       libbb.h via <sys/param.h>.

       This search deliberately still differs from gcc's in its OTHER
       dimensions -- the crtl anchor, -I winning over the system root, the
       -nostdinc rule -- but not in this one, because here the standard's split
       is load-bearing rather than stylistic.
       bug-c-the-preprocessor-runs-away-on-sys-param-h-resolved-from-the-host-fallback }
  if (not angled) and (CPIncNextFrom < 0) then
  begin
    CPConcat2(baseDir, nm, CPrepPath);
    CPLoadInclude(depth);
  end
  else
    { The slot MUST be cleared, and this line is the whole reason the guard is
      not a bare `if`. Step 1 was unconditional, so its CPLoadInclude doubled as
      the reset: every loop below is `while CPIncludeLength(depth) = 0`, and a
      slot still holding the PREVIOUS search's file makes all three loops
      no-ops, silently resolving the new name to the old file's text. Measured
      when the guard was first written without this else: `<endian.h>` re-read
      bits/wordsize.h 32 times and never reached bits/endian.h, so __BYTE_ORDER
      went undefined and busybox's platform.h answered "Can't determine
      endianness" -- a plausible wrong answer three files away from the cause. }
    SetLength(CPrepInclude[depth], 0);
  { 1b. Inside one of crtl's own sources (pulled into the program's compile),
       an angled include is crtl's header first. The program's -I roots are
       the program's translation unit, not crtl's: systemd's override
       netinet/in.h (#pragma once, no INADDR_LOOPBACK) replaced crtl's for
       resolv.c, and the impl failed with "undeclared identifier
       'INADDR_LOOPBACK'". A header crtl does not ship falls through to the
       usual order below. The struct tags such a header defines stay crtl's
       own (cparser.inc CTagKeyFor).
       bug-c-crtl-sources-share-their-header-tags-with-the-program }
  { The same for the synthetic `#include <h>` lines CPullCrtlForPrototypes
     writes (depth 0 of that preprocess): they name crtl's headers by
     construction. A program -I dir holding its own unistd.h (GRUB's gnulib,
     whose copy #errors without config.h) was found first, and ~100 GRUB host
     tool compiles failed in a header the program never included there. }
  if angled and (CPIncNextFrom < 0) and (CPIncludeLength(depth) = 0) and
     ((CPFindSub(CPEnclosingCModule, 'lib/crtl/src/') > 0) or
      (CPCrtlPullMode and (depth = 0))) then
  begin
    k := 0;
    while (CPIncludeLength(depth) = 0) and (k < CIncludeDirCount) do
    begin
      if CPFindSub(CIncludeDirs[k], 'lib/crtl/include/') > 0 then
      begin
        CPConcat2(CIncludeDirs[k], nm, CPrepPath);
        CPLoadInclude(depth);
        if CPIncludeLength(depth) > 0 then CPLastFoundIdx := k;
      end;
      Inc(k);
    end;
  end;
  { 1c. An x86 intrinsics header crtl ships (<emmintrin.h>, <immintrin.h>,
       ...) is crtl's, ahead of the -I roots: gcc's copies, on the C++ rows'
       path as -I/usr/lib/gcc/x86_64-linux-gnu/15/include, are GNU vector
       types and __builtin_ia32_* calls pxx does not have. nlohmann json's
       SIMD path stopped in gcc's xmmintrin.h:1062, "expected `)`".
       By absolute path, so -nostdinc does not hide it (as <stdarg.h>'s pull).
       feature-cxx17-nlohmann-json-simd-path-uses-gcc-intrinsics-headers }
  if angled and (CPIncNextFrom < 0) and (CPIncludeLength(depth) = 0) and
     (TargetArch = TARGET_X86_64) and CPIsX86IntrinHeader(nm) then
  begin
    CPrepPath := CPCrtlHeaderAbs(nm);
    if CPrepPath <> '' then CPLoadInclude(depth);
  end;
  { 2. User `-I` project/library roots, in order — these win over any system
       header so a project's own header (e.g. our zlib.h) is not shadowed. }
  k := 0;
  if CPIncNextFrom > 0 then k := CPIncNextFrom;
  while (CPIncludeLength(depth) = 0) and (k < CIncludeDirCount) do
  begin
    CPConcat2(CIncludeDirs[k], nm, CPrepPath);
    CPLoadInclude(depth);
    if CPIncludeLength(depth) > 0 then CPLastFoundIdx := k;
    Inc(k);
  end;
  { 3. Host system fallbacks. Only for a native (x86_64) build, and only when
       -nostdinc is not set: these are the host's headers, wrong for any cross
       target — our libraries are meant to be cross-platform and must resolve
       from project/-I roots or pxx's own crtl headers, not /usr. -nostdinc
       disables both this fallback and the default crtl search.

       ONE table, ONE loop. This was SIXTEEN copies of the same five-line
       block, each differing only by a literal path and a HAND-COUNTED length
       — and a hand-counted length is a silent truncation waiting to happen,
       which is the whole reason the table stores whole strings instead. The
       list is also what the ticket asks for: a search order that can be
       EXTENDED from config rather than recompiled
       (feature-dynamic-include-paths-config). }
  if (CPIncludeLength(depth) = 0) and (TargetArch = TARGET_X86_64) and (not NoStdInc)
     and (not NoHostInc) then
  begin
    BuildCSysIncludeDirs;
    k := 0;
    if CPIncNextFrom > CIncludeDirCount then k := CPIncNextFrom - CIncludeDirCount;
    while (CPIncludeLength(depth) = 0) and (k < CSysIncludeCount) do
    begin
      CPConcat2(CSysIncludeDirs[k], nm, CPrepPath);
      CPLoadInclude(depth);
      if CPIncludeLength(depth) > 0 then CPLastFoundIdx := CIncludeDirCount + k;
      { A header pxx has no `-I`/crtl-anchored match for fell all the way
        through to the bare host system root. Harmless for a genuinely
        host-only header (X11, GTK, ...) but silently wrong for a libc header
        pxx SHIPS its own version of (stdarg.h, math.h, ...): the host's
        va_list/gcc-builtin spellings pxx does not understand, or a constant
        like M_SQRT2 the host header defines a way pxx's preprocessor cannot
        follow, both degrade to "undefined identifier, treated as 0" with no
        further diagnostic (bug-crtl-headers-lost-when-cwd-is-not-the-repo-
        root). This is exactly the case the crtl anchor was supposed to
        prevent — warn so a user sees why, instead of chasing a wrong VALUE
        with no lead back to its cause.

        Scoped to entry 0, the bare `/usr/include/`, exactly as before the
        table: the library roots below it (gtk, glib, ...) have no pxx-shipped
        twin to be confused with, so warning on them would be noise. }
      if (CPIncludeLength(depth) > 0) and (k = 0) and (not probe) then
        Warn('#include <' + nm +
             '> resolved from the host system (/usr/include), not pxx''s own headers — ' +
             'ABI/macro mismatches (e.g. va_list, M_SQRT2) may silently misbehave');
      Inc(k);
    end;
  end;  { native (x86_64) system-fallback block }
  Result := CPIncludeLength(depth) > 0;
end;

procedure CPInclude(const line: AnsiString; p, last, depth: Integer;
  const baseDir: AnsiString);
var a, b, k: Integer; hdrResolved, incName, searchList, pendSrc, expanded: AnsiString;
begin
  { The buffers ARE an array now, so the sixteen-slot guard that used to sit
    below this line is gone — it was written to be the only line to delete once
    this happened, and it was. MAX_CPREP_INCLUDES is the single limit, and the
    message names it rather than a hand-written number that can drift from the
    table it describes. }
  if depth >= MAX_CPREP_INCLUDES then
  begin
    ErrorIdent := 'the preprocessor has ' + CPSmallIntStr(MAX_CPREP_INCLUDES)
                  + ' include buffers; this include is at level '
                  + CPSmallIntStr(depth + 1);
    Error('C include nesting too deep');
  end;
  while (p <= last) and (line[p] in [' ', #9]) do Inc(p);
  if p > last then Error('#include expects "FILENAME" or <FILENAME>');
  { A computed include (C 6.10.2p4): `#include LV_STDINT_INCLUDE` with
    `#define LV_STDINT_INCLUDE <stdint.h>`. The operand is macro-expanded and
    must then be one of the two plain forms; the expansion is handled as if it
    had been written there. This used to fall through and include NOTHING,
    without a word -- every LVGL file then died on `int64_t`/`bool` far from
    the cause. In a `<...>` from an expansion the spaces between tokens are
    dropped, so `<stdint . h>` (an operand built by token pasting) still names
    the file; that is what gcc does for the usual spellings. }
  if CPIsIdentChar(line[p]) and not (line[p] in ['0'..'9']) then
  begin
    expanded := '';
    CPExpandRange(line, p, last, 0, expanded);
    k := 1;
    while (k <= Length(expanded)) and (expanded[k] in [' ', #9]) do Inc(k);
    if (k <= Length(expanded)) and (expanded[k] = '<') then
    begin
      incName := '';
      while (k <= Length(expanded)) and (expanded[k] <> '>') do
      begin
        if not (expanded[k] in [' ', #9]) then AppendChar(incName, expanded[k]);
        Inc(k);
      end;
      expanded := incName + '>';
    end
    else
      expanded := Copy(expanded, k, Length(expanded) - k + 1);
    if (expanded = '') or not (expanded[1] in ['"', '<']) then
    begin
      ErrorIdent := Copy(line, p, last - p + 1);
      Error('#include expects "FILENAME" or <FILENAME> after macro expansion');
    end;
    CPInclude(expanded, 1, Length(expanded), depth, baseDir);
    Exit;
  end;
  if (line[p] = '"') or (line[p] = '<') then
  begin
    if line[p] = '"' then b := Ord('"') else b := Ord('>');
    Inc(p);
    a := p;
    while (p <= last) and (Ord(line[p]) <> b) do Inc(p);
    { A `.pas` operand is a PASCAL UNIT IMPORT, not a text include. Nothing is
      spliced in: a marker goes into the token stream and the C parser turns it
      into a unit load, after which the unit's routines answer to
      `<unit>_pas_<Identifier>` (feature-c-import-a-pascal-unit-under-a-mangled-
      name). `#include` rather than a `#pragma` is the deliberate spelling —
      gcc tries to include the Pascal source textually and dies loudly, where an
      unknown pragma would be silently ignored and produce a file that compiles
      elsewhere and behaves differently.

      The state rides in the TOKEN STREAM, not in a preprocessor global: order
      is then preserved for free (a later declaration sees an earlier import),
      and the C frontend needs no new shared-internals storage. }
    incName := '';
    for k := a to p - 1 do AppendChar(incName, line[k]);
    if CPIncIsPascalUnit(line, a, p - 1) then
    begin
      CPrepOutAppendStr('__pxx_pascal_unit "' + baseDir + '" "' + incName +
                        '";' + #10);
      Exit;
    end;
    { The search itself lives in CPSearchInclude, shared with `__has_include`
      so the operator cannot answer a different question from the directive. }
    if not CPSearchInclude(incName, baseDir, depth, False, b = Ord('>')) then
    begin
      { Report the requested NAME and the search list, not the last dir probed
        (which pointed triage at the wrong place — bug-cpp-include-not-found-
        diagnostic-path). }
      searchList := '';
      { Only name baseDir when it was actually searched. An angled include does
        not look there (C 6.10.2), and listing it said we had tried a directory
        we had not -- which is the same class of wrongness the diagnostic was
        rewritten to remove in the first place
        (bug-cpp-include-not-found-diagnostic-path). }
      if (baseDir <> '') and (b <> Ord('>')) then searchList := baseDir;
      for k := 0 to CIncludeDirCount - 1 do
      begin
        if searchList <> '' then searchList := searchList + ', ';
        searchList := searchList + CIncludeDirs[k];
      end;
      if (TargetArch = TARGET_X86_64) and (not NoStdInc) and (not NoHostInc) then
      begin
        if searchList <> '' then searchList := searchList + ', ';
        searchList := searchList + '<host system dirs>';
      end;
      ErrorIdent := 'searched: ' + searchList;
      Error('C include file not found: "' + incName + '"');
    end;
    if DebugTrace then writeln('C preprocessor: include ', CPrepPath);
    if (CPPullDepth = 0) and not CPNoHide and (CPFindSub(CPrepPath, 'crtl/src/') > 0) then
      CPShowAllMacros;
    if CPPullDepth > 0 then CPAddLink(CPHdrRow(CPCurPath, True), 0, CPHdrRow(CPrepPath, True))
    else if CPHdrCount > 0 then CPRevealHeader(CPHdrRow(CPrepPath, False));
    if (CPOnceCount > 0) and CPOnceSeen(CPrepPath) then Exit;   { #pragma once }
    CPFoundIdx[depth + 1] := CPLastFoundIdx;
    { an #include_next's start index is for ITS search only: the file it found
      is processed below, and a plain #include inside it (newlib's sys/cdefs.h
      `<stddef.h>`) must search from the top again, not after gcc's dir }
    CPIncNextFrom := -1;
    hdrResolved := CPrepPath;   { capture before CPProcessInclude / the auto-pull mutate CPrepPath }
    if CPIsCrtlSrcPath(CPrepPath) then
    begin
      { An explicit `#include "...c"` of a crtl impl (a unity build like lua's
        runner.c). Process it once and record it, so a later `<header>` auto-pull
        does not include the same impl again and double-define its functions. }
      if not CPCrtlSrcPulled(CPrepPath) then
      begin
        CPMarkCrtlSrcPulled(CPrepPath);
        CPProcessInclude(depth, GetFilePath(CPrepPath));
      end;
    end
    else
    begin
      CPPushCrtlHdrInFlight(hdrResolved);
      CPProcessInclude(depth, GetFilePath(CPrepPath));
      CPPopCrtlHdrInFlight;
      { pxx has no link step: a crtl `<header>` also pulls its libc-free impl.
        Not here if another header is still half-emitted around us -- see
        CrtlPendingPull for why the splice point has to be the top level. }
      if CrtlHdrInFlightCount > 0 then
      begin
        { Only a header with an impl to pull belongs on the queue. Queueing
          every include put GTK's ~1500-header tree on it and hit the bound. }
        if CPCrtlSrcOf(hdrResolved, pendSrc) then CPQueuePendingPull(hdrResolved);
      end
      else
      begin
        CPAutoPullCrtlImpl(depth, hdrResolved);
        CPDrainPendingPulls(depth);
      end;
    end;
  end;
end;

{ The text after `#error` / `#warning`, trimmed. Deliberately NOT macro-expanded:
  gcc does not expand the message either, and the point is to echo what the
  source literally says. }
function CPDirectiveText(const line: AnsiString; p, last: Integer): AnsiString;
var e: Integer;
begin
  while (p <= last) and (line[p] in [' ', #9]) do Inc(p);
  e := last;
  while (e >= p) and (line[e] in [' ', #9]) do Dec(e);
  if e < p then Result := '' else Result := Copy(line, p, e - p + 1);
end;

{ `#line N` / `#line N "file"` — renumber the NEXT physical line, which is what
  __LINE__ and every diagnostic then report. The operand is macro-expanded
  first: `#define line 1000` / `#line line` is legal and is exactly what
  c-testsuite 00152 checks. CPCurLine is "the last line CONSUMED" and the read
  loop Incs it before handling a line, so storing N-1 makes the next line N.
  bug-cfront-line-directive-unimplemented }
procedure CPLineDirective(const line: AnsiString; p, last: Integer);
var expanded: AnsiString; i, n, q: Integer;
begin
  expanded := '';
  CPExpandRange(line, p, last, 0, expanded);
  i := 1;
  while (i <= Length(expanded)) and not (expanded[i] in ['0'..'9']) do Inc(i);
  n := 0;
  while (i <= Length(expanded)) and (expanded[i] in ['0'..'9']) do
  begin
    n := n * 10 + (Ord(expanded[i]) - Ord('0'));
    Inc(i);
  end;
  if n > 0 then CPCurLine := n - 1;
  { optional "file" operand renames the current file for later diagnostics }
  while (i <= Length(expanded)) and (expanded[i] in [' ', #9]) do Inc(i);
  if (i <= Length(expanded)) and (expanded[i] = '"') then
  begin
    Inc(i); q := i;
    while (i <= Length(expanded)) and (expanded[i] <> '"') do Inc(i);
    if i > q then CPCurPath := Copy(expanded, q, i - q);
  end;
end;

procedure CPDirective(const line: AnsiString; p, last, depth: Integer;
  const baseDir: AnsiString);
var a, b: Integer; cond, parent: Boolean;
begin
  Inc(p);
  while (p <= last) and (line[p] in [' ', #9]) do Inc(p);
  a := p;
  while (p <= last) and CPIsIdentChar(line[p]) do Inc(p);
  b := p - 1;

  if CPRangeIsLiteral(line, a, b, 'if') then
  begin
    if CPCondCount >= MAX_CPREP_CONDS then Error('C conditional nesting overflow');
    parent := CPActive;
    cond := CPEvalExpr(line, p, last);
    CPCondParent[CPCondCount] := parent;
    CPCondTaken[CPCondCount] := cond;
    CPCondActive[CPCondCount] := parent and cond;
    Inc(CPCondCount);
    if DebugTrace then writeln('C preprocessor: if active=', Ord(CPActive));
  end
  else if CPRangeIsLiteral(line, a, b, 'ifdef') or
          CPRangeIsLiteral(line, a, b, 'ifndef') then
  begin
    if CPCondCount >= MAX_CPREP_CONDS then Error('C conditional nesting overflow');
    parent := CPActive;
    while (p <= last) and (line[p] in [' ', #9]) do Inc(p);
    a := p;
    while (p <= last) and CPIsIdentChar(line[p]) do Inc(p);
    cond := CPMacroDefined(line, a, p - 1);
    if CPRangeIsLiteral(line, b - 5, b, 'ifndef') then cond := not cond;
    CPCondParent[CPCondCount] := parent;
    CPCondTaken[CPCondCount] := cond;
    CPCondActive[CPCondCount] := parent and cond;
    Inc(CPCondCount);
    if DebugTrace then writeln('C preprocessor: ifdef active=', Ord(CPActive));
  end
  else if CPRangeIsLiteral(line, a, b, 'elif') then
  begin
    if CPCondCount = 0 then Error('C elif without if');
    cond := CPEvalExpr(line, p, last);
    CPCondActive[CPCondCount - 1] := CPCondParent[CPCondCount - 1] and
      (not CPCondTaken[CPCondCount - 1]) and cond;
    if cond then CPCondTaken[CPCondCount - 1] := True;
    if DebugTrace then writeln('C preprocessor: elif active=', Ord(CPActive));
  end
  else if CPRangeIsLiteral(line, a, b, 'else') then
  begin
    if CPCondCount = 0 then Error('C else without if');
    CPCondActive[CPCondCount - 1] := CPCondParent[CPCondCount - 1] and
      (not CPCondTaken[CPCondCount - 1]);
    CPCondTaken[CPCondCount - 1] := True;
    if DebugTrace then writeln('C preprocessor: else active=', Ord(CPActive));
  end
  else if CPRangeIsLiteral(line, a, b, 'endif') then
  begin
    if CPCondCount = 0 then Error('C endif without if');
    Dec(CPCondCount);
  end
  else if CPActive and CPRangeIsLiteral(line, a, b, 'define') then
    CPDefine(line, p, last)
  else if (CPPullDepth > 0) and CPRangeIsLiteral(line, a, b, 'define') then
  begin
    { skipped, as part of a group whose first name another header defined:
      looking the name up links it to this header }
    while (p <= last) and (line[p] in [' ', #9]) do Inc(p);
    a := p;
    while (p <= last) and CPIsIdentChar(line[p]) do Inc(p);
    if (p > a) and CPMacroDefined(line, a, p - 1) then ;
  end
  else if CPActive and CPRangeIsLiteral(line, a, b, 'undef') then
    CPUndef(line, p, last)
  else if CPActive and CPRangeIsLiteral(line, a, b, 'include') then
    CPInclude(line, p, last, depth, baseDir)
  else if CPActive and CPRangeIsLiteral(line, a, b, 'include_next') then
  begin
    { continue the search AFTER the list entry that held this file; a file not
      found by a list walk (-1) searches the whole list, as gcc does }
    CPIncNextFrom := CPFoundIdx[depth] + 1;
    CPInclude(line, p, last, depth, baseDir);
    CPIncNextFrom := -1;
  end
  else if CPActive and CPRangeIsLiteral(line, a, b, 'pragma') then
    CPPragma(line, p, last)
  { `#error` is how a C library states a precondition. Dropping it did not make
    the build succeed — it made the guard's OTHER half unreachable, since the
    same `#if` that reached the `#error` excludes the `#else` holding the code.
    Cython's generated module compiled "clean" with 5000 of its 8000 lines
    discarded, and the only symptom was an undeclared PyInit_ 3000 lines later.

    The CPActive guard is the whole subtlety and is not optional: `#error` inside
    a NOT-taken branch is ordinary and extremely common (`#if 0 / #error /
    #endif`, and every corpus header that guards an unsupported platform).
    ErrorAt rather than Error because the parser has not run — CurTok.Line would
    name a token from a previous file. bug-cfront-error-directive-silently-ignored }
  else if CPActive and CPRangeIsLiteral(line, a, b, 'error') then
    ErrorAt(CPCurLine, '#error in ' + CPCurPath + ': ' +
                       CPDirectiveText(line, p, last))
  else if CPActive and CPRangeIsLiteral(line, a, b, 'line') then
    CPLineDirective(line, p, last)
  else if CPActive and CPRangeIsLiteral(line, a, b, 'warning') then
    writeln('pascal26:', CPCurLine, ': warning: #warning ',
            CPDirectiveText(line, p, last), ' (', CPCurPath, ')')
  { `# 12 "file"` is the linemarker form of #line that cpp output carries }
  else if CPActive and (a <= b) and (line[a] in ['0'..'9']) then
    CPLineDirective(line, a, last)
  { An unknown directive in a live branch is an error, as in gcc. Ignoring it
    is how `#include_next` went missing without a word and newlib's stdint
    never arrived. #ident/#sccs/#assert/#unassert are old directives gcc still
    takes; they carry nothing pxx needs. `#` alone (a <= b fails) is the null
    directive. }
  { a .S source (gcc's assembler-with-cpp): `# only ...` is the
    assembler's comment, not a directive; gcc passes it through and gas
    skips it (Linux's verify_cpu.S). Dropped here, the same to gas. }
  else if CPActive and CPAsmSource then
  else if CPActive and (a <= b) and
          not (CPRangeIsLiteral(line, a, b, 'ident') or
               CPRangeIsLiteral(line, a, b, 'sccs') or
               CPRangeIsLiteral(line, a, b, 'assert') or
               CPRangeIsLiteral(line, a, b, 'unassert')) then
    ErrorAt(CPCurLine, 'invalid preprocessing directive #' +
                       Copy(line, a, b - a + 1) + ' in ' + CPCurPath);
end;

{ Net parenthesis depth of a line, ignoring `"..."` / `'...'` literals. Used to
  detect a (function-macro) call whose arguments continue on the next line. }
function CPLineParenDepth(const line: AnsiString): Integer;
var i: Integer; inStr, inCh: Boolean; c: Char;
begin
  Result := 0; inStr := False; inCh := False; i := 1;
  while i <= Length(line) do
  begin
    c := line[i];
    if inStr then begin if c = '\' then Inc(i) else if c = '"' then inStr := False; end
    else if inCh then begin if c = '\' then Inc(i) else if c = '''' then inCh := False; end
    else if c = '"' then inStr := True
    else if (c = '''') and not CPDigitSepAt(line, i) then inCh := True
    else if c = '(' then Inc(Result)
    else if c = ')' then Dec(Result);
    Inc(i);
  end;
end;

{ Does a parenthesis still open in `line` belong to a FUNCTION-LIKE MACRO
  CALL? The join below collects a macro invocation's arguments across a
  directive (busybox's IF_SELINUX inside getopt32long's arguments), and that
  is right only for a macro call: an ordinary open parenthesis, an `if (`
  condition spanning lines, has to be expanded UP TO the directive before the
  directive runs, or a `#undef`/`#define` in the middle rewrites the text
  before it. libXt's Shell.c redefines NEQ inside one `if (... || ...)`, and
  every NEQ in it took the LAST definition (no member named 'flags').
  bug-c-a-define-inside-a-multi-line-expression-applies-to-the-text-before-it }
function CPOpenParenIsMacroCall(const line: AnsiString): Boolean;
var i, sp, a, e, mi: Integer; inStr, inCh: Boolean; c: Char;
    stack: array of Integer;
begin
  Result := False;
  SetLength(stack, 0); sp := 0;
  inStr := False; inCh := False; i := 1;
  while i <= Length(line) do
  begin
    c := line[i];
    if inStr then begin if c = '\' then Inc(i) else if c = '"' then inStr := False; end
    else if inCh then begin if c = '\' then Inc(i) else if c = '''' then inCh := False; end
    else if c = '"' then inStr := True
    else if (c = '''') and not CPDigitSepAt(line, i) then inCh := True
    else if c = '(' then
    begin
      if sp >= Length(stack) then SetLength(stack, sp * 2 + 8);
      stack[sp] := i; Inc(sp);
    end
    else if (c = ')') and (sp > 0) then Dec(sp);
    Inc(i);
  end;
  for i := 0 to sp - 1 do
  begin
    e := stack[i] - 1;
    while (e >= 1) and (line[e] in [' ', #9]) do Dec(e);
    if (e < 1) or not CPIsIdentChar(line[e]) then Continue;
    a := e;
    while (a > 1) and CPIsIdentChar(line[a - 1]) do Dec(a);
    if not CPIsIdentStart(line[a]) then Continue;
    mi := CPFindMacro(line, a, e);
    if (mi >= 0) and CPMFunction[mi] then begin Result := True; Exit; end;
  end;
end;

{ Does the line end, outside a string or character literal, with the name
  of a function-like macro (its arguments may start on the next line)? An
  object-like macro whose replacement ends in such a name counts too: gcc's
  target.def writes `DEFHOOK_UNDOC` at a line's end, `#define DEFHOOK_UNDOC
  DEFHOOK`, and the arguments on the lines below. }
function CPLineEndsWithFnMacro(const line: AnsiString): Boolean;
var i, a, e, mi, depth: Integer; inStr, inCh: Boolean; c: Char;
begin
  Result := False;
  inStr := False; inCh := False; i := 1;
  while i <= Length(line) do
  begin
    c := line[i];
    if inStr then begin if c = '\' then Inc(i) else if c = '"' then inStr := False; end
    else if inCh then begin if c = '\' then Inc(i) else if c = '''' then inCh := False; end
    else if c = '"' then inStr := True
    else if (c = '''') and not CPDigitSepAt(line, i) then inCh := True;
    Inc(i);
  end;
  if inStr or inCh then Exit;
  e := Length(line);
  while (e >= 1) and (line[e] in [' ', #9, #13]) do Dec(e);
  if (e < 1) or not CPIsIdentChar(line[e]) then Exit;
  a := e;
  while (a > 1) and CPIsIdentChar(line[a - 1]) do Dec(a);
  if not CPIsIdentStart(line[a]) then Exit;
  mi := CPFindMacro(line, a, e);
  depth := 0;
  while (mi >= 0) and not CPMFunction[mi] and (depth < 16) do
  begin
    e := CPMValueOff[mi] + CPMValueLen[mi] - 1;
    while (e >= CPMValueOff[mi]) and (CPrepChars[e] in [' ', #9]) do Dec(e);
    if (e < CPMValueOff[mi]) or not CPIsIdentChar(CPrepChars[e]) then Exit;
    a := e;
    while (a > CPMValueOff[mi]) and CPIsIdentChar(CPrepChars[a - 1]) do Dec(a);
    if not CPIsIdentStart(CPrepChars[a]) then Exit;
    mi := CPFindMacroPool(a, e - a + 1);
    Inc(depth);
  end;
  Result := (mi >= 0) and CPMFunction[mi];
end;

{ Is the directive at line[p] (p at the '#') an #include? The same keyword
  scan CPDirective does, without acting on it. }
function CPDirectiveIsInclude(const line: AnsiString; p: Integer): Boolean;
var a: Integer;
begin
  Inc(p);
  while (p <= Length(line)) and (line[p] in [' ', #9]) do Inc(p);
  a := p;
  while (p <= Length(line)) and CPIsIdentChar(line[p]) do Inc(p);
  Result := CPRangeIsLiteral(line, a, p - 1, 'include');
end;

{ Emit one macro-expanded line, running each C99 `_Pragma("...")` in it.
  `_Pragma` is an operator that usually comes out of a macro -- NetBSD's
  sys/cdefs.h spells __BEGIN_PUBLIC_DECLS as _Pragma("GCC visibility
  push(default)") -- so the directive scanner never sees it; it reached the
  parser as a stray identifier (g02). The string is destringized (\" and \\)
  and handed to CPPragma at this exact output position, so a
  `_Pragma("pack(1)")` places its pack marker where the operator stood, as
  `#pragma pack(1)` does. String and character literals are skipped, and a
  `_Pragma` not followed by `( "..." )` is left alone.
  bug-c-gcc-predefined-type-macros-and-pragma-operator-missing }
procedure CPEmitExpanded(const t: AnsiString);
var i, n, from, j, k: Integer; q: Char; body: AnsiString;
begin
  n := Length(t);
  i := 1;
  from := 1;
  while i <= n do
  begin
    if ((t[i] = '"') or (t[i] = '''')) and not ((t[i] = '''') and CPDigitSepAt(t, i)) then
    begin
      q := t[i];
      Inc(i);
      while (i <= n) and (t[i] <> q) do
      begin
        if (t[i] = '\') and (i < n) then Inc(i);
        Inc(i);
      end;
      Inc(i);
    end
    else if CPIsIdentChar(t[i]) then
    begin
      j := i;
      while (j <= n) and CPIsIdentChar(t[j]) do Inc(j);
      if (j - i = 7) and (Copy(t, i, 7) = '_Pragma') then
      begin
        k := j;
        while (k <= n) and (t[k] in [' ', #9]) do Inc(k);
        if (k <= n) and (t[k] = '(') then
        begin
          Inc(k);
          while (k <= n) and (t[k] in [' ', #9]) do Inc(k);
          if (k <= n) and (t[k] = '"') then
          begin
            Inc(k);
            body := '';
            while (k <= n) and (t[k] <> '"') do
            begin
              if (t[k] = '\') and (k < n) and (t[k + 1] in ['"', '\']) then Inc(k);
              body := body + t[k];
              Inc(k);
            end;
            Inc(k);   { closing quote }
            while (k <= n) and (t[k] in [' ', #9]) do Inc(k);
            if (k <= n) and (t[k] = ')') then
            begin
              if i > from then CPrepOutAppendStr(Copy(t, from, i - from));
              if body <> '' then CPPragma(body, 1, Length(body));
              CPrepOutAppendCh(' ');
              from := k + 1;
              j := k + 1;
            end;
          end;
        end;
      end;
      i := j;
    end
    else
      Inc(i);
  end;
  if from <= n then CPrepOutAppendStr(Copy(t, from, n - from + 1));
end;

{ gcc's `__builtin_va_list` is a type every gcc knows with no header. pxx's
  va_list is its own struct, declared -- with the helper routines va_start and
  va_arg lower onto -- in crtl's <stdarg.h>, whose stdarg.c is auto-pulled. A
  unit that never includes that header (NetBSD: `-nostdinc`, and sys/ansi.h's
  `typedef __builtin_va_list __va_list;`) had none of it: "undeclared
  identifier 'va_list'". The first live line that mentions the name now pulls
  pxx's <stdarg.h> in just above itself, by absolute path (so -nostdinc does
  not hide it), exactly as if an #include stood there; that header also names
  its va_list `__builtin_va_list`. Once per unit, and never once <stdarg.h> is
  in (PXX_CRTL_STDARG_H). bug-c-builtin-va-list-needs-stdarg }
const CPDumpPpMark = '#pragma pxx_preprocessed';
var CPBuiltinVaDone: Boolean;
    CPComplexDone: Boolean;   { pxx/complex_types.h pulled (feature-c-complex-types-as-layout) }

function CPCrtlHeaderAbs(const name: AnsiString): AnsiString;
var hdir: AnsiString;
begin
  hdir := PxxGetEnv('PXX_HOME');
  if Length(hdir) = 0 then hdir := PxxCfgHome;
  if Length(hdir) > 0 then
  begin
    if hdir[Length(hdir)] <> '/' then hdir := hdir + '/';
    Result := hdir + 'lib/crtl/include/' + name;
    if ElfRtFileExists(Result) then Exit;
  end;
  if ExeDir <> '' then
  begin
    Result := ExeDir + '../lib/crtl/include/' + name;
    if ElfRtFileExists(Result) then Exit;
    Result := ExeDir + '../../lib/crtl/include/' + name;
    if ElfRtFileExists(Result) then Exit;
  end;
  Result := 'lib/crtl/include/' + name;
  if not ElfRtFileExists(Result) then Result := '';
end;

{ Its own function, not an inline Pos at the call: CPProcessText has a local
  `pos`, which hides Pos under FPC (the seed build). }
function CPMentionsBuiltinVaList(const s: AnsiString): Boolean;
begin
  Result := Pos('__builtin_va_list', s) > 0;
end;

procedure CPMaybePullBuiltinVaList(const expanded, baseDir: AnsiString; depth: Integer);
var guard, path: AnsiString;
begin
  if CPBuiltinVaDone or CPAsmSource then Exit;
  if Pos('__builtin_va_list', expanded) = 0 then Exit;
  CPBuiltinVaDone := True;
  guard := 'PXX_CRTL_STDARG_H';
  if CPMacroDefined(guard, 1, Length(guard)) then Exit;
  path := CPCrtlHeaderAbs('stdarg.h');
  if path = '' then Exit;      { no crtl tree: the old "undeclared" error stands }
  { ExeDir is relative when pxx was started as `./compiler/pascal26`, and a
    quoted include resolves a relative name against the SOURCE's directory.
    /proc/self/cwd names the working directory absolutely (the compiler runs
    on Linux hosts). }
  if path[1] <> '/' then path := '/proc/self/cwd/' + path;
  path := '"' + path + '"';
  CPInclude(path, 1, Length(path), depth, baseDir);
end;

{ `_Complex T` is a struct of two T in cfront: its definitions come from
  crtl's pxx/complex_types.h, pulled like stdarg.h above, the first time an
  expanded line mentions _Complex or gcc's __complex__.
  feature-c-complex-types-as-layout }
function CPMentionsComplex(const s: AnsiString): Boolean;
begin
  Result := (Pos('_Complex', s) > 0) or (Pos('__complex', s) > 0);
end;

procedure CPMaybePullComplexTypes(const expanded, baseDir: AnsiString; depth: Integer);
var guard, path: AnsiString;
begin
  if CPComplexDone or CPAsmSource then Exit;
  if not CPMentionsComplex(expanded) then Exit;
  CPComplexDone := True;
  guard := 'PXX_CRTL_COMPLEX_TYPES_H';
  if CPMacroDefined(guard, 1, Length(guard)) then Exit;
  path := CPCrtlHeaderAbs('pxx/complex_types.h');
  if path = '' then Exit;
  if path[1] <> '/' then path := '/proc/self/cwd/' + path;
  path := '"' + path + '"';
  CPInclude(path, 1, Length(path), depth, baseDir);
end;

procedure CPProcessText(const src, baseDir: AnsiString; depth: Integer);
var pos, p, q: Integer; inComment: Boolean; cont: AnsiString;
    vaLine: AnsiString;
    joinedCall, peekComment: Boolean; peekPos: Integer;
    savedFileId, savedLine, savedDepth: Integer;
    savedPath, savedBaseDir: AnsiString;
begin
  pos := 1;
  { A UTF-8 byte-order mark (EF BB BF) at the start of a file is not text:
    gcc and clang skip it, in the main file and in every #include. LVGL's
    lv_conf_template.h starts with one, so every LVGL file failed with
    `stray token at top level: ''`. Only at the very start; a BOM anywhere
    else is an ordinary (stray) character, as with gcc. }
  if (Length(src) >= 3) and (src[1] = #$EF) and (src[2] = #$BB) and (src[3] = #$BF) then
    pos := 4;
  inComment := False;
  { -g: this text is one FILE. Save the enclosing file's origin and restore it
    on the way out, so returning from an #include resumes the outer line count
    (the marker for that is emitted by the next CPSyncLine, which sees drift). }
  savedFileId := CPCurFileId; savedLine := CPCurLine; savedPath := CPCurPath;
  savedDepth := CPCurDepth; savedBaseDir := CPCurBaseDir;
  CPCurPath := CPPathAtDepth[depth];
  CPCurFileId := DbgFileId(CPCurPath);
  CPCurLine := 0;
  { what an `#include` on a line of THIS file would search — the only thing
    `__has_include` can honestly be asked about from inside a `#if` }
  CPCurDepth := depth; CPCurBaseDir := baseDir;
  while pos <= Length(src) do
  begin
    CPReadLine(src, pos, inComment, CPrepLine);
    Inc(CPCurLine);
    CPJoinResetRead;
    CPStmtLine := CPJoinLn[0];   { where it started: before its splices and any join }
    p := 1;
    while p <= Length(CPrepLine) do
    begin
      if not (CPrepLine[p] in [' ', #9]) then Break;
      Inc(p);
    end;
    { Join continuation physical lines while a call's parentheses stay unbalanced,
      so a function-macro invocation whose arguments span newlines (common in
      lua/sqlite) expands as a whole. Directives use `\` continuation, already
      handled in CPReadLine, so skip them.

      A DIRECTIVE INSIDE THE ARGUMENT LIST IS OBEYED AND THE COLLECTION
      CONTINUES. It used to emit the half-collected line and give up, which
      left the invocation's own `(` unclosed: the macro name was written out
      with a truncated argument list and the parser stopped at
      `expected C expression`, pointing at the CALL and never at the directive.
      That is not an exotic shape -- busybox's coreutils/mkdir.c is

          opt = getopt32long(argv, "m:pv" IF_SELINUX("Z:"),
                          "mode\0"    Required_argument "m"
          # if ENABLE_SELINUX
                          "context\0" Required_argument "Z"
          # endif
                          , &smode IF_SELINUX(,&scontext)
          );

      and gcc, clang and tcc all take it. The standard leaves a directive
      inside a macro invocation undefined (C 6.10.3/11), so this is a
      compatibility choice and not a conformance one -- but it is the choice
      every compiler real code is written against has made.

      While a conditional is INACTIVE the skipped lines simply do not
      accumulate, so the parenthesis depth cannot move under us and the removed
      arm contributes nothing -- which is exactly what a real preprocessor
      produces for `# if 0` here.

      The join only runs while the region is ACTIVE. Inside a false conditional
      each line is skipped on its own below, and joining there could splice text
      from a dead region onto a live line once an `#endif` reopened it. }
    repeat
    joinedCall := False;
    if CPActive and ((p > Length(CPrepLine)) or (CPrepLine[p] <> '#')) then
      { a .S source: only a function-like macro call's open parenthesis
        joins lines, as in gcc. A `#` comment is the assembler's text and
        may open one it never closes (Linux's sha256-ssse3-asm.S:
        `# y1 = a ^ (a >> (22-13)`), and the join ran on past the `.endm`.
        bug-gas-an-open-parenthesis-in-an-asm-comment-joins-the-lines-after-it }
      while (pos <= Length(src)) and (CPLineParenDepth(CPrepLine) > 0) and
            (not CPAsmSource or CPOpenParenIsMacroCall(CPrepLine)) do
      begin
        CPReadLine(src, pos, inComment, cont);
        Inc(CPCurLine);        { -g: the join swallowed a physical line }
        q := 1;
        while q <= Length(cont) do
        begin
          if not (cont[q] in [' ', #9]) then Break;
          Inc(q);
        end;
        if (q <= Length(cont)) and (cont[q] = '#') then
        begin
          { AN #include INSIDE AN OPEN PARENTHESIS SPLICES IN PLACE. The
            included file is preprocessed by this same procedure, which
            reads its lines into the GLOBAL CPrepLine -- so the half-collected
            line (`return f(`) was overwritten and the program lost its text,
            down to "main function not found". tcc's tccpp.c is exactly this:
            an #include of a generated string table as a call argument, which
            gcc and clang take. So flush what has been collected (expanded,
            as the normal path below does), let the include emit its own
            lines after it, and resume with an empty line: the tokens come
            out in source order. Flushing early is only wrong when the open
            parenthesis belongs to a MACRO invocation, and there gcc itself
            refuses ("unterminated argument list invoking macro"). A
            conditional (`# if`) keeps the collect-and-continue behaviour
            above: it does not re-enter this procedure. }
          if CPActive and CPDirectiveIsInclude(cont, q) then
          begin
            SetLength(CPrepLineExp, 0);
            CPExpandPrepLine;
            CPSyncLine;
            CPEmitExpanded(CPrepLineExp);
            CPrepOutAppendCh(#10);
            CPDirective(cont, q, Length(cont), depth, baseDir);
            CPrepLine := '';
            CPJoinReset;
          end
          else if CPActive and not CPOpenParenIsMacroCall(CPrepLine) then
          begin
            { an ordinary open parenthesis: expand what came before the
              directive with the macros as they stand now, then obey it
              (CPOpenParenIsMacroCall) }
            SetLength(CPrepLineExp, 0);
            CPExpandPrepLine;
            CPSyncLine;
            CPEmitExpanded(CPrepLineExp);
            CPrepOutAppendCh(#10);
            CPDirective(cont, q, Length(cont), depth, baseDir);
            CPrepLine := '';
            CPJoinReset;
          end
          else
            CPDirective(cont, q, Length(cont), depth, baseDir);
        end
        else if CPActive then
          CPJoinAppend(cont);
      end;
    { A FUNCTION-LIKE MACRO'S NAME ENDING THE LINE, ITS `(` ON THE NEXT. The
      arguments of an invocation may start on a later line (C 6.10.3p10: the
      `(` is the next preprocessing token, and a newline is white space
      there). Xorg's dix/dixfonts.c writes

          DebugF
              ("[dix] Could not init font path element %s, ...\n", fpe->name);

      and with DebugF(...) defined empty, a preprocessor that stops at the
      newline leaves `DebugF` to the parser as a call to an undeclared
      function. Peek at the next line; when it starts with `(`, join it and
      let the parenthesis join above collect the rest. Otherwise the line is
      left for the next round untouched. }
    if CPActive and (pos <= Length(src)) and ((p > Length(CPrepLine)) or (CPrepLine[p] <> '#'))
       and CPLineEndsWithFnMacro(CPrepLine) then
    begin
      peekPos := pos; peekComment := inComment;
      CPReadLine(src, peekPos, peekComment, cont);
      q := 1;
      while (q <= Length(cont)) and (cont[q] in [' ', #9]) do Inc(q);
      if (q <= Length(cont)) and (cont[q] = '(') then
      begin
        pos := peekPos; inComment := peekComment;
        Inc(CPCurLine);        { -g: the join swallowed a physical line }
        CPJoinAppend(cont);
        joinedCall := True;
      end;
    end;
    until not joinedCall;
    if p <= Length(CPrepLine) then
    begin
      if CPrepLine[p] = '#' then
        CPDirective(CPrepLine, p, Length(CPrepLine), depth, baseDir)
      else if CPActive then
      begin
        SetLength(CPrepLineExp, 0);
        CPExpandPrepLine;
        if (not CPBuiltinVaDone) and CPMentionsBuiltinVaList(CPrepLineExp) then
        begin
          vaLine := CPrepLineExp;   { the include below reuses the global line buffers }
          CPMaybePullBuiltinVaList(vaLine, baseDir, depth);
          CPrepLineExp := vaLine;
        end;
        CPSyncLine;
        CPEmitExpanded(CPrepLineExp);
        CPrepOutAppendCh(#10);
      end;
    end
    else if CPActive then
    begin
      SetLength(CPrepLineExp, 0);
      CPExpandPrepLine;
      CPSyncLine;
      CPEmitExpanded(CPrepLineExp);
      CPrepOutAppendCh(#10);
    end;
  end;
  CPCurFileId := savedFileId; CPCurLine := savedLine; CPCurPath := savedPath;
  CPCurDepth := savedDepth; CPCurBaseDir := savedBaseDir;
end;

{ Seed the C `-D`/`-U` command-line predefines (captured raw at arg-parse time).
  A define splits on the first `=`: `name=value`, or `name` → value `1`. An
  undef (stored marked #1, in the same list) reuses CPUndef. One list, applied
  in command-line order, as gcc does: `-U__GNUC__ -D__GNUC__=8` is 8.
  bug-c-command-line-undef-is-applied-after-every-define }
procedure CPApplyCmdlineDefines;
var i, eq: Integer; raw, nm, vl: AnsiString;
begin
  for i := 0 to CCmdDefCount - 1 do
  begin
    raw := CCmdDefRaw[i];
    if raw = '' then Continue;
    if raw[1] = #1 then
    begin
      raw := Copy(raw, 2, Length(raw) - 1);
      if raw <> '' then CPUndef(raw, 1, Length(raw));
      Continue;
    end;
    eq := Pos('=', raw);
    if eq > 0 then
    begin
      nm := Copy(raw, 1, eq - 1);
      vl := Copy(raw, eq + 1, Length(raw) - eq);
    end
    else
    begin
      nm := raw;
      vl := '1';
    end;
    { `-D'SQ(x)=((x)*(x))'`: a FUNCTION-LIKE macro, as gcc reads it -- the same
      as `#define SQ(x) ((x)*(x))`, so the #define parser installs it. As a
      literal it was an object macro named `SQ(x)` that nothing could expand,
      and `SQ(7)` was a call to an undeclared function.
      bug-c-a-function-like-macro-on-the-command-line-is-not-defined }
    if (nm <> '') and (Pos('(', nm) > 0) then
    begin
      raw := nm + ' ' + vl;
      CPDefine(raw, 1, Length(raw));
    end
    else if nm <> '' then CPAddLiteral(nm, vl);
  end;
end;

{ True while gasfront.inc preprocesses a `.S` file: gcc's
  -x assembler-with-cpp defines __ASSEMBLER__, which headers shared between C
  and assembly (Gibux's layout.h) test to hide their C declarations. }
{ (CPAsmSource itself is declared above CPMaybePullBuiltinVaList, which reads it.) }


{ gcc's type-generic checked arithmetic, __builtin_{add,sub,mul}_overflow(a, b,
  &r): r gets the result wrapped to r's type, and the call is true when the
  infinitely precise result does not fit. With a 128-bit operand or result the
  helper __pxx_ovf16 works on signs and magnitudes. Else every operand is at
  most 64 bits wide, so the exact result fits __int128, with one exception: an unsigned
  64x64 product of 2^127 or more. That one wraps. It then differs from every
  64-bit truncation, so it still reports overflow, and it is overflow, because
  such a product fits no 64-bit type. drm-kmod's overflow.h (check_mul_overflow,
  array_size, struct_size) calls these in 1260 of the 2100 GPU-driver compiles.
  The operands and the pointer are each evaluated once.
  feature-c-builtin-overflow-arithmetic }
procedure CPDefineOverflowBuiltins;
const
  ops: array[0..2] of AnsiString = ('add', 'sub', 'mul');
  syms: array[0..2] of AnsiString = ('+', '-', '*');
  sfx: array[0..5] of AnsiString = ('', 'l', 'll', '', 'l', 'll');
var k, v: Integer; body, d, nm, ops3, auto: AnsiString; wide: Boolean;
begin
  if CSourceIsCxx then auto := 'auto ' else auto := '__auto_type ';
  { NO __int128 ON THE 32-BIT TARGETS (i386, arm32, riscv32, xtensa): there
    the macros pass each operand's magnitude and sign, and the result type's
    size and signedness, to __pxx_ovf, a static helper the translation unit
    carries (CAddOverflowHelpers). It forms the exact result as a sign and a
    128-bit magnitude, so every operand and result width up to 64 bits is
    exact. GRUB's safemath.h on i386-pc: 144 files refused `__int128`. }
  wide := (TargetArch = TARGET_X86_64) or (TargetArch = TARGET_AARCH64);
  if not wide then
  begin
    d := '__pxx_ovneg(x) (((__typeof__(x))-1 < 0) && (x) < 0)';
    CPDefine(d, 1, Length(d));
    d := '__pxx_ovmag(x) (__pxx_ovneg(x) ? 0ULL - (unsigned long long)(long long)(x) : (unsigned long long)(x))';
    CPDefine(d, 1, Length(d));
  end;
  for k := 0 to 2 do
  begin
    ops3 := AIntToStr(k);
    if wide then
      body := '({ __typeof__(*(p)) *__pxx_ovp = (p); ' + auto + '__pxx_ova = (a); ' + auto + '__pxx_ovb = (b); int __pxx_ovo; ' +
              'if (sizeof(__pxx_ova) > 8 || sizeof(__pxx_ovb) > 8 || sizeof(*__pxx_ovp) > 8) { unsigned __int128 __pxx_ovr; ' +
              '__pxx_ovo = __pxx_ovf16(' + ops3 + ', __pxx_ova, __pxx_ova < 0, __pxx_ovb, __pxx_ovb < 0, ' +
              '(int)sizeof(*__pxx_ovp), ((__typeof__(*(p)))-1 < 0), &__pxx_ovr); *__pxx_ovp = (__typeof__(*(p)))__pxx_ovr; } ' +
              'else { __int128 __pxx_ovw = (__int128)__pxx_ova ' + syms[k] + ' (__int128)__pxx_ovb; ' +
              '*__pxx_ovp = (__typeof__(*(p)))__pxx_ovw; __pxx_ovo = (__int128)*__pxx_ovp != __pxx_ovw; } __pxx_ovo; })'
    else
      body := '({ __typeof__(*(p)) *__pxx_ovp = (p); __typeof__(a) __pxx_ova = (a); ' +
              '__typeof__(b) __pxx_ovb = (b); unsigned long long __pxx_ovr; ' +
              'int __pxx_ovo = __pxx_ovf(' + ops3 + ', __pxx_ovmag(__pxx_ova), __pxx_ovneg(__pxx_ova), ' +
              '__pxx_ovmag(__pxx_ovb), __pxx_ovneg(__pxx_ovb), (int)sizeof(*__pxx_ovp), ' +
              '((__typeof__(*(p)))-1 < 0), &__pxx_ovr); ' +
              '*__pxx_ovp = (__typeof__(*(p)))__pxx_ovr; __pxx_ovo; })';
    d := '__builtin_' + ops[k] + '_overflow(a, b, p) ' + body;
    CPDefine(d, 1, Length(d));
    { the typed spellings (__builtin_umull_overflow, __builtin_sadd_overflow...) }
    for v := 0 to 5 do
    begin
      if v < 3 then nm := '__builtin_u' else nm := '__builtin_s';
      nm := nm + ops[k] + sfx[v] + '_overflow';
      d := nm + '(a, b, p) ' + body;
      CPDefine(d, 1, Length(d));
    end;
    { __builtin_<op>_overflow_p(a, b, c): the same test against c's TYPE;
      c's value is ignored and it is not evaluated (__typeof__ only), as gcc.
      GRUB's libtasn1 decoding.c. }
    if wide then
      d := '__builtin_' + ops[k] + '_overflow_p(a, b, c) ({ ' + auto + '__pxx_ova = (a); ' + auto + '__pxx_ovb = (b); int __pxx_ovo; ' +
           'if (sizeof(__pxx_ova) > 8 || sizeof(__pxx_ovb) > 8 || sizeof(__typeof__(c)) > 8) { unsigned __int128 __pxx_ovr; ' +
           '__pxx_ovo = __pxx_ovf16(' + ops3 + ', __pxx_ova, __pxx_ova < 0, __pxx_ovb, __pxx_ovb < 0, ' +
           '(int)sizeof(__typeof__(c)), ((__typeof__(c))-1 < 0), &__pxx_ovr); } ' +
           'else { __typeof__(c) __pxx_ovt; __int128 __pxx_ovw = (__int128)__pxx_ova ' + syms[k] + ' (__int128)__pxx_ovb; ' +
           '__pxx_ovt = (__typeof__(c))__pxx_ovw; __pxx_ovo = (__int128)__pxx_ovt != __pxx_ovw; } __pxx_ovo; })'
    else
      d := '__builtin_' + ops[k] + '_overflow_p(a, b, c) ({ __typeof__(a) __pxx_ova = (a); ' +
           '__typeof__(b) __pxx_ovb = (b); unsigned long long __pxx_ovr; ' +
           '__pxx_ovf(' + ops3 + ', __pxx_ovmag(__pxx_ova), __pxx_ovneg(__pxx_ova), ' +
           '__pxx_ovmag(__pxx_ovb), __pxx_ovneg(__pxx_ovb), (int)sizeof(__typeof__(c)), ' +
           '((__typeof__(c))-1 < 0), &__pxx_ovr); })';
    CPDefine(d, 1, Length(d));
  end;
  { __builtin_object_size(p, type): the bytes from p to the end of its
    object, or gcc's "unknown" answer, (size_t)-1 for types 0 and 1 and 0 for
    2 and 3. pxx tracks no object sizes, so it gives the unknown answer that
    gcc gives at -O0. That turns every _FORTIFY_SOURCE and LinuxKPI
    check_copy_size check it guards into its no-check path, so it is safe and
    never refuses a copy. p is not evaluated, as with gcc.
    __builtin_dynamic_object_size is the same. drm_connector.c (GPU-driver
    census). feature-c-builtin-object-size }
  d := '__builtin_object_size(p, t) ((__SIZE_TYPE__)(((t) & 2) ? 0 : -1))';
  CPDefine(d, 1, Length(d));
  d := '__builtin_dynamic_object_size(p, t) ((__SIZE_TYPE__)(((t) & 2) ? 0 : -1))';
  CPDefine(d, 1, Length(d));
end;

procedure CPreprocess(var src: AnsiString; const baseDir: AnsiString);
var i: Integer; cmdInc: AnsiString;
begin
  SetLength(CPrepOut, 0);
  CPrepOutLen := 0;
  CPrepCharLen := 0;
  CPMCount := 0;
  CPMUserBase := 0; CPMHideLo := -1; CPMHideHi := -1;
  CPPullDepth := 0; CPHdrCount := 0; CPLinkCount := 0; CPLastUndef := ''; CPNoHide := False;
  for i := 0 to CPREP_MACRO_HASH_SIZE - 1 do CPMHashHead[i] := -1;
  CPPCount := 0;
  CPCondCount := 0;
  CPBuiltinVaDone := False;
  CPComplexDone := False;
  { --dump-pp output (compiler.pas) starts with this line: the stdarg and
    complex blocks pulled in above their first use are in its text already,
    without the guard macros that kept them from being pulled twice, so a
    dump fed back as the source (test-case reduction) said "redefinition".
    bug-cxx17-dump-pp-output-does-not-recompile-the-same }
  if Copy(src, 1, Length(CPDumpPpMark)) = CPDumpPpMark then
  begin
    CPBuiltinVaDone := True;
    CPComplexDone := True;
  end;
  CPOnceCount := 0;
  CPActiveMacroCount := 0;
  CPPushCount := 0;
  CPCounter := 0;
  CPAddLiteral('__linux__', '1');
  CPAddLiteral('__unix__', '1');
  { gcc defines these too, in strict mode as well: cmake sized its command
    lines by `defined(__linux)`, got a limit of 0 and never used a response file }
  CPAddLiteral('__linux', '1');
  CPAddLiteral('__unix', '1');
  CPAddLiteral('__gnu_linux__', '1');
  if CPAsmSource then CPAddLiteral('__ASSEMBLER__', '1');   { bug-c-line-file-func-and-predefined-macros-missing:
                                      the most commonly tested of the missing config
                                      macros; every currently-supported target is a
                                      hosted-Linux or bare-metal POSIX-shaped build,
                                      never Windows/macOS, so this is as unconditional
                                      as __linux__ right above it. }
  { Arch identity, from the SELECTED target. This was an unconditional
    `__x86_64__` on every target, and no other arch macro was ever defined — so a
    cross-compile to aarch64 took every `#ifdef __x86_64__` branch (x86 inline
    asm, word-size assumptions, atomics/SIMD selection) and the portable
    `#else` fallback that a new target actually wants was unreachable. Nothing
    warned; the program compiled and did the wrong machine's thing.

    x86-64 and i386 sets are measured from this box's `gcc -dM -E` (and
    `gcc -m32 -dM -E`). The others follow each triple's canonical gcc set; no
    cross-gcc was available here to diff them against, so treat them as the
    documented set rather than an oracle-verified one — that check belongs with
    the cross runners. `__riscv_xlen` and `__ARM_ARCH` are carried because real
    headers require them, not just the identity macro; the arm32 backend is
    ARMv7-A (see ir_codegen_arm32.inc).
    bug-cfront-arch-predefines-always-x86-64 }
  if TargetArch = TARGET_I386 then
  begin
    CPAddLiteral('__i386__', '1');
    CPAddLiteral('__i386', '1');
    CPAddLiteral('i386', '1');
  end
  else if TargetArch = TARGET_AARCH64 then
  begin
    CPAddLiteral('__aarch64__', '1');
    CPAddLiteral('__AARCH64EL__', '1');
  end
  else if TargetArch = TARGET_ARM32 then
  begin
    CPAddLiteral('__arm__', '1');
    CPAddLiteral('__ARMEL__', '1');
    CPAddLiteral('__ARM_ARCH', '7');
  end
  else if TargetArch = TARGET_RISCV32 then
  begin
    CPAddLiteral('__riscv', '1');
    CPAddLiteral('__riscv_xlen', '32');   { decimal — '032' would be OCTAL 26 }
  end
  else if TargetArch = TARGET_XTENSA then
  begin
    CPAddLiteral('__xtensa__', '1');
    CPAddLiteral('__XTENSA__', '1');
    { every ESP xtensa core is little-endian (the -mdynconfig gcc of an esp32s3
      says so); newlib's machine/ieeefp.h #errors "Endianess not declared"
      without one of _EL_/_EB_ }
    CPAddLiteral('__XTENSA_EL__', '1');
  end
  else if TargetArch = TARGET_WASM32 then
  begin
    { wasm32 FELL INTO THE x86-64 ARM UNTIL 2026-09-19, which is precisely the
      defect the paragraph above describes, in the target added after it was
      written. A wasm32 build predefined `__x86_64__` AND `__SIZEOF_LONG__ 4`
      (the data-model block below keys on the arch list, not on this chain, and
      was right) -- an incoherent pair, because every `#ifdef __x86_64__` arm in
      real code assumes an 8-byte long beside it.

      Measured in our own crtl at the moment of the fix: four places branch on
      `__x86_64__`, and two of them decided real behaviour for wasm32.
      `sys/syscall.h` handed it the x86-64 __NR_ table, so `#ifdef SYS_select`
      was TRUE for a target with no syscall instruction at all, and
      `src/sys/select.c` therefore compiled the syscall arm instead of its own
      ENOSYS refusal -- the exact shape sched.c's header warns about, one file
      away. With this arm the chain falls to syscall.h's `#else`, which names no
      numbers on purpose, and select() refuses loudly.

      `__wasm__` and `__wasm32__` are what clang predefines for the
      wasm32-unknown-unknown triple. **`__wasi__` is deliberately NOT here**,
      even though our modules do import wasi_snapshot_preview1 and export
      `_start`: clang defines it for the wasm32-WASI triple, where it asserts
      the wasi-libc surface. We provide our own crtl over raw WASI imports, so
      claiming it would send real code down a libc path we do not have.
      Retire that decision the day a program can link against wasi-libc here. }
    CPAddLiteral('__wasm__', '1');
    CPAddLiteral('__wasm32__', '1');
  end
  else
  begin
    CPAddLiteral('__x86_64__', '1');
    CPAddLiteral('__x86_64', '1');
    CPAddLiteral('__amd64__', '1');
    CPAddLiteral('__amd64', '1');
  end;
  { Does a scalar `__thread` in THIS compilation actually get per-thread storage?
    A header cannot answer that from the arch macro alone, and errno.h was the
    first to need to: it declares `extern __thread int errno;` where the storage
    is real and plain `extern int errno;` where it is not, because the degrade
    path is correct but WARNS, and errno.h reaches nearly every C file in a
    build. Guarding it on __x86_64__ leaves the noise on exactly the x86-64
    builds that emit objects -- which is busybox's per-TU build, ~1,800 files,
    every one of them including errno.h through the auto-registered
    lib/crtl/include.

    THE TWO CONDITIONS ARE TryAssignThreadVarStorage's TWO TU-LEVEL REFUSALS,
    and they are here rather than inferred because both are command-line facts
    known before a token is read: TLSREFUSE_ARCH (not TargetHasTlsBlock) and
    TLSREFUSE_NOINSTALL (--emit-obj/--shared have no ELF entry point, so
    EmitTlsMainInstall never runs and nothing installs the block).

    IT DOES NOT COVER THE OTHER THREE, AND MUST NOT CLAIM TO -- TLSREFUSE_ARRAY,
    TLSREFUSE_TYPE and TLSREFUSE_AREAFULL are properties of a DECLARATION, not
    of the translation unit, so a macro cannot decide them and a `__thread`
    array still degrades and still warns with this defined. The macro answers
    "would a scalar get a slot here", which is the question a header asks.
    If TryAssignThreadVarStorage grows a sixth TU-level reason, it belongs here
    too, or the macro becomes a name that is not the thing. }
  if TargetHasTlsBlock and not (EmitObjMode or EmitSharedMode) then
    CPAddLiteral('__pxx_thread_local__', '1');
  { An --emit-obj --system-libs object is linked against the host libc, whose
    errno is ITS per-thread one: errno.h then reads it as glibc/musl spell it,
    (*__errno_location()). A plain `extern int errno` was a non-TLS reference
    to glibc's TLS errno, which ld refuses (rumpnic's virtif_user.c).
    feature-c-thread-local-in-x86-64-objects }
  if CUseSystemLibs and EmitObjMode and not EmitSharedMode then
    CPAddLiteral('__pxx_host_errno__', '1');
  { The host's pthread_create starts a thread on its creator's pxx block; the
    rename routes the header's prototype and every call through palthread's
    wrapper, which gives the thread its own (CHostPthreadRoute).
    bug-c-thread-local-storage-still-shares-one-copy-off-x86-64-and-a-warning-is-all-that-stands-there }
  if CHostPthreadRoute then
  begin
    CPAddLiteral('pthread_create', '__pxx_host_pthread_create');
    { glibc's thrd_create calls its internal pthread_create, which the rename
      above cannot reach: the whole function is replaced (palhostthread) }
    CPAddLiteral('thrd_create', '__pxx_host_thrd_create');
  end;
  { --threadsafe as a macro, in every mode (__PXXRT_THREADSAFE below is the
    --emit-obj runtime marker only). crtl's semaphore.c reads it: <semaphore.h>
    is included by programs that never start a thread (tcc's tcc.h), and
    lowering it onto <pthread.h> without the flag is refused by design.
    feature-crtl-posix-semaphores-and-the-cond-clock }
  if ThreadSafeMode then
    CPAddLiteral('__PXX_THREADSAFE__', '1');
  { The shared-runtime marker (decide-a-is-a-pxx-object-a-self-contained-
    runtime-or-a-translation-unit): one symbol per runtime VARIANT -- target,
    and --threadsafe, which changes errno to a thread-local and adds pthread.
    A --shared-runtime object references it (pxx/shared_runtime.h, forced in);
    the runtime object defines it (pxx/runtime_all.h). pxx --link adds the
    runtime when it is referenced and undefined; any other linker reports it
    by this name, which says what is missing. }
  if EmitObjMode then
  begin
    cmdInc := '__pxxrt_needed_' + TargetArchName(TargetArch);
    for i := 1 to Length(cmdInc) do
      if cmdInc[i] = '-' then cmdInc[i] := '_';
    if ThreadSafeMode then
    begin
      cmdInc := cmdInc + '_ts';
      CPAddLiteral('__PXXRT_THREADSAFE', '1');
    end;
    CPAddLiteral('__PXXRT_MARKER', cmdInc);
  end;
  { gcc's own spelling of "plain char is unsigned here" (aarch64, arm32, riscv,
    or -funsigned-char), which limits.h reads for CHAR_MIN/CHAR_MAX. Without it
    aarch64 said CHAR_MIN = -128 while its chars compared unsigned.
    CPlainCharSigned is the single source. bug-c-char-min-and-char-max-ignore-the-targets-char-signedness }
  if not CPlainCharSigned then
    CPAddLiteral('__CHAR_UNSIGNED__', '1');
  { Data-model predefines (C 5.2.4.2): real code branches on these to size long
    (c-testsuite 00212). 64-bit targets are LP64 (long/pointer = 8), 32-bit are
    ILP32 (long/pointer = 4) — matches the native-`long` model (see the C
    `long`=native work). }
  if (TargetArch = TARGET_X86_64) or (TargetArch = TARGET_AARCH64) then
  begin
    CPAddLiteral('__LP64__', '1');
    CPAddLiteral('_LP64', '1');
    CPAddLiteral('__SIZEOF_LONG__', '8');
    CPAddLiteral('__SIZEOF_POINTER__', '8');
  end
  else
  begin
    CPAddLiteral('__ILP32__', '1');
    CPAddLiteral('_ILP32', '1');
    CPAddLiteral('__SIZEOF_LONG__', '4');
    CPAddLiteral('__SIZEOF_POINTER__', '4');
  end;
  { Fixed across every data model above (C 5.2.4.2.1's minimums, and what this
    target's C frontend actually emits for these types regardless of LP64 vs
    ILP32 — only long/pointer vary with the data model). }
  CPAddLiteral('__SIZEOF_INT__', '4');
  CPAddLiteral('__SIZEOF_SHORT__', '2');
  CPAddLiteral('__SIZEOF_LONG_LONG__', '8');
  { gcc defines it exactly where __int128 exists -- x86-64 and aarch64 among
    pxx's targets -- and code tests this macro before using the type.
    feature-c-int128-other-targets-float-and-narrow-modes }
  if (TargetArch = TARGET_X86_64) or (TargetArch = TARGET_AARCH64) then
    CPAddLiteral('__SIZEOF_INT128__', '16');
  CPAddLiteral('__SIZEOF_FLOAT__', '4');
  CPAddLiteral('__SIZEOF_DOUBLE__', '8');
  CPAddLiteral('__CHAR_BIT__', '8');
  if (TargetPlatform = PLATFORM_ESP) and
     ((TargetArch = TARGET_RISCV32) or (TargetArch = TARGET_XTENSA)) then
    CPAddEspGccTypePredefs;
  { crtl asks this to leave out what a microcontroller should not carry: the
    C.UTF-8 tables (lib/crtl/src/wchar.c, about 27 KB), so setlocale refuses
    C.UTF-8 there. feature-crtl-c-utf8-locale }
  if TargetPlatform = PLATFORM_ESP then
    CPAddLiteral('__PXX_PLATFORM_ESP__', '1');
  { The compiler writes vfork's body itself (EmitCVforkStub) on exactly this
    condition -- the same one its two emission sites in cparser.inc test --
    so crtl asks this macro rather than re-deriving it. It used to test
    `__xtensa__ && __linux__`, and __linux__ is predefined on every target,
    IDF included: crtl's system()/popen() called a vfork nobody wrote and
    every C program on the S3 under IDF failed to link. bug-c-s3-idf-c-programs-fail-to-link-vfork }
  if (TargetArch = TARGET_XTENSA) and (TargetPlatform = PLATFORM_POSIX) then
    CPAddLiteral('__PXX_VFORK_STUB__', '1');
  if TargetPlatform = PLATFORM_POSIX then
  begin
    if TargetArch = TARGET_X86_64 then CPAddHostedGccTypePredefs64
    else if TargetArch = TARGET_I386 then CPAddHostedGccTypePredefs32;
  end;
  { Every target but wasm writes ELF. NetBSD's sys/cdefs.h picks cdefs_aout.h
    without it. bug-c-gcc-predefined-type-macros-and-pragma-operator-missing }
  if TargetPlatform <> PLATFORM_WASI then CPAddLiteral('__ELF__', '1');
  { Byte order: every currently-supported target (x86-64/i386/aarch64/arm32/
    riscv32/xtensa) runs little-endian in this compiler's configuration — no
    big-endian target exists to make this conditional on. __BYTE_ORDER__ gates
    real branches in hash libraries, compression and wire-format parsers
    (bug-c-line-file-func-and-predefined-macros-missing): absent, those
    silently took whatever fallback branch the source picked for an
    unrecognized/undefined byte order, sometimes the wrong one. }
  { gcc's memory-order constants and atomic feature macros, on the targets
    whose backends lower AN_ATOMIC (feature-c-sync-and-atomic-builtins). }
  CPAddLiteral('__ATOMIC_RELAXED', '0');
  CPAddLiteral('__ATOMIC_CONSUME', '1');
  CPAddLiteral('__ATOMIC_ACQUIRE', '2');
  CPAddLiteral('__ATOMIC_RELEASE', '3');
  CPAddLiteral('__ATOMIC_ACQ_REL', '4');
  CPAddLiteral('__ATOMIC_SEQ_CST', '5');
  { gcc's __builtin_offsetof(TYPE, DESIGNATOR), as the same address-of-member
    form <stddef.h>'s offsetof uses: a member path with subscripts
    (`b[2]`, `n.y[3]`) folds in a static initialiser too
    (CEvalConstOffsetofAddress). `unsigned long` is size_t's width on every
    pxx target (LP64 and ILP32). NetBSD's rump sources call the builtin by
    name. }
  CPPredefLine('__builtin_offsetof(t, m) ((unsigned long)&(((t *)0)->m))');
  if (TargetArch = TARGET_X86_64) or (TargetArch = TARGET_AARCH64)
     or (TargetArch = TARGET_I386) or (TargetArch = TARGET_ARM32) then
  begin
    CPAddLiteral('__GCC_HAVE_SYNC_COMPARE_AND_SWAP_1', '1');
    CPAddLiteral('__GCC_HAVE_SYNC_COMPARE_AND_SWAP_2', '1');
    CPAddLiteral('__GCC_HAVE_SYNC_COMPARE_AND_SWAP_4', '1');
    CPAddLiteral('__GCC_ATOMIC_BOOL_LOCK_FREE', '2');
    CPAddLiteral('__GCC_ATOMIC_CHAR_LOCK_FREE', '2');
    CPAddLiteral('__GCC_ATOMIC_SHORT_LOCK_FREE', '2');
    CPAddLiteral('__GCC_ATOMIC_INT_LOCK_FREE', '2');
    CPAddLiteral('__GCC_ATOMIC_LONG_LOCK_FREE', '2');
    CPAddLiteral('__GCC_ATOMIC_POINTER_LOCK_FREE', '2');
    { gcc's too, which libstdc++'s <atomic> reads (atomic_flag's
      test_and_set compares with the true value) }
    CPAddLiteral('__GCC_ATOMIC_CHAR16_T_LOCK_FREE', '2');
    CPAddLiteral('__GCC_ATOMIC_CHAR32_T_LOCK_FREE', '2');
    CPAddLiteral('__GCC_ATOMIC_WCHAR_T_LOCK_FREE', '2');
    CPAddLiteral('__GCC_ATOMIC_TEST_AND_SET_TRUEVAL', '1');
    if (TargetArch = TARGET_X86_64) or (TargetArch = TARGET_AARCH64) then
    begin
      CPAddLiteral('__GCC_HAVE_SYNC_COMPARE_AND_SWAP_8', '1');
      CPAddLiteral('__GCC_ATOMIC_LLONG_LOCK_FREE', '2');
    end;
  end;
  CPAddLiteral('__ORDER_LITTLE_ENDIAN__', '1234');
  CPAddLiteral('__ORDER_BIG_ENDIAN__', '4321');
  if not CSourceIsCxx then
  begin
    CPAddFloatPredefs;
    CPAddLiteral('__ORDER_PDP_ENDIAN__', '3412');
    CPAddLiteral('__FLOAT_WORD_ORDER__', '__ORDER_LITTLE_ENDIAN__');
    CPAddLiteral('__STDC_UTF_16__', '1');
    CPAddLiteral('__STDC_UTF_32__', '1');
    CPAddLiteral('__USER_LABEL_PREFIX__', '');
    CPAddLiteral('__REGISTER_PREFIX__', '');
    CPAddLiteral('__VERSION__', '"2.7.0 (pxx)"');
  end;
  CPAddLiteral('__BYTE_ORDER__', '__ORDER_LITTLE_ENDIAN__');
  { GNU C IDENTITY. This is a FEATURE CLAIM, not a boast, and 2.7 is the
    LOWEST version that unlocks the one thing pxx actually implements and had
    no way to announce: `__attribute__'.

    Why it has to be announced at all. The universal spelling in real C is
    busybox include/platform.h's

        #if !__GNUC_PREREQ(2,7)
        # ifndef __attribute__
        #  define __attribute__(x)
        # endif
        #endif

    -- and with no __GNUC__ that fires, so PACKED, ALIGNED, NORETURN and
    UNUSED_PARAM all expand to NOTHING. pxx supports every one of them. The
    result was a SILENTLY DIFFERENT LAYOUT: archival/libarchive/
    decompress_gunzip.c's gzip header union came out 12 bytes where gcc makes
    it 8, and the only reason anyone noticed is that busybox happens to
    BUILD_BUG_ON exactly that. Anywhere without the assert, the fields are read
    at the wrong offsets and the program merely produces wrong answers. That is
    this repo's expensive shape, and it was reachable from an identity macro we
    declined to set.

    Why 2.7 and not something modern. The version is read as a capability
    ladder, so claiming more than is implemented turns code ON that pxx cannot
    compile. Measured on this tree: __attribute__, __inline__, statement
    expressions, __restrict, __extension__ and __builtin_expect all work;
    typeof/__typeof__, __builtin_unreachable, __builtin_constant_p,
    __builtin_choose_expr, __builtin_types_compatible_p, labels-as-values and
    inline asm with a non-empty template do NOT. 2.7 keeps every 3.x/4.x-gated
    builtin off -- busybox's own `bb_unreachable' is gated on
    __GNUC_PREREQ(4,5) and stays on its portable arm -- while `inline' resolves
    to __inline__, which works.

    What it costs. Code gating INLINE ASM on a bare `defined(__GNUC__)' (with
    no version test) now takes the asm arm and fails to compile. That is a
    LOUD failure naming the construct, where the status quo was a quiet wrong
    layout, so the trade is one-directional. Measured over busybox's 265
    translation units at this config: 1 fixed, 0 broken.
    Note libbb/hash_md5_sha.c and networking/tls_*.c DO hold such asm, gated
    additionally on ENABLE_SHA1_HWACCEL / CONFIG_SHA1_SMALL / ALLOW_ASM; a
    config that turns those on will now reach the asm. The answer there is
    inline-asm support, not a smaller version claim.
    feature-c-corpus-busybox-multi-applet }
  CPAddLiteral('__GNUC__', '2');
  { gcc defines it under -fstack-protector-strong; code tests it to know the
    protector is on (Rainyday's smashtest does) }
  if CSspStrong then CPAddLiteral('__SSP_STRONG__', '3');   { gcc: __SSP__ 1, _ALL__ 2, _STRONG__ 3 }
  CPAddLiteral('__GNUC_MINOR__', '7');
  CPDefineOverflowBuiltins;
  CPAddLiteral('__GNUC_PATCHLEVEL__', '0');
  CPAddLiteral('__STDC__', '1');
  { -std= names the standard, as gcc reports it; pxx's own default stays C99
    (crtl ships C99 stdint/inttypes). feature-c-accept-rainydays-gcc-kernel-cflags }
  { C++ has no __STDC_VERSION__ (g++ defines none) }
  if Cxx17 then
  else if CGccStdVersion <> '' then
    CPAddLiteral('__STDC_VERSION__', CGccStdVersion)
  else if not CStdC89 then   { C90 has no __STDC_VERSION__ }
    CPAddLiteral('__STDC_VERSION__', '199901L');
  if CGccStrictAnsi then CPAddLiteral('__STRICT_ANSI__', '1');
  if Cxx17 and CxxGnuMode then begin
    CPAddLiteral('__GLIBCXX_TYPE_INT_N_0', '__int128');
    CPAddLiteral('__GLIBCXX_BITSIZE_INT_N_0', '128');
  end;
  { which `extern inline` this is, C90's GNU one or C99's. gmp.h asks for
    gnu_inline only under the second name: without it every object that
    included gmp.h exported its inlines (libgmp.a: multiple definitions).
    bug-c-gnuc-stdc-inline-is-not-defined }
  if CStdC89 then CPAddLiteral('__GNUC_GNU_INLINE__', '1')
  else CPAddLiteral('__GNUC_STDC_INLINE__', '1');
  { gcc: 0 under -ffreestanding. Only the gcc SPELLING sets it; pxx's own
    --freestanding keeps the 1 it always reported, so no existing build
    changes underneath. }
  if CGccHostedZero then
    CPAddLiteral('__STDC_HOSTED__', '0')
  else
    CPAddLiteral('__STDC_HOSTED__', '1');
  if CGccCmodelKernel then CPAddLiteral('__code_model_kernel__', '1');
  if CGccCmodelLarge then CPAddLiteral('__code_model_large__', '1');
  { -fno-rtti / -fno-exceptions: g++ then leaves __GXX_RTTI, __cpp_rtti,
    __EXCEPTIONS and __cpp_exceptions out, and the gxx15 predefs header
    tests these to do the same. googletest with -fno-rtti (leveldb's build)
    read GTEST_HAS_RTTI as 1 and called dynamic_cast on objects with no
    type_info: a crash at static initialization }
  if CxxNoRTTI then CPAddLiteral('__PXX_NO_RTTI__', '1');
  if CxxNoExceptions then CPAddLiteral('__PXX_NO_EXCEPTIONS__', '1');
  { <assert.h> on the system-library path: its impl (__pxx_assert_fail) is
    not pulled there and no libc exports it, so the header binds assert() to
    the libc's own __assert_fail instead (glibc and musl share its signature).
    NetBSD rumpuser's sp.c and bio.c, built --freestanding --system-libs.
    bug-c-assert-under-system-libs-imports-pxx-assert-fail }
  if CHeaderUsesSystemLib('assert') then
    CPAddLiteral('__PXX_SYSTEM_ASSERT__', '1');
  { <pthread.h> likewise: on the system path its bodies are libc's, and
    pthread_create/join must keep their own names rather than crtl's
    __pxx_crtl_* (rumpuser bio.c). bug-c-crtl-pthread-types-are-smaller-than-glibc-s }
  if CHeaderUsesSystemLib('pthread') then
    CPAddLiteral('__PXX_SYSTEM_PTHREAD__', '1');
  { <stdlib.h> likewise: glibc's atexit is NOT in libc.so but in the static
    libc_nonshared.a (`atexit(f)` is `__cxa_atexit(f, 0, __dso_handle)` there),
    so an import of atexit failed at load ("undefined symbol: atexit"). The
    header maps it onto __cxa_atexit, which libc.so exports.
    bug-c-system-libs-atexit-is-not-in-libc-so }
  if CHeaderUsesSystemLib('stdlib') then
    CPAddLiteral('__PXX_SYSTEM_STDLIB__', '1');
  { <signal.h> likewise: SIGRTMIN/SIGRTMAX are glibc's run-time values
    there (NPTL keeps 32 and 33, and its sigaction refuses them), crtl's
    kernel ones otherwise. feature-crtl-sigrtmin-and-sigrtmax }
  if CHeaderUsesSystemLib('signal') then
    CPAddLiteral('__PXX_SYSTEM_SIGNAL__', '1');
  { <time.h> and <math.h> likewise: crtl's names that are not the host libc's
    -- __crtl_time behind time(), isfinite and signbit as functions -- are
    spelled the host's way there (time, finite, __signbit), and <stdlib.h>
    carries static copies of the bit-builtin bodies (pxx/bitbuiltins.h).
    wlroots linked against glibc. bug-c-system-libs-objects-import-crtl-only-names }
  if CHeaderUsesSystemLib('time') then
    CPAddLiteral('__PXX_SYSTEM_TIME__', '1');
  if CHeaderUsesSystemLib('math') then
    CPAddLiteral('__PXX_SYSTEM_MATH__', '1');
  { The host C library's own functions (stem c) back crtl's declarations:
    where a struct crtl passes to them differs from the host's (struct stat
    and struct dirent on i386 glibc), the headers spell the host's layout and
    symbol. bug-crtl-stat-and-readdir-take-crtl-s-layout-to-i386-glibc }
  if CHeaderUsesSystemLib('unistd') then
    CPAddLiteral('__PXX_SYSTEM_LIBC__', '1');
  { Command-line `-D<name>[=<value>]` predefines, applied AFTER the built-ins so
    a `-D` overrides them (newest-wins lookup); then `-U<name>` removals last so
    an explicit undefine beats any define of the same name. `-D<name>` with no
    `=` defaults the value to `1` (cpp convention). }
  CPApplyCmdlineDefines;
  { Everything defined from here up belongs to the PROGRAM, not to the
    toolchain. Command-line -D stay visible to crtl (they are the closest thing
    to a build configuration); the program's own #define do not. }
  CPMUserBase := CPMCount;
  CPPathAtDepth[0] := DbgSrcName;
  CPFoundIdx[0] := -1; CPIncNextFrom := -1;      { -g: the translation unit itself }
  CPOutLine := 1;
  CPMarkFile := -1; CPMarkPath := #1'none'; CPMarkLine := 0; CPMarkOutLine := 1;
  { `-include <file>`: run each one as a real `#include "<file>"` line of its
    OWN synthetic source, ahead of the primary one. Not prepended to `src` --
    that is the obvious spelling and it is wrong, because it shifts every line
    number in the translation unit and the compiler would then report each
    diagnostic one line late per forced include. Here the primary source still
    starts at line 1 of itself. }
  { --shared-runtime forces pxx/shared_runtime.h, which is C declarations: in a
    .S source (CPAsmSource) it is not assembly and crtl's include directory is
    not searched there, so the unit failed ("not found"). Assembly has no
    runtime to share. libffi's unix64.S under the all-pxx replay.
    bug-gas-the-shared-runtime-header-is-forced-into-assembly }
  for i := 0 to CCmdIncludeCount - 1 do
    if (CCmdIncludeFile[i] <> '') and
       not (CPAsmSource and (CCmdIncludeFile[i] = 'pxx/shared_runtime.h')) then
    begin
      cmdInc := '#include "' + CCmdIncludeFile[i] + '"' + #10;
      { baseDir is EMPTY here, not the primary source's directory, because gcc
        resolves a `-include` operand against the WORKING DIRECTORY first and
        then the -I chain. The difference is not academic: a Makefile writes
        `-include include/autoconf.h` while compiling `libbb/copy_file.c`, and
        against the source's directory that is `libbb/include/autoconf.h`,
        which does not exist. busybox happens to survive the wrong rule because
        it also passes `-I.`; a project that does not would see the forced
        include silently fail to resolve. }
      CPProcessText(cmdInc, '', 0);
    end;
  { the _Complex layouts, at FILE scope before the first line: pulled lazily
    at the first line that mentioned _Complex, they landed wherever that line
    was -- inside a struct (`double _Complex z;` as a member made the struct
    80 bytes, gcc 24) or an enum (MicroPython's qstr enum, where
    MP_QSTR___complex__ matched a substring test).
    bug-c-the-complex-layouts-were-pulled-into-the-middle-of-a-declaration }
  if not CPAsmSource then CPMaybePullComplexTypes('_Complex', baseDir, 0);
  { the same for crtl's <stdarg.h> when the unit's own text names
    __builtin_va_list: pulled lazily at a mention inside a function body it
    landed inside that body ("undeclared identifier 'ap'"). Mentions that
    first come from a header stay lazy: headers name it in a file-scope
    typedef. bug-c-builtin-va-list-first-named-inside-a-function-body-pulls-stdarg-h-into-the-body }
  if CPMentionsBuiltinVaList(src) then CPMaybePullBuiltinVaList(src, baseDir, 0);
  CPProcessText(src, baseDir, 0);
  if CPCondCount <> 0 then Error('unterminated C conditional');
  SetLength(CPrepOut, CPrepOutLen);   { trim geometric spare capacity to the live length }
  src := CPrepOut;
end;


{ ---- the bit builtins under --freestanding -------------------------------

  cparser renames __builtin_ctzll and friends to __pxx_builtin_* functions that
  live in crtl (declared in stdlib.h, bodies auto-pulled from stdlib.c). A
  --freestanding object has neither: no stdlib.h on its include path and no
  crtl to link -- so Gibux's first __builtin_ctzll (fs/event.c) was "call to
  undeclared function". Here the translation unit gets its own copy instead:
  for each builtin it MENTIONS, a static prototype prefixed to line 1 (so no
  diagnostic's line number moves) and a static body appended at the end. A
  unit that mentions none is untouched. Same bodies as crtl's. }
function CFsBuiltinBody(const nm: AnsiString): AnsiString;
begin
  Result := '';
  if nm = 'clz32' then Result := 'int __pxx_builtin_clz32(unsigned int x){int n=0;if(x==0u)return 32;while(!(x&0x80000000u)){x<<=1;n++;}return n;}'
  else if nm = 'clz64' then Result := 'int __pxx_builtin_clz64(unsigned long long x){int n=0;if(x==0ull)return 64;while(!(x&0x8000000000000000ull)){x<<=1;n++;}return n;}'
  else if nm = 'ctz32' then Result := 'int __pxx_builtin_ctz32(unsigned int x){int n=0;if(x==0u)return 32;while(!(x&1u)){x>>=1;n++;}return n;}'
  else if nm = 'ctz64' then Result := 'int __pxx_builtin_ctz64(unsigned long long x){int n=0;if(x==0ull)return 64;while(!(x&1ull)){x>>=1;n++;}return n;}'
  else if nm = 'popcount32' then Result := 'int __pxx_builtin_popcount32(unsigned int x){int n=0;while(x){n+=(int)(x&1u);x>>=1;}return n;}'
  else if nm = 'popcount64' then Result := 'int __pxx_builtin_popcount64(unsigned long long x){int n=0;while(x){n+=(int)(x&1ull);x>>=1;}return n;}'
  else if nm = 'ffs32' then Result := 'int __pxx_builtin_ffs32(unsigned int x){int n=1;if(x==0u)return 0;while(!(x&1u)){x>>=1;n++;}return n;}'
  else if nm = 'ffs64' then Result := 'int __pxx_builtin_ffs64(unsigned long long x){int n=1;if(x==0ull)return 0;while(!(x&1ull)){x>>=1;n++;}return n;}'
  else if nm = 'parity32' then Result := 'int __pxx_builtin_parity32(unsigned int x){int n=0;while(x){n^=(int)(x&1u);x>>=1;}return n;}'
  else if nm = 'parity64' then Result := 'int __pxx_builtin_parity64(unsigned long long x){int n=0;while(x){n^=(int)(x&1ull);x>>=1;}return n;}'
  else if nm = 'bswap16' then Result := 'unsigned short __pxx_builtin_bswap16(unsigned short x){return (unsigned short)((x>>8)|(x<<8));}'
  else if nm = 'bswap32' then Result := 'unsigned int __pxx_builtin_bswap32(unsigned int x){return (x>>24)|((x>>8)&0xff00u)|((x<<8)&0xff0000u)|(x<<24);}'
  else if nm = 'bswap64' then Result := 'unsigned long long __pxx_builtin_bswap64(unsigned long long x){return ((unsigned long long)__pxx_builtin_bswap32((unsigned int)x)<<32)|__pxx_builtin_bswap32((unsigned int)(x>>32));}';
end;

{ A HOSTED unit normally gets these helpers from crtl: <stdlib.h> declares them
  and its stdlib.c body is auto-pulled. A hosted unit that includes no
  <stdlib.h> had neither -- NetBSD's rump code calls __builtin_ffs with no
  header at all -- and failed with "call to undeclared function". It now gets
  the same static copies as a --freestanding one, but ONLY for helpers whose
  crtl declaration is absent from the (already preprocessed) text: where
  <stdlib.h> was included, stdlib.c is auto-pulled and a static copy of the same
  name would collide with it. bug-c-builtin-needs-a-header-in-a-hosted-unit }
procedure CAddSspDecls(var src: AnsiString);
{ -fstack-protector-strong: the two names a protected epilogue references, the
  guard word and the failure call, declared on line 1 like the builtin
  prototypes (so no line number moves). gcc needs no declaration because it
  references them below the language; here they are ordinary C declarations so
  the object writer makes the guard an undefined data symbol and the call a
  relocated external call. A TU that declares or defines either itself (a
  kernel's panic path) just sees a compatible redeclaration.
  feature-c-stack-protector-strong-global-guard }
begin
  src := 'extern unsigned long __stack_chk_guard; void __stack_chk_fail(void); ' + src;
end;

procedure CAddBitBuiltins(var src: AnsiString; hosted: Boolean); forward;

procedure CAddFreestandingBuiltins(var src: AnsiString);
begin
  CAddBitBuiltins(src, False);
end;

function CPJoinLines(const s: AnsiString): AnsiString; forward;
procedure CAddHostedBuiltins(var src: AnsiString);
begin
  CAddBitBuiltins(src, True);
end;

{ gcc knows the library builtins (`__builtin_memcpy`, `__builtin_strlen`, ...)
  without any header: each means its library function, called through the
  standard prototype. cparser renames them to the plain names, which were then
  undeclared in a unit that includes no header -- NetBSD's sys/endian.h
  (be16enc) calls __builtin_memcpy that way. For each one the unit MENTIONS, the
  standard extern prototype goes on line 1 (no line number moves), so the call
  is an ordinary external call, as gcc emits it. A later <string.h> redeclares
  the same type, which C allows. }
{ EVERY `__builtin_<ident>` THE UNIT MENTIONS, IN ONE PASS. The two
  procedures below asked Pos() once per name they know -- 34 and 20 full scans
  of the preprocessed unit, which for a NetBSD driver is over a megabyte, and
  was a fifth of its compile (Rainyday 0050). Every question they ask is "does
  `__builtin_` + some identifier characters, maybe followed by one more
  character, occur", and an occurrence of that starts at an occurrence of
  `__builtin_`; so the identifier after each one, and the character after the
  identifier, answer all of them. Not left-anchored, exactly like Pos. }
var
  CBltIdents: array of AnsiString;
  CBltNexts: array of Char;
  CBltCount: Integer;

procedure CBuiltinMentions(const src: AnsiString);
var i, j, n, k: Integer; id: AnsiString; nx: Char; dup: Boolean;
begin
  CBltCount := 0;
  n := Length(src);
  i := 1;
  while i + 9 <= n do
  begin
    if (src[i] = '_') and (src[i + 1] = '_') and (src[i + 2] = 'b') and
       (src[i + 3] = 'u') and (src[i + 4] = 'i') and (src[i + 5] = 'l') and
       (src[i + 6] = 't') and (src[i + 7] = 'i') and (src[i + 8] = 'n') and
       (src[i + 9] = '_') then
    begin
      j := i + 10;
      while (j <= n) and (src[j] in ['A'..'Z', 'a'..'z', '0'..'9', '_']) do Inc(j);
      id := Copy(src, i + 10, j - i - 10);
      if j <= n then nx := src[j] else nx := #0;
      dup := False;
      for k := 0 to CBltCount - 1 do
        if (CBltNexts[k] = nx) and (CBltIdents[k] = id) then begin dup := True; Break; end;
      if not dup then
      begin
        if CBltCount >= Length(CBltIdents) then
        begin
          SetLength(CBltIdents, 2 * CBltCount + 16);
          SetLength(CBltNexts, 2 * CBltCount + 16);
        end;
        CBltIdents[CBltCount] := id;
        CBltNexts[CBltCount] := nx;
        Inc(CBltCount);
      end;
    end;
    Inc(i);
  end;
end;

function CBuiltinSaw(const id: AnsiString; nx: Char): Boolean;
{ `__builtin_` + id + nx occurs; nx = #0 means "anything after it, or nothing". }
var k: Integer;
begin
  Result := False;
  for k := 0 to CBltCount - 1 do
    if (CBltIdents[k] = id) and ((nx = #0) or (CBltNexts[k] = nx)) then
    begin Result := True; Exit; end;
end;

function CBuiltinSawPrefix(const pre: AnsiString): Boolean;
{ `__builtin_` + pre occurs, pre being identifier characters only. }
var k: Integer;
begin
  Result := False;
  for k := 0 to CBltCount - 1 do
    if Copy(CBltIdents[k], 1, Length(pre)) = pre then begin Result := True; Exit; end;
end;

{ The library functions below, beside the ones CAddLibBuiltinDecls names: gcc
  takes `__builtin_strstr` and the rest with no header. '' = not known; ';' = a
  function whose prototype needs a type of its header (FILE), so it is only
  renamed, and the header declares it.
  feature-c-library-builtins-without-a-header }
function CLibBltProto(const b: AnsiString): AnsiString;
const
  { '@' is the name's place }
  sigs: array[0..14] of AnsiString = (
    'int @(int);: putchar isdigit isalpha isspace isupper islower toupper tolower isalnum isprint ispunct isxdigit iscntrl isgraph isblank isascii toascii ',
    'int @(const char *);: puts ',
    'int @(const char *, ...);: printf scanf ',
    'int @(char *, const char *, ...);: sprintf ',
    'int @(char *, __typeof__(sizeof 0), const char *, ...);: snprintf ',
    'int @(const char *, const char *, ...);: sscanf execl execlp ',
    'void *@(void *, __typeof__(sizeof 0));: realloc ',
    'char *@(const char *, const char *);: strstr strpbrk ',
    '__typeof__(sizeof 0) @(const char *, const char *);: strspn strcspn ',
    'char *@(const char *);: strdup ',
    'char *@(char *, const char *);: stpcpy ',
    'char *@(char *, const char *, __typeof__(sizeof 0));: strncat stpncpy ',
    'char *@(const char *, __typeof__(sizeof 0));: strndup ',
    'void *@(void *, const void *, __typeof__(sizeof 0));: mempcpy ',
    'void @(int);: _exit _Exit ');
var k, p, e: Integer; s: AnsiString;
begin
  Result := '';
  if (b = '') or (Pos(' ', b) > 0) then Exit;
  { freestanding: no library to call; the ctype ones are static bodies
    (CStaticBltBody). Linux's ctype.h takes __builtin_isdigit once
    __has_builtin says yes, and vmlinux had no isdigit (boot attempt 30). }
  if FreestandingMode and (CStaticBltBody(b) <> '') then Exit;
  if (b = 'fprintf') or (b = 'vfprintf') or (b = 'fputs') or (b = 'fputc') or (b = 'putc') or
     (b = 'fwrite') or (b = 'vprintf') or (b = 'vsprintf') or (b = 'vscanf') or (b = 'vsscanf') or
     (b = 'fscanf') or (b = 'vfscanf') or (b = 'strftime') then
  begin Result := ';'; Exit; end;
  if b = 'strcasecmp' then begin Result := 'int strcasecmp(const char *, const char *);'; Exit; end;
  if b = 'strncasecmp' then
  begin Result := 'int strncasecmp(const char *, const char *, __typeof__(sizeof 0));'; Exit; end;
  if b = 'strnlen' then
  begin Result := '__typeof__(sizeof 0) strnlen(const char *, __typeof__(sizeof 0));'; Exit; end;
  if b = 'fork' then begin Result := 'int fork(void);'; Exit; end;
  for k := 0 to 14 do
  begin
    s := sigs[k];
    e := Pos(':', s);
    if Pos(' ' + b + ' ', Copy(s, e + 1, Length(s))) = 0 then Continue;
    p := Pos('@', s);
    Result := Copy(s, 1, p - 1) + b + Copy(s, p + 1, e - p - 1);
    Exit;
  end;
end;

{ `__builtin_` + b as a function of its own: a static body for the unit that
  names it, '' when there is none. }
function CStaticBltBody(const b: AnsiString): AnsiString;
var t, u, n, e: AnsiString;
begin
  Result := '';
  { the C locale's classes, for a freestanding unit (see CLibBltProto) }
  if FreestandingMode then
  begin
    e := '';
    if b = 'isdigit' then e := '(unsigned)c - 48u < 10u'
    else if b = 'isalpha' then e := '((unsigned)c | 32u) - 97u < 26u'
    else if b = 'isupper' then e := '(unsigned)c - 65u < 26u'
    else if b = 'islower' then e := '(unsigned)c - 97u < 26u'
    else if b = 'isalnum' then e := '((unsigned)c | 32u) - 97u < 26u || (unsigned)c - 48u < 10u'
    else if b = 'isxdigit' then e := '((unsigned)c | 32u) - 97u < 6u || (unsigned)c - 48u < 10u'
    else if b = 'isspace' then e := 'c == 32 || (unsigned)c - 9u < 5u'
    else if b = 'isblank' then e := 'c == 32 || c == 9'
    else if b = 'isprint' then e := '(unsigned)c - 32u < 95u'
    else if b = 'isgraph' then e := '(unsigned)c - 33u < 94u'
    else if b = 'iscntrl' then e := '(unsigned)c < 32u || c == 127'
    else if b = 'ispunct' then
      e := '(unsigned)c - 33u < 94u && !(((unsigned)c | 32u) - 97u < 26u || (unsigned)c - 48u < 10u)'
    else if b = 'isascii' then e := '(unsigned)c < 128u'
    else if b = 'toascii' then e := 'c & 127'
    else if b = 'toupper' then e := '(unsigned)c - 97u < 26u ? c - 32 : c'
    else if b = 'tolower' then e := '(unsigned)c - 65u < 26u ? c + 32 : c';
    if e <> '' then
    begin
      Result := 'int __builtin_' + b + '(int c) { return ' + e + '; }';
      Exit;
    end;
  end;
  if b = '__clear_cache' then
  begin
    { written code must reach the instruction side: gcc's libgcc does the same.
      x86 keeps the two coherent; an ESP has no cache before its IRAM }
    case TargetArch of
      TARGET_AARCH64:
        Result := 'void __builtin___clear_cache(void *a, void *b) { unsigned long c, d, i, p; ' +
          '__asm__ volatile("mrs %0, ctr_el0" : "=r"(c)); d = 4ul << ((c >> 16) & 15); i = 4ul << (c & 15); ' +
          'for (p = (unsigned long)a & -d; p < (unsigned long)b; p += d) __asm__ volatile("dc cvau, %0" : : "r"(p) : "memory"); ' +
          '__asm__ volatile("dsb ish" : : : "memory"); ' +
          'for (p = (unsigned long)a & -i; p < (unsigned long)b; p += i) __asm__ volatile("ic ivau, %0" : : "r"(p) : "memory"); ' +
          '__asm__ volatile("dsb ish\n\tisb" : : : "memory"); }';
      TARGET_ARM32:      { __ARM_NR_cacheflush }
        if not FreestandingMode then
          Result := 'void __builtin___clear_cache(void *a, void *b) { extern long __pxx_syscall(long, long, long, long, long, long, long); ' +
            '__pxx_syscall(0xf0002, (long)a, (long)b, 0, 0, 0, 0); }';
      TARGET_RISCV32:    { riscv_flush_icache }
        if not FreestandingMode then
          Result := 'void __builtin___clear_cache(void *a, void *b) { extern long __pxx_syscall(long, long, long, long, long, long, long); ' +
            '__pxx_syscall(259, (long)a, (long)b, 0, 0, 0, 0); }';
      TARGET_XTENSA:
        Result := 'void __builtin___clear_cache(void *a, void *b) { __asm__ volatile("isync" : : : "memory"); }';
    else
      Result := 'void __builtin___clear_cache(void *a, void *b) { (void)a; (void)b; }';
    end;
    Exit;
  end;
  { gcc 14's clzg, ctzg, popcountg and ffsg take a value of any width: the
    parser puts the width in front (CWidthBuiltin), clzg's and ctzg's second
    argument is the answer for 0 }
  if (b = 'clzg') or (b = 'ctzg') or (b = 'popcountg') or (b = 'ffsg') then
  begin
    if (TargetArch = TARGET_X86_64) or (TargetArch = TARGET_AARCH64) then t := 'unsigned __int128'
    else t := 'unsigned long long';
    n := '(unsigned long long)(v >> 32 >> 32)';
    if b = 'popcountg' then
      Result := 'int __pxx_popcountg(int w, ' + t + ' v) { return __builtin_popcountll((unsigned long long)v) + ' +
        '(w > 64 ? __builtin_popcountll(' + n + ') : 0); }'
    else if b = 'clzg' then
      Result := 'int __pxx_clzg(int w, ' + t + ' v, int z) { if (!v) return z; ' +
        'if (w > 64 && ' + n + ') return __builtin_clzll(' + n + '); return __builtin_clzll((unsigned long long)v) + w - 64; }'
    else if b = 'ctzg' then
      Result := 'int __pxx_ctzg(int w, ' + t + ' v, int z) { if (!v) return z; ' +
        'if (!(unsigned long long)v) return 64 + __builtin_ctzll(' + n + '); return __builtin_ctzll((unsigned long long)v); }'
    else
      Result := 'int __pxx_ffsg(int w, ' + t + ' v) { if (!v) return 0; ' +
        'if (!(unsigned long long)v) return 65 + __builtin_ctzll(' + n + '); return 1 + __builtin_ctzll((unsigned long long)v); }';
    Exit;
  end;
  { gcc's run-time processor test: cpuid each time, no table at start-up.
    AVX counts only when the system saves its registers (xgetbv) }
  if (b = 'cpu_init') or (b = 'cpu_supports') or (b = 'cpu_is') then
  begin
    if (TargetArch <> TARGET_X86_64) and (TargetArch <> TARGET_I386) then Exit;
    t := '__asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "0"(';
    if b = 'cpu_init' then Result := 'int __builtin_cpu_init(void) { return 0; }'
    else if b = 'cpu_is' then
      Result := 'int __builtin_cpu_is(const char *f) { unsigned a, b, c, d; ' + t + '0), "2"(0)); ' +
        'if (f[0] == ''i'' && f[1] == ''n'' && f[2] == ''t'' && f[3] == ''e'' && f[4] == ''l'' && !f[5]) return b == 0x756e6547; ' +
        'if (f[0] == ''a'' && f[1] == ''m'' && f[2] == ''d'' && !f[3]) return b == 0x68747541; return 0; }'
    else
      Result := 'int __builtin_cpu_supports(const char *f) { ' +
        'static const struct { char n[16]; unsigned char leaf, reg, bit, avx; } t[] = { ' +
        '{"cmov", 1, 3, 15, 0}, {"mmx", 1, 3, 23, 0}, {"sse", 1, 3, 25, 0}, {"sse2", 1, 3, 26, 0}, {"sse3", 1, 2, 0, 0}, ' +
        '{"pclmul", 1, 2, 1, 0}, {"ssse3", 1, 2, 9, 0}, {"fma", 1, 2, 12, 1}, {"sse4.1", 1, 2, 19, 0}, {"sse4.2", 1, 2, 20, 0}, ' +
        '{"movbe", 1, 2, 22, 0}, {"popcnt", 1, 2, 23, 0}, {"aes", 1, 2, 25, 0}, {"avx", 1, 2, 28, 1}, {"f16c", 1, 2, 29, 1}, ' +
        '{"rdrnd", 1, 2, 30, 0}, {"bmi", 7, 1, 3, 0}, {"avx2", 7, 1, 5, 1}, {"bmi2", 7, 1, 8, 0}, {"avx512f", 7, 1, 16, 2}, ' +
        '{"avx512dq", 7, 1, 17, 2}, {"adx", 7, 1, 19, 0}, {"avx512cd", 7, 1, 28, 2}, {"sha", 7, 1, 29, 0}, {"avx512bw", 7, 1, 30, 2}, ' +
        '{"avx512vl", 7, 1, 31, 2}, {"avx512vbmi", 7, 2, 1, 2}, {"vaes", 7, 2, 9, 1}, {"vpclmulqdq", 7, 2, 10, 1}, ' +
        '{"lzcnt", 129, 2, 5, 0}, {"sse4a", 129, 2, 6, 0}, {"xop", 129, 2, 11, 1}, {"fma4", 129, 2, 16, 1} }; ' +
        'unsigned a, b, c, d, i, k, m, x, y; ' +
        'for (i = 0; i < sizeof t / sizeof t[0]; i++) { for (k = 0; f[k] && f[k] == t[i].n[k]; k++) ; if (f[k] || t[i].n[k]) continue; ' +
        'k = t[i].leaf == 129 ? 0x80000001u : t[i].leaf; ' + t + 'k & 0x80000000u), "2"(0)); if (a < k) return 0; ' +
        'if (t[i].avx) { ' + t + '1), "2"(0)); if (!(c >> 27 & 1)) return 0; ' +
        '__asm__ volatile("xgetbv" : "=a"(x), "=d"(y) : "c"(0)); m = t[i].avx == 2 ? 0xe6 : 6; if ((x & m) != m) return 0; } ' +
        t + 'k), "2"(0)); m = t[i].reg == 1 ? b : t[i].reg == 2 ? c : d; return m >> t[i].bit & 1; } return 0; }';
    Exit;
  end;
  if b = 'bcmp' then
    Result := 'int __builtin_bcmp(const void *a, const void *b, __typeof__(sizeof 0) n) { const unsigned char *p = a, *q = b; ' +
      'while (n--) if (*p++ != *q++) return 1; return 0; }'
  else if b = 'bzero' then
    Result := 'void __builtin_bzero(void *a, __typeof__(sizeof 0) n) { unsigned char *p = a; while (n--) *p++ = 0; }'
  else if b = 'bcopy' then
    Result := 'void __builtin_bcopy(const void *a, void *b, __typeof__(sizeof 0) n) { const unsigned char *p = a; unsigned char *q = b; ' +
      'if (q <= p) while (n--) *q++ = *p++; else while (n--) q[n] = p[n]; }'
  else if b = 'index' then
    Result := 'char *__builtin_index(const char *s, int c) { for (;; s++) { if (*s == (char)c) return (char *)s; if (!*s) return 0; } }'
  else if b = 'rindex' then
    Result := 'char *__builtin_rindex(const char *s, int c) { const char *r = 0; for (;; s++) { if (*s == (char)c) r = s; if (!*s) return (char *)r; } }'
  else if b = 'ia32_rdtsc' then
  begin
    if (TargetArch = TARGET_X86_64) or (TargetArch = TARGET_I386) then
      Result := 'unsigned long long __builtin_ia32_rdtsc(void) { unsigned lo, hi; __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi)); ' +
        'return ((unsigned long long)hi << 32) | lo; }';
  end
  else if (b = 'powi') or (b = 'powif') then
  begin
    if b = 'powi' then t := 'double' else t := 'float';
    Result := t + ' __builtin_' + b + '(' + t + ' x, int n) { unsigned m = n < 0 ? 0u - (unsigned)n : (unsigned)n; ' +
      t + ' r = (m & 1) ? x : 1; while (m >>= 1) { x = x * x; if (m & 1) r *= x; } return n < 0 ? 1 / r : r; }';
  end
  else
  begin
    { clrsb and clang's addc/subc for int, long and long long }
    n := b; t := 'int';
    if Copy(n, Length(n) - 1, 2) = 'll' then begin t := 'long long'; n := Copy(n, 1, Length(n) - 2); end
    else if (n <> '') and (n[Length(n)] = 'l') then begin t := 'long'; n := Copy(n, 1, Length(n) - 1); end;
    u := 'unsigned ' + t;
    if n = 'clrsb' then
      Result := 'int __builtin_' + b + '(' + t + ' x) { int n = 0, w = 8 * (int)sizeof x - 1; ' + u + ' v = x < 0 ? ~(' + u + ')x : (' + u + ')x; ' +
        'while (n < w && !((v >> (w - 1 - n)) & 1)) n++; return n; }'
    else if n = 'addc' then
      Result := u + ' __builtin_' + b + '(' + u + ' x, ' + u + ' y, ' + u + ' c, ' + u + ' *o) { ' + u + ' s = x + y, r = s + c; ' +
        '*o = (s < x) | (r < s); return r; }'
    else if n = 'subc' then
      Result := u + ' __builtin_' + b + '(' + u + ' x, ' + u + ' y, ' + u + ' c, ' + u + ' *o) { ' + u + ' s = x - y, r = s - c; ' +
        '*o = (x < y) | (s < c); return r; }';
  end;
end;

procedure CAddLibBuiltinDecls(var src: AnsiString);
const N = 31;
  { abs/labs/llabs/imaxabs: systemd's ABS() is __builtin_imaxabs (gcc) or
    __builtin_llabs (clang), in units that need not include <stdlib.h> or
    <inttypes.h>. crtl's intmax_t is long long, so its prototype is spelled so. }
  nm: array[0..N - 1] of AnsiString = ('memcpy', 'memmove', 'memset', 'memcmp',
    'strlen', 'strcmp', 'strncmp', 'strcpy', 'strncpy', 'strchr', 'strrchr',
    'strcat', 'abort', 'exit', 'malloc', 'calloc', 'free',
    'abs', 'labs', 'llabs', 'imaxabs', 'memchr',
    { fabs/fabsf/fabsl: libstdc++'s std::abs (double) in bits/std_abs.h, in
      units that need not include <math.h> (llvm FileUtilities.cpp); fabsl
      is crtl's macro for fabs, so it calls fabs }
    'fabs', 'fabsf', 'fabsl',
    { ceil/floor and the f/l forms: libstdc++'s <cmath> std::ceil (cmake
      cmQtAutoGenerator.cxx); ceill and floorl are crtl's macros }
    'ceil', 'ceilf', 'ceill', 'floor', 'floorf', 'floorl');
  pr: array[0..N - 1] of AnsiString = (
    'void *memcpy(void *, const void *, __typeof__(sizeof 0));',
    'void *memmove(void *, const void *, __typeof__(sizeof 0));',
    'void *memset(void *, int, __typeof__(sizeof 0));',
    'int memcmp(const void *, const void *, __typeof__(sizeof 0));',
    '__typeof__(sizeof 0) strlen(const char *);',
    'int strcmp(const char *, const char *);',
    'int strncmp(const char *, const char *, __typeof__(sizeof 0));',
    'char *strcpy(char *, const char *);',
    'char *strncpy(char *, const char *, __typeof__(sizeof 0));',
    'char *strchr(const char *, int);',
    'char *strrchr(const char *, int);',
    'char *strcat(char *, const char *);',
    'void abort(void);',
    'void exit(int);',
    'void *malloc(__typeof__(sizeof 0));',
    'void *calloc(__typeof__(sizeof 0), __typeof__(sizeof 0));',
    'void free(void *);',
    'int abs(int);',
    'long labs(long);',
    'long long llabs(long long);',
    'long long imaxabs(long long);',
    'void *memchr(const void *, int, __typeof__(sizeof 0));',
    'double fabs(double);',
    'float fabsf(float);',
    'double fabs(double);',
    'double ceil(double);',
    'float ceilf(float);',
    'double ceil(double);',
    'double floor(double);',
    'float floorf(float);',
    'double floor(double);');
var k, w: Integer; protos, bodies, one, last: AnsiString;
begin
  if Pos('__builtin_', src) = 0 then Exit;
  CBuiltinMentions(src);
  protos := '';
  bodies := '';
  last := ' ';
  if CBuiltinSaw('trap', #0) and not CBuiltinSaw('abort', #0) then protos := 'void abort(void); ';
  for k := 0 to CBltCount - 1 do
    if (CBltNexts[k] in ['(', ' ']) and (Pos(' ' + CBltIdents[k] + ' ', last) = 0) then
    begin
      last := last + CBltIdents[k] + ' ';
      one := CLibBltProto(CBltIdents[k]);
      if one = ';' then one := ''
      else if one <> '' then protos := protos + one + ' '
      else
      begin
        one := CStaticBltBody(CBltIdents[k]);
        if one <> '' then
        begin
          w := Pos('{', one);
          protos := protos + 'static ' + Copy(one, 1, w - 1) + '; ';
          bodies := bodies + 'static ' + one + #10;
        end;
      end;
    end;
  for k := 0 to N - 1 do
    if CBuiltinSaw(nm[k], '(') or CBuiltinSaw(nm[k], ' ') then
      protos := protos + pr[k] + ' ';
  { crtl math.h's functions (CCrtlMathName), and the long double and
    CCrtlMathF float forms that call the double one }
  for k := 0 to CCrtlMathN - 1 do
    if CBuiltinSaw(CCrtlMathName[k], '(') or CBuiltinSaw(CCrtlMathName[k], ' ') or
       CBuiltinSaw(CCrtlMathName[k] + 'l', '(') or CBuiltinSaw(CCrtlMathName[k] + 'f', '(') then
      protos := protos + CCrtlMathProto[k] + ' ';
  for k := 0 to CCrtlMathLN - 1 do
    if CMathLIsReal(CCrtlMathL[k]) and
       (CBuiltinSaw(CCrtlMathL[k], '(') or CBuiltinSaw(CCrtlMathL[k], ' ')) then
      protos := protos + CLibmMathProto(CCrtlMathL[k]) + ' ';
  { ... and libm's }
  for k := 0 to CBltCount - 1 do
    if (CBltNexts[k] in ['(', ' ']) and CLibmBuiltin(CBltIdents[k]) then
      protos := protos + 'extern ' + CLibmMathProto(CBltIdents[k]) + ' ';
  if bodies <> '' then
  begin
    if CPHeaderImport then protos := protos + CPJoinLines(bodies)
    else src := src + #10 + bodies;
  end;
  if protos <> '' then src := protos + src;
end;

function CPJoinLines(const s: AnsiString): AnsiString;
var i: Integer;
begin
  Result := s;
  for i := 1 to Length(Result) do if Result[i] = #10 then Result[i] := ' ';
end;

procedure CAddBitBuiltins(var src: AnsiString; hosted: Boolean);
var fams: array[0..5] of AnsiString; f, w, k: Integer; nm, body, protos, bodies, lw: AnsiString;
    want: array[0..12] of Boolean; names: array[0..12] of AnsiString;
begin
  if Pos('__builtin_', src) = 0 then Exit;
  names[0] := 'clz32'; names[1] := 'clz64'; names[2] := 'ctz32'; names[3] := 'ctz64';
  names[4] := 'popcount32'; names[5] := 'popcount64'; names[6] := 'ffs32'; names[7] := 'ffs64';
  names[8] := 'parity32'; names[9] := 'parity64'; names[10] := 'bswap16'; names[11] := 'bswap32';
  names[12] := 'bswap64';
  for k := 0 to 12 do want[k] := False;
  fams[0] := 'clz'; fams[1] := 'ctz'; fams[2] := 'popcount'; fams[3] := 'ffs'; fams[4] := 'parity';
  fams[5] := 'bswap';
  lw := CLongWidthSuffix;
  CBuiltinMentions(src);
  { `__builtin_clz (x)` -- a space before the parenthesis is still a call
    (pixman-matrix.c writes it so) }
  for f := 0 to 4 do
  begin
    if CBuiltinSaw(fams[f], '(') or CBuiltinSaw(fams[f], ' ') then want[f * 2] := True;
    if CBuiltinSawPrefix(fams[f] + 'll') then want[f * 2 + 1] := True;
    if CBuiltinSaw(fams[f] + 'l', '(') or CBuiltinSaw(fams[f] + 'l', ' ') then
    begin
      if lw = '64' then want[f * 2 + 1] := True else want[f * 2] := True;
    end;
  end;
  if CBuiltinSaw('clzg', '(') or CBuiltinSaw('clzg', ' ') then want[1] := True;
  if CBuiltinSaw('ctzg', '(') or CBuiltinSaw('ctzg', ' ') or
     CBuiltinSaw('ffsg', '(') or CBuiltinSaw('ffsg', ' ') then want[3] := True;
  if CBuiltinSaw('popcountg', '(') or CBuiltinSaw('popcountg', ' ') then want[5] := True;
  if CBuiltinSawPrefix('bswap16') then want[10] := True;
  if CBuiltinSawPrefix('bswap32') then want[11] := True;
  if CBuiltinSawPrefix('bswap64') then begin want[11] := True; want[12] := True; end;
  { hosted: crtl's declaration in the text means stdlib.h is in and its body
    is auto-pulled -- no copy (see the note above CAddFreestandingBuiltins) }
  if hosted and not CPHeaderImport then   { an import never compiles stdlib.c's bodies }
    for k := 0 to 12 do
      if want[k] and (Pos('__pxx_builtin_' + names[k] + '(', src) > 0) then want[k] := False;
  protos := '';
  bodies := '';
  for k := 0 to 12 do
    if want[k] then
    begin
      body := CFsBuiltinBody(names[k]);
      w := Pos('{', body);
      protos := protos + 'static ' + Copy(body, 1, w - 1) + '; ';
      bodies := bodies + 'static ' + body + #10;
    end;
  if protos = '' then Exit;
  { a header import compiles a call as an import unless the body came first
    bug-c-header-import-sdl-endian-bswap32-refused-as-dynamic-import }
  if CPHeaderImport then src := CPJoinLines(protos + bodies) + src
  else src := protos + src + #10 + bodies;
  nm := '';
end;

{ ---- gcc __sync_* / __atomic_* helper bodies ----------------------------

  feature-c-sync-and-atomic-builtins. cparser (CAtomicRewrite) renames each
  builtin to __pxx_a_<op>_<N>. A translation unit that mentions __sync_ or
  __atomic_ gets the whole helper set: static prototypes on line 1 (so no
  line number moves) and static bodies at the end. That holds for hosted and
  --freestanding builds alike, since a kernel has no crtl to pull them from.

  The 4- and 8-byte cores sit on the __pxx_atomic_* intrinsics (AN_ATOMIC).
  The 1- and 2-byte cores run a compare-and-swap loop on the aligned 4-byte
  word that contains the object. Every target with IR_ATOMIC is little-endian,
  which the shift assumes. All other operations are compare-and-swap loops
  over the core: <op> 0 add, 1 sub, 2 or, 3 and, 4 xor, 5 nand, 6 exchange,
  7 load. On ILP32 targets (i386, arm32), whose backends have no 64-bit
  IR_ATOMIC, the 8-byte compare-and-swap runs under a spinlock taken with the
  4-byte one -- one of 64, chosen by address, as libatomic does -- so 8-byte
  operations are atomic with respect to each other, and
  __atomic_is_lock_free(8) answers 0 there.
  feature-c-8-byte-atomics-on-32-bit-targets }
function CAtomSubst(const s, key, val: AnsiString): AnsiString;
var i: Integer;
begin
  Result := '';
  i := 1;
  while i <= Length(s) do
  begin
    if (s[i] = key[1]) and (Copy(s, i, Length(key)) = key) then
    begin
      Result := Result + val;
      i := i + Length(key);
    end
    else
    begin
      Result := Result + s[i];
      Inc(i);
    end;
  end;
end;

function CAtomicWidthBodies(n: Integer): AnsiString;
var t, m, fm, core, fast: AnsiString;
begin
  case n of
    1: begin t := 'unsigned char'; m := '0xFFULL'; fm := '0xFFu'; end;
    2: begin t := 'unsigned short'; m := '0xFFFFULL'; fm := '0xFFFFu'; end;
    4: begin t := 'unsigned int'; m := '0xFFFFFFFFULL'; fm := ''; end;
  else begin t := 'unsigned long long'; m := '0xFFFFFFFFFFFFFFFFULL'; fm := ''; end;
  end;
  if n = 4 then
  begin
    core := 'unsigned long long __pxx_a_cas_@N(volatile void *p, unsigned long long e, unsigned long long d)'
          + '{return (unsigned int)__pxx_atomic_cas32((void *)p, (long long)(unsigned int)e, (long long)(unsigned int)d);}';
    fast := 'if(op==7){op=0;v=0;}'
          + 'if(op==0){o=(unsigned int)__pxx_atomic_add32((void *)p,(long long)(unsigned int)v);'
          + 'n=(o+v)&@M;return retnew?n:o;}'
          + 'if(op==6){o=(unsigned int)__pxx_atomic_xchg32((void *)p,(long long)(unsigned int)v);'
          + 'return retnew?(v&@M):o;}';
  end
  else if (n = 8) and (TARGET_PTR_SIZE < 8) then
  begin
    core := 'volatile unsigned int *__pxx_a_lk8(volatile void *p)'
          + '{static volatile unsigned int lk[64];return &lk[((unsigned long)p>>3)&63UL];}' + #10
          + 'unsigned long long __pxx_a_cas_@N(volatile void *p, unsigned long long e, unsigned long long d)'
          + '{volatile unsigned int *l=__pxx_a_lk8(p);unsigned long long o;'
          + 'while((unsigned int)__pxx_atomic_cas32((void *)l,0,1)!=0){}'
          + 'o=*(volatile unsigned long long *)p;if(o==e)*(volatile unsigned long long *)p=d;'
          + '__pxx_atomic_xchg32((void *)l,0);return o;}';
    fast := '';
  end
  else if n = 8 then
  begin
    core := 'unsigned long long __pxx_a_cas_@N(volatile void *p, unsigned long long e, unsigned long long d)'
          + '{return (unsigned long long)__pxx_atomic_cas64((void *)p, (long long)e, (long long)d);}';
    fast := 'if(op==7){op=0;v=0;}'
          + 'if(op==0){o=(unsigned long long)__pxx_atomic_add64((void *)p,(long long)v);'
          + 'n=o+v;return retnew?n:o;}'
          + 'if(op==6){o=(unsigned long long)__pxx_atomic_xchg64((void *)p,(long long)v);'
          + 'return retnew?v:o;}';
  end
  else
  begin
    core := 'unsigned long long __pxx_a_cas_@N(volatile void *p, unsigned long long e, unsigned long long d)'
          + '{unsigned long a=(unsigned long)p;unsigned int *w=(unsigned int *)(a&~3UL);'
          + 'int sh=(int)(a&3UL)*8;unsigned int m=@FM<<sh;unsigned int old,cur,nw;'
          + 'for(;;){old=*(volatile unsigned int *)w;cur=(old&m)>>sh;'
          + 'if(cur!=((unsigned int)e&@FM))return cur;'
          + 'nw=(old&~m)|(((unsigned int)d&@FM)<<sh);'
          + 'if((unsigned int)__pxx_atomic_cas32((void *)w,(long long)old,(long long)nw)==old)return cur;}}';
    fast := '';
  end;
  Result := core + #10
    + 'unsigned long long __pxx_a_rmw_@N(volatile void *p, unsigned long long v, int mo, int op, int retnew)'
    + '{unsigned long long o,n;' + fast
    + 'do{o=(unsigned long long)*(volatile @T *)p;n=__pxx_a_op(o,v,op)&@M;}'
    + 'while(__pxx_a_cas_@N(p,o,n)!=o);return retnew?n:o;}' + #10
    + 'int __pxx_a_bcas_@N(volatile void *p, unsigned long long e, unsigned long long d)'
    + '{return __pxx_a_cas_@N(p,e,d)==(e&@M);}' + #10
    + 'int __pxx_a_cmpx_@N(volatile void *p, void *ep, unsigned long long d, int weak, int so, int fo)'
    + '{unsigned long long e=(unsigned long long)*(@T *)ep;unsigned long long o=__pxx_a_cas_@N(p,e,d);'
    + 'if(o==e)return 1;*(@T *)ep=(@T)o;return 0;}' + #10
    + 'int __pxx_a_cmpxp_@N(volatile void *p, void *ep, void *dp, int weak, int so, int fo)'
    + '{return __pxx_a_cmpx_@N(p,ep,(unsigned long long)*(@T *)dp,weak,so,fo);}' + #10
    + 'void __pxx_a_loadp_@N(volatile void *p, void *rp, int mo)'
    + '{*(@T *)rp=(@T)__pxx_a_rmw_@N(p,0,mo,7,0);}' + #10
    + 'void __pxx_a_storep_@N(volatile void *p, void *vp, int mo)'
    + '{__pxx_a_rmw_@N(p,(unsigned long long)*(@T *)vp,mo,6,0);}' + #10
    + 'void __pxx_a_xchgp_@N(volatile void *p, void *vp, void *rp, int mo)'
    + '{*(@T *)rp=(@T)__pxx_a_rmw_@N(p,(unsigned long long)*(@T *)vp,mo,6,0);}' + #10;
  Result := CAtomSubst(Result, '@N', AIntToStr(n));
  Result := CAtomSubst(Result, '@T', t);
  Result := CAtomSubst(Result, '@M', m);
  if fm <> '' then Result := CAtomSubst(Result, '@FM', fm);
end;

{ The __pxx_ovf helper behind the overflow builtins on targets without
  __int128 (CPDefineOverflowBuiltins), appended as a static function when the
  expanded source calls it, with its prototype in front, as the atomic
  helpers are. op 0 add, 1 sub, 2 mul; (au, an) and (bu, bn) are magnitude
  and sign; rsz and rs the result type's size and signedness. Returns 1 when
  the exact result does not fit, and *w = its low 64 bits, two's complement. }
procedure CAddOverflowHelpers(var src: AnsiString);
const
  proto = 'static int __pxx_ovf(int op, unsigned long long au, int an, unsigned long long bu, int bn, int rsz, int rs, unsigned long long *w);';
begin
  if Pos('__pxx_ovf16(', src) > 0 then
  begin
    src := 'static int __pxx_ovf16(int op, unsigned __int128 a, int an, unsigned __int128 b, int bn, int rsz, int rs, unsigned __int128 *w); ' +
      src + #10 +
      'static int __pxx_ovf16(int op, unsigned __int128 a, int an, unsigned __int128 b, int bn, int rsz, int rs, unsigned __int128 *w)' + #10 +
      '{ unsigned __int128 m; int o = 0, neg;' + #10 +
      '  if (an) a = -a; if (bn) b = -b;' + #10 +
      '  if (op == 1) bn = b ? !bn : 0;' + #10 +
      '  if (op == 2) { m = a * b; o = a && b && m / a != b; neg = an ^ bn; }' + #10 +
      '  else if (an == bn) { m = a + b; o = m < a; neg = an; }' + #10 +
      '  else if (a >= b) { m = a - b; neg = an; }' + #10 +
      '  else { m = b - a; neg = bn; }' + #10 +
      '  if (!m && !o) neg = 0;' + #10 +
      '  *w = neg ? -m : m;' + #10 +
      '  if (o) return 1;' + #10 +
      '  if (rs) return neg ? m > (unsigned __int128)1 << (rsz * 8 - 1) : m >= (unsigned __int128)1 << (rsz * 8 - 1);' + #10 +
      '  if (neg) return 1;' + #10 +
      '  return rsz < 16 && m >> (rsz * 8) != 0;' + #10 +
      '}' + #10;
  end;
  if Pos('__pxx_ovf(', src) = 0 then Exit;
  src := proto + ' ' + src + #10 +
    'static int __pxx_ovf(int op, unsigned long long au, int an, unsigned long long bu, int bn, int rsz, int rs, unsigned long long *w)' + #10 +
    '{ unsigned long long hi = 0, lo, a0, a1, b0, b1, p00, p01, p10, mid, lim; int neg;' + #10 +
    '  if (op == 1) bn = bu ? !bn : 0;' + #10 +
    '  if (op == 2) {' + #10 +
    '    a0 = au & 0xffffffffULL; a1 = au >> 32; b0 = bu & 0xffffffffULL; b1 = bu >> 32;' + #10 +
    '    p00 = a0 * b0; p01 = a0 * b1; p10 = a1 * b0;' + #10 +
    '    mid = (p00 >> 32) + (p01 & 0xffffffffULL) + (p10 & 0xffffffffULL);' + #10 +
    '    lo = (p00 & 0xffffffffULL) | (mid << 32);' + #10 +
    '    hi = a1 * b1 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);' + #10 +
    '    neg = an ^ bn;' + #10 +
    '  } else if (an == bn) { lo = au + bu; hi = lo < au; neg = an; }' + #10 +
    '  else if (au >= bu) { lo = au - bu; neg = an; }' + #10 +
    '  else { lo = bu - au; neg = bn; }' + #10 +
    '  if (lo == 0 && hi == 0) neg = 0;' + #10 +
    '  *w = neg ? 0ULL - lo : lo;' + #10 +
    '  if (hi) return 1;' + #10 +
    '  if (rs) { lim = 1ULL << (rsz * 8 - 1); return neg ? lo > lim : lo >= lim; }' + #10 +
    '  if (neg) return 1;' + #10 +
    '  return rsz < 8 && lo > (1ULL << (rsz * 8)) - 1;' + #10 +
    '}' + #10;
end;

procedure CAddAtomicBuiltins(var src: AnsiString);
var all, line, protos, bodies, maxw: AnsiString; i, j, w, n: Integer;
begin
  if (Pos('__sync_', src) = 0) and (Pos('__atomic_', src) = 0) then Exit;
  if not ((TargetArch = TARGET_X86_64) or (TargetArch = TARGET_AARCH64)
          or (TargetArch = TARGET_I386) or (TargetArch = TARGET_ARM32)) then Exit;
  if TARGET_PTR_SIZE >= 8 then maxw := '8' else maxw := '4';
  all := 'unsigned long long __pxx_a_op(unsigned long long o, unsigned long long v, int op)'
       + '{switch(op){case 0:return o+v;case 1:return o-v;case 2:return o|v;case 3:return o&v;'
       + 'case 4:return o^v;case 5:return ~(o&v);case 6:return v;default:return o;}}' + #10;
  n := 1;
  while n <= 8 do
  begin
    all := all + CAtomicWidthBodies(n);
    n := n * 2;
  end;
  all := all
       + 'int __pxx_a_tas(volatile void *p, int mo){return __pxx_a_rmw_1(p,1,mo,6,0)!=0;}' + #10
       + 'void __pxx_a_fence(int mo){volatile int t=0;__pxx_atomic_cas32((void *)&t,0,0);}' + #10
       + 'int __pxx_a_lockfree(unsigned long sz, const volatile void *p)'
       + '{return sz==1||sz==2||sz==4||sz==' + maxw + ';}' + #10;
  protos := '';
  bodies := '';
  i := 1;
  while i <= Length(all) do
  begin
    j := i;
    while (j <= Length(all)) and (all[j] <> #10) do Inc(j);
    line := Copy(all, i, j - i);
    if line <> '' then
    begin
      w := Pos('{', line);
      protos := protos + 'static ' + Copy(line, 1, w - 1) + '; ';
      bodies := bodies + 'static ' + line + #10;
    end;
    i := j + 1;
  end;
  src := protos + src + #10 + bodies;
end;
