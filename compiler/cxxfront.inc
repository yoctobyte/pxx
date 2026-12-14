{ ===========================================================================
  cxxfront.inc -- the C++ frontend: C++ lowered to C, the way Cfront did it.

  A contained side project (owner 2026-12-07): the C frontend is not touched.
  The driver preprocesses a .cpp/.cc/.cxx source exactly as a .c one, then
  CxxLowerToC rewrites the preprocessed text into C, and CLexAll/ParseCProgram
  run on the result unchanged. `--dump-cpp` shows the lowered C.

  Only the program's own files are lowered (told apart by the `# N "file"`
  markers); system and crtl headers are C and pass through verbatim, their
  typedef names and tags harvested so a C++ program may name them bare.

  The lowering:
    class C           a C struct; `typedef struct C C;`; a base's fields are
                      FLATTENED in front, so a Derived* is a valid Base*
    method m          Ret C__m(C *this, ...); `o.m(a)` is `C__m(&o, a)`
    virtual m         a slot in `static void *C__vtbl[]`; the class that
                      introduces virtuals carries `void **__vptr`; a call goes
                      through the slot with the receiver evaluated once
    constructor       C__ct (an overload gets a signature suffix), run at the
                      declaration; destructor C__dt, run at every scope exit
    new / delete      malloc + C__ct, C__dt + free
    T &r              a pointer, dereferenced at each use
    overloads         a signature suffix on every overloaded name

  Not here yet, and REFUSED rather than miscompiled: templates, operator
  overloading, namespaces, exceptions, multiple/virtual inheritance, copy
  constructors, static members, auto, lambdas, the C++ library.
  feature-cpp-a-cfront-style-cpp-frontend-lowered-to-c
  =========================================================================== }

const
  CXK_IDENT = 1; CXK_NUM = 2; CXK_STR = 3; CXK_CHR = 4; CXK_PUNCT = 5;
  CXK_MARK = 6; CXK_EOF = 7;

type
  TCxTy = record
    Base: AnsiString;   { 'int', 'unsigned int', a class name, '' = unknown }
    Ptr: Integer;       { pointer depth }
    Ref: Boolean;       { a reference (lowered to a pointer) }
    Cls: Integer;       { class index when Base names a class, else -1 }
    Lval: Boolean;      { the expression is an lvalue (its address may be taken) }
    Byv: Boolean;       { a by-value parameter of a non-trivial class: passed as a
                          pointer to the caller's copy (the Itanium ABI's way) }
    Tmp: Integer;       { a materialised temporary (index into CxTmp*), else -1 }
    Arr: Boolean;       { a declared array (Ptr counts its decay); its elements
                          are objects when Ptr = 1 }
  end;

var
  CxSrc: AnsiString;
  CxTokKind: array of Byte;
  CxTokS: array of AnsiString;
  CxTokLine: array of Integer;
  CxTokFile: array of Integer;
  CxTokOff, CxTokEnd: array of Integer;     { 1-based source span }
  CxTokN: Integer;
  { `#pragma pack`, which cpreproc rewrites to `__PXX_PACK(op,n);` (see
    CApplyPackMarker). CxLex consumes the marker, runs the pack stack in
    source order and records each change: from token CxPackChgTok[i] on, the
    packing is CxPackChgVal[i] (0 = the default). A class is laid out with the
    packing at its own token (CxPackAt), so the parser's backtracking cannot
    apply a push twice. }
  CxPackChgTok, CxPackChgVal: array of Integer;
  CxPackChgN: Integer;
  CxFiles: array of AnsiString;
  CxFileLower: array of Boolean;            { this file is C++ to lower }
  CxFileN: Integer;

  CxOut: AnsiString;
  CxOutLen: Integer;
  CxItemOutStart: Integer;                  { where the current file-scope item's output began }
  CxInsShift: Integer;                      { bytes inserted in front of it so far }
  CxOutLine: Integer;
  CxTmpSeq: Integer;

  { names the program may use as types: typedefs (from any file) and tags }
  CxTypeNames: array of AnsiString;
  CxTypeNameN: Integer;
  CxTagNames: array of AnsiString;
  CxTagKw: array of AnsiString;             { 'struct' / 'union' / 'enum' }
  CxTagN: Integer;

  { classes }
  CxClsName: array of AnsiString;
  CxClsBase: array of Integer;
  CxClsHasVt: array of Boolean;             { this class or a base has virtuals }
  CxClsDefined: array of Boolean;
  CxClsDtor: array of Integer;              { method index of the destructor, -1 }
  CxClsUserCtor: array of Boolean;
  CxClsN: Integer;

  { fields (flattened per class at emission) }
  CxFldCls: array of Integer;
  CxFldName: array of AnsiString;
  CxFldDecl: array of AnsiString;           { the C declaration, e.g. 'int v' }
  CxFldTy: array of TCxTy;
  CxFldStatic: array of Boolean;            { a static data member: a global C__name }
  CxFldInitA, CxFldInitB: array of Integer; { a default member initialiser's tokens, or -1 }
  CxFldN: Integer;
  CxStaticDefs: AnsiString;                 { their C declarations, emitted after the struct }

  { functions: methods (Cls >= 0) and free functions (Cls = -1) }
  CxFnCls: array of Integer;
  CxFnName: array of AnsiString;            { source name; 'ctor' / 'dtor' for those }
  CxFnMangled: array of AnsiString;
  CxFnRet: array of TCxTy;
  CxFnRetC: array of AnsiString;            { the C return type text }
  CxFnSig: array of AnsiString;             { signature key for overloads }
  CxFnNParam: array of Integer;
  CxFnParam0: array of Integer;             { first index into CxPar* }
  CxFnVariadic: array of Boolean;
  CxFnVirtual: array of Boolean;
  CxFnPure: array of Boolean;
  CxFnSlot: array of Integer;
  CxFnSlotCls: array of Integer;            { class that introduced the slot }
  CxFnExternC: array of Boolean;
  CxFnStatic: array of Boolean;             { a static member function: no this }
  CxFnN: Integer;

  CxParName: array of AnsiString;
  CxParTy: array of TCxTy;
  CxParC: array of AnsiString;              { the C declaration, name included }
  CxParDefault: array of AnsiString;        { lowered default expression, '' = none }
  CxParN: Integer;

  { per-class vtable: slot -> function index }
  CxVtCls: array of Integer;
  CxVtSlot: array of Integer;
  CxVtFn: array of Integer;
  CxVtN: Integer;

  { locals of the function being lowered }
  CxVarName: array of AnsiString;
  CxVarTy: array of TCxTy;
  CxVarDepth: array of Integer;
  CxVarN: Integer;
  CxDepth: Integer;
  CxLoopDepth: array of Integer;            { block depth at each enclosing loop/switch }
  CxLoopIsSwitch: array of Boolean;
  CxLoopN: Integer;
  CxCurCls: Integer;                        { class of the method being lowered, -1 }
  CxCurFn: Integer;
  CxCurIsDtor: Boolean;
  CxInExternC: Integer;
  CxP: Integer;                             { token cursor }

procedure CxErr(const msg: AnsiString);
var ln: Integer;
begin
  ln := 0;
  if (CxP >= 0) and (CxP < CxTokN) then ln := CxTokLine[CxP];
  ErrorNoPos('C++: line ' + AIntToStr(ln) + ': ' + msg);
end;

{ ---- output ---------------------------------------------------------------- }

procedure CxEmit(const s: AnsiString);
var i, need, cap: Integer;
begin
  need := CxOutLen + Length(s);
  cap := Length(CxOut);
  if need > cap then
  begin
    if cap < 4096 then cap := 4096;
    while cap < need do cap := cap * 2;
    SetLength(CxOut, cap);
  end;
  for i := 1 to Length(s) do CxOut[CxOutLen + i] := s[i];
  CxOutLen := need;
end;

{ bring the output to the source line of token t, so a diagnostic from the C
  frontend names the line the C++ was on }
procedure CxSyncLine(t: Integer);
begin
  if (t < 0) or (t >= CxTokN) then Exit;
  while CxOutLine < CxTokLine[t] do
  begin
    CxEmit(#10);
    Inc(CxOutLine);
  end;
end;

procedure CxEmitTok(const s: AnsiString);
begin
  CxEmit(s);
  CxEmit(' ');
end;

{ ---- names ------------------------------------------------------------------ }

function CxIsTypeName(const s: AnsiString): Boolean;
var i: Integer;
begin
  Result := False;
  for i := CxTypeNameN - 1 downto 0 do
    if CxTypeNames[i] = s then begin Result := True; Exit; end;
end;

procedure CxAddTypeName(const s: AnsiString);
begin
  if (s = '') or CxIsTypeName(s) then Exit;
  if CxTypeNameN >= Length(CxTypeNames) then SetLength(CxTypeNames, CxTypeNameN * 2 + 64);
  CxTypeNames[CxTypeNameN] := s;
  Inc(CxTypeNameN);
end;

function CxTagIdx(const s: AnsiString): Integer;
var i: Integer;
begin
  Result := -1;
  for i := CxTagN - 1 downto 0 do
    if CxTagNames[i] = s then begin Result := i; Exit; end;
end;

procedure CxAddTag(const kw, s: AnsiString);
begin
  if (s = '') or (CxTagIdx(s) >= 0) then Exit;
  if CxTagN >= Length(CxTagNames) then
  begin
    SetLength(CxTagNames, CxTagN * 2 + 64);
    SetLength(CxTagKw, CxTagN * 2 + 64);
  end;
  CxTagNames[CxTagN] := s;
  CxTagKw[CxTagN] := kw;
  Inc(CxTagN);
end;

function CxClsIdx(const s: AnsiString): Integer;
var i: Integer;
begin
  Result := -1;
  for i := 0 to CxClsN - 1 do
    if CxClsName[i] = s then begin Result := i; Exit; end;
end;

function CxAddCls(const s: AnsiString): Integer;
begin
  Result := CxClsIdx(s);
  if Result >= 0 then Exit;
  if CxClsN >= Length(CxClsName) then
  begin
    SetLength(CxClsName, CxClsN * 2 + 16);
    SetLength(CxClsBase, CxClsN * 2 + 16);
    SetLength(CxClsHasVt, CxClsN * 2 + 16);
    SetLength(CxClsDefined, CxClsN * 2 + 16);
    SetLength(CxClsDtor, CxClsN * 2 + 16);
    SetLength(CxClsUserCtor, CxClsN * 2 + 16);
  end;
  CxClsName[CxClsN] := s;
  CxClsBase[CxClsN] := -1;
  CxClsHasVt[CxClsN] := False;
  CxClsDefined[CxClsN] := False;
  CxClsDtor[CxClsN] := -1;
  CxClsUserCtor[CxClsN] := False;
  Result := CxClsN;
  Inc(CxClsN);
end;

function CxIsBuiltinTypeKw(const s: AnsiString): Boolean;
begin
  Result := (s = 'void') or (s = 'char') or (s = 'short') or (s = 'int') or
            (s = 'long') or (s = 'float') or (s = 'double') or (s = 'signed') or
            (s = 'unsigned') or (s = 'bool') or (s = '_Bool') or (s = '__int128') or
            (s = '_Complex') or (s = '__signed__') or (s = '__unsigned__') or
            (s = 'wchar_t');
end;

function CxIsQualKw(const s: AnsiString): Boolean;
begin
  Result := (s = 'const') or (s = 'volatile') or (s = 'static') or (s = 'extern') or
            (s = 'register') or (s = 'inline') or (s = '__inline') or
            (s = '__inline__') or (s = 'restrict') or (s = '__restrict') or
            (s = '__restrict__') or (s = '__extension__') or (s = 'mutable') or
            (s = 'explicit') or (s = 'virtual') or (s = '__const') or
            (s = '_Thread_local') or (s = '__thread') or (s = 'thread_local') or
            (s = 'constexpr');
end;

{ ---- the lexer --------------------------------------------------------------- }

function CxFileIdx(const nm: AnsiString): Integer;
var i: Integer;
begin
  for i := 0 to CxFileN - 1 do
    if CxFiles[i] = nm then begin Result := i; Exit; end;
  if CxFileN >= Length(CxFiles) then
  begin
    SetLength(CxFiles, CxFileN * 2 + 16);
    SetLength(CxFileLower, CxFileN * 2 + 16);
  end;
  CxFiles[CxFileN] := nm;
  CxFileLower[CxFileN] := False;
  Result := CxFileN;
  Inc(CxFileN);
end;

function CxEndsWith(const s, suf: AnsiString): Boolean;
begin
  Result := (Length(s) >= Length(suf)) and
            (Copy(s, Length(s) - Length(suf) + 1, Length(suf)) = suf);
end;

{ A file is lowered when it is the program's own: the main source, a C++
  extension, or a header that is not under /usr/ and not crtl's. }
function CxFileIsCxx(const nm, mainNm: AnsiString): Boolean;
begin
  if nm = mainNm then begin Result := True; Exit; end;
  if CxEndsWith(nm, '.cpp') or CxEndsWith(nm, '.cc') or CxEndsWith(nm, '.cxx') or
     CxEndsWith(nm, '.hpp') or CxEndsWith(nm, '.hh') or CxEndsWith(nm, '.hxx') then
  begin Result := True; Exit; end;
  Result := (Copy(nm, 1, 5) <> '/usr/') and (Pos('/crtl/', nm) = 0) and
            (Pos('/lib/', nm) = 0) and (nm <> '<built-in>') and (nm <> '<command-line>');
end;

procedure CxAddTok(kind: Byte; const s: AnsiString; line, fileIdx, off, en: Integer);
begin
  if CxTokN >= Length(CxTokKind) then
  begin
    SetLength(CxTokKind, CxTokN * 2 + 1024);
    SetLength(CxTokS, CxTokN * 2 + 1024);
    SetLength(CxTokLine, CxTokN * 2 + 1024);
    SetLength(CxTokFile, CxTokN * 2 + 1024);
    SetLength(CxTokOff, CxTokN * 2 + 1024);
    SetLength(CxTokEnd, CxTokN * 2 + 1024);
  end;
  CxTokKind[CxTokN] := kind;
  CxTokS[CxTokN] := s;
  CxTokLine[CxTokN] := line;
  CxTokFile[CxTokN] := fileIdx;
  CxTokOff[CxTokN] := off;
  CxTokEnd[CxTokN] := en;
  Inc(CxTokN);
end;

function CxIsIdStart(c: Char): Boolean;
begin
  Result := ((c >= 'a') and (c <= 'z')) or ((c >= 'A') and (c <= 'Z')) or (c = '_') or (c = '$');
end;

function CxIsIdChar(c: Char): Boolean;
begin
  Result := CxIsIdStart(c) or ((c >= '0') and (c <= '9'));
end;

function CxPackAt(tok: Integer): Integer;
var lo, hi, mid: Integer;
begin
  Result := 0;
  lo := 0; hi := CxPackChgN - 1;
  while lo <= hi do
  begin
    mid := (lo + hi) div 2;
    if CxPackChgTok[mid] <= tok then begin Result := CxPackChgVal[mid]; lo := mid + 1; end
    else hi := mid - 1;
  end;
end;

procedure CxPackRecord(tok, val: Integer);
begin
  if CxPackChgN >= Length(CxPackChgTok) then
  begin
    SetLength(CxPackChgTok, CxPackChgN * 2 + 16);
    SetLength(CxPackChgVal, CxPackChgN * 2 + 16);
  end;
  CxPackChgTok[CxPackChgN] := tok;
  CxPackChgVal[CxPackChgN] := val;
  Inc(CxPackChgN);
end;

procedure CxLex(const mainNm: AnsiString);
var i, n, j, line, fi, st, k, mk, pkOp, pkN, pkCur, pkSP: Integer;
    pkStack: array[0..31] of Integer;
    c: Char;
    atBol: Boolean;
    s, fname, two, three, sAlt: AnsiString;
begin
  n := Length(CxSrc);
  i := 1; line := 1; atBol := True;
  fi := CxFileIdx(mainNm);
  CxFileLower[fi] := True;
  CxPackChgN := 0; pkCur := 0; pkSP := 0;
  while i <= n do
  begin
    c := CxSrc[i];
    if c = #10 then begin Inc(line); Inc(i); atBol := True; Continue; end;
    if (c = ' ') or (c = #9) or (c = #13) or (c = #12) or (c = #11) then begin Inc(i); Continue; end;
    { the preprocessor's markers: #1 paints a name never to re-expand
      (`#define stdout stdout`), #2 keeps two tokens from pasting }
    if (c = #1) or (c = #2) then begin Inc(i); Continue; end;
    { a line marker; cpreproc can put one after a `#pragma pack` marker on the
      same line, so not only at the start of one (preprocessed source has no
      other `#` outside literals) }
    if c = '#' then
    begin
      st := i;
      j := i;
      while (j <= n) and (CxSrc[j] <> #10) do Inc(j);
      s := Copy(CxSrc, st, j - st);
      { `# N "file"` (or `#line N "file"`) }
      k := 2;
      while (k <= Length(s)) and ((s[k] = ' ') or CxIsIdStart(s[k])) do Inc(k);
      mk := 0;
      while (k <= Length(s)) and (s[k] >= '0') and (s[k] <= '9') do
      begin
        mk := mk * 10 + Ord(s[k]) - Ord('0');
        Inc(k);
      end;
      fname := '';
      while (k <= Length(s)) and (s[k] <> '"') do Inc(k);
      if k <= Length(s) then
      begin
        Inc(k);
        while (k <= Length(s)) and (s[k] <> '"') do
        begin
          fname := fname + s[k];
          Inc(k);
        end;
      end;
      if fname <> '' then
      begin
        fi := CxFileIdx(fname);
        if CxFileIsCxx(fname, mainNm) then CxFileLower[fi] := True;
      end;
      CxAddTok(CXK_MARK, s, mk, fi, st, j - 1);
      if mk > 0 then line := mk - 1;
      i := j;
      Continue;
    end;
    atBol := False;
    { comments survive only if the preprocessor kept them }
    if (c = '/') and (i < n) and (CxSrc[i + 1] = '/') then
    begin
      while (i <= n) and (CxSrc[i] <> #10) do Inc(i);
      Continue;
    end;
    if (c = '/') and (i < n) and (CxSrc[i + 1] = '*') then
    begin
      Inc(i, 2);
      while (i < n) and not ((CxSrc[i] = '*') and (CxSrc[i + 1] = '/')) do
      begin
        if CxSrc[i] = #10 then Inc(line);
        Inc(i);
      end;
      Inc(i, 2);
      Continue;
    end;
    st := i;
    if CxIsIdStart(c) then
    begin
      while (i <= n) and CxIsIdChar(CxSrc[i]) do Inc(i);
      s := Copy(CxSrc, st, i - st);
      if s = '__PXX_PACK' then
      begin
        { `__PXX_PACK(op,n);`: op 0 set (n=0 default), 1 push (n=0 keep), 2 pop }
        j := i;
        while (j <= n) and (CxSrc[j] = ' ') do Inc(j);
        if (j <= n) and (CxSrc[j] = '(') then
        begin
          Inc(j);
          pkOp := 0;
          while (j <= n) and (CxSrc[j] >= '0') and (CxSrc[j] <= '9') do
          begin pkOp := pkOp * 10 + Ord(CxSrc[j]) - Ord('0'); Inc(j); end;
          if (j <= n) and (CxSrc[j] = ',') then Inc(j);
          pkN := 0;
          while (j <= n) and (CxSrc[j] >= '0') and (CxSrc[j] <= '9') do
          begin pkN := pkN * 10 + Ord(CxSrc[j]) - Ord('0'); Inc(j); end;
          if (j <= n) and (CxSrc[j] = ')') then Inc(j);
          while (j <= n) and (CxSrc[j] = ' ') do Inc(j);
          if (j <= n) and (CxSrc[j] = ';') then Inc(j);
          case pkOp of
            0: pkCur := pkN;
            1: begin
                 if pkSP <= High(pkStack) then begin pkStack[pkSP] := pkCur; Inc(pkSP); end;
                 if pkN > 0 then pkCur := pkN;
               end;
            2: if pkSP > 0 then begin Dec(pkSP); pkCur := pkStack[pkSP]; end else pkCur := 0;
          end;
          CxPackRecord(CxTokN, pkCur);
          i := j;
          Continue;
        end;
      end;
      { an encoding prefix glued to a string or character literal }
      if (i <= n) and ((CxSrc[i] = '"') or (CxSrc[i] = '''')) and
         ((s = 'L') or (s = 'u') or (s = 'U') or (s = 'u8')) then
      begin
        c := CxSrc[i];
        Inc(i);
        while (i <= n) and (CxSrc[i] <> c) do
        begin
          if CxSrc[i] = '\' then Inc(i);
          Inc(i);
        end;
        Inc(i);
        if c = '"' then CxAddTok(CXK_STR, Copy(CxSrc, st, i - st), line, fi, st, i - 1)
        else CxAddTok(CXK_CHR, Copy(CxSrc, st, i - st), line, fi, st, i - 1);
        Continue;
      end;
      { the alternative tokens (and, or, not, bitand ...) of standard C++,
        for the typed frontend only: pre-standard Cfront-era code may use
        them as names. gcc analyzer/kf-lang-cp.cc: n == 1 or n == 2 }
      if Cxx17 or Cxx17Ast then
      begin
        sAlt := '';
        if s = 'and' then sAlt := '&&' else if s = 'or' then sAlt := '||'
        else if s = 'not' then sAlt := '!' else if s = 'not_eq' then sAlt := '!='
        else if s = 'bitand' then sAlt := '&' else if s = 'bitor' then sAlt := '|'
        else if s = 'xor' then sAlt := '^' else if s = 'compl' then sAlt := '~'
        else if s = 'and_eq' then sAlt := '&=' else if s = 'or_eq' then sAlt := '|='
        else if s = 'xor_eq' then sAlt := '^=';
        if sAlt <> '' then
        begin
          CxAddTok(CXK_PUNCT, sAlt, line, fi, st, i - 1);
          Continue;
        end;
      end;
      CxAddTok(CXK_IDENT, s, line, fi, st, i - 1);
      Continue;
    end;
    if ((c >= '0') and (c <= '9')) or ((c = '.') and (i < n) and (CxSrc[i + 1] >= '0') and (CxSrc[i + 1] <= '9')) then
    begin
      Inc(i);
      { a digit separator between two digits or letters of the number
        (`1'500ms`, `0xFF'FF`: [lex.ppnumber]); it was read as the start
        of a character literal }
      while (i <= n) and (CxIsIdChar(CxSrc[i]) or (CxSrc[i] = '.') or
            (((CxSrc[i] = '+') or (CxSrc[i] = '-')) and
             ((CxSrc[i - 1] = 'e') or (CxSrc[i - 1] = 'E') or (CxSrc[i - 1] = 'p') or (CxSrc[i - 1] = 'P'))) or
            ((CxSrc[i] = '''') and (i < n) and CxIsIdChar(CxSrc[i - 1]) and CxIsIdChar(CxSrc[i + 1]))) do
        Inc(i);
      CxAddTok(CXK_NUM, Copy(CxSrc, st, i - st), line, fi, st, i - 1);
      Continue;
    end;
    if (c = '"') or (c = '''') then
    begin
      Inc(i);
      while (i <= n) and (CxSrc[i] <> c) do
      begin
        if CxSrc[i] = '\' then Inc(i);
        Inc(i);
      end;
      Inc(i);
      if c = '"' then CxAddTok(CXK_STR, Copy(CxSrc, st, i - st), line, fi, st, i - 1)
      else CxAddTok(CXK_CHR, Copy(CxSrc, st, i - st), line, fi, st, i - 1);
      Continue;
    end;
    three := Copy(CxSrc, i, 3);
    two := Copy(CxSrc, i, 2);
    if (three = '<<=') or (three = '>>=') or (three = '...') or (three = '->*') then
    begin
      CxAddTok(CXK_PUNCT, three, line, fi, st, i + 2);
      Inc(i, 3);
    end
    else if (two = '::') or (two = '->') or (two = '++') or (two = '--') or
            (two = '<<') or (two = '>>') or (two = '<=') or (two = '>=') or
            (two = '==') or (two = '!=') or (two = '&&') or (two = '||') or
            (two = '+=') or (two = '-=') or (two = '*=') or (two = '/=') or
            (two = '%=') or (two = '&=') or (two = '|=') or (two = '^=') or
            (two = '##') or (two = '.*') then
    begin
      CxAddTok(CXK_PUNCT, two, line, fi, st, i + 1);
      Inc(i, 2);
    end
    else
    begin
      CxAddTok(CXK_PUNCT, c, line, fi, st, i);
      Inc(i);
    end;
  end;
  CxAddTok(CXK_EOF, '', line, fi, n + 1, n);
end;

{ ---- token helpers ------------------------------------------------------------ }

function CxT(i: Integer): AnsiString;
begin
  if (i >= 0) and (i < CxTokN) then Result := CxTokS[i] else Result := '';
end;

function CxIsId(i: Integer): Boolean;
begin
  Result := (i >= 0) and (i < CxTokN) and (CxTokKind[i] = CXK_IDENT);
end;

function CxIsP(i: Integer; const s: AnsiString): Boolean;
begin
  Result := (i >= 0) and (i < CxTokN) and (CxTokKind[i] = CXK_PUNCT) and (CxTokS[i] = s);
end;

{ the index of the token closing the bracket opened at i }
function CxMatch(i: Integer): Integer;
var d: Integer;
    o, c: AnsiString;
begin
  o := CxTokS[i];
  if o = '(' then c := ')' else if o = '[' then c := ']' else c := '}';
  d := 0;
  Result := i;
  while Result < CxTokN do
  begin
    if CxTokKind[Result] = CXK_PUNCT then
    begin
      if (CxTokS[Result] = '(') or (CxTokS[Result] = '[') or (CxTokS[Result] = '{') then Inc(d)
      else if (CxTokS[Result] = ')') or (CxTokS[Result] = ']') or (CxTokS[Result] = '}') then
      begin
        Dec(d);
        if d = 0 then Exit;
      end;
    end
    else if CxTokKind[Result] = CXK_EOF then
      CxErr('unbalanced "' + o + '"');
    Inc(Result);
  end;
end;

{ C spelling of one source token outside expressions }
function CxMapTok(const s: AnsiString): AnsiString;
begin
  if s = 'bool' then Result := '_Bool'
  else if s = 'true' then Result := '1'
  else if s = 'false' then Result := '0'
  else if s = 'nullptr' then Result := '((void*)0)'
  else if s = 'class' then Result := 'struct'
  else if (s = 'explicit') or (s = 'virtual') or (s = 'mutable') then Result := ''
  else if s = 'constexpr' then Result := 'const'
  else if s = 'thread_local' then Result := '_Thread_local'
  else Result := s;
end;

{ emit tokens a..b with the token mapping; a bare tag name gets its keyword }
procedure CxEmitRaw(a, b: Integer);
var i, ti: Integer;
    s: AnsiString;
begin
  for i := a to b do
  begin
    if CxTokKind[i] = CXK_MARK then Continue;
    CxSyncLine(i);
    s := CxMapTok(CxTokS[i]);
    if (CxTokKind[i] = CXK_IDENT) and (CxClsIdx(s) < 0) and not CxIsTypeName(s) then
    begin
      ti := CxTagIdx(s);
      if (ti >= 0) and not ((i > 0) and ((CxT(i - 1) = 'struct') or (CxT(i - 1) = 'union') or
                                         (CxT(i - 1) = 'enum') or (CxT(i - 1) = 'class') or
                                         CxIsP(i - 1, '.') or CxIsP(i - 1, '->'))) and
         not CxIsP(i + 1, '(') then
        s := CxTagKw[ti] + ' ' + s;
    end;
    if s <> '' then CxEmitTok(s);
  end;
end;

{ ---- operators ----------------------------------------------------------------
  `operator+` is the function operator_plus; a member operator takes the left
  operand as this. }

function CxOpSuffix(const sym: AnsiString): AnsiString;
begin
  if sym = '+' then Result := 'plus' else if sym = '-' then Result := 'minus'
  else if sym = '*' then Result := 'mul' else if sym = '/' then Result := 'div'
  else if sym = '%' then Result := 'mod' else if sym = '==' then Result := 'eq'
  else if sym = '!=' then Result := 'ne' else if sym = '<' then Result := 'lt'
  else if sym = '>' then Result := 'gt' else if sym = '<=' then Result := 'le'
  else if sym = '>=' then Result := 'ge' else if sym = '+=' then Result := 'addeq'
  else if sym = '-=' then Result := 'subeq' else if sym = '*=' then Result := 'muleq'
  else if sym = '/=' then Result := 'diveq' else if sym = '%=' then Result := 'modeq'
  else if sym = '[]' then Result := 'idx' else if sym = '()' then Result := 'call'
  else if sym = '!' then Result := 'not' else if sym = '~' then Result := 'compl'
  else if sym = '<<' then Result := 'shl' else if sym = '>>' then Result := 'shr'
  else if sym = '=' then Result := 'assign' else if sym = '++' then Result := 'inc'
  else if sym = '--' then Result := 'dec' else if sym = '&&' then Result := 'land'
  else if sym = '||' then Result := 'lor' else if sym = '&' then Result := 'and'
  else if sym = '|' then Result := 'or' else if sym = '^' then Result := 'xor'
  else if sym = '&=' then Result := 'andeq' else if sym = '|=' then Result := 'oreq'
  else if sym = '^=' then Result := 'xoreq' else if sym = '<<=' then Result := 'shleq'
  else if sym = '>>=' then Result := 'shreq'
  else Result := '';
end;

{ an `operator@(` in a..b: its "(" (lp), its function name, the index of the
  `operator` token }
function CxOperatorAt(a, b: Integer; var lp: Integer; var nm: AnsiString; var at: Integer): Boolean;
var i: Integer;
    sym, suf: AnsiString;
begin
  Result := False;
  for i := a to b do
    if CxIsId(i) and (CxT(i) = 'operator') then
    begin
      at := i;
      if CxIsP(i + 1, '(') and CxIsP(i + 2, ')') and CxIsP(i + 3, '(') then
      begin
        sym := '()';
        lp := i + 3;
      end
      else if CxIsP(i + 1, '[') and CxIsP(i + 2, ']') then
      begin
        sym := '[]';
        lp := i + 3;
      end
      else
      begin
        sym := CxT(i + 1);
        lp := i + 2;
      end;
      if not CxIsP(lp, '(') or (CxTokKind[i + 1] <> CXK_PUNCT) then
        ErrorNoPos('C++: line ' + AIntToStr(CxTokLine[i]) + ': operator ' + CxT(i + 1) +
                   ' (a conversion, new or delete operator) is not supported yet');
      suf := CxOpSuffix(sym);
      if suf = '' then
        ErrorNoPos('C++: line ' + AIntToStr(CxTokLine[i]) + ': operator' + sym + ' is not supported yet');
      nm := 'operator_' + suf;
      Result := True;
      Exit;
    end;
end;

{ ---- types ------------------------------------------------------------------- }

procedure CxTyClear(var t: TCxTy);
begin
  t.Base := ''; t.Ptr := 0; t.Ref := False; t.Cls := -1; t.Lval := False;
  t.Byv := False; t.Tmp := -1; t.Arr := False;
end;

{ every occurrence of the one-character pattern pat in s replaced by r }
function CxReplAll(const s, pat, r: AnsiString): AnsiString;
var i: Integer;
begin
  Result := '';
  for i := 1 to Length(s) do
    if s[i] = pat[1] then Result := Result + r
    else Result := Result + s[i];
end;

{ a one-dimensional array of class objects }
function CxIsElemArr(const t: TCxTy): Boolean;
begin
  Result := t.Arr and (t.Ptr = 1) and (t.Cls >= 0) and not t.Ref;
end;

{ for each object of an object-or-array lvalue lv: fmt with "@" replaced by
  the object's address (in reverse for destruction) }
function CxEach(const lv: AnsiString; const t: TCxTy; const fmt: AnsiString; rev: Boolean): AnsiString;
var i: AnsiString;
begin
  if not CxIsElemArr(t) then
  begin
    Result := CxReplAll(fmt, '@', '&(' + lv + ')');
    Exit;
  end;
  Inc(CxTmpSeq);
  i := '__cxi' + AIntToStr(CxTmpSeq);
  if rev then
    Result := 'for (long ' + i + ' = (long)(sizeof(' + lv + ') / sizeof((' + lv + ')[0])) - 1; ' + i +
              ' >= 0; ' + i + '--) { '
  else
    Result := 'for (long ' + i + ' = 0; ' + i + ' < (long)(sizeof(' + lv + ') / sizeof((' + lv + ')[0])); ' +
              i + '++) { ';
  Result := Result + CxReplAll(fmt, '@', '&(' + lv + ')[' + i + ']') + ' } ';
end;

{ the same over two parallel lvalues: "@" the destination, "%" the source }
function CxEach2(const dst, src: AnsiString; const t: TCxTy; const fmt: AnsiString): AnsiString;
var i, x: AnsiString;
begin
  if not CxIsElemArr(t) then
  begin
    x := CxReplAll(fmt, '@', '&(' + dst + ')');
    Result := CxReplAll(x, '%', '&(' + src + ')');
    Exit;
  end;
  Inc(CxTmpSeq);
  i := '__cxi' + AIntToStr(CxTmpSeq);
  x := CxReplAll(fmt, '@', '&(' + dst + ')[' + i + ']');
  x := CxReplAll(x, '%', '&(' + src + ')[' + i + ']');
  Result := 'for (long ' + i + ' = 0; ' + i + ' < (long)(sizeof(' + dst + ') / sizeof((' + dst +
            ')[0])); ' + i + '++) { ' + x + ' } ';
end;

function CxTyIsArith(const t: TCxTy): Boolean;
begin
  Result := (t.Ptr = 0) and (t.Cls < 0) and (t.Base <> '') and (t.Base <> 'void');
end;

function CxTyEq(const a, b: TCxTy): Boolean;
begin
  Result := (a.Base = b.Base) and (a.Ptr = b.Ptr);
end;

{ The C text of a type; a reference becomes a pointer. }
function CxTyC(const t: TCxTy): AnsiString;
var i: Integer;
begin
  if t.Base = '' then Result := 'int' else Result := t.Base;
  if Result = 'bool' then Result := '_Bool';
  for i := 1 to t.Ptr do Result := Result + ' *';
  if t.Ref then Result := Result + ' *';
end;

function CxMangleTy(const t: TCxTy): AnsiString;
var i: Integer;
    s: AnsiString;
begin
  s := t.Base;
  Result := '';
  for i := 1 to Length(s) do
    if CxIsIdChar(s[i]) then Result := Result + s[i]
    else Result := Result + '_';
  for i := 1 to t.Ptr do Result := Result + 'P';
  if t.Ref and not t.Byv then Result := Result + 'R';
end;

{ Classify a declaration's type from tokens a..b (no declarator name). }
procedure CxTyFromToks(a, b: Integer; var t: TCxTy);
var i, ci: Integer;
    s, base: AnsiString;
begin
  CxTyClear(t);
  base := '';
  for i := a to b do
  begin
    s := CxT(i);
    if CxIsP(i, '*') then Inc(t.Ptr)
    else if CxIsP(i, '&') then t.Ref := True
    else if CxIsQualKw(s) or (s = 'struct') or (s = 'class') or (s = 'union') or (s = 'enum') or
            (s = 'typename') then
    begin
      if (s = 'struct') or (s = 'union') or (s = 'enum') then
        if not ((i + 1 <= b) and (CxClsIdx(CxT(i + 1)) >= 0)) then base := s;
    end
    else if CxIsId(i) then
    begin
      if s = 'bool' then s := '_Bool';
      if base = '' then base := s
      else if (base = 'struct') or (base = 'union') or (base = 'enum') then base := base + ' ' + s
      else if CxIsBuiltinTypeKw(s) then base := base + ' ' + s
      else base := s;
    end;
  end;
  ci := CxClsIdx(base);
  t.Base := base;
  t.Cls := ci;
end;

{ ---- the declarator: name and pieces of one declaration --------------------- }

{ In tokens a..b, find the declared name: the last identifier at paren depth 0
  that is not a type keyword, or the name inside `(*name)`. Returns its token
  index, or -1. }
function CxDeclNameIdx(a, b: Integer): Integer;
var i, d: Integer;
begin
  Result := -1;
  { function-pointer form: `ret (*name)(...)` }
  for i := a to b - 2 do
    if CxIsP(i, '(') and CxIsP(i + 1, '*') and CxIsId(i + 2) then
    begin
      Result := i + 2;
      Exit;
    end;
  d := 0;
  for i := a to b do
  begin
    if CxIsP(i, '[') or CxIsP(i, '(') then Inc(d)
    else if CxIsP(i, ']') or CxIsP(i, ')') then Dec(d)
    else if (d = 0) and CxIsId(i) and not CxIsBuiltinTypeKw(CxT(i)) and
            not CxIsQualKw(CxT(i)) and (CxT(i) <> 'struct') and (CxT(i) <> 'class') and
            (CxT(i) <> 'union') and (CxT(i) <> 'enum') then
      Result := i;
  end;
  { a lone type with no name (`int`, `Foo *`) }
  if (Result >= 0) and (Result = a) then Result := -1
  else if (Result >= 0) and (CxIsTypeName(CxT(Result)) or (CxClsIdx(CxT(Result)) >= 0)) then
  begin
    { `Foo` as the last identifier is the type unless something precedes it
      that is itself a type }
    d := 0;
    for i := a to Result - 1 do
      if CxIsId(i) and (CxIsBuiltinTypeKw(CxT(i)) or CxIsTypeName(CxT(i)) or (CxClsIdx(CxT(i)) >= 0) or
                        (CxT(i) = 'struct') or (CxT(i) = 'union') or (CxT(i) = 'enum')) then
        d := 1;
    if d = 0 then Result := -1;
  end;
end;

{ The name in a declarator a..b that has NO type tokens (the type came before
  it): `*p`, `&r`, `arr[4]`, `(*fp)(int)`. }
function CxDeclaratorName(a, b: Integer): Integer;
var i: Integer;
begin
  Result := -1;
  for i := a to b - 2 do
    if CxIsP(i, '(') and CxIsP(i + 1, '*') and CxIsId(i + 2) then
    begin
      Result := i + 2;
      Exit;
    end;
  i := a;
  while i <= b do
  begin
    if CxIsP(i, '[') or CxIsP(i, '(') then i := CxMatch(i)
    else if CxIsId(i) and not CxIsQualKw(CxT(i)) then Result := i;
    Inc(i);
  end;
end;

{ The C text of a declaration in tokens a..b: references become pointers, bool
  becomes _Bool, and the declared name (token nameIdx) is replaced by newName. }
function CxDeclC(a, b, nameIdx: Integer; const newName: AnsiString): AnsiString;
var i, ti: Integer;
    s: AnsiString;
begin
  Result := '';
  for i := a to b do
  begin
    if CxTokKind[i] = CXK_MARK then Continue;
    if i = nameIdx then s := newName
    else if CxIsP(i, '&') then s := '*'
    else
    begin
      s := CxMapTok(CxT(i));
      if CxIsId(i) and (CxClsIdx(CxT(i)) < 0) and not CxIsTypeName(CxT(i)) then
      begin
        ti := CxTagIdx(CxT(i));
        if (ti >= 0) and not ((i > a) and ((CxT(i - 1) = 'struct') or (CxT(i - 1) = 'union') or
                                           (CxT(i - 1) = 'enum') or (CxT(i - 1) = 'class'))) then
          s := CxTagKw[ti] + ' ' + s;
      end;
    end;
    if s <> '' then
    begin
      if Result <> '' then Result := Result + ' ';
      Result := Result + s;
    end;
  end;
end;

{ ---- functions and their parameters ----------------------------------------- }

function CxNewFn: Integer;
begin
  if CxFnN >= Length(CxFnCls) then
  begin
    SetLength(CxFnCls, CxFnN * 2 + 64);
    SetLength(CxFnName, CxFnN * 2 + 64);
    SetLength(CxFnMangled, CxFnN * 2 + 64);
    SetLength(CxFnRet, CxFnN * 2 + 64);
    SetLength(CxFnRetC, CxFnN * 2 + 64);
    SetLength(CxFnSig, CxFnN * 2 + 64);
    SetLength(CxFnNParam, CxFnN * 2 + 64);
    SetLength(CxFnParam0, CxFnN * 2 + 64);
    SetLength(CxFnVariadic, CxFnN * 2 + 64);
    SetLength(CxFnVirtual, CxFnN * 2 + 64);
    SetLength(CxFnPure, CxFnN * 2 + 64);
    SetLength(CxFnSlot, CxFnN * 2 + 64);
    SetLength(CxFnSlotCls, CxFnN * 2 + 64);
    SetLength(CxFnExternC, CxFnN * 2 + 64);
    SetLength(CxFnStatic, CxFnN * 2 + 64);
  end;
  Result := CxFnN;
  CxFnCls[Result] := -1;
  CxFnName[Result] := '';
  CxFnMangled[Result] := '';
  CxTyClear(CxFnRet[Result]);
  CxFnRetC[Result] := 'void';
  CxFnSig[Result] := '';
  CxFnNParam[Result] := 0;
  CxFnParam0[Result] := CxParN;
  CxFnVariadic[Result] := False;
  CxFnVirtual[Result] := False;
  CxFnPure[Result] := False;
  CxFnSlot[Result] := -1;
  CxFnSlotCls[Result] := -1;
  CxFnExternC[Result] := False;
  CxFnStatic[Result] := False;
  Inc(CxFnN);
end;

procedure CxAddParam(const nm: AnsiString; const t: TCxTy; const cdecl, def: AnsiString);
begin
  if CxParN >= Length(CxParName) then
  begin
    SetLength(CxParName, CxParN * 2 + 64);
    SetLength(CxParTy, CxParN * 2 + 64);
    SetLength(CxParC, CxParN * 2 + 64);
    SetLength(CxParDefault, CxParN * 2 + 64);
  end;
  CxParName[CxParN] := nm;
  CxParTy[CxParN] := t;
  CxParC[CxParN] := cdecl;
  CxParDefault[CxParN] := def;
  Inc(CxParN);
end;

function CxLowerExprToks(a, b: Integer): AnsiString; forward;
function CxClsNontrivial(c: Integer): Boolean; forward;

{ Parse the parameter list between parens lp..rp into function f. }
procedure CxParseParams(f, lp, rp: Integer);
var i, st, d, ni, eq, j: Integer;
    t: TCxTy;
    nm, def, cdecl: AnsiString;
begin
  CxFnParam0[f] := CxParN;
  CxFnNParam[f] := 0;
  if (rp = lp + 1) or ((rp = lp + 2) and (CxT(lp + 1) = 'void')) then Exit;
  st := lp + 1;
  d := 0;
  i := lp + 1;
  while i <= rp do
  begin
    if (i < rp) and (CxIsP(i, '(') or CxIsP(i, '[') or CxIsP(i, '{')) then Inc(d)
    else if (i < rp) and (CxIsP(i, ')') or CxIsP(i, ']') or CxIsP(i, '}')) then Dec(d)
    else if (i = rp) or ((d = 0) and CxIsP(i, ',')) then
    begin
      if CxIsP(st, '...') then
        CxFnVariadic[f] := True
      else
      begin
        { `type name = default` }
        eq := -1;
        for j := st to i - 1 do
          if (eq < 0) and CxIsP(j, '=') then eq := j;
        def := '';
        if eq >= 0 then
        begin
          def := CxLowerExprToks(eq + 1, i - 1);
          j := eq - 1;
        end
        else j := i - 1;
        ni := CxDeclNameIdx(st, j);
        if ni >= 0 then
        begin
          nm := CxT(ni);
          CxTyFromToks(st, ni - 1, t);
          cdecl := CxDeclC(st, j, ni, nm);
        end
        else
        begin
          nm := '__cx_p' + AIntToStr(CxFnNParam[f]);
          CxTyFromToks(st, j, t);
          cdecl := CxDeclC(st, j, -1, '') + ' ' + nm;
        end;
        if (t.Cls >= 0) and (t.Ptr = 0) and not t.Ref and CxClsDefined[t.Cls] and
           CxClsNontrivial(t.Cls) then
        begin
          t.Ref := True;
          t.Byv := True;
          cdecl := t.Base + ' *' + nm;
        end;
        CxAddParam(nm, t, cdecl, def);
        Inc(CxFnNParam[f]);
      end;
      st := i + 1;
    end;
    Inc(i);
  end;
end;

{ re-parse f's parameters from a definition: the definition's names win, a
  default given only on the earlier declaration is kept }
procedure CxReparseParams(f, lp, rp: Integer);
var old0, oldN, k: Integer;
begin
  old0 := CxFnParam0[f];
  oldN := CxFnNParam[f];
  CxParseParams(f, lp, rp);
  for k := 0 to CxFnNParam[f] - 1 do
    if (k < oldN) and (CxParDefault[CxFnParam0[f] + k] = '') then
      CxParDefault[CxFnParam0[f] + k] := CxParDefault[old0 + k];
end;

function CxFnSigKey(f: Integer): AnsiString;
var k: Integer;
begin
  Result := '';
  for k := 0 to CxFnNParam[f] - 1 do
    Result := Result + '_' + CxMangleTy(CxParTy[CxFnParam0[f] + k]);
  if CxFnVariadic[f] then Result := Result + '_v';
end;

{ the C parameter list, `this` first for a method }
function CxFnParamsC(f: Integer): AnsiString;
var k: Integer;
begin
  Result := '';
  if (CxFnCls[f] >= 0) and not CxFnStatic[f] then Result := CxClsName[CxFnCls[f]] + ' *this';
  for k := 0 to CxFnNParam[f] - 1 do
  begin
    if Result <> '' then Result := Result + ', ';
    Result := Result + CxParC[CxFnParam0[f] + k];
  end;
  if CxFnVariadic[f] then
  begin
    if Result <> '' then Result := Result + ', ';
    Result := Result + '...';
  end;
  if Result = '' then Result := 'void';
end;

{ the C type list of the function's parameters (for a slot's cast) }
function CxFnParamTysC(f, thisCls: Integer): AnsiString;
var k: Integer;
begin
  Result := CxClsName[thisCls] + ' *';
  for k := 0 to CxFnNParam[f] - 1 do
    Result := Result + ', ' + CxTyC(CxParTy[CxFnParam0[f] + k]);
  if CxFnVariadic[f] then Result := Result + ', ...';
end;

{ find a function by class and name; with sig = '' any overload }
function CxFindFn(cls: Integer; const nm, sig: AnsiString): Integer;
var i: Integer;
begin
  Result := -1;
  for i := 0 to CxFnN - 1 do
    if (CxFnCls[i] = cls) and (CxFnName[i] = nm) and ((sig = '') or (CxFnSig[i] = sig)) then
    begin
      Result := i;
      Exit;
    end;
end;

function CxCountOverloads(cls: Integer; const nm: AnsiString): Integer;
var i: Integer;
begin
  Result := 0;
  for i := 0 to CxFnN - 1 do
    if (CxFnCls[i] = cls) and (CxFnName[i] = nm) then Inc(Result);
end;

{ ---- locals --------------------------------------------------------------- }

procedure CxAddVar(const nm: AnsiString; const t: TCxTy);
begin
  if CxVarN >= Length(CxVarName) then
  begin
    SetLength(CxVarName, CxVarN * 2 + 64);
    SetLength(CxVarTy, CxVarN * 2 + 64);
    SetLength(CxVarDepth, CxVarN * 2 + 64);
  end;
  CxVarName[CxVarN] := nm;
  CxVarTy[CxVarN] := t;
  CxVarDepth[CxVarN] := CxDepth;
  Inc(CxVarN);
end;

function CxFindVar(const nm: AnsiString): Integer;
var i: Integer;
begin
  Result := -1;
  for i := CxVarN - 1 downto 0 do
    if CxVarName[i] = nm then begin Result := i; Exit; end;
end;

{ globals of the program's own files: name -> type }
var
  CxGlobName: array of AnsiString;
  CxGlobTy: array of TCxTy;
  CxGlobN: Integer;

procedure CxAddGlob(const nm: AnsiString; const t: TCxTy);
begin
  if CxGlobN >= Length(CxGlobName) then
  begin
    SetLength(CxGlobName, CxGlobN * 2 + 64);
    SetLength(CxGlobTy, CxGlobN * 2 + 64);
  end;
  CxGlobName[CxGlobN] := nm;
  CxGlobTy[CxGlobN] := t;
  Inc(CxGlobN);
end;

function CxFindGlob(const nm: AnsiString): Integer;
var i: Integer;
begin
  Result := -1;
  for i := CxGlobN - 1 downto 0 do
    if CxGlobName[i] = nm then begin Result := i; Exit; end;
end;

{ ---- class members ---------------------------------------------------------- }

procedure CxAddField(cls: Integer; const nm, decl: AnsiString; const t: TCxTy);
begin
  if CxFldN >= Length(CxFldCls) then
  begin
    SetLength(CxFldCls, CxFldN * 2 + 64);
    SetLength(CxFldName, CxFldN * 2 + 64);
    SetLength(CxFldDecl, CxFldN * 2 + 64);
    SetLength(CxFldTy, CxFldN * 2 + 64);
    SetLength(CxFldStatic, CxFldN * 2 + 64);
    SetLength(CxFldInitA, CxFldN * 2 + 64);
    SetLength(CxFldInitB, CxFldN * 2 + 64);
  end;
  CxFldStatic[CxFldN] := False;
  CxFldInitA[CxFldN] := -1;
  CxFldInitB[CxFldN] := -1;
  CxFldCls[CxFldN] := cls;
  CxFldName[CxFldN] := nm;
  CxFldDecl[CxFldN] := decl;
  CxFldTy[CxFldN] := t;
  Inc(CxFldN);
end;

function CxFldElemObj(i: Integer): Boolean;
begin
  Result := not CxFldStatic[i] and (CxFldTy[i].Cls >= 0) and not CxFldTy[i].Ref and
            ((CxFldTy[i].Ptr = 0) or CxIsElemArr(CxFldTy[i]));
end;

{ a field of cls or a base: its index, -1 }
function CxFindField(cls: Integer; const nm: AnsiString): Integer;
var i, c: Integer;
begin
  Result := -1;
  c := cls;
  while c >= 0 do
  begin
    for i := 0 to CxFldN - 1 do
      if (CxFldCls[i] = c) and (CxFldName[i] = nm) then begin Result := i; Exit; end;
    c := CxClsBase[c];
  end;
end;

{ the class in cls's chain that declares a method nm, -1 }
function CxMethodOwner(cls: Integer; const nm: AnsiString): Integer;
var c: Integer;
begin
  Result := -1;
  c := cls;
  while c >= 0 do
  begin
    if CxFindFn(c, nm, '') >= 0 then begin Result := c; Exit; end;
    c := CxClsBase[c];
  end;
end;

function CxIsBaseOf(base, cls: Integer): Boolean;
var c: Integer;
begin
  Result := False;
  c := cls;
  while c >= 0 do
  begin
    if c = base then begin Result := True; Exit; end;
    c := CxClsBase[c];
  end;
end;

{ ---- multiple inheritance --------------------------------------------------------
  The first base is flattened in front, as with single inheritance; every
  further base B is an embedded member `__b_B` (constructed, destroyed and
  copied as a member). Reaching B from the derived class appends the member
  path; a pointer to the derived class converts to a B pointer by taking the
  member's address (null stays null). }

{ the member path from an object of cls to its base `base` when that base is
  not on the first-base chain: '__b_B' or '__b_B.__b_C'; '' when base is on
  the chain or not a base at all (found tells which) }
function CxBasePath(base, cls: Integer; var found: Boolean): AnsiString;
var c, i: Integer;
    sub: AnsiString;
    f2: Boolean;
begin
  Result := '';
  found := CxIsBaseOf(base, cls);
  if found then Exit;
  c := cls;
  while c >= 0 do
  begin
    for i := 0 to CxFldN - 1 do
      if (CxFldCls[i] = c) and (Copy(CxFldName[i], 1, 4) = '__b_') and (CxFldTy[i].Cls >= 0) then
      begin
        sub := CxBasePath(base, CxFldTy[i].Cls, f2);
        if f2 then
        begin
          found := True;
          Result := CxFldName[i];
          if sub <> '' then Result := Result + '.' + sub;
          Exit;
        end;
      end;
    c := CxClsBase[c];
  end;
end;

{ a member (field or method) nm reached through a further base of cls: the
  member path to the object that has it, and its class in k; '' if none }
function CxSecPath(cls: Integer; const nm: AnsiString; var k: Integer): AnsiString;
var c, i, kk: Integer;
    x, sub: AnsiString;
begin
  Result := '';
  c := cls;
  while c >= 0 do
  begin
    for i := 0 to CxFldN - 1 do
      if (CxFldCls[i] = c) and (Copy(CxFldName[i], 1, 4) = '__b_') and (CxFldTy[i].Cls >= 0) then
      begin
        x := CxFldName[i];
        if (CxFindField(CxFldTy[i].Cls, nm) >= 0) or (CxMethodOwner(CxFldTy[i].Cls, nm) >= 0) then
        begin
          k := CxFldTy[i].Cls;
          Result := x;
          Exit;
        end;
        sub := CxSecPath(CxFldTy[i].Cls, nm, kk);
        if sub <> '' then
        begin
          k := kk;
          Result := x + '.' + sub;
          Exit;
        end;
      end;
    c := CxClsBase[c];
  end;
end;

var CxUpN: Integer;

{ txt of type a (an object or a pointer to one) as the further base pc }
function CxUpcastText(const txt: AnsiString; const a: TCxTy; pc: Integer; var ok: Boolean): AnsiString;
var path, tmp: AnsiString;
    found: Boolean;
begin
  Result := txt;
  ok := False;
  if (a.Cls < 0) or (pc < 0) or (a.Cls = pc) or (a.Ptr > 1) then Exit;
  path := CxBasePath(pc, a.Cls, found);
  if not found or (path = '') then Exit;
  ok := True;
  if a.Ptr = 0 then
    Result := '(' + txt + ').' + path
  else
  begin
    Inc(CxUpN);
    tmp := '__cxu' + AIntToStr(CxUpN);
    Result := '({ ' + CxClsName[a.Cls] + ' *' + tmp + ' = (' + txt + '); ' + tmp + ' ? &' + tmp + '->' + path +
              ' : (' + CxClsName[pc] + ' *)0; })';
  end;
end;

function CxClsNeedsDtor(c: Integer): Boolean;
var i: Integer;
begin
  Result := False;
  if c < 0 then Exit;
  if CxClsDtor[c] >= 0 then begin Result := True; Exit; end;
  if CxClsNeedsDtor(CxClsBase[c]) then begin Result := True; Exit; end;
  for i := 0 to CxFldN - 1 do
    if (CxFldCls[i] = c) and CxFldElemObj(i) and CxClsNeedsDtor(CxFldTy[i].Cls) then
    begin
      Result := True;
      Exit;
    end;
end;

function CxClsNeedsCtor(c: Integer): Boolean;
var i: Integer;
begin
  Result := False;
  if c < 0 then Exit;
  if CxClsUserCtor[c] or CxClsHasVt[c] then begin Result := True; Exit; end;
  if CxClsNeedsCtor(CxClsBase[c]) then begin Result := True; Exit; end;
  for i := 0 to CxFldN - 1 do
    if (CxFldCls[i] = c) and (CxFldInitA[i] >= 0) then
    begin
      Result := True;
      Exit;
    end;
  for i := 0 to CxFldN - 1 do
    if (CxFldCls[i] = c) and CxFldElemObj(i) and CxClsNeedsCtor(CxFldTy[i].Cls) then
    begin
      Result := True;
      Exit;
    end;
end;

{ the copy constructor of c -- the user's `C(const C &)` or the implicit one
  generated for a class whose base or members need copying -- else -1 }
function CxClsCopyFn(c: Integer): Integer;
var f, k: Integer;
    ok: Boolean;
begin
  Result := -1;
  if c < 0 then Exit;
  for f := 0 to CxFnN - 1 do
    if CxFnCls[f] = c then
    begin
      if CxFnName[f] = 'cctor' then begin Result := f; Exit; end;
      if (CxFnName[f] = 'ctor') and (CxFnNParam[f] >= 1) then
      begin
        k := CxFnParam0[f];
        ok := (CxParTy[k].Cls = c) and (CxParTy[k].Ptr = 0) and CxParTy[k].Ref and not CxParTy[k].Byv;
        for k := CxFnParam0[f] + 1 to CxFnParam0[f] + CxFnNParam[f] - 1 do
          if CxParDefault[k] = '' then ok := False;
        if ok then begin Result := f; Exit; end;
      end;
    end;
end;

function CxClsNontrivial(c: Integer): Boolean;
begin
  Result := (c >= 0) and (CxClsNeedsDtor(c) or (CxClsCopyFn(c) >= 0));
end;

{ copy-construct the object at dst (a pointer expression, class c) from the
  object at src (a pointer, class c or derived): the copy constructor, or the
  bytes -- and the vptr of c, so a copy from a derived object is sliced }
function CxCopyExpr(const dst: AnsiString; c: Integer; const src: AnsiString): AnsiString;
var f: Integer;
begin
  f := CxClsCopyFn(c);
  if f >= 0 then
    Result := CxFnMangled[f] + '(' + dst + ', (' + CxClsName[c] + ' *)(' + src + '))'
  else
  begin
    Result := '(*(' + dst + ') = *(' + CxClsName[c] + ' *)(' + src + ')';
    if CxClsHasVt[c] then Result := Result + ', (' + dst + ')->__vptr = ' + CxClsName[c] + '__vtbl';
    Result := Result + ')';
  end;
end;

function CxDtorName(c: Integer): AnsiString;
begin
  Result := CxClsName[c] + '__dt';
end;

{ the first static overload of nm in cls's chain, -1 }
function CxResolveAnyStatic(cls: Integer; const nm: AnsiString): Integer;
var c, i: Integer;
begin
  Result := -1;
  c := cls;
  while c >= 0 do
  begin
    for i := 0 to CxFnN - 1 do
      if (CxFnCls[i] = c) and (CxFnName[i] = nm) and CxFnStatic[i] then begin Result := i; Exit; end;
    c := CxClsBase[c];
  end;
end;

{ ---- overload resolution ----------------------------------------------------- }

var
  CxArgText: array of AnsiString;
  CxArgTy: array of TCxTy;
  CxArgLval: array of Boolean;
  CxArgN: Integer;

{ does class c (or a base) have a conversion operator? }
function CxHasConv(c: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  while c >= 0 do
  begin
    for k := 0 to CxFnN - 1 do
      if (CxFnCls[k] = c) and (Copy(CxFnName[k], 1, 15) = 'operator_conv__') then
      begin
        Result := True;
        Exit;
      end;
    c := CxClsBase[c];
  end;
end;

function CxArgScore(const a: TCxTy; const p: TCxTy): Integer;
var ok: Boolean;
begin
  { an object to a non-class parameter: a user-defined conversion, ranked last }
  if (a.Cls >= 0) and (a.Ptr = 0) and not ((p.Cls >= 0) and (p.Ptr = 0)) and (p.Base <> '') and
     CxHasConv(a.Cls) then
  begin
    Result := 0;
    Exit;
  end;
  { a reference parameter binds the argument's own type }
  if (a.Base = '') then begin Result := 1; Exit; end;
  if (a.Base = p.Base) and (a.Ptr = p.Ptr) then begin Result := 4; Exit; end;
  if (a.Ptr = 0) and (p.Ptr = 0) and (a.Cls < 0) and (p.Cls < 0) then begin Result := 2; Exit; end;
  if (a.Ptr = p.Ptr) and (a.Cls >= 0) and (p.Cls >= 0) and CxIsBaseOf(p.Cls, a.Cls) then begin Result := 3; Exit; end;
  if (a.Ptr = p.Ptr) and (a.Ptr <= 1) and (a.Cls >= 0) and (p.Cls >= 0) and (CxBasePath(p.Cls, a.Cls, ok) <> '') then
  begin
    Result := 3;
    Exit;
  end;
  if (p.Ptr > 0) and (a.Ptr > 0) and ((p.Base = 'void') or (a.Base = 'void')) then begin Result := 2; Exit; end;
  if (p.Ptr > 0) and (a.Ptr = 0) and (a.Base = '__cx_null') then begin Result := 2; Exit; end;
  if (p.Ptr > 0) and (a.Ptr > 0) then begin Result := 1; Exit; end;
  Result := -1;
end;

{ pick among the overloads of (cls, nm) for the CxArg* arguments; -1 none }
function CxResolve(cls: Integer; const nm: AnsiString): Integer;
var i, k, sc, best, bestSc, need: Integer;
    ok: Boolean;
begin
  best := -1;
  bestSc := -1;
  for i := 0 to CxFnN - 1 do
    if (CxFnCls[i] = cls) and (CxFnName[i] = nm) then
    begin
      if CxArgN > CxFnNParam[i] then
        if not CxFnVariadic[i] then Continue;
      need := 0;
      for k := 0 to CxFnNParam[i] - 1 do
        if CxParDefault[CxFnParam0[i] + k] = '' then need := k + 1;
      if CxArgN < need then Continue;
      ok := True;
      sc := 0;
      for k := 0 to CxArgN - 1 do
        if k < CxFnNParam[i] then
        begin
          if CxArgScore(CxArgTy[k], CxParTy[CxFnParam0[i] + k]) < 0 then ok := False
          else sc := sc + CxArgScore(CxArgTy[k], CxParTy[CxFnParam0[i] + k]);
        end;
      if ok and (sc > bestSc) then
      begin
        best := i;
        bestSc := sc;
      end;
    end;
  Result := best;
end;

{ ---- expressions ------------------------------------------------------------
  A precedence climber over the tokens, producing C text and a type. }

function CxNewTmp: AnsiString;
begin
  Inc(CxTmpSeq);
  Result := '__cx' + AIntToStr(CxTmpSeq);
end;

procedure CxExprAssign(var txt: AnsiString; var ty: TCxTy); forward;
procedure CxExprComma(var txt: AnsiString; var ty: TCxTy); forward;
procedure CxExprUnary(var txt: AnsiString; var ty: TCxTy); forward;

{ ---- temporaries ---------------------------------------------------------------
  A call returning a non-trivial class by value is materialised into a hoisted
  temporary `C __cxN;` -- `(*(__cxN = call, &__cxN))`, an lvalue -- which the
  enclosing full expression destroys at its end, in reverse order. A temporary
  that initialises an object is ELIDED instead (C++17 guarantees it): the
  object takes the raw call and the temporary is dropped. }

var
  CxTmpName: array of AnsiString;
  CxTmpCls: array of Integer;
  CxTmpRaw: array of AnsiString;
  CxTmpLive: array of Boolean;
  CxTmpN: Integer;
  CxCondDepth: Integer;      { inside ?:, && or || -- a temporary there is conditional }

function CxTmpAdd(c: Integer; const raw: AnsiString): Integer;
begin
  if CxCondDepth > 0 then
    CxErr('a temporary of ' + CxClsName[c] + ' (copy constructor or destructor) inside ?:, && or || is not supported yet');
  if CxTmpN >= Length(CxTmpName) then
  begin
    SetLength(CxTmpName, CxTmpN * 2 + 16);
    SetLength(CxTmpCls, CxTmpN * 2 + 16);
    SetLength(CxTmpRaw, CxTmpN * 2 + 16);
    SetLength(CxTmpLive, CxTmpN * 2 + 16);
  end;
  CxTmpName[CxTmpN] := CxNewTmp;
  CxTmpCls[CxTmpN] := c;
  CxTmpRaw[CxTmpN] := raw;
  CxTmpLive[CxTmpN] := True;
  Result := CxTmpN;
  Inc(CxTmpN);
end;

procedure CxMaybeTemp(var txt: AnsiString; var ty: TCxTy);
var k: Integer;
begin
  if (ty.Cls >= 0) and (ty.Ptr = 0) and not ty.Ref and CxClsNontrivial(ty.Cls) then
  begin
    k := CxTmpAdd(ty.Cls, txt);
    txt := '(*(' + CxTmpName[k] + ' = ' + txt + ', &' + CxTmpName[k] + '))';
    ty.Tmp := k;
    ty.Lval := True;
  end;
end;

{ the address of an operand: an lvalue's own, an rvalue's copy }
function CxAddrOf(const txt: AnsiString; const ty: TCxTy): AnsiString;
var t: TCxTy;
begin
  if ty.Lval then Result := '&(' + txt + ')'
  else
  begin
    t := ty;
    t.Ref := False;
    Result := '(' + CxTyC(t) + '[1]){' + txt + '}';
  end;
end;

{ initialise the object at dst (class c) from an expression of class c or a
  derived class: elide a temporary, move a trivial prvalue, else copy }
function CxObjInitFrom(const dst: AnsiString; c: Integer; const txt: AnsiString; const ty: TCxTy): AnsiString;
begin
  if (ty.Tmp >= 0) and (ty.Cls = c) then
  begin
    CxTmpLive[ty.Tmp] := False;
    Result := '(*(' + dst + ') = ' + CxTmpRaw[ty.Tmp] + ')';
  end
  else if (ty.Cls = c) and not ty.Lval then
    Result := '(*(' + dst + ') = ' + txt + ')'
  else
    Result := CxCopyExpr(dst, c, CxAddrOf(txt, ty));
end;

{ convert an argument for a parameter of type p: a class pointer to a base
  class pointer is cast; a reference parameter takes the address }
function CxConvObj(var txt: AnsiString; var ty: TCxTy; const want: TCxTy): Boolean; forward;

{ txt of type ty, used where a t is wanted: through a further base when it is one }
procedure CxUpcastTo(var txt: AnsiString; var ty: TCxTy; const t: TCxTy);
var ok: Boolean;
    s: AnsiString;
begin
  if (ty.Cls < 0) or (t.Cls < 0) or (ty.Ptr <> t.Ptr) then Exit;
  s := CxUpcastText(txt, ty, t.Cls, ok);
  if ok then
  begin
    txt := s;
    ty.Cls := t.Cls;
    ty.Base := t.Base;
  end;
end;

function CxConvArg(const txt: AnsiString; const a: TCxTy; lval: Boolean; const p: TCxTy): AnsiString;
var pt, aa: TCxTy;
    k: Integer;
    ctxt: AnsiString;
    cty: TCxTy;
    upOk: Boolean;
begin
  if (a.Cls >= 0) and (p.Cls >= 0) and (a.Cls <> p.Cls) and (a.Ptr = p.Ptr) then
  begin
    ctxt := CxUpcastText(txt, a, p.Cls, upOk);
    if upOk then
    begin
      cty := a;
      cty.Cls := p.Cls;
      cty.Base := p.Base;
      Result := CxConvArg(ctxt, cty, lval, p);
      Exit;
    end;
  end;
  if (a.Cls >= 0) and (a.Ptr = 0) and not ((p.Cls >= 0) and (p.Ptr = 0)) and (p.Base <> '') and
     not ((p.Cls >= 0) and p.Ref) then
  begin
    ctxt := txt;
    cty := a;
    cty.Lval := lval;
    pt := p;
    pt.Ref := False;
    if CxConvObj(ctxt, cty, pt) then
    begin
      Result := CxConvArg(ctxt, cty, cty.Lval, p);
      Exit;
    end;
  end;
  if p.Byv then
  begin
    { by value, non-trivial: the address of a caller-owned copy, destroyed at
      the end of the full expression. A temporary IS that copy. }
    aa := a;
    aa.Ref := False;
    aa.Byv := False;
    aa.Lval := lval;
    if (aa.Tmp >= 0) and (aa.Cls = p.Cls) and (aa.Ptr = 0) then
    begin
      Result := '&(' + txt + ')';
      Exit;
    end;
    if aa.Cls < 0 then
    begin
      aa.Cls := p.Cls;
      aa.Base := p.Base;
    end;
    k := CxTmpAdd(p.Cls, '');
    Result := '(' + CxObjInitFrom('&' + CxTmpName[k], p.Cls, txt, aa) + ', &' + CxTmpName[k] + ')';
    Exit;
  end;
  if p.Ref then
  begin
    pt := p;
    pt.Ref := False;
    if lval then
    begin
      Result := '&(' + txt + ')';
      if (a.Cls >= 0) and (p.Cls >= 0) and (a.Cls <> p.Cls) and (a.Ptr = p.Ptr) then
        Result := '(' + CxTyC(pt) + ' *)' + Result;
    end
    else
      Result := '(' + CxTyC(pt) + '[1]){' + txt + '}';
    Exit;
  end;
  if (a.Cls >= 0) and (p.Cls >= 0) and (a.Cls <> p.Cls) and (a.Ptr = p.Ptr) and (a.Ptr > 0) then
    Result := '(' + CxTyC(p) + ')(' + txt + ')'
  else
    Result := txt;
end;

{ parse `( args )` at CxP into CxArg* }
procedure CxParseArgs;
var txt: AnsiString;
    ty: TCxTy;
    st, n, k: Integer;
    ch: Char;
    lText: array of AnsiString;
    lTy: array of TCxTy;
    lLval: array of Boolean;
begin
  { an argument may itself contain a call, which parses ITS arguments into
    CxArg*: collect ours locally and publish them at the end }
  n := 0;
  if not CxIsP(CxP, '(') then CxErr('expected "("');
  Inc(CxP);
  if not CxIsP(CxP, ')') then
    while True do
    begin
      st := CxP;
      CxExprAssign(txt, ty);
      if n >= Length(lText) then
      begin
        SetLength(lText, n * 2 + 8);
        SetLength(lTy, n * 2 + 8);
        SetLength(lLval, n * 2 + 8);
      end;
      lText[n] := txt;
      lTy[n] := ty;
      lLval[n] := ty.Lval;
      Inc(n);
      if CxIsP(CxP, ',') then begin Inc(CxP); Continue; end;
      if CxIsP(CxP, ')') then Break;
      CxErr('expected "," or ")" in an argument list');
    end;
  Inc(CxP);
  if n > Length(CxArgText) then
  begin
    SetLength(CxArgText, n + 16);
    SetLength(CxArgTy, n + 16);
    SetLength(CxArgLval, n + 16);
  end;
  for k := 0 to n - 1 do
  begin
    CxArgText[k] := lText[k];
    CxArgTy[k] := lTy[k];
    CxArgLval[k] := lLval[k];
  end;
  CxArgN := n;
end;

{ the C argument list for calling f with CxArg*: conversions and defaults }
function CxCallArgs(f: Integer): AnsiString;
var k: Integer;
    pt: TCxTy;
begin
  Result := '';
  for k := 0 to CxArgN - 1 do
  begin
    if Result <> '' then Result := Result + ', ';
    if k < CxFnNParam[f] then
    begin
      pt := CxParTy[CxFnParam0[f] + k];
      Result := Result + CxConvArg(CxArgText[k], CxArgTy[k], CxArgLval[k], pt);
    end
    else
      Result := Result + CxArgText[k];
  end;
  for k := CxArgN to CxFnNParam[f] - 1 do
  begin
    if Result <> '' then Result := Result + ', ';
    Result := Result + CxConvArg(CxParDefault[CxFnParam0[f] + k], CxParTy[CxFnParam0[f] + k], False,
                                 CxParTy[CxFnParam0[f] + k]);
  end;
end;

{ a method call on a receiver: recvPtr is a pointer-valued C expression of
  class rc; direct is True when the static type is exact (an object, not a
  pointer or reference), which makes even a virtual call direct }
procedure CxMethodInvoke(const recvPtr: AnsiString; rc: Integer; const nm: AnsiString;
                         direct: Boolean; var txt: AnsiString; var ty: TCxTy); forward;

procedure CxMethodCall(const recvPtr: AnsiString; rc: Integer; const nm: AnsiString;
                       direct: Boolean; var txt: AnsiString; var ty: TCxTy);
var owner: Integer;
begin
  owner := CxMethodOwner(rc, nm);
  if owner < 0 then CxErr('class ' + CxClsName[rc] + ' has no method ' + nm);
  CxParseArgs;
  CxMethodInvoke(recvPtr, rc, nm, direct, txt, ty);
end;

{ the call itself, the arguments already in CxArg* }
procedure CxMethodInvoke(const recvPtr: AnsiString; rc: Integer; const nm: AnsiString;
                         direct: Boolean; var txt: AnsiString; var ty: TCxTy);
var owner, f: Integer;
    tmp, args, fnTy: AnsiString;
begin
  owner := CxMethodOwner(rc, nm);
  if owner < 0 then CxErr('class ' + CxClsName[rc] + ' has no method ' + nm);
  { search the whole chain for the best overload: start at the owner }
  f := CxResolve(owner, nm);
  if f < 0 then CxErr('no overload of ' + CxClsName[owner] + '::' + nm + ' takes these arguments');
  args := CxCallArgs(f);
  ty := CxFnRet[f];
  if CxFnStatic[f] then
    txt := CxFnMangled[f] + '(' + args + ')'
  else if CxFnVirtual[f] and not direct then
  begin
    tmp := CxNewTmp;
    fnTy := CxFnRetC[f] + ' (*)(' + CxFnParamTysC(f, CxFnSlotCls[f]) + ')';
    if args <> '' then args := ', ' + args;
    txt := '({ ' + CxClsName[CxFnSlotCls[f]] + ' *' + tmp + ' = (' + CxClsName[CxFnSlotCls[f]] +
           ' *)(' + recvPtr + '); ((' + fnTy + ')(' + tmp + '->__vptr[' + AIntToStr(CxFnSlot[f]) +
           ']))(' + tmp + args + '); })';
  end
  else
  begin
    if args <> '' then args := ', ' + args;
    txt := CxFnMangled[f] + '((' + CxClsName[owner] + ' *)(' + recvPtr + ')' + args + ')';
  end;
  if ty.Ref then
  begin
    txt := '(*' + txt + ')';
    ty.Ref := False;
    ty.Lval := True;
  end
  else CxMaybeTemp(txt, ty);
end;


procedure CxSetArg(k: Integer; const txt: AnsiString; const ty: TCxTy);
begin
  if k >= Length(CxArgText) then
  begin
    SetLength(CxArgText, k + 16);
    SetLength(CxArgTy, k + 16);
    SetLength(CxArgLval, k + 16);
  end;
  CxArgText[k] := txt;
  CxArgTy[k] := ty;
  CxArgLval[k] := ty.Lval;
end;

function CxIsObj(const t: TCxTy): Boolean;
begin
  Result := (t.Cls >= 0) and (t.Ptr = 0);
end;

{ an object converted by its class's conversion operator: the one returning
  want exactly if there is one, else the only one (or the first arithmetic one
  when want is arithmetic or empty). False if the class has none. }
function CxConvObj(var txt: AnsiString; var ty: TCxTy; const want: TCxTy): Boolean;
var k, c, best, nArith: Integer;
    sN: Integer;
    sText: array of AnsiString;
    sTy: array of TCxTy;
    sL: array of Boolean;
    recv: AnsiString;
    direct: Boolean;
begin
  Result := False;
  if not CxIsObj(ty) then Exit;
  best := -1;
  nArith := 0;
  c := ty.Cls;
  while (c >= 0) and (best < 0) do
  begin
    for k := 0 to CxFnN - 1 do
      if (CxFnCls[k] = c) and (Copy(CxFnName[k], 1, 15) = 'operator_conv__') then
      begin
        if (CxFnRet[k].Base = want.Base) and (CxFnRet[k].Ptr = want.Ptr) and (want.Base <> '') then
          best := k
        else if (best < 0) and (nArith = 0) then
        begin
          best := k;
          if (CxFnRet[k].Ptr = 0) and (CxFnRet[k].Cls < 0) then Inc(nArith);
        end;
      end;
    c := CxClsBase[c];
  end;
  if best < 0 then Exit;
  sN := CxArgN;
  SetLength(sText, sN + 1);
  SetLength(sTy, sN + 1);
  SetLength(sL, sN + 1);
  for k := 0 to sN - 1 do
  begin
    sText[k] := CxArgText[k];
    sTy[k] := CxArgTy[k];
    sL[k] := CxArgLval[k];
  end;
  direct := not ty.Ref;
  recv := CxAddrOf(txt, ty);
  CxArgN := 0;
  CxMethodInvoke(recv, ty.Cls, CxFnName[best], direct, txt, ty);
  CxArgN := sN;
  for k := 0 to sN - 1 do
  begin
    CxArgText[k] := sText[k];
    CxArgTy[k] := sTy[k];
    CxArgLval[k] := sL[k];
  end;
  if ty.Ref then
  begin
    txt := '(*' + txt + ')';
    ty.Ref := False;
    ty.Lval := True;
  end;
  Result := True;
end;

{ an overloaded operator applied to operands (nArgs = 1 or 2; for a postfix
  ++/-- a dummy int follows): True and the call in txt/ty, or False when no
  operator of that name fits }
function CxTryOp(const sym: AnsiString; nArgs: Integer; const at, bt: AnsiString;
                 const aty, bty: TCxTy; postfix: Boolean; var txt: AnsiString; var ty: TCxTy): Boolean;
var nm: AnsiString;
    f: Integer;
    zero: TCxTy;
begin
  Result := False;
  nm := 'operator_' + CxOpSuffix(sym);
  CxTyClear(zero);
  zero.Base := 'int';
  { a member of the left operand's class }
  if CxIsObj(aty) and (CxMethodOwner(aty.Cls, nm) >= 0) then
  begin
    CxArgN := nArgs - 1;
    if nArgs = 2 then CxSetArg(0, bt, bty);
    if postfix then begin CxSetArg(0, '0', zero); CxArgN := 1; end;
    if CxResolve(CxMethodOwner(aty.Cls, nm), nm) >= 0 then
    begin
      CxMethodInvoke(CxAddrOf(at, aty), aty.Cls, nm, False, txt, ty);
      Result := True;
      Exit;
    end;
  end;
  { a free function }
  if CxFindFn(-1, nm, '') >= 0 then
  begin
    CxArgN := nArgs;
    CxSetArg(0, at, aty);
    if nArgs = 2 then CxSetArg(1, bt, bty);
    if postfix then begin CxSetArg(1, '0', zero); CxArgN := 2; end;
    f := CxResolve(-1, nm);
    if f >= 0 then
    begin
      txt := CxFnMangled[f] + '(' + CxCallArgs(f) + ')';
      ty := CxFnRet[f];
      if ty.Ref then
      begin
        txt := '(*' + txt + ')';
        ty.Ref := False;
        ty.Lval := True;
      end
      else CxMaybeTemp(txt, ty);
      Result := True;
    end;
  end;
end;

{ `new T(args)` / `new T[n]` / `new T` }
procedure CxNewExpr(var txt: AnsiString; var ty: TCxTy);
var st, c, f: Integer;
    tmp, ctyTxt, cnt, args: AnsiString;
    t: TCxTy;
    nty: TCxTy;
begin
  Inc(CxP);   { new }
  st := CxP;
  while CxIsId(CxP) and (CxIsBuiltinTypeKw(CxT(CxP)) or CxIsQualKw(CxT(CxP)) or
        CxIsTypeName(CxT(CxP)) or (CxClsIdx(CxT(CxP)) >= 0) or (CxT(CxP) = 'struct') or
        (CxT(CxP) = 'class') or (CxTagIdx(CxT(CxP)) >= 0)) do Inc(CxP);
  while CxIsP(CxP, '*') do Inc(CxP);
  if CxP = st then CxErr('new: expected a type');
  CxTyFromToks(st, CxP - 1, t);
  ctyTxt := CxTyC(t);
  c := t.Cls;
  if t.Ptr > 0 then c := -1;
  tmp := CxNewTmp;
  nty := t;
  Inc(nty.Ptr);
  ty := nty;
  if CxIsP(CxP, '[') then
  begin
    Inc(CxP);
    CxExprComma(cnt, t);
    if not CxIsP(CxP, ']') then CxErr('new[]: expected "]"');
    Inc(CxP);
    if (c >= 0) and (CxClsNeedsCtor(c) or CxClsNeedsDtor(c)) then
    begin
      { Itanium's layout: with a destructor, the element count sits in a
        cookie in front of the array, for delete[] }
      args := '';
      if CxClsNeedsCtor(c) then
      begin
        CxArgN := 0;
        f := CxResolve(c, 'ctor');
        if f < 0 then CxErr(CxClsName[c] + ' has no default constructor');
        args := 'for (long ' + tmp + 'i = 0; ' + tmp + 'i < ' + tmp + 'n; ' + tmp + 'i++) ' +
                CxFnMangled[f] + '(&' + tmp + '[' + tmp + 'i]); ';
      end;
      if CxClsNeedsDtor(c) then
        txt := '({ long ' + tmp + 'n = (long)(' + cnt + '); long *' + tmp + 'c = (long *)malloc(2 * sizeof(long) + ' +
               tmp + 'n * sizeof(' + ctyTxt + ')); ' + tmp + 'c[0] = ' + tmp + 'n; ' + ctyTxt + ' *' + tmp +
               ' = (' + ctyTxt + ' *)(' + tmp + 'c + 2); ' + args + tmp + '; })'
      else
        txt := '({ long ' + tmp + 'n = (long)(' + cnt + '); ' + ctyTxt + ' *' + tmp + ' = (' + ctyTxt +
               ' *)malloc(' + tmp + 'n * sizeof(' + ctyTxt + ') + 1); ' + args + tmp + '; })';
      Exit;
    end;
    txt := '((' + ctyTxt + ' *)calloc((' + cnt + '), sizeof(' + ctyTxt + ')))';
    Exit;
  end;
  if (c >= 0) and CxClsNeedsCtor(c) then
  begin
    if CxIsP(CxP, '(') then CxParseArgs else CxArgN := 0;
    f := CxResolve(c, 'ctor');
    if f < 0 then CxErr('no constructor of ' + CxClsName[c] + ' takes these arguments');
    args := CxCallArgs(f);
    if args <> '' then args := ', ' + args;
    txt := '({ ' + ctyTxt + ' *' + tmp + ' = (' + ctyTxt + ' *)malloc(sizeof(' + ctyTxt + ')); ' +
           CxFnMangled[f] + '(' + tmp + args + '); ' + tmp + '; })';
    Exit;
  end;
  if CxIsP(CxP, '(') then
  begin
    CxParseArgs;
    if CxArgN = 0 then
      txt := '((' + ctyTxt + ' *)calloc(1, sizeof(' + ctyTxt + ')))'
    else
      txt := '({ ' + ctyTxt + ' *' + tmp + ' = (' + ctyTxt + ' *)malloc(sizeof(' + ctyTxt + ')); *' +
             tmp + ' = (' + CxArgText[0] + '); ' + tmp + '; })';
    Exit;
  end;
  txt := '((' + ctyTxt + ' *)malloc(sizeof(' + ctyTxt + ')))';
end;

{ the destructor call for an object at pointer p of class c: through the
  vtable when the destructor is virtual }
function CxDtorCall(const p: AnsiString; c: Integer; viaVt: Boolean): AnsiString;
var d: Integer;
begin
  d := CxClsDtor[c];
  if viaVt and (d >= 0) and CxFnVirtual[d] then
    Result := '((void (*)(' + CxClsName[CxFnSlotCls[d]] + ' *))((' + p + ')->__vptr[' +
              AIntToStr(CxFnSlot[d]) + ']))((' + CxClsName[CxFnSlotCls[d]] + ' *)(' + p + '))'
  else
    Result := CxDtorName(c) + '(' + p + ')';
end;

function CxIsCxxCast(const s: AnsiString): Boolean;
begin
  Result := (s = 'static_cast') or (s = 'reinterpret_cast') or (s = 'const_cast') or
            (s = 'dynamic_cast');
end;

{ does a type start at token i (for a cast `(T)` or a declaration)? }
function CxTypeStartsAt(i: Integer): Boolean;
var s: AnsiString;
begin
  Result := False;
  if not CxIsId(i) then Exit;
  s := CxT(i);
  if CxIsBuiltinTypeKw(s) or CxIsTypeName(s) or (s = 'struct') or (s = 'union') or
     (s = 'enum') or (s = 'class') or (s = 'const') or (s = 'volatile') or (s = 'typename') then
  begin
    Result := True;
    Exit;
  end;
  if (CxClsIdx(s) >= 0) and not CxIsP(i + 1, '::') and not CxIsP(i + 1, '(') then
    Result := True;
end;

{ tokens from CxP up to the matching close of a type in a cast: `(T)` }
function CxTypeEndFrom(i: Integer): Integer;
begin
  Result := i;
  while (Result < CxTokN) and not CxIsP(Result, ')') and not CxIsP(Result, '>') do
  begin
    if CxIsP(Result, '(') then Result := CxMatch(Result);
    Inc(Result);
  end;
  Dec(Result);
end;

function CxIsFnTemplate(const nm: AnsiString): Boolean; forward;
function CxTplCall(const nm: AnsiString; var txt: AnsiString; var ty: TCxTy): Boolean; forward;

procedure CxExprPrimary(var txt: AnsiString; var ty: TCxTy);
var s, nm, recv, inner, path: AnsiString;
    vi, gi, fi, ci, owner, e, f, k: Integer;
    t: TCxTy;
begin
  CxTyClear(ty);
  s := CxT(CxP);
  case CxTokKind[CxP] of
    CXK_NUM:
      begin
        txt := s;
        if (Pos('.', s) > 0) or ((Copy(s, 1, 2) <> '0x') and (Copy(s, 1, 2) <> '0X') and
           ((Pos('e', s) > 0) or (Pos('E', s) > 0))) then ty.Base := 'double'
        else ty.Base := 'int';
        if (s = '0') then ty.Base := '__cx_null';
        Inc(CxP);
        Exit;
      end;
    CXK_STR:
      begin
        txt := '';
        while CxTokKind[CxP] = CXK_STR do
        begin
          txt := txt + CxT(CxP) + ' ';
          Inc(CxP);
        end;
        ty.Base := 'char';
        ty.Ptr := 1;
        Exit;
      end;
    CXK_CHR:
      begin
        txt := s;
        ty.Base := 'char';
        Inc(CxP);
        Exit;
      end;
  end;
  if CxIsP(CxP, '(') then
  begin
    { a GNU statement expression from a macro: passed through }
    if CxIsP(CxP + 1, '{') then
    begin
      e := CxMatch(CxP);
      inner := '';
      txt := '';
      for f := CxP to e do txt := txt + CxMapTok(CxT(f)) + ' ';
      CxP := e + 1;
      Exit;
    end;
    Inc(CxP);
    CxExprComma(txt, ty);
    if not CxIsP(CxP, ')') then CxErr('expected ")"');
    Inc(CxP);
    txt := '(' + txt + ')';
    Exit;
  end;
  if not CxIsId(CxP) then CxErr('expected an expression, found "' + s + '"');
  if (s = 'true') or (s = 'false') then
  begin
    if s = 'true' then txt := '1' else txt := '0';
    ty.Base := '_Bool';
    Inc(CxP);
    Exit;
  end;
  if (s = 'nullptr') or (s = 'NULL') then
  begin
    txt := '((void*)0)';
    ty.Base := '__cx_null';
    Inc(CxP);
    Exit;
  end;
  if s = 'this' then
  begin
    if CxCurCls < 0 then CxErr('"this" outside a member function');
    txt := '(this)';
    ty.Base := CxClsName[CxCurCls];
    ty.Cls := CxCurCls;
    ty.Ptr := 1;
    Inc(CxP);
    Exit;
  end;
  if s = 'new' then begin CxNewExpr(txt, ty); Exit; end;
  if (s = 'operator') or (s = 'template') or (s = 'throw') or (s = 'typeid') then
    CxErr('"' + s + '" is not supported yet');
  if CxIsCxxCast(s) then
  begin
    if s = 'dynamic_cast' then CxErr('dynamic_cast is not supported (no RTTI)');
    Inc(CxP);
    if not CxIsP(CxP, '<') then CxErr('expected "<" after ' + s);
    e := CxTypeEndFrom(CxP + 1);
    if not CxIsP(e + 1, '>') then CxErr('expected ">" in ' + s);
    CxTyFromToks(CxP + 1, e, t);
    nm := CxTyC(t);
    CxP := e + 2;
    if not CxIsP(CxP, '(') then CxErr('expected "(" after ' + s + '<...>');
    Inc(CxP);
    CxExprComma(inner, ty);
    if not CxIsP(CxP, ')') then CxErr('expected ")"');
    Inc(CxP);
    if CxIsObj(ty) and not CxIsObj(t) and not t.Ref then CxConvObj(inner, ty, t);
    if t.Ref then
    begin
      t.Ref := False;
      txt := '(*(' + CxTyC(t) + ' *)&(' + inner + '))';
    end
    else
      txt := '((' + nm + ')(' + inner + '))';
    ty := t;
    Exit;
  end;
  { raw pass-through for builtins that take a type or a member name }
  if (s = 'sizeof') or (s = '__builtin_offsetof') or (s = 'offsetof') or (s = '__builtin_va_arg') or
     (s = '_Alignof') or (s = '__alignof__') or (s = '__typeof__') or (s = 'typeof') or
     (s = '__builtin_types_compatible_p') then
  begin
    Inc(CxP);
    if CxIsP(CxP, '(') and ((s <> 'sizeof') or CxTypeStartsAt(CxP + 1)) then
    begin
      e := CxMatch(CxP);
      txt := s + ' ';
      for f := CxP to e do
        if CxTokKind[f] <> CXK_MARK then txt := txt + CxMapTok(CxT(f)) + ' ';
      CxP := e + 1;
    end
    else
    begin
      CxExprUnary(inner, t);
      txt := s + ' ' + inner;
    end;
    ty.Base := 'unsigned long';
    Exit;
  end;
  { Class::member -- a base method called non-virtually, or a static }
  ci := CxClsIdx(s);
  if (ci >= 0) and CxIsP(CxP + 1, '::') then
  begin
    nm := CxT(CxP + 2);
    CxP := CxP + 3;
    fi := CxFindField(ci, nm);
    if (fi >= 0) and CxFldStatic[fi] then
    begin
      txt := CxClsName[CxFldCls[fi]] + '__' + nm;
      ty := CxFldTy[fi];
      Exit;
    end;
    if CxIsP(CxP, '(') then
    begin
      f := CxResolveAnyStatic(ci, nm);
      if f >= 0 then
      begin
        CxMethodCall('', ci, nm, True, txt, ty);
        Exit;
      end;
      if (CxCurCls >= 0) and CxIsBaseOf(ci, CxCurCls) then
      begin
        CxMethodCall('this', ci, nm, True, txt, ty);
        Exit;
      end;
    end;
    CxErr(s + '::' + nm + ' is not a static member or a base method here');
  end;
  { a class name followed by "(": a temporary `C(args)` }
  if (ci >= 0) and CxIsP(CxP + 1, '(') then
  begin
    Inc(CxP);
    CxParseArgs;
    ty.Base := s;
    ty.Cls := ci;
    if (CxArgN = 1) and CxIsObj(CxArgTy[0]) and CxIsBaseOf(ci, CxArgTy[0].Cls) then
    begin
      { `C(obj)`: a copy }
      nm := CxNewTmp;
      txt := '({ ' + s + ' ' + nm + '; ' + CxObjInitFrom('&' + nm, ci, CxArgText[0], CxArgTy[0]) +
             '; ' + nm + '; })';
    end
    else if CxClsNeedsCtor(ci) then
    begin
      f := CxResolve(ci, 'ctor');
      if f < 0 then CxErr('no constructor of ' + s + ' takes these arguments');
      inner := CxCallArgs(f);
      if inner <> '' then inner := ', ' + inner;
      nm := CxNewTmp;
      txt := '({ ' + s + ' ' + nm + '; ' + CxFnMangled[f] + '(&' + nm + inner + '); ' + nm + '; })';
    end
    else if CxArgN = 0 then
      txt := '((' + s + '){0})'
    else
    begin
      { an aggregate: its members in order }
      inner := '';
      for f := 0 to CxArgN - 1 do
      begin
        if inner <> '' then inner := inner + ', ';
        inner := inner + CxArgText[f];
      end;
      txt := '((' + s + '){' + inner + '})';
    end;
    CxMaybeTemp(txt, ty);
    Exit;
  end;
  { a builtin functional cast `int(x)` }
  if CxIsBuiltinTypeKw(s) and CxIsP(CxP + 1, '(') then
  begin
    Inc(CxP);
    Inc(CxP);
    CxExprComma(inner, t);
    if not CxIsP(CxP, ')') then CxErr('expected ")"');
    Inc(CxP);
    ty.Base := CxMapTok(s);
    txt := '((' + ty.Base + ')(' + inner + '))';
    Exit;
  end;
  { an identifier }
  Inc(CxP);
  vi := CxFindVar(s);
  if vi >= 0 then
  begin
    ty := CxVarTy[vi];
    if ty.Ref then
    begin
      txt := '(*' + s + ')';
      ty.Ref := False;
    end
    else txt := s;
    ty.Lval := True;
    Exit;
  end;
  { a member of the current class, through this }
  if (CxCurCls >= 0) and (CxFindField(CxCurCls, s) < 0) and (CxMethodOwner(CxCurCls, s) < 0) and
     (CxFindVar(s) < 0) then
  begin
    path := CxSecPath(CxCurCls, s, k);
    if path <> '' then
    begin
      fi := CxFindField(k, s);
      if (fi >= 0) and CxFldStatic[fi] then
      begin
        ty := CxFldTy[fi];
        txt := CxClsName[CxFldCls[fi]] + '__' + s;
        ty.Lval := True;
        Exit;
      end;
      if fi >= 0 then
      begin
        ty := CxFldTy[fi];
        txt := 'this->' + path + '.' + s;
        if ty.Ref then
        begin
          txt := '(*' + txt + ')';
          ty.Ref := False;
        end;
        ty.Lval := True;
        Exit;
      end;
      if CxIsP(CxP, '(') then
      begin
        CxMethodCall('&this->' + path, k, s, False, txt, ty);
        Exit;
      end;
    end;
  end;
  if CxCurCls >= 0 then
  begin
    fi := CxFindField(CxCurCls, s);
    if (fi >= 0) and CxFldStatic[fi] then
    begin
      ty := CxFldTy[fi];
      txt := CxClsName[CxFldCls[fi]] + '__' + s;
      ty.Lval := True;
      Exit;
    end;
    if fi >= 0 then
    begin
      ty := CxFldTy[fi];
      txt := 'this->' + s;
      if ty.Ref then
      begin
        txt := '(*' + txt + ')';
        ty.Ref := False;
      end;
      ty.Lval := True;
      Exit;
    end;
    owner := CxMethodOwner(CxCurCls, s);
    if (owner >= 0) and CxIsP(CxP, '(') then
    begin
      CxMethodCall('this', CxCurCls, s, False, txt, ty);
      Exit;
    end;
  end;
  gi := CxFindGlob(s);
  if gi >= 0 then
  begin
    ty := CxGlobTy[gi];
    txt := s;
    if ty.Ref then
    begin
      txt := '(*' + s + ')';
      ty.Ref := False;
    end;
    ty.Lval := True;
    Exit;
  end;
  { a function template: its arguments deduced from the call }
  if CxIsP(CxP, '(') and CxIsFnTemplate(s) then
  begin
    CxParseArgs;
    if not CxTplCall(s, txt, ty) then CxErr('cannot deduce the template arguments of ' + s);
    Exit;
  end;
  { a function of the program: overloads, references, defaults }
  if CxIsP(CxP, '(') and (CxFindFn(-1, s, '') >= 0) then
  begin
    CxParseArgs;
    f := CxResolve(-1, s);
    if f < 0 then CxErr('no overload of ' + s + ' takes these arguments');
    txt := CxFnMangled[f] + '(' + CxCallArgs(f) + ')';
    ty := CxFnRet[f];
    if ty.Ref then
    begin
      txt := '(*' + txt + ')';
      ty.Ref := False;
      ty.Lval := True;
    end
    else CxMaybeTemp(txt, ty);
    Exit;
  end;
  { anything else (a libc function, an enum constant, a macro's helper) is C }
  txt := s;
  ty.Lval := True;
  recv := '';
end;

procedure CxExprPostfix(var txt: AnsiString; var ty: TCxTy);
var nm, idx, args, recvPtr, path: AnsiString;
    t: TCxTy;
    fi, k: Integer;
    isArrow: Boolean;
begin
  CxExprPrimary(txt, ty);
  while True do
  begin
    if CxIsP(CxP, '[') then
    begin
      Inc(CxP);
      CxExprComma(idx, t);
      if not CxIsP(CxP, ']') then CxErr('expected "]"');
      Inc(CxP);
      if CxIsObj(ty) then
      begin
        if not CxTryOp('[]', 2, txt, idx, ty, t, False, txt, ty) then
          CxErr('class ' + ty.Base + ' has no operator[] for this index');
        Continue;
      end;
      txt := txt + '[' + idx + ']';
      if ty.Ptr > 0 then Dec(ty.Ptr) else CxTyClear(ty);
      ty.Lval := True;
      ty.Arr := False;
    end
    else if CxIsP(CxP, '(') and CxIsObj(ty) then
    begin
      if CxMethodOwner(ty.Cls, 'operator_call') < 0 then
        CxErr('class ' + ty.Base + ' has no operator()');
      CxMethodCall(CxAddrOf(txt, ty), ty.Cls, 'operator_call', False, txt, ty);
    end
    else if CxIsP(CxP, '(') then
    begin
      { a call through an expression (a function pointer, a C function) }
      CxParseArgs;
      args := '';
      for k := 0 to CxArgN - 1 do
      begin
        if args <> '' then args := args + ', ';
        args := args + CxArgText[k];
      end;
      txt := txt + '(' + args + ')';
      CxTyClear(ty);
    end
    else if CxIsP(CxP, '.') or CxIsP(CxP, '->') then
    begin
      isArrow := CxIsP(CxP, '->');
      Inc(CxP);
      if not CxIsId(CxP) then CxErr('expected a member name');
      nm := CxT(CxP);
      Inc(CxP);
      if (ty.Cls >= 0) and ((isArrow and (ty.Ptr = 1)) or (not isArrow and (ty.Ptr = 0))) then
      begin
        if (CxFindField(ty.Cls, nm) < 0) and (CxMethodOwner(ty.Cls, nm) < 0) then
        begin
          path := CxSecPath(ty.Cls, nm, k);
          if path <> '' then
          begin
            if isArrow then txt := txt + '->' + path else txt := '(' + txt + ').' + path;
            CxTyClear(ty);
            ty.Base := CxClsName[k];
            ty.Cls := k;
            ty.Lval := True;
            isArrow := False;
          end;
        end;
        fi := CxFindField(ty.Cls, nm);
        if (fi >= 0) and CxFldStatic[fi] then
        begin
          txt := CxClsName[CxFldCls[fi]] + '__' + nm;
          ty := CxFldTy[fi];
          ty.Lval := True;
        end
        else if fi >= 0 then
        begin
          if isArrow then txt := txt + '->' + nm else txt := txt + '.' + nm;
          ty := CxFldTy[fi];
          if ty.Ref then
          begin
            txt := '(*' + txt + ')';
            ty.Ref := False;
          end;
          ty.Lval := True;
        end
        else if CxMethodOwner(ty.Cls, nm) >= 0 then
        begin
          if isArrow then recvPtr := txt else recvPtr := CxAddrOf(txt, ty);
          { an object of known type dispatches directly; a pointer or a
            reference goes through the vtable }
          CxMethodCall(recvPtr, ty.Cls, nm, False, txt, ty);
        end
        else
          CxErr('class ' + CxClsName[ty.Cls] + ' has no member ' + nm);
      end
      else
      begin
        if isArrow then txt := txt + '->' + nm else txt := txt + '.' + nm;
        CxTyClear(ty);
        ty.Lval := True;
      end;
    end
    else if CxIsP(CxP, '++') or CxIsP(CxP, '--') then
    begin
      if CxIsObj(ty) then
      begin
        nm := CxT(CxP);
        Inc(CxP);
        if not CxTryOp(nm, 1, txt, '', ty, ty, True, txt, ty) then
          CxErr('class ' + ty.Base + ' has no postfix operator' + nm);
        Continue;
      end;
      txt := txt + CxT(CxP);
      Inc(CxP);
      ty.Lval := False;
    end
    else Break;
  end;
end;

procedure CxExprUnary(var txt: AnsiString; var ty: TCxTy);
var op, inner, tmp: AnsiString;
    e, c: Integer;
    t: TCxTy;
    arr: Boolean;
begin
  op := CxT(CxP);
  if (CxTokKind[CxP] = CXK_PUNCT) and ((op = '-') or (op = '+') or (op = '!') or (op = '~') or
     (op = '++') or (op = '--')) then
  begin
    Inc(CxP);
    CxExprUnary(inner, ty);
    if CxIsObj(ty) then
    begin
      if CxTryOp(op, 1, inner, '', ty, ty, False, txt, ty) then Exit;
      CxTyClear(t);
      if (op = '++') or (op = '--') or not CxConvObj(inner, ty, t) then
        CxErr('class ' + ty.Base + ' has no operator' + op);
    end;
    txt := op + inner;
    if op = '!' then begin CxTyClear(ty); ty.Base := '_Bool'; end;
    ty.Lval := False;
    Exit;
  end;
  if CxIsP(CxP, '*') then
  begin
    Inc(CxP);
    CxExprUnary(inner, ty);
    txt := '*' + inner;
    if ty.Ptr > 0 then Dec(ty.Ptr) else CxTyClear(ty);
    ty.Lval := True;
    ty.Arr := False;
    Exit;
  end;
  if CxIsP(CxP, '&') then
  begin
    Inc(CxP);
    CxExprUnary(inner, ty);
    txt := '&' + inner;
    Inc(ty.Ptr);
    ty.Lval := False;
    ty.Arr := False;
    Exit;
  end;
  if CxT(CxP) = 'delete' then
  begin
    Inc(CxP);
    arr := False;
    if CxIsP(CxP, '[') and CxIsP(CxP + 1, ']') then
    begin
      arr := True;
      Inc(CxP, 2);
    end;
    CxExprUnary(inner, t);
    c := t.Cls;
    if (t.Ptr <> 1) then c := -1;
    tmp := CxNewTmp;
    if (c >= 0) and CxClsNeedsDtor(c) then
    begin
      if arr then
        txt := '({ ' + CxClsName[c] + ' *' + tmp + ' = (' + inner + '); if (' + tmp + ') { for (long ' +
               tmp + 'i = ((long *)' + tmp + ')[-2] - 1; ' + tmp + 'i >= 0; ' + tmp + 'i--) ' +
               CxDtorName(c) + '(&' + tmp + '[' + tmp + 'i]); free((long *)' + tmp + ' - 2); } (void)0; })'
      else
        txt := '({ ' + CxClsName[c] + ' *' + tmp + ' = (' + inner + '); if (' + tmp + ') { ' +
               CxDtorCall(tmp, c, True) + '; free(' + tmp + '); } (void)0; })';
    end
    else
      txt := 'free(' + inner + ')';
    CxTyClear(ty);
    ty.Base := 'void';
    Exit;
  end;
  { a C cast `(T)e` }
  if CxIsP(CxP, '(') and CxTypeStartsAt(CxP + 1) then
  begin
    e := CxTypeEndFrom(CxP + 1);
    if CxIsP(e + 1, ')') then
    begin
      CxTyFromToks(CxP + 1, e, t);
      inner := CxDeclC(CxP + 1, e, -1, '');
      CxP := e + 2;
      if CxIsP(CxP, '{') then
      begin
        { a compound literal: raw }
        e := CxMatch(CxP);
        tmp := '';
        for c := CxP to e do tmp := tmp + CxMapTok(CxT(c)) + ' ';
        CxP := e + 1;
        txt := '(' + inner + ')' + tmp;
        ty := t;
        Exit;
      end;
      CxExprUnary(tmp, ty);
      if CxIsObj(ty) and not CxIsObj(t) then CxConvObj(tmp, ty, t);
      txt := '(' + inner + ')' + tmp;
      ty := t;
      Exit;
    end;
  end;
  CxExprPostfix(txt, ty);
end;

function CxBinPrec(i: Integer): Integer;
var s: AnsiString;
begin
  Result := -1;
  if (i < 0) or (i >= CxTokN) or (CxTokKind[i] <> CXK_PUNCT) then Exit;
  s := CxTokS[i];
  if s = '||' then Result := 4
  else if s = '&&' then Result := 5
  else if s = '|' then Result := 6
  else if s = '^' then Result := 7
  else if s = '&' then Result := 8
  else if (s = '==') or (s = '!=') then Result := 9
  else if (s = '<') or (s = '>') or (s = '<=') or (s = '>=') then Result := 10
  else if (s = '<<') or (s = '>>') then Result := 11
  else if (s = '+') or (s = '-') then Result := 12
  else if (s = '*') or (s = '/') or (s = '%') then Result := 13;
end;

{ the rank of an arithmetic type for the usual conversions; -1 if not one }
function CxArithRank(const t: TCxTy): Integer;
var b: AnsiString;
begin
  Result := -1;
  if (t.Ptr <> 0) or t.Arr or (t.Cls >= 0) then Exit;
  b := t.Base;
  if b = 'long double' then Result := 12
  else if b = 'double' then Result := 11
  else if b = 'float' then Result := 10
  else if (b = 'unsigned long long') or (b = 'unsigned long long int') then Result := 9
  else if (b = 'long long') or (b = 'long long int') or (b = 'signed long long') then Result := 8
  else if (b = 'unsigned long') or (b = 'unsigned long int') then Result := 7
  else if (b = 'long') or (b = 'long int') or (b = 'signed long') then Result := 6
  else if (b = 'unsigned') or (b = 'unsigned int') then Result := 5
  else if (b = 'int') or (b = 'signed') or (b = 'signed int') or (b = 'short') or (b = 'unsigned short') or
          (b = 'char') or (b = 'signed char') or (b = 'unsigned char') or (b = '_Bool') or (b = 'bool') or
          (b = 'short int') or (b = 'unsigned short int') then Result := 4;
end;

procedure CxExprBin(minPrec: Integer; var txt: AnsiString; var ty: TCxTy);
var op, rtxt: AnsiString;
    rty, want: TCxTy;
    p: Integer;
begin
  CxExprUnary(txt, ty);
  while True do
  begin
    p := CxBinPrec(CxP);
    if (p < 0) or (p < minPrec) then Break;
    op := CxT(CxP);
    Inc(CxP);
    if (op = '&&') or (op = '||') then Inc(CxCondDepth);
    CxExprBin(p + 1, rtxt, rty);
    if (op = '&&') or (op = '||') then Dec(CxCondDepth);
    if CxIsObj(ty) or CxIsObj(rty) then
    begin
      if CxTryOp(op, 2, txt, rtxt, ty, rty, False, txt, ty) then Continue;
      CxTyClear(want);
      if CxIsObj(ty) and not CxConvObj(txt, ty, want) then
        CxErr('no operator' + op + ' for ' + ty.Base + ' and ' + rty.Base);
      if CxIsObj(rty) and not CxConvObj(rtxt, rty, want) then
        CxErr('no operator' + op + ' for ' + ty.Base + ' and ' + rty.Base);
    end;
    txt := txt + ' ' + op + ' ' + rtxt;
    ty.Lval := False;
    if (p >= 9) and (p <= 10) or (p <= 5) then
    begin
      CxTyClear(ty);
      ty.Base := 'int';
    end
    else if (ty.Ptr = 0) and (rty.Ptr > 0) then ty := rty
    else if (ty.Base = '__cx_null') then ty := rty
    else if (p <> 11) and (CxArithRank(ty) >= 0) and (CxArithRank(rty) >= 0) then
    begin
      { the usual arithmetic conversions (shifts keep the left type) }
      if CxArithRank(rty) > CxArithRank(ty) then ty.Base := rty.Base;
      if CxArithRank(ty) = 4 then ty.Base := 'int';
      ty.Lval := False;
    end;
  end;
end;

procedure CxExprCond(var txt: AnsiString; var ty: TCxTy);
var a, b: AnsiString;
    ta, tb: TCxTy;
begin
  CxExprBin(4, txt, ty);
  if CxIsP(CxP, '?') then
  begin
    Inc(CxP);
    Inc(CxCondDepth);
    CxExprComma(a, ta);
    if not CxIsP(CxP, ':') then CxErr('expected ":"');
    Inc(CxP);
    CxExprCond(b, tb);
    Dec(CxCondDepth);
    { C++'s conditional of two lvalues is an lvalue; C's is not }
    if ta.Lval and tb.Lval and (ta.Base = tb.Base) and (ta.Ptr = tb.Ptr) and (ta.Base <> '') then
      txt := '(*(' + txt + ' ? &(' + a + ') : &(' + b + ')))'
    else
      txt := txt + ' ? ' + a + ' : ' + b;
    ty := ta;
    if ty.Base = '__cx_null' then ty := tb;
    ty.Lval := ta.Lval and tb.Lval and (ta.Base = tb.Base) and (ta.Ptr = tb.Ptr) and (ta.Base <> '');
    ty.Tmp := -1;
  end;
end;

procedure CxExprAssign(var txt: AnsiString; var ty: TCxTy);
var op, rtxt: AnsiString;
    rty, want: TCxTy;
begin
  CxExprCond(txt, ty);
  op := CxT(CxP);
  if (CxTokKind[CxP] = CXK_PUNCT) and ((op = '=') or (op = '+=') or (op = '-=') or (op = '*=') or
     (op = '/=') or (op = '%=') or (op = '<<=') or (op = '>>=') or (op = '&=') or (op = '^=') or
     (op = '|=')) then
  begin
    Inc(CxP);
    CxExprAssign(rtxt, rty);
    if CxIsObj(ty) and ((op <> '=') or (CxMethodOwner(ty.Cls, 'operator_assign') >= 0)) then
    begin
      if not CxTryOp(op, 2, txt, rtxt, ty, rty, False, txt, ty) then
        CxErr('no operator' + op + ' for ' + ty.Base + ' and ' + rty.Base);
      Exit;
    end;
    if CxIsObj(rty) and not CxIsObj(ty) then
    begin
      want := ty;
      want.Ref := False;
      CxConvObj(rtxt, rty, want);
    end;
    CxUpcastTo(rtxt, rty, ty);
    if (op = '=') and (ty.Cls >= 0) and (rty.Cls >= 0) and (ty.Ptr > 0) and (ty.Ptr = rty.Ptr) and
       (ty.Cls <> rty.Cls) then
      rtxt := '(' + CxTyC(ty) + ')(' + rtxt + ')';
    txt := txt + ' ' + op + ' ' + rtxt;
    ty.Lval := False;
  end;
end;

procedure CxExprComma(var txt: AnsiString; var ty: TCxTy);
var r: AnsiString;
begin
  CxExprAssign(txt, ty);
  while CxIsP(CxP, ',') do
  begin
    Inc(CxP);
    CxExprAssign(r, ty);
    txt := txt + ', ' + r;
    ty.Tmp := -1;
  end;
end;

{ lower an expression given as a token range a..b (default arguments) }
function CxLowerExprToks(a, b: Integer): AnsiString;
var save, mark: Integer;
    ty: TCxTy;
begin
  save := CxP;
  CxP := a;
  mark := CxTmpN;
  CxExprAssign(Result, ty);
  if CxTmpN > mark then
    CxErr('a temporary with a copy constructor or destructor is not supported here yet');
  if CxP <> b + 1 then CxErr('unexpected token "' + CxT(CxP) + '" in an expression');
  CxP := save;
end;

{ ---- statements --------------------------------------------------------------- }

{ the temporaries made since mark: their declarations, and their destructors in
  reverse order of construction }
procedure CxTmpCollect(mark: Integer; var decls, dtors: AnsiString);
var k: Integer;
begin
  decls := '';
  dtors := '';
  for k := mark to CxTmpN - 1 do
    if CxTmpLive[k] then decls := decls + CxClsName[CxTmpCls[k]] + ' ' + CxTmpName[k] + '; ';
  for k := CxTmpN - 1 downto mark do
    if CxTmpLive[k] and CxClsNeedsDtor(CxTmpCls[k]) then
      dtors := dtors + CxDtorCall('&' + CxTmpName[k], CxTmpCls[k], False) + '; ';
  CxTmpN := mark;
end;

{ a declarator's temporaries: their declarations go in front of what it
  emitted (from outMark on), their destructors after it }
procedure CxFlushDeclTemps(mark, outMark: Integer);
var decls, dtors, tail: AnsiString;
begin
  CxTmpCollect(mark, decls, dtors);
  if decls <> '' then
  begin
    tail := Copy(CxOut, outMark + 1, CxOutLen - outMark);
    CxOutLen := outMark;
    CxEmit(decls);
    CxEmit(tail);
  end;
  CxEmit(dtors);
end;

{ a condition's text with its temporaries destroyed before the branch }
function CxCondWrap(const txt: AnsiString; mark: Integer; isSwitch: Boolean): AnsiString;
var decls, dtors, v: AnsiString;
begin
  CxTmpCollect(mark, decls, dtors);
  if (decls = '') and (dtors = '') then begin Result := txt; Exit; end;
  v := CxNewTmp;
  if isSwitch then Result := 'long long ' else Result := '_Bool ';
  Result := '({ ' + decls + Result + v + ' = (' + txt + '); ' + dtors + v + '; })';
end;

procedure CxStmt; forward;

{ destructor calls for the locals declared at depth > uptoDepth, innermost
  first }
function CxDtorsAboveExcept(uptoDepth, skipIdx: Integer): AnsiString;
var i: Integer;
begin
  Result := '';
  for i := CxVarN - 1 downto 0 do
    if (i <> skipIdx) and (CxVarDepth[i] > uptoDepth) and (CxVarTy[i].Cls >= 0) and
       ((CxVarTy[i].Ptr = 0) or CxIsElemArr(CxVarTy[i])) and
       not CxVarTy[i].Ref and CxClsNeedsDtor(CxVarTy[i].Cls) then
      Result := Result + CxEach(CxVarName[i], CxVarTy[i], CxDtorName(CxVarTy[i].Cls) + '(@);', True) + ' ';
end;

function CxDtorsAbove(uptoDepth: Integer): AnsiString;
begin
  Result := CxDtorsAboveExcept(uptoDepth, -1);
end;

procedure CxPopScope;
begin
  while (CxVarN > 0) and (CxVarDepth[CxVarN - 1] >= CxDepth) do Dec(CxVarN);
  Dec(CxDepth);
end;

procedure CxBlock;
var d: AnsiString;
begin
  { at the opening brace }
  CxSyncLine(CxP);
  CxEmitTok('{');
  Inc(CxP);
  Inc(CxDepth);
  while not CxIsP(CxP, '}') do
  begin
    if CxTokKind[CxP] = CXK_EOF then CxErr('unexpected end of file in a block');
    CxStmt;
  end;
  d := CxDtorsAbove(CxDepth - 1);
  CxSyncLine(CxP);
  if d <> '' then CxEmit(d);
  CxEmitTok('}');
  Inc(CxP);
  CxPopScope;
end;

{ one declaration statement at CxP (a type starts here) }
{ `auto x = e`: the type of e, found by parsing e once with the output thrown
  away; references and top-level const are dropped, as C++ deduces. The auto
  token is given the base type; the pointer levels are returned. }
function CxAutoDeduce(st: Integer; var ai: Integer): Integer;
var k, d, stars, sTmp, sOut, sShift, sP, sCond: Integer;
    txt: AnsiString;
    ty: TCxTy;
begin
  Result := 0;
  ai := -1;
  k := st;
  while CxIsId(k) and (CxIsQualKw(CxT(k)) or (CxT(k) = 'auto')) do
  begin
    if CxT(k) = 'auto' then ai := k;
    Inc(k);
  end;
  if ai < 0 then Exit;
  stars := 0;
  d := 0;
  while not ((d = 0) and (CxIsP(k, '=') or CxIsP(k, ';') or CxIsP(k, ','))) do
  begin
    if CxTokKind[k] = CXK_EOF then CxErr('unexpected end of file in a declaration');
    if CxIsP(k, '(') or CxIsP(k, '[') or CxIsP(k, '{') then Inc(d)
    else if CxIsP(k, ')') or CxIsP(k, ']') or CxIsP(k, '}') then Dec(d)
    else if (d = 0) and CxIsP(k, '*') then Inc(stars);
    Inc(k);
  end;
  if not CxIsP(k, '=') then CxErr('"auto" needs an "=" initialiser here');
  sTmp := CxTmpN; sOut := CxOutLen; sShift := CxInsShift; sP := CxP; sCond := CxCondDepth;
  CxP := k + 1;
  CxExprAssign(txt, ty);
  CxTmpN := sTmp;
  CxOutLen := sOut + CxInsShift - sShift;
  CxP := sP;
  CxCondDepth := sCond;
  if ty.Base = '' then CxErr('cannot deduce the type of this "auto"');
  if ty.Base = '__cx_null' then ty.Base := 'int';
  Result := ty.Ptr - stars;
  if Result < 0 then CxErr('"auto *" initialised by a non-pointer');
  CxTokS[ai] := ty.Base;
end;

{ `for (decl : array)`, called just inside the "(" with the for's scope open:
  an index over the array's elements, the declared name bound to each (a
  reference binds to the element). False when this is a C for. }
var CxRangeN: Integer;

procedure CxLoopBody(isSwitch: Boolean); forward;

function CxRangeFor: Boolean;
var rp, k, c, d, ni, mark, ds, fb, fe: Integer;
    hasAuto, hasRef: Boolean;
    txt, nm, n, cnt, bTxt, eTxt, obj: AnsiString;
    ty, et, dt: TCxTy;
begin
  Result := False;
  rp := CxMatch(CxP - 1);
  c := -1;
  d := 0;
  for k := CxP to rp - 1 do
  begin
    if CxIsP(k, '(') or CxIsP(k, '[') or CxIsP(k, '{') then Inc(d)
    else if CxIsP(k, ')') or CxIsP(k, ']') or CxIsP(k, '}') then Dec(d)
    else if (d = 0) and CxIsP(k, ';') then Exit
    else if (d = 0) and CxIsP(k, ':') and (c < 0) then c := k;
  end;
  if c < 0 then Exit;
  Result := True;
  ds := CxP;
  ni := c - 1;
  if not CxIsId(ni) or (ni <= CxP) then CxErr('a range-based for needs a declaration before ":"');
  nm := CxT(ni);
  hasAuto := False;
  hasRef := False;
  for k := CxP to ni - 1 do
  begin
    if CxT(k) = 'auto' then hasAuto := True;
    if CxIsP(k, '&') or CxIsP(k, '&&') then hasRef := True;
  end;
  CxSyncLine(CxP);
  CxP := c + 1;
  mark := CxTmpN;
  CxExprComma(txt, ty);
  if CxTmpN <> mark then CxErr('a range-based for over a temporary is not supported yet');
  if CxP <> rp then CxErr('expected ")" in for');
  CxP := rp + 1;
  if ty.Arr then
  begin
    et := ty;
    Dec(et.Ptr);
    cnt := '(long)(sizeof(' + txt + ') / sizeof((' + txt + ')[0]))';
    bTxt := txt;
    eTxt := '(' + txt + ') + ' + cnt;
  end
  else if (ty.Cls >= 0) and (ty.Ptr = 0) then
  begin
    { a container: begin() and end() returning pointers }
    fb := -1;
    fe := -1;
    k := ty.Cls;
    while (k >= 0) and ((fb < 0) or (fe < 0)) do
    begin
      CxArgN := 0;
      if fb < 0 then fb := CxResolve(k, 'begin');
      CxArgN := 0;
      if fe < 0 then fe := CxResolve(k, 'end');
      k := CxClsBase[k];
    end;
    if (fb < 0) or (fe < 0) then CxErr('a range-based for over ' + ty.Base + ', which has no begin() and end()');
    if (CxFnRet[fb].Ptr = 0) or CxFnRet[fb].Ref or (CxFnRet[fe].Ptr = 0) or CxFnRet[fe].Ref or
       CxFnVirtual[fb] or CxFnVirtual[fe] then
      CxErr('a range-based for over ' + ty.Base + ' whose begin()/end() are not plain pointers is not supported yet');
    obj := CxAddrOf(txt, ty);
    bTxt := CxFnMangled[fb] + '((' + CxClsName[CxFnCls[fb]] + ' *)' + obj + ')';
    eTxt := CxFnMangled[fe] + '((' + CxClsName[CxFnCls[fe]] + ' *)' + obj + ')';
    et := CxFnRet[fb];
    Dec(et.Ptr);
  end
  else
    CxErr('a range-based for over anything but an array or a container is not supported yet');
  et.Arr := False;
  et.Ref := False;
  et.Lval := True;
  if hasAuto then
  begin
    dt := et;
    dt.Ref := hasRef;
  end
  else
  begin
    CxTyFromToks(ds, ni - 1, dt);
  end;
  dt.Arr := False;
  if (dt.Cls >= 0) and (dt.Ptr = 0) and not dt.Ref and CxClsNontrivial(dt.Cls) then
    CxErr('a range-based for copying ' + dt.Base + ' (copy constructor or destructor) is not supported yet');
  Inc(CxRangeN);
  n := AIntToStr(CxRangeN);
  CxEmit(CxTyC(et) + ' *__cxr' + n + ' = ' + bTxt + '; ' + CxTyC(et) + ' *__cxe' + n + ' = ' + eTxt +
         '; for (; __cxr' + n + ' != __cxe' + n + '; __cxr' + n + '++) { ');
  if dt.Ref then CxEmit(CxTyC(dt) + ' ' + nm + ' = __cxr' + n + '; ')
  else CxEmit(CxTyC(dt) + ' ' + nm + ' = *__cxr' + n + '; ');
  CxAddVar(nm, dt);
  Inc(CxDepth); CxLoopBody(False); CxPopScope;
  CxEmit(CxDtorsAbove(CxDepth - 1) + '} } ');
  CxPopScope;
end;

procedure CxDeclStmt;
var st, tyEnd, i, ni, d, f, e, declEnd, tmark, omark, oshift, autoPtr, autoIdx: Integer;
    t, it, it2: TCxTy;
    isClass, isStatic: Boolean;
    ctxt, itxt, nm, args, specC: AnsiString;
begin
  st := CxP;
  isStatic := False;
  autoPtr := CxAutoDeduce(st, autoIdx);
  { the specifiers and base type: up to the first declarator }
  while True do
  begin
    if CxIsId(CxP) and (CxIsQualKw(CxT(CxP)) or CxIsBuiltinTypeKw(CxT(CxP)) or (CxP = autoIdx)) then
    begin
      if CxT(CxP) = 'static' then isStatic := True;
      Inc(CxP);
    end
    else if CxIsId(CxP) and ((CxT(CxP) = 'struct') or (CxT(CxP) = 'union') or (CxT(CxP) = 'enum') or
            (CxT(CxP) = 'class')) then
    begin
      Inc(CxP);
      if CxIsId(CxP) then Inc(CxP);
      if CxIsP(CxP, '{') then CxP := CxMatch(CxP) + 1;
    end
    else if CxIsId(CxP) and (CxIsTypeName(CxT(CxP)) or (CxClsIdx(CxT(CxP)) >= 0) or
            (CxTagIdx(CxT(CxP)) >= 0)) and
            not ((CxP > st) and CxIsId(CxP - 1) and not CxIsQualKw(CxT(CxP - 1)) and
                 ((CxIsTypeName(CxT(CxP - 1)) or (CxClsIdx(CxT(CxP - 1)) >= 0)) or
                  (CxIsBuiltinTypeKw(CxT(CxP - 1)) and not (CxT(CxP - 1) = 'struct')))) then
      Inc(CxP)
    else Break;
  end;
  tyEnd := CxP - 1;
  specC := CxDeclC(st, tyEnd, -1, '');
  for i := 1 to autoPtr do specC := specC + ' *';
  CxSyncLine(st);
  { declarators }
  while True do
  begin
    tmark := CxTmpN;
    omark := CxOutLen;
    oshift := CxInsShift;
    i := CxP;
    { the declarator up to "=", "(", "," or ";" at depth 0 -- a function-pointer
      declarator's own parens are kept }
    d := 0;
    while True do
    begin
      if (d = 0) and (CxIsP(CxP, '=') or CxIsP(CxP, ',') or CxIsP(CxP, ';')) then Break;
      if (d = 0) and CxIsP(CxP, '(') and (CxP > i) and CxIsId(CxP - 1) then Break;
      if CxIsP(CxP, '(') or CxIsP(CxP, '[') then Inc(d)
      else if CxIsP(CxP, ')') or CxIsP(CxP, ']') then Dec(d);
      if CxTokKind[CxP] = CXK_EOF then CxErr('unexpected end of file in a declaration');
      Inc(CxP);
    end;
    declEnd := CxP - 1;
    ni := CxDeclaratorName(i, declEnd);
    if ni < 0 then CxErr('a declaration with no name');
    nm := CxT(ni);
    CxTyFromToks(st, tyEnd, t);
    t.Ptr := t.Ptr + autoPtr;
    for e := i to ni - 1 do
      if CxIsP(e, '*') then Inc(t.Ptr)
      else if CxIsP(e, '&') then t.Ref := True;
    if CxIsP(ni + 1, '[') then
    begin
      Inc(t.Ptr);   { an array decays for our purposes }
      t.Arr := True;
    end;
    isClass := (t.Cls >= 0) and (t.Ptr = 0) and not t.Ref;
    ctxt := specC + ' ' + CxDeclC(i, declEnd, -1, '');
    if CxIsElemArr(t) and (CxClsNeedsCtor(t.Cls) or CxClsNeedsDtor(t.Cls)) then
    begin
      { an array of objects: each element constructed in order (from the
        brace list, then by the default constructor), destroyed in reverse at
        scope exit }
      if CxIsP(CxMatch(ni + 1) + 1, '[') then
        CxErr('a multi-dimensional array of ' + t.Base + ' is not supported yet');
      if isStatic then CxErr('a static array of ' + t.Base + ' is not supported yet');
      e := 0;
      args := '';
      if CxIsP(CxP, '=') then
      begin
        Inc(CxP);
        if not CxIsP(CxP, '{') then CxErr('an array of ' + t.Base + ' needs a brace initialiser');
        Inc(CxP);
        while not CxIsP(CxP, '}') do
        begin
          if CxIsP(CxP, '{') then CxErr('a nested brace initialiser of ' + t.Base + ' is not supported yet');
          CxExprAssign(itxt, it);
          if CxIsObj(it) and CxIsBaseOf(t.Cls, it.Cls) then
            args := args + CxObjInitFrom('&' + nm + '[' + AIntToStr(e) + ']', t.Cls, itxt, it) + '; '
          else
          begin
            CxArgN := 0;
            CxSetArg(0, itxt, it);
            CxArgN := 1;
            f := CxResolve(t.Cls, 'ctor');
            if f < 0 then CxErr('no constructor of ' + t.Base + ' converts this initialiser');
            args := args + CxFnMangled[f] + '(&' + nm + '[' + AIntToStr(e) + '], ' + CxCallArgs(f) + '); ';
          end;
          Inc(e);
          if CxIsP(CxP, ',') then Inc(CxP)
          else if not CxIsP(CxP, '}') then CxErr('expected "," or "}" in an array initialiser');
        end;
        Inc(CxP);
        if CxIsP(ni + 2, ']') then ctxt := specC + ' ' + nm + '[' + AIntToStr(e) + ']';
      end
      else if CxIsP(ni + 2, ']') then
        CxErr('an array of ' + t.Base + ' with no size and no initialiser');
      CxEmit(ctxt + '; ' + args);
      if CxClsNeedsCtor(t.Cls) then
      begin
        CxArgN := 0;
        f := CxResolve(t.Cls, 'ctor');
        if f >= 0 then
        begin
          Inc(CxTmpSeq);
          itxt := '__cxi' + AIntToStr(CxTmpSeq);
          CxEmit('for (long ' + itxt + ' = ' + AIntToStr(e) + '; ' + itxt + ' < (long)(sizeof(' + nm +
                 ') / sizeof(' + nm + '[0])); ' + itxt + '++) ' + CxFnMangled[f] + '(&' + nm + '[' +
                 itxt + ']); ');
        end
        else if e = 0 then CxErr(t.Base + ' has no default constructor');
      end;
      CxAddVar(nm, t);
      CxFlushDeclTemps(tmark, omark + CxInsShift - oshift);
      if CxIsP(CxP, ',') then begin Inc(CxP); Continue; end;
      if CxIsP(CxP, ';') then begin Inc(CxP); Break; end;
      CxErr('expected "," or ";" in a declaration, found "' + CxT(CxP) + '"');
    end;
    if isClass and isStatic and (CxClsNeedsCtor(t.Cls) or CxClsNeedsDtor(t.Cls)) then
      CxErr('a static local of class ' + t.Base + ' is not supported yet');
    if isClass then
    begin
      { `C x;` `C x(args);` `C x = C(args);` `C x = y;` }
      if CxIsP(CxP, '=') and CxIsP(CxP + 1, '{') and not CxClsNeedsCtor(t.Cls) and
         not CxClsNeedsDtor(t.Cls) then
      begin
        { an aggregate: the C brace initialiser as written }
        e := CxMatch(CxP + 1);
        CxEmit(ctxt + ' = ');
        CxEmitRaw(CxP + 1, e);
        CxEmit('; ');
        CxP := e + 1;
        CxAddVar(nm, t);
        if CxIsP(CxP, ',') then begin Inc(CxP); Continue; end;
        if CxIsP(CxP, ';') then begin Inc(CxP); Break; end;
        CxErr('expected "," or ";" in a declaration, found "' + CxT(CxP) + '"');
      end;
      CxEmit(ctxt + '; ');
      if CxIsP(CxP, '(') then
      begin
        CxParseArgs;
        if (CxArgN = 1) and CxIsObj(CxArgTy[0]) and CxIsBaseOf(t.Cls, CxArgTy[0].Cls) then
          CxEmit(CxObjInitFrom('&' + nm, t.Cls, CxArgText[0], CxArgTy[0]) + '; ')
        else
        begin
          f := CxResolve(t.Cls, 'ctor');
          if f < 0 then CxErr('no constructor of ' + t.Base + ' takes these arguments');
          args := CxCallArgs(f);
          if args <> '' then args := ', ' + args;
          CxEmit(CxFnMangled[f] + '(&' + nm + args + '); ');
        end;
      end
      else if CxIsP(CxP, '=') then
      begin
        Inc(CxP);
        if CxIsP(CxP, '{') then CxErr('brace initialisation of a class is not supported yet');
        CxExprAssign(itxt, it);
        if CxIsObj(it) and CxIsBaseOf(t.Cls, it.Cls) then
          CxEmit(CxObjInitFrom('&' + nm, t.Cls, itxt, it) + '; ')
        else
        begin
          { a converting constructor }
          CxArgN := 1;
          if Length(CxArgText) < 1 then
          begin
            SetLength(CxArgText, 16);
            SetLength(CxArgTy, 16);
            SetLength(CxArgLval, 16);
          end;
          CxArgText[0] := itxt;
          CxArgTy[0] := it;
          CxArgLval[0] := False;
          f := CxResolve(t.Cls, 'ctor');
          if f < 0 then CxErr('no constructor of ' + t.Base + ' converts this initialiser');
          CxEmit(CxFnMangled[f] + '(&' + nm + ', ' + CxCallArgs(f) + '); ');
        end;
      end
      else if CxClsNeedsCtor(t.Cls) then
      begin
        CxArgN := 0;
        f := CxResolve(t.Cls, 'ctor');
        if f < 0 then CxErr(t.Base + ' has no default constructor');
        CxEmit(CxFnMangled[f] + '(&' + nm + '); ');
      end;
      CxAddVar(nm, t);
    end
    else
    begin
      CxEmit(ctxt);
      if t.Ref then
      begin
        if not CxIsP(CxP, '=') then CxErr('a reference needs an initialiser');
        Inc(CxP);
        CxExprAssign(itxt, it);
        it2 := t;
        it2.Ref := False;
        CxUpcastTo(itxt, it, it2);
        CxEmit(' = &(' + itxt + ')');
      end
      else if CxIsP(CxP, '=') then
      begin
        Inc(CxP);
        if CxIsP(CxP, '{') then
        begin
          e := CxMatch(CxP);
          CxEmit(' = ');
          CxEmitRaw(CxP, e);
          CxP := e + 1;
        end
        else
        begin
          CxExprAssign(itxt, it);
          if CxIsObj(it) and not CxIsObj(t) then CxConvObj(itxt, it, t);
          CxUpcastTo(itxt, it, t);
          if (t.Cls >= 0) and (it.Cls >= 0) and (t.Ptr > 0) and (t.Ptr = it.Ptr) and (t.Cls <> it.Cls) then
            itxt := '(' + CxTyC(t) + ')(' + itxt + ')';
          CxEmit(' = ' + itxt);
        end;
      end
      else if CxIsP(CxP, '(') then
      begin
        { `int x(5);` }
        Inc(CxP);
        CxExprComma(itxt, it);
        if not CxIsP(CxP, ')') then CxErr('expected ")"');
        Inc(CxP);
        CxEmit(' = ' + itxt);
      end;
      CxEmit('; ');
      CxAddVar(nm, t);
    end;
    CxFlushDeclTemps(tmark, omark + CxInsShift - oshift);
    if CxIsP(CxP, ',') then begin Inc(CxP); Continue; end;
    if CxIsP(CxP, ';') then begin Inc(CxP); Break; end;
    CxErr('expected "," or ";" in a declaration, found "' + CxT(CxP) + '"');
  end;
end;

function CxStmtIsDecl: Boolean;
var s: AnsiString;
begin
  Result := False;
  if not CxIsId(CxP) then Exit;
  s := CxT(CxP);
  if CxIsQualKw(s) and (s <> 'inline') then begin Result := True; Exit; end;
  if (s = 'auto') and CxIsId(CxP + 1) or (s = 'auto') and (CxIsP(CxP + 1, '*') or CxIsP(CxP + 1, '&')) then
  begin
    Result := True;
    Exit;
  end;
  if CxIsBuiltinTypeKw(s) then
  begin
    Result := not CxIsP(CxP + 1, '(');
    Exit;
  end;
  if (s = 'struct') or (s = 'union') or (s = 'enum') or (s = 'class') then begin Result := True; Exit; end;
  if CxIsTypeName(s) or (CxClsIdx(s) >= 0) or (CxTagIdx(s) >= 0) then
    Result := (CxIsId(CxP + 1) or CxIsP(CxP + 1, '*') or CxIsP(CxP + 1, '&')) and
              (CxFindVar(s) < 0);
end;

procedure CxExprStmt;
var txt, decls, dtors: AnsiString;
    ty: TCxTy;
    mark: Integer;
begin
  CxSyncLine(CxP);
  mark := CxTmpN;
  CxExprComma(txt, ty);
  if not CxIsP(CxP, ';') then CxErr('expected ";" after an expression, found "' + CxT(CxP) + '"');
  Inc(CxP);
  CxTmpCollect(mark, decls, dtors);
  if (decls = '') and (dtors = '') then CxEmit(txt + '; ')
  else CxEmit('{ ' + decls + txt + '; ' + dtors + '} ');
end;

procedure CxCondExpr(isSwitch: Boolean);
var txt: AnsiString;
    ty, want: TCxTy;
    mark: Integer;
begin
  if not CxIsP(CxP, '(') then CxErr('expected "("');
  Inc(CxP);
  mark := CxTmpN;
  CxExprComma(txt, ty);
  if CxIsObj(ty) then
  begin
    CxTyClear(want);
    if isSwitch then want.Base := 'int' else want.Base := '_Bool';
    CxConvObj(txt, ty, want);
  end;
  if not CxIsP(CxP, ')') then CxErr('expected ")"');
  Inc(CxP);
  CxEmit('(' + CxCondWrap(txt, mark, isSwitch) + ') ');
end;

procedure CxLoopBody(isSwitch: Boolean);
begin
  if CxLoopN >= Length(CxLoopDepth) then
  begin
    SetLength(CxLoopDepth, CxLoopN * 2 + 16);
    SetLength(CxLoopIsSwitch, CxLoopN * 2 + 16);
  end;
  CxLoopDepth[CxLoopN] := CxDepth;
  CxLoopIsSwitch[CxLoopN] := isSwitch;
  Inc(CxLoopN);
  CxStmt;
  Dec(CxLoopN);
end;

procedure CxStmt;
var s, txt, d, rdecl, rdtor, rinit, rpost, rc: AnsiString;
    ty, rt: TCxTy;
    e, k, st, vi: Integer;
begin
  s := CxT(CxP);
  if CxTokKind[CxP] = CXK_MARK then begin Inc(CxP); Exit; end;
  if CxIsP(CxP, '{') then begin CxBlock; Exit; end;
  if CxIsP(CxP, ';') then begin CxSyncLine(CxP); CxEmitTok(';'); Inc(CxP); Exit; end;
  if CxIsId(CxP) then
  begin
    if s = 'if' then
    begin
      CxSyncLine(CxP);
      CxEmitTok('if');
      Inc(CxP);
      CxCondExpr(False);
      Inc(CxDepth); CxStmt; CxPopScope;
      if CxT(CxP) = 'else' then
      begin
        CxSyncLine(CxP);
        CxEmitTok('else');
        Inc(CxP);
        Inc(CxDepth); CxStmt; CxPopScope;
      end;
      Exit;
    end;
    if (s = 'while') or (s = 'switch') then
    begin
      CxSyncLine(CxP);
      CxEmitTok(s);
      Inc(CxP);
      CxCondExpr(s = 'switch');
      Inc(CxDepth); CxLoopBody(s = 'switch'); CxPopScope;
      Exit;
    end;
    if s = 'do' then
    begin
      CxSyncLine(CxP);
      CxEmitTok('do');
      Inc(CxP);
      Inc(CxDepth); CxLoopBody(False); CxPopScope;
      if CxT(CxP) <> 'while' then CxErr('expected "while" after a do body');
      CxEmitTok('while');
      Inc(CxP);
      CxCondExpr(False);
      if not CxIsP(CxP, ';') then CxErr('expected ";"');
      Inc(CxP);
      CxEmitTok(';');
      Exit;
    end;
    if s = 'for' then
    begin
      CxSyncLine(CxP);
      Inc(CxP);
      if not CxIsP(CxP, '(') then CxErr('expected "(" after for');
      Inc(CxP);
      Inc(CxDepth);
      CxEmit('{ ');
      if CxRangeFor then Exit;
      { the init clause in its own scope, so `for (int i...)` lowers as C99 }
      if CxIsP(CxP, ';') then Inc(CxP)
      else if CxStmtIsDecl then CxDeclStmt
      else CxExprStmt;
      CxEmit('for (; ');
      if not CxIsP(CxP, ';') then
      begin
        k := CxTmpN;
        CxExprComma(txt, ty);
        CxEmit(CxCondWrap(txt, k, False));
      end;
      if not CxIsP(CxP, ';') then CxErr('expected ";" in for');
      Inc(CxP);
      CxEmit('; ');
      if not CxIsP(CxP, ')') then
      begin
        k := CxTmpN;
        CxExprComma(txt, ty);
        CxTmpCollect(k, rdecl, rdtor);
        if (rdecl = '') and (rdtor = '') then CxEmit(txt)
        else CxEmit('({ ' + rdecl + txt + '; ' + rdtor + '})');
      end;
      if not CxIsP(CxP, ')') then CxErr('expected ")" in for');
      Inc(CxP);
      CxEmit(') ');
      Inc(CxDepth); CxLoopBody(False); CxPopScope;
      d := CxDtorsAbove(CxDepth - 1);
      CxEmit(d + '} ');
      CxPopScope;
      Exit;
    end;
    if s = 'return' then
    begin
      CxSyncLine(CxP);
      Inc(CxP);
      d := CxDtorsAbove(0);
      if CxCurIsDtor then
      begin
        if not CxIsP(CxP, ';') then CxErr('a destructor returns no value');
        Inc(CxP);
        CxEmit(d + 'goto __cx_dt_end; ');
        Exit;
      end;
      if CxIsP(CxP, ';') then
      begin
        Inc(CxP);
        CxEmit('{ ' + d + 'return; } ');
        Exit;
      end;
      st := CxP;
      k := CxTmpN;
      CxExprComma(txt, ty);
      if not CxIsP(CxP, ';') then CxErr('expected ";" after return');
      Inc(CxP);
      CxTyClear(rt);
      if CxCurFn >= 0 then rt := CxFnRet[CxCurFn];
      if CxIsObj(ty) and not CxIsObj(rt) and not rt.Ref and (rt.Base <> '') and (rt.Base <> 'void') then
        CxConvObj(txt, ty, rt);
      if (rt.Cls >= 0) and (rt.Ptr = 0) and not rt.Ref and CxClsNontrivial(rt.Cls) then
      begin
        { a non-trivial class by value: a named local is returned in place
          (NRVO -- not destroyed here), a temporary is elided, anything else
          is copied }
        rc := CxClsName[rt.Cls];
        rinit := '';
        rpost := '';
        vi := -1;
        if (CxP = st + 2) and CxIsId(st) then vi := CxFindVar(CxT(st));
        if (vi >= 0) and (CxVarDepth[vi] >= 1) and not CxVarTy[vi].Ref and
           (CxVarTy[vi].Cls = rt.Cls) and (CxVarTy[vi].Ptr = 0) then
        begin
          rinit := ' = ' + CxVarName[vi];
          d := CxDtorsAboveExcept(0, vi);
        end
        else if (ty.Tmp >= 0) and (ty.Cls = rt.Cls) then
        begin
          CxTmpLive[ty.Tmp] := False;
          rinit := ' = ' + CxTmpRaw[ty.Tmp];
        end
        else
          rpost := CxCopyExpr('&__cx_rv', rt.Cls, CxAddrOf(txt, ty)) + '; ';
        CxTmpCollect(k, rdecl, rdtor);
        CxEmit('{ ' + rdecl + rc + ' __cx_rv' + rinit + '; ' + rpost + rdtor + d + 'return __cx_rv; } ');
        Exit;
      end;
      CxTmpCollect(k, rdecl, rdtor);
      d := rdtor + d;
      if rt.Ref then
      begin
        txt := '&(' + txt + ')';
      end
      else if (rt.Cls >= 0) and (rt.Ptr > 0) and (ty.Cls >= 0) and (ty.Cls <> rt.Cls) then
        txt := '(' + CxTyC(rt) + ')(' + txt + ')';
      if (d = '') and (rdecl = '') then CxEmit('return ' + txt + '; ')
      else if (CxCurFn >= 0) and (CxFnRetC[CxCurFn] = 'void') then
        CxEmit('{ ' + rdecl + txt + '; ' + d + 'return; } ')
      else
        CxEmit('{ ' + rdecl + CxFnRetC[CxCurFn] + ' __cx_rv = ' + txt + '; ' + d + 'return __cx_rv; } ');
      Exit;
    end;
    if (s = 'break') or (s = 'continue') then
    begin
      CxSyncLine(CxP);
      Inc(CxP);
      if not CxIsP(CxP, ';') then CxErr('expected ";"');
      Inc(CxP);
      d := '';
      { the innermost loop (for continue) or loop/switch (for break) }
      k := CxLoopN - 1;
      if s = 'continue' then
        while (k >= 0) and CxLoopIsSwitch[k] do Dec(k);
      if k >= 0 then d := CxDtorsAbove(CxLoopDepth[k]);
      if d = '' then CxEmit(s + '; ') else CxEmit('{ ' + d + s + '; } ');
      Exit;
    end;
    if s = 'goto' then
    begin
      if CxDtorsAbove(0) <> '' then CxErr('goto past a destructor is not supported yet');
      CxSyncLine(CxP);
      CxEmitRaw(CxP, CxP + 2);
      CxP := CxP + 3;
      Exit;
    end;
    if (s = 'case') or (s = 'default') then
    begin
      e := CxP;
      while not CxIsP(e, ':') do Inc(e);
      CxEmitRaw(CxP, e);
      CxP := e + 1;
      Exit;
    end;
    if (s = 'try') or (s = 'throw') or (s = 'catch') then CxErr('exceptions are not supported yet');
    if s = 'template' then CxErr('"template" is not supported yet');
    if (s = 'asm') or (s = '__asm__') or (s = '__asm') or (s = 'typedef') then
    begin
      e := CxP;
      while not CxIsP(e, ';') do
      begin
        if CxIsP(e, '(') or CxIsP(e, '{') then e := CxMatch(e);
        Inc(e);
      end;
      if s = 'typedef' then CxAddTypeName(CxT(CxDeclNameIdx(CxP + 1, e - 1)));
      CxEmitRaw(CxP, e);
      CxP := e + 1;
      Exit;
    end;
    { a label }
    if CxIsP(CxP + 1, ':') and not CxIsP(CxP + 1, '::') then
    begin
      CxEmitRaw(CxP, CxP + 1);
      CxP := CxP + 2;
      Exit;
    end;
    if (s = 'delete') then begin CxExprStmt; Exit; end;
    if CxStmtIsDecl then begin CxDeclStmt; Exit; end;
  end;
  CxExprStmt;
end;

{ ---- function bodies ------------------------------------------------------------- }

procedure CxBeginFn(f: Integer);
var k: Integer;
begin
  CxVarN := 0;
  CxDepth := 0;
  CxLoopN := 0;
  CxCurFn := f;
  CxCurCls := CxFnCls[f];
  CxCurIsDtor := CxFnName[f] = 'dtor';
  for k := 0 to CxFnNParam[f] - 1 do
    CxAddVar(CxParName[CxFnParam0[f] + k], CxParTy[CxFnParam0[f] + k]);
  CxDepth := 1;
end;

procedure CxEndFn;
begin
  CxCurFn := -1;
  CxCurCls := -1;
  CxCurIsDtor := False;
  CxVarN := 0;
end;

{ the base-class and member initialisation of a constructor of class c, from
  the init list in tokens a..b (empty when a > b) }
function CxCtorInits(c, a, b: Integer): AnsiString;
var i, e, f, fi, bc, mark: Integer;
    nm, args, decls, dtors: AnsiString;
    baseDone: Boolean;
    inited: array of Boolean;
    save: Integer;
    itxt: AnsiString;
    ity: TCxTy;
begin
  Result := '';
  mark := CxTmpN;
  baseDone := False;
  SetLength(inited, CxFldN + 1);
  for i := 0 to CxFldN do inited[i] := False;
  bc := CxClsBase[c];
  { the base first, whatever its place in the list }
  i := a;
  while i <= b do
  begin
    nm := CxT(i);
    if not CxIsP(i + 1, '(') then CxErr('expected "(" in a constructor initialiser list');
    e := CxMatch(i + 1);
    if (bc >= 0) and (nm = CxClsName[bc]) then
    begin
      save := CxP;
      CxP := i + 1;
      CxParseArgs;
      CxP := save;
      if (CxArgN = 1) and CxIsObj(CxArgTy[0]) and CxIsBaseOf(bc, CxArgTy[0].Cls) then
        Result := Result + CxObjInitFrom('(' + nm + ' *)this', bc, CxArgText[0], CxArgTy[0]) + '; '
      else
      begin
        f := CxResolve(bc, 'ctor');
        if f < 0 then CxErr('no constructor of ' + nm + ' takes these arguments');
        args := CxCallArgs(f);
        if args <> '' then args := ', ' + args;
        Result := Result + CxFnMangled[f] + '((' + nm + ' *)this' + args + '); ';
      end;
      baseDone := True;
    end;
    i := e + 1;
    if CxIsP(i, ',') then Inc(i);
  end;
  if (bc >= 0) and not baseDone and CxClsNeedsCtor(bc) then
  begin
    CxArgN := 0;
    f := CxResolve(bc, 'ctor');
    if f < 0 then CxErr(CxClsName[bc] + ' has no default constructor');
    Result := Result + CxFnMangled[f] + '((' + CxClsName[bc] + ' *)this); ';
  end;
  if CxClsHasVt[c] then Result := Result + 'this->__vptr = ' + CxClsName[c] + '__vtbl; ';
  { members in the list }
  i := a;
  while i <= b do
  begin
    nm := CxT(i);
    if not ((bc >= 0) and (nm = CxClsName[bc])) and (CxFindField(c, nm) < 0) and
       (CxFindField(c, '__b_' + nm) >= 0) then
      nm := '__b_' + nm;
    e := CxMatch(i + 1);
    if not ((bc >= 0) and (nm = CxClsName[bc])) then
    begin
      fi := CxFindField(c, nm);
      if (fi < 0) or (CxFldCls[fi] <> c) then CxErr(nm + ' is not a member of ' + CxClsName[c]);
      inited[fi] := True;
      if CxIsElemArr(CxFldTy[fi]) then
        CxErr('an array member (' + nm + ') in a constructor initialiser list is not supported yet');
      save := CxP;
      CxP := i + 1;
      CxParseArgs;
      CxP := save;
      if (CxFldTy[fi].Cls >= 0) and (CxFldTy[fi].Ptr = 0) and not CxFldTy[fi].Ref and
         (CxArgN = 1) and CxIsObj(CxArgTy[0]) and CxIsBaseOf(CxFldTy[fi].Cls, CxArgTy[0].Cls) then
        Result := Result + CxObjInitFrom('&this->' + nm, CxFldTy[fi].Cls, CxArgText[0], CxArgTy[0]) + '; '
      else if (CxFldTy[fi].Cls >= 0) and (CxFldTy[fi].Ptr = 0) and not CxFldTy[fi].Ref and
         CxClsNeedsCtor(CxFldTy[fi].Cls) then
      begin
        f := CxResolve(CxFldTy[fi].Cls, 'ctor');
        if f < 0 then CxErr('no constructor of ' + CxFldTy[fi].Base + ' takes these arguments');
        args := CxCallArgs(f);
        if args <> '' then args := ', ' + args;
        Result := Result + CxFnMangled[f] + '(&this->' + nm + args + '); ';
      end
      else if CxFldTy[fi].Ref then
        Result := Result + 'this->' + nm + ' = &(' + CxArgText[0] + '); '
      else if CxArgN = 1 then
        Result := Result + 'this->' + nm + ' = ' + CxArgText[0] + '; '
      else if CxArgN = 0 then
        Result := Result + 'memset(&this->' + nm + ', 0, sizeof(this->' + nm + ')); ';
    end;
    i := e + 1;
    if CxIsP(i, ',') then Inc(i);
  end;
  { members not in the list with a default member initialiser }
  for fi := 0 to CxFldN - 1 do
    if (CxFldCls[fi] = c) and not inited[fi] and (CxFldInitA[fi] >= 0) then
    begin
      inited[fi] := True;
      nm := CxFldName[fi];
      save := CxP;
      CxP := CxFldInitA[fi];
      CxExprAssign(itxt, ity);
      if CxP <> CxFldInitB[fi] + 1 then CxErr('a default member initialiser of ' + nm + ' is not supported yet');
      CxP := save;
      if CxIsElemArr(CxFldTy[fi]) then
        CxErr('a default member initialiser of an array (' + nm + ') is not supported yet')
      else if (CxFldTy[fi].Cls >= 0) and (CxFldTy[fi].Ptr = 0) and not CxFldTy[fi].Ref then
      begin
        if not (CxIsObj(ity) and CxIsBaseOf(CxFldTy[fi].Cls, ity.Cls)) then
          CxErr('a default member initialiser of class ' + CxFldTy[fi].Base + ' needs an object of it');
        Result := Result + CxObjInitFrom('&this->' + nm, CxFldTy[fi].Cls, itxt, ity) + '; ';
      end
      else if CxFldTy[fi].Ref then
        Result := Result + 'this->' + nm + ' = &(' + itxt + '); '
      else
        Result := Result + 'this->' + nm + ' = ' + itxt + '; ';
    end;
  { class members not in the list: their default constructors }
  for fi := 0 to CxFldN - 1 do
    if (CxFldCls[fi] = c) and not inited[fi] and CxFldElemObj(fi) and CxClsNeedsCtor(CxFldTy[fi].Cls) then
    begin
      CxArgN := 0;
      f := CxResolve(CxFldTy[fi].Cls, 'ctor');
      if f < 0 then CxErr(CxFldTy[fi].Base + ' has no default constructor');
      Result := Result + CxEach('this->' + CxFldName[fi], CxFldTy[fi], CxFnMangled[f] + '(@);', False) + ' ';
    end;
  CxTmpCollect(mark, decls, dtors);
  Result := decls + Result + dtors;
end;

{ what a destructor of class c does after its body: members, then the base }
function CxDtorTail(c: Integer): AnsiString;
var fi: Integer;
begin
  Result := '';
  for fi := CxFldN - 1 downto 0 do
    if (CxFldCls[fi] = c) and CxFldElemObj(fi) and CxClsNeedsDtor(CxFldTy[fi].Cls) then
      Result := Result + CxEach('this->' + CxFldName[fi], CxFldTy[fi],
                                CxDtorName(CxFldTy[fi].Cls) + '(@);', True) + ' ';
  if (CxClsBase[c] >= 0) and CxClsNeedsDtor(CxClsBase[c]) then
    Result := Result + CxDtorName(CxClsBase[c]) + '((' + CxClsName[CxClsBase[c]] + ' *)this); ';
end;

{ emit the definition of function f whose body (a braced block) starts at token bodyAt;
  initA..initB is a constructor's init list (initA > initB: none) }
procedure CxEmitFnDef(f, bodyAt, initA, initB: Integer; isStatic: Boolean);
var c: Integer;
    pre: AnsiString;
begin
  c := CxFnCls[f];
  CxBeginFn(f);
  CxSyncLine(bodyAt);
  if isStatic then CxEmit('static ');
  CxEmit(CxFnRetC[f] + ' ' + CxFnMangled[f] + '(' + CxFnParamsC(f) + ') ');
  CxP := bodyAt;
  if (c >= 0) and (CxFnName[f] = 'ctor') then
  begin
    pre := CxCtorInits(c, initA, initB);
    CxEmit('{ ' + pre);
    CxBlock;
    CxEmit('} ');
  end
  else if (c >= 0) and (CxFnName[f] = 'dtor') then
  begin
    pre := '';
    if CxClsHasVt[c] then pre := 'this->__vptr = ' + CxClsName[c] + '__vtbl; ';
    CxEmit('{ ' + pre);
    CxBlock;
    CxEmit(' __cx_dt_end: ; ' + CxDtorTail(c) + '} ');
  end
  else
    CxBlock;
  CxEndFn;
end;

{ ---- file scope ------------------------------------------------------------------ }

{ the end of the file-scope item starting at a: its ";" or, for a function
  definition, its closing brace }
function CxItemEnd(a: Integer): Integer;
var i, d: Integer;
    sawParen, sawEq, aggregate: Boolean;
begin
  i := a;
  d := 0;
  sawParen := False;
  sawEq := False;
  aggregate := False;
  while i < CxTokN do
  begin
    if CxTokKind[i] = CXK_EOF then begin Result := i - 1; Exit; end;
    if CxIsP(i, '(') then
    begin
      sawParen := True;
      i := CxMatch(i);
    end
    else if CxIsP(i, '[') then i := CxMatch(i)
    else if CxIsP(i, '=') then sawEq := True
    else if CxIsId(i) and ((CxT(i) = 'struct') or (CxT(i) = 'class') or (CxT(i) = 'union') or
            (CxT(i) = 'enum')) and not sawParen then aggregate := True
    else if CxIsP(i, '{') then
    begin
      if sawParen and not sawEq and not aggregate then
      begin
        Result := CxMatch(i);
        Exit;
      end;
      i := CxMatch(i);
    end
    else if CxIsP(i, ';') then begin Result := i; Exit; end;
    Inc(i);
  end;
  Result := CxTokN - 1;
end;

{ harvest typedef names and tags from a C item (any file) }
procedure CxHarvest(a, b: Integer);
var i, ni: Integer;
begin
  for i := a to b - 1 do
    if CxIsId(i) and ((CxT(i) = 'struct') or (CxT(i) = 'union') or (CxT(i) = 'enum')) and CxIsId(i + 1) then
      CxAddTag(CxT(i), CxT(i + 1));
  if (CxT(a) = 'typedef') or ((CxT(a) = '__extension__') and (CxT(a + 1) = 'typedef')) then
  begin
    { the declared names: after the last closing brace at depth 0 (a struct body) or
      in the whole item, each declarator separated by "," }
    i := b - 1;
    ni := CxDeclNameIdx(a, i);
    if ni >= 0 then CxAddTypeName(CxT(ni));
    { `typedef struct x x, *px;` -- the others }
    for i := a to b - 1 do
      if CxIsP(i, ',') and CxIsId(i + 1) then
        if not CxIsP(i + 2, '(') then CxAddTypeName(CxT(i + 1));
  end;
end;

{ ---- classes -------------------------------------------------------------------- }

var
  { methods defined in a class body, lowered after the struct }
  CxPendFn: array of Integer;
  CxPendBody: array of Integer;
  CxPendInitA: array of Integer;
  CxPendInitB: array of Integer;
  CxPendN: Integer;

procedure CxAddPend(f, body, ia, ib: Integer);
begin
  if CxPendN >= Length(CxPendFn) then
  begin
    SetLength(CxPendFn, CxPendN * 2 + 32);
    SetLength(CxPendBody, CxPendN * 2 + 32);
    SetLength(CxPendInitA, CxPendN * 2 + 32);
    SetLength(CxPendInitB, CxPendN * 2 + 32);
  end;
  CxPendFn[CxPendN] := f;
  CxPendBody[CxPendN] := body;
  CxPendInitA[CxPendN] := ia;
  CxPendInitB[CxPendN] := ib;
  Inc(CxPendN);
end;

procedure CxAddVt(c, slot, f: Integer);
var i: Integer;
begin
  for i := 0 to CxVtN - 1 do
    if (CxVtCls[i] = c) and (CxVtSlot[i] = slot) then
    begin
      CxVtFn[i] := f;
      Exit;
    end;
  if CxVtN >= Length(CxVtCls) then
  begin
    SetLength(CxVtCls, CxVtN * 2 + 32);
    SetLength(CxVtSlot, CxVtN * 2 + 32);
    SetLength(CxVtFn, CxVtN * 2 + 32);
  end;
  CxVtCls[CxVtN] := c;
  CxVtSlot[CxVtN] := slot;
  CxVtFn[CxVtN] := f;
  Inc(CxVtN);
end;

function CxVtSlots(c: Integer): Integer;
var i: Integer;
begin
  Result := 0;
  for i := 0 to CxVtN - 1 do
    if (CxVtCls[i] = c) and (CxVtSlot[i] + 1 > Result) then Result := CxVtSlot[i] + 1;
end;

function CxVtAt(c, slot: Integer): Integer;
var i: Integer;
begin
  Result := -1;
  for i := 0 to CxVtN - 1 do
    if (CxVtCls[i] = c) and (CxVtSlot[i] = slot) then begin Result := CxVtFn[i]; Exit; end;
end;

{ mangled names: overloaded names get their signature }
procedure CxSetMangled(f: Integer);
var c: Integer;
    base: AnsiString;
begin
  c := CxFnCls[f];
  if c >= 0 then
  begin
    if CxFnName[f] = 'ctor' then base := CxClsName[c] + '__ct'
    else if CxFnName[f] = 'dtor' then base := CxClsName[c] + '__dt'
    else base := CxClsName[c] + '__' + CxFnName[f];
  end
  else base := CxFnName[f];
  if (CxFnName[f] <> 'main') and not CxFnExternC[f] and (CxCountOverloads(c, CxFnName[f]) > 1) then
    base := base + '__' + CxFnSig[f];
  CxFnMangled[f] := base;
end;

{ a method declaration or definition inside a class body: tokens a..b is the
  member (its ";" or body excluded at b+1) }
function CxClassMethod(c, a, b, bodyAt: Integer; var initA, initB: Integer): Integer;
var i, lp, rp, nameAt, f, ex, k: Integer;
    nm: AnsiString;
    isVirt, isPure, isDtor, isCtor: Boolean;
begin
  isVirt := False;
  for i := a to b do
    if CxT(i) = 'virtual' then isVirt := True;
  lp := -1;
  for i := a to b do
    if (lp < 0) and CxIsP(i, '(') then lp := i;
  nameAt := lp - 1;
  nm := CxT(nameAt);
  if CxOperatorAt(a, b, lp, nm, nameAt) then ;
  rp := CxMatch(lp);
  isDtor := CxIsP(nameAt - 1, '~');
  isCtor := (nm = CxClsName[c]) and not isDtor;
  f := CxNewFn;
  CxFnCls[f] := c;
  if isCtor then CxFnName[f] := 'ctor'
  else if isDtor then CxFnName[f] := 'dtor'
  else CxFnName[f] := nm;
  CxParseParams(f, lp, rp);
  for i := a to nameAt - 1 do
    if CxT(i) = 'static' then CxFnStatic[f] := True;
  if CxFnStatic[f] and isVirt then CxErr('a static member function cannot be virtual');
  if isCtor or isDtor then
  begin
    CxTyClear(CxFnRet[f]);
    CxFnRet[f].Base := 'void';
    CxFnRetC[f] := 'void';
    if isCtor then CxClsUserCtor[c] := True;
  end
  else
  begin
    CxTyFromToks(a, nameAt - 1, CxFnRet[f]);
    CxFnRetC[f] := CxTyC(CxFnRet[f]);
  end;
  CxFnSig[f] := CxFnSigKey(f);
  { a re-declaration (a prototype in the class, then the out-of-class body) is
    the same function }
  ex := -1;
  for k := 0 to f - 1 do
    if (CxFnCls[k] = c) and (CxFnName[k] = CxFnName[f]) and (CxFnSig[k] = CxFnSig[f]) then ex := k;
  if ex >= 0 then CxErr('member ' + nm + ' declared twice in ' + CxClsName[c]);
  isPure := False;
  ex := rp + 1;
  while ex <= b do
  begin
    if CxIsP(ex, '=') and (CxT(ex + 1) = '0') then isPure := True;
    Inc(ex);
  end;
  CxFnPure[f] := isPure;
  if isDtor then CxClsDtor[c] := f;
  { a virtual of a base keeps its slot; a new virtual takes the next slot }
  k := CxClsBase[c];
  ex := -1;
  while (k >= 0) and (ex < 0) do
  begin
    for i := 0 to CxFnN - 1 do
      if (CxFnCls[i] = k) and (CxFnName[i] = CxFnName[f]) and (CxFnSig[i] = CxFnSig[f]) and CxFnVirtual[i] then
        ex := i;
    k := CxClsBase[k];
  end;
  if ex >= 0 then
  begin
    CxFnVirtual[f] := True;
    CxFnSlot[f] := CxFnSlot[ex];
    CxFnSlotCls[f] := CxFnSlotCls[ex];
  end
  else if isVirt then
  begin
    CxFnVirtual[f] := True;
    CxFnSlot[f] := CxVtSlots(c);
    CxFnSlotCls[f] := c;
  end;
  if CxFnVirtual[f] then
  begin
    CxClsHasVt[c] := True;
    CxAddVt(c, CxFnSlot[f], f);
  end;
  initA := 1;
  initB := 0;
  if (bodyAt >= 0) and CxIsP(rp + 1, ':') then
  begin
    initA := rp + 2;
    initB := bodyAt - 1;
  end;
  Result := f;
end;

{ `class C [: public B] { ... } ;` at a..b }
procedure CxClassDef(a, b: Integer);
var i, c, lb, rb, m, st, e, f, ni, ia, ib, k, baseC, dEnd, eqI, nSec, q, g: Integer;
    secC: array[0..7] of Integer;
    st2: TCxTy;
    nm, decl: AnsiString;
    t: TCxTy;
    introVt: Boolean;
    fieldStart, fieldEnd: Integer;
begin
  i := a;
  if CxT(i) = 'typedef' then CxErr('typedef of a class is not supported yet');
  Inc(i);   { class/struct }
  nm := CxT(i);
  if not CxIsId(i) then CxErr('an anonymous class is not supported yet');
  c := CxAddCls(nm);
  CxAddTypeName(nm);
  Inc(i);
  baseC := -1;
  nSec := 0;
  if CxIsP(i, ':') then
  begin
    Inc(i);
    while CxIsId(i) and ((CxT(i) = 'public') or (CxT(i) = 'private') or (CxT(i) = 'protected')) do Inc(i);
    if CxT(i) = 'virtual' then CxErr('virtual inheritance is not supported');
    baseC := CxClsIdx(CxT(i));
    if baseC < 0 then CxErr('unknown base class ' + CxT(i));
    if not CxClsDefined[baseC] then CxErr('base class ' + CxT(i) + ' is incomplete');
    Inc(i);
    nSec := 0;
    while CxIsP(i, ',') do
    begin
      Inc(i);
      while CxIsId(i) and ((CxT(i) = 'public') or (CxT(i) = 'private') or (CxT(i) = 'protected')) do Inc(i);
      if CxT(i) = 'virtual' then CxErr('virtual inheritance is not supported');
      k := CxClsIdx(CxT(i));
      if k < 0 then CxErr('unknown base class ' + CxT(i));
      if not CxClsDefined[k] then CxErr('base class ' + CxT(i) + ' is incomplete');
      if nSec > 7 then CxErr('too many base classes');
      secC[nSec] := k;
      Inc(nSec);
      Inc(i);
    end;
  end;
  CxClsBase[c] := baseC;
  if baseC >= 0 then
  begin
    CxClsHasVt[c] := CxClsHasVt[baseC];
    { inherit the base's vtable }
    for k := 0 to CxVtSlots(baseC) - 1 do
      CxAddVt(c, k, CxVtAt(baseC, k));
  end;
  introVt := False;
  lb := i;
  if not CxIsP(lb, '{') then CxErr('expected "{" in the class definition');
  rb := CxMatch(lb);
  fieldStart := CxFldN;
  CxStaticDefs := '';
  { further bases: embedded members, first }
  for q := 0 to nSec - 1 do
  begin
    CxTyClear(st2);
    st2.Base := CxClsName[secC[q]];
    st2.Cls := secC[q];
    CxAddField(c, '__b_' + CxClsName[secC[q]], CxClsName[secC[q]] + ' __b_' + CxClsName[secC[q]], st2);
  end;
  { members }
  m := lb + 1;
  while m < rb do
  begin
    if CxTokKind[m] = CXK_MARK then begin Inc(m); Continue; end;
    if CxIsId(m) and ((CxT(m) = 'public') or (CxT(m) = 'private') or (CxT(m) = 'protected')) and
       CxIsP(m + 1, ':') then
    begin
      m := m + 2;
      Continue;
    end;
    if CxIsP(m, ';') then begin Inc(m); Continue; end;
    if (CxT(m) = 'friend') or (CxT(m) = 'using') or (CxT(m) = 'template') or (CxT(m) = 'typedef') or
       (CxT(m) = 'enum') or (CxT(m) = 'class') or ((CxT(m) = 'struct') and CxIsP(m + 2, '{')) then
      CxErr('"' + CxT(m) + '" inside a class is not supported yet');
    { the member's extent }
    st := m;
    e := m;
    while (e < rb) and not CxIsP(e, ';') and not CxIsP(e, '{') do
    begin
      if CxIsP(e, '(') then e := CxMatch(e);
      Inc(e);
    end;
    { a function if a "(" at depth 0 comes before a body or ";" and it is not
      a function-pointer field }
    k := st;
    f := -1;
    while k < e do
    begin
      if CxIsP(k, '(') then
      begin
        if not CxIsP(k + 1, '*') then f := k;
        Break;
      end;
      Inc(k);
    end;
    if f >= 0 then
    begin
      if CxIsP(e, '{') then
      begin
        { an inline body; e is the opening brace, unless the body is after an init list
          containing braces -- the init list was skipped by the paren walk }
        m := CxClassMethod(c, st, e - 1, e, ia, ib);
        CxAddPend(m, e, ia, ib);
        m := CxMatch(e) + 1;
        if CxIsP(m, ';') then Inc(m);
      end
      else
      begin
        CxClassMethod(c, st, e - 1, -1, ia, ib);
        m := e + 1;
      end;
      Continue;
    end;
    if (CxT(st) = 'static') or ((CxT(st) = 'inline') and (CxT(st + 1) = 'static')) then
    begin
      { `static T name [= init];` -- a global C__name. An in-class initialiser
        makes it a definition (a const, or C++17 inline); otherwise the program
        defines it at file scope, `T C::name = ...;` }
      ia := -1;
      for k := st to e - 1 do
        if (ia < 0) and CxIsP(k, '=') then ia := k;
      if ia >= 0 then ib := ia - 1 else ib := e - 1;
      k := st;
      while (CxT(k) = 'static') or (CxT(k) = 'inline') do Inc(k);
      f := CxDeclNameIdx(k, ib);
      if f < 0 then CxErr('a static data member with no name');
      CxTyFromToks(k, f - 1, t);
      if CxIsP(f + 1, '[') then begin Inc(t.Ptr); t.Arr := True; end;
      if ((t.Cls >= 0) and (t.Ptr = 0) or CxIsElemArr(t)) and
         (CxClsNeedsCtor(t.Cls) or CxClsNontrivial(t.Cls)) then
        CxErr('a static data member of class ' + t.Base + ' (constructor/destructor) is not supported yet');
      CxAddField(c, CxT(f), '', t);
      CxFldStatic[CxFldN - 1] := True;
      if ia >= 0 then
        CxStaticDefs := CxStaticDefs + 'static ' + CxDeclC(k, ib, f, nm + '__' + CxT(f)) + ' = ' +
                        CxLowerExprToks(ia + 1, e - 1) + '; '
      else
        CxStaticDefs := CxStaticDefs + 'extern ' + CxDeclC(k, ib, f, nm + '__' + CxT(f)) + '; ';
      m := e + 1;
      Continue;
    end;
    { data members: `type a, *b, c[4];` }
    k := st;
    while k <= e do
    begin
      ni := k;
      while (ni < e) and not CxIsP(ni, ',') do
      begin
        if CxIsP(ni, '(') or CxIsP(ni, '[') then ni := CxMatch(ni);
        Inc(ni);
      end;
      { k..ni-1 is one declarator, the base type is st..(first declarator);
        `= expr` after it is a default member initialiser }
      dEnd := ni - 1;
      eqI := -1;
      ia := k;
      while ia <= ni - 1 do
      begin
        if CxIsP(ia, '[') or CxIsP(ia, '(') then ia := CxMatch(ia)
        else if CxIsP(ia, '=') then
        begin
          eqI := ia;
          dEnd := ia - 1;
          Break;
        end;
        Inc(ia);
      end;
      if k = st then
      begin
        f := CxDeclNameIdx(st, dEnd);
        if f < 0 then CxErr('a data member with no name');
        CxTyFromToks(st, f - 1, t);
        if CxIsP(f + 1, '[') then
        begin
          Inc(t.Ptr);
          t.Arr := True;
          if CxIsP(CxMatch(f + 1) + 1, '[') and (t.Cls >= 0) then
            CxErr('a multi-dimensional array of class ' + t.Base + ' is not supported yet');
        end;
        decl := CxDeclC(st, dEnd, -1, '');
        CxAddField(c, CxT(f), decl, t);
        if eqI >= 0 then
        begin
          CxFldInitA[CxFldN - 1] := eqI + 1;
          CxFldInitB[CxFldN - 1] := ni - 1;
        end;
        ia := f;
        while (ia > st) and (CxIsP(ia - 1, '*') or CxIsP(ia - 1, '&')) do Dec(ia);
        ib := ia - 1;   { the base-type tokens end here }
      end
      else
      begin
        { a later declarator has no type tokens: its last identifier at
          depth 0 is the name }
        f := -1;
        ia := k;
        while ia <= dEnd do
        begin
          if CxIsP(ia, '[') or CxIsP(ia, '(') then ia := CxMatch(ia)
          else if CxIsId(ia) and not CxIsQualKw(CxT(ia)) then f := ia;
          Inc(ia);
        end;
        if f < 0 then CxErr('a data member with no name');
        CxTyFromToks(st, ib, t);
        for ia := k to f - 1 do
          if CxIsP(ia, '*') then Inc(t.Ptr) else if CxIsP(ia, '&') then t.Ref := True;
        if CxIsP(f + 1, '[') then
        begin
          Inc(t.Ptr);
          t.Arr := True;
          if CxIsP(CxMatch(f + 1) + 1, '[') and (t.Cls >= 0) then
            CxErr('a multi-dimensional array of class ' + t.Base + ' is not supported yet');
        end;
        decl := CxDeclC(st, ib, -1, '') + ' ' + CxDeclC(k, dEnd, -1, '');
        CxAddField(c, CxT(f), decl, t);
        if eqI >= 0 then
        begin
          CxFldInitA[CxFldN - 1] := eqI + 1;
          CxFldInitB[CxFldN - 1] := ni - 1;
        end;
      end;
      if (t.Cls >= 0) and (t.Ptr = 0) and not t.Ref and not CxClsDefined[t.Cls] then
        CxErr('member of incomplete class ' + t.Base);
      k := ni + 1;
    end;
    m := e + 1;
  end;
  fieldEnd := CxFldN;
  { a virtual function of a further base cannot be overridden: that needs a
    this-adjusting thunk in the base's vtable }
  for q := 0 to nSec - 1 do
    for f := 0 to CxFnN - 1 do
      if CxFnCls[f] = c then
      begin
        k := secC[q];
        while k >= 0 do
        begin
          for g := 0 to CxFnN - 1 do
            if (CxFnCls[g] = k) and CxFnVirtual[g] and (CxFnName[g] = CxFnName[f]) then
              CxErr('overriding ' + CxFnName[f] + ' of the further base ' + CxClsName[secC[q]] +
                    ' is not supported yet (it needs a this-adjusting thunk)');
          k := CxClsBase[k];
        end;
      end;
  if CxClsHasVt[c] and ((baseC < 0) or not CxClsHasVt[baseC]) then introVt := True;
  CxClsDefined[c] := True;
  for f := 0 to CxFnN - 1 do
    if CxFnCls[f] = c then CxSetMangled(f);
  { an implicit constructor or destructor when the class needs one }
  if CxClsNeedsCtor(c) and not CxClsUserCtor[c] then
  begin
    f := CxNewFn;
    CxFnCls[f] := c;
    CxFnName[f] := 'ctor';
    CxFnRet[f].Base := 'void';
    CxFnRetC[f] := 'void';
    CxFnSig[f] := '';
    CxSetMangled(f);
    CxAddPend(f, -1, 1, 0);
  end;
  if CxClsNeedsDtor(c) and (CxClsDtor[c] < 0) then
  begin
    f := CxNewFn;
    CxFnCls[f] := c;
    CxFnName[f] := 'dtor';
    CxFnRet[f].Base := 'void';
    CxFnRetC[f] := 'void';
    CxFnSig[f] := '';
    CxClsDtor[c] := f;
    { the base's destructor slot, if virtual }
    if (baseC >= 0) and (CxClsDtor[baseC] >= 0) and CxFnVirtual[CxClsDtor[baseC]] then
    begin
      CxFnVirtual[f] := True;
      CxFnSlot[f] := CxFnSlot[CxClsDtor[baseC]];
      CxFnSlotCls[f] := CxFnSlotCls[CxClsDtor[baseC]];
      CxAddVt(c, CxFnSlot[f], f);
    end;
    CxSetMangled(f);
    CxAddPend(f, -1, 1, 0);
  end;
  { an implicit copy constructor when the base or a member has one }
  if CxClsCopyFn(c) < 0 then
  begin
    k := 0;
    if (baseC >= 0) and (CxClsCopyFn(baseC) >= 0) then k := 1;
    for f := 0 to CxFldN - 1 do
      if (CxFldCls[f] = c) and CxFldElemObj(f) and (CxClsCopyFn(CxFldTy[f].Cls) >= 0) then
        k := 1;
    if k = 1 then
    begin
      f := CxNewFn;
      CxFnCls[f] := c;
      CxFnName[f] := 'cctor';
      CxFnRet[f].Base := 'void';
      CxFnRetC[f] := 'void';
      CxTyClear(t);
      t.Base := nm;
      t.Cls := c;
      t.Ref := True;
      CxAddParam('o', t, nm + ' *o', '');
      CxFnNParam[f] := 1;
      CxFnSig[f] := '_cc';
      CxFnMangled[f] := nm + '__cc';
      CxAddPend(f, -1, 1, 0);
    end;
  end;
  { this class's own by-value parameters of itself, now that it is complete }
  if CxClsNontrivial(c) then
    for f := 0 to CxFnN - 1 do
      if CxFnCls[f] = c then
        for k := CxFnParam0[f] to CxFnParam0[f] + CxFnNParam[f] - 1 do
          if (CxParTy[k].Cls = c) and (CxParTy[k].Ptr = 0) and not CxParTy[k].Ref then
          begin
            CxParTy[k].Ref := True;
            CxParTy[k].Byv := True;
            CxParC[k] := nm + ' *' + CxParName[k];
          end;
  { the struct: flattened base fields, the vptr, then our own }
  CxSyncLine(a);
  CxEmit('typedef struct ' + nm + ' ' + nm + '; struct ' + nm + ' { ');
  k := 0;
  i := c;
  { emit ancestors outermost first }
  while CxClsBase[i] >= 0 do i := CxClsBase[i];
  while True do
  begin
    for f := 0 to CxFldN - 1 do
      if (CxFldCls[f] = i) and not CxFldStatic[f] then
      begin
        CxEmit(CxFldDecl[f] + '; ');
        Inc(k);
      end;
    if CxClsHasVt[i] and ((CxClsBase[i] < 0) or not CxClsHasVt[CxClsBase[i]]) then
    begin
      CxEmit('void **__vptr; ');
      Inc(k);
    end;
    if i = c then Break;
    { the next class down the chain towards c }
    m := c;
    while CxClsBase[m] <> i do m := CxClsBase[m];
    i := m;
  end;
  if k = 0 then CxEmit('char __cx_empty; ');
  CxEmit('}; ');
  CxEmit(CxStaticDefs);
  { prototypes }
  for f := 0 to CxFnN - 1 do
    if (CxFnCls[f] = c) and not CxFnPure[f] then
      CxEmit(CxFnRetC[f] + ' ' + CxFnMangled[f] + '(' + CxFnParamsC(f) + '); ');
  { the vtable }
  if CxClsHasVt[c] then
  begin
    CxEmit('static void *' + nm + '__vtbl[] = { ');
    for k := 0 to CxVtSlots(c) - 1 do
    begin
      f := CxVtAt(c, k);
      if (f < 0) or CxFnPure[f] then CxEmit('0, ')
      else CxEmit('(void *)' + CxFnMangled[f] + ', ');
    end;
    CxEmit('0 }; ');
  end;
  if introVt then ;
  { the bodies defined inside the class }
  k := CxPendN;
  for i := 0 to k - 1 do
  begin
    f := CxPendFn[i];
    if CxPendBody[i] >= 0 then
      CxEmitFnDef(f, CxPendBody[i], CxPendInitA[i], CxPendInitB[i], False)
    else if CxFnName[f] = 'ctor' then
    begin
      CxBeginFn(f);
      CxEmit('void ' + CxFnMangled[f] + '(' + CxFnParamsC(f) + ') { ' + CxCtorInits(c, 1, 0) + '} ');
      CxEndFn;
    end
    else if CxFnName[f] = 'cctor' then
    begin
      { the bytes, then the base's and the members' own copies over them }
      CxEmit('void ' + CxFnMangled[f] + '(' + nm + ' *this, ' + nm + ' *o) { *this = *o; ');
      if (baseC >= 0) and (CxClsCopyFn(baseC) >= 0) then
        CxEmit(CxCopyExpr('(' + CxClsName[baseC] + ' *)this', baseC, '(' + CxClsName[baseC] + ' *)o') + '; ');
      for m := 0 to CxFldN - 1 do
        if (CxFldCls[m] = c) and CxFldElemObj(m) and (CxClsCopyFn(CxFldTy[m].Cls) >= 0) then
          CxEmit(CxEach2('this->' + CxFldName[m], 'o->' + CxFldName[m], CxFldTy[m],
                         CxCopyExpr('@', CxFldTy[m].Cls, '%') + ';') + ' ');
      if CxClsHasVt[c] then CxEmit('this->__vptr = ' + nm + '__vtbl; ');
      CxEmit('} ');
    end
    else
    begin
      CxBeginFn(f);
      CxEmit('void ' + CxFnMangled[f] + '(' + CxFnParamsC(f) + ') { ');
      if CxClsHasVt[c] then CxEmit('this->__vptr = ' + nm + '__vtbl; ');
      CxEmit(CxDtorTail(c) + '} ');
      CxEndFn;
    end;
  end;
  CxPendN := 0;
  { `class C {...} x, y;` declarators after the body }
  if rb + 1 < b then CxErr('declaring variables in a class definition is not supported yet');
  if fieldStart = fieldEnd then ;
end;

{ a function definition or declaration at file scope, tokens a..b }
procedure CxFileFn(a, b: Integer);
var lp, rp, nameAt, i, f, cls, body, ex, k, ia, ib: Integer;
    nm: AnsiString;
    isStatic, isInline, isDtor, isCtor, qualified: Boolean;
    tmp: TCxTy;
begin
  lp := -1;
  i := a;
  while (i <= b) and (lp < 0) do
  begin
    if CxIsP(i, '(') then
    begin
      { a parenthesised declarator `int (*f)(...)` is not a function }
      if CxIsP(i + 1, '*') then begin lp := -2; Break; end;
      lp := i;
    end;
    Inc(i);
  end;
  nameAt := lp - 1;
  nm := CxT(nameAt);
  if CxOperatorAt(a, b, lp, nm, nameAt) then ;
  rp := CxMatch(lp);
  cls := -1;
  qualified := CxIsP(nameAt - 1, '::') or (CxIsP(nameAt - 1, '~') and CxIsP(nameAt - 2, '::'));
  isDtor := CxIsP(nameAt - 1, '~');
  if qualified then
  begin
    if isDtor then cls := CxClsIdx(CxT(nameAt - 3)) else cls := CxClsIdx(CxT(nameAt - 2));
    if cls < 0 then CxErr('unknown class in a qualified name');
  end;
  isCtor := (cls >= 0) and (nm = CxClsName[cls]) and not isDtor;
  isStatic := False;
  isInline := False;
  for i := a to nameAt - 1 do
  begin
    if CxT(i) = 'static' then isStatic := True;
    if (CxT(i) = 'inline') or (CxT(i) = '__inline') or (CxT(i) = '__inline__') then isInline := True;
  end;
  body := -1;
  if CxIsP(b, '}') then
  begin
    { the body's opening brace: the first at depth 0 after the params (after an init list) }
    i := rp + 1;
    while not CxIsP(i, '{') do
    begin
      if CxIsP(i, '(') then i := CxMatch(i);
      Inc(i);
    end;
    body := i;
  end;
  f := CxNewFn;
  CxFnCls[f] := cls;
  if isCtor then CxFnName[f] := 'ctor'
  else if isDtor then CxFnName[f] := 'dtor'
  else CxFnName[f] := nm;
  CxFnExternC[f] := CxInExternC > 0;
  CxParseParams(f, lp, rp);
  CxFnSig[f] := CxFnSigKey(f);
  if isCtor or isDtor then
  begin
    CxFnRet[f].Base := 'void';
    CxFnRetC[f] := 'void';
  end
  else
  begin
    if qualified then k := nameAt - 3 else k := nameAt - 1;
    CxTyFromToks(a, k, tmp);
    CxFnRet[f] := tmp;
    CxFnRetC[f] := CxTyC(tmp);
  end;
  if cls >= 0 then
  begin
    { the definition of a member declared in the class }
    ex := -1;
    for k := 0 to f - 1 do
      if (CxFnCls[k] = cls) and (CxFnName[k] = CxFnName[f]) and (CxFnSig[k] = CxFnSig[f]) then ex := k;
    if ex < 0 then CxErr(CxClsName[cls] + '::' + nm + ' is not declared in the class');
    Dec(CxFnN);
    CxParN := CxFnParam0[f];
    { the definition's parameter names win (the prototype may have none) }
    CxReparseParams(ex, lp, rp);
    if body < 0 then CxErr('a member redeclared outside its class');
    ia := 1;
    ib := 0;
    if CxIsP(rp + 1, ':') then
    begin
      ia := rp + 2;
      ib := body - 1;
    end;
    CxEmitFnDef(ex, body, ia, ib, False);
    Exit;
  end;
  { a free function: the same signature seen before is the same function }
  ex := -1;
  for k := 0 to f - 1 do
    if (CxFnCls[k] = -1) and (CxFnName[k] = nm) and (CxFnSig[k] = CxFnSig[f]) then ex := k;
  if ex >= 0 then
  begin
    CxFnRet[ex] := CxFnRet[f];
    CxFnRetC[ex] := CxFnRetC[f];
    CxFnExternC[ex] := CxFnExternC[ex] or CxFnExternC[f];
    Dec(CxFnN);
    CxParN := CxFnParam0[f];
    f := ex;
    CxReparseParams(f, lp, rp);
  end;
  CxSetMangled(f);
  if body < 0 then
  begin
    CxSyncLine(a);
    if isStatic then CxEmit('static ');
    CxEmit(CxFnRetC[f] + ' ' + CxFnMangled[f] + '(' + CxFnParamsC(f) + '); ');
    Exit;
  end;
  if isInline then isStatic := True;
  CxEmitFnDef(f, body, 1, 0, isStatic);
end;

{ ---- namespaces: a token rewrite before anything else --------------------------
  `namespace N { ... }` loses its braces and every name declared at N's top
  level is spelled N__name -- at its declaration, at an unqualified use inside
  N, at `N::name`, and under `using namespace N`. `using N::name` aliases the
  one name. Nested namespaces chain: N__M__name. The rest of the frontend
  never sees a namespace. }

var
  CxNsName: array of AnsiString;            { every namespace's full prefix }
  CxNsN: Integer;
  CxNsDeclKey: array of AnsiString;         { 'prefix|name' }
  CxNsDeclN: Integer;
  CxTokPrefix: array of AnsiString;         { the namespace each token is in }
  CxTokDel: array of Boolean;
  CxUseNs: array of AnsiString;             { using-directives: the namespace, '' = an alias }
  CxUseAlias: array of AnsiString;          { using-declarations: the bare name }
  CxUseTarget: array of AnsiString;         {   ... and what it means }
  CxUseFrom: array of Integer;              { first token it applies to }
  CxUseN: Integer;

function CxNsKnown(const p: AnsiString): Boolean;
var i: Integer;
begin
  Result := False;
  for i := 0 to CxNsN - 1 do
    if CxNsName[i] = p then begin Result := True; Exit; end;
end;

procedure CxNsAddName(const p: AnsiString);
begin
  if CxNsKnown(p) then Exit;
  if CxNsN >= Length(CxNsName) then SetLength(CxNsName, CxNsN * 2 + 16);
  CxNsName[CxNsN] := p;
  Inc(CxNsN);
end;

function CxNsDeclared(const p, nm: AnsiString): Boolean;
var i: Integer;
    k: AnsiString;
begin
  Result := False;
  k := p + '|' + nm;
  for i := 0 to CxNsDeclN - 1 do
    if CxNsDeclKey[i] = k then begin Result := True; Exit; end;
end;

procedure CxNsDeclare(const p, nm: AnsiString);
begin
  if (p = '') or (nm = '') or CxNsDeclared(p, nm) then Exit;
  if CxNsDeclN >= Length(CxNsDeclKey) then SetLength(CxNsDeclKey, CxNsDeclN * 2 + 64);
  CxNsDeclKey[CxNsDeclN] := p + '|' + nm;
  Inc(CxNsDeclN);
end;

{ the names a file-scope item a..b declares, into namespace p }
procedure CxNsCollect(a, b: Integer; const p: AnsiString);
var i, lp, eq, e: Integer;
begin
  if (CxT(a) = 'class') or (CxT(a) = 'struct') or (CxT(a) = 'union') or (CxT(a) = 'enum') then
  begin
    if CxIsId(a + 1) then CxNsDeclare(p, CxT(a + 1));
    if CxT(a) = 'enum' then
    begin
      i := a + 1;
      while (i <= b) and not CxIsP(i, '{') do Inc(i);
      if i <= b then
      begin
        e := CxMatch(i);
        while i < e do
        begin
          if (CxIsP(i, '{') or CxIsP(i, ',')) and CxIsId(i + 1) then CxNsDeclare(p, CxT(i + 1));
          if CxIsP(i, '(') then i := CxMatch(i);
          Inc(i);
        end;
      end;
    end;
    Exit;
  end;
  if CxT(a) = 'typedef' then
  begin
    i := CxDeclNameIdx(a, b - 1);
    if i >= 0 then CxNsDeclare(p, CxT(i));
    Exit;
  end;
  lp := -1;
  eq := -1;
  for i := a to b do
  begin
    if (eq < 0) and CxIsP(i, '=') then eq := i;
    if (lp < 0) and (eq < 0) and CxIsP(i, '(') then lp := i;
  end;
  if (lp > a) and CxIsId(lp - 1) and not CxIsP(lp + 1, '*') then
  begin
    if not CxIsP(lp - 2, '::') and not CxIsP(lp - 2, '~') then CxNsDeclare(p, CxT(lp - 1));
    Exit;
  end;
  if eq >= 0 then e := eq - 1 else e := b - 1;
  i := CxDeclNameIdx(a, e);
  if (i >= 0) and not CxIsP(i - 1, '::') then CxNsDeclare(p, CxT(i));
end;

{ the namespace X names when written inside prefix p: p__X, its parents', X }
function CxNsResolve(const p, x: AnsiString): AnsiString;
var q: AnsiString;
    k: Integer;
begin
  q := p;
  while True do
  begin
    if q = '' then
    begin
      if CxNsKnown(x) then Result := x else Result := '';
      Exit;
    end;
    if CxNsKnown(q + '__' + x) then begin Result := q + '__' + x; Exit; end;
    { drop the innermost component }
    k := Length(q) - 1;
    while (k > 1) and not ((q[k] = '_') and (q[k + 1] = '_')) do Dec(k);
    if k > 1 then q := Copy(q, 1, k - 1) else q := '';
  end;
end;

{ an unqualified name at token t: its namespace spelling, or itself }
function CxNsSpell(t: Integer; const x: AnsiString): AnsiString;
var q: AnsiString;
    k: Integer;
begin
  q := CxTokPrefix[t];
  while q <> '' do
  begin
    if CxNsDeclared(q, x) then begin Result := q + '__' + x; Exit; end;
    k := Length(q) - 1;
    while (k > 1) and not ((q[k] = '_') and (q[k + 1] = '_')) do Dec(k);
    if k > 1 then q := Copy(q, 1, k - 1) else q := '';
  end;
  for k := CxUseN - 1 downto 0 do
    if CxUseFrom[k] <= t then
    begin
      if (CxUseNs[k] <> '') and CxNsDeclared(CxUseNs[k], x) then
      begin
        Result := CxUseNs[k] + '__' + x;
        Exit;
      end;
      if (CxUseNs[k] = '') and (CxUseAlias[k] = x) then
      begin
        Result := CxUseTarget[k];
        Exit;
      end;
    end;
  Result := x;
end;

{ `using Name = type;` is `typedef type Name;`: rewritten on tokens before
  anything else looks at "using" }
procedure CxUsingAliasPass;
var i, j, b, n, k: Integer;
    any: Boolean;
    nKind: array of Byte;
    nS: array of AnsiString;
    nLine, nFile, nOff, nEnd: array of Integer;

  procedure Put(src: Integer; const txt: AnsiString; kind: Byte);
  begin
    nKind[n] := kind;
    nS[n] := txt;
    nLine[n] := CxTokLine[src];
    nFile[n] := CxTokFile[src];
    nOff[n] := CxTokOff[src];
    nEnd[n] := CxTokEnd[src];
    Inc(n);
  end;

begin
  any := False;
  for i := 0 to CxTokN - 3 do
    if (CxTokKind[i] = CXK_IDENT) and (CxTokS[i] = 'using') and CxFileLower[CxTokFile[i]] and
       CxIsId(i + 1) and CxIsP(i + 2, '=') then any := True;
  if not any then Exit;
  SetLength(nKind, CxTokN);
  SetLength(nS, CxTokN);
  SetLength(nLine, CxTokN);
  SetLength(nFile, CxTokN);
  SetLength(nOff, CxTokN);
  SetLength(nEnd, CxTokN);
  n := 0;
  i := 0;
  while i < CxTokN do
  begin
    if (CxTokKind[i] = CXK_IDENT) and (CxTokS[i] = 'using') and CxFileLower[CxTokFile[i]] and
       (i + 2 < CxTokN) and CxIsId(i + 1) and CxIsP(i + 2, '=') then
    begin
      b := i + 3;
      while (b < CxTokN) and not CxIsP(b, ';') and (CxTokKind[b] <> CXK_EOF) do
      begin
        if CxIsP(b, '(') or CxIsP(b, '[') then
          ErrorNoPos('C++: line ' + AIntToStr(CxTokLine[i]) +
                     ': an alias of a function or array type is not supported yet');
        Inc(b);
      end;
      if not CxIsP(b, ';') or (b = i + 3) then
        ErrorNoPos('C++: line ' + AIntToStr(CxTokLine[i]) + ': malformed alias declaration');
      Put(i, 'typedef', CXK_IDENT);
      for j := i + 3 to b - 1 do Put(j, CxTokS[j], CxTokKind[j]);
      Put(i + 1, CxTokS[i + 1], CXK_IDENT);
      Put(b, ';', CXK_PUNCT);
      i := b + 1;
      Continue;
    end;
    Put(i, CxTokS[i], CxTokKind[i]);
    Inc(i);
  end;
  for k := 0 to n - 1 do
  begin
    CxTokKind[k] := nKind[k];
    CxTokS[k] := nS[k];
    CxTokLine[k] := nLine[k];
    CxTokFile[k] := nFile[k];
    CxTokOff[k] := nOff[k];
    CxTokEnd[k] := nEnd[k];
  end;
  CxTokN := n;
end;

procedure CxNamespacePass;
var a, b, i, j, sp, n, k: Integer;
    any: Boolean;
    stPre: array of AnsiString;
    stIsNs: array of Boolean;
    p, x, q: AnsiString;
    nKind: array of Byte;
    nS: array of AnsiString;
    nLine, nFile, nOff, nEnd: array of Integer;
begin
  any := False;
  for i := 0 to CxTokN - 1 do
    if (CxTokKind[i] = CXK_IDENT) and CxFileLower[CxTokFile[i]] and
       ((CxTokS[i] = 'namespace') or (CxTokS[i] = 'using')) then any := True;
  if not any then Exit;
  CxNsN := 0; CxNsDeclN := 0; CxUseN := 0;
  SetLength(CxTokPrefix, CxTokN);
  SetLength(CxTokDel, CxTokN);
  for i := 0 to CxTokN - 1 do
  begin
    CxTokPrefix[i] := '';
    CxTokDel[i] := False;
  end;
  SetLength(stPre, 64);
  SetLength(stIsNs, 64);
  sp := 0;
  p := '';
  { pass A: the namespaces, what they declare, the using-directives }
  a := 0;
  while a < CxTokN do
  begin
    if CxTokKind[a] = CXK_EOF then Break;
    if (CxTokKind[a] = CXK_MARK) or not CxFileLower[CxTokFile[a]] then begin Inc(a); Continue; end;
    if (CxT(a) = 'namespace') and (CxIsP(a + 1, '{') or (CxIsId(a + 1) and CxIsP(a + 2, '{'))) then
    begin
      if sp >= Length(stPre) then
      begin
        SetLength(stPre, sp * 2);
        SetLength(stIsNs, sp * 2);
      end;
      stPre[sp] := p;
      stIsNs[sp] := True;
      Inc(sp);
      CxTokDel[a] := True;
      if CxIsId(a + 1) then
      begin
        if p = '' then p := CxT(a + 1) else p := p + '__' + CxT(a + 1);
        CxNsAddName(p);
        CxTokDel[a + 1] := True;
        CxTokDel[a + 2] := True;
        a := a + 3;
      end
      else
      begin
        CxTokDel[a + 1] := True;   { an anonymous namespace: no prefix }
        a := a + 2;
      end;
      Continue;
    end;
    if (CxT(a) = 'extern') and (CxTokKind[a + 1] = CXK_STR) and CxIsP(a + 2, '{') then
    begin
      stPre[sp] := p;
      stIsNs[sp] := False;
      Inc(sp);
      for i := a to a + 2 do CxTokPrefix[i] := p;
      a := a + 3;
      Continue;
    end;
    if CxIsP(a, '}') and (sp > 0) then
    begin
      Dec(sp);
      if stIsNs[sp] then CxTokDel[a] := True;
      CxTokPrefix[a] := p;
      p := stPre[sp];
      Inc(a);
      Continue;
    end;
    b := CxItemEnd(a);
    for i := a to b do CxTokPrefix[i] := p;
    if CxT(a) <> 'using' then
      if p <> '' then CxNsCollect(a, b, p);
    a := b + 1;
  end;
  { the using forms, wherever they are (file scope or a body) }
  for a := 0 to CxTokN - 1 do
    if (CxTokKind[a] = CXK_IDENT) and (CxTokS[a] = 'using') and not CxTokDel[a] and
       CxFileLower[CxTokFile[a]] then
    begin
      b := a;
      while (b < CxTokN) and not CxIsP(b, ';') do Inc(b);
      if CxUseN >= Length(CxUseNs) then
      begin
        SetLength(CxUseNs, CxUseN * 2 + 8);
        SetLength(CxUseAlias, CxUseN * 2 + 8);
        SetLength(CxUseTarget, CxUseN * 2 + 8);
        SetLength(CxUseFrom, CxUseN * 2 + 8);
      end;
      CxUseFrom[CxUseN] := b + 1;
      CxUseAlias[CxUseN] := '';
      CxUseTarget[CxUseN] := '';
      if CxT(a + 1) = 'namespace' then
      begin
        { using namespace A::B; }
        x := '';
        for i := a + 2 to b - 1 do
          if CxIsId(i) then
          begin
            if x = '' then x := CxNsResolve(CxTokPrefix[a], CxT(i))
            else x := x + '__' + CxT(i);
          end;
        if (x = '') or not CxNsKnown(x) then
          ErrorNoPos('C++: line ' + AIntToStr(CxTokLine[a]) + ': unknown namespace in "using namespace"');
        CxUseNs[CxUseN] := x;
      end
      else
      begin
        { using A::name; }
        CxUseNs[CxUseN] := '';
        x := '';
        for i := a + 1 to b - 2 do
          if CxIsId(i) then
          begin
            if x = '' then x := CxNsResolve(CxTokPrefix[a], CxT(i))
            else x := x + '__' + CxT(i);
          end;
        if x = '' then
          ErrorNoPos('C++: line ' + AIntToStr(CxTokLine[a]) + ': "using" names no known namespace');
        CxUseAlias[CxUseN] := CxT(b - 1);
        CxUseTarget[CxUseN] := x + '__' + CxT(b - 1);
      end;
      Inc(CxUseN);
      for i := a to b do CxTokDel[i] := True;
    end;
  { pass B: rewrite into fresh token arrays }
  n := 0;
  SetLength(nKind, CxTokN);
  SetLength(nS, CxTokN);
  SetLength(nLine, CxTokN);
  SetLength(nFile, CxTokN);
  SetLength(nOff, CxTokN);
  SetLength(nEnd, CxTokN);
  i := 0;
  while i < CxTokN do
  begin
    if CxTokDel[i] then begin Inc(i); Continue; end;
    nKind[n] := CxTokKind[i];
    nS[n] := CxTokS[i];
    nLine[n] := CxTokLine[i];
    nFile[n] := CxTokFile[i];
    nOff[n] := CxTokOff[i];
    nEnd[n] := CxTokEnd[i];
    if (CxTokKind[i] = CXK_PUNCT) and (CxTokS[i] = '::') and CxIsId(i + 1) and
       CxFileLower[CxTokFile[i]] and not ((i > 0) and CxIsId(i - 1)) then
    begin
      { `::name` -- the global one: drop the "::" }
      Inc(i);
      Continue;
    end;
    if (CxTokKind[i] = CXK_IDENT) and CxFileLower[CxTokFile[i]] and
       not ((i > 0) and (CxIsP(i - 1, '.') or CxIsP(i - 1, '->') or CxIsP(i - 1, '::'))) then
    begin
      x := CxTokS[i];
      q := '';
      if CxIsP(i + 1, '::') and CxIsId(i + 2) then q := CxNsResolve(CxTokPrefix[i], x);
      if q <> '' then
      begin
        { A::B::name: walk the namespaces, the first non-namespace ends it }
        j := i + 2;
        while CxIsP(j + 1, '::') and CxIsId(j + 2) and CxNsKnown(q + '__' + CxT(j)) do
        begin
          q := q + '__' + CxT(j);
          j := j + 2;
        end;
        nS[n] := q + '__' + CxT(j);
        Inc(n);
        i := j + 1;
        Continue;
      end;
      nS[n] := CxNsSpell(i, x);
    end;
    Inc(n);
    Inc(i);
  end;
  for k := 0 to n - 1 do
  begin
    CxTokKind[k] := nKind[k];
    CxTokS[k] := nS[k];
    CxTokLine[k] := nLine[k];
    CxTokFile[k] := nFile[k];
    CxTokOff[k] := nOff[k];
    CxTokEnd[k] := nEnd[k];
  end;
  CxTokN := n;
end;

{ ---- templates: instantiation by substitution, on tokens -------------------------
  The way Cfront did it. A first pass collects every `template <...>` at file
  scope -- class templates, the out-of-class definitions of their members, and
  function templates -- and removes them from the stream. A second pass
  rewrites each template-id `Name<args>` into ONE identifier `Name__args` and,
  the first time an instance is named, inserts a substituted copy of the class
  (then of its out-of-class members) in front of the item that named it;
  instances named inside an instance come before it. A function template named
  with explicit arguments, `f<int>(x)`, is instantiated the same way; one whose
  arguments are deduced from a call is instantiated while lowering
  (CxInstFnDeduced), where the argument types are known.
  Not yet: specialisation, member templates, template template parameters. }

type
  TCxTok = record
    Kind: Byte;
    S: AnsiString;
    Line, Fil, Off, En: Integer;
  end;
  TCxTokList = array of TCxTok;
  TCxArgs = record
    T: TCxTokList;                          { every argument's tokens, back to back }
    TN: Integer;
    St, Ln: array[0..15] of Integer;        { argument k is T[St[k] .. St[k]+Ln[k]-1] }
    Cnt: Integer;
  end;

var
  CxOrig: TCxTokList;                       { the stream the templates live in }
  CxOrigN: Integer;
  CxTplName: array of AnsiString;
  CxTplIsClass: array of Boolean;
  CxTplP0, CxTplPN: array of Integer;       { parameters, into CxTp* }
  CxTplA, CxTplB: array of Integer;         { the declaration in CxOrig }
  CxTplN: Integer;
  CxTpName: array of AnsiString;
  CxTpDefA, CxTpDefB: array of Integer;     { a default argument in CxOrig, A > B none }
  CxTpN: Integer;
  CxTmbTpl, CxTmbP0, CxTmbPN, CxTmbA, CxTmbB: array of Integer;   { out-of-class members }
  CxTmbN: Integer;
  CxInstName: array of AnsiString;
  CxInstTpl: array of Integer;
  CxInstArgT: TCxTokList;                   { each instance's first argument, for deducing }
  CxInstArgTN: Integer;                     {   a function template's T from X<T> }
  CxInstArgSt, CxInstArgLn: array of Integer;
  CxInstN: Integer;
  CxTOut: TCxTokList;                       { where instances and rewritten items go }
  CxTOutN: Integer;
  CxLastFnStart: Integer;                   { the last instantiated function, in CxTOut }

procedure CxTLPush(var L: TCxTokList; var n: Integer; const t: TCxTok);
begin
  if n >= Length(L) then SetLength(L, n * 2 + 64);
  L[n] := t;
  Inc(n);
end;

function CxTokAt(i: Integer): TCxTok;
begin
  Result.Kind := CxTokKind[i];
  Result.S := CxTokS[i];
  Result.Line := CxTokLine[i];
  Result.Fil := CxTokFile[i];
  Result.Off := CxTokOff[i];
  Result.En := CxTokEnd[i];
end;

function CxMkTok(kind: Byte; const s: AnsiString; const like: TCxTok): TCxTok;
begin
  Result := like;
  Result.Kind := kind;
  Result.S := s;
end;

function CxTplIdx(const nm: AnsiString; wantClass: Boolean): Integer;
var i: Integer;
begin
  Result := -1;
  for i := 0 to CxTplN - 1 do
    if (CxTplName[i] = nm) and (CxTplIsClass[i] = wantClass) then begin Result := i; Exit; end;
end;

function CxInstIdx(const nm: AnsiString): Integer;
var i: Integer;
begin
  Result := -1;
  for i := 0 to CxInstN - 1 do
    if CxInstName[i] = nm then begin Result := i; Exit; end;
end;

function CxTLIsP(const L: TCxTokList; n, i: Integer; const s: AnsiString): Boolean;
begin
  Result := (i >= 0) and (i < n) and (L[i].Kind = CXK_PUNCT) and (L[i].S = s);
end;

{ a template argument's spelling inside a name: identifier-safe }
function CxMangleArg(const L: TCxTokList; n: Integer): AnsiString;
var i, k: Integer;
    s: AnsiString;
begin
  Result := '';
  for i := 0 to n - 1 do
  begin
    if Result <> '' then Result := Result + '_';
    s := L[i].S;
    if (L[i].Kind = CXK_IDENT) or (L[i].Kind = CXK_NUM) then
    begin
      for k := 1 to Length(s) do
        if CxIsIdChar(s[k]) then Result := Result + s[k] else Result := Result + 'x';
    end
    else if s = '*' then Result := Result + 'P'
    else if s = '&' then Result := Result + 'R'
    else if s = '-' then Result := Result + 'm'
    else Result := Result + 'x';
  end;
end;

{ ---- pass TA: collect ---- }

procedure CxTplAddParam(const nm: AnsiString; da, db: Integer);
begin
  if CxTpN >= Length(CxTpName) then
  begin
    SetLength(CxTpName, CxTpN * 2 + 16);
    SetLength(CxTpDefA, CxTpN * 2 + 16);
    SetLength(CxTpDefB, CxTpN * 2 + 16);
  end;
  CxTpName[CxTpN] := nm;
  CxTpDefA[CxTpN] := da;
  CxTpDefB[CxTpN] := db;
  Inc(CxTpN);
end;

{ the `>` closing the `<` at lt (CxTok arrays): its index }
function CxAngleEnd(lt: Integer): Integer;
var d, pd: Integer;
begin
  d := 0;
  pd := 0;
  Result := lt;
  while Result < CxTokN do
  begin
    if CxIsP(Result, '(') or CxIsP(Result, '[') then Inc(pd)
    else if CxIsP(Result, ')') or CxIsP(Result, ']') then Dec(pd)
    else if pd = 0 then
    begin
      if CxIsP(Result, '<') then Inc(d)
      else if CxIsP(Result, '>') then
      begin
        Dec(d);
        if d = 0 then Exit;
      end
      else if CxIsP(Result, '>>') then
        ErrorNoPos('C++: line ' + AIntToStr(CxTokLine[Result]) +
                   ': ">>" closing a template header: write "> >"');
    end;
    if CxTokKind[Result] = CXK_EOF then
      ErrorNoPos('C++: line ' + AIntToStr(CxTokLine[lt]) + ': unbalanced "<" in a template header');
    Inc(Result);
  end;
end;

{ a template at token a (`template`): record it; returns the item's last token }
function CxTplCollect(a: Integer): Integer;
var gt, i, st, eq, p0, pn, d, decl, b, k, t: Integer;
begin
  if not CxIsP(a + 1, '<') then
    ErrorNoPos('C++: line ' + AIntToStr(CxTokLine[a]) + ': "template" without "<"');
  if CxIsP(a + 2, '>') then
    ErrorNoPos('C++: line ' + AIntToStr(CxTokLine[a]) + ': explicit specialisation (template <>) is not supported yet');
  gt := CxAngleEnd(a + 1);
  p0 := CxTpN;
  pn := 0;
  st := a + 2;
  i := st;
  d := 0;
  while i <= gt do
  begin
    if CxIsP(i, '(') or CxIsP(i, '<') then Inc(d)
    else if (CxIsP(i, ')') or CxIsP(i, '>')) and (i < gt) then Dec(d)
    else if (i = gt) or ((d = 0) and CxIsP(i, ',')) then
    begin
      eq := -1;
      for k := st to i - 1 do
        if (eq < 0) and CxIsP(k, '=') then eq := k;
      if eq < 0 then k := i - 1 else k := eq - 1;
      if (CxT(st) = 'template') then
        ErrorNoPos('C++: line ' + AIntToStr(CxTokLine[st]) + ': a template template parameter is not supported yet');
      if not CxIsId(k) then
        ErrorNoPos('C++: line ' + AIntToStr(CxTokLine[st]) + ': a template parameter needs a name');
      if eq >= 0 then CxTplAddParam(CxT(k), eq + 1, i - 1)
      else CxTplAddParam(CxT(k), 1, 0);
      Inc(pn);
      st := i + 1;
    end;
    Inc(i);
  end;
  decl := gt + 1;
  b := CxItemEnd(decl);
  if CxT(decl) = 'template' then
    ErrorNoPos('C++: line ' + AIntToStr(CxTokLine[decl]) + ': a member template is not supported yet');
  { `template <class T> class X;` -- a declaration only }
  if ((CxT(decl) = 'class') or (CxT(decl) = 'struct')) and CxIsId(decl + 1) and CxIsP(decl + 2, ';') then
  begin
    CxTpN := p0;
    Result := b;
    Exit;
  end;
  { an out-of-class member of a class template: `... X<T>::name(` }
  t := -1;
  for i := decl to b - 1 do
    if (t < 0) and CxIsId(i) and CxIsP(i + 1, '<') and (CxTplIdx(CxT(i), True) >= 0) then
    begin
      k := CxAngleEnd(i + 1);
      if CxIsP(k + 1, '::') then t := CxTplIdx(CxT(i), True);
    end;
  if t >= 0 then
  begin
    if CxTmbN >= Length(CxTmbTpl) then
    begin
      SetLength(CxTmbTpl, CxTmbN * 2 + 16);
      SetLength(CxTmbP0, CxTmbN * 2 + 16);
      SetLength(CxTmbPN, CxTmbN * 2 + 16);
      SetLength(CxTmbA, CxTmbN * 2 + 16);
      SetLength(CxTmbB, CxTmbN * 2 + 16);
    end;
    CxTmbTpl[CxTmbN] := t;
    CxTmbP0[CxTmbN] := p0;
    CxTmbPN[CxTmbN] := pn;
    CxTmbA[CxTmbN] := decl;
    CxTmbB[CxTmbN] := b;
    Inc(CxTmbN);
    Result := b;
    Exit;
  end;
  if CxTplN >= Length(CxTplName) then
  begin
    SetLength(CxTplName, CxTplN * 2 + 16);
    SetLength(CxTplIsClass, CxTplN * 2 + 16);
    SetLength(CxTplP0, CxTplN * 2 + 16);
    SetLength(CxTplPN, CxTplN * 2 + 16);
    SetLength(CxTplA, CxTplN * 2 + 16);
    SetLength(CxTplB, CxTplN * 2 + 16);
  end;
  CxTplP0[CxTplN] := p0;
  CxTplPN[CxTplN] := pn;
  CxTplA[CxTplN] := decl;
  CxTplB[CxTplN] := b;
  if ((CxT(decl) = 'class') or (CxT(decl) = 'struct')) and CxIsId(decl + 1) then
  begin
    CxTplIsClass[CxTplN] := True;
    CxTplName[CxTplN] := CxT(decl + 1);
  end
  else
  begin
    CxTplIsClass[CxTplN] := False;
    k := -1;
    for i := decl to b do
      if (k < 0) and CxIsP(i, '(') then k := i;
    if (k <= decl) or not CxIsId(k - 1) then
      ErrorNoPos('C++: line ' + AIntToStr(CxTokLine[decl]) + ': this kind of template is not supported yet');
    if CxT(k - 1) = 'operator' then
      ErrorNoPos('C++: line ' + AIntToStr(CxTokLine[decl]) + ': an operator template is not supported yet');
    CxTplName[CxTplN] := CxT(k - 1);
  end;
  Inc(CxTplN);
  Result := b;
end;

{ ---- pass B: rewrite and instantiate ---- }

function CxTplRewrite(const L: TCxTokList; n: Integer; var outN: Integer): TCxTokList; forward;
function CxInstClass(t: Integer; var TA: TCxArgs; const like: TCxTok): AnsiString; forward;
function CxInstFn(t: Integer; var TA: TCxArgs; const like: TCxTok): AnsiString; forward;

procedure CxArgsClear(var TA: TCxArgs);
begin
  TA.TN := 0;
  SetLength(TA.T, 0);
  TA.Cnt := 0;
end;

procedure CxArgsAdd(var TA: TCxArgs; const L: TCxTokList; n: Integer; const like: TCxTok);
var k: Integer;
begin
  if TA.Cnt > 15 then ErrorNoPos('C++: line ' + AIntToStr(like.Line) + ': too many template arguments');
  TA.St[TA.Cnt] := TA.TN;
  TA.Ln[TA.Cnt] := n;
  for k := 0 to n - 1 do CxTLPush(TA.T, TA.TN, L[k]);
  Inc(TA.Cnt);
end;

{ CxOrig[a..b] with template parameters replaced by their arguments; a bare
  injName (not followed by "<") becomes injTo -- a class's own name inside it;
  with renameFirst the first `injName(` becomes injTo -- a function's name }
function CxTplSubst(a, b, p0, pn: Integer; var TA: TCxArgs;
                    const injName, injTo: AnsiString; renameFirst: Boolean; var outN: Integer): TCxTokList;
var k, j, q: Integer;
    hit, renamed: Boolean;
    t: TCxTok;
begin
  outN := 0;
  SetLength(Result, 0);
  renamed := False;
  for k := a to b do
  begin
    t := CxOrig[k];
    hit := False;
    if t.Kind = CXK_IDENT then
    begin
      for j := 0 to pn - 1 do
        if (not hit) and (CxTpName[p0 + j] = t.S) and
           not ((k > a) and ((CxOrig[k - 1].S = '.') or (CxOrig[k - 1].S = '->'))) then
        begin
          for q := TA.St[j] to TA.St[j] + TA.Ln[j] - 1 do
            CxTLPush(Result, outN, CxMkTok(TA.T[q].Kind, TA.T[q].S, t));
          hit := True;
        end;
      if not hit and (injName <> '') and (t.S = injName) then
      begin
        if renameFirst then
        begin
          if not renamed and (k < b) and (CxOrig[k + 1].S = '(') then
          begin
            CxTLPush(Result, outN, CxMkTok(CXK_IDENT, injTo, t));
            renamed := True;
            hit := True;
          end;
        end
        else if not ((k < b) and (CxOrig[k + 1].Kind = CXK_PUNCT) and (CxOrig[k + 1].S = '<')) then
        begin
          CxTLPush(Result, outN, CxMkTok(CXK_IDENT, injTo, t));
          hit := True;
        end;
      end;
    end;
    if not hit then CxTLPush(Result, outN, t);
  end;
end;

{ the arguments of the template-id whose "<" is L[lt]: into args/argN, each
  rewritten; returns the index of the closing token; split is set when that
  token is a ">>" whose second ">" belongs to an enclosing template-id }
procedure CxTplFlushArg(var TA: TCxArgs; var cur: TCxTokList; var curN: Integer; const like: TCxTok);
var rN: Integer;
    r: TCxTokList;
begin
  r := CxTplRewrite(cur, curN, rN);
  CxArgsAdd(TA, r, rN, like);
  curN := 0;
  SetLength(cur, 0);
end;

function CxTplArgs(const L: TCxTokList; n, lt: Integer; var TA: TCxArgs; var split: Boolean): Integer;
var i, d, pd: Integer;
    cur: TCxTokList;
    curN: Integer;
begin
  CxArgsClear(TA);
  split := False;
  d := 1;
  pd := 0;
  curN := 0;
  SetLength(cur, 0);
  i := lt + 1;
  while i < n do
  begin
    if (L[i].Kind = CXK_PUNCT) and ((L[i].S = '(') or (L[i].S = '[')) then Inc(pd)
    else if (L[i].Kind = CXK_PUNCT) and ((L[i].S = ')') or (L[i].S = ']')) then Dec(pd)
    else if (pd = 0) and (L[i].Kind = CXK_PUNCT) then
    begin
      if L[i].S = '<' then Inc(d)
      else if (L[i].S = '>') or (L[i].S = '>>') then
      begin
        if (L[i].S = '>>') and (d = 2) then
        begin
          { `X<Y<int>>`: the first ">" closes Y, inside our argument }
          CxTLPush(cur, curN, CxMkTok(CXK_PUNCT, '>', L[i]));
          CxTplFlushArg(TA, cur, curN, L[lt]);
          Result := i;
          Exit;
        end;
        if d = 1 then
        begin
          if curN > 0 then CxTplFlushArg(TA, cur, curN, L[lt]);
          split := L[i].S = '>>';
          Result := i;
          Exit;
        end;
        if L[i].S = '>>' then Dec(d, 2) else Dec(d);
      end
      else if (L[i].S = ',') and (d = 1) then
      begin
        CxTplFlushArg(TA, cur, curN, L[lt]);
        Inc(i);
        Continue;
      end;
    end;
    CxTLPush(cur, curN, L[i]);
    Inc(i);
  end;
  ErrorNoPos('C++: line ' + AIntToStr(L[lt].Line) + ': unbalanced "<" in a template-id');
  Result := n - 1;
end;

{ fill missing arguments from the defaults (which may name earlier parameters) }
procedure CxTplDefaults(t: Integer; var TA: TCxArgs; const like: TCxTok);
var k, sn, rn: Integer;
    s, r: TCxTokList;
begin
  if TA.Cnt > CxTplPN[t] then
    ErrorNoPos('C++: line ' + AIntToStr(like.Line) + ': too many arguments for template ' + CxTplName[t]);
  for k := TA.Cnt to CxTplPN[t] - 1 do
  begin
    if CxTpDefA[CxTplP0[t] + k] > CxTpDefB[CxTplP0[t] + k] then
      ErrorNoPos('C++: line ' + AIntToStr(like.Line) + ': template ' + CxTplName[t] + ' needs argument ' +
                 CxTpName[CxTplP0[t] + k]);
    s := CxTplSubst(CxTpDefA[CxTplP0[t] + k], CxTpDefB[CxTplP0[t] + k], CxTplP0[t], k, TA,
                    '', '', False, sn);
    r := CxTplRewrite(s, sn, rn);
    CxArgsAdd(TA, r, rn, like);
  end;
end;

function CxTplRewrite(const L: TCxTokList; n: Integer; var outN: Integer): TCxTokList;
var i, t, j: Integer;
    TA: TCxArgs;
    split: Boolean;
    nm: AnsiString;
begin
  outN := 0;
  SetLength(Result, 0);
  i := 0;
  while i < n do
  begin
    if (L[i].Kind = CXK_IDENT) and CxTLIsP(L, n, i + 1, '<') and
       not ((i > 0) and (CxTLIsP(L, n, i - 1, '.') or CxTLIsP(L, n, i - 1, '->'))) then
    begin
      t := CxTplIdx(L[i].S, True);
      if t >= 0 then
      begin
        j := CxTplArgs(L, n, i + 1, TA, split);
        CxTplDefaults(t, TA, L[i]);
        nm := CxInstClass(t, TA, L[i]);
        CxTLPush(Result, outN, CxMkTok(CXK_IDENT, nm, L[i]));
        if split then CxTLPush(Result, outN, CxMkTok(CXK_PUNCT, '>', L[j]));
        i := j + 1;
        Continue;
      end;
      t := CxTplIdx(L[i].S, False);
      if t >= 0 then
      begin
        j := CxTplArgs(L, n, i + 1, TA, split);
        if not split and CxTLIsP(L, n, j + 1, '(') then
        begin
          CxTplDefaults(t, TA, L[i]);
          nm := CxInstFn(t, TA, L[i]);
          CxTLPush(Result, outN, CxMkTok(CXK_IDENT, nm, L[i]));
          i := j + 1;
          Continue;
        end;
      end;
    end;
    CxTLPush(Result, outN, L[i]);
    Inc(i);
  end;
end;

function CxInstName2(t: Integer; var TA: TCxArgs): AnsiString;
var k, q, n: Integer;
    one: TCxTokList;
begin
  Result := CxTplName[t];
  for k := 0 to CxTplPN[t] - 1 do
  begin
    n := 0;
    SetLength(one, 0);
    for q := TA.St[k] to TA.St[k] + TA.Ln[k] - 1 do CxTLPush(one, n, TA.T[q]);
    Result := Result + '__' + CxMangleArg(one, n);
  end;
end;

procedure CxInstAdd(const nm: AnsiString; t: Integer; var TA: TCxArgs);
var k: Integer;
begin
  if CxInstN >= Length(CxInstName) then
  begin
    SetLength(CxInstName, CxInstN * 2 + 16);
    SetLength(CxInstTpl, CxInstN * 2 + 16);
    SetLength(CxInstArgSt, CxInstN * 2 + 16);
    SetLength(CxInstArgLn, CxInstN * 2 + 16);
  end;
  CxInstName[CxInstN] := nm;
  CxInstTpl[CxInstN] := t;
  CxInstArgSt[CxInstN] := CxInstArgTN;
  CxInstArgLn[CxInstN] := 0;
  if TA.Cnt > 0 then
  begin
    for k := TA.St[0] to TA.St[0] + TA.Ln[0] - 1 do CxTLPush(CxInstArgT, CxInstArgTN, TA.T[k]);
    CxInstArgLn[CxInstN] := TA.Ln[0];
  end;
  Inc(CxInstN);
end;

procedure CxTOutAppend(const L: TCxTokList; n: Integer);
var k: Integer;
begin
  for k := 0 to n - 1 do CxTLPush(CxTOut, CxTOutN, L[k]);
end;

function CxInstClass(t: Integer; var TA: TCxArgs; const like: TCxTok): AnsiString;
var s, r: TCxTokList;
    sn, rn, m: Integer;
begin
  Result := CxInstName2(t, TA);
  if CxInstIdx(Result) >= 0 then Exit;
  CxInstAdd(Result, t, TA);
  s := CxTplSubst(CxTplA[t], CxTplB[t], CxTplP0[t], CxTplPN[t], TA, CxTplName[t], Result, False, sn);
  r := CxTplRewrite(s, sn, rn);
  CxTOutAppend(r, rn);
  for m := 0 to CxTmbN - 1 do
    if CxTmbTpl[m] = t then
    begin
      if CxTmbPN[m] <> CxTplPN[t] then
        ErrorNoPos('C++: line ' + AIntToStr(CxOrig[CxTmbA[m]].Line) + ': a member of ' + CxTplName[t] +
                   ' with a different template parameter list');
      s := CxTplSubst(CxTmbA[m], CxTmbB[m], CxTmbP0[m], CxTmbPN[m], TA, CxTplName[t], Result, False, sn);
      r := CxTplRewrite(s, sn, rn);
      CxTOutAppend(r, rn);
    end;
end;

function CxInstFn(t: Integer; var TA: TCxArgs; const like: TCxTok): AnsiString;
var s, r: TCxTokList;
    sn, rn: Integer;
begin
  Result := CxInstName2(t, TA);
  if CxInstIdx(Result) >= 0 then Exit;
  CxInstAdd(Result, t, TA);
  s := CxTplSubst(CxTplA[t], CxTplB[t], CxTplP0[t], CxTplPN[t], TA, CxTplName[t], Result, True, sn);
  r := CxTplRewrite(s, sn, rn);
  CxLastFnStart := CxTOutN;
  CxTOutAppend(r, rn);
end;

procedure CxTemplatePass;
var a, b, i, n: Integer;
    any: Boolean;
    L, R: TCxTokList;
    ln, rn: Integer;
begin
  any := False;
  for i := 0 to CxTokN - 1 do
    if (CxTokKind[i] = CXK_IDENT) and (CxTokS[i] = 'template') and CxFileLower[CxTokFile[i]] then any := True;
  CxTplN := 0; CxTpN := 0; CxTmbN := 0; CxInstN := 0; CxInstArgTN := 0;
  if not any then Exit;
  { pass A }
  a := 0;
  while a < CxTokN do
  begin
    if CxTokKind[a] = CXK_EOF then Break;
    if (CxTokKind[a] = CXK_MARK) or not CxFileLower[CxTokFile[a]] then begin Inc(a); Continue; end;
    if (CxT(a) = 'extern') and (CxTokKind[a + 1] = CXK_STR) and CxIsP(a + 2, '{') then begin a := a + 3; Continue; end;
    if CxIsP(a, '}') or CxIsP(a, ';') then begin Inc(a); Continue; end;
    if CxT(a) = 'template' then a := CxTplCollect(a) + 1
    else a := CxItemEnd(a) + 1;
  end;
  CxOrigN := CxTokN;
  SetLength(CxOrig, CxTokN);
  for i := 0 to CxTokN - 1 do CxOrig[i] := CxTokAt(i);
  { pass B }
  CxTOutN := 0;
  SetLength(CxTOut, 0);
  a := 0;
  while a < CxOrigN do
  begin
    if (CxOrig[a].Kind = CXK_EOF) or (CxOrig[a].Kind = CXK_MARK) or not CxFileLower[CxOrig[a].Fil] or
       (CxT(a) = 'extern') and (CxTokKind[a + 1] = CXK_STR) and CxIsP(a + 2, '{') or
       CxIsP(a, '}') or CxIsP(a, ';') then
    begin
      CxTLPush(CxTOut, CxTOutN, CxOrig[a]);
      Inc(a);
      Continue;
    end;
    if CxT(a) = 'template' then
    begin
      a := CxItemEnd(CxAngleEnd(a + 1) + 1) + 1;
      Continue;
    end;
    b := CxItemEnd(a);
    ln := 0;
    SetLength(L, 0);
    for i := a to b do CxTLPush(L, ln, CxOrig[i]);
    R := CxTplRewrite(L, ln, rn);
    CxTOutAppend(R, rn);
    a := b + 1;
  end;
  { back into the token arrays }
  n := CxTOutN;
  SetLength(CxTokKind, n + 16);
  SetLength(CxTokS, n + 16);
  SetLength(CxTokLine, n + 16);
  SetLength(CxTokFile, n + 16);
  SetLength(CxTokOff, n + 16);
  SetLength(CxTokEnd, n + 16);
  for i := 0 to n - 1 do
  begin
    CxTokKind[i] := CxTOut[i].Kind;
    CxTokS[i] := CxTOut[i].S;
    CxTokLine[i] := CxTOut[i].Line;
    CxTokFile[i] := CxTOut[i].Fil;
    CxTokOff[i] := CxTOut[i].Off;
    CxTokEnd[i] := CxTOut[i].En;
  end;
  CxTokN := n;
end;

{ ---- function templates called with deduced arguments ----------------------------
  The parameter types are matched against the argument types: `T`, `T *`,
  `const T &` take T from the argument (less the pointers written), `X<T>`
  takes it from an instance of X. The instance is instantiated as in the
  template pass, its tokens appended to the stream (so the main loop lowers it
  at the end, with every class it needs before it), and its prototype is put
  in front of the item that called it. }

function CxIsFnTemplate(const nm: AnsiString): Boolean;
begin
  Result := CxTplIdx(nm, False) >= 0;
end;

{ the C spelling of a deduced type as tokens: `unsigned int *` }
procedure CxTyToks(const ty: TCxTy; stars: Integer; var L: TCxTokList; var n: Integer;
                   const like: TCxTok);
var b, w: AnsiString;
    i, k: Integer;
begin
  n := 0;
  SetLength(L, 0);
  b := ty.Base;
  if b = '__cx_null' then b := 'int';
  w := '';
  for i := 1 to Length(b) + 1 do
    if (i > Length(b)) or (b[i] = ' ') then
    begin
      if w <> '' then CxTLPush(L, n, CxMkTok(CXK_IDENT, w, like));
      w := '';
    end
    else w := w + b[i];
  for k := 1 to ty.Ptr - stars do CxTLPush(L, n, CxMkTok(CXK_PUNCT, '*', like));
end;

function CxOrigMatch(i: Integer): Integer;
var d: Integer;
begin
  d := 0;
  Result := i;
  while Result < CxOrigN do
  begin
    if (CxOrig[Result].Kind = CXK_PUNCT) and ((CxOrig[Result].S = '(') or (CxOrig[Result].S = '[')) then Inc(d)
    else if (CxOrig[Result].Kind = CXK_PUNCT) and ((CxOrig[Result].S = ')') or (CxOrig[Result].S = ']')) then
    begin
      Dec(d);
      if d = 0 then Exit;
    end;
    Inc(Result);
  end;
end;

function CxOrigIsP(i: Integer; const p: AnsiString): Boolean;
begin
  Result := (i >= 0) and (i < CxOrigN) and (CxOrig[i].Kind = CXK_PUNCT) and (CxOrig[i].S = p);
end;

function CxTplParamIdx(t: Integer; const nm: AnsiString): Integer;
var j: Integer;
begin
  Result := -1;
  for j := 0 to CxTplPN[t] - 1 do
    if CxTpName[CxTplP0[t] + j] = nm then begin Result := j; Exit; end;
end;

{ token ranges already lowered out of order (CxLowerNow): the main loop skips them }
var
  CxDoneA, CxDoneB: array of Integer;
  CxDoneN: Integer;

{ lower the file-scope items in tokens a0..b0 NOW, in front of the current
  item, with the state of whatever is being lowered saved around it }
procedure CxLowerNow(a0, b0: Integer);
var sVarName: array of AnsiString;
    sVarTy: array of TCxTy;
    sVarDepth, sLoopDepth, sPendFn, sPendBody, sPendA, sPendB: array of Integer;
    sLoopSw: array of Boolean;
    sVarN, sDepth, sLoopN, sCurCls, sCurFn, sP, sPendN, sCond, sExtC, start, a, b, k: Integer;
    sIsDtor: Boolean;
    sStatic, tail: AnsiString;
begin
  sVarN := CxVarN;
  SetLength(sVarName, sVarN + 1);
  SetLength(sVarTy, sVarN + 1);
  SetLength(sVarDepth, sVarN + 1);
  for k := 0 to sVarN - 1 do
  begin
    sVarName[k] := CxVarName[k];
    sVarTy[k] := CxVarTy[k];
    sVarDepth[k] := CxVarDepth[k];
  end;
  sLoopN := CxLoopN;
  SetLength(sLoopDepth, sLoopN + 1);
  SetLength(sLoopSw, sLoopN + 1);
  for k := 0 to sLoopN - 1 do
  begin
    sLoopDepth[k] := CxLoopDepth[k];
    sLoopSw[k] := CxLoopIsSwitch[k];
  end;
  sPendN := CxPendN;
  SetLength(sPendFn, sPendN + 1);
  SetLength(sPendBody, sPendN + 1);
  SetLength(sPendA, sPendN + 1);
  SetLength(sPendB, sPendN + 1);
  for k := 0 to sPendN - 1 do
  begin
    sPendFn[k] := CxPendFn[k];
    sPendBody[k] := CxPendBody[k];
    sPendA[k] := CxPendInitA[k];
    sPendB[k] := CxPendInitB[k];
  end;
  sDepth := CxDepth; sCurCls := CxCurCls; sCurFn := CxCurFn; sIsDtor := CxCurIsDtor;
  sP := CxP; sStatic := CxStaticDefs; sCond := CxCondDepth; sExtC := CxInExternC;
  start := CxItemOutStart;
  tail := Copy(CxOut, start + 1, CxOutLen - start);
  CxOutLen := start;
  CxPendN := 0;
  CxCondDepth := 0;
  CxInExternC := 0;
  a := a0;
  while a <= b0 do
  begin
    CxItemOutStart := CxOutLen;
    CxP := a;
    b := CxItemEnd(a);
    if ((CxT(a) = 'class') or (CxT(a) = 'struct')) and CxIsId(a + 1) and
       (CxIsP(a + 2, '{') or CxIsP(a + 2, ':')) then
      CxClassDef(a, b)
    else
      CxFileFn(a, b);
    a := b + 1;
  end;
  { back: the inserted text stays in front of the item that asked for it }
  k := CxOutLen - start;
  CxEmit(tail);
  CxItemOutStart := start + k;
  CxInsShift := CxInsShift + k;
  CxVarN := sVarN;
  for k := 0 to sVarN - 1 do
  begin
    CxVarName[k] := sVarName[k];
    CxVarTy[k] := sVarTy[k];
    CxVarDepth[k] := sVarDepth[k];
  end;
  CxLoopN := sLoopN;
  for k := 0 to sLoopN - 1 do
  begin
    CxLoopDepth[k] := sLoopDepth[k];
    CxLoopIsSwitch[k] := sLoopSw[k];
  end;
  CxPendN := sPendN;
  for k := 0 to sPendN - 1 do
  begin
    CxPendFn[k] := sPendFn[k];
    CxPendBody[k] := sPendBody[k];
    CxPendInitA[k] := sPendA[k];
    CxPendInitB[k] := sPendB[k];
  end;
  CxDepth := sDepth; CxCurCls := sCurCls; CxCurFn := sCurFn; CxCurIsDtor := sIsDtor;
  CxP := sP; CxStaticDefs := sStatic; CxCondDepth := sCond; CxInExternC := sExtC;
end;

function CxTplCall(const nm: AnsiString; var txt: AnsiString; var ty: TCxTy): Boolean;
var t, i, lp, rp, st, d, k, pk, j, stars, n, cn, eofI, fnStart, f, inst, q: Integer;
    core: array[0..15] of Integer;
    got: array[0..15] of Boolean;
    gotT: array[0..15] of TCxTokList;
    gotN: array[0..15] of Integer;
    TA: TCxArgs;
    L: TCxTokList;
    like, eofTok: TCxTok;
    nm2, pre, tail: AnsiString;
    rt: TCxTy;
    isStatic: Boolean;
    argI: array of AnsiString;
    argTy: array of TCxTy;
    argL: array of Boolean;
    argN: Integer;
begin
  Result := False;
  t := CxTplIdx(nm, False);
  if t < 0 then Exit;
  { the instantiation below parses parameters, which may reuse CxArg* }
  argN := CxArgN;
  SetLength(argI, argN + 1);
  SetLength(argTy, argN + 1);
  SetLength(argL, argN + 1);
  for k := 0 to argN - 1 do
  begin
    argI[k] := CxArgText[k];
    argTy[k] := CxArgTy[k];
    argL[k] := CxArgLval[k];
  end;
  like := CxOrig[CxTplA[t]];
  if CxTplPN[t] > 16 then Exit;
  for j := 0 to CxTplPN[t] - 1 do got[j] := False;
  { the declarator's parameter list }
  lp := -1;
  for i := CxTplA[t] to CxTplB[t] - 1 do
    if (lp < 0) and (CxOrig[i].Kind = CXK_IDENT) and (CxOrig[i].S = nm) and CxOrigIsP(i + 1, '(') then lp := i + 1;
  if lp < 0 then Exit;
  rp := CxOrigMatch(lp);
  pk := 0;
  st := lp + 1;
  d := 0;
  i := lp + 1;
  while (i <= rp) and (rp > lp + 1) do
  begin
    if (i < rp) and (CxOrigIsP(i, '(') or CxOrigIsP(i, '<') or CxOrigIsP(i, '[')) then Inc(d)
    else if (i < rp) and (CxOrigIsP(i, ')') or CxOrigIsP(i, '>') or CxOrigIsP(i, ']')) then Dec(d)
    else if (i = rp) or ((d = 0) and CxOrigIsP(i, ',')) then
    begin
      if pk < argN then
      begin
        { the type's core: qualifiers, "&" and the name dropped }
        cn := 0;
        for k := st to i - 1 do
        begin
          if CxOrigIsP(k, '=') then Break;
          if (CxOrig[k].Kind = CXK_IDENT) and ((CxOrig[k].S = 'const') or (CxOrig[k].S = 'volatile') or
             (CxOrig[k].S = 'typename') or (CxOrig[k].S = 'struct') or (CxOrig[k].S = 'class')) then Continue;
          if CxOrigIsP(k, '&') or CxOrigIsP(k, '&&') then Continue;
          if cn < 16 then core[cn] := k;
          Inc(cn);
        end;
        if (cn >= 2) and (CxOrig[core[cn - 1]].Kind = CXK_IDENT) and
           ((CxOrig[core[cn - 2]].Kind = CXK_IDENT) or CxOrigIsP(core[cn - 2], '*') or
            CxOrigIsP(core[cn - 2], '>')) then
          Dec(cn);
        stars := 0;
        while (cn > 0) and CxOrigIsP(core[cn - 1], '*') do
        begin
          Inc(stars);
          Dec(cn);
        end;
        if (cn = 1) and (CxOrig[core[0]].Kind = CXK_IDENT) then
        begin
          j := CxTplParamIdx(t, CxOrig[core[0]].S);
          if (j >= 0) and not got[j] and (argTy[pk].Base <> '') and (argTy[pk].Ptr >= stars) then
          begin
            CxTyToks(argTy[pk], stars, L, n, like);
            gotT[j] := L;
            gotN[j] := n;
            got[j] := True;
          end;
        end
        else if (cn = 4) and (CxOrig[core[0]].Kind = CXK_IDENT) and CxOrigIsP(core[1], '<') and
                CxOrigIsP(core[3], '>') then
        begin
          j := CxTplParamIdx(t, CxOrig[core[2]].S);
          inst := CxInstIdx(argTy[pk].Base);
          if (j >= 0) and not got[j] and (inst >= 0) and (CxTplName[CxInstTpl[inst]] = CxOrig[core[0]].S) and
             (argTy[pk].Ptr = stars) then
          begin
            n := 0;
            SetLength(L, 0);
            for q := CxInstArgSt[inst] to CxInstArgSt[inst] + CxInstArgLn[inst] - 1 do
              CxTLPush(L, n, CxInstArgT[q]);
            gotT[j] := L;
            gotN[j] := n;
            got[j] := True;
          end;
        end;
      end;
      Inc(pk);
      st := i + 1;
    end;
    Inc(i);
  end;
  CxArgsClear(TA);
  for j := 0 to CxTplPN[t] - 1 do
  begin
    if not got[j] then Break;
    CxArgsAdd(TA, gotT[j], gotN[j], like);
  end;
  CxTplDefaults(t, TA, like);
  nm2 := CxInstName2(t, TA);
  if (CxInstIdx(nm2) < 0) and (CxFindFn(-1, nm2, '') < 0) then
  begin
    CxTOutN := 0;
    SetLength(CxTOut, 0);
    nm2 := CxInstFn(t, TA, like);
    { append in front of the end-of-file token, which moves after them }
    eofI := CxTokN - 1;
    if CxTokKind[eofI] <> CXK_EOF then CxErr('internal: the token stream lost its end');
    eofTok := CxTokAt(eofI);
    CxTokN := eofI;
    for k := 0 to CxTOutN - 1 do
      CxAddTok(CxTOut[k].Kind, CxTOut[k].S, CxTOut[k].Line, CxTOut[k].Fil, CxTOut[k].Off, CxTOut[k].En);
    CxAddTok(eofTok.Kind, eofTok.S, eofTok.Line, eofTok.Fil, eofTok.Off, eofTok.En);
    fnStart := eofI + CxLastFnStart;
    { the classes it instantiated are needed by its prototype and by this
      caller: lowered now, and skipped by the main loop later }
    if CxLastFnStart > 0 then
    begin
      if CxDoneN >= Length(CxDoneA) then
      begin
        SetLength(CxDoneA, CxDoneN * 2 + 8);
        SetLength(CxDoneB, CxDoneN * 2 + 8);
      end;
      CxDoneA[CxDoneN] := eofI;
      CxDoneB[CxDoneN] := fnStart - 1;
      Inc(CxDoneN);
      CxLowerNow(eofI, fnStart - 1);
    end;
    { its record now, so this call resolves; the definition is lowered at the end }
    lp := -1;
    for i := fnStart to CxTokN - 2 do
      if (lp < 0) and CxIsId(i) and (CxT(i) = nm2) and CxIsP(i + 1, '(') then lp := i + 1;
    if lp < 0 then CxErr('internal: instance ' + nm2 + ' has no declarator');
    isStatic := False;
    for i := fnStart to lp - 1 do
      if (CxT(i) = 'static') or (CxT(i) = 'inline') or (CxT(i) = '__inline') or (CxT(i) = '__inline__') then
        isStatic := True;
    f := CxNewFn;
    CxFnName[f] := nm2;
    CxParseParams(f, lp, CxMatch(lp));
    CxFnSig[f] := CxFnSigKey(f);
    CxTyFromToks(fnStart, lp - 2, rt);
    CxFnRet[f] := rt;
    CxFnRetC[f] := CxTyC(rt);
    CxSetMangled(f);
    pre := CxFnRetC[f] + ' ' + CxFnMangled[f] + '(' + CxFnParamsC(f) + '); ';
    if isStatic then pre := 'static ' + pre;
    tail := Copy(CxOut, CxItemOutStart + 1, CxOutLen - CxItemOutStart);
    CxOutLen := CxItemOutStart;
    CxEmit(pre);
    CxEmit(tail);
    CxItemOutStart := CxItemOutStart + Length(pre);
    CxInsShift := CxInsShift + Length(pre);
  end;
  CxArgN := argN;
  for k := 0 to argN - 1 do
  begin
    CxArgText[k] := argI[k];
    CxArgTy[k] := argTy[k];
    CxArgLval[k] := argL[k];
  end;
  f := CxResolve(-1, nm2);
  if f < 0 then CxErr('the instance ' + nm2 + ' does not take these arguments');
  txt := CxFnMangled[f] + '(' + CxCallArgs(f) + ')';
  ty := CxFnRet[f];
  if ty.Ref then
  begin
    txt := '(*' + txt + ')';
    ty.Ref := False;
    ty.Lval := True;
  end
  else CxMaybeTemp(txt, ty);
  Result := True;
end;

{ ---- names that live in a scope: scoped enums, nested types, friends ---------------
  On tokens, after the templates are instantiated.
  `enum class E { A }` is `enum E { E__A }`, and `E::A` is `E__A`.
  A type defined inside a class -- enum, struct, class, union, typedef -- is
  hoisted in front of the class as `Outer__Name` (its enumerators too); inside
  the class and inside its out-of-class members the bare name means it, and
  `Outer::Name` means it everywhere.
  A friend declaration is dropped (access is not checked); a friend function
  defined inside the class is a free function, moved after the class. }

var
  CxNsOuter, CxNsShort, CxNsLong: array of AnsiString;
  CxNsN2: Integer;

procedure CxNestAdd(const outer, short: AnsiString);
begin
  if CxNsN2 >= Length(CxNsOuter) then
  begin
    SetLength(CxNsOuter, CxNsN2 * 2 + 16);
    SetLength(CxNsShort, CxNsN2 * 2 + 16);
    SetLength(CxNsLong, CxNsN2 * 2 + 16);
  end;
  CxNsOuter[CxNsN2] := outer;
  CxNsShort[CxNsN2] := short;
  CxNsLong[CxNsN2] := outer + '__' + short;
  Inc(CxNsN2);
end;

function CxNestLong(const outer, short: AnsiString): AnsiString;
var k: Integer;
begin
  Result := '';
  if outer = '' then Exit;
  for k := 0 to CxNsN2 - 1 do
    if (CxNsOuter[k] = outer) and (CxNsShort[k] = short) then
    begin
      Result := CxNsLong[k];
      Exit;
    end;
end;

procedure CxNestedPass;
var i, j, k, a, b, lb, rb, m, e, rb2, n, h, cn, d: Integer;
    del, hz, fz, seenParen: Boolean;
    dl, hzA, fzA: array of Boolean;
    nm, scope: array of AnsiString;
    hA, hB, hSemi, hCls: array of Integer;      { hoisted ranges: tokens hA..hB, plus ";" }
    hN: Integer;
    cA, cB: array of Integer;                   { class items that hoist or move friends }
    clsN: Integer;
    outer, x: AnsiString;
    L: TCxTokList;
    tk: TCxTok;
    any: Boolean;

  procedure Hoist(f, t, semi: Integer);
  begin
    if hN >= Length(hA) then
    begin
      SetLength(hA, hN * 2 + 8);
      SetLength(hB, hN * 2 + 8);
      SetLength(hSemi, hN * 2 + 8);
      SetLength(hCls, hN * 2 + 8);
    end;
    hA[hN] := f;
    hB[hN] := t;
    hSemi[hN] := semi;
    hCls[hN] := clsN;
    Inc(hN);
  end;

  { the enumerators of the enum body lb..rb, renamed into `outer` }
  procedure Enumerators(lb, rb: Integer; const outer: AnsiString);
  var k, d: Integer;
      expect: Boolean;
  begin
    expect := True;
    d := 0;
    for k := lb + 1 to rb - 1 do
    begin
      if CxIsP(k, '(') or CxIsP(k, '[') or CxIsP(k, '{') then Inc(d)
      else if CxIsP(k, ')') or CxIsP(k, ']') or CxIsP(k, '}') then Dec(d)
      else if (d = 0) and CxIsP(k, ',') then expect := True
      else if expect and CxIsId(k) then
      begin
        CxNestAdd(outer, CxT(k));
        expect := False;
      end;
    end;
  end;

  procedure PutTok(i: Integer);
  begin
    if dl[i] then Exit;
    tk := CxTokAt(i);
    tk.S := nm[i];
    CxTLPush(L, n, tk);
  end;

begin
  any := False;
  for i := 0 to CxTokN - 2 do
    if CxFileLower[CxTokFile[i]] and (CxTokKind[i] = CXK_IDENT) and
       ((CxTokS[i] = 'friend') or (CxTokS[i] = 'enum') or (CxTokS[i] = 'typedef') or
        (CxTokS[i] = 'struct') or (CxTokS[i] = 'class') or (CxTokS[i] = 'union')) then any := True;
  if not any then Exit;
  CxNsN2 := 0;
  hN := 0;
  clsN := 0;
  SetLength(dl, CxTokN);
  SetLength(hzA, CxTokN);
  SetLength(fzA, CxTokN);
  SetLength(nm, CxTokN);
  SetLength(scope, CxTokN);
  for i := 0 to CxTokN - 1 do
  begin
    dl[i] := False;
    hzA[i] := False;
    fzA[i] := False;
    nm[i] := CxTokS[i];
    scope[i] := '';
  end;
  { scoped enums }
  for i := 0 to CxTokN - 3 do
    if CxFileLower[CxTokFile[i]] and (CxT(i) = 'enum') and ((CxT(i + 1) = 'class') or (CxT(i + 1) = 'struct')) and
       CxIsId(i + 2) then
    begin
      dl[i + 1] := True;
      j := i + 3;
      if CxIsP(j, ':') then
        while (j < CxTokN) and not CxIsP(j, '{') and not CxIsP(j, ';') do
        begin
          dl[j] := True;
          Inc(j);
        end;
      if CxIsP(j, '{') then
      begin
        Enumerators(j, CxMatch(j), CxT(i + 2));
        for k := j + 1 to CxMatch(j) - 1 do
          if CxIsId(k) and (CxNestLong(CxT(i + 2), CxT(k)) <> '') and not CxIsP(k - 1, '.') and
             not CxIsP(k - 1, '->') then
            scope[k] := CxT(i + 2);
      end;
    end;
  { classes: nested types and friends }
  a := 0;
  while a < CxTokN do
  begin
    if CxTokKind[a] = CXK_EOF then Break;
    if (CxTokKind[a] = CXK_MARK) or not CxFileLower[CxTokFile[a]] then begin Inc(a); Continue; end;
    b := CxItemEnd(a);
    if ((CxT(a) = 'class') or (CxT(a) = 'struct')) and CxIsId(a + 1) then
    begin
      lb := a + 2;
      while (lb <= b) and not CxIsP(lb, '{') and not CxIsP(lb, ';') and not CxIsP(lb, '(') do Inc(lb);
      if (lb <= b) and CxIsP(lb, '{') then
      begin
        outer := CxT(a + 1);
        rb := CxMatch(lb);
        for k := a to b do scope[k] := outer;
        m := lb + 1;
        while m < rb do
        begin
          if (CxTokKind[m] = CXK_MARK) or CxIsP(m, ';') then begin Inc(m); Continue; end;
          if CxIsId(m) and ((CxT(m) = 'public') or (CxT(m) = 'private') or (CxT(m) = 'protected')) and
             CxIsP(m + 1, ':') then
          begin
            m := m + 2;
            Continue;
          end;
          if (CxT(m) = 'typedef') then
          begin
            e := m;
            while (e < rb) and not CxIsP(e, ';') do
            begin
              if CxIsP(e, '{') then e := CxMatch(e);
              Inc(e);
            end;
            { the declared name: the last identifier, or the one after "(*" }
            x := '';
            for k := m + 1 to e - 1 do
              if CxIsId(k) and (x = '') and CxIsP(k - 1, '*') and CxIsP(k - 2, '(') then x := CxT(k);
            if x = '' then
              for k := m + 1 to e - 1 do
                if CxIsId(k) then x := CxT(k);
            if x <> '' then CxNestAdd(outer, x);
            for k := m + 1 to e - 1 do
              if CxIsP(k, '{') and (CxT(k - 1) = 'enum') then Enumerators(k, CxMatch(k), outer)
              else if CxIsP(k, '{') and CxIsP(k - 2, 'enum') then Enumerators(k, CxMatch(k), outer);
            for k := m to e do hzA[k] := True;
            Hoist(m, e, -1);
            m := e + 1;
            Continue;
          end;
          if ((CxT(m) = 'enum') or (CxT(m) = 'struct') or (CxT(m) = 'class') or (CxT(m) = 'union')) and
             (CxIsP(m + 1, '{') or (CxIsId(m + 1) and (CxIsP(m + 2, '{') or
              ((CxT(m) <> 'enum') and CxIsP(m + 2, ':'))))) then
          begin
            j := m + 1;
            while not CxIsP(j, '{') do Inc(j);
            rb2 := CxMatch(j);
            if CxIsId(m + 1) then CxNestAdd(outer, CxT(m + 1));
            if CxT(m) = 'enum' then Enumerators(j, rb2, outer);
            if not CxIsId(m + 1) and (CxT(m) <> 'enum') then
            begin
              { an anonymous struct or union member: left in place }
              m := rb2 + 1;
              Continue;
            end;
            if CxIsP(rb2 + 1, ';') then
            begin
              for k := m to rb2 + 1 do hzA[k] := True;
              Hoist(m, rb2 + 1, -1);
              m := rb2 + 2;
            end
            else
            begin
              { `struct X { ... } x;`: the definition hoisted, `struct X x;` stays }
              if not CxIsId(m + 1) then
                CxErr('an anonymous enum with declarators inside a class is not supported yet');
              for k := m + 2 to rb2 do hzA[k] := True;
              Hoist(m, rb2, rb2);
              m := rb2 + 1;
            end;
            Continue;
          end;
          { any other member: to its ";" or the end of its body }
          e := m;
          seenParen := False;
          while e < rb do
          begin
            if CxIsP(e, ';') then Break;
            if CxIsP(e, '(') then
            begin
              seenParen := True;
              e := CxMatch(e);
            end
            else if CxIsP(e, '[') then e := CxMatch(e)
            else if CxIsP(e, '{') then
            begin
              if seenParen and (CxIsP(e - 1, ')') or CxIsP(e - 1, '}') or (CxT(e - 1) = 'const') or
                 (CxT(e - 1) = 'override') or (CxT(e - 1) = 'final') or (CxT(e - 1) = 'noexcept')) then
              begin
                e := CxMatch(e);
                Break;
              end;
              e := CxMatch(e);
            end;
            Inc(e);
          end;
          if CxT(m) = 'friend' then
          begin
            if CxIsP(e, '}') then
            begin
              { defined here: a free function, after the class }
              for k := m + 1 to e do fzA[k] := True;
              for k := m + 1 to e do scope[k] := '';
            end
            else
              for k := m + 1 to e do dl[k] := True;
            dl[m] := True;
          end;
          m := e + 1;
        end;
        if clsN >= Length(cA) then
        begin
          SetLength(cA, clsN * 2 + 8);
          SetLength(cB, clsN * 2 + 8);
        end;
        cA[clsN] := a;
        cB[clsN] := b;
        Inc(clsN);
      end;
    end;
    a := b + 1;
  end;
  { out-of-class members: the scope of their class }
  a := 0;
  while a < CxTokN do
  begin
    if CxTokKind[a] = CXK_EOF then Break;
    if (CxTokKind[a] = CXK_MARK) or not CxFileLower[CxTokFile[a]] then begin Inc(a); Continue; end;
    b := CxItemEnd(a);
    if scope[a] = '' then
    begin
      outer := '';
      d := 0;
      k := a;
      while (k < b) and (outer = '') do
      begin
        if CxIsP(k, '{') or CxIsP(k, '=') then Break;
        if CxIsId(k) and CxIsP(k + 1, '::') and (CxNestLong(CxT(k), '') = '') then
          for j := 0 to clsN - 1 do
            if CxT(cA[j] + 1) = CxT(k) then outer := CxT(k);
        Inc(k);
      end;
      if outer <> '' then
        for k := a to b do
          if scope[k] = '' then scope[k] := outer;
    end;
    a := b + 1;
  end;
  if CxNsN2 = 0 then
  begin
    { only friends, perhaps }
    hz := False;
    for i := 0 to CxTokN - 1 do
      if dl[i] or fzA[i] then hz := True;
    if not hz then Exit;
  end;
  { the names }
  for i := 0 to CxTokN - 1 do
  begin
    if dl[i] or (CxTokKind[i] <> CXK_IDENT) or not CxFileLower[CxTokFile[i]] then Continue;
    if (i > 0) and (CxIsP(i - 1, '.') or CxIsP(i - 1, '->') or CxIsP(i - 1, '::')) then Continue;
    if CxIsP(i + 1, '::') and CxIsId(i + 2) then
    begin
      x := CxNestLong(CxTokS[i], CxTokS[i + 2]);
      if x <> '' then
      begin
        nm[i] := x;
        dl[i + 1] := True;
        dl[i + 2] := True;
        Continue;
      end;
    end;
    x := CxNestLong(scope[i], CxTokS[i]);
    if x <> '' then nm[i] := x;
  end;
  { out, in the new order }
  n := 0;
  SetLength(L, 0);
  i := 0;
  cn := 0;
  while i < CxTokN do
  begin
    if (cn < clsN) and (i = cA[cn]) then
    begin
      for h := 0 to hN - 1 do
        if hCls[h] = cn then
        begin
          for k := hA[h] to hB[h] do PutTok(k);
          if hSemi[h] >= 0 then
          begin
            tk := CxTokAt(hSemi[h]);
            tk.Kind := CXK_PUNCT;
            tk.S := ';';
            CxTLPush(L, n, tk);
          end;
        end;
      for k := cA[cn] to cB[cn] do
        if not hzA[k] and not fzA[k] then PutTok(k);
      for k := cA[cn] to cB[cn] do
        if fzA[k] then PutTok(k);
      i := cB[cn] + 1;
      Inc(cn);
      Continue;
    end;
    PutTok(i);
    Inc(i);
  end;
  SetLength(CxTokKind, n + 16);
  SetLength(CxTokS, n + 16);
  SetLength(CxTokLine, n + 16);
  SetLength(CxTokFile, n + 16);
  SetLength(CxTokOff, n + 16);
  SetLength(CxTokEnd, n + 16);
  for i := 0 to n - 1 do
  begin
    CxTokKind[i] := L[i].Kind;
    CxTokS[i] := L[i].S;
    CxTokLine[i] := L[i].Line;
    CxTokFile[i] := L[i].Fil;
    CxTokOff[i] := L[i].Off;
    CxTokEnd[i] := L[i].En;
  end;
  CxTokN := n;
end;

{ `typedef X Name;` (or `using Name = X;`) where X is a class of the program:
  Name is X, so every later Name is spelled X and the typedef dropped -- the
  class then has one name for constructors, overloads and mangling }
procedure CxClassAliasPass;
var i, a, b, k, n, j: Integer;
    isCls, dl: array of Boolean;
    nm: array of AnsiString;
    aliasFrom, aliasTo: array of AnsiString;
    aN: Integer;
    x: AnsiString;
    any: Boolean;
    L: TCxTokList;
    tk: TCxTok;

  function IsClassName(const s: AnsiString): Boolean;
  var q: Integer;
  begin
    Result := False;
    for q := 0 to CxTokN - 3 do
      if ((CxTokS[q] = 'class') or (CxTokS[q] = 'struct')) and (CxTokKind[q] = CXK_IDENT) and
         (CxTokS[q + 1] = s) and (CxTokKind[q + 1] = CXK_IDENT) and
         ((CxTokS[q + 2] = '{') or (CxTokS[q + 2] = ':')) and (CxTokKind[q + 2] = CXK_PUNCT) then
      begin
        Result := True;
        Exit;
      end;
  end;

begin
  any := False;
  for i := 0 to CxTokN - 4 do
    if (CxTokKind[i] = CXK_IDENT) and (CxTokS[i] = 'typedef') and CxFileLower[CxTokFile[i]] and
       CxIsId(i + 1) and CxIsId(i + 2) and CxIsP(i + 3, ';') then any := True;
  if not any then Exit;
  SetLength(dl, CxTokN);
  SetLength(nm, CxTokN);
  for i := 0 to CxTokN - 1 do
  begin
    dl[i] := False;
    nm[i] := CxTokS[i];
  end;
  aN := 0;
  for i := 0 to CxTokN - 1 do
  begin
    if (CxTokKind[i] = CXK_IDENT) and CxFileLower[CxTokFile[i]] and
       not ((i > 0) and (CxIsP(i - 1, '.') or CxIsP(i - 1, '->') or CxIsP(i - 1, '::'))) then
      for j := 0 to aN - 1 do
        if nm[i] = aliasFrom[j] then nm[i] := aliasTo[j];
    if (CxTokKind[i] = CXK_IDENT) and (CxTokS[i] = 'typedef') and CxFileLower[CxTokFile[i]] and
       (i + 3 < CxTokN) and CxIsId(i + 1) and CxIsId(i + 2) and CxIsP(i + 3, ';') and
       IsClassName(CxTokS[i + 1]) then
    begin
      x := CxTokS[i + 1];
      for j := 0 to aN - 1 do
        if x = aliasFrom[j] then x := aliasTo[j];
      if aN >= Length(aliasFrom) then
      begin
        SetLength(aliasFrom, aN * 2 + 8);
        SetLength(aliasTo, aN * 2 + 8);
      end;
      aliasFrom[aN] := CxTokS[i + 2];
      aliasTo[aN] := x;
      Inc(aN);
      for k := i to i + 3 do dl[k] := True;
    end;
  end;
  if aN = 0 then Exit;
  n := 0;
  SetLength(L, 0);
  for i := 0 to CxTokN - 1 do
    if not dl[i] then
    begin
      tk := CxTokAt(i);
      tk.S := nm[i];
      CxTLPush(L, n, tk);
    end;
  for i := 0 to n - 1 do
  begin
    CxTokKind[i] := L[i].Kind;
    CxTokS[i] := L[i].S;
    CxTokLine[i] := L[i].Line;
    CxTokFile[i] := L[i].Fil;
    CxTokOff[i] := L[i].Off;
    CxTokEnd[i] := L[i].En;
  end;
  CxTokN := n;
end;

{ ---- conversion operators -------------------------------------------------------
  `operator T() const` is renamed on tokens into the ordinary method
  `T operator_conv__T() const` (out of class: `T C::operator_conv__T()`), and
  CxConvObj calls it wherever an object meets a scalar: an operator with no
  overload, a condition, a cast, an initialiser, an assignment, an argument, a
  return. }
function CxConvName(const L: TCxTokList; a, b: Integer): AnsiString;
var k: Integer;
begin
  Result := 'operator_conv_';
  for k := a to b do
    if L[k].Kind = CXK_IDENT then
    begin
      if L[k].S <> 'const' then Result := Result + '_' + L[k].S;
    end
    else if L[k].S = '*' then Result := Result + 'P'
    else if L[k].S = '&' then Result := Result + 'R';
end;

procedure CxConversionPass;
var i, j, k, n, ins, lp, m: Integer;
    any: Boolean;
    L, O: TCxTokList;
    oCnt: Integer;
    nm: AnsiString;
begin
  any := False;
  for i := 0 to CxTokN - 2 do
    if (CxTokKind[i] = CXK_IDENT) and (CxTokS[i] = 'operator') and CxFileLower[CxTokFile[i]] and
       (CxTokKind[i + 1] = CXK_IDENT) and (CxTokS[i + 1] <> 'new') and (CxTokS[i + 1] <> 'delete') then
      any := True;
  if not any then Exit;
  n := 0;
  SetLength(L, 0);
  for i := 0 to CxTokN - 1 do CxTLPush(L, n, CxTokAt(i));
  oCnt := 0;
  SetLength(O, 0);
  i := 0;
  while i < n do
  begin
    if (L[i].Kind = CXK_IDENT) and (L[i].S = 'operator') and CxFileLower[L[i].Fil] and (i + 1 < n) and
       (L[i + 1].Kind = CXK_IDENT) and (L[i + 1].S <> 'new') and (L[i + 1].S <> 'delete') then
    begin
      { the type: identifiers, "*" and "&" up to "(" }
      lp := i + 1;
      while (lp < n) and ((L[lp].Kind = CXK_IDENT) or
            ((L[lp].Kind = CXK_PUNCT) and ((L[lp].S = '*') or (L[lp].S = '&')))) do Inc(lp);
      if not ((lp + 1 < n) and (L[lp].Kind = CXK_PUNCT) and (L[lp].S = '(') and
              (L[lp + 1].Kind = CXK_PUNCT) and (L[lp + 1].S = ')')) then
        ErrorNoPos('C++: line ' + AIntToStr(L[i].Line) + ': a conversion operator takes no parameters');
      nm := CxConvName(L, i + 1, lp - 1);
      { where the type goes: before `C ::` when qualified }
      ins := oCnt;
      if (oCnt >= 2) and (O[oCnt - 1].Kind = CXK_PUNCT) and (O[oCnt - 1].S = '::') and (O[oCnt - 2].Kind = CXK_IDENT) then
        ins := oCnt - 2;
      { shift O[ins..] right by the type's length }
      m := lp - (i + 1);
      for k := 1 to m do CxTLPush(O, oCnt, L[i]);
      for k := oCnt - 1 downto ins + m do O[k] := O[k - m];
      for k := 0 to m - 1 do O[ins + k] := L[i + 1 + k];
      CxTLPush(O, oCnt, CxMkTok(CXK_IDENT, nm, L[i]));
      i := lp;
      Continue;
    end;
    CxTLPush(O, oCnt, L[i]);
    Inc(i);
  end;
  for j := 0 to oCnt - 1 do
  begin
    CxTokKind[j] := O[j].Kind;
    CxTokS[j] := O[j].S;
    CxTokLine[j] := O[j].Line;
    CxTokFile[j] := O[j].Fil;
    CxTokOff[j] := O[j].Off;
    CxTokEnd[j] := O[j].En;
  end;
  CxTokN := oCnt;
end;

{ the first pass: every function signature at file scope, so a call can see a
  later overload and an earlier one is mangled consistently }
procedure CxPrescan;
var a, b, i, lp, rp, nameAt, f, k, c: Integer;
    nm: AnsiString;
begin
  a := 0;
  while a < CxTokN do
  begin
    if CxTokKind[a] = CXK_EOF then Break;
    if (CxTokKind[a] = CXK_MARK) or not CxFileLower[CxTokFile[a]] then begin Inc(a); Continue; end;
    if (CxT(a) = 'extern') and (CxTokKind[a + 1] = CXK_STR) then
    begin
      if CxIsP(a + 2, '{') then a := a + 3 else a := a + 2;
      Continue;
    end;
    if CxIsP(a, '}') or CxIsP(a, ';') then begin Inc(a); Continue; end;
    b := CxItemEnd(a);
    if (CxT(a) = 'class') or (CxT(a) = 'struct') then
    begin
      if CxIsId(a + 1) then
      begin
        c := CxAddCls(CxT(a + 1));
        CxAddTypeName(CxT(a + 1));
        if c < 0 then ;
      end;
    end
    else if (CxT(a) <> 'typedef') then
    begin
      { a free function's name: overload counting only }
      lp := -1;
      for i := a to b do
        if (lp < 0) and CxIsP(i, '(') then lp := i;
      nameAt := lp - 1;
      nm := CxT(nameAt);
      if CxOperatorAt(a, b, lp, nm, nameAt) then
        if CxIsP(nameAt - 1, '::') then lp := -1;
      if (lp > a) and (CxIsId(lp - 1) or (nameAt <> lp - 1)) and not CxIsP(lp + 1, '*') and
         not CxIsP(nameAt - 1, '::') and not CxIsP(nameAt - 1, '~') then
      begin
        rp := CxMatch(lp);
        f := CxNewFn;
        CxFnName[f] := nm;
        CxParseParams(f, lp, rp);
        CxFnSig[f] := CxFnSigKey(f);
        for k := 0 to f - 1 do
          if (CxFnCls[k] = -1) and (CxFnName[k] = nm) and (CxFnSig[k] = CxFnSig[f]) then
          begin
            Dec(CxFnN);
            CxParN := CxFnParam0[f];
            Break;
          end;
      end;
    end;
    a := b + 1;
  end;
end;

procedure CxxLowerToC(var src: AnsiString; const mainNm: AnsiString);
var a, b, i, k, f: Integer;
    nm: AnsiString;
    t: TCxTy;
    isFn: Boolean;
    pre: Integer;
begin
  CxSrc := src;
  CxTokN := 0; CxFileN := 0;
  CxOutLen := 0; CxOut := '';
  CxOutLine := 1;
  CxTypeNameN := 0; CxTagN := 0; CxClsN := 0; CxFldN := 0; CxFnN := 0; CxParN := 0;
  CxVtN := 0; CxVarN := 0; CxGlobN := 0; CxPendN := 0; CxTmpSeq := 0;
  CxCurCls := -1; CxCurFn := -1; CxCurIsDtor := False; CxInExternC := 0;
  CxTmpN := 0; CxCondDepth := 0; CxItemOutStart := 0; CxInsShift := 0; CxDoneN := 0;
  CxLex(mainNm);
  CxUsingAliasPass;
  CxNamespacePass;
  CxTemplatePass;
  CxNestedPass;
  CxClassAliasPass;
  CxConversionPass;
  { pass 1: the harvest from C files, then the signatures of our own }
  a := 0;
  while a < CxTokN do
  begin
    if CxTokKind[a] = CXK_EOF then Break;
    if (CxTokKind[a] = CXK_MARK) then begin Inc(a); Continue; end;
    if CxFileLower[CxTokFile[a]] then begin Inc(a); Continue; end;
    b := CxItemEnd(a);
    CxHarvest(a, b);
    a := b + 1;
  end;
  CxPrescan;
  { the prescan only counted free-function overloads; the real records are
    made in order below }
  pre := CxFnN;
  { pass 2 }
  CxEmit('extern void *malloc(__typeof__(sizeof(0))); extern void *calloc(__typeof__(sizeof(0)), __typeof__(sizeof(0))); ' +
         'extern void free(void *); extern void *memset(void *, int, __typeof__(sizeof(0))); ');
  a := 0;
  while a < CxTokN do
  begin
    CxP := a;
    CxItemOutStart := CxOutLen;
    if CxTokKind[a] = CXK_EOF then Break;
    k := -1;
    for i := 0 to CxDoneN - 1 do
      if (a >= CxDoneA[i]) and (a <= CxDoneB[i]) then k := i;
    if k >= 0 then
    begin
      a := CxDoneB[k] + 1;
      Continue;
    end;
    if CxTokKind[a] = CXK_MARK then
    begin
      CxEmit(#10 + CxTokS[a] + #10);
      CxOutLine := CxTokLine[a];
      Inc(a);
      Continue;
    end;
    if not CxFileLower[CxTokFile[a]] then
    begin
      { C from a header: verbatim }
      b := CxItemEnd(a);
      { never across a marker: stop at the last token before one }
      k := a;
      while (k <= b) and (CxTokKind[k] <> CXK_MARK) do Inc(k);
      if k <= b then b := k - 1;
      CxSyncLine(a);
      CxEmit(Copy(CxSrc, CxTokOff[a], CxTokEnd[b] - CxTokOff[a] + 1) + ' ');
      for i := CxTokOff[a] to CxTokEnd[b] do
        if CxSrc[i] = #10 then Inc(CxOutLine);
      a := b + 1;
      Continue;
    end;
    { our own C++ }
    if (CxT(a) = 'extern') and (CxTokKind[a + 1] = CXK_STR) then
    begin
      if CxIsP(a + 2, '{') then
      begin
        Inc(CxInExternC);
        a := a + 3;
      end
      else
      begin
        Inc(CxInExternC);
        b := CxItemEnd(a + 2);
        CxP := a + 2;
        { one declaration }
        isFn := False;
        for i := a + 2 to b do if CxIsP(i, '(') then isFn := True;
        if isFn then CxFileFn(a + 2, b) else CxEmitRaw(a + 2, b);
        Dec(CxInExternC);
        a := b + 1;
      end;
      Continue;
    end;
    if CxIsP(a, '}') and (CxInExternC > 0) then
    begin
      Dec(CxInExternC);
      Inc(a);
      Continue;
    end;
    if CxIsP(a, ';') then begin Inc(a); Continue; end;
    if CxT(a) = 'template' then CxErr('"template" is not supported yet');
    b := CxItemEnd(a);
    { a class definition, or a forward declaration `class C;` }
    if ((CxT(a) = 'class') or (CxT(a) = 'struct')) and CxIsId(a + 1) then
    begin
      if CxIsP(a + 2, ';') then
      begin
        CxAddCls(CxT(a + 1));
        CxAddTypeName(CxT(a + 1));
        CxSyncLine(a);
        CxEmit('typedef struct ' + CxT(a + 1) + ' ' + CxT(a + 1) + '; ');
        a := b + 1;
        Continue;
      end;
      if CxIsP(a + 2, '{') or CxIsP(a + 2, ':') then
      begin
        CxClassDef(a, b);
        a := b + 1;
        Continue;
      end;
    end;
    if ((CxT(a) = 'union') or (CxT(a) = 'enum')) and CxIsId(a + 1) and CxIsP(a + 2, '{') then
    begin
      { C, and its tag becomes a type name }
      CxEmitRaw(a, b);
      CxEmit('typedef ' + CxT(a) + ' ' + CxT(a + 1) + ' ' + CxT(a + 1) + '; ');
      CxAddTypeName(CxT(a + 1));
      a := b + 1;
      Continue;
    end;
    if ((CxT(a) = 'enum') or (CxT(a) = 'union')) and CxIsP(a + 1, '{') then
    begin
      { an anonymous enum (its enumerators are constants) or union: C }
      CxEmitRaw(a, b);
      a := b + 1;
      Continue;
    end;
    if CxT(a) = 'typedef' then
    begin
      CxHarvest(a, b);
      CxEmitRaw(a, b);
      a := b + 1;
      Continue;
    end;
    { a function, or a global variable }
    isFn := False;
    for i := a to b do
      if CxIsP(i, '(') then
      begin
        isFn := not CxIsP(i + 1, '*');
        Break;
      end;
    if isFn and not CxIsP(b, '}') then
    begin
      { `T x(args);` with a class T is a global object, not a prototype }
      i := a;
      while CxIsQualKw(CxT(i)) do Inc(i);
      if (CxClsIdx(CxT(i)) >= 0) and CxIsId(i + 1) and CxIsP(i + 2, '(') and
         (CxTokKind[i + 3] <> CXK_IDENT) then
        isFn := False
      else if (CxClsIdx(CxT(i)) >= 0) and CxIsId(i + 1) and CxIsP(i + 2, '(') and
              not (CxTypeStartsAt(i + 3) or CxIsP(i + 3, ')')) then
        isFn := False;
    end;
    if isFn then
    begin
      CxFileFn(a, b);
      a := b + 1;
      Continue;
    end;
    { the definition of a static data member: `T C::name [= init];` }
    k := -1;
    for i := a to b - 2 do
      if (k < 0) and (CxClsIdx(CxT(i)) >= 0) and CxIsP(i + 1, '::') and CxIsId(i + 2) and
         not CxIsP(i + 3, '(') then
        k := i;
    if k >= 0 then
    begin
      f := -1;
      for i := k + 3 to b - 1 do
        if (f < 0) and CxIsP(i, '=') then f := i;
      CxSyncLine(a);
      if f >= 0 then
        CxEmit(CxDeclC(a, k - 1, -1, '') + ' ' + CxT(k) + '__' + CxT(k + 2) + ' ' +
               CxDeclC(k + 3, f - 1, -1, '') + ' = ' + CxLowerExprToks(f + 1, b - 1) + '; ')
      else
        CxEmit(CxDeclC(a, k - 1, -1, '') + ' ' + CxT(k) + '__' + CxT(k + 2) + ' ' +
               CxDeclC(k + 3, b - 1, -1, '') + '; ');
      a := b + 1;
      Continue;
    end;
    { a global: C, recorded for typing; a class object with a constructor or
      destructor would need static initialisation }
    CxP := a;
    i := a;
    while CxIsQualKw(CxT(i)) do Inc(i);
    k := CxDeclNameIdx(a, b - 1);
    if (k >= 0) then
    begin
      f := k;
      while CxIsP(f + 1, '[') do f := CxMatch(f + 1);
      for i := k + 1 to b - 1 do
        if CxIsP(i, '=') then begin f := i - 1; Break; end;
      CxTyFromToks(a, k - 1, t);
      if (t.Cls >= 0) and (t.Ptr = 0) and not t.Ref and
         (CxClsNeedsCtor(t.Cls) or CxClsNeedsDtor(t.Cls)) then
        CxErr('a global object of class ' + t.Base + ' (constructor/destructor) is not supported yet');
      nm := CxT(k);
      CxAddGlob(nm, t);
    end;
    CxSyncLine(a);
    { a global's initialiser may use C++ spellings }
    k := -1;
    for i := a to b do
      if (k < 0) and CxIsP(i, '=') then k := i;
    if (k >= 0) and not CxIsP(k + 1, '{') then
    begin
      CxEmitRaw(a, k);
      CxEmit(CxLowerExprToks(k + 1, b - 1) + '; ');
    end
    else
      CxEmitRaw(a, b);
    a := b + 1;
  end;
  if pre = 0 then ;
  CxEmit(#10);
  SetLength(CxOut, CxOutLen);
  src := CxOut;
end;
