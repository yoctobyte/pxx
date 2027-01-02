{ SPDX-License-Identifier: MPL-2.0 }
{ ===== C Lexer ===== }

procedure CLexLineMarker; forward;   { defined below in this file, used above its definition (regression-fpc-seed-drift-b1976-stale) }

var CLexImag: Boolean = False;       { the float literal just read had an i/j suffix }
    CLexFloatN: Boolean = False;      { map the _FloatN names (__GNUC__ >= 7 claimed) }
    CLexPendingDouble: Boolean = False;

function CPathIsUserC(const path: AnsiString): Boolean; forward;   { cpreproc.inc }

function CKeyword(const s: AnsiString): TTokenKind;
begin
  Result := tkIdent;
  case Length(s) of
    2: begin
      if (s[1]='i') and (s[2]='f') then Result := tkIf;
      if (s[1]='d') and (s[2]='o') then Result := tkDo;
    end;
    3: begin
      if (s[1]='i') and (s[2]='n') and (s[3]='t') then Result := tkInteger_T;
      if (s[1]='f') and (s[2]='o') and (s[3]='r') then Result := tkFor;
    end;
    4: begin
      if (s[1]='c') and (s[2]='h') and (s[3]='a') and (s[4]='r') then Result := tkChar_T;
      if (s[1]='v') and (s[2]='o') and (s[3]='i') and (s[4]='d') then Result := tkCVoid;
      if (s[1]='e') and (s[2]='l') and (s[3]='s') and (s[4]='e') then Result := tkElse;
      if (s[1]='l') and (s[2]='o') and (s[3]='n') and (s[4]='g') then Result := tkCLong;
    end;
    5: begin
      if (s[1]='w') and (s[2]='h') and (s[3]='i') and (s[4]='l') and (s[5]='e') then Result := tkWhile;
      if (s[1]='s') and (s[2]='h') and (s[3]='o') and (s[4]='r') and (s[5]='t') then Result := tkCShort;
      if (s[1]='c') and (s[2]='o') and (s[3]='n') and (s[4]='s') and (s[5]='t') then Result := tkConst;
      if (s[1]='b') and (s[2]='r') and (s[3]='e') and (s[4]='a') and (s[5]='k') then Result := tkBreak;
      if (s[1]='f') and (s[2]='l') and (s[3]='o') and (s[4]='a') and (s[5]='t') then Result := tkCFloat;
      if (s[1]='_') and (s[2]='B') and (s[3]='o') and (s[4]='o') and (s[5]='l') then Result := tkCBool;
    end;
    6: begin
      if (s[1]='r') and (s[2]='e') and (s[3]='t') and (s[4]='u') and (s[5]='r') and (s[6]='n') then Result := tkExit;
      if (s[1]='s') and (s[2]='t') and (s[3]='r') and (s[4]='u') and (s[5]='c') and (s[6]='t') then Result := tkRecord;
      if (s[1]='s') and (s[2]='i') and (s[3]='g') and (s[4]='n') and (s[5]='e') and (s[6]='d') then Result := tkCSigned;
      if (s[1]='d') and (s[2]='o') and (s[3]='u') and (s[4]='b') and (s[5]='l') and (s[6]='e') then Result := tkCDouble;
    end;
    8: begin
      if (s[1]='u') and (s[2]='n') and (s[3]='s') and (s[4]='i') and (s[5]='g') and (s[6]='n') and (s[7]='e') and (s[8]='d') then Result := tkCUnsigned;
      if (s[1]='c') and (s[2]='o') and (s[3]='n') and (s[4]='t') and (s[5]='i') and (s[6]='n') and (s[7]='u') and (s[8]='e') then Result := tkContinue;
    end;
  end;
end;

function CStrContains(const s, sub: AnsiString): Boolean;
var i, j: Integer;
    match: Boolean;
begin
  Result := False;
  if Length(sub) = 0 then Exit;
  if Length(s) < Length(sub) then Exit;
  for i := 1 to Length(s) - Length(sub) + 1 do
  begin
    match := True;
    for j := 1 to Length(sub) do
    begin
      if s[i + j - 1] <> sub[j] then
      begin
        match := False;
        Break;
      end;
    end;
    if match then
    begin
      Result := True;
      Exit;
    end;
  end;
end;

{ The constant argument of `aligned(...)` in a lowercased attribute text, from
  position j (just past the `(`): an integer literal, `sizeof(T)` /
  `__alignof__(T)` of a scalar type, a parenthesised one, or a product of
  those. 0 when it is anything else. The preprocessor has already run, so this
  is what a macro like busybox's `ALIGNED(sizeof(long))` expands to. Reading
  only digits made that 0, and an alignment of 0 marks the struct body not
  simple -- the WHOLE struct went opaque and every member access read 4 bytes
  at offset 0: busybox bzip2's EState passed a truncated address as
  s->crc32table and crashed (reported by a Nodisx session).
  bug-c-an-aligned-attribute-with-a-sizeof-argument-makes-the-struct-opaque }
{ aligned(N) shares its token word with other attributes and has 16 bits. N is
  a power of two, so one that does not fit is kept as $8000 + its exponent. }
function CAttrAlignEncode(n: Integer): Integer;
var k: Integer;
begin
  Result := n;
  if (n < 65536) then Exit;
  k := 16;
  while (k < 30) and ((1 shl k) < n) do Inc(k);
  Result := $8000 or k;
end;

{ An aligned(...) argument the lexer cannot evaluate because it names a
  struct (`__aligned__(sizeof(struct __call_single_data))`, Linux's
  call_single_data_t): kept as text, its value $8040 + id, and evaluated
  when the parser first asks (CAttrAlignOf), with the parser's types
  (CAttrParserTypeSize). }
const CATTR_PEND_BASE = $8040;
var
  CAttrPendText: array of AnsiString;
  CAttrPendVal: array of Integer;
  CAttrPendCount: Integer;
  CAttrAtParseTime: Boolean;   { CAttrAlignExprAt may ask the parser about a type }
  CAttrAlignNeedsParser: Boolean;   { the expression names something only the parser knows (an enum constant) }

function CAttrParserTypeSize(const ty: AnsiString; isAlign: Boolean): Integer; forward;
function CAttrParserConst(const nm: AnsiString; var v: Integer): Boolean; forward;
function CAttrAlignExprAt(const s: AnsiString; var j: Integer): Integer; forward;

function CAttrPendResolve(id: Integer): Integer;
var j, v: Integer; t: AnsiString;
begin
  if CAttrPendVal[id] > 0 then
  begin
    Result := CAttrPendVal[id];
    Exit;
  end;
  t := CAttrPendText[id];
  j := 1;
  CAttrAtParseTime := True;
  v := CAttrAlignExprAt(t, j);
  CAttrAtParseTime := False;
  while (j <= Length(t)) and (t[j] in [' ', #9, #10, #13]) do Inc(j);
  if (v <= 0) or (j <= Length(t)) then
  begin
    Warn('C: cannot evaluate the argument of __attribute__((aligned(...))) in "(' +
         t + ')"; using the target''s biggest alignment');
    if TargetArch = TARGET_ARM32 then v := 8 else v := 16;
  end;
  CAttrPendVal[id] := v;
  Result := v;
end;

function CAttrAlignOf(w: Integer): Integer;
begin
  Result := w and $FFFF;
  if (Result >= CATTR_PEND_BASE) and (Result - CATTR_PEND_BASE < CAttrPendCount) then
    Result := CAttrPendResolve(Result - CATTR_PEND_BASE)
  else if (Result > $8000) and (Result <= $8000 + 30) then Result := 1 shl (Result and 31);
end;

{ Scalar typedefs the lexer has read (`typedef unsigned long kernel_ulong_t;`,
  `typedef __u32 u32;`), so an attribute argument naming one --
  Linux's aligned(sizeof(kernel_ulong_t)), __aligned__(__alignof__(u32)) --
  is evaluated here, where the parser's types do not exist yet. It fell back
  to 16 where gcc lays out 8 and 4. }
var
  CLexTdName: array of AnsiString;
  CLexTdSize, CLexTdAlign: array of Integer;
  CLexTdCount: Integer;

function CLexTypedefIdx(const name: AnsiString): Integer;
var q, c, hit: Integer; same: Boolean; a, b: Char;
begin
  Result := -1;
  for q := CLexTdCount - 1 downto 0 do
    if CLexTdName[q] = name then
    begin
      Result := q;
      Exit;
    end;
  { An attribute's text arrives lowercased (`aligned(sizeof(elf32_word))`,
    Linux's ELFNOTE), the noted name does not: match regardless of case,
    when every name that matches so has one size and alignment. }
  hit := -1;
  for q := CLexTdCount - 1 downto 0 do
    if Length(CLexTdName[q]) = Length(name) then
    begin
      same := True;
      for c := 1 to Length(name) do
      begin
        a := CLexTdName[q][c]; b := name[c];
        if (a >= 'A') and (a <= 'Z') then a := Chr(Ord(a) + 32);
        if (b >= 'A') and (b <= 'Z') then b := Chr(Ord(b) + 32);
        if a <> b then begin same := False; Break; end;
      end;
      if same then
      begin
        if (hit >= 0) and ((CLexTdSize[q] <> CLexTdSize[hit]) or (CLexTdAlign[q] <> CLexTdAlign[hit])) then Exit;
        if hit < 0 then hit := q;
      end;
    end;
  Result := hit;
end;

{ at a `;`: `typedef W... NAME ;` of plain words (no star, paren, bracket or brace) is noted with
  the size and alignment those words give }
procedure CLexNoteTypedef(semi: Integer);
var q, k, sz, al: Integer; words, t: AnsiString;
begin
  if (semi < 3) or (Tokens[semi - 1].Kind <> tkIdent) then Exit;
  q := semi - 2;
  words := '';
  while (q >= 0) and (semi - q <= 8) do
  begin
    { the type keywords are kinds of their own, with no text }
    case Tokens[q].Kind of
      tkCShort: t := 'short';
      tkCLong: t := 'long';
      tkCSigned: t := 'signed';
      tkCUnsigned: t := 'unsigned';
      tkCFloat: t := 'float';
      tkCDouble: t := 'double';
      tkConst: t := 'const';
      tkInteger_T: t := 'int';
      tkChar_T: t := 'char';
    else
      if Tokens[q].SLen <= 0 then Exit;
      t := GetTokenStrFromRaw(Tokens[q].SOffset, Tokens[q].SLen);
    end;
    if t = 'typedef' then Break;
    for k := 1 to Length(t) do
      if not (t[k] in ['a'..'z', 'A'..'Z', '0'..'9', '_']) then Exit;
    if (t = 'struct') or (t = 'union') or (t = 'enum') then Exit;
    words := t + ' ' + words;
    Dec(q);
  end;
  if (q < 0) or (semi - q > 8) or (words = '') then Exit;
  t := 'sizeof(' + words + ')';
  k := 1;
  sz := CAttrAlignExprAt(t, k);
  t := '__alignof__(' + words + ')';
  k := 1;
  al := CAttrAlignExprAt(t, k);
  if (sz <= 0) or (al <= 0) then Exit;
  if CLexTdCount >= Length(CLexTdName) then
  begin
    SetLength(CLexTdName, CLexTdCount * 2 + 64);
    SetLength(CLexTdSize, CLexTdCount * 2 + 64);
    SetLength(CLexTdAlign, CLexTdCount * 2 + 64);
  end;
  CLexTdName[CLexTdCount] := GetTokenStrFromRaw(Tokens[semi - 1].SOffset, Tokens[semi - 1].SLen);
  CLexTdSize[CLexTdCount] := sz;
  CLexTdAlign[CLexTdCount] := al;
  Inc(CLexTdCount);
end;

function CAttrAlignExprAt(const s: AnsiString; var j: Integer): Integer;
var f, k: Integer; w, ty: AnsiString; ptrSz, depth: Integer; isAlign: Boolean;

  procedure SkipWs;
  begin
    while (j <= Length(s)) and (s[j] in [' ', #9, #10, #13]) do Inc(j);
  end;

  function Factor: Integer;
  var q: Integer;
  begin
    Result := 0;
    SkipWs;
    if j > Length(s) then Exit;
    if s[j] = '(' then
    begin
      Inc(j);
      Result := CAttrAlignExprAt(s, j);
      SkipWs;
      if (j <= Length(s)) and (s[j] = ')') then Inc(j) else Result := 0;
      Exit;
    end;
    if s[j] in ['0'..'9'] then
    begin
      if (j < Length(s)) and (s[j] = '0') and (s[j+1] = 'x') then
      begin
        j := j + 2;
        while (j <= Length(s)) and (s[j] in ['0'..'9', 'a'..'f']) do
        begin
          if s[j] in ['0'..'9'] then Result := Result * 16 + Ord(s[j]) - Ord('0')
          else Result := Result * 16 + Ord(s[j]) - Ord('a') + 10;
          Inc(j);
        end;
      end
      else
        while (j <= Length(s)) and (s[j] in ['0'..'9']) do
        begin
          Result := Result * 10 + Ord(s[j]) - Ord('0');
          Inc(j);
        end;
      while (j <= Length(s)) and (s[j] in ['u', 'l']) do Inc(j);
      Exit;
    end;
    { sizeof / _Alignof / __alignof__ / __alignof of a scalar type name }
    w := '';
    while (j <= Length(s)) and (s[j] in ['a'..'z', '0'..'9', '_']) do
    begin
      AppendChar(w, s[j]);
      Inc(j);
    end;
    if (w <> 'sizeof') and (w <> '_alignof') and (w <> '__alignof__') and (w <> '__alignof') then
    begin
      { a NAME: an enum constant, `aligned(1 << WORK_STRUCT_PWQ_SHIFT)` on
        Linux's struct pool_workqueue. Read as 0 it made the shift 1, and the
        struct kept its natural alignment 8 where gcc's is 256: init_pwq's
        BUG_ON on the low pointer bits fired at boot. The lexer cannot know
        it, so the expression goes to the parser (CAttrAlignNeedsParser);
        there the name is looked up, case folded as the text is }
      if (w <> '') and CAttrAtParseTime then
      begin
        if CAttrParserConst(w, k) then
        begin
          Result := k;
          Exit;
        end;
      end;
      if w <> '' then CAttrAlignNeedsParser := True;
      Exit;
    end;
    isAlign := w <> 'sizeof';
    SkipWs;
    if (j > Length(s)) or (s[j] <> '(') then Exit;
    Inc(j);
    ty := '';
    depth := 1;
    while (j <= Length(s)) and (depth > 0) do
    begin
      if s[j] = '(' then Inc(depth)
      else if s[j] = ')' then Dec(depth);
      if depth > 0 then AppendChar(ty, s[j]);
      Inc(j);
    end;
    if (TargetArch = TARGET_X86_64) or (TargetArch = TARGET_AARCH64) then ptrSz := 8 else ptrSz := 4;
    if CStrContains(ty, '*') then begin Result := ptrSz; Exit; end;
    { one word that is a typedef the lexer noted (CLexNoteTypedef) }
    w := ty;
    while (w <> '') and (w[1] in [' ', #9, #10, #13]) do w := Copy(w, 2, Length(w));
    while (w <> '') and (w[Length(w)] in [' ', #9, #10, #13]) do w := Copy(w, 1, Length(w) - 1);
    k := CLexTypedefIdx(w);
    if k >= 0 then
    begin
      if isAlign then Result := CLexTdAlign[k] else Result := CLexTdSize[k];
      Exit;
    end;
    { `struct X`, `union X`, a typedef of one: only the parser knows it }
    if CAttrAtParseTime then
    begin
      Result := CAttrParserTypeSize(w, isAlign);
      if Result > 0 then Exit;
      Result := 0;
    end;
    { word by word: the size is decided by the words present, as in a decl }
    k := 0;
    w := ' ' + ty + ' ';
    for q := 1 to Length(w) do
      if w[q] in [#9, #10, #13] then w[q] := ' ';
    if CStrContains(w, ' long long ') then k := 8
    else if CStrContains(w, ' double ') then
    begin
      if CStrContains(w, ' long ') then
      begin
        { long double as gcc lays it out (an attribute decides a struct's
          ABI layout, so gcc's answer, not pxx's own 8-byte long double):
          x86-64, aarch64 and riscv32 16/16, i386 12/4 (__alignof__ is 4
          there, unlike double and long long), arm32 and xtensa 8/8.
          bug-c-aligned-alignof-long-double-on-i386 }
        if TargetArch = TARGET_I386 then
        begin
          if isAlign then k := 4 else k := 12;
        end
        else if (TargetArch = TARGET_ARM32) or (TargetArch = TARGET_XTENSA) then k := 8
        else k := 16;
      end
      else k := 8;
    end
    else if CStrContains(w, ' long ') then k := ptrSz
    else if CStrContains(w, ' short ') then k := 2
    else if CStrContains(w, ' char ') or CStrContains(w, ' _bool ') then k := 1
    else if CStrContains(w, ' float ') then k := 4
    else if CStrContains(w, ' int ') or CStrContains(w, ' unsigned ') or
            CStrContains(w, ' signed ') then k := 4
    else if CStrContains(w, ' size_t ') or CStrContains(w, ' uintptr_t ') or
            CStrContains(w, ' intptr_t ') or CStrContains(w, ' ptrdiff_t ') then k := ptrSz
    else if CStrContains(w, ' uint64_t ') or CStrContains(w, ' int64_t ') then k := 8
    else if CStrContains(w, ' uint32_t ') or CStrContains(w, ' int32_t ') then k := 4
    else if CStrContains(w, ' uint16_t ') or CStrContains(w, ' int16_t ') then k := 2
    else if CStrContains(w, ' uint8_t ') or CStrContains(w, ' int8_t ') then k := 1;
    Result := k;
  end;

  { a product of factors }
  function AlignTerm: Integer;
  begin
    Result := Factor;
    SkipWs;
    while (Result > 0) and (j <= Length(s)) and ((s[j] = '*') or (s[j] = '/')) do
    begin
      { and a quotient: Linux's __aligned__(64/8) (a cache line in bytes
        from its bits) }
      if s[j] = '/' then
      begin
        Inc(j);
        f := Factor;
        if f <= 0 then begin Result := 0; Exit; end;
        Result := Result div f;
      end
      else
      begin
        Inc(j);
        f := Factor;
        Result := Result * f;
      end;
      SkipWs;
    end;
  end;

  { a sum of products: Linux's THREAD_SIZE alignment,
    `((1ul) << 12) << (2 + 0)` }
  function AlignSum: Integer;
  var g: Integer;
  begin
    Result := AlignTerm;
    SkipWs;
    while (Result > 0) and (j <= Length(s)) and ((s[j] = '+') or (s[j] = '-')) do
    begin
      if s[j] = '+' then
      begin
        Inc(j);
        g := AlignTerm;
        if g < 0 then begin Result := 0; Exit; end;
        Result := Result + g;
      end
      else
      begin
        Inc(j);
        g := AlignTerm;
        if g < 0 then begin Result := 0; Exit; end;
        Result := Result - g;
      end;
      SkipWs;
    end;
  end;

begin
  { and a left shift of products: FreeBSD's and Linux's CACHE_LINE_SIZE is
    `(1 << CACHE_LINE_SHIFT)`, so `__aligned(CACHE_LINE_SIZE)` reads
    `(1 << 6)`. Not reading it fell back to 16 where gcc lays out 64.
    bug-c-aligned-with-a-shifted-argument-falls-back-to-16 }
  Result := AlignSum;
  SkipWs;
  while (Result > 0) and (j < Length(s)) and (s[j] = '<') and (s[j+1] = '<') do
  begin
    j := j + 2;
    f := AlignSum;
    if (f < 0) or (f > 30) then begin Result := 0; Exit; end;
    Result := Result shl f;
    SkipWs;
  end;
end;

{ vector_size (N) in attribute text s: log2 of N, 63 when it is no power of
  two or not readable }
function CAttrVecLogOf(const s: AnsiString): Integer;
var i, n: Integer;
begin
  Result := 63;
  i := 1;
  while (i <= Length(s) - 11) and (Copy(s, i, 11) <> 'vector_size') do Inc(i);
  if i > Length(s) - 11 then Exit;
  i := i + 11;
  while (i <= Length(s)) and (s[i] <> '(') do Inc(i);
  Inc(i);
  n := CAttrAlignExprAt(s, i);
  if n <= 0 then Exit;
  i := 0;
  while (n > 1) and ((n and 1) = 0) do begin n := n shr 1; Inc(i); end;
  if n = 1 then Result := i;
end;

{ the function named by cleanup(fn) / __cleanup__(fn) in attribute text s }
function CAttrCleanupOf(const s: AnsiString): AnsiString;
var i, k: Integer;
begin
  Result := '';
  i := Pos('cleanup', s);
  if i = 0 then Exit;
  k := i + 7;
  while (k <= Length(s)) and (s[k] in ['_', ' ', #9, #10, #13]) do Inc(k);
  if (k > Length(s)) or (s[k] <> '(') then Exit;
  Inc(k);
  while (k <= Length(s)) and (s[k] in [' ', #9, #10, #13]) do Inc(k);
  while (k <= Length(s)) and (s[k] in ['a'..'z', 'A'..'Z', '0'..'9', '_', '$']) do
  begin
    Result := Result + s[k];
    Inc(k);
  end;
end;

function CAttrAlignedValueOf(const s: AnsiString): Integer;
var i, j, v, argStart, depthA: Integer;
begin
  Result := 0;
  i := 1;
  while i <= Length(s) - 6 do
  begin
    { not inside a string, and only as a word of its own:
      `section(".bss..page_aligned"), aligned(4096)` (Linux's
      __page_aligned_bss) read the section name as a bare `aligned`, 16 }
    if s[i] = '"' then
    begin
      Inc(i);
      while (i <= Length(s)) and (s[i] <> '"') do
      begin
        if s[i] = '\' then Inc(i);
        Inc(i);
      end;
      Inc(i);
      Continue;
    end;
    if (s[i] = 'a') and (s[i+1] = 'l') and (s[i+2] = 'i') and
       (s[i+3] = 'g') and (s[i+4] = 'n') and (s[i+5] = 'e') and
       (s[i+6] = 'd') and
       ((i = 1) or not (s[i-1] in ['a'..'z', 'A'..'Z', '0'..'9', '.'])) then
    begin
      j := i + 7;
      { `__aligned__(8)`, the reserved spelling glibc's and busybox's headers
        use: step over the trailing underscores, or the `(` test below fails
        and the alignment reads as 0 (busybox tls_sp_c32's sp_point). }
      while (j <= Length(s)) and (s[j] = '_') do Inc(j);
      while (j <= Length(s)) and (s[j] in [' ', #9, #10, #13]) do Inc(j);
      if (j <= Length(s)) and (s[j] = '(') then
      begin
        Inc(j);
        argStart := j;
        CAttrAlignNeedsParser := False;
        v := CAttrAlignExprAt(s, j);
        while (j <= Length(s)) and (s[j] in [' ', #9, #10, #13]) do Inc(j);
        if (((v <= 0) or (j > Length(s)) or (s[j] <> ')')) and
            ((Pos('struct', s) > 0) or (Pos('union', s) > 0)) or CAttrAlignNeedsParser) and
           (CAttrPendCount < 30000) then
        begin
          { names a struct: the parser evaluates it (CAttrPendResolve) }
          j := argStart; depthA := 1;
          while (j <= Length(s)) and (depthA > 0) do
          begin
            if s[j] = '(' then Inc(depthA) else if s[j] = ')' then Dec(depthA);
            if depthA > 0 then Inc(j);
          end;
          if CAttrPendCount >= Length(CAttrPendText) then
          begin
            SetLength(CAttrPendText, CAttrPendCount * 2 + 16);
            SetLength(CAttrPendVal, CAttrPendCount * 2 + 16);
          end;
          CAttrPendText[CAttrPendCount] := Copy(s, argStart, j - argStart);
          CAttrPendVal[CAttrPendCount] := 0;
          Result := CATTR_PEND_BASE + CAttrPendCount;
          Inc(CAttrPendCount);
          Exit;
        end;
        if (v <= 0) or (j > Length(s)) or (s[j] <> ')') then
        begin
          { gcc's own rule for an argument it cannot use is an error; ours
            used to be a silent opaque struct. Say so and take the biggest
            alignment, which is what a bare `aligned` means. }
          Warn('C: cannot evaluate the argument of __attribute__((aligned(...))) in "' +
               s + '"; using the target''s biggest alignment');
          if TargetArch = TARGET_ARM32 then v := 8 else v := 16;
        end;
        Result := v;
        Exit;
      end;
      { Bare `aligned`, no argument: gcc's "the largest alignment ever used for
        any data type on the target" (__BIGGEST_ALIGNMENT__), 16 everywhere we
        target except arm32's 8. Left at 0 it marked the struct body not simple
        and the whole struct went OPAQUE. }
      if TargetArch = TARGET_ARM32 then Result := 8 else Result := 16;
      Exit;
    end;
    Inc(i);
  end;
end;

{ The machine mode named by `mode(X)` / `__mode__(__X__)` in a lowercased
  attribute text, without underscores ('ti', 'di', 'word', ...), or '' when
  there is none. The word must stand alone: `mode` preceded by an identifier
  character (`nomode`, `__mode__` counts as standalone once underscores go) is
  not it. }
{ Does the lowercased attribute text name `w` as a WORD (`weak`, not
  `weakref`)? Underscores count as separators, so `__weak__` is it. }
{ The name in `section("x")` / `__section__("x" "y")`: every string piece
  inside the parentheses after the word, concatenated (IDF's IRAM_ATTR is
  section(".iram1" "." "28") after __COUNTER__). '' when there is none. The
  attribute text arrives lowercased, so the name does too. }
function CAttrSectionOf(const s: AnsiString): AnsiString;
var i, j, depth: Integer; inStr: Boolean;
begin
  Result := '';
  i := 1;
  while i + 6 <= Length(s) do
  begin
    if (Copy(s, i, 7) = 'section') and ((i = 1) or not (s[i-1] in ['a'..'z','0'..'9'])) then
    begin
      j := i + 7;
      while (j <= Length(s)) and (s[j] in ['_', ' ', #9]) do Inc(j);
      if (j <= Length(s)) and (s[j] = '(') then
      begin
        depth := 0; inStr := False;
        while j <= Length(s) do
        begin
          if inStr then
          begin
            if s[j] = '"' then inStr := False else AppendChar(Result, s[j]);
          end
          else if s[j] = '"' then inStr := True
          else if s[j] = '(' then Inc(depth)
          else if s[j] = ')' then
          begin
            Dec(depth);
            if depth = 0 then Exit;
          end;
          Inc(j);
        end;
        Exit;
      end;
    end;
    Inc(i);
  end;
end;

function CAttrSecIndex(const nm: AnsiString): Integer;
var k: Integer;
begin
  for k := 0 to CAttrSecCount - 1 do
    if CAttrSecNames[k] = nm then begin Result := k + 1; Exit; end;
  if CAttrSecCount >= 127 then
    Error('C: more than 127 distinct __attribute__((section)) names in one compile');
  if CAttrSecCount >= Length(CAttrSecNames) then SetLength(CAttrSecNames, CAttrSecCount + 16);
  CAttrSecNames[CAttrSecCount] := nm;
  Inc(CAttrSecCount);
  Result := CAttrSecCount;
end;

function CAttrHasWord(const s, w: AnsiString): Boolean;
var i, j: Integer;
begin
  Result := False;
  i := 1;
  while i + Length(w) - 1 <= Length(s) do
  begin
    j := 0;
    while (j < Length(w)) and (s[i + j] = w[j + 1]) do Inc(j);
    if (j = Length(w)) and ((i = 1) or not (s[i-1] in ['a'..'z','0'..'9'])) and
       ((i + j > Length(s)) or not (s[i + j] in ['a'..'z','0'..'9'])) then
    begin Result := True; Exit; end;
    Inc(i);
  end;
end;

{ The attribute NAME w (or __w__), not w inside an identifier: `_` is a
  word character here. Linux's guard(preempt) is
  cleanup(class_preempt_destructor), and CAttrHasWord read "destructor" in
  it: mm/slub.o got a .fini_array calling __kmalloc_node_noprof. }
function CAttrHasName(const s, w: AnsiString): Boolean;
var i, j, k: Integer; u: AnsiString;
begin
  Result := False;
  for k := 0 to 1 do
  begin
    if k = 0 then u := w else u := '__' + w + '__';
    i := 1;
    while i + Length(u) - 1 <= Length(s) do
    begin
      j := 0;
      while (j < Length(u)) and (s[i + j] = u[j + 1]) do Inc(j);
      if (j = Length(u)) and ((i = 1) or not (s[i-1] in ['a'..'z','0'..'9','_'])) and
         ((i + j > Length(s)) or not (s[i + j] in ['a'..'z','0'..'9','_'])) then
      begin Result := True; Exit; end;
      Inc(i);
    end;
  end;
end;

{ regparm(N) in an attribute's text: N, 0..3 (0 if unreadable) }
function CAttrRegparmOf(const s: AnsiString): Integer;
var i, j: Integer;
begin
  Result := 0;
  i := Pos('regparm', s);
  if i <= 0 then Exit;
  j := i + 7;
  while (j <= Length(s)) and (s[j] in ['_', ' ', #9, #10, #13]) do Inc(j);
  if (j > Length(s)) or (s[j] <> '(') then Exit;
  Inc(j);
  while (j <= Length(s)) and (s[j] in [' ', #9, #10, #13]) do Inc(j);
  if (j <= Length(s)) and (s[j] in ['0'..'3']) then Result := Ord(s[j]) - Ord('0');
end;

function CAttrModeName(const s: AnsiString): AnsiString;
var i, j: Integer; r: AnsiString;
begin
  Result := '';
  i := 1;
  while i + 3 <= Length(s) do
  begin
    if (s[i] = 'm') and (s[i+1] = 'o') and (s[i+2] = 'd') and (s[i+3] = 'e') and
       ((i = 1) or not (s[i-1] in ['a'..'z','0'..'9'])) then
    begin
      j := i + 4;
      while (j <= Length(s)) and (s[j] = '_') do Inc(j);
      while (j <= Length(s)) and (s[j] in [' ', #9, #10, #13]) do Inc(j);
      if (j <= Length(s)) and (s[j] = '(') then
      begin
        Inc(j);
        r := '';
        while (j <= Length(s)) and (s[j] <> ')') do
        begin
          if s[j] in ['a'..'z','0'..'9'] then AppendChar(r, s[j]);
          Inc(j);
        end;
        Result := r;
        Exit;
      end;
    end;
    Inc(i);
  end;
end;

{ `_Atomic(T)`: CSkipSpace drops `_Atomic(` and records the paren depth it
  opened at; CLexOne drops the `)` that closes it, so the specifier reads as T
  -- the same treatment as the `_Atomic T` qualifier. CLexParenDepth counts
  the parens the lexer EMITS. }
var CLexParenDepth, CLexAtomicTop: Integer;
    CLexAtomicStack: array[0..63] of Integer;

{ alias("target") / __alias__("target") in an attribute: the target, in the
  source's own case (lower is the lower-cased copy the other tests read, raw
  the same characters as written). '' when there is none. }
function CAttrAliasOf(const lower, raw: AnsiString): AnsiString;
var i, j: Integer;
begin
  Result := '';
  i := 1;
  while i + 4 <= Length(lower) do
  begin
    if (Copy(lower, i, 5) = 'alias') and
       ((i = 1) or not (lower[i-1] in ['a'..'z', '0'..'9'])) then
    begin
      j := i + 5;
      while (j <= Length(lower)) and (lower[j] in ['_', ' ', #9, #10, #13]) do Inc(j);
      if (j <= Length(lower)) and (lower[j] = '(') then
      begin
        Inc(j);
        while (j <= Length(lower)) and (lower[j] in [' ', #9, #10, #13]) do Inc(j);
        if (j <= Length(lower)) and (lower[j] = '"') then
        begin
          Inc(j);
          while (j <= Length(raw)) and (raw[j] <> '"') do
          begin
            AppendChar(Result, raw[j]);
            Inc(j);
          end;
          Exit;
        end;
      end;
    end;
    Inc(i);
  end;
end;

{ The declarator an attribute follows, from the tokens already lexed: `name`
  directly before it, or the name before a parameter list or array bounds
  (`void f(int) __attribute__((alias("g")))`). '' when it is anything else. }
function CAttrPrevDeclName: AnsiString;
var k, depth: Integer;
begin
  Result := '';
  k := TokCount - 1;
  if k < 0 then Exit;
  while (k >= 0) and ((Tokens[k].Kind = tkRParen) or (Tokens[k].Kind = tkRBrack)) do
  begin
    depth := 0;
    repeat
      if (Tokens[k].Kind = tkRParen) or (Tokens[k].Kind = tkRBrack) then Inc(depth)
      else if (Tokens[k].Kind = tkLParen) or (Tokens[k].Kind = tkLBrack) then Dec(depth);
      Dec(k);
    until (k < 0) or (depth = 0);
  end;
  if (k >= 0) and (Tokens[k].Kind = tkIdent) then
    Result := GetTokenStrFromRaw(Tokens[k].SOffset, Tokens[k].SLen);
end;

{ The declarator an attribute PRECEDES, read forward from Source[pos]: the
  last identifier before the declarator's `(`, `[`, `;`, `,` or `=`, past `*`s
  and further attributes. GRUB's loader/i386/linux.c writes

    extern grub_err_t __attribute__((alias("grub_cmd_linux")))
    grub_cmd_linux_x86_legacy (grub_command_t cmd, int argc, char *argv[]);

  and CAttrPrevDeclName, which reads backward, took the return type: the
  object defined `grub_err_t` twice and linux.module did not link. '' when
  no identifier follows (the attribute comes after its declarator). }
function CAttrNextDeclName(pos: Integer): AnsiString;
var s: AnsiString; depth: Integer;
begin
  Result := '';
  while pos <= Length(Source) do
  begin
    if Source[pos] in [' ', #9, #10, #13, '*'] then begin Inc(pos); Continue; end;
    if Source[pos] in ['a'..'z', 'A'..'Z', '_'] then
    begin
      s := '';
      while (pos <= Length(Source)) and (Source[pos] in ['a'..'z', 'A'..'Z', '0'..'9', '_']) do
      begin
        AppendChar(s, Source[pos]);
        Inc(pos);
      end;
      if (s = '__attribute__') or (s = '__attribute') then
      begin
        while (pos <= Length(Source)) and (Source[pos] in [' ', #9, #10, #13]) do Inc(pos);
        if (pos <= Length(Source)) and (Source[pos] = '(') then
        begin
          depth := 0;
          repeat
            if Source[pos] = '(' then Inc(depth)
            else if Source[pos] = ')' then Dec(depth);
            Inc(pos);
          until (pos > Length(Source)) or (depth = 0);
        end;
      end
      else
        Result := s;
      Continue;
    end;
    Exit;   { `(`, `[`, `;`, `,`, `=` or anything else ends the declarator's name }
  end;
end;

{ C23 attribute specifiers, `[[ attr, ns::attr(args), ... ]]` (6.7.13), read
  at a token boundary in -std=c23 / gnu23 and dropped. Only attributes that
  change no code are dropped: the standard ones (deprecated, fallthrough,
  maybe_unused, nodiscard, noreturn, unsequenced, reproducible) and the gnu::
  ones that only steer warnings or the optimiser. Any other (gnu::packed,
  aligned, section, cleanup, visibility, ...) changes layout, linkage or
  behaviour, and is refused by name rather than ignored -- wlroots and the
  census have not needed one yet; spell it __attribute__((...)) meanwhile.
  `[[` cannot begin anything else in C. feature-c-std-c23 }
function CStdAttrIgnorable(const name: AnsiString): Boolean;
var n: AnsiString;
begin
  n := name;
  if (Length(n) > 4) and (Copy(n, 1, 2) = '__') and (Copy(n, Length(n) - 1, 2) = '__') then
    n := Copy(n, 3, Length(n) - 4);
  Result := (n = 'deprecated') or (n = 'fallthrough') or (n = 'maybe_unused') or
            (n = 'nodiscard') or (n = 'noreturn') or (n = '_Noreturn') or
            (n = 'unsequenced') or (n = 'reproducible') or
            (n = 'unused') or (n = 'always_inline') or (n = 'noinline') or
            (n = 'cold') or (n = 'hot') or (n = 'const') or (n = 'pure') or
            (n = 'format') or (n = 'format_arg') or (n = 'nonnull') or
            (n = 'returns_nonnull') or (n = 'warn_unused_result') or (n = 'malloc') or
            (n = 'sentinel') or (n = 'nothrow') or (n = 'leaf') or (n = 'flatten') or
            (n = 'access') or (n = 'alloc_size');
end;

var CStdAttrItem: AnsiString;
    CStdAttrInName: Boolean;

procedure CStdAttrFinishItem;
var k: Integer; name: AnsiString;
begin
  { the item is `name` or `ns::name`, its argument list already cut off }
  k := Pos('::', CStdAttrItem);
  if k > 0 then name := Copy(CStdAttrItem, k + 2, Length(CStdAttrItem)) else name := CStdAttrItem;
  if (name <> '') and not CStdAttrIgnorable(name) then
    Error('C23 attribute [[' + CStdAttrItem + ']] is not implemented (only attributes that change no code '
          + 'are read and dropped); write it as __attribute__((' + name + ')) (feature-c-std-c23)');
  CStdAttrItem := '';
  CStdAttrInName := True;
end;

procedure CLexSkipStdAttr;
var depth: Integer; q: Char;
begin
  Inc(SrcPos, 2);
  depth := 0;
  CStdAttrItem := '';
  CStdAttrInName := True;
  while SrcPos <= Length(Source) do
  begin
    q := Source[SrcPos];
    if q = #10 then Inc(SrcLine);
    if (q = '"') or (q = '''') then
    begin
      { a string or character argument: skipped whole, `]]` inside it is text }
      Inc(SrcPos);
      while (SrcPos <= Length(Source)) and (Source[SrcPos] <> q) do
      begin
        if Source[SrcPos] = '\' then Inc(SrcPos);
        if (SrcPos <= Length(Source)) and (Source[SrcPos] = #10) then Inc(SrcLine);
        Inc(SrcPos);
      end;
      Inc(SrcPos);
      Continue;
    end;
    if (depth = 0) and (q = ']') and (SrcPos < Length(Source)) and (Source[SrcPos + 1] = ']') then
    begin
      CStdAttrFinishItem;
      Inc(SrcPos, 2);
      Exit;
    end;
    if (q = '(') or (q = '[') then
    begin
      if depth = 0 then CStdAttrInName := False;
      Inc(depth);
    end
    else if (q = ')') or (q = ']') then
      Dec(depth)
    else if (q = ',') and (depth = 0) then
      CStdAttrFinishItem
    else if CStdAttrInName and (q in ['a'..'z', 'A'..'Z', '0'..'9', '_', ':']) then
      AppendChar(CStdAttrItem, q);
    Inc(SrcPos);
  end;
  Error('C23 attribute: `[[` without its closing `]]`');
end;

procedure CSkipSpace;
var done, idDone: Boolean;
    p, depth, nameLen, j, alignV, attrStart: Integer;
    aliasName, aliasTarget: AnsiString;
    s: AnsiString;
    attrText, cvt: AnsiString; cvi: Integer;
    c_char: Char;
begin
  done := False;
  while (SrcPos <= Length(Source)) and not done do
  begin
    if Source[SrcPos] in ['a'..'z','A'..'Z','_'] then
    begin
      { Parse the identifier/word first using AppendChar }
      s := '';
      p := SrcPos;
      while (p <= Length(Source)) and (Source[p] in ['a'..'z','A'..'Z','0'..'9','_']) do
      begin
        AppendChar(s, Source[p]);
        Inc(p);
      end;
      nameLen := Length(s);
      { words C90 leaves to the program: renamed, so no later test on the
        spelling takes them for the keyword }
      if CStdC89 and CLexUserFile and
         ((s = 'restrict') or (CGccStrictAnsi and ((s = 'inline') or (s = 'typeof') or (s = 'asm')))) then
        Break;
      
      idDone := False;
      if (s = '__attribute__') or (s = '__attribute') then
      begin
        SrcPos := p;
        { Skip spaces }
        while (SrcPos <= Length(Source)) and (Source[SrcPos] in [' ', #9, #10, #13]) do
        begin
          if Source[SrcPos] = #10 then Inc(SrcLine);
          Inc(SrcPos);
        end;
        { Skip balanced parens if present }
        if (SrcPos <= Length(Source)) and (Source[SrcPos] = '(') then
        begin
          Inc(SrcPos);
          attrStart := SrcPos;
          depth := 1;
          attrText := '';
          while (SrcPos <= Length(Source)) and (depth > 0) do
          begin
            if Source[SrcPos] = '(' then Inc(depth)
            else if Source[SrcPos] = ')' then Dec(depth)
            else if Source[SrcPos] = #10 then Inc(SrcLine);
            
            if depth > 0 then
            begin
              c_char := Source[SrcPos];
              if c_char in ['A'..'Z'] then
                c_char := Chr(Ord(c_char) + 32);
              AppendChar(attrText, c_char);
            end;
            Inc(SrcPos);
          end;
          { mode(TI) and wider: a type pxx cannot represent. The attribute was
            skipped like any other, so `typedef unsigned long w
            __attribute__((mode(TI)));` silently became a 64-bit type and every
            product stored in it lost its high half. That is libtommath's
            mp_word under MP_64BIT, which it selects for any __GNUC__ x86-64
            compiler, and dropbear's RSA key generation then never found a
            prime. Refused by name. The narrower modes (QI/HI/SI/DI) are still
            skipped; see feature-c-int128-and-attribute-mode.
            bug-c-attribute-mode-ti-was-ignored-and-made-a-64-bit-type }
          { mode(TI) IS a 128-bit integer since feature-c-int128-and-attribute-mode,
            on x86-64; the width rides CAttrModeBytes like the narrower modes. }
          if (CAttrModeName(attrText) = 'ti') and ((TargetArch = TARGET_X86_64) or (TargetArch = TARGET_AARCH64)) then
            CAttrModeBytes := 16
          else if (CAttrModeName(attrText) = 'ti') or (CAttrModeName(attrText) = 'oi') or
             (CAttrModeName(attrText) = 'tf') or (CAttrModeName(attrText) = 'xf') or
             (CAttrModeName(attrText) = 'kf') then
            Error('C: __attribute__((mode(' + UpCase(CAttrModeName(attrText)) +
                  '))) asks for a type pxx has no lowering for on this target (128-bit integers exist on x86-64 and aarch64, as in gcc). ' +
                  'Ignoring it would make the type 64 bits wide. For libtommath, ' +
                  'build with -DMP_32BIT');
          { ...and the narrower ones are no longer skipped: `typedef int di_t
            __attribute__((mode(DI)));` was 4 bytes (gcc 8), `mode(QI)` 4 (gcc 1)
            -- NetBSD's and libgcc's fixed-width types. The width rides the next
            token to the parser (CAttrModeBytes; ParseCTypedef applies it).
            bug-c-attribute-mode-qi-hi-si-di-was-ignored }
          if (CAttrModeName(attrText) = 'qi') or (CAttrModeName(attrText) = 'byte') then CAttrModeBytes := 1
          else if CAttrModeName(attrText) = 'hi' then CAttrModeBytes := 2
          else if CAttrModeName(attrText) = 'si' then CAttrModeBytes := 4
          else if CAttrModeName(attrText) = 'di' then CAttrModeBytes := 8
          else if (CAttrModeName(attrText) = 'word') or (CAttrModeName(attrText) = 'pointer') then
            CAttrModeBytes := TARGET_PTR_SIZE;
          if (CLexUserFile and (CAttrHasWord(attrText, 'vector_size') or CAttrHasWord(attrText, '__vector_size__'))) or
             CAttrHasWord(attrText, '__pxx_vector_size__') then
          begin
            CAttrVector := True;
            CAttrVecLog := CAttrVecLogOf(attrText);
            if CAttrVecLog = 63 then
            begin
              cvt := Copy(Source, attrStart, Length(attrText));
              cvi := 0;
              while (cvi < CVecTextN) and (CVecText[cvi] <> cvt) do Inc(cvi);
              if (cvi = CVecTextN) and (cvi <= 30) then begin CVecText[cvi] := cvt; Inc(CVecTextN); end;
              if cvi <= 30 then CAttrVecLog := 32 + cvi;
            end;
          end;
          if CAttrHasWord(attrText, 'weak') then CAttrWeak := True;
          { cleanup(fn): fn(&v) when v leaves its scope (gcc). It was read and
            dropped, so the function never ran -- glib's g_autoptr leaked and a
            lock guard never unlocked. The name comes from the original text
            (attrText is lowercased). bug-c-the-cleanup-attribute-was-ignored }
          if CAttrHasWord(attrText, 'cleanup') or CAttrHasWord(attrText, '__cleanup__') then
            CAttrCleanupFn := CAttrCleanupOf(Copy(Source, attrStart, Length(attrText)));
          { visibility("hidden") was skipped: the symbol stayed DEFAULT, where
            gcc marks it HIDDEN (rump repro s09). bug-c-visibility-attribute-was-ignored }
          if CAttrHasWord(attrText, 'visibility') or CAttrHasWord(attrText, '__visibility__') then
          begin
            if CStrContains(attrText, '"hidden"') then CAttrVis := 2
            else if CStrContains(attrText, '"protected"') then CAttrVis := 3
            { internal is hidden for an object's purposes. 1 is an EXPLICIT
              default, which -fvisibility=hidden must leave exported (systemd's
              _public_); ObjSymVisOther maps it back to 0. }
            else if CStrContains(attrText, '"internal"') then CAttrVis := 2
            else if CStrContains(attrText, '"default"') then CAttrVis := 1;
          end;
          if CAttrHasWord(attrText, 'gnu_inline') then CAttrGnuInline := True;
          { naked: no prologue or epilogue -- the body is basic asm alone (gcc's
            rule). Rides the next token as $4000; ParseCSubroutine lowers such a
            definition as file-scope asm. feature-c-attribute-naked-and-inline-asm-branches-to-symbols }
          if CAttrHasWord(attrText, 'naked') or CAttrHasWord(attrText, '__naked__') then CAttrNaked := True;
          if CAttrHasWord(attrText, 'used') or CAttrHasWord(attrText, '__used__') then CAttrUsed := True;
          if CAttrHasWord(attrText, 'ms_abi') or CAttrHasWord(attrText, '__ms_abi__') then CAttrMsAbi := True;
          { the i386 calling convention (ProcConv386 bits); `__regparm__` and
            `__cdecl__` match too, `_` being no word character here }
          if CAttrHasWord(attrText, 'regparm') then
            CAttrConv386 := CAttrConv386 or 8 or CAttrRegparmOf(attrText);
          if CAttrHasWord(attrText, 'cdecl') then CAttrConv386 := CAttrConv386 or 16;
          if CAttrHasWord(attrText, 'stdcall') then CAttrConv386 := CAttrConv386 or 32;
          if CAttrHasName(attrText, 'constructor') then CAttrCtor := CAttrCtor or 1;
          if CAttrHasName(attrText, 'destructor') then CAttrCtor := CAttrCtor or 2;
          { the name from the original text, as cleanup's: attrText is
            lowercased, and systemd's SYSTEMD_BUS_ERROR_MAP became a section
            __start_SYSTEMD_BUS_ERROR_MAP could not find }
          if CAttrHasWord(attrText, 'section') then
            CAttrSection := CAttrSectionOf(Copy(Source, attrStart, Length(attrText)));
          { alias("target"): this declaration is another name for target,
            defined in this file. It was dropped, and the name stayed an
            undefined import: dhcpcd's compat/setproctitle.c,
            `extern __typeof(setproctitle_impl) setproctitle
            __attribute__((__alias__("setproctitle_impl")))`, linked with
            setproctitle undefined. Filed as a file-scope asm alias (the
            object writer already emits those), .weak with `weak`, else
            .globl. bug-c-the-alias-attribute-was-ignored }
          aliasTarget := CAttrAliasOf(attrText, Copy(Source, attrStart, Length(attrText)));
          if aliasTarget <> '' then
          begin
            aliasName := CAttrNextDeclName(SrcPos);
            if aliasName = '' then aliasName := CAttrPrevDeclName;
            if aliasName = '' then
              Error('C: __attribute__((alias("' + aliasTarget + '"))) must follow the declarator it names'
                    + ' (`T name(...) __attribute__((alias(...)))`)');
            if Length(CLexAliasName) <= CLexAliasCount then
            begin
              SetLength(CLexAliasName, CLexAliasCount + 16);
              SetLength(CLexAliasTarget, CLexAliasCount + 16);
              SetLength(CLexAliasWeak, CLexAliasCount + 16);
            end;
            CLexAliasName[CLexAliasCount] := aliasName;
            CLexAliasTarget[CLexAliasCount] := aliasTarget;
            CLexAliasWeak[CLexAliasCount] := CAttrHasWord(attrText, 'weak') or CAttrHasWord(attrText, '__weak__');
            Inc(CLexAliasCount);
          end;
          if CStrContains(attrText, 'packed') then
            CAttrPacked := True;
          if CStrContains(attrText, 'aligned') then
          begin
            alignV := CAttrAlignedValueOf(attrText);
            if alignV <> 0 then
            begin
              CAttrAligned := True;
              CAttrAlignValue := alignV;
            end;
          end;
        end;
        idDone := True;
      end
      { C11 `_Alignas(N)` / `_Alignas(type)` (what <stdalign.h>'s alignas
        spells): the same alignment `__attribute__((aligned(N)))` gives, on
        the same token, so every declaration path that honours one honours
        the other. It was read as a call to an undeclared function -- dhcpcd's
        `alignas(sizeof(struct ip *)) uint8_t buf[...]` in dhcp_readbpf. A
        type argument means that type's alignment (_Alignof). An argument
        this cannot evaluate is refused: on a struct member a guessed
        alignment would move every later member.
        bug-c-alignas-is-read-as-a-call }
      else if (s = '_Alignas') or (CStdC23 and (s = 'alignas')) then
      begin
        SrcPos := p;
        while (SrcPos <= Length(Source)) and (Source[SrcPos] in [' ', #9, #10, #13]) do
        begin
          if Source[SrcPos] = #10 then Inc(SrcLine);
          Inc(SrcPos);
        end;
        if (SrcPos > Length(Source)) or (Source[SrcPos] <> '(') then
          Error('C: _Alignas needs a parenthesised argument');
        Inc(SrcPos);
        depth := 1;
        attrText := '';
        while (SrcPos <= Length(Source)) and (depth > 0) do
        begin
          if Source[SrcPos] = '(' then Inc(depth)
          else if Source[SrcPos] = ')' then Dec(depth)
          else if Source[SrcPos] = #10 then Inc(SrcLine);
          if depth > 0 then
          begin
            c_char := Source[SrcPos];
            if c_char in ['A'..'Z'] then c_char := Chr(Ord(c_char) + 32);
            AppendChar(attrText, c_char);
          end;
          Inc(SrcPos);
        end;
        while (attrText <> '') and (attrText[1] in [' ', #9, #10, #13]) do Delete(attrText, 1, 1);
        while (attrText <> '') and (attrText[Length(attrText)] in [' ', #9, #10, #13]) do
          Delete(attrText, Length(attrText), 1);
        j := 1;
        if (attrText <> '') and ((attrText[1] in ['0'..'9', '(']) or
           (Copy(attrText, 1, 6) = 'sizeof') or (Copy(attrText, 1, 8) = '_alignof') or
           (Copy(attrText, 1, 9) = '__alignof')) then
          alignV := CAttrAlignExprAt(attrText, j)
        else
        begin
          attrText := '_alignof(' + attrText + ')';
          alignV := CAttrAlignExprAt(attrText, j);
        end;
        if alignV < 0 then alignV := 0;
        if (alignV = 0) and (attrText <> '0') then
          Error('C: cannot evaluate the argument of _Alignas(' + attrText + ')');
        if alignV > 0 then
        begin
          CAttrAligned := True;
          if alignV > CAttrAlignValue then CAttrAlignValue := alignV;
        end;
        idDone := True;
      end
      else if (s = '__extension__') or (s = '__inline') or (s = '__inline__') or (s = 'inline') or
              (s = '__restrict') or (s = '__restrict__') or (s = 'restrict') or
              (s = 'volatile') or (s = '__volatile') or (s = '__volatile__') or
              (s = '__const') or (s = '__const__') then
      begin
        SrcPos := p;
        if (s = 'inline') or (s = '__inline') or (s = '__inline__') then CLexSawInline := True;
        { volatile is dropped here, so mark the token it stood before
          (CAttrFlags $8000, which moves with the token): the C store->reload
          pass skips a function definition holding one (cparser
          CVolatileInRange). }
        if (s = 'volatile') or (s = '__volatile') or (s = '__volatile__') then
          CLexVolatilePending := True;
        idDone := True;
      end
      else if s = '_Atomic' then
      begin
        { C11 _Atomic as a QUALIFIER (`_Atomic int x`) is dropped like
          volatile: an atomic object is an ordinary object of the same size,
          and the __atomic_* builtins and <stdatomic.h> do the accesses
          (feature-c-sync-and-atomic-builtins). A plain `x++` on one is
          therefore NOT atomic under pxx. The SPECIFIER form `_Atomic(T)` is
          the same type as `_Atomic T` and is dropped the same way: the
          `_Atomic(` here, its closing `)` in CLexOne (CLexAtomicStack). }
        SrcPos := p;
        while (SrcPos <= Length(Source)) and (Source[SrcPos] in [' ', #9]) do Inc(SrcPos);
        if (SrcPos <= Length(Source)) and (Source[SrcPos] = '(') then
        begin
          if CLexAtomicTop > High(CLexAtomicStack) then
            Error('_Atomic(type) nested too deeply');
          CLexAtomicStack[CLexAtomicTop] := CLexParenDepth;
          Inc(CLexAtomicTop);
          p := SrcPos + 1;
        end;
        SrcPos := p;
        idDone := True;
      end
      else if ((nameLen >= 7) and (s[1] = 'G') and (s[2] = '_') and (s[3] = 'G') and (s[4] = 'N') and (s[5] = 'U') and (s[6] = 'C') and (s[7] = '_')) or
              ((nameLen >= 9) and (s[1] = '_') and (s[2] = 'G') and (s[3] = 'L') and (s[4] = 'I') and (s[5] = 'B') and (s[6] = 'C') and (s[7] = 'X') and (s[8] = 'X') and (s[9] = '_')) then
      begin
        SrcPos := p;
        { Skip spaces }
        while (SrcPos <= Length(Source)) and (Source[SrcPos] in [' ', #9, #10, #13]) do
        begin
          if Source[SrcPos] = #10 then Inc(SrcLine);
          Inc(SrcPos);
        end;
        { Skip balanced parens if present }
        if (SrcPos <= Length(Source)) and (Source[SrcPos] = '(') then
        begin
          Inc(SrcPos);
          depth := 1;
          while (SrcPos <= Length(Source)) and (depth > 0) do
          begin
            if Source[SrcPos] = '(' then Inc(depth)
            else if Source[SrcPos] = ')' then Dec(depth)
            else if Source[SrcPos] = #10 then Inc(SrcLine);
            Inc(SrcPos);
          end;
        end;
        idDone := True;
      end;

      if not idDone then
        done := True;
    end
    else
    begin
      case Source[SrcPos] of
        ' ', #9, #11, #12, #13: Inc(SrcPos);   { C6.4 whitespace incl. vtab #11 / form-feed #12 }
        #1, #2: Inc(SrcPos);   { preprocessor blue-paint / no-paste markers — not tokens }
        #10: begin Inc(SrcLine); Inc(SrcPos); end;
        '#': CLexLineMarker;   { -g origin marker, see below }
        '[':
          if CStdC23 and (SrcPos < Length(Source)) and (Source[SrcPos+1] = '[') then
            CLexSkipStdAttr
          else
            done := True;
        '/':
        begin
          if (SrcPos < Length(Source)) and (Source[SrcPos+1] = '/') then
          begin
            while (SrcPos <= Length(Source)) and (Source[SrcPos] <> #10) do Inc(SrcPos);
          end
          else if (SrcPos < Length(Source)) and (Source[SrcPos+1] = '*') then
          begin
            Inc(SrcPos); Inc(SrcPos);
            while (SrcPos < Length(Source)) and
                  not ((Source[SrcPos] = '*') and (Source[SrcPos+1] = '/')) do
            begin
              if Source[SrcPos] = #10 then Inc(SrcLine);
              Inc(SrcPos);
            end;
            if SrcPos < Length(Source) then begin Inc(SrcPos); Inc(SrcPos); end;
          end
          else done := True;
        end;
        else done := True;
      end;
    end;
  end;
end;

{ The double bits of `bits` after a round trip through SINGLE precision -- what
  C's `f` suffix means. `0.1f` is not the nearest double to 0.1, it is the
  nearest double to the nearest FLOAT to 0.1, and `16777217.0f` is 16777216.0
  because 16777217 is the smallest integer a float cannot hold. Ignoring the
  suffix left `16777217.0f == 16777217.0` answering true where C says false, so
  this is not a display question -- a program can branch on it
  (bug-c-the-f-suffix-on-a-float-literal-is-ignored).

  Rounding HERE rather than at the use is deliberate: the value is then right in
  every context a literal can reach, including a global initializer and a
  constant expression, neither of which can materialise the anonymous tySingle
  temp that the `(float)` CAST path round-trips through. Same narrowing, done at
  the one place the suffix is visible.

  The host does the conversion, for the reason DoubleBitsToSingleBits gives: every
  host this compiler builds on is IEEE-754 round-to-nearest-even, which is what
  the target would have done. }
function CFloatBitsRoundedToSingle(bits: Int64): Int64;
var d: Double; f: Single; pd: ^Int64;
begin
  pd := @d; pd^ := bits;
  f := d;
  d := f;
  Result := pd^;
end;

{ C99 hex float literal: 0x1.8p3, 0x1.0p-28f, 0x1p+10. SrcPos sits just past the
  `0x`. These are EXACT binary values -- value = M * 2**(binExp - 4*fracDigits),
  M being the hex digits read as one integer -- so the bits are built with integer
  arithmetic rather than a decimal string round-trip. No `shl` (not self-hostable):
  powers of two come from doubling/halving loops, as in StrToDoubleBits.

  csmith's safe_math.h is full of these (`0x1.0p-100f * FLT_MAX`); without them the
  lexer read `0x1`, then met `.0p-100f` and reported "field name expected after .". }
procedure CLexHexFloatTail(numStart: Integer);
var
  valEnd: Integer;
  m, mant, bitsv, p52: Int64;
  fracDigits, binExp, expSign, dropped, lead, shiftBits, i, d: Integer;
  sawDigit, sticky, roundBit, fSuffix: Boolean;
  expField: Integer;
begin
  m := 0; fracDigits := 0; binExp := 0; dropped := 0;
  sawDigit := False; sticky := False;

  { mantissa: hex digits, optionally with one `.` }
  while SrcPos <= Length(Source) do
  begin
    if Source[SrcPos] in ['0'..'9'] then d := Ord(Source[SrcPos]) - 48
    else if Source[SrcPos] in ['a'..'f'] then d := Ord(Source[SrcPos]) - 87
    else if Source[SrcPos] in ['A'..'F'] then d := Ord(Source[SrcPos]) - 55
    else d := -1;
    if d < 0 then break;
    sawDigit := True;
    { Stop growing m once another digit could overflow; a skipped digit is a
      low-order one, so the value keeps its place by gaining 4 binary exponents
      (truncation -- remember it in sticky so rounding stays honest). }
    if m <= 576460752303423487 then      { (2**63-1) div 16, room for one more digit }
    begin
      m := m * 16 + d;
      if fracDigits > 0 then Inc(fracDigits);
    end
    else
    begin
      if d <> 0 then sticky := True;
      if fracDigits = 0 then Inc(dropped);
    end;
    Inc(SrcPos);
    if (SrcPos <= Length(Source)) and (Source[SrcPos] = '.') and (fracDigits = 0) then
    begin
      fracDigits := 1;   { 1 = "the dot has been seen"; digits counted from here }
      Inc(SrcPos);
    end;
  end;
  { a `.` with no digits before it (`0x.8p0`) }
  if (not sawDigit) and (SrcPos <= Length(Source)) and (Source[SrcPos] = '.') then
  begin
    fracDigits := 1;
    Inc(SrcPos);
    while (SrcPos <= Length(Source)) and
          ((Source[SrcPos] in ['0'..'9']) or (Source[SrcPos] in ['a'..'f']) or
           (Source[SrcPos] in ['A'..'F'])) do
    begin
      if Source[SrcPos] in ['0'..'9'] then d := Ord(Source[SrcPos]) - 48
      else if Source[SrcPos] in ['a'..'f'] then d := Ord(Source[SrcPos]) - 87
      else d := Ord(Source[SrcPos]) - 55;
      m := m * 16 + d; Inc(fracDigits); Inc(SrcPos);
    end;
  end;
  if fracDigits > 0 then Dec(fracDigits);   { drop the "dot seen" marker }

  { binary exponent: p/P followed by an optionally-signed decimal }
  if (SrcPos <= Length(Source)) and (Source[SrcPos] in ['p','P']) then
  begin
    Inc(SrcPos);
    expSign := 1;
    if (SrcPos <= Length(Source)) and (Source[SrcPos] = '+') then Inc(SrcPos)
    else if (SrcPos <= Length(Source)) and (Source[SrcPos] = '-') then
      begin expSign := -1; Inc(SrcPos); end;
    while (SrcPos <= Length(Source)) and (Source[SrcPos] in ['0'..'9']) do
    begin
      binExp := binExp * 10 + (Ord(Source[SrcPos]) - 48);
      Inc(SrcPos);
    end;
    binExp := binExp * expSign;
  end;
  { f/F/l/L suffix. The value is carried as double bits either way -- but an
    f/F is a NARROWING and has to be applied, so remember which we saw and round
    once the bits exist (below). l/L is long double: the value is still double bits, the TYPE is long double
    (flag 16, read by the parser). }
  valEnd := SrcPos;
  fSuffix := False;
  { GNU imaginary constants: an i or j before or after the f/l suffix
    (complex.h's I is `(__extension__ 1.0iF)`). feature-c-imaginary-constants }
  if (SrcPos <= Length(Source)) and (Source[SrcPos] in ['i','I','j','J']) then
    begin CLexImag := True; Inc(SrcPos); end;
  if (SrcPos <= Length(Source)) and (Source[SrcPos] in ['f','F','l','L']) then
  begin
    if Source[SrcPos] in ['f','F'] then fSuffix := True;
    { l/L: long double -- the parser types the literal from this flag }
    if Source[SrcPos] in ['l','L'] then CLexLongCount := 1;
    Inc(SrcPos);
  end;
  if not CLexImag and (SrcPos <= Length(Source)) and (Source[SrcPos] in ['i','I','j','J']) then
    begin CLexImag := True; Inc(SrcPos); end;

  if CLexLongCount = 1 then CurTok.SVal := Copy(Source, numStart, valEnd - numStart);
  CurTok.Kind := tkFloat;
  if fSuffix then CLexFloatSuffixF := True;
  if m = 0 then begin CurTok.IVal := 0; Exit; end;

  { value = m * 2**binExp, corrected for the digits after the dot and any we had
    to truncate off the low end }
  binExp := binExp - 4 * fracDigits + 4 * dropped;

  { normalise: lead = index of m's top set bit }
  lead := 0;
  mant := m;
  while mant > 1 do begin mant := mant div 2; Inc(lead); end;

  p52 := 4503599627370496;   { 2**52 }
  mant := m;
  shiftBits := lead - 52;
  if shiftBits > 0 then
  begin
    { drop shiftBits low bits, round to nearest / ties to even }
    roundBit := False;
    for i := 1 to shiftBits do
    begin
      if (mant - (mant div 2) * 2) <> 0 then
      begin
        if i = shiftBits then roundBit := True else sticky := True;
      end;
      mant := mant div 2;
    end;
    if roundBit and (sticky or ((mant - (mant div 2) * 2) <> 0)) then
    begin
      mant := mant + 1;
      if mant >= p52 * 2 then begin mant := mant div 2; Inc(lead); end;
    end;
  end
  else
    for i := 1 to -shiftBits do mant := mant * 2;

  expField := lead + binExp + 1023;
  if expField >= 2047 then
    { overflow -> +Inf, as StrToDoubleBits does }
    CurTok.IVal := 9218868437227405312
  else if expField < -52 then
    CurTok.IVal := 0                      { below half the smallest subnormal }
  else if expField <= 0 then
  begin
    { a subnormal: the leading 1 is stored, shifted down, nearest / ties to even
      bug-c-a-hex-float-constant-below-the-normal-range-is-zero }
    roundBit := False;
    for i := expField to 0 do
    begin
      if roundBit then sticky := True;
      roundBit := (mant - (mant div 2) * 2) <> 0;
      mant := mant div 2;
    end;
    if roundBit and (sticky or ((mant - (mant div 2) * 2) <> 0)) then mant := mant + 1;
    CurTok.IVal := mant;
  end
  else
  begin
    bitsv := mant - p52;                  { strip the implicit leading 1 }
    CurTok.IVal := Int64(expField) * p52 + bitsv;
  end;
  if fSuffix then
  begin
    CurTok.IVal := CFloatBitsRoundedToSingle(CurTok.IVal);
    CLexFloatSuffixF := True;
  end;
end;

{ Scan the fractional/exponent/suffix tail of a C float literal that begins at
  numStart (SrcPos is positioned at the `.` or `e`/`E`), and emit a tkFloat whose
  IVal carries the IEEE-754 double bit pattern (matching the Pascal lexer). }
procedure CLexFloatTail(numStart: Integer);
var fs: AnsiString; valEnd: Integer; fSuffix: Boolean;
begin
  if (SrcPos <= Length(Source)) and (Source[SrcPos] = '.') then
  begin
    Inc(SrcPos);
    while (SrcPos <= Length(Source)) and (Source[SrcPos] in ['0'..'9']) do Inc(SrcPos);
  end;
  if (SrcPos <= Length(Source)) and (Source[SrcPos] in ['e','E']) then
  begin
    Inc(SrcPos);
    if (SrcPos <= Length(Source)) and (Source[SrcPos] in ['+','-']) then Inc(SrcPos);
    while (SrcPos <= Length(Source)) and (Source[SrcPos] in ['0'..'9']) do Inc(SrcPos);
  end;
  valEnd := SrcPos;   { value text ends before any f/F/l/L suffix }
  fSuffix := False;
  { GNU imaginary constants: an i or j before or after the f/l suffix
    (complex.h's I is `(__extension__ 1.0iF)`). feature-c-imaginary-constants }
  if (SrcPos <= Length(Source)) and (Source[SrcPos] in ['i','I','j','J']) then
    begin CLexImag := True; Inc(SrcPos); end;
  if (SrcPos <= Length(Source)) and (Source[SrcPos] in ['f','F','l','L']) then
  begin
    if Source[SrcPos] in ['f','F'] then fSuffix := True;
    { l/L: long double -- the parser types the literal from this flag }
    if Source[SrcPos] in ['l','L'] then CLexLongCount := 1;
    Inc(SrcPos);
  end;
  if not CLexImag and (SrcPos <= Length(Source)) and (Source[SrcPos] in ['i','I','j','J']) then
    begin CLexImag := True; Inc(SrcPos); end;
  fs := Copy(Source, numStart, valEnd - numStart);
  CurTok.Kind := tkFloat;
  if CLexLongCount = 1 then CurTok.SVal := fs;   { long double: 80 bits are read from it (X80FromText) }
  CurTok.IVal := StrToDoubleBits(fs);
  { An `f` suffix narrows: the constant is the nearest FLOAT to the text, not the
    nearest double. Two roundings, in that order -- rounding the decimal straight
    to single would be a different (double-rounding) answer for some texts. }
  if fSuffix then
  begin
    CurTok.IVal := CFloatBitsRoundedToSingle(CurTok.IVal);
    CLexFloatSuffixF := True;
  end;
end;

{ A `# <line> "<path>"` origin marker left by the preprocessor under -g.

  The preprocessor inlines every #include into one buffer, so counting newlines
  here gave the line within the PREPROCESSED text — an 18-line prog.c reported
  line 2068, most of the buffer being stdio.h. The marker says where the
  following line really came from.

  gcc semantics: the marker names the line of the text AFTER it, and the
  marker's own newline is not counted. Anything that does not parse is skipped
  to end of line — a stray `#` cannot be a C token anyway, and guessing would
  be worse than dropping it. }
procedure CLexLineMarker;
var n: Integer; path, encl: AnsiString; ok: Boolean;
begin
  ok := False;
  n := 0;
  path := '';
  encl := '';
  Inc(SrcPos);                                   { the '#' }
  while (SrcPos <= Length(Source)) and (Source[SrcPos] in [' ', #9]) do Inc(SrcPos);
  if (SrcPos <= Length(Source)) and (Source[SrcPos] >= '0') and (Source[SrcPos] <= '9') then
  begin
    while (SrcPos <= Length(Source)) and (Source[SrcPos] >= '0') and (Source[SrcPos] <= '9') do
    begin
      n := n * 10 + (Ord(Source[SrcPos]) - Ord('0'));
      Inc(SrcPos);
    end;
    while (SrcPos <= Length(Source)) and (Source[SrcPos] in [' ', #9]) do Inc(SrcPos);
    if (SrcPos <= Length(Source)) and (Source[SrcPos] = '"') then
    begin
      Inc(SrcPos);
      while (SrcPos <= Length(Source)) and (Source[SrcPos] <> '"') and
            (Source[SrcPos] <> #10) do
      begin
        path := path + Source[SrcPos];
        Inc(SrcPos);
      end;
      if (SrcPos <= Length(Source)) and (Source[SrcPos] = '"') then
      begin
        Inc(SrcPos);
        ok := True;
        { OPTIONAL second quoted field: the innermost enclosing `.c`, which only
          the preprocessor can know (see CPEnclosingCModule). Absent means the
          include stack is inside no module -- a real answer, not a missing one.
          bug-a-c-module-attribution-is-sticky-after-a-crtl-impl-pull }
        while (SrcPos <= Length(Source)) and (Source[SrcPos] in [' ', #9]) do Inc(SrcPos);
        if (SrcPos <= Length(Source)) and (Source[SrcPos] = '"') then
        begin
          Inc(SrcPos);
          while (SrcPos <= Length(Source)) and (Source[SrcPos] <> '"') and
                (Source[SrcPos] <> #10) do
          begin
            encl := encl + Source[SrcPos];
            Inc(SrcPos);
          end;
          if (SrcPos <= Length(Source)) and (Source[SrcPos] = '"') then Inc(SrcPos)
          else encl := '';        { unterminated -- do not trust a partial path }
        end;
      end;
    end;
  end;
  { swallow the rest of the marker line, its newline included and UNCOUNTED }
  while (SrcPos <= Length(Source)) and (Source[SrcPos] <> #10) do Inc(SrcPos);
  if SrcPos <= Length(Source) then Inc(SrcPos);
  if not ok then Exit;
  SrcLine := n;
  CLexUserFile := CPathIsUserC(path);
  { The enclosing C MODULE, tracked whether or not -g is on: the innermost `.c`
    the include stack is inside. A `.h` leaves it alone, so a file-scope static
    defined in a header is attributed to the module that included it — which is
    the translation unit it would belong to in a real build. That is what lets
    the duplicate-definition check tell crtl's fcntl.c and unistd.c apart
    instead of reading two legal statics as a redefinition.
    bug-c-static-functions-in-different-crtl-modules-collide }
  { encl first: for a user .c included by another .c the preprocessor names
    the INCLUDER as the module (CPEnclosingCModule says why) }
  if encl <> '' then CMarkTokModule(TokCount, encl)
  else if CPathIsCModule(path) then CMarkTokModule(TokCount, path)
  else CMarkTokNoModule(TokCount);
  CMarkTokLib(TokCount, CPathIsLibHeader(path));
  { tokens from here belong to `path`. The main translation unit keeps file 1;
    a header interns its own id, so its code lands in the line table as itself
    rather than as a wrong line of the .c file. }
  if path = DbgSrcName then DbgMarkTokFile(TokCount, 1)
  else DbgMarkTokFile(TokCount, DbgFileId(path));
  { ...and the UNGATED twin of that, which is what a diagnostic reads. The line
    above is the DWARF table and returns early without -g, so before this a C
    error inside an included header had no way to name the header at all: it
    printed the line number the header gave it against no file, and the reader
    supplied the `.c` they invoked. That is the worst shape in this class,
    because the number is usually IN RANGE for the `.c` and therefore believable
    -- `inc.h:2` reads as `m.c:2`, an innocent line -- where the Pascal and
    NilPy arms of the same bug produced an out-of-range line that warns the
    reader on sight (d3d5098a5, 584ca8ea8 -- this is the third arm of that
    class, and neither of those commits named it).

    PLANTED UNCONDITIONALLY, the main source included: a marker returning from a
    header to the `.c` must CLOSE the header's range, or every token after the
    `#include` keeps the header's name. `WriteDiagSourceFile` then suppresses
    `path = DbgSrcName` on its own, exactly as it does for the main `.pas`.

    A synthetic marker is never a file. `<crtl-prototype-pull>` reaches the C
    module table through CInsertTokModuleRange and not through this routine, so
    it cannot arrive here -- the guard is the same defensive one the C arm of
    WriteDiagSourceFile carries, kept in step deliberately rather than left to
    the reader to prove unreachable twice. }
  if (path <> '') and (path[1] <> '<') then PasMarkTokFile(TokCount, path);
end;

{ The value of ONE character-constant body, s[pos] being the first byte after
  the opening quote; pos is left just past that character (the closing quote,
  if any, is the caller's). Shared by the lexer and the preprocessor's #if
  evaluator so the two cannot disagree about what 'x' is: #if had no arm for a
  character constant at all and read every one as 0, so gperf's standard
  `#if ... (' ' == 32) && ...` charset guard hit its #error (busybox kconfig's
  zconf.hash.c) and `#if 'A'` was false. Values are the byte, 0..255, as the
  lexer has always produced them. }
{ A wide literal's text is kept as UTF-8 and decoded to wchar_t elements at
  parse time (CWideDecodeNext, cparser.inc), so an ESCAPE in one is appended as
  the UTF-8 form of its VALUE -- which a wchar_t limits, not a char. Values
  past 0x7FFFFFFF take a 7-byte $FE form the decoder also reads, so a full
  32-bit \xFFFFFFFF survives. A \u/\U universal character name goes through
  the same encoder in narrow literals too, where gcc writes it as UTF-8.
  bug-c-a-wide-string-literal-truncates-hex-escapes-above-ff }
procedure CLexAppendUtf8(var s: AnsiString; v: Int64);
var len, i: Integer; b: array[0..6] of Integer;
begin
  v := v and $FFFFFFFF;
  if v < $80 then begin AppendChar(s, Chr(v)); Exit; end;
  if v < $800 then len := 2
  else if v < $10000 then len := 3
  else if v < $200000 then len := 4
  else if v < $4000000 then len := 5
  else if v < $80000000 then len := 6
  else len := 7;
  for i := len - 1 downto 1 do
  begin
    b[i] := $80 or (v and $3F);
    v := v shr 6;
  end;
  if len = 7 then b[0] := $FE
  else b[0] := (($FF00 shr len) and $FF) or v;
  for i := 0 to len - 1 do AppendChar(s, Chr(b[i]));
end;

{ the value of exactly `count` hex digits at s[pos+1..], pos left on the last
  one; fewer digits than that is gcc's "incomplete universal character name",
  an error }
function CLexUcnValue(const s: AnsiString; var pos: Integer; last, count: Integer): Int64;
var k: Integer; ch: Char;
begin
  Result := 0;
  for k := 1 to count do
  begin
    if (pos + 1 > last) or not (s[pos+1] in ['0'..'9','a'..'f','A'..'F']) then
      Error('incomplete universal character name');
    Inc(pos);
    ch := s[pos];
    if ch in ['0'..'9'] then Result := Result * 16 + (Ord(ch) - 48)
    else if ch in ['a'..'f'] then Result := Result * 16 + (Ord(ch) - 87)
    else Result := Result * 16 + (Ord(ch) - 55);
  end;
end;

{ `wide`: the body of an L'...' constant, whose value is a wchar_t: raw UTF-8
  text is one character, and \x / octal escapes keep their full value. }
function CDecodeCharBodyW(const s: AnsiString; var pos: Integer; last: Integer; wide: Boolean): Int64;
var n: Int64; ch: Char; b0, nb, k: Integer;
begin
  Result := 0;
  if pos > last then Exit;
  if s[pos] <> '\' then
  begin
    b0 := Ord(s[pos]) and 255;
    Inc(pos);
    Result := b0;
    if wide and (b0 >= $C0) then
    begin
      if b0 < $E0 then begin nb := 1; Result := b0 and $1F; end
      else if b0 < $F0 then begin nb := 2; Result := b0 and $0F; end
      else begin nb := 3; Result := b0 and $07; end;
      for k := 1 to nb do
        if (pos <= last) and ((Ord(s[pos]) and $C0) = $80) then
        begin
          Result := (Result shl 6) or (Ord(s[pos]) and $3F);
          Inc(pos);
        end;
    end;
    Exit;
  end;
  Inc(pos);
  if pos > last then Exit;
  case s[pos] of
    'n': Result := 10;
    't': Result := 9;
    'r': Result := 13;
    'a': Result := 7;
    'b': Result := 8;
    'f': Result := 12;
    'v': Result := 11;
    'e', 'E': Result := 27;   { GNU: ESC, as gcc and clang read it }
    '\': Result := Ord('\');
    '''': Result := Ord('''');
    '"': Result := Ord('"');
    '0'..'7': begin
      n := Ord(s[pos]) - 48;
      if (pos + 1 <= last) and (s[pos+1] in ['0'..'7']) then
      begin
        Inc(pos); n := n * 8 + (Ord(s[pos]) - 48);
        if (pos + 1 <= last) and (s[pos+1] in ['0'..'7']) then
        begin Inc(pos); n := n * 8 + (Ord(s[pos]) - 48); end;
      end;
      if wide then Result := n else Result := n and 255;
    end;
    'x': begin
      n := 0;
      while (pos + 1 <= last) and (s[pos+1] in ['0'..'9','a'..'f','A'..'F']) do
      begin
        Inc(pos);
        ch := s[pos];
        if ch in ['0'..'9'] then n := n*16 + (Ord(ch)-48)
        else if ch in ['a'..'f'] then n := n*16 + (Ord(ch)-87)
        else n := n*16 + (Ord(ch)-55);
        n := n and $FFFFFFFF;
      end;
      if wide then Result := n else Result := n and 255;
    end;
    'u': Result := CLexUcnValue(s, pos, last, 4);
    'U': Result := CLexUcnValue(s, pos, last, 8);
    else Result := Ord(s[pos]);
  end;
  Inc(pos);
end;

function CDecodeCharBody(const s: AnsiString; var pos: Integer; last: Integer): Int64;
begin
  Result := CDecodeCharBodyW(s, pos, last, False);
end;

function CPlainCharSigned: Boolean; forward;   { real body in symtab.inc }

procedure CLexOne;
var
{$ifdef FPC}
  c: Char;
{$else}
  c: Integer;
{$endif}
  s: AnsiString;
  n: Int64;
  done, wide, wide16, isU8, isU32: Boolean;
  numStart, valEnd, i: Integer;
begin
  { the `double` of a _Float64x read as `long double` }
  if CLexPendingDouble then
  begin
    CLexPendingDouble := False;
    CurTok.SVal := 'double'; CurTok.IVal := 0;
    CLexUnsignedSuffix := False; CLexLongCount := 0; CLexHexOctal := False; CLexFloatSuffixF := False;
    CLexImag := False;
    CurTok.Kind := CKeyword('double');
    Exit;
  end;
  CSkipSpace;
  CurTok.Line := SrcLine; CurTok.SVal := ''; CurTok.IVal := 0;
  CLexUnsignedSuffix := False;
  CLexLongCount := 0;
  CLexHexOctal := False;
  CLexFloatSuffixF := False;
  CLexImag := False;
  if SrcPos > Length(Source) then begin CurTok.Kind := tkEOF; Exit; end;
  c := Source[SrcPos];

  { Wide string/char prefix `L"..."` / `L'...'` — consume the `L`, then lex the
    literal normally (raw UTF-8 bytes into SVal); CurTok.IVal := 1 marks it wide
    so the array-init path decodes UTF-8 -> wchar_t codepoints (00220). }
  wide := False; wide16 := False; isU8 := False; isU32 := False;
  { `U"..."` (char32_t) is L"..." where wchar_t is 32 bits (every Linux
    target); `u"..."` (char16_t) is wide too, marked 2: its elements are
    16-bit units, a code point above U+FFFF a surrogate pair. The C++
    frontend's u""/U"" reach the C text as these. }
  if ((c = 'U') or (c = 'u')) and (SrcPos < Length(Source)) and
     ((Source[SrcPos+1] = '"') or (Source[SrcPos+1] = '''')) then
  begin
    wide := True; wide16 := c = 'u'; isU32 := c = 'U';
    Inc(SrcPos);
    c := Source[SrcPos];
  end;
  if (c = 'L') and (SrcPos < Length(Source)) and
     ((Source[SrcPos+1] = '"') or (Source[SrcPos+1] = '''')) then
  begin
    wide := True;
    Inc(SrcPos);                { consume 'L' -> SrcPos at the quote }
    c := Source[SrcPos];
  end;
  { `u8"..."` (C11) is an ordinary char string of UTF-8 bytes, which is what
    pxx's narrow strings already hold; `u8'c'` (C23) likewise a char. Consume
    the prefix and lex it narrow. libxkbcommon's scanner.c and tests.
    u"..."/U"..." (char16_t/char32_t) are not this and stay unrecognised.
    feature-c-u8-string-literals }
  if (c = 'u') and (SrcPos + 2 <= Length(Source)) and (Source[SrcPos+1] = '8') and
     ((Source[SrcPos+2] = '"') or (Source[SrcPos+2] = '''')) then
  begin
    isU8 := True;
    Inc(SrcPos); Inc(SrcPos);   { consume 'u8' -> SrcPos at the quote }
    c := Source[SrcPos];
  end;

  if c in ['a'..'z','A'..'Z','_'] then
  begin
    s := '';
    while (SrcPos <= Length(Source)) and
          (Source[SrcPos] in ['a'..'z','A'..'Z','0'..'9','_']) do
    begin
      AppendChar(s, Source[SrcPos]);
      Inc(SrcPos);
    end;
    { gcc's alternate spellings of `signed` (e2fsprogs ext2_types.h:
      `typedef __signed__ short __s16`). Not macros in gcc, so `#ifdef
      __signed__` must stay false: renamed here, after preprocessing.
      bug-c-the-signed-keyword-spelling-dunder-signed-is-not-recognised }
    if (s = '__signed__') or (s = '__signed') then s := 'signed';
    { ISO/IEC TS 18661-3 type names, gcc's keywords since gcc 7: glibc's
      headers use them when __GNUC__ >= 7 is claimed (stdlib.h's strtof32;
      below 7 bits/floatn.h typedefs them itself, so they stay names
      there). _Float32 is float, _Float64 and _Float32x double, _Float64x
      long double (x87 extended on x86-64, as in gcc). _Float128 has no
      type in the C front: left a name, so its use is an error rather than
      a silent long double, whose format and calling convention differ.
      feature-c-floatn-type-names }
    if (Length(s) >= 8) and (s[1] = '_') and (s[2] = 'F') and CLexFloatN then
    begin
      if s = '_Float32' then s := 'float'
      else if (s = '_Float64') or (s = '_Float32x') then s := 'double'
      else if s = '_Float64x' then begin s := 'long'; CLexPendingDouble := True; end;
    end;
    { the words CSkipSpace left alone for C90 }
    if CStdC89 and CLexUserFile and
       ((s = 'restrict') or (CGccStrictAnsi and ((s = 'inline') or (s = 'typeof') or (s = 'asm')))) then
      s := '__c89_' + s;
    { C23 keywords that were C11 spellings with an underscore: the same
      meaning, renamed here after preprocessing so `#ifdef bool` stays false
      as it is in C23 (alignas is read in CSkipSpace, as _Alignas is;
      static_assert and typeof the parser knows already).
      true/false are ParseCPrimary's. feature-c-std-c23 }
    if CStdC23 then
    begin
      if s = 'bool' then s := '_Bool'
      else if s = 'alignof' then s := '_Alignof'
      else if s = 'thread_local' then s := '_Thread_local';
    end;
    CurTok.Kind := CKeyword(s);
    CurTok.SVal := s;
    Exit;
  end;

  if c in ['1'..'9'] then
  begin
    numStart := SrcPos;
    n := 0;
    while (SrcPos <= Length(Source)) and (Source[SrcPos] in ['0'..'9']) do
      begin n := n * 10 + (Ord(Source[SrcPos]) - 48); Inc(SrcPos); end;
    { Float literal: a `.` after the digits (`1.5`, `2.`), or an exponent
      `e`/`E` followed by digits or a sign (`1e308`, `1e-3`). }
    if ((SrcPos <= Length(Source)) and (Source[SrcPos] = '.')) or
       ((SrcPos <= Length(Source)) and (Source[SrcPos] in ['e','E']) and
        (SrcPos < Length(Source)) and (Source[SrcPos+1] in ['0'..'9','+','-'])) then
    begin
      CLexFloatTail(numStart);
      Exit;
    end;
    { consume an integer suffix (u/U/l/L, e.g. UL/LL/ULL) — else it dangles as a
      separate identifier token and breaks const expressions like `MAX/sizeof(t)`.
      A u/U suffix marks the literal unsigned (SVal='u'); the parser tags it
      tyUInt32 so `5u - 10` wraps modulo 2^32 like C. }
    while (SrcPos <= Length(Source)) and (Source[SrcPos] in ['u','U','l','L']) do
    begin
      if Source[SrcPos] in ['u','U'] then CLexUnsignedSuffix := True;
      if Source[SrcPos] in ['l','L'] then Inc(CLexLongCount);
      Inc(SrcPos);
    end;
    CurTok.Kind := tkInteger; CurTok.IVal := n; Exit;
  end;

  { 0, 0x hex, or 0 alone }
  if c = '0' then
  begin
    numStart := SrcPos;
    Inc(SrcPos);
    { `0.5` / `0e3` / `08.5` / `017e1` — a float beginning with 0 (but not
      `0x` hex) }
    i := SrcPos;
    while (i <= Length(Source)) and (Source[i] in ['0'..'9']) do Inc(i);
    if (i <= Length(Source)) and
       ((Source[i] = '.') or
        ((Source[i] in ['e','E']) and (i < Length(Source)) and
         (Source[i+1] in ['0'..'9','+','-']))) then
    begin
      SrcPos := i;
      CLexFloatTail(numStart);
      Exit;
    end;
    if (SrcPos <= Length(Source)) and
       ((Source[SrcPos] = 'x') or (Source[SrcPos] = 'X')) then
    begin
      Inc(SrcPos);
      { C99 hex FLOAT (0x1.0p-28f) vs hex integer: scan past the hex digits and look
        for a `.` or a `p`/`P`. Only those two make it a float -- a bare `0x1f` is the
        integer 31 with no suffix, and `0xEp` cannot occur (p is not a hex digit). }
      done := False; i := SrcPos;
      while (i <= Length(Source)) and
            ((Source[i] in ['0'..'9']) or (Source[i] in ['a'..'f']) or
             (Source[i] in ['A'..'F'])) do Inc(i);
      if (i <= Length(Source)) and ((Source[i] = '.') or (Source[i] in ['p','P'])) then
      begin
        CLexHexFloatTail(numStart);
        Exit;
      end;
      n := 0; done := False;
      CLexHexOctal := True;
      while (SrcPos <= Length(Source)) and not done do
      begin
        c := Source[SrcPos];
        if c in ['0'..'9'] then begin n := n*16 + (Ord(c)-48); Inc(SrcPos); end
        else if c in ['a'..'f'] then begin n := n*16 + (Ord(c)-87); Inc(SrcPos); end
        else if c in ['A'..'F'] then begin n := n*16 + (Ord(c)-55); Inc(SrcPos); end
        else done := True;
      end;
    end
    else if (SrcPos < Length(Source)) and (Source[SrcPos] in ['b','B']) and
            (Source[SrcPos+1] in ['0','1']) then
    begin
      { a BINARY literal, 0b101 -- GNU C and C23. It lexed as `0` and an
        identifier `b101`: amdgpu's `case 0b001:` and `0b11` arguments.
        bug-c-binary-integer-literals-are-not-lexed }
      Inc(SrcPos);
      n := 0;
      CLexHexOctal := True;   { like hex and octal: may be unsigned to fit (6.4.4.1p5) }
      while (SrcPos <= Length(Source)) and (Source[SrcPos] in ['0','1']) do
        begin n := n * 2 + (Ord(Source[SrcPos]) - 48); Inc(SrcPos); end;
    end else begin
      { C octal: a leading 0 followed by digits is base 8 (e.g. 0100 = 64, as in
        the O_* fcntl flags). The leading 0 was already consumed above. }
      n := 0;
      if (SrcPos <= Length(Source)) and (Source[SrcPos] in ['0'..'7']) then CLexHexOctal := True;
      while (SrcPos <= Length(Source)) and (Source[SrcPos] in ['0'..'7']) do
        begin n := n * 8 + (Ord(Source[SrcPos]) - 48); Inc(SrcPos); end;
      if (SrcPos <= Length(Source)) and (Source[SrcPos] in ['8', '9']) then
        Error('invalid digit "' + Source[SrcPos] + '" in octal constant');
    end;
    { consume an integer suffix (u/U/l/L) on hex/octal/decimal-zero literals;
      u/U marks unsigned (SVal='u') -> parser tags tyUInt32 }
    while (SrcPos <= Length(Source)) and (Source[SrcPos] in ['u','U','l','L']) do
    begin
      if Source[SrcPos] in ['u','U'] then CLexUnsignedSuffix := True;
      if Source[SrcPos] in ['l','L'] then Inc(CLexLongCount);
      Inc(SrcPos);
    end;
    CurTok.Kind := tkInteger; CurTok.IVal := n; Exit;
  end;

  if c = '"' then
  begin
    Inc(SrcPos);
    s := '';
    while (SrcPos <= Length(Source)) and (Source[SrcPos] <> '"') do
    begin
      if Source[SrcPos] = '\' then
      begin
        Inc(SrcPos);
        if SrcPos <= Length(Source) then
        begin
          case Source[SrcPos] of
            'n': AppendChar(s, #10);
            't': AppendChar(s, #9);
            'r': AppendChar(s, #13);
            'a': AppendChar(s, #7);
            'b': AppendChar(s, #8);
            'f': AppendChar(s, #12);
            'v': AppendChar(s, #11);
            'e', 'E': AppendChar(s, #27);   { GNU: ESC, as gcc and clang read it }
            '\': AppendChar(s, '\');
            '"': AppendChar(s, '"');
            '''': AppendChar(s, '''');
            '0'..'7': begin
              { Octal escape \N / \NN / \NNN — consume leading digit here,
                extra digits inside; outer Inc handles the last digit. }
              n := Ord(Source[SrcPos]) - 48;
              if (SrcPos + 1 <= Length(Source)) and (Source[SrcPos+1] in ['0'..'7']) then
              begin
                Inc(SrcPos); n := n * 8 + (Ord(Source[SrcPos]) - 48);
                if (SrcPos + 1 <= Length(Source)) and (Source[SrcPos+1] in ['0'..'7']) then
                begin Inc(SrcPos); n := n * 8 + (Ord(Source[SrcPos]) - 48); end;
              end;
              if wide then CLexAppendUtf8(s, n) else AppendChar(s, Chr(n and 255));
            end;
            'x': begin
              { Hex escape \xNN... — SrcPos on 'x', consume hex digits; last
                digit is left for outer Inc. }
              n := 0;
              while (SrcPos + 1 <= Length(Source)) and
                    (Source[SrcPos+1] in ['0'..'9','a'..'f','A'..'F']) do
              begin
                Inc(SrcPos);
                c := Source[SrcPos];
                if c in ['0'..'9'] then n := n*16 + (Ord(c)-48)
                else if c in ['a'..'f'] then n := n*16 + (Ord(c)-87)
                else n := n*16 + (Ord(c)-55);
                n := n and $FFFFFFFF;
              end;
              if wide then CLexAppendUtf8(s, n) else AppendChar(s, Chr(n and 255));
            end;
            'u': CLexAppendUtf8(s, CLexUcnValue(Source, SrcPos, Length(Source), 4));
            'U': CLexAppendUtf8(s, CLexUcnValue(Source, SrcPos, Length(Source), 8));
            else  AppendChar(s, Source[SrcPos]);
          end;
          Inc(SrcPos);
        end;
      end
      else
      begin
        AppendChar(s, Source[SrcPos]);
        Inc(SrcPos);
      end;
    end;
    if SrcPos <= Length(Source) then Inc(SrcPos);
    CurTok.Kind := tkString; CurTok.SVal := s;
    if isU32 then CLexUnsignedSuffix := True;   { its units are char32_t }
    if wide16 then CurTok.IVal := 2
    else if wide then CurTok.IVal := 1;   { wide string L"..." — decoded at parse time }
    Exit;
  end;

  if c = '''' then
  begin
    Inc(SrcPos);
    CurTok.IVal := CDecodeCharBodyW(Source, SrcPos, Length(Source), wide);
    { it is a char converted to int: '\xff' is -1 where char is signed, so
      `*p == '\xff'` was never true. u8'x' is an unsigned char.
      bug-c-a-character-constant-above-7f-is-positive }
    if (not wide) and (not isU8) and (CurTok.IVal > 127) and (CurTok.IVal < 256) and
       CPlainCharSigned then
    begin
      CurTok.IVal := CurTok.IVal - 256;
      CLexFloatSuffixF := True;   { on a NEGATIVE integer: this, and no literal of 2^63 or more }
    end;
    if (SrcPos <= Length(Source)) and (Source[SrcPos] = '''') then Inc(SrcPos);
    { char32_t is unsigned: `-U'a' > 0` bug-c-a-char32-t-constant-is-signed }
    if isU32 then CLexUnsignedSuffix := True;
    if wide16 then CLexFloatSuffixF := True;   { on an integer: char16_t, an unsigned short }
    CurTok.Kind := tkInteger; Exit;
  end;

  Inc(SrcPos);
  case c of
    '+': begin
           if (SrcPos <= Length(Source)) and (Source[SrcPos] = '+') then begin Inc(SrcPos); CurTok.Kind := tkPlusPlus; end
           else if (SrcPos <= Length(Source)) and (Source[SrcPos] = '=') then begin Inc(SrcPos); CurTok.Kind := tkPlusEq; end
           else CurTok.Kind := tkPlus;
         end;
    '-': begin
           if (SrcPos <= Length(Source)) and (Source[SrcPos] = '-') then begin Inc(SrcPos); CurTok.Kind := tkMinusMinus; end
           else if (SrcPos <= Length(Source)) and (Source[SrcPos] = '>') then begin Inc(SrcPos); CurTok.Kind := tkDot; end
           else if (SrcPos <= Length(Source)) and (Source[SrcPos] = '=') then begin Inc(SrcPos); CurTok.Kind := tkMinusEq; end
           else CurTok.Kind := tkMinus;
         end;
    '*': begin
           if (SrcPos <= Length(Source)) and (Source[SrcPos] = '=') then begin Inc(SrcPos); CurTok.Kind := tkStarEq; end
           else CurTok.Kind := tkStar;
         end;
    '/': begin
           if (SrcPos <= Length(Source)) and (Source[SrcPos] = '=') then begin Inc(SrcPos); CurTok.Kind := tkSlashEq; end
           else CurTok.Kind := tkSlash;
         end;
    '%': begin
           if (SrcPos <= Length(Source)) and (Source[SrcPos] = '=') then begin Inc(SrcPos); CurTok.Kind := tkModEq; end
           else CurTok.Kind := tkMod;
         end;
    '(': begin CurTok.Kind := tkLParen; Inc(CLexParenDepth); end;
    ')': begin
           if (CLexAtomicTop > 0) and (CLexAtomicStack[CLexAtomicTop - 1] = CLexParenDepth) then
           begin
             { the `)` of an `_Atomic(T)` whose `_Atomic(` CSkipSpace dropped }
             Dec(CLexAtomicTop);
             CLexOne;
             Exit;
           end;
           CurTok.Kind := tkRParen;
           Dec(CLexParenDepth);
         end;
    '[': CurTok.Kind := tkLBrack;
    ']': CurTok.Kind := tkRBrack;
    '{': CurTok.Kind := tkBegin;
    '}': CurTok.Kind := tkEnd;
    ';': CurTok.Kind := tkSemicolon;
    ',': CurTok.Kind := tkComma;
    '.': begin
           { A float may begin with the dot (`.5f`, `.25`). Only a DIGIT makes it one,
             so `...` and `p->m` still lex as dots. SrcPos is already past the `.`, and
             CLexFloatTail wants to start ON it. }
           if (SrcPos <= Length(Source)) and (Source[SrcPos] in ['0'..'9']) then
           begin
             Dec(SrcPos);
             CLexFloatTail(SrcPos);
             Exit;
           end;
           CurTok.Kind := tkDot;
         end;
    ':': CurTok.Kind := tkColon;
    '?': CurTok.Kind := tkQuestion;
    '~': CurTok.Kind := tkNot;
    '^': begin
           if (SrcPos <= Length(Source)) and (Source[SrcPos] = '=') then begin Inc(SrcPos); CurTok.Kind := tkXorEq; end
           else CurTok.Kind := tkXor;
         end;
    '&': begin
           if (SrcPos <= Length(Source)) and (Source[SrcPos] = '&') then begin Inc(SrcPos); CurTok.Kind := tkAnd; end
           else if (SrcPos <= Length(Source)) and (Source[SrcPos] = '=') then begin Inc(SrcPos); CurTok.Kind := tkAmpEq; end
           else CurTok.Kind := tkAmp;
         end;
    '|': begin
           if (SrcPos <= Length(Source)) and (Source[SrcPos] = '|') then begin Inc(SrcPos); CurTok.Kind := tkOr; end
           else if (SrcPos <= Length(Source)) and (Source[SrcPos] = '=') then begin Inc(SrcPos); CurTok.Kind := tkPipeEq; end
           else CurTok.Kind := tkPipe;
         end;
    '!': begin
           if (SrcPos <= Length(Source)) and (Source[SrcPos] = '=') then
             begin Inc(SrcPos); CurTok.Kind := tkNeq; end
           else CurTok.Kind := tkLogNot;   { logical not; `~` stays tkNot }
         end;
    '=': begin
           if (SrcPos <= Length(Source)) and (Source[SrcPos] = '=') then
             begin Inc(SrcPos); CurTok.Kind := tkEq; end
           else CurTok.Kind := tkAssign;
         end;
    '<': begin
           if (SrcPos <= Length(Source)) and (Source[SrcPos] = '<') then
             begin
               Inc(SrcPos);
               if (SrcPos <= Length(Source)) and (Source[SrcPos] = '=') then
                 begin Inc(SrcPos); CurTok.Kind := tkShlEq; end
               else CurTok.Kind := tkShl;
             end
           else if (SrcPos <= Length(Source)) and (Source[SrcPos] = '=') then
             begin Inc(SrcPos); CurTok.Kind := tkLe; end
           else CurTok.Kind := tkLt;
         end;
    '>': begin
           if (SrcPos <= Length(Source)) and (Source[SrcPos] = '>') then
             begin
               Inc(SrcPos);
               if (SrcPos <= Length(Source)) and (Source[SrcPos] = '=') then
                 begin Inc(SrcPos); CurTok.Kind := tkShrEq; end
               else CurTok.Kind := tkShr;
             end
           else if (SrcPos <= Length(Source)) and (Source[SrcPos] = '=') then
             begin Inc(SrcPos); CurTok.Kind := tkGe; end
           else CurTok.Kind := tkGt;
         end;
    else CurTok.Kind := tkIdent; { unknown punctuation — skip }
  end;
end;

{ A long identifier's characters, shared. The C that the C++ frontend
  writes names each instance by its mangled name, thousands of characters
  for std::variant over llvm's ~100-alternative tomp::ClauseT, and names it
  at every use: OpenMPDecompositionTest.cpp's C filled the 64 MB pool with
  copies ("token char pool overflow"). An identifier of 24 characters or
  more is looked up by hash and, if the same text is in the pool already,
  its token points there. A hit is checked character by character, so a
  stale slot (the pool rewound) only costs a miss. Only identifiers: the
  pool text of a token is never written in place afterwards. }
var CLexIdHash: array of Integer;   { slot -> pool offset + 1, 0 = empty }
    CLexIdHashLen: array of Integer;
    CLexIdHashN: Integer = 0;

function CLexIdHashOf(const s: AnsiString): LongWord;
var i: Integer; h: LongWord;
begin
  h := 2166136261;
  for i := 1 to Length(s) do h := (h xor Ord(s[i])) * 16777619;
  Result := h;
end;

function CLexIdSame(off: Integer; const s: AnsiString): Boolean;
var i: Integer;
begin
  Result := False;
  if (off < 0) or (off + Length(s) > TokCharLen) then Exit;
  for i := 1 to Length(s) do
    if TokChars[off + i - 1] <> s[i] then Exit;
  Result := True;
end;

procedure CLexIdRehash;
var oldH, oldL: array of Integer; i, j, n: Integer; h: LongWord; t: AnsiString; k: Integer;
begin
  oldH := CLexIdHash; oldL := CLexIdHashLen;
  n := Length(oldH) * 2;
  if n < 4096 then n := 4096;
  SetLength(CLexIdHash, 0); SetLength(CLexIdHashLen, 0);
  SetLength(CLexIdHash, n); SetLength(CLexIdHashLen, n);
  CLexIdHashN := 0;
  for i := 0 to Length(oldH) - 1 do
    if (oldH[i] > 0) and (oldH[i] - 1 + oldL[i] <= TokCharLen) then
    begin
      SetLength(t, oldL[i]);
      for k := 1 to oldL[i] do t[k] := TokChars[oldH[i] - 1 + k - 1];
      h := CLexIdHashOf(t);
      j := Integer(h and LongWord(n - 1));
      while CLexIdHash[j] <> 0 do j := (j + 1) and (n - 1);
      CLexIdHash[j] := oldH[i]; CLexIdHashLen[j] := oldL[i];
      Inc(CLexIdHashN);
    end;
end;

{ the pool offset of s if it is there already, else -1 }
function CLexIdFind(const s: AnsiString; var slot: Integer): Integer;
var j, n: Integer;
begin
  Result := -1;
  if (CLexIdHashN + 1) * 2 > Length(CLexIdHash) then CLexIdRehash;
  n := Length(CLexIdHash);
  j := Integer(CLexIdHashOf(s) and LongWord(n - 1));
  while CLexIdHash[j] <> 0 do
  begin
    if (CLexIdHashLen[j] = Length(s)) and CLexIdSame(CLexIdHash[j] - 1, s) then
    begin
      Result := CLexIdHash[j] - 1; Exit;
    end;
    j := (j + 1) and (n - 1);
  end;
  slot := j;
end;

procedure CLexAll;
var off, len, i, idSlot, idOff: Integer; k: TTokenKind;
begin
  CLexParenDepth := 0; CLexAtomicTop := 0;
  CLexAliasCount := 0;
  CLexCleanCount := 0;
  CAttrCleanupFn := '';
  CAttrPacked := False;
  CAttrAligned := False;
  CAttrAlignValue := 0;
  CAttrModeBytes := 0;
  CAttrVector := False; CVecPend := -1;
  CAttrWeak := False; CAttrVis := 0;
  CLexSawInline := False;
  CAttrGnuInline := False;
  CAttrNaked := False;
  CAttrCtor := 0;
  CAttrUsed := False; CAttrUsedTokCount := 0;
  CAttrMsAbi := False; CAttrMsAbiTokCount := 0;
  CAttrConv386 := 0; CAttrConvTokCount := 0;
  CAttrSection := '';
  TokCount := 0; TokCharLen := 0;
  CLexTdCount := 0;
  CAttrPendCount := 0;
  CLexVolatilePending := False;
  CLexPendingDouble := False;
  CLexFloatN := CPGnucMajor >= 7;
  CLexUserFile := True;
  repeat
    CLexOne;
    k := CurTok.Kind;
    EnsureTokCapacity(TokCount + 1);
    Tokens[TokCount].Kind    := k;
    Tokens[TokCount].IVal    := CurTok.IVal;
    Tokens[TokCount].Line    := CurTok.Line;
    CAttrFlags[TokCount] := 0;
    if CAttrPacked then CAttrFlags[TokCount] := CAttrFlags[TokCount] or 1;
    if CAttrAligned then CAttrFlags[TokCount] := CAttrFlags[TokCount] or 2;
    if CAttrCleanupFn <> '' then
    begin
      if CLexCleanCount >= Length(CLexCleanTok) then
      begin
        SetLength(CLexCleanTok, CLexCleanCount * 2 + 16);
        SetLength(CLexCleanFn, CLexCleanCount * 2 + 16);
        SetLength(CLexCleanOff, CLexCleanCount * 2 + 16);
        SetLength(CLexCleanLine, CLexCleanCount * 2 + 16);
      end;
      CLexCleanTok[CLexCleanCount] := TokCount;
      CAttrFlags[TokCount] := CAttrFlags[TokCount] or $2000;   { carries a cleanup(fn) }
      CLexCleanFn[CLexCleanCount] := CAttrCleanupFn;
      Inc(CLexCleanCount);
      CAttrCleanupFn := '';
    end;
    if CLexUnsignedSuffix then CAttrFlags[TokCount] := CAttrFlags[TokCount] or 4;
    if CLexLongCount >= 1 then CAttrFlags[TokCount] := CAttrFlags[TokCount] or 16;
    if CLexLongCount >= 2 then CAttrFlags[TokCount] := CAttrFlags[TokCount] or 32;
    if CLexHexOctal then CAttrFlags[TokCount] := CAttrFlags[TokCount] or 8;
    if CLexFloatSuffixF then CAttrFlags[TokCount] := CAttrFlags[TokCount] or 64;
    CAttrAlignValues[TokCount] := CAttrAlignEncode(CAttrAlignValue);
    { CAttrAlignValues packs three things: the aligned(N) value in bits 0..15
      (readers mask it), weak in bit 16, the mode(..) width in bits 24..31. }
    if CAttrModeBytes > 0 then
    begin
      CAttrFlags[TokCount] := CAttrFlags[TokCount] or 128;
      CAttrAlignValues[TokCount] := (CAttrAlignValues[TokCount] and $FFFF) or (CAttrModeBytes shl 24);
      CAttrModeBytes := 0;
    end;
    if CAttrVector then
    begin
      { a mode attribute beside it would share the bits: not readable }
      if (CAttrFlags[TokCount] and 128) <> 0 then CAttrVecLog := 63;
      CAttrFlags[TokCount] := CAttrFlags[TokCount] and not 128;
      CAttrAlignValues[TokCount] := (CAttrAlignValues[TokCount] and $FFFFFF) or (CAttrVecLog shl 24) or $40000000;
      CVecSeen := True;
      CAttrVector := False;
    end;
    if CAttrWeak then
    begin
      CAttrAlignValues[TokCount] := CAttrAlignValues[TokCount] or $10000;
      CAttrWeak := False;
    end;
    if CLexVolatilePending then
    begin
      CAttrFlags[TokCount] := CAttrFlags[TokCount] or $8000;
      CLexVolatilePending := False;
    end;
    if CAttrVis <> 0 then
    begin
      CAttrFlags[TokCount] := CAttrFlags[TokCount] or (CAttrVis shl 12);
      CAttrVis := 0;
    end;
    if CLexSawInline then
    begin
      CAttrFlags[TokCount] := CAttrFlags[TokCount] or $400;
      CLexSawInline := False;
    end;
    if CAttrGnuInline then
    begin
      CAttrFlags[TokCount] := CAttrFlags[TokCount] or $800;
      CAttrGnuInline := False;
    end;
    if CAttrNaked then
    begin
      CAttrFlags[TokCount] := CAttrFlags[TokCount] or $4000;
      CAttrNaked := False;
    end;
    if CAttrCtor <> 0 then
    begin
      CAttrFlags[TokCount] := CAttrFlags[TokCount] or (CAttrCtor shl 8);
      CAttrCtor := 0;
    end;
    if CAttrUsed then
    begin
      if CAttrUsedTokCount >= Length(CAttrUsedToks) then
        SetLength(CAttrUsedToks, 2 * CAttrUsedTokCount + 16);
      CAttrUsedToks[CAttrUsedTokCount] := TokCount;
      Inc(CAttrUsedTokCount);
      CAttrUsed := False;
    end;
    if CAttrMsAbi then
    begin
      if CAttrMsAbiTokCount >= Length(CAttrMsAbiToks) then
        SetLength(CAttrMsAbiToks, 2 * CAttrMsAbiTokCount + 64);
      CAttrMsAbiToks[CAttrMsAbiTokCount] := TokCount;
      Inc(CAttrMsAbiTokCount);
      CAttrMsAbi := False;
    end;
    if CAttrConv386 <> 0 then
    begin
      if CAttrConvTokCount >= Length(CAttrConvToks) then
      begin
        SetLength(CAttrConvToks, 2 * CAttrConvTokCount + 64);
        SetLength(CAttrConvVals, 2 * CAttrConvTokCount + 64);
      end;
      CAttrConvToks[CAttrConvTokCount] := TokCount;
      CAttrConvVals[CAttrConvTokCount] := CAttrConv386;
      Inc(CAttrConvTokCount);
      CAttrConv386 := 0;
    end;
    if CAttrSection <> '' then
    begin
      CAttrAlignValues[TokCount] := CAttrAlignValues[TokCount] or (CAttrSecIndex(CAttrSection) shl 17);
      CAttrSection := '';
    end;
    CAttrPacked := False;
    CAttrAligned := False;
    CAttrAlignValue := 0;
    if (k = tkIdent) or (k = tkString) or
       ((k = tkFloat) and (CurTok.SVal <> '') and not CLexImag) then
    begin
      off := TokCharLen;
      len := Length(CurTok.SVal);
      idSlot := -1;
      if (k = tkIdent) and (len >= 24) then
      begin
        idOff := CLexIdFind(CurTok.SVal, idSlot);
        if idOff >= 0 then
        begin
          Tokens[TokCount].SOffset := idOff;
          Tokens[TokCount].SLen    := len;
          len := -1;
        end;
      end;
      if len >= 0 then
      begin
        if not TokCharFits(TokCharLen + len) then Error('token char pool overflow');
        Tokens[TokCount].SOffset := off;
        Tokens[TokCount].SLen    := len;
        for i := 1 to len do
        begin
          TokChars[TokCharLen] := CurTok.SVal[i];
          Inc(TokCharLen);
        end;
        if idSlot >= 0 then
        begin
          CLexIdHash[idSlot] := off + 1; CLexIdHashLen[idSlot] := len;
          Inc(CLexIdHashN);
        end;
      end;
    end
    else
    begin
      Tokens[TokCount].SOffset := 0;
      Tokens[TokCount].SLen    := 0;
      { an imaginary float literal (`2.0i`) is marked in the token itself, so
        the mark moves with it when tokens are inserted or a declaration is
        split; no characters are stored. CTokIsImag reads it. }
      if (k = tkFloat) and CLexImag then Tokens[TokCount].SLen := -1;
    end;
    if (CLexCleanCount > 0) and (CLexCleanTok[CLexCleanCount - 1] = TokCount) then
    begin
      CLexCleanOff[CLexCleanCount - 1] := Tokens[TokCount].SOffset;
      CLexCleanLine[CLexCleanCount - 1] := Tokens[TokCount].Line;
    end;
    if Tokens[TokCount].Kind = tkSemicolon then CLexNoteTypedef(TokCount);
    Inc(TokCount); EnsureTokCapacity(TokCount+1);
  until k = tkEOF;
  { The C region ENDS HERE, and saying so is what keeps its tkEOF alive.

    Both appenders -- CLexAppend below and its Pascal twin in lexer.inc -- delete
    a trailing tkEOF, and both guard that on `MainProgramTokCount =
    TOK_UNBOUNDED`, i.e. on the frontend never having said where its program
    ends. compiler.pas sets that sentinel once, commented "= not set yet; the
    frontends overwrite it". The NilPy branch overwrites it. The C branch did
    not, so every C program's EOF was deleted the moment a unit was appended --
    which made `while CurTok.Kind <> tkEOF` a test that CANNOT FIRE until the
    whole appended Pascal RTL has been parsed as C, and each of the C parser's
    three loop families grew its own substitute for the missing end.

    Set here rather than in compiler.pas beside the NilPy line: the lexer is what
    knows it has finished the main source, and CLexAll has exactly one caller. }
  MainProgramTokCount := TokCount;
end;

function CLexAppend(const srcText: AnsiString): Integer;
var
  savedSrcPos, savedSrcLine: Integer;
  unitStart, len, i, off: Integer;
  sval: AnsiString;
  k: TTokenKind;
begin
  CAttrPacked := False;
  CAttrAligned := False;
  CAttrAlignValue := 0;
  CAttrModeBytes := 0;
  CAttrVector := False; CVecPend := -1;
  CAttrWeak := False; CAttrVis := 0;
  CLexSawInline := False;
  CAttrGnuInline := False;
  CAttrNaked := False;
  CAttrCtor := 0;
  CAttrUsed := False;
  CAttrMsAbi := False;
  CAttrConv386 := 0;
  CAttrSection := '';
  SavedLexSource := Source;
  savedSrcPos := SrcPos;
  savedSrcLine := SrcLine;

  Source := srcText;
  SrcPos := 1;
  SrcLine := 1;
  CLexParenDepth := 0; CLexAtomicTop := 0;

  if (MainProgramTokCount = TOK_UNBOUNDED) and (TokCount > 0) and (Tokens[TokCount-1].Kind = tkEOF) then
  begin
    Dec(TokCount);
    unitStart := TokCount;
  end
  else
    unitStart := TokCount;
  { Close whatever PASCAL source range was open, with a mark that names no file.
    The Pascal ranges (PasSrcRange*, read by Error to say `in: <path>`) have a
    start and no end, so without this a C token appended AFTER an ambiently
    pulled Pascal unit would inherit that unit's path and the diagnostic would
    blame builtinheap for a line of C. Empty = unknown = say nothing.
    bug-a-a-parse-error-in-a-used-unit-reports-a-line-in-no-file }
  PasMarkTokFile(unitStart, '');

  repeat
    CLexOne;
    k := CurTok.Kind;
    EnsureTokCapacity(TokCount + 1);
    Tokens[TokCount].Kind    := k;
    Tokens[TokCount].IVal    := CurTok.IVal;
    Tokens[TokCount].Line    := CurTok.Line;
    CAttrFlags[TokCount] := 0;
    if CAttrPacked then CAttrFlags[TokCount] := CAttrFlags[TokCount] or 1;
    if CAttrAligned then CAttrFlags[TokCount] := CAttrFlags[TokCount] or 2;
    if CAttrCleanupFn <> '' then
    begin
      if CLexCleanCount >= Length(CLexCleanTok) then
      begin
        SetLength(CLexCleanTok, CLexCleanCount * 2 + 16);
        SetLength(CLexCleanFn, CLexCleanCount * 2 + 16);
        SetLength(CLexCleanOff, CLexCleanCount * 2 + 16);
        SetLength(CLexCleanLine, CLexCleanCount * 2 + 16);
      end;
      CLexCleanTok[CLexCleanCount] := TokCount;
      CAttrFlags[TokCount] := CAttrFlags[TokCount] or $2000;   { carries a cleanup(fn) }
      CLexCleanFn[CLexCleanCount] := CAttrCleanupFn;
      Inc(CLexCleanCount);
      CAttrCleanupFn := '';
    end;
    if CLexUnsignedSuffix then CAttrFlags[TokCount] := CAttrFlags[TokCount] or 4;
    if CLexLongCount >= 1 then CAttrFlags[TokCount] := CAttrFlags[TokCount] or 16;
    if CLexLongCount >= 2 then CAttrFlags[TokCount] := CAttrFlags[TokCount] or 32;
    if CLexHexOctal then CAttrFlags[TokCount] := CAttrFlags[TokCount] or 8;
    if CLexFloatSuffixF then CAttrFlags[TokCount] := CAttrFlags[TokCount] or 64;
    CAttrAlignValues[TokCount] := CAttrAlignEncode(CAttrAlignValue);
    { CAttrAlignValues packs three things: the aligned(N) value in bits 0..15
      (readers mask it), weak in bit 16, the mode(..) width in bits 24..31. }
    if CAttrModeBytes > 0 then
    begin
      CAttrFlags[TokCount] := CAttrFlags[TokCount] or 128;
      CAttrAlignValues[TokCount] := (CAttrAlignValues[TokCount] and $FFFF) or (CAttrModeBytes shl 24);
      CAttrModeBytes := 0;
    end;
    if CAttrVector then
    begin
      { a mode attribute beside it would share the bits: not readable }
      if (CAttrFlags[TokCount] and 128) <> 0 then CAttrVecLog := 63;
      CAttrFlags[TokCount] := CAttrFlags[TokCount] and not 128;
      CAttrAlignValues[TokCount] := (CAttrAlignValues[TokCount] and $FFFFFF) or (CAttrVecLog shl 24) or $40000000;
      CVecSeen := True;
      CAttrVector := False;
    end;
    if CAttrWeak then
    begin
      CAttrAlignValues[TokCount] := CAttrAlignValues[TokCount] or $10000;
      CAttrWeak := False;
    end;
    if CLexVolatilePending then
    begin
      CAttrFlags[TokCount] := CAttrFlags[TokCount] or $8000;
      CLexVolatilePending := False;
    end;
    if CAttrVis <> 0 then
    begin
      CAttrFlags[TokCount] := CAttrFlags[TokCount] or (CAttrVis shl 12);
      CAttrVis := 0;
    end;
    if CLexSawInline then
    begin
      CAttrFlags[TokCount] := CAttrFlags[TokCount] or $400;
      CLexSawInline := False;
    end;
    if CAttrGnuInline then
    begin
      CAttrFlags[TokCount] := CAttrFlags[TokCount] or $800;
      CAttrGnuInline := False;
    end;
    if CAttrNaked then
    begin
      CAttrFlags[TokCount] := CAttrFlags[TokCount] or $4000;
      CAttrNaked := False;
    end;
    if CAttrCtor <> 0 then
    begin
      CAttrFlags[TokCount] := CAttrFlags[TokCount] or (CAttrCtor shl 8);
      CAttrCtor := 0;
    end;
    if CAttrUsed then
    begin
      if CAttrUsedTokCount >= Length(CAttrUsedToks) then
        SetLength(CAttrUsedToks, 2 * CAttrUsedTokCount + 16);
      CAttrUsedToks[CAttrUsedTokCount] := TokCount;
      Inc(CAttrUsedTokCount);
      CAttrUsed := False;
    end;
    if CAttrMsAbi then
    begin
      if CAttrMsAbiTokCount >= Length(CAttrMsAbiToks) then
        SetLength(CAttrMsAbiToks, 2 * CAttrMsAbiTokCount + 64);
      CAttrMsAbiToks[CAttrMsAbiTokCount] := TokCount;
      Inc(CAttrMsAbiTokCount);
      CAttrMsAbi := False;
    end;
    if CAttrConv386 <> 0 then
    begin
      if CAttrConvTokCount >= Length(CAttrConvToks) then
      begin
        SetLength(CAttrConvToks, 2 * CAttrConvTokCount + 64);
        SetLength(CAttrConvVals, 2 * CAttrConvTokCount + 64);
      end;
      CAttrConvToks[CAttrConvTokCount] := TokCount;
      CAttrConvVals[CAttrConvTokCount] := CAttrConv386;
      Inc(CAttrConvTokCount);
      CAttrConv386 := 0;
    end;
    if CAttrSection <> '' then
    begin
      CAttrAlignValues[TokCount] := CAttrAlignValues[TokCount] or (CAttrSecIndex(CAttrSection) shl 17);
      CAttrSection := '';
    end;
    CAttrPacked := False;
    CAttrAligned := False;
    CAttrAlignValue := 0;
    sval := CurTok.SVal;
    len  := Length(sval);
    if not TokCharFits(TokCharLen + len) then Error('token char pool overflow');
    Tokens[TokCount].SOffset := TokCharLen;
    Tokens[TokCount].SLen    := len;
    i := 1;
    while i <= len do
    begin
      TokChars[TokCharLen] := sval[i];
      Inc(TokCharLen);
      Inc(i);
    end;
    if (CurTok.Kind = tkFloat) and CLexImag then Tokens[TokCount].SLen := -1;   { see CLexAll }
    if (CLexCleanCount > 0) and (CLexCleanTok[CLexCleanCount - 1] = TokCount) then
    begin
      CLexCleanOff[CLexCleanCount - 1] := Tokens[TokCount].SOffset;
      CLexCleanLine[CLexCleanCount - 1] := Tokens[TokCount].Line;
    end;
    if Tokens[TokCount].Kind = tkSemicolon then CLexNoteTypedef(TokCount);
    Inc(TokCount); EnsureTokCapacity(TokCount+1);
  until k = tkEOF;

  Source := SavedLexSource;
  SrcPos := savedSrcPos;
  SrcLine := savedSrcLine;
  Result := unitStart;
end;
