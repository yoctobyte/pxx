{ ============================================================================
  cxx_parse.inc -- the C++17 parser: tokens (CxLex) -> decls, scopes and
  nodes in cxx_ast.inc. Workstream A of
  feature-cpp17-a-typed-cpp17-frontend-on-libstdcxx.

  C++ cannot be parsed without knowing which names are types (`a * b;` is a
  declaration when `a` is a type), so the parser declares as it goes and
  looks names up while parsing. It resolves only what parsing needs; giving
  expressions their types is sema's job.

  Declarators are parsed the classic way, inside out: for `int (*p)[3]` the
  nested `(*p)` is skipped, the suffix `[3]` applied to the base type, then
  the parser jumps back into the parentheses with that type as the new base.

  `--cxx17-ast` parses a .cpp file and prints its declarations (CpDump);
  test/cpp17/parse_*.cpp diff that output.
  ============================================================================ }

const
  { CpSpec.Store bits }
  cpsTypedef = 1; cpsStatic = 2; cpsExtern = 4; cpsInline = 8; cpsConstexpr = 16;
  cpsVirtual = 32; cpsExplicit = 64; cpsFriend = 128; cpsMutable = 256;
  cpsThreadLocal = 512; cpsRegister = 1024; cpsNoUnique = 2048; cpsWeak = 4096;

type
  TCpSpec = record
    Ty: Integer;          { the base type, -1 = none seen (e.g. a constructor) }
    Cv: Integer;
    Store: Integer;       { cps* bits }
    Defined: Integer;     { a class/enum defined inside the specifiers, else -1 }
    { builtin-type word counts, combined at the end }
    nSigned, nUnsigned, nShort, nLong, nInt, nChar, nBool, nVoid, nFloat, nDouble,
      nWChar, nChar16, nChar32, nChar8, nInt128, nAuto: Integer;
    nComplex: Integer;
    Any: Boolean;         { saw at least one specifier }
    Align: Integer;       { an alignas among them (CpLastAlign), -1 = none }
    Mode: AnsiString;     { a machine mode among them (CpLastMode) }
    Vec: Integer;         { a vector_size among them (CpLastVec) }
  end;

  TCpName = record        { the name a declarator declares }
    Ident: AnsiString;    { '' = abstract; 'operator+' / '~C' / 'C' (ctor) as spelled }
    Scope: Integer;       { the scope a qualified name points into, -1 = current }
    Tok: Integer;
    IsOp, IsDtor, IsConv: Boolean;
    ConvTy: Integer;
    SpecOf, SpecArgs: Integer;   { `f<int>` / `v<T*>`: a specialization of template SpecOf }
  end;

type
  { the template unit's instance of tm<args> as a scope to look members up
    in (cxx_template.inc installs it with CxtInstallParserHooks; nil: none) }
  TCpSpecScopeHook = function(tm, args: Integer): Integer;
  TCpNestedDefHook = procedure(d: Integer);
  { the type an alias template's specialization with concrete arguments
    denotes; -1 for any other type }
  TCpAliasTypeHook = function(t: Integer): Integer;
  { does alias template-id t name class instance cl (its target's
    arguments under t's, without instantiating the target)? }
  TCpAliasIsInstanceHook = function(t, cl: Integer): Boolean;
  { what member type typename Q<args>::name with concrete args denotes, when
    the member is an alias of a template-id (without instantiating Q); -1 }
  TCpMemberAliasHook = function(t: Integer): Integer;

var
  { set for the one declaration of `extern "C" decl;` (no braces):
    [dcl.link]/8 treats it as having the extern specifier, so `extern "C"
    char x[];` declares x instead of defining it. The next decl-specifier
    sequence takes and clears it }
  CpLinkExternOnce: Boolean = False;
  CpSpecScopeHook: TCpSpecScopeHook = nil;
  { the scope of an EXISTING instance or explicit specialization of
    tm<args>, -1 when there is none; never instantiates }
  CpFoundSpecScopeHook: TCpSpecScopeHook = nil;
  CpMemberCtx: Boolean;   { parsing the name after `.` / `->` }
  { the scope an array bound in a declarator was written in, by node
    (-1 or beyond the length: none). Kept apart from CtNScope, which the
    cloner and sema read as a body's own scope: setting it on bounds sent
    six cpp17 tests into instantiation loops. CxsName falls back to it }
  CpBoundScope: array of Integer;
  CpNestedDefHook: TCpNestedDefHook = nil;   { cxx_template's CxtRefreshNestedClones }
  CpAliasTypeHook: TCpAliasTypeHook = nil;   { cxx_template's CxtAliasType }
  CpAliasIdHook: TCpAliasTypeHook = nil;   { cxx_template's CxtAliasTemplateId }
  CpAliasTargetHook: TCpAliasTypeHook = nil;   { cxx_template's CxtAliasTarget }
  CpAliasIsInstanceHook: TCpAliasIsInstanceHook = nil;   { cxx_template's CxtAliasIsInstance }
  CpMemberAliasHook: TCpMemberAliasHook = nil;   { cxx_template's CxtMemberAliasType }
  { the classes whose bodies are being parsed, outermost first: their
    members are not all known, so no layout of them may be taken yet }
  CpOpenCls: array of Integer = nil;
  CpOpenN: Integer = 0;
  CpSpecAmbiguous: Boolean = False;  { CpMatchSpec saw more than one fit }
  CpP: Integer;           { the current token }
  CpScope: Integer;       { where declarations go }
  CpAccess: Integer;      { current access in a class }
  CpLastParams: Integer;  { the parameter scope of the most recent function declarator }
  CpNoGt: Integer;        { > 0: inside a template argument list, `>` closes it }
  CpDeclQual: Boolean;
  CpAltScope: Integer;    { see CpLookup }
  CpAltOf: array of Integer;
  CpAltDepth: Integer;
  CpLookupGen: Integer;
  CpVisited: array of Integer;   { per scope: the CpLookupGen that last searched it }
  CpVisitedArgs: array of Integer;   { and the specialization arguments it was searched for (-1: none) }
  CpWatchP, CpWatchN: Integer;  { per scope: see CpSetAlt }
  CpParamParent: Integer; { a qualified declarator (`C::f(...)`): its parameters and
                            trailing return type are looked up in C first }
  CpSplitIdx: array of Integer;   { `>>` tokens split by CpExpectGt, and their text }
  CpSplitOrig: array of AnsiString;
  CpSplitN: Integer;    { parsing a declarator's qualifier: `X<T>::f` names the template's own scope }
  CpTDepth: Integer;      { template nesting depth (for template parameter numbering) }
  CpInTParams: Integer = 0;   { template parameter lists being parsed (CpParseTemplateParams) }
  { `friend class X;` and `template <...> friend class X;`: the class that
    grants it and X's name (an instance of a class template X has its name),
    for the access of special members (CxrSubobjectsOk) }
  CpFriendCls: array of Integer;
  CpFriendName: array of AnsiString;
  CpFriendN: Integer = 0;
  CpDeferN: Integer;      { class member bodies parsed when the class is complete }
  CpDeferTok, CpDeferDecl, CpDeferScope: array of Integer;
  { the template depth each deferred body was written at: a member
    template's body in a plain class parsed at 0 took `I::value` for a
    concrete argument }
  CpDeferTDepth: array of Integer;

procedure CpError(const msg: AnsiString);
var k: Integer;
begin
  k := CpP;
  if k >= CxTokN then k := CxTokN - 1;
  if k < 0 then ErrorNoPos('C++: ' + msg)
  else ErrorNoPos(CxFiles[CxTokFile[k]] + ':' + AIntToStr(CxTokLine[k]) + ': C++: ' + msg +
                  ' (at `' + CxTokS[k] + '`)');
end;

{ ---------------------------------------------------------------- cursor }

procedure CpSkipMarks;
begin
  while (CpP < CxTokN) and (CxTokKind[CpP] = CXK_MARK) do Inc(CpP);
end;

function CpTok: AnsiString;
begin
  CpSkipMarks;
  if CpP < CxTokN then Result := CxTokS[CpP] else Result := '';
end;

function CpKind: Integer;
begin
  CpSkipMarks;
  if CpP < CxTokN then Result := CxTokKind[CpP] else Result := CXK_EOF;
end;

{ the token n places ahead (marks skipped) }
function CpClassIsOpen(d: Integer): Boolean;
var i: Integer;
begin
  Result := False;
  for i := 0 to CpOpenN - 1 do
    if CpOpenCls[i] = d then begin Result := True; Exit; end;
end;

function CpPeek(n: Integer): AnsiString;
var k: Integer;
begin
  CpSkipMarks;
  k := CpP;
  while (n > 0) and (k < CxTokN) do
  begin
    Inc(k);
    while (k < CxTokN) and (CxTokKind[k] = CXK_MARK) do Inc(k);
    Dec(n);
  end;
  if k < CxTokN then Result := CxTokS[k] else Result := '';
end;

function CpPeekKind(n: Integer): Integer;
var k: Integer;
begin
  CpSkipMarks;
  k := CpP;
  while (n > 0) and (k < CxTokN) do
  begin
    Inc(k);
    while (k < CxTokN) and (CxTokKind[k] = CXK_MARK) do Inc(k);
    Dec(n);
  end;
  if k < CxTokN then Result := CxTokKind[k] else Result := CXK_EOF;
end;

{ back to token p, undoing every `>>` split made at or after it }
procedure CpRestore(p: Integer);
begin
  while (CpSplitN > 0) and (CpSplitIdx[CpSplitN - 1] >= p) do
  begin
    Dec(CpSplitN);
    CxTokS[CpSplitIdx[CpSplitN]] := CpSplitOrig[CpSplitN];
  end;
  CpP := p;
end;

procedure CpNext;
begin
  CpSkipMarks;
  if CpP < CxTokN then Inc(CpP);
end;

function CpIs(const s: AnsiString): Boolean;
var k: Integer;
begin
  { a parser loop that stops consuming tokens is a bug; report where }
  if CpP = CpWatchP then
  begin
    Inc(CpWatchN);
    if CpWatchN > 50000000 then CpError('internal: the parser makes no progress');
  end
  else begin CpWatchP := CpP; CpWatchN := 0; end;
  { What CpKind and CpTok answer, read once: each of them skips the marks
    again and CpTok copies the token, and this is the parser's most frequent
    question (7.7 percent of gcc's symtab.cc, before the literal). Past the
    end the kind is CXK_EOF and the token empty. }
  CpSkipMarks;
  if CpP >= CxTokN then begin Result := s = ''; Exit; end;
  k := CxTokKind[CpP];
  if (k = CXK_STR) or (k = CXK_CHR) then begin Result := False; Exit; end;
  if Length(CxTokS[CpP]) <> Length(s) then begin Result := False; Exit; end;
  Result := CxTokS[CpP] = s;
end;

function CpAccept(const s: AnsiString): Boolean;
begin
  Result := CpIs(s);
  if Result then CpNext;
end;

procedure CpExpect(const s: AnsiString);
begin
  if not CpAccept(s) then CpError('expected `' + s + '`');
end;

{ a closing `>` of a template list: splits `>>`, `>=`, `>>=` }
procedure CpExpectGt;
var s: AnsiString;
begin
  CpSkipMarks;
  s := CpTok;
  if s = '>' then begin CpNext; Exit; end;
  if (Length(s) >= 2) and (s[1] = '>') and (CpKind = CXK_PUNCT) then
  begin
    { consume one `>`, leave the rest; remembered so a backtrack (CpRestore)
      puts the token back as it was }
    if CpSplitN >= Length(CpSplitIdx) then
    begin
      SetLength(CpSplitIdx, CpSplitN * 2 + 16);
      SetLength(CpSplitOrig, CpSplitN * 2 + 16);
    end;
    CpSplitIdx[CpSplitN] := CpP;
    CpSplitOrig[CpSplitN] := s;
    Inc(CpSplitN);
    CxTokS[CpP] := Copy(s, 2, Length(s));
    Exit;
  end;
  CpError('expected `>`');
end;

function CpIsIdent: Boolean;
begin
  Result := CpKind = CXK_IDENT;
end;

{ skip a balanced (), [], {} group starting at the current opener }
procedure CpSkipGroup;
var depth: Integer; s: AnsiString;
begin
  depth := 0;
  repeat
    s := CpTok;
    if CpKind = CXK_EOF then CpError('unbalanced brackets');
    if (CpKind = CXK_PUNCT) and ((s = '(') or (s = '[') or (s = '{')) then Inc(depth)
    else if (CpKind = CXK_PUNCT) and ((s = ')') or (s = ']') or (s = '}')) then Dec(depth);
    CpNext;
  until depth = 0;
end;

{ ---------------------------------------------------------------- attributes }

var CpLastAlias: AnsiString = '';   { alias("t") seen by CpSkipAttributes }
    CpLastNoUnique: Boolean = False;  { [[no_unique_address]] seen by CpSkipAttributes }
    CpLastWeak: Boolean = False;      { __attribute__((weak)) seen by CpSkipAttributes }
    { alignas (e), alignas (T), __attribute__ ((aligned (N))) seen by
      CpSkipAttributes: the operand node (aligned with no operand is
      the target's biggest alignment, 16), -1 = none }
    CpLastAlign: Integer = -1;
    CpLastVec: Integer = 0;           { vector_size (N) seen by CpSkipAttributes: N, 0 none }
    CpLastMode: AnsiString = '';      { __attribute__ ((mode (X))): X without underscores, '' = none }

function CpParseAssignExpr: Integer; forward;
function CpParseAlignOperand: Integer; forward;

{ [[...]], __attribute__((...)), alignas(...), __declspec: skipped; abi_tag
  is returned (comma separated) because the mangler needs it; an alias
  target is left in CpLastAlias }
{ the value of a vector_size operand: integers, sizeof a builtin type (or
  an expression of them); 0 when it is anything else }
function CxtVecBound(e: Integer): Integer; forward;

function CpVecSize(e: Integer): Integer;
var a, b, t: Integer;
begin
  Result := 0;
  if e < 0 then Exit;
  case CtNKind[e] of
    cnkIntLit: Result := CtNIVal[e];
    cnkComma: if CtNA[e] < 0 then Result := CpVecSize(CtNB[e]);
    cnkBinary:
      begin
        a := CpVecSize(CtNA[e]); b := CpVecSize(CtNB[e]);
        if (a <= 0) or (b <= 0) then Exit;
        if CtNOp[e] = '*' then Result := a * b
        else if CtNOp[e] = '/' then Result := a div b
        else if CtNOp[e] = '+' then Result := a + b
        else if CtNOp[e] = '-' then Result := a - b
        else if (CtNOp[e] = '<<') and (b < 16) then Result := a shl b;
      end;
    cnkSizeof:
      if (CtNA[e] < 0) and (CtNType2[e] >= 0) then
      begin
        t := CtUnqual(CtNType2[e]);
        if CtTKind[t] = ctkPtr then Result := 8
        else if CtTKind[t] = ctkBuiltin then
          case CtTB[t] of
            ctbChar, ctbSChar, ctbUChar, ctbBool: Result := 1;
            ctbShort, ctbUShort: Result := 2;
            ctbInt, ctbUInt, ctbFloat: Result := 4;
            ctbLong, ctbULong, ctbLLong, ctbULLong, ctbDouble: Result := 8;
          end
        else Result := CtVecBytes(t);
      end;
  end;
end;

{ two alignas operands as one: the larger of two literals, else both or-ed
  (alignments are powers of two; CxbAlignReq takes the highest bit) }
function CpAlignJoin(a, b: Integer): Integer;
begin
  if a < 0 then begin Result := b; Exit; end;
  if b < 0 then begin Result := a; Exit; end;
  if (CtNKind[a] = cnkIntLit) and (CtNKind[b] = cnkIntLit) then
  begin
    if CtNIVal[b] > CtNIVal[a] then Result := b else Result := a;
    Exit;
  end;
  Result := CtNode(cnkBinary, CtNTok[b]);
  CtNOp[Result] := '|';
  CtNA[Result] := a;
  CtNB[Result] := b;
end;

function CpSkipAttributes: AnsiString;
var save, grpEnd, dep, dep2, keep: Integer;
begin
  Result := '';
  while True do
  begin
    if CpIs('[') and (CpPeek(1) = '[') then
    begin
      save := CpP;
      while (save < CxTokN) and (save < CpP + 64) and (CxTokS[save] <> ']') do
      begin
        if (CxTokS[save] = 'no_unique_address') or (CxTokS[save] = '__no_unique_address__') then
          CpLastNoUnique := True;
        Inc(save);
      end;
      CpNext;
      CpSkipGroup;
      CpExpect(']');
    end
    else if (CpIs('alignas') or CpIs('_Alignas')) and (CpPeek(1) = '(') then
    begin
      { kept: the layout raises the alignment of what it appertains to }
      CpNext;
      CpNext;
      { a type operand's specifiers would take an alignas before it as
        their own (CpParseDeclSpecs): `alignas (16) alignas (double)` kept 8 }
      keep := CpLastAlign;
      CpLastAlign := -1;
      grpEnd := CpParseAlignOperand;
      CpLastAlign := keep;
      { the strictest of them all applies ([dcl.align]/5), and `alignas
        (Ts...)` gives one per element: alignments are powers of two, so
        they are or-ed together (a fold over a pack) and the layout takes
        the highest bit (CxbAlignReq). The last one alone was kept, and
        `alignas (T) alignas (Ts...)` lost the alignment }
      { `Ts...` as a type-id is already a pack expansion of the type }
      if (grpEnd >= 0) and (CtNKind[grpEnd] = cnkAlignof) and (CtNType2[grpEnd] >= 0) and
         (CtTKind[CtNType2[grpEnd]] = ctkPack) then
      begin
        CtNType2[grpEnd] := CtTSub[CtNType2[grpEnd]];
        dep := CtNode(cnkFold, CpP);
        CtNOp[dep] := '|';
        CtNA[dep] := grpEnd;
        CtNB[dep] := -1;
        CtNIVal[dep] := 0;
        grpEnd := dep;
      end
      else if (grpEnd >= 0) and CpIs('...') then
      begin
        dep := CtNode(cnkFold, CpP);
        CtNOp[dep] := '|';
        CtNA[dep] := grpEnd;
        CtNB[dep] := -1;
        CtNIVal[dep] := 0;
        grpEnd := dep;
      end;
      CpAccept('...');
      CpLastAlign := CpAlignJoin(CpLastAlign, grpEnd);
      CpExpect(')');
    end
    else if CpIs('__attribute__') or CpIs('__attribute') or CpIs('__declspec') or CpIs('alignas') or
            CpIs('_Alignas') then
    begin
      CpNext;
      if CpIs('(') then
      begin
        { the group's own tokens only, up to its matching close paren.
          Scanning a fixed 64 tokens on read past it: the visibility
          attribute of `namespace std` took the abi_tag cxx11 of the
          `inline namespace __cxx11` that <filesystem>'s fs_fwd.h opens
          eight lines down, so std itself was tagged and every function
          returning a std type, std::vector of a struct, was mangled with
          B5cxx11 in a file that included <filesystem>: cmake's
          cmProcessTools::RunProcess was undefined at link }
        grpEnd := CpP; dep := 0;
        while grpEnd < CxTokN do
        begin
          if CxTokS[grpEnd] = '(' then Inc(dep)
          else if CxTokS[grpEnd] = ')' then begin Dec(dep); if dep = 0 then Break; end;
          Inc(grpEnd);
        end;
        save := CpP;
        { weak (not weakref): the declaration's definition is weak
          (llvm abi-breaking.h's VerifyDisableABIBreakingChecks, defined in
          every unit: 329 multiple definitions in SupportTests) }
        while (save < grpEnd) and (CxTokS[save] <> ';') do
        begin
          if (CxTokS[save] = 'weak') or (CxTokS[save] = '__weak__') then CpLastWeak := True;
          Inc(save);
        end;
        save := CpP;
        while (save < grpEnd) and (CxTokS[save] <> ';') do
        begin
          if ((CxTokS[save] = 'alias') or (CxTokS[save] = '__alias__')) and (save + 2 < CxTokN) and
             (CxTokS[save + 1] = '(') and (CxTokKind[save + 2] = CXK_STR) then
          begin
            CpLastAlias := Copy(CxTokS[save + 2], 2, Length(CxTokS[save + 2]) - 2);
            Break;
          end;
          Inc(save);
        end;
        { mode (DI) / __mode__ (__DI__): the declared type's width }
        save := CpP;
        while save + 2 < grpEnd do
        begin
          { ...and crtl's own spelling, which its intrinsics headers use (in C
            it keeps gcc's headers' GNU vectors apart): read as plain long
            long, __m128i was 8 bytes in C++ and every intrinsic lost its
            upper half (nlohmann json's SIMD path printed 2.500000) }
          if ((CxTokS[save] = 'vector_size') or (CxTokS[save] = '__vector_size__') or
              (CxTokS[save] = '__pxx_vector_size__')) and (CxTokS[save + 1] = '(') then
          begin
            dep := CpP;
            CpP := save + 2;
            dep2 := CpParseAssignExpr;
            CpLastVec := CpVecSize(dep2);
            CpP := dep;
            if (CpLastVec <= 0) and (dep2 >= 0) then CpLastVec := CxtVecBound(dep2);
            if (CpLastVec <= 0) and (CpLastVec > -2) then CpLastVec := -1;    { an error where it applies to a type }
          end;
          if ((CxTokS[save] = 'mode') or (CxTokS[save] = '__mode__')) and (CxTokS[save + 1] = '(') and
             (CxTokKind[save + 2] = CXK_IDENT) then
          begin
            CpLastMode := CxTokS[save + 2];
            while (CpLastMode <> '') and (CpLastMode[1] = '_') do Delete(CpLastMode, 1, 1);
            while (CpLastMode <> '') and (CpLastMode[Length(CpLastMode)] = '_') do Delete(CpLastMode, Length(CpLastMode), 1);
          end;
          Inc(save);
        end;
        { aligned (N) / __aligned__ (N) / aligned: the operand parsed in
          place, the group then skipped as before }
        save := CpP;
        while (save < grpEnd) and (CxTokS[save] <> ';') do
        begin
          if ((CxTokS[save] = 'aligned') or (CxTokS[save] = '__aligned__')) and
             ((save = 0) or (CxTokS[save - 1] = '(') or (CxTokS[save - 1] = ',')) then
          begin
            dep := CpP;
            if (save + 1 < grpEnd) and (CxTokS[save + 1] = '(') then
            begin
              CpP := save + 2;
              CpLastAlign := CpParseAssignExpr;
            end
            else
            begin
              CpLastAlign := CtNode(cnkIntLit, save);
              CtNIVal[CpLastAlign] := 16;
              CtNType[CpLastAlign] := CtTBuiltin[ctbInt];
            end;
            CpP := dep;
          end;
          Inc(save);
        end;
        save := CpP;
        { abi_tag or __abi_tag__: libstdc++'s `inline namespace __cxx11
          __attribute__((__abi_tag__ ("cxx11")))` was missed, so no
          function returning std::string carried B5cxx11 }
        while (save < grpEnd) and (CxTokS[save] <> 'abi_tag') and (CxTokS[save] <> '__abi_tag__') and
              (CxTokS[save] <> ';') do Inc(save);
        if (save < grpEnd) and ((CxTokS[save] = 'abi_tag') or (CxTokS[save] = '__abi_tag__')) then
        begin
          Inc(save);
          while (save < grpEnd) and (CxTokS[save] <> ')') do
          begin
            if CxTokKind[save] = CXK_STR then
            begin
              if Result <> '' then Result := Result + ',';
              Result := Result + Copy(CxTokS[save], 2, Length(CxTokS[save]) - 2);
            end;
            Inc(save);
          end;
        end;
        CpSkipGroup;
      end;
    end
    else if CpIs('__extension__') or CpIs('__restrict') or CpIs('__restrict__') then
      CpNext
    else
      Break;
  end;
end;

{ type t under a machine mode seen by CpSkipAttributes (gcc's wide-int.cc
  and longlong.h: `typedef unsigned int UDItype __attribute__ ((mode
  (DI)))` is 64 bits). It was ignored, so UDItype was a 4-byte int with no
  diagnostic. The mode is used up; one with no meaning here is an error }
{ type t under a vector_size seen by CpSkipAttributes }
function CpApplyVec(t: Integer): Integer;
var u, n: Integer;
begin
  Result := t;
  n := CpLastVec;
  CpLastVec := 0;
  if (n = 0) or (t < 0) then Exit;
  if (n = -1) or ((n > 0) and ((n and (n - 1)) <> 0)) then CpError('a vector_size that is no power of two');
  u := CtUnqual(t);
  if CtTKind[u] = ctkFunc then
  begin
    { `v4si f (...) ` with the attribute after it: the result }
    CpLastVec := n;
    Result := CtTyFunc(CpApplyVec(CtTSub[u]), CtTList[u], CtTFlags[u], CtTCv[u], CtTRefQ[u]);
    Exit;
  end;
  if not ((CtTKind[u] = ctkTParam) or (CtTKind[u] = ctkDependent) or
          ((CtTKind[u] = ctkBuiltin) and (CtTB[u] in [ctbChar, ctbSChar, ctbUChar, ctbShort, ctbUShort, ctbInt, ctbUInt,
            ctbLong, ctbULong, ctbLLong, ctbULLong, ctbFloat, ctbDouble]))) then
    CpError('vector_size on ' + CtTypeStr(t) + ', which is no integer, float or double');
  if n <= -2 then Result := CtTyCv(CtTyVecDep(u, n), CtTCv[t])
  else Result := CtTyCv(CtTyVec(u, n), CtTCv[t]);
end;

function CpApplyMode(t: Integer): Integer;
var m: AnsiString; u, b: Integer; uns, flt: Boolean;
begin
  Result := t;
  m := CpLastMode;
  CpLastMode := '';
  if (m = '') or (t < 0) then Exit;
  u := CtUnqual(t);
  if CtTKind[u] <> ctkBuiltin then
    if (CtTKind[u] = ctkPtr) and ((m = 'DI') or (m = 'pointer') or (m = 'word')) then Exit
    else CpError('the machine mode `' + m + '` on a type that is not arithmetic');
  uns := CtTB[u] in [ctbUChar, ctbUShort, ctbUInt, ctbULong, ctbULLong, ctbUInt128];
  flt := CtTB[u] in [ctbFloat, ctbDouble, ctbLDouble, ctbFloat128];
  b := -1;
  if flt then begin
    if m = 'SF' then b := ctbFloat
    else if m = 'DF' then b := ctbDouble
    else if m = 'XF' then b := ctbLDouble
    else if m = 'TF' then b := ctbFloat128;
  end
  else if (m = 'QI') or (m = 'byte') then begin if uns then b := ctbUChar else b := ctbSChar; end
  else if m = 'HI' then begin if uns then b := ctbUShort else b := ctbShort; end
  else if m = 'SI' then begin if uns then b := ctbUInt else b := ctbInt; end
  else if (m = 'DI') or (m = 'word') or (m = 'pointer') or (m = 'unwind_word') then begin
    if uns then b := ctbULong else b := ctbLong;
  end
  else if m = 'TI' then begin if uns then b := ctbUInt128 else b := ctbInt128; end;
  if b < 0 then CpError('the machine mode `' + m + '` is not supported on ' + CtTypeStr(t));
  Result := CtTyCv(CtTBuiltin[b], CtTCv[t]);
end;

{ ---------------------------------------------------------------- names }

{ is decl d something a type name can refer to? }
{ a class, union or enum name hidden by a variable, function or enumerator
  of the same name declared in the same scope ([basic.scope.hiding]/2):
  `const char *clause; enum clause { .. } ccode; strcmp (clause, ..)` names
  the variable (gcc c-parser.cc). The tag stays reachable as `enum clause` }
function CpTagHidden(d: Integer): Boolean;
var e: Integer;
begin
  Result := False;
  if (d < 0) or not ((CtDKind[d] = cdkClass) or (CtDKind[d] = cdkUnion) or (CtDKind[d] = cdkEnum)) then Exit;
  e := CtDShadow[d];
  while e >= 0 do
  begin
    if (CtDScope[e] = CtDScope[d]) and ((CtDKind[e] = cdkVar) or (CtDKind[e] = cdkFunc) or
       (CtDKind[e] = cdkParam) or (CtDKind[e] = cdkEnumerator) or (CtDKind[e] = cdkField)) then
    begin
      Result := True; Exit;
    end;
    e := CtDShadow[e];
  end;
end;

{ a class template instance's member template is a clone whose pattern is
  the primary's member template, not the alias or class itself
  (variant<int, double>::__to_type, once the instance exists): its own
  templated decl }
function CpTemplatedDecl(d: Integer): Integer;
var n: Integer;
begin
  Result := -1;
  n := 0;
  while (d >= 0) and (CtDKind[d] = cdkTemplate) and (n < 8) do
  begin
    Result := CtDPattern[d];
    if (Result < 0) or (CtDKind[Result] <> cdkTemplate) then Exit;
    d := Result;
    Inc(n);
  end;
end;

function CpDeclIsType(d: Integer): Boolean;
begin
  if (d >= 0) and (CtDKind[d] = cdkTemplate) and (CtDPattern[d] >= 0) and (CtDKind[CtDPattern[d]] = cdkTemplate) then
  begin
    Result := CpDeclIsType(CtDPattern[d]);
    Exit;
  end;
  Result := (d >= 0) and ((CtDKind[d] = cdkClass) or (CtDKind[d] = cdkUnion) or
            (CtDKind[d] = cdkEnum) or (CtDKind[d] = cdkTypedef) or (CtDKind[d] = cdkTTypeParm) or
            (CtDKind[d] = cdkTTmplParm) or
            ((CtDKind[d] = cdkTemplate) and (CtDPattern[d] >= 0) and
             ((CtDKind[CtDPattern[d]] = cdkClass) or (CtDKind[CtDPattern[d]] = cdkUnion) or
              (CtDKind[CtDPattern[d]] = cdkTypedef))) or
            ((CtDKind[d] = cdkUsing) and CpDeclIsType(CtDTarget[d])));
end;

{ d, or a type, template or namespace of its name that d shadows (same
  scope: CtDShadow), when d itself is none }
function CpPreferType(d: Integer): Integer;
var e: Integer;
begin
  Result := d;
  if (d < 0) or CpDeclIsType(d) or (CtDKind[d] = cdkTemplate) or (CtDKind[d] = cdkNamespace) then Exit;
  e := CtDShadow[d];
  while e >= 0 do begin
    if CpDeclIsType(e) or (CtDKind[e] = cdkTemplate) or (CtDKind[e] = cdkNamespace) then begin Result := e; Exit; end;
    e := CtDShadow[e];
  end;
end;

{ the template a name refers to: a template, a template template parameter,
  a using of one, or -- the injected class name -- the pattern class of a
  class template seen from inside it (`X<U>` inside `template<class T> struct X`) }
function CpTemplateOf(d: Integer): Integer;
var sc, k: Integer;
begin
  Result := -1;
  if d < 0 then Exit;
  case CtDKind[d] of
    cdkTemplate, cdkTTmplParm: Result := d;
    cdkUsing: Result := CpTemplateOf(CtDTarget[d]);
    cdkClass, cdkUnion:
      begin
        sc := CtDScope[d];
        if (sc >= 0) and (CtSKind[sc] = cskTemplate) and (CtSOwner[sc] >= 0) and
           (CtDKind[CtSOwner[sc]] = cdkTemplate) and (CtDPattern[CtSOwner[sc]] = d) then
          Result := CtSOwner[sc]
        else if (CtDPattern[d] >= 0) and (CtDKind[CtDPattern[d]] = cdkTemplate) then
          Result := CtDPattern[d];   { inside a partial specialization: the primary }
      end;
    { a function or variable template's pattern, found from inside its own
      template scope (`this->emplace<3>(...)` in another emplace) }
    cdkFunc, cdkVar:
      begin
        sc := CtDScope[d];
        if (sc >= 0) and (CtSKind[sc] = cskTemplate) and (CtSOwner[sc] >= 0) and
           (CtDKind[CtSOwner[sc]] = cdkTemplate) then
          Result := CtSOwner[sc]
        else
        begin
          { an overload set: `to_string<char>()` while a non-template
            to_string() is the newest declaration of the name }
          k := CtDShadow[d];
          while (k >= 0) and (Result < 0) do
          begin
            if CtDKind[k] = cdkTemplate then Result := k;
            k := CtDShadow[k];
          end;
        end;
      end;
  end;
end;

function CpDeclIsTemplate(d: Integer): Boolean;
begin
  Result := CpTemplateOf(d) >= 0;
end;

{ the scope a qualifier decl opens (namespace, class, enum; through aliases) }
function CpInnerOf(d: Integer): Integer;
var t: Integer;
begin
  Result := -1;
  if d < 0 then Exit;
  case CtDKind[d] of
    cdkNamespace, cdkClass, cdkUnion, cdkEnum: Result := CtDInner[d];
    cdkNsAlias, cdkUsing: Result := CpInnerOf(CtDTarget[d]);
    cdkTemplate: Result := CpInnerOf(CtDPattern[d]);
    cdkTypedef:
      begin
        t := CtDType[d];
        if (t >= 0) and ((CtTKind[t] = ctkClass) or (CtTKind[t] = ctkEnum)) then
          Result := CtDInner[CtTDecl[t]]
        else if (t >= 0) and (CtTKind[t] = ctkSpecial) and (CtTDecl[t] >= 0) then
          Result := CpInnerOf(CtTDecl[t]);
      end;
  end;
end;

function CpArgsDependent(args: Integer): Boolean; forward;
function CpNestedInPattern(d: Integer): Boolean; forward;
function CpEnclosingClass(sc: Integer): Integer; forward;

{ lookup of a plain identifier from the current scope, walking enclosing
  scopes and (for class scopes) the bases }
{ the unnamed field (`__anon_<u>`) that gives an anonymous union or struct u
  of a class its storage, or -1 (`struct { int a; } s;` has none: its
  members are not the class's) }
function CpAnonMemberField(u: Integer): Integer;
var f: Integer;
begin
  Result := -1;
  if (u < 0) or (CtDScope[u] < 0) or ((CtDFlags[u] and cdfAnonymous) = 0) then Exit;
  f := CtSFirst[CtDScope[u]];
  while f >= 0 do
  begin
    if (CtDKind[f] = cdkField) and (CtDName[f] = '__anon_' + CtIntS(u)) then begin Result := f; Exit; end;
    f := CtDNextInScope[f];
  end;
end;

var CpViaSpec: Integer = 0;   { > 0: searching a primary template standing in for a concrete specialization }
var CpSpecArgStack: array of Integer;   { the argument lists of the specializations whose primaries stand in, innermost last }
    CpSpecArgN: Integer = 0;
    CpFoundViaSpec: Integer = -1;   { the concrete specialization the last lookup's result was found through, or -1 }

{ the class a member decl d is declared in, or -1 }
function CpMemberClassOf(d: Integer): Integer;
begin
  Result := -1;
  if (d < 0) or (CtDScope[d] < 0) then Exit;
  if (CtSKind[CtDScope[d]] = cskClass) then Result := CtSOwner[CtDScope[d]];
end;

{ is class decl b a proper base of class decl c (concrete bases only)? }
function CpIsBaseClassOf(b, c, depth: Integer): Boolean;
var l, i, bt: Integer;
begin
  Result := False;
  if (b < 0) or (c < 0) or (depth > CXX_CLASS_DEPTH) then Exit;
  l := CtDBases[c];
  if l < 0 then Exit;
  for i := 0 to CtListLen(l) - 1 do
  begin
    bt := CtBType[CtListAt(l, i)];
    if (bt >= 0) and (CtTKind[bt] = ctkClass) then
      if (CtTDecl[bt] = b) or CpIsBaseClassOf(b, CtTDecl[bt], depth + 1) then begin Result := True; Exit; end;
  end;
end;

{ is class d an explicit specialization (or an instance) outside every
  template pattern? Its bases cannot depend on anything, however they read:
  llvm's `template <> struct GraphTraits<DomTreeNode *> :
  DomTreeGraphTraitsBase<DomTreeNode, DomTreeNode::const_iterator>`, the
  member type of a class template's specialization not made yet, read as
  dependent, the base was skipped, and GraphTraits<DominatorTree *> found
  no nodes_iterator (Dominators.h:274) }
function CpConcreteOwner(d: Integer): Boolean;
begin
  Result := (d >= 0) and (CtDKind[d] in [cdkClass, cdkUnion]) and (CtDTArgs[d] >= 0) and
            not CpArgsDependent(CtDTArgs[d]) and not CpNestedInPattern(d);
end;

function CpLookupBases(scope: Integer; const name: AnsiString; depth: Integer): Integer;
var d, owner, i, bt, sa, k, at, j, d2, bt2, dc, fvs: Integer;
begin
  Result := -1;
  if (scope < 0) or (depth > CXX_CLASS_DEPTH) then Exit;
  { each class scope is searched once per lookup: a template whose base is
    a specialization of itself (_Tuple_impl) leads back to its own scope }
  if depth = 0 then begin Inc(CpLookupGen); CpFoundViaSpec := -1; end;
  if scope >= Length(CpVisited) then
  begin
    i := Length(CpVisited);
    SetLength(CpVisited, scope * 2 + 256);
    SetLength(CpVisitedArgs, scope * 2 + 256);
    while i < Length(CpVisited) do begin CpVisited[i] := 0; CpVisitedArgs[i] := -1; Inc(i); end;
  end;
  { a primary standing in for two specializations on one path is searched
    once for each: llvm's `Tracing : RTTIExtends<Tracing, Proxy>` with
    `Proxy : RTTIExtends<Proxy, FileSystem>` reaches FileSystem through
    the second }
  if CpSpecArgN > 0 then sa := CpSpecArgStack[CpSpecArgN - 1] else sa := -1;
  if (CpVisited[scope] = CpLookupGen) and (CpVisitedArgs[scope] = sa) then Exit;
  CpVisited[scope] := CpLookupGen;
  CpVisitedArgs[scope] := sa;
  d := CtLookupHere(scope, name);
  owner := CtSOwner[scope];
  { `using B::B;` (inheriting constructors) is a constructor of this class
    by B's name, not this class's injected name: B<...> there is the base
    (cmake's cmListFileBacktrace: `friend class cmConstStack<...>;`) }
  if (d >= 0) and (CtDKind[d] = cdkUsing) and ((CtDFlags[d] and cdfCtor) <> 0) and
     (CtSKind[scope] = cskClass) and (owner >= 0) and (CtDName[owner] <> name) then
    d := -1;
  { the injected class name: inside class C, `C` is the class even though
    its constructors are declared under that name }
  if (d >= 0) and (CtSKind[scope] = cskClass) and (owner >= 0) and
     (((CtDFlags[d] and cdfCtor) <> 0) or
      ((CtDKind[d] = cdkTemplate) and (CtDPattern[d] >= 0) and ((CtDFlags[CtDPattern[d]] and cdfCtor) <> 0))) then
    d := owner   { also through a constructor TEMPLATE's template decl }
  { a constructor template's pattern sits in its template scope }
  else if (d >= 0) and (CtSKind[scope] = cskTemplate) and ((CtDFlags[d] and cdfCtor) <> 0) and
          (CpEnclosingClass(scope) >= 0) then
    d := CpEnclosingClass(scope);
  { the injected class name of a class without a user-declared constructor,
    reached through a derived class: `using allocator::grow;` in a class
    derived from data::allocator (gcc cp/module.cc) }
  if (d < 0) and (CtSKind[scope] = cskClass) and (owner >= 0) and (depth > 0) and
     (CtDName[owner] = name) then
    d := owner;
  { `using Base<T>::name;` in a primary that stands in for a concrete
    specialization: the name in Base under the specialization's arguments,
    as the instance's using would have it. The pattern's using has no
    target, so it was no type and no template: llvm TrailingObjects'
    `using ParentType::OverloadToken;`, and `OverloadToken<const Init *>`
    in DagInit read as a comparison (TableGen Record.h, frank) }
  if (d >= 0) and (CtDKind[d] = cdkUsing) and (CtDTarget[d] < 0) and (CpViaSpec > 0) and
     ((CtDFlags[d] and cdfCtor) = 0) and (CtDType[d] >= 0) and (CtTKind[CtDType[d]] = ctkDependent) and
     (CtTSub[CtDType[d]] >= 0) and (CtTKind[CtTSub[CtDType[d]]] = ctkSpecial) and
     (CtTList[CtTSub[CtDType[d]]] >= 0) then
  begin
    bt := CtTSub[CtDType[d]];
    Inc(CpViaSpec);
    if CpSpecArgN >= Length(CpSpecArgStack) then SetLength(CpSpecArgStack, CpSpecArgN + 16);
    CpSpecArgStack[CpSpecArgN] := CtTList[bt]; Inc(CpSpecArgN);
    d2 := CpLookupBases(CpInnerOf(CtTDecl[bt]), name, depth + 1);
    { a primary only declared, its members in partial specializations
      (llvm TrailingObjectsImpl<Align, BaseTy, ..., MoreTys...>, through
      `typedef TrailingObjectsImpl<...> ParentType; using
      ParentType::OverloadToken;`): which one the arguments select is
      not known while parsing, so any that has the name tells what it is }
    if (d2 < 0) and (CpTemplateOf(CtTDecl[bt]) >= 0) then
    begin
      k := CtDSpecFirst[CpTemplateOf(CtTDecl[bt])];
      while (k >= 0) and (d2 < 0) do
      begin
        if CtDInner[k] >= 0 then d2 := CpLookupBases(CtDInner[k], name, depth + 1);
        k := CtDSpecNext[k];
      end;
    end;
    Dec(CpSpecArgN);
    Dec(CpViaSpec);
    if d2 >= 0 then d := d2;
  end;
  if d >= 0 then begin Result := d; Exit; end;
  { the members of an anonymous union are members of the class }
  if CtSKind[scope] = cskClass then
  begin
    d := CtSFirst[scope];
    while d >= 0 do
    begin
      if ((CtDKind[d] = cdkUnion) or (CtDKind[d] = cdkClass)) and (CtDInner[d] >= 0) and
         (CpAnonMemberField(d) >= 0) then
      begin
        Result := CpLookupBases(CtDInner[d], name, depth + 1);
        if Result >= 0 then Exit;
      end;
      d := CtDNextInScope[d];
    end;
  end;
  if (CtSKind[scope] = cskClass) and (owner >= 0) and (CtDBases[owner] >= 0) then
    for i := 0 to CtListLen(CtDBases[owner]) - 1 do
    begin
      bt := CtBType[CtListAt(CtDBases[owner], i)];
      if (bt >= 0) and (CtTKind[bt] = ctkClass) then
      begin
        d := CpLookupBases(CtDInner[CtTDecl[bt]], name, depth + 1);
        if d >= 0 then
        begin
          { found below this base: a later base's member that hides it
            dominates ([class.member.lookup]/6). With virtual F, X : C, B
            and B declaring P, X's P is B's, not the F::P reached first
            through C (cmake's cmExportBuildCMakeConfigGenerator calling
            cmExportBuildFileGenerator's PopulateInterfaceProperties) }
          dc := CpMemberClassOf(d);
          if (dc >= 0) and (dc <> CtTDecl[bt]) then
          begin
            fvs := CpFoundViaSpec;
            for j := i + 1 to CtListLen(CtDBases[owner]) - 1 do
            begin
              bt2 := CtBType[CtListAt(CtDBases[owner], j)];
              if (bt2 < 0) or (CtTKind[bt2] <> ctkClass) then Continue;
              d2 := CpLookupBases(CtDInner[CtTDecl[bt2]], name, depth + 1);
              if (d2 >= 0) and CpIsBaseClassOf(dc, CpMemberClassOf(d2), 0) then
              begin
                d := d2; dc := CpMemberClassOf(d2); fvs := CpFoundViaSpec;
              end;
            end;
            CpFoundViaSpec := fvs;
          end;
          Result := d; Exit;
        end;
      end
      { a specialization not instantiated yet: the primary template's members
        stand in (a dependent base is not searched at all, [temp.dep]) }
      else if (bt >= 0) and (CtTKind[bt] = ctkSpecial) and
              ((not CtIsDependent(bt) and not CpArgsDependent(CtTList[bt])) or (CpViaSpec > 0) or
               CpConcreteOwner(owner)) then
      begin
        { inside a primary that stands in for a concrete specialization, its
          own dependent bases are concrete too: `nofree<loc>` reaches
          ptr_hash<T>'s value_type (gcc's mem-stats.h) }
        { an explicit specialization (or an instance) already made: its
          own members, not the primary's. `struct D : H<V>` with
          `template <> struct H<V> { typedef V NodeRef; };` and H only
          declared found no NodeRef (llvm's GraphTraits<DominatorTree *> :
          GraphTraits<DomTreeNode *>, nodes_iterator) }
        if (CpViaSpec = 0) and Assigned(CpFoundSpecScopeHook) and not CtIsDependent(bt) and
           not CpArgsDependent(CtTList[bt]) then
        begin
          k := CpFoundSpecScopeHook(CtTDecl[bt], CtTList[bt]);
          if (k >= 0) and (k <> scope) then
          begin
            d := CpLookupBases(k, name, depth + 1);
            if d >= 0 then begin Result := d; Exit; end;
          end;
        end;
        Inc(CpViaSpec);
        if CpSpecArgN >= Length(CpSpecArgStack) then SetLength(CpSpecArgStack, CpSpecArgN + 16);
        CpSpecArgStack[CpSpecArgN] := CtTList[bt]; Inc(CpSpecArgN);
        d := CpLookupBases(CpInnerOf(CtTDecl[bt]), name, depth + 1);
        Dec(CpSpecArgN);
        Dec(CpViaSpec);
        if d >= 0 then
        begin
          { the outermost concrete specialization it was found through: a
            dependent typedef there names the arguments, not T, so the type
            parser defers it to the instance (sema resolves it) }
          if (CpViaSpec = 0) and ((not CtIsDependent(bt) and not CpArgsDependent(CtTList[bt])) or
                                  CpConcreteOwner(owner)) then
            CpFoundViaSpec := bt;
          Result := d;
          Exit;
        end;
      end
      { the primary's base is one of its type parameters (`template <class P>
        struct E : P`, llvm's RTTIExtends<This, Parent> : Parent): the
        specialization's argument for it, a class or a specialization
        (llvm's OverlayFileSystem naming FileSystem::PrintType through
        RTTIExtends<OverlayFileSystem, FileSystem>) }
      else if (bt >= 0) and (CtTKind[bt] = ctkTParam) and (CpViaSpec > 0) and (CpSpecArgN > 0) then
      begin
        { a parameter maps to the innermost specialization's argument; one
          that is itself a parameter (E2<P> : E<P>) maps on outwards }
        at := bt; sa := CpSpecArgN - 1;
        while (at >= 0) and (CtTKind[at] = ctkTParam) and (CtTDecl[at] >= 0) and (sa >= 0) do
        begin
          k := CtDIndex[CtTDecl[at]];
          if (CpSpecArgStack[sa] < 0) or (k < 0) or (k >= CtListLen(CpSpecArgStack[sa])) or
             (CtAKind[CtListAt(CpSpecArgStack[sa], k)] <> 1) then begin at := -1; Break; end;
          at := CtUnqual(CtAType[CtListAt(CpSpecArgStack[sa], k)]);
          Dec(sa);
        end;
        d := -1;
        if (at >= 0) and (CtTKind[at] = ctkClass) and (CtTDecl[at] >= 0) then
          d := CpLookupBases(CtDInner[CtTDecl[at]], name, depth + 1)
        else if (at >= 0) and (CtTKind[at] = ctkSpecial) and not CtIsDependent(at) then
        begin
          if CpSpecArgN >= Length(CpSpecArgStack) then SetLength(CpSpecArgStack, CpSpecArgN + 16);
          CpSpecArgStack[CpSpecArgN] := CtTList[at]; Inc(CpSpecArgN);
          d := CpLookupBases(CpInnerOf(CtTDecl[at]), name, depth + 1);
          Dec(CpSpecArgN);
        end;
        if d >= 0 then begin Result := d; Exit; end;
      end;
    end;
end;

function CpLookupUsing(scope: Integer; const name: AnsiString; depth: Integer): Integer; forward;

var
  { set while a name before `::` is looked up: only namespaces, types and
    templates count ([basic.lookup.qual]/1), a non-type found is passed by
    (its scope's chain goes on) }
  CpWantTypeOrNs: Boolean = False;

{ d, or under CpWantTypeOrNs the type or namespace it hides (-1: none) }
function CpTypeOrNsOnly(d: Integer): Integer;
begin
  Result := d;
  if not CpWantTypeOrNs or (d < 0) then Exit;
  while (Result >= 0) and not (CpDeclIsType(Result) or CpDeclIsTemplate(Result) or
        (CtDKind[Result] = cdkNamespace) or (CtDKind[Result] = cdkNsAlias)) do
    Result := CtDShadow[Result];
end;

{ a scope's second lookup chain (CpAltOf): searched after its own chain
  fails -- the lexical scope of a qualified out-of-line definition }
procedure CpSetAlt(sc, alt: Integer);
var k: Integer;
begin
  if sc >= Length(CpAltOf) then
  begin
    k := Length(CpAltOf);
    SetLength(CpAltOf, sc * 2 + 64);
    while k < Length(CpAltOf) do begin CpAltOf[k] := -1; Inc(k); end;
  end;
  CpAltOf[sc] := alt;
end;

function CpLookupFrom(scope: Integer; const name: AnsiString): Integer;
var s, d, alt, steps, viaDir: Integer;
begin
  s := scope;
  alt := -1;
  steps := 0;
  viaDir := -1;
  Inc(CpAltDepth);
  if CpAltDepth > 8 then begin Dec(CpAltDepth); Result := -1; Exit; end;
  while s >= 0 do
  begin
    Inc(steps);
    if steps > 100000 then CpError('internal: a scope is its own ancestor');
    { a name a block scope's using-directive brings in is found as if
      declared in an enclosing namespace ([namespace.udir]/2), after the
      enclosing class's members: fmt's fstring constructor's `using
      namespace detail;` before arg_pack (), a member alias of the class
      and a class template of detail }
    if (viaDir >= 0) and (CtSKind[s] = cskNamespace) then begin Result := viaDir; Dec(CpAltDepth); Exit; end;
    d := CpTypeOrNsOnly(CpLookupBases(s, name, 0));
    if (d < 0) and (CtSKind[s] <> cskNamespace) then
    begin
      if viaDir < 0 then viaDir := CpLookupUsing(s, name, 0);
    end
    else if d < 0 then d := CpLookupUsing(s, name, 0);
    if d >= 0 then begin Result := d; Dec(CpAltDepth); Exit; end;
    if (alt < 0) and (s < Length(CpAltOf)) and (CpAltOf[s] >= 0) then alt := CpAltOf[s];
    s := CtSParent[s];
  end;
  if viaDir >= 0 then Result := viaDir
  else if alt >= 0 then Result := CpLookupFrom(alt, name)
  else Result := -1;
  Dec(CpAltDepth);
end;

{ after a qualified declarator-id (`N::f(`) names are looked up in N's
  scope chain first, then in the scope chain where the declaration appears
  (CpAltScope) -- e.g. a friend's template parameter }
function CpLookup(const name: AnsiString): Integer;
var s, d: Integer;
begin
  Result := CpLookupFrom(CpScope, name);
  { a template parameter of the definition being written out of its class
    hides a namespace member of that name ([temp.local]): llvm MCSchedule.h's
    `template <typename MCSubtargetInfo, ...> int MCSchedModel::
    computeInstrLatency (const MCSubtargetInfo &STI, ...)` took the class
    llvm::MCSubtargetInfo, declared only ("has no member getCPU") }
  if (Result >= 0) and (CpAltScope >= 0) and (CtDScope[Result] >= 0) and
     (CtSKind[CtDScope[Result]] = cskNamespace) then
  begin
    s := CpAltScope;
    while (s >= 0) and (CtSKind[s] <> cskNamespace) do
    begin
      if CtSKind[s] = cskTemplate then
      begin
        d := CtLookupHere(s, name);
        if (d >= 0) and (CtDKind[d] in [cdkTTypeParm, cdkTValueParm, cdkTTmplParm]) then
        begin
          Result := d;
          Exit;
        end;
      end;
      s := CtSParent[s];
    end;
  end;
  if (Result < 0) and (CpAltScope >= 0) then Result := CpLookupFrom(CpAltScope, name);
end;

{ names brought in by `using namespace X;` in scope (CtSUsing: a chain of
  cdkUsing decls with CtDFlags cdfImplicit, CtDTarget = the namespace) }
{ the namespaces one CpLookupUsing has searched, stamped with its serial:
  a namespace reached again (directives forming a diamond or a cycle) is
  not searched again. It had not held the name the first time, or the
  lookup would have ended there. Without this a failed lookup walked every
  path through the directives to depth 16: llvm TextStubV5.cpp, with
  `using namespace` for llvm, llvm::json and llvm::MachO over libstdc++'s
  literals namespaces, ran over 30 minutes in CpParseQualifier's lookups }
var
  CpUsingSeen: array of Integer;
  CpUsingSerial: Integer = 0;

function CpLookupUsing(scope: Integer; const name: AnsiString; depth: Integer): Integer;
var u, inner, d, old, i: Integer;
begin
  Result := -1;
  if depth > 16 then Exit;
  if depth = 0 then Inc(CpUsingSerial);
  u := CtSUsing[scope];
  while u >= 0 do
  begin
    inner := CpInnerOf(CtDTarget[u]);
    if inner >= 0 then
    begin
      if inner >= Length(CpUsingSeen) then begin
        old := Length(CpUsingSeen);
        SetLength(CpUsingSeen, inner + inner div 2 + 4096);
        for i := old to Length(CpUsingSeen) - 1 do CpUsingSeen[i] := 0;
      end;
      if CpUsingSeen[inner] <> CpUsingSerial then
      begin
        CpUsingSeen[inner] := CpUsingSerial;
        d := CpTypeOrNsOnly(CtLookupHere(inner, name));
        if d < 0 then d := CpLookupUsing(inner, name, depth + 1);
        if d >= 0 then begin Result := d; Exit; end;
      end;
    end;
    u := CtDPrev[u];   { the using-directive chain reuses CtDPrev }
  end;
end;

{ lookup inside a given scope (after a qualifier): that scope, its bases,
  its using-directives and its inline namespaces }
function CpLookupIn(scope: Integer; const name: AnsiString): Integer;
var s: Integer;
begin
  Result := CpLookupBases(scope, name, 0);
  if Result < 0 then Result := CpLookupUsing(scope, name, 0);
  { a function template's own name, qualified, inside its body: it joins
    its namespace (as a cdkTemplate) only once its declaration is parsed,
    so till then it is in its template parameter scope, a child of that
    namespace on the way out. libstdc++'s
    `return __variant::__get_n<_Np - 3> (...)` read as a comparison, and
    std::get<3> and up of a variant failed to compile }
  if (Result < 0) and (scope >= 0) then
  begin
    s := CpScope;
    while (s >= 0) and (Result < 0) do
    begin
      if (CtSKind[s] = cskTemplate) and (CtSParent[s] = scope) then
      begin
        Result := CpLookupBases(s, name, 0);
        { the template being defined, never its parameters (`ns::T`) }
        if (Result >= 0) and (CtDKind[Result] <> cdkFunc) and (CtDKind[Result] <> cdkTemplate) then Result := -1;
      end;
      s := CtSParent[s];
    end;
  end;
end;

function CpTypeOfDecl(d: Integer): Integer;
begin
  Result := -1;
  if d < 0 then Exit;
  case CtDKind[d] of
    cdkClass, cdkUnion: Result := CtTyClass(d);
    cdkEnum: Result := CtTyEnum(d);
    cdkTypedef: Result := CtDType[d];
    cdkTTypeParm: Result := CtTyTParam(d);
    cdkUsing: Result := CpTypeOfDecl(CtDTarget[d]);
  end;
end;

function CpParseTemplateArgs: Integer; forward;
function CpIsTypeTrait(const s: AnsiString): Boolean; forward;
function CpParseTypeTrait: Integer; forward;
function CpParseDecltype: Integer; forward;
function CpParseExpr: Integer; forward;
function CpParseTypeId: Integer; forward;
function CpParseConstExpr: Integer; forward;

{ do template arguments depend on a template parameter? Value arguments
  inside a template are taken as dependent (folding them is sema's job). }
{ a type is dependent if CtIsDependent says so, or (inside a template) a
  specialization in it has a value argument that is not a literal:
  `ratio<-_R2::num, 1>` -- CtIsDependent sees only type arguments }
{ is class d nested (at any depth) in a class template's pattern: a
  member of every instance, so a type naming it depends on the arguments
  (hash_map<K, V>::hash_entry as hash_table's Descriptor, and
  `typename hash_table<hash_entry>::iterator`). An instance (of a member
  template, scoped in the pattern) is concrete. }
function CpNestedInPattern(d: Integer): Boolean;
begin
  Result := CtNestedInPattern(d);
end;

{ is k an alias template: its pattern the typedef, or (a class template
  instance's copy of a member alias template) the pattern's alias template }
function CpIsAliasTemplate(k: Integer): Boolean;
begin
  Result := False;
  if (k < 0) or (CtDKind[k] <> cdkTemplate) or (CtDPattern[k] < 0) then Exit;
  if CtDKind[CtDPattern[k]] = cdkTypedef then begin Result := True; Exit; end;
  if (CtDKind[CtDPattern[k]] = cdkTemplate) and (CtDPattern[CtDPattern[k]] >= 0) and
     (CtDKind[CtDPattern[CtDPattern[k]]] = cdkTypedef) then Result := True;
end;

function CpTypeDependent(t: Integer): Boolean;
begin
  Result := False;
  if t < 0 then Exit;
  if CtIsDependent(t) then begin Result := True; Exit; end;
  { a class nested in a template's pattern }
  if (CtTKind[t] = ctkClass) and CpNestedInPattern(CtTDecl[t]) then begin Result := True; Exit; end;
  if CtTKind[t] = ctkSpecial then Result := CpArgsDependent(CtTList[t])
  else if (CtTKind[t] in [ctkPtr, ctkLRef, ctkRRef, ctkArray, ctkPack]) and (CtTSub[t] >= 0) then
    Result := CpTypeDependent(CtTSub[t]);
end;

{ a template-id with a value pack expansion among its arguments
  (`_Index_tuple<__integer_pack (_Num)...>`): it expands only over template
  parameters, so a typedef of it in a primary template is the instance'''s
  to say (std::_Build_index_tuple<3>::__type named outside a template) }
function CpHasValueExpansion(t: Integer): Boolean;
var i, a: Integer;
begin
  Result := False;
  if t < 0 then Exit;
  t := CtUnqual(t);
  if (CtTKind[t] <> ctkSpecial) or (CtTList[t] < 0) then Exit;
  for i := 0 to CtListLen(CtTList[t]) - 1 do begin
    a := CtListAt(CtTList[t], i);
    if (CtAKind[a] = 2) and (CtANode[a] >= 0) and (CtNKind[CtANode[a]] = cnkPackExpand) then begin
      Result := True; Exit;
    end;
  end;
end;

{ a template-id with a value argument still written as an expression
  (`ic<bool, sizeof(T) == 4>`, `ic<bool, local>` with local a static member):
  the expression may name the template's parameters, which CtIsDependent
  does not see (it looks at type arguments only), so a typedef of it in a
  primary template is the instance's to say. M<int>::L was the pattern's
  ic<bool, sizeof(T) == 4>: mangled with T, never the same as ic<bool, true> }
function CpHasValueExpr(t: Integer): Boolean;
var i, a: Integer;
begin
  Result := False;
  if t < 0 then Exit;
  t := CtUnqual(t);
  if (CtTKind[t] in [ctkPtr, ctkLRef, ctkRRef, ctkArray]) and (CtTSub[t] >= 0) then begin
    Result := CpHasValueExpr(CtTSub[t]); Exit;
  end;
  if (CtTKind[t] <> ctkSpecial) or (CtTList[t] < 0) then Exit;
  for i := 0 to CtListLen(CtTList[t]) - 1 do begin
    a := CtListAt(CtTList[t], i);
    if (CtAKind[a] = 2) and (CtANode[a] >= 0) and (CtNKind[CtANode[a]] <> cnkIntLit) and
       (CtNKind[CtANode[a]] <> cnkBoolLit) then begin
      Result := True; Exit;
    end;
    if (CtAKind[a] = 1) and CpHasValueExpr(CtAType[a]) then begin Result := True; Exit; end;
  end;
end;

{ does type t name a class or enum nested in a class template's pattern
  (`typedef S *SP;`, `typedef std::pair<unsigned, S> NodeType;` beside
  `class S` in Graph<N>)? The instance has its own S, so a member typedef
  read through a concrete specialization is the instance's to say }
function CpNamesPatternNested(t, depth: Integer): Boolean;
var i, a: Integer;
begin
  Result := False;
  if (t < 0) or (depth > 6) then Exit;
  t := CtUnqual(t);
  case CtTKind[t] of
    ctkClass, ctkEnum: Result := CpNestedInPattern(CtTDecl[t]);
    ctkPtr, ctkLRef, ctkRRef, ctkArray: Result := CpNamesPatternNested(CtTSub[t], depth + 1);
    ctkSpecial:
      for i := 0 to CtListLen(CtTList[t]) - 1 do begin
        a := CtListAt(CtTList[t], i);
        if (CtAKind[a] = 1) and CpNamesPatternNested(CtAType[a], depth + 1) then begin Result := True; Exit; end;
      end;
    ctkFunc: begin
      Result := CpNamesPatternNested(CtTSub[t], depth + 1);
      for i := 0 to CtListLen(CtTList[t]) - 1 do
        if not Result and CpNamesPatternNested(CtListAt(CtTList[t], i), depth + 1) then Result := True;
    end;
  end;
end;

{ a value argument that names an enumerator of an enumeration outside any
  class template's pattern (`B<H, en::little>`, `B<H, big>`): a constant,
  however deep the template it is written in }
function CpConcreteEnumeratorArg(n: Integer): Boolean;
var e, o, k: Integer;
begin
  Result := False;
  if (n < 0) or (CtNKind[n] <> cnkName) or (CtNTArgs[n] >= 0) then Exit;
  e := -1;
  if CtNQual[n] >= 0 then e := CpLookupIn(CtNQual[n], CtNStr[n])
  else if CtNQual[n] = -1 then e := CpLookup(CtNStr[n]);
  { `en::big` of an unscoped enumeration: the enum's scope has a using of it }
  k := 0;
  while (e >= 0) and (CtDKind[e] = cdkUsing) and (CtDTarget[e] >= 0) and (k < 8) do begin e := CtDTarget[e]; Inc(k); end;
  if (e < 0) or (CtDKind[e] <> cdkEnumerator) then Exit;
  o := e;
  if (CtDScope[e] >= 0) and (CtSOwner[CtDScope[e]] >= 0) and (CtDKind[CtSOwner[CtDScope[e]]] = cdkEnum) then
    o := CtSOwner[CtDScope[e]];
  Result := not CpNestedInPattern(o);
end;

{ does expression n name a non-type template parameter (a few levels deep)? }
function CpNodeNamesValueParm(n, depth: Integer): Boolean;
var k, d: Integer;
begin
  Result := False;
  if (n < 0) or (depth > 6) then Exit;
  if (CtNKind[n] = cnkName) and (CtNQual[n] = -1) then
  begin
    d := CtNDecl[n];
    if d < 0 then d := CpLookup(CtNStr[n]);
    if (d >= 0) and (CtDKind[d] = cdkTValueParm) then begin Result := True; Exit; end;
  end;
  if CpNodeNamesValueParm(CtNA[n], depth + 1) or CpNodeNamesValueParm(CtNB[n], depth + 1) then
  begin
    Result := True; Exit;
  end;
  k := CtNKid[n];
  while k >= 0 do
  begin
    if CpNodeNamesValueParm(k, depth + 1) then begin Result := True; Exit; end;
    k := CtNNext[k];
  end;
end;

function CpArgsDependent(args: Integer): Boolean;
var i, a: Integer;
begin
  Result := False;
  for i := 0 to CtListLen(args) - 1 do
  begin
    a := CtListAt(args, i);
    if (CtAKind[a] = 1) and CpTypeDependent(CtAType[a]) then Result := True;
    if CtAKind[a] = 4 then Result := True;
    { a template template parameter: `bj<OT>::first`, OT its only
      parameter, named an instance and not the pattern }
    if (CtAKind[a] = 3) and (CtADecl[a] >= 0) and (CtDKind[CtADecl[a]] = cdkTTmplParm) then Result := True;
    { a member template of a class template's pattern: each instance has
      its own (llvm Orc WrapperFunction<Sig>'s alias template
      ResultSerializer, fixing Sig's return tag, handed to
      WrapperFunctionHandlerHelper) }
    if (CtAKind[a] = 3) and (CtAType[a] < 0) and CtPatternMemberTemplate(CtADecl[a]) then Result := True;
    { an enumerator outside the patterns is as concrete as a literal: with
      `B<Hasher, en::little>::HasAddHashT` taken for dependent, the member
      alias template was parsed as an expression, is_detected's Op became a
      value, and the probe never failed (llvm HashBuilder.h's
      HasAddHashT; HashingTest's hash_value(42) ambiguous, frank) }
    if (CtAKind[a] = 2) and (CpTDepth > 0) and (CtNKind[CtANode[a]] <> cnkIntLit) and
       (CtNKind[CtANode[a]] <> cnkBoolLit) and not CpConcreteEnumeratorArg(CtANode[a]) then Result := True;
    { a value parameter named in a template parameter's default (`class T =
      typename PrimConv<Name>::T`, parsed before the depth counts the
      template): resolved then and there, it took the last explicit
      specialization declared, every BitCastPrim<Name> a FixedPoint one
      (clang ByteCode Interp.cpp) }
    if (CtAKind[a] = 2) and (CpInTParams > 0) and (CpTDepth = 0) and (CtANode[a] >= 0) and
       CpNodeNamesValueParm(CtANode[a], 0) then Result := True;
  end;
end;

{ a nested-name-specifier: `A::B<int>::` ... Returns the scope it names
  (-1 none parsed), or -2 when it is dependent; `depTy` then carries the
  dependent qualifier type. A leading `::` is the global scope. }
{ the class specialization of template tm whose argument pattern fits args
  (a parameter of the specialization fits any argument of its kind; a
  concrete type must be the same type); -1 }
{ a value argument against a pattern's: two different literals do not fit
  (`MB<K, W, true>` against MB<int, int, false>); anything else may }
{ the enumerator a value argument names (`wi::INL_CONST_PRECISION`), or -1 }
function CpArgEnumerator(n: Integer): Integer;
begin
  Result := -1;
  if (n < 0) or (CtNKind[n] <> cnkName) then Exit;
  if CtNQual[n] >= 0 then Result := CpLookupIn(CtNQual[n], CtNStr[n])
  else if CtNQual[n] = -1 then Result := CpLookup(CtNStr[n]);
  if (Result >= 0) and (CtDKind[Result] <> cdkEnumerator) then Result := -1;
end;

function CpLitArgFits(x, y: Integer): Boolean;
var nx, ny, ex, ey: Integer;
begin
  Result := True;
  nx := CtANode[x]; ny := CtANode[y];
  if (nx < 0) or (ny < 0) then Exit;
  { two different enumerators do not fit (gcc's wi::ints_for<..,
    INL_CONST_PRECISION> beside its CONST_PRECISION partial spec) }
  ex := CpArgEnumerator(nx); ey := CpArgEnumerator(ny);
  if (ex >= 0) and (ey >= 0) then begin Result := ex = ey; Exit; end;
  { a pattern written unqualified inside its namespace is not found from
    here: an enumerator against a plain name is compared by spelling }
  if (ex >= 0) and (CtNKind[ny] = cnkName) and (CtNQual[ny] = -1) and (CpLookup(CtNStr[ny]) < 0) then
  begin Result := CtNStr[ny] = CtDName[ex]; Exit; end;
  if (ey >= 0) and (CtNKind[nx] = cnkName) and (CtNQual[nx] = -1) and (CpLookup(CtNStr[nx]) < 0) then
  begin Result := CtNStr[nx] = CtDName[ey]; Exit; end;
  if not ((CtNKind[nx] = cnkIntLit) or (CtNKind[nx] = cnkBoolLit)) then Exit;
  { a declarator's qualifier that names its own template's value parameter
    (`template <int N, class T> int Node<N, T>::hits = 0;`) is the primary,
    not the partial specialization Node<0, T>: the definition went into the
    specialization and the primary's member had none }
  if CpDeclQual and (CtNKind[ny] = cnkName) and (CtNQual[ny] = -1) and (CpLookup(CtNStr[ny]) >= 0) and
     (CtDKind[CpLookup(CtNStr[ny])] = cdkTValueParm) then
  begin Result := False; Exit; end;
  if not ((CtNKind[ny] = cnkIntLit) or (CtNKind[ny] = cnkBoolLit)) then Exit;
  Result := CtNIVal[nx] = CtNIVal[ny];
end;

{ does type y fit pattern x (x's template parameters match anything) }
function CpTypeFits(x, y: Integer): Boolean;
var i, a, b: Integer;
begin
  Result := True;
  if (x < 0) or (x = y) then Exit;
  Result := False;
  { P = cv T fits only an A at least as cv-qualified: `_Map_base<const
    _Key, ...>` is not unordered_map<int, ...>'s base }
  if (y >= 0) and ((CtTCv[x] and not CtTCv[y]) <> 0) then Exit;
  Result := True;
  if CtTKind[x] = ctkTParam then Exit;
  Result := False;
  if (y < 0) or (CtTCv[x] <> CtTCv[y]) then Exit;
  x := CtUnqual(x); y := CtUnqual(y);
  if x = y then begin Result := True; Exit; end;
  if CtTKind[x] <> CtTKind[y] then Exit;
  if (CtTKind[x] = ctkPtr) or (CtTKind[x] = ctkLRef) or (CtTKind[x] = ctkRRef) or
     (CtTKind[x] = ctkPack) then
    Result := CpTypeFits(CtTSub[x], CtTSub[y])
  else if CtTKind[x] = ctkFunc then
  begin
    { a function type, parameter for parameter: gmock's
      FunctionMocker<R (Args...)>, whose out-of-class
      `FunctionMocker<R (Args...)>::InvokeWith (ArgumentTuple &&)` named
      the primary (no ArgumentTuple, the member left undefined) }
    if (CtListLen(CtTList[x]) <> CtListLen(CtTList[y])) or
       ((CtTFlags[x] and ctfVariadic) <> (CtTFlags[y] and ctfVariadic)) or
       (CtTRefQ[x] <> CtTRefQ[y]) or not CpTypeFits(CtTSub[x], CtTSub[y]) then Exit;
    for i := 0 to CtListLen(CtTList[x]) - 1 do
      if not CpTypeFits(CtListAt(CtTList[x], i), CtListAt(CtTList[y], i)) then Exit;
    Result := True;
  end
  else if CtTKind[x] = ctkSpecial then
  begin
    if (CtTDecl[x] <> CtTDecl[y]) or (CtListLen(CtTList[x]) <> CtListLen(CtTList[y])) then Exit;
    for i := 0 to CtListLen(CtTList[x]) - 1 do
    begin
      a := CtListAt(CtTList[x], i); b := CtListAt(CtTList[y], i);
      if CtAKind[a] <> CtAKind[b] then Exit;
      if (CtAKind[a] = 1) and not CpTypeFits(CtAType[a], CtAType[b]) then Exit;
      if (CtAKind[a] = 2) and not CpLitArgFits(a, b) then Exit;
    end;
    Result := True;
  end;
end;

{ link specialization d into template tm's chain, once }
procedure CpChainSpec(tm, d: Integer);
var c: Integer;
begin
  if (tm < 0) or (d < 0) or (tm = d) then Exit;
  c := CtDSpecFirst[tm];
  while c >= 0 do
  begin
    if c = d then Exit;
    c := CtDSpecNext[c];
  end;
  CtDSpecNext[d] := CtDSpecFirst[tm];
  CtDSpecFirst[tm] := d;
  if (CtDKind[d] = cdkClass) or (CtDKind[d] = cdkUnion) then Inc(CtClassSpecEpoch);
end;

function CpMatchSpec(tm, args: Integer): Integer;
var c, sa, i, x, y, nFit: Integer; ok: Boolean;
begin
  Result := -1;
  CpSpecAmbiguous := False;
  nFit := 0;
  if args < 0 then Exit;
  c := CtDSpecFirst[tm];
  while c >= 0 do
  begin
    sa := CtDTArgs[c];
    ok := ((CtDKind[c] = cdkClass) or (CtDKind[c] = cdkUnion)) and (sa >= 0) and
          (CtListLen(sa) = CtListLen(args));
    i := 0;
    while ok and (i < CtListLen(args)) do
    begin
      x := CtListAt(sa, i); y := CtListAt(args, i);
      if CtAKind[x] <> CtAKind[y] then ok := False
      else if CtAKind[x] = 1 then
        ok := CpTypeFits(CtAType[x], CtAType[y])
      else if CtAKind[x] = 2 then
        ok := CpLitArgFits(x, y);
      Inc(i);
    end;
    if ok then
    begin
      { an explicit specialization (template<>) that fits is the most
        specialized there is (gcc's ints_for<gw<unextended_tree>,
        VAR_PRECISION> beside ints_for<T, VAR_PRECISION>) }
      if (CtDTParams[c] >= 0) and (CtListLen(CtDTParams[c]) = 0) then
      begin
        Result := c;
        CpSpecAmbiguous := False;
        Exit;
      end;
      if Result < 0 then Result := c;
      Inc(nFit);
    end;
    c := CtDSpecNext[c];
  end;
  { more than one fits: which is more specialized is sema's question
    (the caller asks the instantiating hook) }
  if nFit > 1 then begin Result := -1; CpSpecAmbiguous := True; end;
end;

{ how many template parameters template tm declares (a pack counts one) }
function CpTmplParamCount(tm: Integer): Integer;
var m: Integer;
begin
  Result := 0;
  if (tm < 0) or (CtDInner[tm] < 0) then Exit;
  m := CtSFirst[CtDInner[tm]];
  while m >= 0 do begin
    if (CtDKind[m] = cdkTTypeParm) or (CtDKind[m] = cdkTValueParm) or (CtDKind[m] = cdkTTmplParm) then Inc(Result);
    m := CtDNextInScope[m];
  end;
end;

{ CpArgsDependent wherever the parser is: a value argument that is not a
  literal may name the parameters of the template it was written in }
function CpArgsMayDepend(args: Integer): Boolean;
var i, a: Integer;
begin
  Result := False;
  for i := 0 to CtListLen(args) - 1 do
  begin
    a := CtListAt(args, i);
    if (CtAKind[a] = 1) and CpTypeDependent(CtAType[a]) then Result := True;
    if CtAKind[a] = 4 then Result := True;
    if (CtAKind[a] = 2) and (CtANode[a] >= 0) and (CtNKind[CtANode[a]] <> cnkIntLit) and
       (CtNKind[CtANode[a]] <> cnkBoolLit) and (CtNKind[CtANode[a]] <> cnkCharLit) and
       not CpConcreteEnumeratorArg(CtANode[a]) then Result := True;
  end;
end;

{ a qualifier type known up to the instance: a specialization with
  arguments that do not depend, or a member type of one }
function CpConcreteQual(t: Integer): Boolean;
begin
  Result := False;
  if t < 0 then Exit;
  if CtTKind[t] = ctkSpecial then
    Result := (CtTList[t] >= 0) and not CpArgsDependent(CtTList[t])
  else if CtTKind[t] = ctkDependent then
    Result := ((CtTList[t] < 0) or not CpArgsDependent(CtTList[t])) and CpConcreteQual(CtTSub[t]);
end;

{ the scope that names template d's members for arguments args, given the
  primary's scope sc: a (partial) specialization whose pattern the
  arguments fit (`vector<bool, _Alloc>::f` is a member of vector<bool,
  A>); else, once the arguments do not depend, the instance's when a
  default argument, more than one fitting specialization or a base may
  decide (make_unsigned_t<long> is __make_unsigned_selector<long, true,
  false>) }
{ a partial specialization of template tm declares a parameter pack }
function CpSpecHasPack(tm: Integer): Boolean;
var c, i, l: Integer;
begin
  Result := False;
  c := CtDSpecFirst[tm];
  while c >= 0 do
  begin
    l := CtDTParams[c];
    if l >= 0 then
      for i := 0 to CtListLen(l) - 1 do
        if (CtListAt(l, i) >= 0) and ((CtDFlags[CtListAt(l, i)] and cdfPack) <> 0) then begin Result := True; Exit; end;
    c := CtDSpecNext[c];
  end;
end;

function CpSpecMemberScope(d, args, sc: Integer): Integer;
var sp, k: Integer;
begin
  Result := sc;
  if (d < 0) or (CtDKind[d] <> cdkTemplate) then Exit;
  { a declarator's qualifier with concrete arguments names one instance,
    a partial specialization's included (is-a.h's is_a_helper<const T *>:
    `template<> template<> ... is_a_helper <const gimple *>::test` went
    into the partial specialization's pattern, cloned into every instance) }
  sp := CpMatchSpec(d, args);
  if CpDeclQual and Assigned(CpSpecScopeHook) and not CpArgsDependent(args) and
     not ((sp >= 0) and (CtListLen(CtDTParams[sp]) = 0)) then   { an explicit specialization is the class }
  begin
    k := CpSpecScopeHook(d, args);
    if k >= 0 then begin Result := k; Exit; end;
  end;
  if (sp >= 0) and (CtDInner[sp] >= 0) then Result := CtDInner[sp];
  { CpMatchSpec matches argument for argument: a partial specialization
    with a pack (`_Nth_type<0, _Tp0, _Rest...>` beside an empty primary,
    libstdc++'s variant without __type_pack_element) is matched by sema;
    the primary's scope has no `type` and `_Nth_type<1, int, double>::type`
    was a value }
  if (sp < 0) and Assigned(CpSpecScopeHook) and not CpArgsDependent(args) and CpSpecHasPack(d) then
  begin
    k := CpSpecScopeHook(d, args);
    if k >= 0 then begin Result := k; Exit; end;
  end;
  { a declarator's qualifier with concrete arguments names one instance:
    `template<> int H<int>::f()` specializes H<int>'s f only (it went
    into the pattern, every H<T> took it) }
  if (sp < 0) and Assigned(CpSpecScopeHook) and
     ((CtListLen(args) < CpTmplParamCount(d)) or CpSpecAmbiguous or CpDeclQual or
      ((CtDPattern[d] >= 0) and (CtDBases[CtDPattern[d]] >= 0))) and
     not CpArgsDependent(args) then
  begin
    k := CpSpecScopeHook(d, args);
    if k >= 0 then Result := k;
  end;
end;

{ the base of class cls that is a specialization of class template tm
  (its injected class name names it inside cls), -1 when none is }
function CpBaseOfTemplate(cls, tm: Integer): Integer;
var bl, i, bt: Integer;
begin
  Result := -1;
  if (cls < 0) or (tm < 0) then Exit;
  bl := CtDBases[cls];
  for i := 0 to CtListLen(bl) - 1 do
  begin
    bt := CtUnqual(CtBType[CtListAt(bl, i)]);
    if (bt >= 0) and (CtTDecl[bt] >= 0) and
       ((CtTKind[bt] = ctkSpecial) or ((CtTKind[bt] = ctkClass) and (CtDTArgs[CtTDecl[bt]] >= 0))) and
       (CpTemplateOf(CtTDecl[bt]) = tm) then
    begin
      Result := bt;
      Exit;
    end;
  end;
end;

{ the base of class cls that is a specialization of a class template
  named name (its injected class name, wherever the template lives:
  `typename A::B` with A : ns::B<D>), -1 when none is }
function CpBaseNamed(cls: Integer; const name: AnsiString): Integer;
var bl, i, bt, tm: Integer;
begin
  Result := -1;
  if cls < 0 then Exit;
  bl := CtDBases[cls];
  for i := 0 to CtListLen(bl) - 1 do
  begin
    bt := CtUnqual(CtBType[CtListAt(bl, i)]);
    if (bt >= 0) and (CtTDecl[bt] >= 0) and
       ((CtTKind[bt] = ctkSpecial) or ((CtTKind[bt] = ctkClass) and (CtDTArgs[CtTDecl[bt]] >= 0))) then
    begin
      tm := CpTemplateOf(CtTDecl[bt]);
      if (tm >= 0) and (CtDName[tm] = name) then begin Result := bt; Exit; end;
    end;
  end;
end;

{ inside a class (or its members) derived from a specialization of
  template d: that base's type, which the base's injected class name
  denotes when d is named without arguments ([temp.local]/1); -1 }
function CpInjectedBaseOf(cls, d, depth: Integer): Integer;
var i, t, sc: Integer;
begin
  Result := -1;
  if (cls < 0) or (depth > 16) or (CtDBases[cls] < 0) then Exit;
  for i := 0 to CtListLen(CtDBases[cls]) - 1 do
  begin
    t := CtUnqual(CtBType[CtListAt(CtDBases[cls], i)]);
    if (t >= 0) and (CtTKind[t] = ctkSpecial) and (CtTList[t] >= 0) and (CpTemplateOf(CtTDecl[t]) = d) then
    begin Result := t; Exit; end;
    if (t >= 0) and ((CtTKind[t] = ctkClass) or (CtTKind[t] = ctkSpecial)) and (CtTDecl[t] >= 0) and
       ((CtDKind[CtTDecl[t]] = cdkClass) or (CtDKind[CtTDecl[t]] = cdkUnion)) then
      Result := CpInjectedBaseOf(CtTDecl[t], d, depth + 1);
    { through a base that is a specialization (`MapVector::operator[]` in
      a class derived from SmallMapVector<K, V, 4>, itself derived from
      MapVector<K, V>, llvm ScheduleDAGInstrs.cpp): its instance's bases }
    if (Result < 0) and (t >= 0) and (CtTKind[t] = ctkSpecial) and (CtTList[t] >= 0) and
       (CtTDecl[t] >= 0) and (CtDKind[CtTDecl[t]] = cdkTemplate) and
       Assigned(CpSpecScopeHook) and not CpArgsDependent(CtTList[t]) then
    begin
      sc := CpSpecScopeHook(CtTDecl[t], CtTList[t]);
      if (sc >= 0) and (CtSKind[sc] = cskClass) and (CtSOwner[sc] >= 0) and (CtSOwner[sc] <> cls) then
        Result := CpInjectedBaseOf(CtSOwner[sc], d, depth + 1);
    end;
    if Result >= 0 then Exit;
  end;
end;

function CpInjectedBase(d: Integer): Integer;
var sc, cls, k: Integer;
begin
  Result := -1;
  sc := CpScope; k := 0;
  while (sc >= 0) and (k < 64) do
  begin
    if CtSKind[sc] = cskClass then
    begin
      cls := CtSOwner[sc];
      { the template's own pattern: its name is its own injected one }
      if (cls >= 0) and (CpTemplateOf(cls) = d) then Exit;
      Result := CpInjectedBaseOf(cls, d, 0);
      if Result >= 0 then Exit;
    end;
    sc := CtSParent[sc]; Inc(k);
  end;
end;

{ after CpParseQualifier returned -2 for a qualifier dependent only
  because it names a member template of a concrete specialization
  (TO<int, short>::FS<short>::): the pattern scope its next name is found
  in, so a parse can still tell a type or template from a value; -1 for
  a qualifier truly dependent }
var CpQualScope: Integer = -1;

function CpLooksLikeTArgs: Boolean; forward;

{ is scope a, or does it enclose, scope b? }
function CpScopeEncloses(a, b: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  k := 0;
  while (b >= 0) and (k < 4096) do
  begin
    if b = a then begin Result := True; Exit; end;
    b := CtSParent[b];
    Inc(k);
  end;
end;

function CpParseQualifier(var depTy: Integer): Integer;
var d, e, sc, args, save, k, via, ws: Integer; name: AnsiString;
begin
  Result := -1;
  depTy := -1;
  CpQualScope := -1;
  if CpIs('::') then begin CpNext; Result := CtGlobal; end
  else if CpIs('decltype') and (CpPeek(1) = '(') then
  begin
    { `decltype(e)::member` }
    save := CpP;
    CpNext;
    k := 0;
    repeat
      if CpIs('(') then Inc(k) else if CpIs(')') then Dec(k);
      CpNext;
    until (k = 0) or (CpKind = CXK_EOF);
    if not CpIs('::') then begin CpRestore(save); Exit; end;
    CpRestore(save);
    depTy := CpParseDecltype;
    CpExpect('::');
    if (CtTKind[depTy] = ctkClass) and (CtDInner[CtTDecl[depTy]] >= 0) then
      Result := CtDInner[CtTDecl[depTy]]
    else
      Result := -2;
  end;
  { a cv-qualifier is no scope name: `const ::proto2::Message *` as a
    template argument (googletest's IsAProtocolMessage) went through the
    template-template probe as the qualifier `const::`; nor is `typename`
    (`typedef typename ::std::vector<T> C;`, googletest's gtest-param-util.h);
    nor is `operator` (`operator ::testing::Matcher<T> () const`, a
    conversion to a globally qualified type, gmock-matchers.h); nor are
    `delete` and `new` (`delete ::std::get<k>(args);`, googlemock's
    DeleteArg action) }
  while CpIsIdent and not (CpIs('const') or CpIs('volatile') or CpIs('__const') or CpIs('__volatile__') or
        CpIs('typename') or CpIs('operator') or CpIs('delete') or CpIs('new')) and
        ((CpPeek(1) = '::') or (CpPeek(1) = '<') or
        ((CpTok = 'template') and (Result <> -1) and (CpPeekKind(1) = CXK_IDENT))) do
  begin
    { `X::template Y<...>::`: the disambiguator }
    if (CpTok = 'template') and (Result <> -1) then
    begin
      save := CpP;
      CpNext;
      if not ((CpPeek(1) = '<') or (CpPeek(1) = '::')) then begin CpRestore(save); Exit; end;
    end;
    save := CpP;
    name := CpTok;
    if Result = -2 then
    begin
      { inside a dependent qualifier everything is dependent; but
        `T::x < y` compares unless `template` said x is a template }
      e := -1;
      if CpQualScope >= 0 then e := CtLookupHere(CpQualScope, name);
      { ...a member template the concrete qualifier's pattern declares
        (TO<C1, short>::FS<short>::with_counts<1>::type, llvm's
        TrailingObjects FixedSizeStorage) is one without `template` }
      if (CpPeek(1) = '<') and (CxTokS[CpP - 1] <> 'template') and
         not ((e >= 0) and CpDeclIsTemplate(e)) then Exit;
      CpNext;
      args := -1;
      if CpIs('<') then begin CpNext; args := CpParseTemplateArgs; end;
      if not CpIs('::') then begin CpRestore(save); Exit; end;
      CpNext;
      depTy := CtTyDependent(depTy, name, args);
      if (e >= 0) and (CtDKind[e] = cdkTemplate) and (CtDPattern[e] >= 0) and
         ((CtDKind[CtDPattern[e]] = cdkClass) or (CtDKind[CtDPattern[e]] = cdkUnion)) then
        CpQualScope := CtDInner[CtDPattern[e]]
      else if (e >= 0) and ((CtDKind[e] = cdkClass) or (CtDKind[e] = cdkUnion)) then
        CpQualScope := CtDInner[e]
      else CpQualScope := -1;
      Continue;
    end;
    CpFoundViaSpec := -1;
    if Result >= 0 then d := CpLookupIn(Result, name) else d := CpLookup(name);
    { before `::` only types, templates and namespaces count
      ([basic.lookup.qual]/1): llvm DWARFLinker's `CompileUnit::Stage::
      Cleaned`, Stage also the data member declared after the enum }
    if CpPeek(1) = '::' then d := CpPreferType(d);
    via := CpFoundViaSpec;
    { an inheriting constructor's using-declaration (`using Base::Base;`)
      is no scope: before `::` the name is still the alias it hides
      (llvm PointerUnionMembers' `using Base::operator=;` after it) }
    if (Result < 0) and (CpPeek(1) = '::') and
       ((d < 0) or (CtDKind[d] = cdkUsing) and ((CtDFlags[d] and cdfCtor) <> 0)) then
    begin
      e := CpScope;
      while (e >= 0) and (CtSKind[e] <> cskClass) do e := CtSParent[e];
      if e >= 0 then
      begin
        e := CtSFirst[e];
        while (e >= 0) and not ((CtDName[e] = name) and CpDeclIsType(e)) do e := CtDNextInScope[e];
        if e >= 0 then d := e;
      end;
    end;
    { a name before :: finds only namespaces, types and templates
      ([basic.lookup.qual]/1): `wi::neg_p (wi)` with a parameter `wi`
      (gcc's wide-int-print.h) looks past the parameter }
    { ... qualified too: `C::Flags::None` with a field Flags beside the
      enum Flags it hides (llvm GSYM CallSiteInfo's `uint8_t Flags =
      CallSiteInfo::Flags::None;`) }
    if (Result >= 0) and (d >= 0) and (CpPeek(1) = '::') and
       ((CtDKind[d] = cdkVar) or (CtDKind[d] = cdkField) or (CtDKind[d] = cdkFunc) or
        (CtDKind[d] = cdkEnumerator)) then
    begin
      e := CtDShadow[d];
      while (e >= 0) and not (CpDeclIsType(e) or (CtDKind[e] = cdkNamespace)) do e := CtDShadow[e];
      if e >= 0 then d := e;
    end;
    { ...unqualified: the type or namespace ordinary lookup passes by, a
      using-directive's beside a non-type one finds (`Target::create`
      with an enumerator Target from an unnamed namespace and the class
      from `using namespace llvm::MachO`, both at the global scope) }
    if (Result < 0) and (d >= 0) and (CpPeek(1) = '::') and
       ((CtDKind[d] = cdkVar) or (CtDKind[d] = cdkParam) or (CtDKind[d] = cdkField) or
        (CtDKind[d] = cdkFunc) or (CtDKind[d] = cdkEnumerator)) then
    begin
      CpWantTypeOrNs := True;
      e := CpLookup(name);
      CpWantTypeOrNs := False;
      if e >= 0 then d := e;
    end;
    ws := -1;
    while (Result < 0) and (d >= 0) and (CpPeek(1) = '::') and (CtDScope[d] >= 0) and
          ((CtDKind[d] = cdkVar) or (CtDKind[d] = cdkParam) or (CtDKind[d] = cdkField) or
           (CtDKind[d] = cdkFunc) or (CtDKind[d] = cdkEnumerator) or
           { a non-type template parameter: llvm TrailingObjects.h's
             `template <int Align, ...>` using `Align::Of<NextTy> ()`,
             llvm::Align }
           (CtDKind[d] = cdkTValueParm)) do
    begin
      { a class of that name in the same scope, which the variable hides
        for ordinary lookup (`extern struct lang_hooks lang_hooks;` then
        `lang_hooks::PT_begin_pragma`, gcc c-ppoutput.cc) }
      e := CtDShadow[d];
      while (e >= 0) and not (CpDeclIsType(e) or (CtDKind[e] = cdkNamespace)) do e := CtDShadow[e];
      if e >= 0 then begin d := e; Break; end;
      { outward from the scope searched, never back into it: an unscoped
        enumerator is in its enum's scope, and the lookup from that scope's
        parent found the same enumerator again. `enum Key
        { Target }` then `Target::create (s)` with a class Target from a
        using-directive looped for ever (llvm TextStubV5.cpp's getTargets,
        over 30 minutes and killed) }
      if ws < 0 then ws := CtDScope[d];
      if CtSParent[ws] < 0 then begin d := -1; Break; end;
      ws := CtSParent[ws];
      d := CpLookupFrom(ws, name);
      if (d >= 0) and (CtDScope[d] >= 0) and CpScopeEncloses(CtDScope[d], ws) then ws := CtDScope[d];
    end;
    { a class's injected name, qualified by the class
      (`TimelineView::DisplayChar::DisplayChar::Executed`, llvm-mca
      TimelineView.cpp): the class itself }
    if (d < 0) and (Result >= 0) and (CtSKind[Result] = cskClass) and (CtSOwner[Result] >= 0) and
       (CtDName[CtSOwner[Result]] = name) and (CtDKind[CtSOwner[Result]] <> cdkTemplate) then
      d := CtSOwner[Result];
    if CpPeek(1) = '<' then
    begin
      if not CpDeclIsTemplate(d) then Exit;   { a less-than, not a template-id }
      { after `.` / `->` a template the enclosing scope has does not make
        `m <` a template-id: m is the object's member first. Only the shape
        of `<...>::` does (llvm DataLayout.cpp `LHS.BitWidth < RHSBitWidth`
        with the variable template llvm::BitWidth) }
      if CpMemberCtx and (Result = -1) then
      begin
        CpNext;
        e := Ord(CpLooksLikeTArgs);
        CpRestore(save);
        if e = 0 then Exit;
      end;
      CpNext; CpNext;
      args := CpParseTemplateArgs;
      if not CpIs('::') then begin CpRestore(save); Exit; end;
      CpNext;
      { a member template of a concrete specialization (`A<X>::in<Y>::v`,
        `A<X>::h<Y>::den`): found in the primary's scope, it names the
        class's parameters, which only the instance binds. Dependent on
        the qualifier, as `typename A<T>::template in<Y>` is; sema looks
        it up in the instance. std::chrono's duration::__is_harmonic }
      if (Result >= 0) and (depTy >= 0) and (CtTKind[depTy] = ctkSpecial) and not CtIsDependent(depTy) and
         not CpArgsDependent(CtTList[depTy]) and (d >= 0) and (CtDKind[d] = cdkTemplate) and CpNestedInPattern(d) then
      begin
        depTy := CtTyDependent(depTy, name, args);
        Result := -2;
        if (CtDPattern[d] >= 0) and ((CtDKind[CtDPattern[d]] = cdkClass) or (CtDKind[CtDPattern[d]] = cdkUnion)) then
          CpQualScope := CtDInner[CtDPattern[d]];
        Continue;
      end;
      { a specialization: which one is known only once its arguments are;
        with dependent arguments the qualifier is dependent, else members
        are found in the primary template's scope until sema instantiates }
      d := CpTemplateOf(d);
      depTy := CtTySpecial(d, args);
      { an alias template's specialization with concrete arguments, as a
        qualifier: its members are the members of the class it names, bases
        included. Looked up in the primary's copy of the target, a member a
        base declares (llvm's ilist<T> = iplist<T>, whose iterator comes from
        iplist_impl) was not found and `ilist<Node>::iterator E` a value }
      if Assigned(CpAliasTargetHook) and not CpArgsDependent(args) then
      begin
        k := CpAliasTargetHook(depTy);
        { substituting the target instantiates it: the instance class }
        if (k >= 0) and (CtTKind[CtUnqual(k)] = ctkClass) and (CtTDecl[CtUnqual(k)] >= 0) and
           (CtDInner[CtTDecl[CtUnqual(k)]] >= 0) then
        begin
          depTy := CtUnqual(k);
          Result := CtDInner[CtTDecl[CtUnqual(k)]];
          Continue;
        end;
        if (k >= 0) and (CtTKind[CtUnqual(k)] = ctkSpecial) and (CtTList[CtUnqual(k)] >= 0) and
           not CpArgsDependent(CtTList[CtUnqual(k)]) and (CtTDecl[CtUnqual(k)] >= 0) and
           (CtDKind[CtTDecl[CtUnqual(k)]] = cdkTemplate) and Assigned(CpSpecScopeHook) then
        begin
          e := CpSpecScopeHook(CtTDecl[CtUnqual(k)], CtTList[CtUnqual(k)]);
          if e >= 0 then
          begin
            depTy := CtUnqual(k);
            Result := e;
            Continue;
          end;
        end;
      end;
      sc := CpSpecMemberScope(d, args, CpInnerOf(d));
      if (sc < 0) or (CpArgsDependent(args) and not CpDeclQual) then begin Result := -2; Continue; end;
      Result := sc;
      Continue;
    end;
    CpNext; CpNext;   { name :: }
    { a base's injected class name: `TO::FS<Ty...>` in `class C1 : TO<C1,
      short>` is TO<C1, short>::FS, not the primary's (llvm's
      TrailingObjects) }
    if (Result < 0) and (d >= 0) and (CpTemplateOf(d) >= 0) then
    begin
      k := CpInjectedBase(CpTemplateOf(d));
      if k >= 0 then
      begin
        depTy := k;
        sc := CpSpecMemberScope(CpTemplateOf(d), CtTList[k], CpInnerOf(CpTemplateOf(d)));
        if (sc < 0) or CpArgsDependent(CtTList[k]) then Result := -2 else Result := sc;
        Continue;
      end;
    end;
    { a using-declaration of a typedef qualifies as the typedef does
      (`using ::std::ostream; ostream::fmtflags`, googletest's printers) }
    k := 0;
    while (d >= 0) and (CtDKind[d] = cdkUsing) and (CtDTarget[d] >= 0) and (k < 64) and
          ((CtDKind[CtDTarget[d]] = cdkTypedef) or (CtDKind[CtDTarget[d]] = cdkUsing)) do
    begin d := CtDTarget[d]; Inc(k); end;
    if (d >= 0) and (CtDKind[d] = cdkTTypeParm) then
    begin
      depTy := CtTyTParam(d);
      Result := -2;
      Continue;
    end;
    { a member typedef found unqualified through a concrete base
      specialization not instantiated yet, its type naming the template's
      parameters (`using TT = Map<D>;` in Fix<D>, TT::s () in a class
      derived from Fix<long>): the instance's member, which sema
      resolves, as CpParseTypeName defers it. The pattern's Map<D> stayed
      dependent: "a dependent name outside a template instantiation" in
      llvm TrieRawHashMapTest's TrieType::value_type (frank) }
    if (via >= 0) and (d >= 0) and (CtDKind[d] = cdkTypedef) and (CtDType[d] >= 0) and
       (CtIsDependent(CtDType[d]) or
        ((CtTKind[CtDType[d]] = ctkSpecial) and CpArgsMayDepend(CtTList[CtDType[d]]))) then
    begin
      depTy := CtTyDependent(via, name, -1);
      Result := -2;
      Continue;
    end;
    { ...and an enumeration or class nested in the pattern, found the same
      way: the instance's own one. `DomTreeUpdater::UpdateStrategy::Eager`,
      UpdateStrategy a member enum of the base GenericDomTreeUpdater<...>,
      was the primary's enum, and no constructor of the instance took it
      (llvm DomTreeUpdater in 8 Transforms/Utils units) }
    if (via >= 0) and (d >= 0) and ((CtDKind[d] = cdkEnum) or (CtDKind[d] = cdkClass) or (CtDKind[d] = cdkUnion)) and
       CpNestedInPattern(d) and (CpPeek(1) <> '<') then
    begin
      depTy := CtTyDependent(via, name, -1);
      Result := -2;
      { its members' kinds, for what follows: `Analysis::Result (Function
        &, ...)` in a MOCK_METHOD2 of llvm PassBuilderCallbacksTest is a
        function type, Result a member type of the base's nested class }
      if (CtDKind[d] = cdkClass) or (CtDKind[d] = cdkUnion) then CpQualScope := CtDInner[d];
      Continue;
    end;
    { ...and one found in the primary's scope behind a concrete
      template-id (`Ret<Info>::Plain::Inner`): the pattern's Plain, whose
      Inner names R. Dependent on the qualifier, as a member template is
      there; sema takes the instance's (googlemock's
      ReturnAction<R>::Impl<U>::State, llvm MemProfTest and two more) }
    if (Result >= 0) and (depTy >= 0) and (CtTKind[depTy] = ctkSpecial) and not CtIsDependent(depTy) and
       not CpArgsDependent(CtTList[depTy]) and (d >= 0) and
       ((CtDKind[d] = cdkClass) or (CtDKind[d] = cdkUnion) or (CtDKind[d] = cdkEnum)) and
       CpNestedInPattern(d) and not CpDeclQual then
    begin
      depTy := CtTyDependent(depTy, name, -1);
      Result := -2;
      CpQualScope := CtDInner[d];
      Continue;
    end;
    sc := CpInnerOf(d);
    { a declarator's (or an explicit specialization's) qualifier naming an
      alias of a concrete template-id
      (`template <> class LProxy::Result`, LProxy = Proxy<LAM, Fn>): the
      instance, as Proxy<LAM, Fn>:: written out names it (CpSpecMemberScope).
      It was the primary's own scope, whose Result was defined (llvm
      LoopAnalysisManager.h:90) }
    if (CpDeclQual or (CpScope >= 0) and (CtSKind[CpScope] = cskTemplate) and (CtSFirst[CpScope] < 0)) and
       (d >= 0) and (CtDKind[d] = cdkTypedef) and (CtDType[d] >= 0) and
       (CtTKind[CtUnqual(CtDType[d])] = ctkSpecial) and (CtTDecl[CtUnqual(CtDType[d])] >= 0) and
       (CtDKind[CtTDecl[CtUnqual(CtDType[d])]] = cdkTemplate) and
       not CpArgsDependent(CtTList[CtUnqual(CtDType[d])]) then
    begin
      if CpDeclQual then
        sc := CpSpecMemberScope(CtTDecl[CtUnqual(CtDType[d])], CtTList[CtUnqual(CtDType[d])], sc)
      else if Assigned(CpSpecScopeHook) then
      begin
        e := CpSpecScopeHook(CtTDecl[CtUnqual(CtDType[d])], CtTList[CtUnqual(CtDType[d])]);
        if e >= 0 then sc := e;
      end;
    end;
    { a member typedef of a concrete specialization whose type names the
      template's parameters (`traits<true>::uk::value`, uk = bc<U>;
      libstdc++'s _Traits::__unique_keys::value): the instance's member,
      which sema resolves; the pattern's type would be U's }
    if (d >= 0) and (CtDKind[d] = cdkTypedef) and CpConcreteQual(depTy) and
       (CtIsDependent(CtDType[d]) or
        ((CtTKind[CtDType[d]] = ctkSpecial) and CpArgsMayDepend(CtTList[CtDType[d]]))) then
    begin
      depTy := CtTyDependent(depTy, name, -1);
      Result := -2;
      Continue;
    end;
    { a typedef of a concrete specialization: sema looks the member up in
      the instance (`typedef tr<long> T; T::x`), as for `tr<long>::x` }
    if (sc >= 0) and (d >= 0) and (CtDKind[d] = cdkTypedef) and (CtTKind[CtDType[d]] = ctkSpecial) then
      depTy := CtDType[d];
    { an alias of a specialization with dependent arguments }
    if (sc >= 0) and (d >= 0) and (CtDKind[d] = cdkTypedef) and (CtTKind[CtDType[d]] = ctkSpecial) and
       (CtIsDependent(CtDType[d]) or CpArgsDependent(CtTList[CtDType[d]])) then
    begin
      depTy := CtDType[d];
      Result := -2;
      Continue;
    end;
    if sc < 0 then
    begin
      { a typedef of an alias template's specialization (`using R =
        ratio_divide<P, Q>; R::den`, concrete arguments): an alias has no
        scope of its own, sema resolves it to what it names. std::chrono's
        __is_harmonic is one, and milliseconds' copy failed, then recursed }
      { ...or of a decltype, which sema evaluates (`using N2 = decltype
        (G ());` at namespace scope, no longer dependent, then N2::ct) }
      if (d >= 0) and (CtDKind[d] = cdkTypedef) and (CtDType[d] >= 0) and
         (CtIsDependent(CtDType[d]) or (CtTKind[CtUnqual(CtDType[d])] = ctkSpecial) or
          (CtTKind[CtUnqual(CtDType[d])] = ctkDecltype)) then
      begin
        depTy := CtDType[d];
        Result := -2;
        Continue;
      end;
      { a base's injected class name through the derived class:
        `typename FlatTuple::FlatTupleBase::Indices` and the initializer
        `FlatTuple::FlatTupleBase (...)` (googletest's FlatTuple), the
        template's bare name standing for the base specialization }
      if (Result >= 0) and (CtSKind[Result] = cskClass) and (CtSOwner[Result] >= 0) then
      begin
        { not a member: the template found from where we stand }
        k := d;
        if k < 0 then k := CpLookup(name);
        if (k >= 0) and (CtDKind[k] = cdkTemplate) then k := CpBaseOfTemplate(CtSOwner[Result], CpTemplateOf(k))
        else k := -1;
        { a base template not visible from here (`using M2::MB::MB;` with
          the base `::in::MB<M2<A, B>>`, googlemock's MATCHER_P macros'
          `using full_name::MatcherBaseImpl::MatcherBaseImpl;`): the base
          whose template has the name }
        if k < 0 then k := CpBaseNamed(CtSOwner[Result], name);
        if k >= 0 then
        begin
          depTy := k;
          Result := -2;
          Continue;
        end;
      end;
      { the first name, a base template's injected class name seen from a
        member of the derived class, lookup having found the base's
        constructor template of that name (clang DeclOpenMP.cpp's
        `OMPDeclarativeDirective::createDirective<...> (...)` in
        OMPThreadPrivateDecl::Create, the base with a variadic constructor) }
      if Result < 0 then
      begin
        k := CpScope;
        while (k >= 0) and not ((CtSKind[k] = cskClass) and (CtSOwner[k] >= 0)) do k := CtSParent[k];
        if k >= 0 then k := CpBaseNamed(CtSOwner[k], name);
        if k >= 0 then
        begin
          depTy := k;
          Result := -2;
          Continue;
        end;
      end;
      CpError('`' + name + '` is not a namespace or class');
    end;
    { a typedef of a concrete specialization names that specialization's
      members as the template-id would (`using MB = _Map_base<...>;
      MB::mapped_type`, unordered_map's _M_h[k]) }
    if (d >= 0) and (CtDKind[d] = cdkTypedef) and (CtTKind[CtDType[d]] = ctkSpecial) and
       (CtTList[CtDType[d]] >= 0) then
      sc := CpSpecMemberScope(CpTemplateOf(CtTDecl[CtDType[d]]), CtTList[CtDType[d]], sc);
    { a typedef naming a class outright (`S<int>::type::value`, type =
      std::true_type, resolved to integral_constant<bool, true>): the
      specialization before it no longer qualifies what follows. Kept,
      sema looked value up in S<int>'s instance: not declared, for a
      template with a defaulted parameter (libstdc++'s
      __is_invocable_impl<R, Ret, false, __void_t<...>>::type) }
    { The same for a typedef naming an enumeration (`json::value_t::null`,
      value_t = detail::value_t in basic_json<>): the enumerator was looked
      up again in basic_json's instance, and was not declared there }
    if (d >= 0) and (CtDKind[d] = cdkTypedef) and (CtDType[d] >= 0) and
       ((CtTKind[CtUnqual(CtDType[d])] = ctkClass) or (CtTKind[CtUnqual(CtDType[d])] = ctkEnum)) and
       not CtIsDependent(CtDType[d]) then
      depTy := -1;
    Result := sc;
  end;
end;

{ `decltype(e)::` ahead: a nested-name-specifier, not a type by itself }
function CpDecltypeQualAhead: Boolean;
var save, k: Integer;
begin
  Result := False;
  if not ((CpIs('decltype') or CpIs('__decltype')) and (CpPeek(1) = '(')) then Exit;
  save := CpP;
  CpNext;
  k := 0;
  repeat
    if CpIs('(') then Inc(k) else if CpIs(')') then Dec(k);
    CpNext;
  until (k = 0) or (CpKind = CXK_EOF);
  Result := CpIs('::');
  CpRestore(save);
end;

{ ---------------------------------------------------------------- decl-specifiers }

{ the class a declaration in scope sc is a member of, looking through the
  template-parameter scopes of member templates; -1 }
function CpEnclosingClass(sc: Integer): Integer;
begin
  while (sc >= 0) and (CtSKind[sc] = cskTemplate) do sc := CtSParent[sc];
  if (sc >= 0) and (CtSKind[sc] = cskClass) then Result := CtSOwner[sc] else Result := -1;
end;

{ at a qualified name whose last component names the class it qualifies,
  followed by `(`: a constructor declarator }
{ `poly_int<N, C>::operator C () const` (gcc poly-int.h), `N::X::operator=`:
  a qualified name ending in `::operator` is the declarator of an out-of-line
  operator or conversion function, not a type. It was read as the type
  `typename poly_int<...>::operator` declaring a function `C`, and the class's
  conversion function was never defined. Does not move. }
function CpQualifiedOperatorAhead: Boolean;
var i, depth: Integer;
begin
  Result := False;
  i := CpP;
  if (i < CxTokN) and (CxTokS[i] = '::') then Inc(i);
  while i < CxTokN do
  begin
    if CxTokKind[i] <> CXK_IDENT then Exit;
    Inc(i);
    if (i < CxTokN) and (CxTokS[i] = '<') then
    begin
      depth := 0;
      while i < CxTokN do
      begin
        if CxTokS[i] = '<' then Inc(depth)
        else if CxTokS[i] = '>' then Dec(depth)
        else if CxTokS[i] = '>>' then
        begin
          { at depth 1 its second `>` closes an enclosing list
            (`hash<std::vector<bool, A>>::operator()`): the name ends here }
          if depth = 1 then Exit;
          Dec(depth, 2);
        end
        else if (CxTokS[i] = ';') or (CxTokS[i] = '{') then Exit;
        Inc(i);
        if depth <= 0 then Break;
      end;
    end;
    if (i >= CxTokN) or (CxTokS[i] <> '::') then Exit;
    Inc(i);
    if (i < CxTokN) and (CxTokS[i] = 'operator') then begin Result := True; Exit; end;
  end;
end;

function CpQualifiedCtorAhead: Boolean;
var save, sc, dep: Integer; saveQ: Boolean;
begin
  Result := False;
  if not ((CpIsIdent and ((CpPeek(1) = '::') or (CpPeek(1) = '<'))) or CpIs('::')) then Exit;
  save := CpP;
  saveQ := CpDeclQual;
  CpDeclQual := True;
  sc := CpParseQualifier(dep);
  CpDeclQual := saveQ;
  if (sc >= 0) and CpIsIdent and (CpPeek(1) = '(') and (CtSOwner[sc] >= 0) and
     (CtSKind[sc] = cskClass) and (CtDName[CtSOwner[sc]] = CpTok) then
    Result := True;
  CpRestore(save);
end;

procedure CpSpecInit(var sp: TCpSpec);
begin
  FillChar(sp, SizeOf(sp), 0);
  sp.Ty := -1;
  sp.Defined := -1;
  sp.Align := -1; sp.Mode := ''; sp.Vec := 0;
end;

var
  { > 0 while an alias-declaration's type-id is parsed: `struct stat` there
    names the class lookup finds, though a `;` follows (CpParseClassSpec
    took `using Stat = struct stat;` for `struct stat;`, declared a new,
    empty local struct, and fmt's os.cc fstat (fd, &file_stat) had no
    viable function) }
  CpInAliasType: Integer = 0;

function CpParseClassSpec(var sp: TCpSpec): Integer; forward;
function CpParseEnumSpec(var sp: TCpSpec): Integer; forward;

{ is the current token the start of a type (used to tell declarations from
  expressions) }
function CxsResolveTQuiet(t: Integer): Integer; forward;   { cxx_sema.inc }
function CxsResolveTQuietAt(t, scope: Integer): Integer; forward;   { cxx_sema.inc }
function CxsNamesUndeducedAutoAt(e, scope: Integer): Boolean; forward;   { cxx_sema.inc }

{ a qualifier the parser took for dependent (sc = -2) that is not: an
  alias of a decltype outside any template, `using N2 = decltype (G ());
  ... std::is_same<N2::ct, int>`. Resolved, the name is looked up in its
  class: fmt's FMT_STRING local class, whose char_type the
  format_string_char specialization reads, made is_same<...> take N2::ct
  for a value, and xchar.h's exotic-char format (Char not char nor
  wchar_t) was chosen for a wchar_t string (xchar-test) }
function CxtArgsDependent(l: Integer): Boolean; forward;   { cxx_template.inc }

{ ... and a member type of a specialization of concrete arguments, whose
  pattern declares it through a parameter: `Q::object_t::iterator` with
  Q = basic<fmap> and object_t = OT<int, int>, OT a template template
  parameter. Taken for a value, `iterator_traits<Q::object_t::iterator>`
  had a value argument (nlohmann json's with_object_t<forward_only_map>,
  unit-custom-object-type) }
function CpQualOfConcreteSpec(dep: Integer): Boolean;
var u, q: Integer;
begin
  Result := False;
  if dep < 0 then Exit;
  u := CtUnqual(dep);
  if (CtTKind[u] <> ctkDependent) or (CtTList[u] >= 0) then Exit;
  q := CtTSub[u];
  Result := (q >= 0) and (CtTKind[q] = ctkSpecial) and (CtTList[q] >= 0) and not CxtArgsDependent(CtTList[q]);
end;

{ is t dependent only through decltypes (of concrete expressions, when
  no template encloses): a template-id whose dependent arguments are all
  decltype types or such template-ids }
{ is the parser inside a member function's body defined outside its
  class (`int M::f () { ... }`): sema finds `this` there (CxsDecltypeIn
  walks the blocks up), and the class is complete }
function CpInMemberBody: Boolean;
var k, f: Integer;
begin
  Result := False;
  k := CpScope;
  while (k >= 0) and (CtSKind[k] = cskBlock) do k := CtSParent[k];
  if (k < 0) or (CtSKind[k] <> cskFunc) then Exit;
  f := CtSOwner[k];
  Result := (f >= 0) and (CtDKind[f] = cdkFunc) and (CtDScope[f] >= 0) and
            (CtSKind[CtDScope[f]] = cskClass);
end;

{ does node e (depth-bounded) use `this`, written or implied by an
  unqualified member name? Sema knows the member function then, the
  parser not yet }
function CpNodeUsesThis(e, depth: Integer): Boolean;
var k, d: Integer;
begin
  Result := False;
  if (e < 0) or (depth > 64) then Exit;
  if CtNKind[e] = cnkThis then begin Result := True; Exit; end;
  if (CtNKind[e] = cnkName) and (CtNQual[e] < 0) then
  begin
    d := CpLookup(CtNStr[e]);
    if (d >= 0) and ((CtDKind[d] = cdkField) or
       ((CtDKind[d] = cdkFunc) and (CtDScope[d] >= 0) and (CtSKind[CtDScope[d]] = cskClass))) then
    begin
      Result := True;
      Exit;
    end;
  end;
  if CpNodeUsesThis(CtNA[e], depth + 1) or CpNodeUsesThis(CtNB[e], depth + 1) or
     CpNodeUsesThis(CtNC[e], depth + 1) then begin Result := True; Exit; end;
  k := CtNKid[e];
  while k >= 0 do
  begin
    if CpNodeUsesThis(k, depth + 1) then begin Result := True; Exit; end;
    k := CtNNext[k];
  end;
end;

function CpOnlyDecltypeDep(t, depth: Integer): Boolean;
var u, i, a: Integer;
begin
  Result := False;
  if (t < 0) or (depth > 20) then Exit;
  u := CtUnqual(t);
  { a decltype naming a local whose `auto` is not deduced yet (sema
    deduces it; the parser runs ahead): left undecided, as before }
  if CtTKind[u] = ctkDecltype then begin
    { ...and one using `this` (cmake's `using ParallelType = decltype
      (this->AutogenTarget.Parallel);` in a member function's block:
      "`this` outside a member function") }
    Result := (Integer(CtTN[u]) >= 0) and not CxsNamesUndeducedAutoAt(Integer(CtTN[u]), CpScope) and
              (not CpNodeUsesThis(Integer(CtTN[u]), 0) or CpInMemberBody);
    Exit;
  end;
  if not CtIsDependent(u) then begin Result := True; Exit; end;
  case CtTKind[u] of
    { a member type of a qualifier that itself depends through a decltype;
      one of a concrete template-id (`std::conditional<sizeof (long double)
      != 1, long double, X>::type`, not folded while parsing) is not, and
      resolving it here took the primary of fmt's buffer_sizes<long_double> }
    ctkDependent: Result := (CtTSub[u] >= 0) and CtIsDependent(CtTSub[u]) and
                            CpOnlyDecltypeDep(CtTSub[u], depth + 1);
    ctkPtr, ctkLRef, ctkRRef, ctkArray: Result := CpOnlyDecltypeDep(CtTSub[u], depth + 1);
    ctkSpecial:
      begin
        if (CtTList[u] < 0) or ((CtTDecl[u] >= 0) and (CtDKind[CtTDecl[u]] = cdkTTmplParm)) then Exit;
        for i := 0 to CtListLen(CtTList[u]) - 1 do
        begin
          a := CtListAt(CtTList[u], i);
          if CtAKind[a] = 2 then Continue;
          if CtAKind[a] <> 1 then Exit;
          if not CpOnlyDecltypeDep(CtAType[a], depth + 1) then Exit;
        end;
        Result := True;
      end;
  end;
end;

function CpResolvedQualIsType(dep: Integer; const name: AnsiString): Boolean;
var r, d, k: Integer;
begin
  Result := False;
  if dep < 0 then Exit;
  k := CpScope;
  while k >= 0 do begin
    if CtSKind[k] = cskTemplate then Exit;   { a template: the qualifier may really be dependent }
    k := CtSParent[k];
  end;
  { outside every template nothing is dependent: a decltype nested in a
    template-id is concrete too. `std::iterator_traits<decltype (V)::
    iterator>::iterator_category` as a template argument read as a value,
    "iterator_category is not a constant" (llvm unittests/ADT/STLExtrasTest.cpp) }
  if CtIsDependent(dep) and (CtTKind[CtUnqual(dep)] <> ctkDecltype) and
     not CpQualOfConcreteSpec(dep) and not CpOnlyDecltypeDep(dep, 0) then Exit;
  { resolved from where the parser stands: a decltype in the qualifier
    names its operands there. In a condition (`if (std::is_same<decltype
    (Id), int>::value)`) CxsScope was still the enclosing function's
    outer scope, and a local was "not declared" (llvm STLExtrasTest's
    EXPECT_TRUE over decltype (IdentityLambda (...))) }
  r := CtUnqual(CxsResolveTQuietAt(dep, CpScope));
  if (r < 0) or (CtTKind[r] <> ctkClass) or (CtTDecl[r] < 0) or (CtDInner[CtTDecl[r]] < 0) then Exit;
  d := CpLookupIn(CtDInner[CtTDecl[r]], name);
  Result := CpDeclIsType(d);
end;

function CpStartsType: Boolean;
var s: AnsiString; d, save, dep, sc: Integer;
begin
  Result := False;
  if CpKind <> CXK_IDENT then
  begin
    if CpIs('::') then
    begin
      save := CpP;
      sc := CpParseQualifier(dep);
      { a tag a function of the same name hides is no type here either:
        leveldb's `::stat(filename.c_str(), &file_stat)` beside `struct
        ::stat file_stat;` was a functional cast to struct stat }
      { dependent without `typename`: a type only when a name follows,
        as unqualified below. googletest's GMOCK_KIND_OF_ is
        `static_cast<TypeKind>(::testing::internal::KindOf<type>::value)`,
        which read as a functional cast and wanted a `(` }
      Result := CpIsIdent and (((sc = -2) and (CpPeekKind(1) = CXK_IDENT)) or
                ((sc <> -2) and CpDeclIsType(CpLookupIn(sc, CpTok)) and
                not CpTagHidden(CpLookupIn(sc, CpTok))));
      CpRestore(save);
    end;
    Exit;
  end;
  s := CpTok;
  if (s = 'void') or (s = 'bool') or (s = 'char') or (s = 'short') or (s = 'int') or
     (s = 'long') or (s = 'float') or (s = 'double') or (s = 'signed') or (s = 'unsigned') or
     (s = 'wchar_t') or (s = 'char16_t') or (s = 'char32_t') or (s = 'char8_t') or
     (s = '__int128') or (s = '__int128_t') or (s = '__uint128_t') or (s = 'auto') or (s = 'const') or (s = 'volatile') or
     (s = 'class') or (s = 'struct') or (s = 'union') or (s = 'enum') or (s = 'typename') or
     (s = 'decltype') or (s = '__decltype') or (s = '__typeof__') or (s = '__typeof') or (s = 'typeof') or
     (s = 'static') or (s = 'extern') or (s = 'inline') or (s = 'constexpr') or
     (s = 'typedef') or (s = 'virtual') or (s = 'explicit') or (s = 'friend') or
     (s = 'mutable') or (s = 'thread_local') or (s = 'register') or (s = '__signed__') or
     (s = '_Bool') or (s = '__float128') or (s = '_Complex') or (s = '__complex__') or
     (s = '_Float32') or (s = '_Float64') or (s = '_Float32x') or (s = '_Float64x') or (s = '_Float128') or
     (s = '__builtin_va_list') or
     (CpIsTypeTrait(s) and (CpPeek(1) = '(')) or
     { (__attribute__ ((vector_size (16))) int) { 4, 1, 2, 3 } }
     ((s = '__attribute__') and (CpP > 0) and (CxTokS[CpP - 1] = '(')) then
  begin
    Result := True;
    Exit;
  end;
  if (CpPeek(1) = '::') or (CpPeek(1) = '<') then
  begin
    save := CpP;
    sc := CpParseQualifier(dep);
    if CpIsIdent and (CpP <> save) then
    begin
      { dependent without `typename`: a value, unless a name follows it,
        which no expression has (`Paths::const_iterator i = ...` with
        Paths = ExternalStringHashMap<Node*>::Type, a member typedef of an
        instance naming the template's parameter: dependent only while
        parsing; ninja's state.cc) }
      { a concrete qualifier whose pattern scope is known: what the name is there }
      if (sc = -2) and (CpQualScope >= 0) and (CtLookupHere(CpQualScope, CpTok) >= 0) then
        Result := CpDeclIsType(CtLookupHere(CpQualScope, CpTok))
      else if (sc = -2) and CpResolvedQualIsType(dep, CpTok) then
        Result := True
      else if sc = -2 then
        Result := (CpPeekKind(1) = CXK_IDENT) and (CpPeek(1) <> 'and') and (CpPeek(1) <> 'or') and
                  (CpPeek(1) <> 'bitand') and (CpPeek(1) <> 'bitor') and (CpPeek(1) <> 'xor') and
                  (CpPeek(1) <> 'and_eq') and (CpPeek(1) <> 'or_eq') and (CpPeek(1) <> 'xor_eq') and
                  (CpPeek(1) <> 'not_eq')
      else Result := CpDeclIsType(CpLookupIn(sc, CpTok)) and not CpTagHidden(CpLookupIn(sc, CpTok));
      { a template-id that is itself a type: X<int> x; }
    end
    else if CpP = save then
    begin
      d := CpLookup(s);
      Result := CpDeclIsType(d) and not CpTagHidden(d);
    end
    else
      Result := (sc >= 0) and False;
    { `A<int> x;`: the qualifier loop stopped at a template-id not followed by :: }
    if (not Result) and (CpP = save) and (CpPeek(1) = '<') then
    begin
      CpRestore(save);
      d := CpLookup(s);
      Result := CpDeclIsType(d) and CpDeclIsTemplate(d);
    end;
    CpRestore(save);
    Exit;
  end;
  d := CpLookup(s);
  Result := CpDeclIsType(d) and not CpTagHidden(d);
end;

{ at a type in sizeof/alignof ( ... ): `T (X ...)` where X cannot begin a
  parameter declaration is a functional cast, so the operand is an
  expression. libcody'''s Assert, `sizeof (bool (!w.empty ()))` and
  `sizeof (bool (w.size () == 0))`, read as a function type and stopped
  cc1plus'''s libcody. Only a type of names and `::` is looked through. }
function CpFunctionalCastAhead: Boolean;
var k, i: Integer; s: AnsiString; save: Integer;
begin
  Result := False;
  k := 0;
  if CpPeek(k) = '::' then Inc(k);
  while True do
  begin
    s := CpPeek(k);
    if (s = '') or not ((s[1] in ['A'..'Z', 'a'..'z', '_'])) then Exit;
    { decltype (e) / typeof (e) is a type, whatever e is }
    if (s = 'decltype') or (s = 'typeof') or (s = '__typeof__') or (s = '__typeof') or
       (s = '__underlying_type') then Exit;
    Inc(k);
    if CpPeek(k) = '::' then Inc(k) else Break;
  end;
  if CpPeek(k) <> '(' then Exit;
  s := CpPeek(k + 1);
  if (s = ')') or (s = '*') or (s = '&') or (s = '&&') or (s = '...') or (s = '[') or (s = '^') then Exit;
  { `T (Q::*)(...)`, a pointer to member: a nested declarator, never a cast
    (llvm AlignOfTest's sizeof (double (S6::*) ())) }
  i := k + 1;
  if CpPeek(i) = '::' then Inc(i);
  while (CpPeek(i) <> '') and (CpPeek(i)[1] in ['A'..'Z', 'a'..'z', '_']) and (CpPeek(i + 1) = '::') do
  begin
    if CpPeek(i + 2) = '*' then Exit;
    Inc(i, 2);
  end;
  { a type name after the paren is a parameter list (`bool (int)`) }
  save := CpP;
  while k >= 0 do begin CpNext; Dec(k); end;
  Result := not CpStartsType;
  CpRestore(save);
end;

{ alignas's operand, the open paren read: a type-id is alignof of it }
function CpParseAlignOperand: Integer;
var t: Integer;
begin
  if CpStartsType and not CpFunctionalCastAhead then
  begin
    t := CpParseTypeId;
    Result := CtNode(cnkAlignof, CpP);
    CtNType2[Result] := t;
  end
  else Result := CpParseAssignExpr;
end;

{ gcc's type-yielding builtins }
function CpIsTypeTrait(const s: AnsiString): Boolean;
begin
  Result := (s = '__underlying_type') or (s = '__remove_cv') or (s = '__remove_reference') or
            (s = '__remove_cvref') or (s = '__decay') or (s = '__add_pointer') or
            (s = '__add_lvalue_reference') or (s = '__add_rvalue_reference') or
            (s = '__remove_pointer') or (s = '__remove_extent') or (s = '__remove_all_extents') or
            (s = '__type_pack_element') or (s = '__remove_volatile') or (s = '__remove_const') or
            (s = '__add_const') or (s = '__add_volatile') or (s = '__add_cv') or
            (s = '__make_signed') or (s = '__make_unsigned') or (s = '__common_type') or
            (s = '__builtin_common_type');
end;

function CpParseTypeTrait: Integer;
var items: array of Integer; n: Integer; name: AnsiString; t: Integer;
begin
  name := CpTok;
  CpNext;
  CpExpect('(');
  n := 0;
  SetLength(items, 4);
  while not CpIs(')') do
  begin
    { __type_pack_element takes an index first }
    if not CpStartsType then
    begin
      t := CpParseAssignExpr;
      t := CtTyDecltype(t);
    end
    else
      t := CpParseTypeId;
    if CpAccept('...') then t := CtTyPack(t);
    if n >= Length(items) then SetLength(items, n * 2);
    items[n] := t;
    Inc(n);
    if not CpAccept(',') then Break;
  end;
  CpExpect(')');
  Result := CtTyTrait(name, CtListFrom(items, n));
end;

{ the scope each decltype operand was written in, by node: sema
  resolves it there, not where the type is used (`using t =
  decltype(_S_test<F>(0))` names a base class member) }
var CpDecltypeScope: array of Integer;

function CpDecltypeScopeOf(e: Integer): Integer;
begin
  Result := -1;
  if (e >= 0) and (e < Length(CpDecltypeScope)) then Result := CpDecltypeScope[e];
end;

function CpParseDecltype: Integer;
var e, save, i: Integer;
begin
  CpNext;
  CpExpect('(');
  if CpIs('auto') and (CpPeek(1) = ')') then
  begin
    CpNext; CpNext;
    Result := CtTyAuto(True);
    Exit;
  end;
  save := CpNoGt;
  CpNoGt := 0;
  e := CpParseExpr;
  CpNoGt := save;
  CpExpect(')');
  { decltype(nullptr) is std::nullptr_t, known now: as a decltype it
    counted as dependent, so `is_constructible<T *, nullptr_t &&>::value`
    outside a template was "a dependent name" (gcc's
    std::make_pair (nullptr, nullptr) into a pair of pointers) }
  if CtNKind[e] = cnkNullptr then begin Result := CtTBuiltin[ctbNullptr]; Exit; end;
  if e >= Length(CpDecltypeScope) then
  begin
    i := Length(CpDecltypeScope);
    SetLength(CpDecltypeScope, e * 2 + 256);
    while i < Length(CpDecltypeScope) do begin CpDecltypeScope[i] := -1; Inc(i); end;
  end;
  CpDecltypeScope[e] := CpScope;
  if (CpScope >= 0) and (CtSKind[CpScope] = cskNamespace) then
  begin
    if e >= Length(CtDecltypeConcrete) then
    begin
      i := Length(CtDecltypeConcrete);
      SetLength(CtDecltypeConcrete, e * 2 + 256);
      while i < Length(CtDecltypeConcrete) do begin CtDecltypeConcrete[i] := False; Inc(i); end;
    end;
    CtDecltypeConcrete[e] := True;
  end;
  Result := CtTyDecltype(e);
end;

{ a (possibly qualified, possibly template-id) type name at the cursor;
  -1 if the cursor is not one (cursor unmoved) }
{ does type t name a class template's injected class name (X with no
  argument list, the parser's CtTySpecial(X, -1)), directly or through
  pointers, references and arrays? `using type = IndexSequence;` inside
  IndexSequence<Is...> (googletest): the primary's typedef stands for
  every instance, so `IS<1, 2>::type` must be read from the instance }
function CpNamesInjected(t: Integer): Boolean;
begin
  Result := False;
  while t >= 0 do
  begin
    t := CtUnqual(t);
    case CtTKind[t] of
      ctkSpecial: begin Result := CtTList[t] < 0; Exit; end;
      ctkPtr, ctkLRef, ctkRRef, ctkArray: t := CtTSub[t];
    else
      Exit;
    end;
  end;
end;

function CpParseTypeName: Integer;
var save, sc, dep, d, args, k, c, via: Integer; name: AnsiString; typenameKw: Boolean;
begin
  Result := -1;
  save := CpP;
  typenameKw := CpAccept('typename');
  sc := CpParseQualifier(dep);
  if (sc <> -1) and CpIs('template') then CpNext;
  if not CpIsIdent then begin CpRestore(save); Exit; end;
  name := CpTok;
  if sc = -2 then
  begin
    CpNext;
    args := -1;
    if CpIs('<') then begin CpNext; args := CpParseTemplateArgs; end;
    Result := CtTyDependent(dep, name, args);
    Exit;
  end;
  CpFoundViaSpec := -1;
  if sc >= 0 then d := CpLookupIn(sc, name) else d := CpLookup(name);
  { a qualified type name: a data member of that name declared later
    does not hide the type (`enum CU::Stage until`, CU's `Stage Stage;`) }
  if sc >= 0 then d := CpPreferType(d);
  via := CpFoundViaSpec;
  { `using R<A<T>, T *, T>::R;` declares no type R in the class: R<...>
    as a type (a mem-initializer `: R<A<T>, T *, T> (d, s, n)`) is the
    template found outside it. llvm IndexedAccessorTest's
    ArrayIndexedAccessorRange (frank) }
  if (sc < 0) and (d >= 0) and (CtDKind[d] = cdkUsing) and ((CtDFlags[d] and cdfCtor) <> 0) and
     (CtDScope[d] >= 0) and (CtSParent[CtDScope[d]] >= 0) then
  begin
    k := CpLookupFrom(CtSParent[CtDScope[d]], name);
    if (k >= 0) and CpDeclIsType(k) then d := k;
  end;
  { a base's injected class name through the derived class, as the last
    name (`using BaseT = typename A::B;` with A : B<D>; llvm
    iterator_adaptor_base's `typename iterator_adaptor_base::
    iterator_facade_base`): the base specialization, as CpParseQualifier
    takes it before a `::`. The template's bare name was no type, BaseT
    was int and `using BaseT::operator++` brought nothing in (frank) }
  if (sc >= 0) and (CtSKind[sc] = cskClass) and (CtSOwner[sc] >= 0) and (CpPeek(1) <> '<') then
  begin
    if (d < 0) or (CtDKind[d] = cdkTemplate) then
    begin
      k := CpBaseNamed(CtSOwner[sc], name);
      if k >= 0 then
      begin
        CpNext;
        Result := k;
        Exit;
      end;
    end;
  end;
  { (a value argument naming the parameters too: `using HashType =
    std::array<uint8_t, HashSize>;`, llvm TrieRawHashMapTest's fixture,
    was the pattern's array, no instance's) }
  if (via >= 0) and CpDeclIsType(d) and (CtDKind[d] = cdkTypedef) and
     (CtIsDependent(CtDType[d]) or CpNamesInjected(CtDType[d]) or
      ((CtTKind[CtDType[d]] = ctkSpecial) and CpArgsMayDepend(CtTList[CtDType[d]]))) then
  begin
    { `value_type` from a base ptr_hash<loc> (or nofree<loc>, two up): the
      primary's typedef names T; the instance's names loc }
    CpNext;
    Result := CtTyDependent(via, name, -1);
    Exit;
  end;
  if (via >= 0) and (d >= 0) and ((CtDKind[d] = cdkClass) or (CtDKind[d] = cdkUnion) or (CtDKind[d] = cdkEnum)) and
     CpNestedInPattern(d) and (CpPeek(1) <> '<') then
  begin
    { `state::range` with state : list_head<decision> (gcc genrecog.cc): the
      primary's nested class names T; the instance's own nested class does
      not, and a constructor call made the other one }
    CpNext;
    Result := CtTyDependent(via, name, -1);
    Exit;
  end;
  if not CpDeclIsType(d) and (sc >= 0) and (dep >= 0) and (CtTKind[dep] = ctkSpecial) and
     not CtIsDependent(dep) and not CpArgsDependent(CtTList[dep]) then
  begin
    { the primary stands in for a concrete specialization: its dependent
      bases are concrete too (`underlying_type<E>::type` is declared in
      its base __underlying_type_impl<_Tp>) }
    Inc(CpViaSpec);
    c := CpLookupIn(sc, name);
    Dec(CpViaSpec);
    if CpDeclIsType(c) then d := c;
  end;
  if not CpDeclIsType(d) and (sc >= 0) and (dep >= 0) and (CtTKind[dep] = ctkSpecial) and
     Assigned(CpSpecScopeHook) and not CtIsDependent(dep) and not CpArgsDependent(CtTList[dep]) then
  begin
    { a concrete specialization whose member only a partial specialization
      declares (`std::underlying_type<E>::type` comes from
      __underlying_type_impl<E, true>): the instance's scope says }
    k := CpSpecScopeHook(CtTDecl[dep], CtTList[dep]);
    if k >= 0 then
    begin
      c := CpLookupIn(k, name);
      if CpDeclIsType(c) then
      begin
        CpNext;
        Result := CpTypeOfDecl(c);
        Exit;
      end;
    end;
  end;
  if not CpDeclIsType(d) then
  begin
    if typenameKw and (sc >= 0) then
    begin
      { typename A::x where A's member is not yet known: dependent }
      { (A a class template's injected class name, the member from a
        dependent base: qualified by A<its parameters>, which sema reads as
        the instance. With no qualifier type, llvm ImutAVLValueIterator's
        `typename ImutAVLValueIterator::reference operator* ()` returned
        `typename <none>::reference`) }
      if (dep < 0) and (CtSKind[sc] = cskClass) and (CtSOwner[sc] >= 0) then
      begin
        c := CtSOwner[sc];
        k := CpTemplateOf(c);
        if (k >= 0) and (CtDKind[k] = cdkTemplate) then
        begin
          if (CtDPattern[c] = k) and (CtDTArgs[c] >= 0) then dep := CtTySpecial(k, CtDTArgs[c])
          else if CtDPattern[k] = c then dep := CtTySpecial(k, -1);
        end
        { a class that is no template, nested in one: itself, which the
          instantiation maps to the instance's nested class. clang
          LazyVector's iterator, `typename iterator::reference operator* ()`
          with reference from its dependent iterator_adaptor_base, returned
          `typename <none>::reference` (SemaDeclCXX's DelegatingCycleHelper
          (*I, ...)) }
        else if (CtDKind[c] = cdkClass) or (CtDKind[c] = cdkUnion) then dep := CtTyClass(c);
      end;
      CpNext;
      Result := CtTyDependent(dep, name, -1);
      Exit;
    end;
    CpRestore(save);
    Exit;
  end;
  if (sc >= 0) and (dep >= 0) and (CtTKind[dep] = ctkSpecial) and (CtDKind[d] = cdkTypedef) and
     (CtIsDependent(CtDType[d]) or CpHasValueExpansion(CtDType[d]) or CpNamesInjected(CtDType[d]) or
      (CpNestedInPattern(d) and CpHasValueExpr(CtDType[d])) or CpNamesPatternNested(CtDType[d], 0)) then
  begin
    { `Vec<int>::iterator`: found in the primary template, its type still
      names the template's parameters; sema reads it from the instance }
    CpNext;
    Result := CtTyDependent(dep, name, -1);
    Exit;
  end;
  { a class nested in a class template, named through an alias template's
    specialization (`MJ::jv` with `using MJ = J::with_alloc_t<A>;`): the
    alias's target instance has it, which only sema knows. The alias was
    looked up as a class template below, and the primary's jv taken: its
    constructors took the pattern's StringType (nlohmann unit-allocator,
    my_json::json_value) }
  if (sc >= 0) and (dep >= 0) and (CtTKind[dep] = ctkSpecial) and CpIsAliasTemplate(CtTDecl[dep]) and
     ((CtDKind[d] = cdkClass) or (CtDKind[d] = cdkUnion) or (CtDKind[d] = cdkEnum)) and CpNestedInPattern(d) then
  begin
    CpNext;
    Result := CtTyDependent(dep, name, -1);
    Exit;
  end;
  if (sc >= 0) and (dep >= 0) and (CtTKind[dep] = ctkSpecial) and
     ((CtDKind[d] = cdkClass) or (CtDKind[d] = cdkUnion) or (CtDKind[d] = cdkEnum)) and
     Assigned(CpSpecScopeHook) and not CtIsDependent(dep) and not CpArgsDependent(CtTList[dep]) then
  begin
    { `gsi<int>::array_type`, a class nested in a class template: the
      instance's own copy, not the primary pattern's, or a member function
      of gsi<int> taking an array_type& does not take it (gcc rtl-iter.h's
      subrtx_iterator::array_type) }
    k := CpSpecScopeHook(CtTDecl[dep], CtTList[dep]);
    if (k >= 0) and (k <> sc) then
    begin
      c := CpLookupIn(k, name);
      if (c >= 0) and (CtDKind[c] = CtDKind[d]) then d := c;
    end;
  end;
  { `W<int>::r<char>`, a member alias template of a concrete
    specialization: its pattern names the class's parameters (T, Ts...),
    which the primary's copy leaves unbound; sema reads the instance's
    (libstdc++'s variant<...>::__accepted_type<T>) }
  { Also when the pattern depends on them through value arguments only
    (`rr<P2::num, P::den>`, which CtIsDependent does not see: std::chrono's
    duration::__is_harmonic over __divide<_Period2, _Period>), and for a
    member class template (`A<X>::in<Y>`): its body names them too. Both
    read 0 or "a dependent name" through the primary's copy }
  if (sc >= 0) and (dep >= 0) and (CtTKind[dep] = ctkSpecial) and not CtIsDependent(dep) and
     not CpArgsDependent(CtTList[dep]) and (CpPeek(1) = '<') and (CtDKind[d] = cdkTemplate) and
     CpNestedInPattern(d) and (CpTemplatedDecl(d) >= 0) and
     ((CtDKind[CpTemplatedDecl(d)] = cdkTypedef) or (CtDKind[CpTemplatedDecl(d)] = cdkClass) or
      (CtDKind[CpTemplatedDecl(d)] = cdkUnion)) then
  begin
    CpNext; CpNext;
    args := CpParseTemplateArgs;
    Result := CtTyDependent(dep, name, args);
    Exit;
  end;
  CpNext;
  if CpIs('<') and CpDeclIsTemplate(d) then
  begin
    CpNext;
    args := CpParseTemplateArgs;
    Result := CtTySpecial(CpTemplateOf(d), args);
    Exit;
  end;
  { a base's injected class name (`using Base = TO;` in `class C1 :
    TO<C1, short>`): that base }
  if (CpTemplateOf(d) >= 0) and (CpInjectedBase(CpTemplateOf(d)) >= 0) then
  begin
    Result := CpInjectedBase(CpTemplateOf(d));
    Exit;
  end;
  { a class template named through a using-declaration, its arguments
    deduced (clang's `using llvm::ArrayRef;`, then `ArrayRef
    (CurrentModuleReaders).slice (...)`): the template's }
  if (CtDKind[d] = cdkUsing) and (CpTemplateOf(d) >= 0) and (CtDKind[CpTemplateOf(d)] = cdkTemplate) then
    d := CpTemplateOf(d);
  if CtDKind[d] = cdkTemplate then
  begin
    { the injected class name inside its own template: X means X<params>;
      inside a partial specialization X<T*> of it, X means X<T*> }
    k := CpScope;
    while k >= 0 do
    begin
      c := CtSOwner[k];
      if (CtSKind[k] = cskClass) and (c >= 0) and (CtDPattern[c] = d) and (CtDTArgs[c] >= 0) and
         (CtDScope[c] >= 0) and (CtSKind[CtDScope[c]] = cskTemplate) then
      begin
        Result := CtTySpecial(d, CtDTArgs[c]);
        Exit;
      end;
      k := CtSParent[k];
    end;
    Result := CtTySpecial(d, -1);
    Exit;
  end;
  if ((CtDKind[d] = cdkClass) or (CtDKind[d] = cdkUnion)) and (CtDPattern[d] >= 0) and (CtDTArgs[d] >= 0) and
     (CtDScope[d] >= 0) and (CtSKind[CtDScope[d]] = cskTemplate) then
  begin
    { a partial specialization's own name (found through its constructor) }
    Result := CtTySpecial(CtDPattern[d], CtDTArgs[d]);
    Exit;
  end;
  if ((CtDKind[d] = cdkClass) or (CtDKind[d] = cdkUnion)) and (CtDScope[d] >= 0) and
     (CtSKind[CtDScope[d]] = cskTemplate) and (CtSOwner[CtDScope[d]] >= 0) and
     (CtDKind[CtSOwner[CtDScope[d]]] = cdkTemplate) and (CtDPattern[CtSOwner[CtDScope[d]]] = d) then
  begin
    { a class template's pattern by its own name (found through its
      constructor): X<params>, as the template's name gives }
    Result := CtTySpecial(CtSOwner[CtDScope[d]], -1);
    Exit;
  end;
  Result := CpTypeOfDecl(d);
end;

{ the builtin type the counted specifier words make }
procedure CpCombineBuiltins(var sp: TCpSpec);
begin
  { combine the builtin words }
  if sp.Ty >= 0 then Exit;
  if sp.nAuto > 0 then begin sp.Ty := CtTyAuto(False); Exit; end;
  if sp.nVoid > 0 then sp.Ty := CtTBuiltin[ctbVoid]
  else if sp.nBool > 0 then sp.Ty := CtTBuiltin[ctbBool]
  else if sp.nFloat > 0 then sp.Ty := CtTBuiltin[ctbFloat]
  else if sp.nDouble > 0 then
  begin
    if sp.nLong > 0 then sp.Ty := CtTBuiltin[ctbLDouble] else sp.Ty := CtTBuiltin[ctbDouble];
  end
  else if sp.nWChar > 0 then sp.Ty := CtTBuiltin[ctbWChar]
  else if sp.nChar16 > 0 then sp.Ty := CtTBuiltin[ctbChar16]
  else if sp.nChar32 > 0 then sp.Ty := CtTBuiltin[ctbChar32]
  else if sp.nChar8 > 0 then sp.Ty := CtTBuiltin[ctbChar8]
  else if sp.nChar > 0 then
  begin
    if sp.nUnsigned > 0 then sp.Ty := CtTBuiltin[ctbUChar]
    else if sp.nSigned > 0 then sp.Ty := CtTBuiltin[ctbSChar]
    else sp.Ty := CtTBuiltin[ctbChar];
  end
  else if sp.nInt128 > 0 then
  begin
    if sp.nUnsigned > 0 then sp.Ty := CtTBuiltin[ctbUInt128] else sp.Ty := CtTBuiltin[ctbInt128];
  end
  else if sp.nShort > 0 then
  begin
    if sp.nUnsigned > 0 then sp.Ty := CtTBuiltin[ctbUShort] else sp.Ty := CtTBuiltin[ctbShort];
  end
  else if sp.nLong >= 2 then
  begin
    if sp.nUnsigned > 0 then sp.Ty := CtTBuiltin[ctbULLong] else sp.Ty := CtTBuiltin[ctbLLong];
  end
  else if sp.nLong = 1 then
  begin
    if sp.nUnsigned > 0 then sp.Ty := CtTBuiltin[ctbULong] else sp.Ty := CtTBuiltin[ctbLong];
  end
  else if (sp.nInt > 0) or (sp.nSigned > 0) or (sp.nUnsigned > 0) then
  begin
    if sp.nUnsigned > 0 then sp.Ty := CtTBuiltin[ctbUInt] else sp.Ty := CtTBuiltin[ctbInt];
  end;
end;

procedure CpParseDeclSpecs(var sp: TCpSpec);
var s: AnsiString; t, save, d: Integer; tags: AnsiString;
begin
  CpSpecInit(sp);
  if CpLinkExternOnce then
  begin
    CpLinkExternOnce := False;
    sp.Store := sp.Store or cpsExtern;
  end;
  { [[no_unique_address]] skipped by the member parser before the specifiers }
  if CpLastNoUnique then begin sp.Store := sp.Store or cpsNoUnique; CpLastNoUnique := False; end;
  if CpLastAlign >= 0 then begin sp.Align := CpAlignJoin(sp.Align, CpLastAlign); CpLastAlign := -1; end;
  if CpLastWeak then begin sp.Store := sp.Store or cpsWeak; CpLastWeak := False; end;
  while True do
  begin
    tags := CpSkipAttributes;
    if CpLastNoUnique then begin sp.Store := sp.Store or cpsNoUnique; CpLastNoUnique := False; end;
    if CpLastAlign >= 0 then begin sp.Align := CpAlignJoin(sp.Align, CpLastAlign); CpLastAlign := -1; end;
    if CpLastWeak then begin sp.Store := sp.Store or cpsWeak; CpLastWeak := False; end;
    if CpLastMode <> '' then begin sp.Mode := CpLastMode; CpLastMode := ''; end;
    if CpLastVec <> 0 then begin sp.Vec := CpLastVec; CpLastVec := 0; end;
    s := CpTok;
    if CpKind <> CXK_IDENT then
    begin
      if CpIs('::') and (sp.Ty < 0) and (sp.nInt + sp.nChar + sp.nShort + sp.nLong + sp.nSigned +
         sp.nUnsigned + sp.nVoid + sp.nBool + sp.nFloat + sp.nDouble = 0) then
      begin
        { `inline ::wi::S::S(int a)` (gcc's wide-int.h): an out-of-line
          constructor, no type here }
        if CpQualifiedCtorAhead then Break;
        t := CpParseTypeName;
        if t < 0 then Break;
        sp.Ty := t; sp.Any := True;
        Continue;
      end;
      Break;
    end;
    if s = 'typedef' then sp.Store := sp.Store or cpsTypedef
    else if s = 'static' then sp.Store := sp.Store or cpsStatic
    else if s = 'extern' then
    begin
      sp.Store := sp.Store or cpsExtern;
      if CpPeekKind(1) = CXK_STR then Break;   { extern "C": the caller handles it }
    end
    else if (s = 'inline') or (s = '__inline') or (s = '__inline__') then sp.Store := sp.Store or cpsInline
    else if s = 'constexpr' then sp.Store := sp.Store or cpsConstexpr
    else if s = 'virtual' then sp.Store := sp.Store or cpsVirtual
    else if s = 'explicit' then
    begin
      sp.Store := sp.Store or cpsExplicit;
      if CpPeek(1) = '(' then begin CpNext; CpSkipGroup; sp.Any := True; Continue; end;
    end
    else if s = 'friend' then sp.Store := sp.Store or cpsFriend
    else if s = 'mutable' then sp.Store := sp.Store or cpsMutable
    else if (s = 'thread_local') or (s = '__thread') then sp.Store := sp.Store or cpsThreadLocal
    else if s = 'register' then sp.Store := sp.Store or cpsRegister
    else if (s = 'const') or (s = '__const') or (s = '__const__') then sp.Cv := sp.Cv or CtCvConst
    else if (s = 'volatile') or (s = '__volatile__') then sp.Cv := sp.Cv or CtCvVolatile
    else if (s = 'signed') or (s = '__signed__') or (s = '__signed') then Inc(sp.nSigned)
    else if s = 'unsigned' then Inc(sp.nUnsigned)
    else if s = 'short' then Inc(sp.nShort)
    else if s = 'long' then Inc(sp.nLong)
    else if s = 'int' then Inc(sp.nInt)
    else if s = 'char' then Inc(sp.nChar)
    else if (s = 'bool') or (s = '_Bool') then Inc(sp.nBool)
    else if s = 'void' then Inc(sp.nVoid)
    else if s = 'float' then Inc(sp.nFloat)
    else if s = 'double' then Inc(sp.nDouble)
    else if s = 'wchar_t' then Inc(sp.nWChar)
    else if s = 'char16_t' then Inc(sp.nChar16)
    else if s = 'char32_t' then Inc(sp.nChar32)
    else if s = 'char8_t' then Inc(sp.nChar8)
    else if (s = '__builtin_va_list') and (sp.Ty < 0) then
    begin
      { crtl's <stdarg.h>, pulled in at the first mention, declares the name
        as a typedef (__pxx_va_elem[1]); va_list is that typedef, so a
        __gnuc_va_list parameter (vprintf) must be the same type }
      d := CpLookup(s);
      if (d >= 0) and (CtDKind[d] = cdkTypedef) and (CtDType[d] >= 0) then sp.Ty := CtDType[d]
      else sp.Ty := CtTyTrait('__builtin_va_list', -1);   { sema gives it the target's va_list layout }
    end
    else if (s = '__int128') or (s = '__int128_t') then Inc(sp.nInt128)
    { gcc's predeclared unsigned name (googletest 1.15's
      PrintTo(__uint128_t v, ...)) }
    else if s = '__uint128_t' then begin Inc(sp.nInt128); Inc(sp.nUnsigned); end
    else if s = '__float128' then begin sp.Ty := CtTBuiltin[ctbFloat128]; end
    { g++ 13 and later's ISO/IEC TS 18661-3 types, keywords in C++ too:
      glibc's <bits/floatn.h> typedefs them only for an older g++, and
      with __GNUC__ 15 math.h declares sqrtf64 (_Float64) and the rest.
      Here they are the types of the same format (g++ keeps them distinct
      for overloading and mangling, DF64_; nothing in the corpus overloads
      on them) }
    else if (s = '_Float32') and (sp.Ty < 0) then sp.Ty := CtTBuiltin[ctbFloat]
    else if ((s = '_Float64') or (s = '_Float32x')) and (sp.Ty < 0) then sp.Ty := CtTBuiltin[ctbDouble]
    else if (s = '_Float64x') and (sp.Ty < 0) then sp.Ty := CtTBuiltin[ctbLDouble]
    else if (s = '_Float128') and (sp.Ty < 0) then sp.Ty := CtTBuiltin[ctbFloat128]
    else if (s = '_Complex') or (s = '__complex__') then Inc(sp.nComplex)
    else if (s = 'auto') and (sp.Ty < 0) then Inc(sp.nAuto)
    else if CpIsTypeTrait(s) and (CpPeek(1) = '(') and (sp.Ty < 0) then
    begin
      sp.Ty := CpParseTypeTrait;
      sp.Any := True;
      Continue;
    end
    else if ((s = 'decltype') or (s = '__decltype')) and (sp.Ty < 0) then
    begin
      if CpDecltypeQualAhead then sp.Ty := CpParseTypeName
      else sp.Ty := CpParseDecltype;
      if sp.Ty < 0 then CpError('expected a type');
      sp.Any := True;
      Continue;
    end
    else if ((s = '__typeof__') or (s = '__typeof') or (s = 'typeof')) and (sp.Ty < 0) then
    begin
      CpNext;
      CpExpect('(');
      sp.Ty := -1;
      if CpStartsType then
      begin
        { `__typeof__(T() + U())`: a type only if it is the whole operand }
        save := CpP;
        sp.Ty := CpParseTypeId;
        if not CpIs(')') then begin CpRestore(save); sp.Ty := -1; end;
      end;
      if sp.Ty < 0 then
      begin
        save := CpParseExpr;
        CtMarkTypeof(save);
        sp.Ty := CtTyDecltype(save);
      end;
      CpExpect(')');
      sp.Any := True;
      Continue;
    end
    else if ((s = 'class') or (s = 'struct') or (s = 'union')) and (sp.Ty < 0) then
    begin
      sp.Ty := CpParseClassSpec(sp);
      sp.Any := True;
      Continue;
    end
    else if (s = 'enum') and (sp.Ty < 0) then
    begin
      sp.Ty := CpParseEnumSpec(sp);
      sp.Any := True;
      Continue;
    end
    else
    begin
      { a type name, if nothing has named the type yet }
      if (sp.Ty >= 0) or (sp.nAuto > 0) or (sp.nInt + sp.nChar + sp.nShort + sp.nLong + sp.nSigned +
         sp.nUnsigned + sp.nVoid + sp.nBool + sp.nFloat + sp.nDouble + sp.nWChar + sp.nChar16 +
         sp.nChar32 + sp.nChar8 + sp.nInt128 > 0) then
        Break;
      { a constructor `C(` inside class C, or `C::C(` outside, is not a type use }
      if (CpEnclosingClass(CpScope) >= 0) and (s = CtDName[CpEnclosingClass(CpScope)]) and
         (CpPeek(1) = '(') then
        Break;
      { `X<T>::X(` / `N::X::X(`: an out-of-line constructor, no type here }
      if (sp.Ty < 0) and CpQualifiedCtorAhead then Break;
      if (sp.Ty < 0) and CpQualifiedOperatorAhead then Break;
      if (CpPeek(1) = '::') and (CpPeek(2) = s) and (CpPeek(3) = '(') then Break;
      if (CpPeek(1) = '::') and (CpPeek(2) = '~') then Break;
      d := CpP;
      t := CpParseTypeName;
      if t < 0 then Break;
      sp.Ty := t;
      sp.Any := True;
      Continue;
    end;
    sp.Any := True;
    CpNext;
  end;
  CpCombineBuiltins(sp);
  { `__complex__ double`: a gcc complex type (sema gives it its layout) }
  if sp.nComplex > 0 then
  begin
    if sp.Ty < 0 then sp.Ty := CtTBuiltin[ctbDouble];
    sp.Ty := CtTyTrait('_Complex', CtListFrom([sp.Ty], 1));
  end;
  { __attribute__ ((vector_size (16))) int, among the specifiers }
  if (sp.Vec <> 0) and (sp.Ty >= 0) then
  begin
    CpLastVec := sp.Vec; sp.Vec := 0;
    sp.Ty := CpApplyVec(sp.Ty);
  end;
end;

{ ---------------------------------------------------------------- declarators }

{ cv-qualifiers after a `*` or a member function's parameter list }
function CpParseCv: Integer;
begin
  Result := 0;
  while True do
  begin
    CpSkipAttributes;
    if CpIs('const') or CpIs('__const') then begin Result := Result or CtCvConst; CpNext; end
    else if CpIs('volatile') or CpIs('__volatile__') then begin Result := Result or CtCvVolatile; CpNext; end
    else if CpIs('__restrict') or CpIs('__restrict__') or CpIs('restrict') then CpNext
    else Break;
  end;
end;

procedure CpDeclarator(base: Integer; var nm: TCpName; var ty: Integer; abstractOk: Boolean); forward;

{ a parameter list `( ... )` already past `(`; returns the parameter type
  list, sets variadic, and leaves the parameter scope in CpLastParams }
function CpParseParams(var variadic: Boolean): Integer;
var items: array of Integer; n, d, pt, ps, save: Integer; sp: TCpSpec; nm: TCpName; dflt: Integer;
begin
  variadic := False;
  n := 0;
  SetLength(items, 8);
  if CpParamParent >= 0 then ps := CtScope(cskFunc, CpParamParent, -1)
  else ps := CtScope(cskFunc, CpScope, -1);
  save := CpScope;
  CpScope := ps;
  if CpIs('void') and (CpPeek(1) = ')') then CpNext;
  while not CpIs(')') do
  begin
    if CpIs('...') then begin CpNext; variadic := True; Break; end;
    CpParseDeclSpecs(sp);
    if sp.Ty < 0 then CpError('expected a parameter type');
    pt := CtTyCv(sp.Ty, sp.Cv);
    CpDeclarator(pt, nm, pt, True);
    { adjustments: array -> pointer, function -> pointer }
    if CtTKind[pt] = ctkArray then pt := CtTyPtr(CtTSub[pt])
    else if CtTKind[pt] = ctkFunc then pt := CtTyPtr(pt);
    d := CtDecl(cdkParam, ps, nm.Ident, nm.Tok);
    CtDType[d] := pt;
    CtDIndex[d] := n;
    dflt := -1;
    if CpAccept('=') then dflt := CpParseAssignExpr;
    CtDBody[d] := dflt;
    if n >= Length(items) then SetLength(items, n * 2);
    items[n] := pt;
    Inc(n);
    if CpIs('...') then begin CpNext; variadic := True; Break; end;   { `int, ...` and `int...` }
    if not CpAccept(',') then Break;
  end;
  CpExpect(')');
  CpScope := save;
  CpLastParams := ps;
  Result := CtListFrom(items, n);
end;

{ type specifiers only (the head of a functional cast) }
function CpParseSimpleType: Integer;
var sp: TCpSpec;
begin
  CpParseDeclSpecs(sp);
  if sp.Ty < 0 then CpError('expected a type');
  Result := CtTyCv(sp.Ty, sp.Cv);
end;

{ a conversion-type-id (`operator T*()`): specifiers and ptr-operators only;
  the parentheses after it belong to the function }
function CpParseConvTypeId: Integer;
var sp: TCpSpec; t: Integer;
begin
  CpParseDeclSpecs(sp);
  if sp.Ty < 0 then CpError('expected a conversion type');
  t := CtTyCv(sp.Ty, sp.Cv);
  while True do
  begin
    if CpIs('*') then begin CpNext; t := CtTyCv(CtTyPtr(t), CpParseCv); end
    { `T & __restrict`: libstdc++'s cxxabi.h, __upcast_result& __restrict }
    else if CpIs('&') then begin CpNext; CpParseCv; t := CtTyLRef(t); end
    else if CpIs('&&') then begin CpNext; CpParseCv; t := CtTyRRef(t); end
    else Break;
  end;
  Result := t;
end;

{ the declarator's name: an id, a qualified id, operator X, ~C, or nothing }
procedure CpParseDeclName(var nm: TCpName);
var sc, dep, d: Integer; s: AnsiString; saveQ: Boolean;
begin
  nm.Ident := ''; nm.Scope := -1; nm.Tok := CpP; nm.IsOp := False; nm.IsDtor := False;
  nm.IsConv := False; nm.ConvTy := -1; nm.SpecOf := -1; nm.SpecArgs := -1;
  sc := -1;
  if CpIs('::') or (CpIsIdent and (CpPeek(1) = '::')) or
     (CpIsIdent and (CpPeek(1) = '<') and CpDeclIsTemplate(CpLookup(CpTok))) then
  begin
    saveQ := CpDeclQual;
    CpDeclQual := True;
    sc := CpParseQualifier(dep);
    CpDeclQual := saveQ;
    if sc = -2 then CpError('a declarator may not be qualified by a dependent name');
  end;
  nm.Scope := sc;
  nm.Tok := CpP;
  if CpIs('~') then
  begin
    CpNext;
    nm.IsDtor := True;
    nm.Ident := '~' + CpTok;
    CpNext;
    if CpIs('<') then begin CpNext; CpParseTemplateArgs; end;
    Exit;
  end;
  if CpIs('operator') then
  begin
    CpNext;
    nm.IsOp := True;
    s := CpTok;
    if (s = '(') and (CpPeek(1) = ')') then begin CpNext; CpNext; nm.Ident := 'operator()'; Exit; end;
    if (s = '[') and (CpPeek(1) = ']') then begin CpNext; CpNext; nm.Ident := 'operator[]'; Exit; end;
    if (s = 'new') or (s = 'delete') then
    begin
      CpNext;
      if CpIs('[') then begin CpNext; CpExpect(']'); s := s + '[]'; end;
      nm.Ident := 'operator ' + s;
      Exit;
    end;
    if (s = '"') or ((CpKind = CXK_STR) and (CxTokS[CpP] = '""')) then
    begin
      CpNext;
      nm.Ident := 'operator""' + CpTok;
      CpNext;
      Exit;
    end;
    { `::` is no operator: `operator ::testing::Matcher<T> ()` converts
      to a globally qualified type (gmock-matchers.h) }
    if (CpKind = CXK_PUNCT) and (s <> '::') then
    begin
      CpNext;
      { `>>` came as one token already; `>` followed by `>=`? keep simple }
      nm.Ident := 'operator' + s;
      Exit;
    end;
    { conversion function: operator T }
    nm.IsConv := True;
    nm.ConvTy := CpParseConvTypeId;
    nm.Ident := 'operator ' + CtTypeStr(nm.ConvTy);
    Exit;
  end;
  if CpIsIdent then
  begin
    nm.Ident := CpTok;
    CpNext;
    { a template-id declarator: an explicit or partial specialization
      (`f<int>(...)`, `v<T*> = ...`) }
    if CpIs('<') then
    begin
      if sc >= 0 then d := CpLookupIn(sc, nm.Ident) else d := CpLookup(nm.Ident);
      d := CpTemplateOf(d);
      if d >= 0 then
      begin
        CpNext;
        nm.SpecOf := d;
        nm.SpecArgs := CpParseTemplateArgs;
      end;
    end;
  end;
end;

{ after a function declarator's `)`: cv, ref-qualifier, noexcept, attributes,
  trailing return type, `= 0` is the caller's }
var CpLastNxNode: Integer = -1;   { CpParseFuncTail: a noexcept (N) of a value template parameter N, its node }
    CpLastNxTok: Integer = -1;    { and the token of any noexcept (expr)'s `(` }

procedure CpParseFuncTail(var cv, refq, flags: Integer; var trailing: Integer);
var saveSc, nxd, nxTok: Integer;
begin
  nxTok := -1;
  cv := CpParseCv;
  refq := 0;
  if CpIs('&') then begin CpNext; refq := 1; end
  else if CpIs('&&') then begin CpNext; refq := 2; end;
  CpSkipAttributes;
  CpLastNxNode := -1;
  if CpIs('noexcept') then
  begin
    CpNext;
    if not CpIs('(') then flags := flags or ctfNoexcept
    else
    begin
      { noexcept(true) / noexcept(false); another expression: sema's }
      if (CpPeek(1) = 'true') and (CpPeek(2) = ')') then flags := flags or ctfNoexcept
      else if not ((CpPeek(1) = 'false') and (CpPeek(2) = ')')) then begin flags := flags or ctfNoexceptExpr; nxTok := CpP; end;
      CpLastNxNode := -1;
      if (CpPeek(2) = ')') and (CxTokKind[CpP + 1] = CXK_IDENT) then
      begin
        nxd := CpLookup(CpPeek(1));
        if (nxd >= 0) and (CtDKind[nxd] = cdkTValueParm) then
        begin
          CpLastNxNode := CtNode(cnkName, CpP + 1);
          CtNStr[CpLastNxNode] := CpPeek(1);
          CtNDecl[CpLastNxNode] := nxd;
          CtNQual[CpLastNxNode] := -1;
        end;
      end;
      CpSkipGroup;
    end;
  end
  else if CpIs('throw') then
  begin
    { throw() is noexcept(true) in C++17; a dynamic throw(T) list is ignored }
    CpNext;
    if CpPeek(1) = ')' then flags := flags or ctfNoexcept;
    CpSkipGroup;
  end;
  CpSkipAttributes;
  trailing := -1;
  if CpIs('->') then
  begin
    CpNext;
    { the parameters are in scope (`-> decltype(node->m_children[index])`,
      gcc's splay-tree-utils.h) }
    saveSc := CpScope;
    if CpLastParams >= 0 then CpScope := CpLastParams;
    trailing := CpParseTypeId;
    CpScope := saveSc;
  end;
  CpLastNxTok := nxTok;
end;

{ is the `(` at the cursor the start of a nested declarator (not a parameter
  list)? Only asked before any name was seen. }
{ `( Q::name` after a type: a nested declarator when a pointer to member
  follows the qualifier (`R (C::*pm)`), or when the name is dependent;
  parameters when it names a type (`void (ns::S const &)`,
  `C (ns::S, ns::S)`: cmake's function-type template arguments read
  `ns::S` as a declarator's name and wanted `)`). Only past a first name
  that is a namespace or a type: the qualifier is parsed ahead }
function CpParenQualIsNested: Boolean;
var save, sc, dep, d: Integer;
begin
  Result := True;
  save := CpP;
  CpNext;
  if CpIsIdent then begin
    d := CpLookup(CpTok);
    if (d < 0) or not ((CtDKind[d] = cdkNamespace) or CpDeclIsType(d)) then begin CpRestore(save); Exit; end;
  end;
  sc := CpParseQualifier(dep);
  if (sc >= 0) and CpIsIdent and not CpIs('*') and CpDeclIsType(CpLookupIn(sc, CpTok)) then Result := False;
  CpRestore(save);
end;

function CpParenIsNested(abstractOk: Boolean): Boolean;
var s: AnsiString; k, dep: Integer;
begin
  s := CpPeek(1);
  if (s = '*') or (s = '&') or (s = '&&') or (s = '^') then begin Result := True; Exit; end;
  { (decltype (l)::*): a pointer to a member of that class }
  if (s = 'decltype') and (CpPeek(2) = '(') then
  begin
    k := CpP + 2; dep := 0;
    while k < CxTokN do
    begin
      if CxTokS[k] = '(' then Inc(dep)
      else if CxTokS[k] = ')' then begin Dec(dep); if dep = 0 then Break; end;
      Inc(k);
    end;
    if (k + 2 < CxTokN) and (CxTokS[k + 1] = '::') and (CxTokS[k + 2] = '*') then
    begin
      Result := True;
      Exit;
    end;
  end;
  if (s = '::') then begin Result := CpParenQualIsNested; Exit; end;
  if (s = ')') then begin Result := False; Exit; end;
  if (s = '[') and (CpPeek(2) = '[') then begin Result := False; Exit; end;
  if (s = '(') then begin Result := True; Exit; end;
  if (CpPeekKind(1) = CXK_IDENT) then
  begin
    if (CpPeek(2) = '::') then begin Result := CpParenQualIsNested; Exit; end;   { (C::*pm) }
    { a type name starts a parameter list; anything else is a name }
    CpNext;
    Result := not CpStartsType;
    Dec(CpP);
    CpSkipMarks;
    Exit;
  end;
  Result := not abstractOk;
end;

{ `(` after a declarator name: parameters, or (`int x(5)`) an initializer?
  Parameters when empty, variadic, or starting with a type. }
{ qual: the declarator's qualifying scope (`C::f(` -- names in the
  parentheses are looked up in C first), or -1 }
{ the tokens from here, `A::B<...>::c`, name a value (a variable,
  enumerator or function) found through classes, namespaces and class
  templates' patterns; the position is kept }
function CpQualifiedNamesValue: Boolean;
var save, cur, a: Integer;
begin
  Result := False;
  save := CpP;
  cur := CpLookup(CpTok);
  while (cur >= 0) and CpIsIdent do
  begin
    CpNext;
    if CpIs('<') and (CtDKind[cur] = cdkTemplate) then
    begin
      a := 0;
      repeat
        if CpIs('<') then Inc(a)
        else if CpIs('>') then Dec(a)
        else if CpIs('>>') then Dec(a, 2);
        CpNext;
      until (a <= 0) or (CpKind = CXK_EOF) or CpIs(';');
      if a < 0 then Break;
      cur := CtDPattern[cur];
      if cur < 0 then Break;
    end;
    if not CpIs('::') then
    begin
      Result := (CtDKind[cur] = cdkVar) or (CtDKind[cur] = cdkEnumerator) or (CtDKind[cur] = cdkFunc);
      Break;
    end;
    if not ((CtDKind[cur] = cdkClass) or (CtDKind[cur] = cdkUnion) or (CtDKind[cur] = cdkEnum) or
            (CtDKind[cur] = cdkNamespace)) or (CtDInner[cur] < 0) then Break;
    CpNext;
    if not CpIsIdent then Break;
    cur := CtLookupHere(CtDInner[cur], CpTok);
  end;
  CpRestore(save);
end;

function CpParenStartsParams(qual: Integer): Boolean;
var save, saveScope, k, ang, d, sq: Integer; sp: TCpSpec; atStart, prevIdent, seenEq, afterCall: Boolean;
begin
  save := CpP;
  saveScope := CpScope;
  if qual >= 0 then CpScope := CtScope(cskBlock, qual, -1);
  CpNext;
  CpSkipAttributes;
  Result := CpIs(')') or CpIs('...') or CpStartsType;
  if Result and not CpIs(')') and not CpIs('...') then
  begin
    { `Box<int>(7)` starts with a type but is an expression: after a
      parameter's type comes a declarator, never `( literal` }
    CpParseDeclSpecs(sp);
    if CpIs('(') and ((CpPeekKind(1) = CXK_NUM) or (CpPeekKind(1) = CXK_STR) or (CpPeekKind(1) = CXK_CHR) or
                      (CpPeek(1) = 'true') or (CpPeek(1) = 'false') or (CpPeek(1) = 'nullptr') or
                      (CpPeek(1) = 'this')) then
      Result := False;   { `ps p (ps::metadata (true, true), n)`: a temporary (lto-partition.cc) }
    if CpIs('{') then Result := False;   { `T{...}`: a braced temporary }
    { `T x (U (a, b), c)` / `T x (U (a.f ()))`: a parenthesized declarator
      holds no top-level comma, member access or binary operator, so U
      (...) is a functional cast and the parentheses an initializer (gcc
      constraint-manager.cc range r (bound (c, op == LE), ...), access-
      diagram.cc table t (table::size_t (btm.f (), n)), gimple-match-
      exports.cc cond_op (gimple_match_cond (res_op->ops[0], ...))) }
    if Result and CpIs('(') then
    begin
      k := 0;
      repeat
        if CpIs('(') or CpIs('[') then Inc(k)
        else if CpIs(')') or CpIs(']') then Dec(k)
        else if (k = 1) and (CpIs(',') or CpIs('.') or CpIs('->') or CpIs('==') or CpIs('!=') or
                CpIs('<=') or CpIs('>=') or CpIs('+') or CpIs('-') or CpIs('/') or CpIs('%') or
                CpIs('?') or CpIs('||') or CpIs('&&') or CpIs('|') or CpIs('^') or CpIs('<<') or
                CpIs('>>') or (CpKind = CXK_NUM) or (CpKind = CXK_STR) or
                { an expression keyword: clang DeclBase.cpp's `RecordDecl::
                  field_iterator FI (DeclContext::decl_iterator (const_cast<
                  FieldDecl *> (FD)))` }
                CpIs('const_cast') or CpIs('static_cast') or CpIs('reinterpret_cast') or
                CpIs('dynamic_cast') or CpIs('sizeof') or CpIs('typeid') or CpIs('new') or
                CpIs('alignof')) then
        begin
          Result := False;
          Break;
        end;
        CpNext;
      until (k = 0) or (CpKind = CXK_EOF);
    end;
  end;
  { an element of the list that starts with a literal is no parameter:
    `sp<int> s (tag<char> (), 5)` (the group after tag<char> is empty).
    Nor one that is a braced-init-list ([dcl.ambig.res]: no
    parameter-declaration starts with an opening brace): jsoncpp's
    String doc (std::istreambuf_iterator<char> (is), empty braces) }
  if Result then
  begin
    CpRestore(save);
    CpNext;
    k := 1;
    ang := 0;
    atStart := True;
    prevIdent := False;
    afterCall := False;
    sq := 0;
    seenEq := False;
    { template argument lists (`<` right after a name) are skipped: a
      parameter `const X<V, false> &` holds a literal after a comma }
    while (k > 0) and (CpKind <> CXK_EOF) do
    begin
      { a literal inside an element's own parentheses, before any default
        argument and outside an array bound, is an argument, never a
        declarator: llvm's `static cl::opt<std::string> StartAfterOpt
        (StringRef (StartAfterOptName), cl::desc ("..."), ...)`
        (TargetPassConfig.cpp), the first element alone a parameter }
      if (k >= 2) and (ang = 0) and (sq = 0) and not seenEq and
         ((CpKind = CXK_NUM) or (CpKind = CXK_STR) or (CpKind = CXK_CHR)) then
      begin
        Result := False;
        Break;
      end;
      if atStart and (k = 1) and (ang = 0) and ((CpKind = CXK_NUM) or (CpKind = CXK_STR) or (CpKind = CXK_CHR) or
         CpIs('true') or CpIs('false') or CpIs('nullptr') or CpIs('this') or CpIs('{')) then
      begin
        Result := False;
        Break;
      end;
      { ...nor one that starts with a name lookup finds as a value: a
        parameter starts with its type. cmake cmQtAutoGenInitializer.cxx's
        `std::pair<IntegerVersion, unsigned> res (IntegerVersion (),
        toUInt (...))`, toUInt a lambda: "expected a parameter type" }
      if atStart and (k = 1) and (ang = 0) and CpIsIdent and (CpPeek(1) <> '::') then
      begin
        d := CpLookup(CpTok);
        if (d >= 0) and ((CtDKind[d] = cdkVar) or (CtDKind[d] = cdkParam) or
                         (CtDKind[d] = cdkEnumerator) or (CtDKind[d] = cdkFunc)) then
        begin
          Result := False;
          Break;
        end;
      end;
      { ...nor a later one naming a qualified value: llvm-jitlink's
        `ExecutorSymbolDef AbsDef (ExecutorAddr (Addr),
        JITSymbolFlags::Exported)`, VPlanTest's `FromIterator (It<B *>
        (R1), It<B *>::end (R1))` }
      if atStart and (k = 1) and (ang = 0) and CpIsIdent and
         ((CpPeek(1) = '::') or (CpPeek(1) = '<')) and CpQualifiedNamesValue then
      begin
        Result := False;
        Break;
      end;
      { ...nor a nested `name (v)` whose first argument lookup finds as a
        value: no parameter list starts with one. llvm
        ExecutionEngineBindings' `EngineBuilder builder (std::unique_ptr<
        Module> (unwrap (M)))`, M a parameter, was a function declaration }
      if afterCall and (k >= 3) and (ang = 0) and CpIsIdent and (CpPeek(1) <> '::') and (CpPeek(1) <> '<') then
      begin
        d := CpLookup(CpTok);
        if (d >= 0) and ((CtDKind[d] = cdkVar) or (CtDKind[d] = cdkParam) or (CtDKind[d] = cdkEnumerator)) then
        begin
          Result := False;
          Break;
        end;
      end;
      { ...nor one holding a binary operator no declarator has, outside a
        default argument, an array bound or template arguments: llvm
        lli's `ExitOnError ExitOnErr (std::string (*argv) + ": ...")`
        was a function taking std::string *argv }
      if (k = 1) and (ang = 0) and (sq = 0) and not seenEq and not atStart and
         (CpIs('+') or CpIs('-') or CpIs('/') or CpIs('%') or CpIs('|') or CpIs('^') or
          CpIs('?') or CpIs('==') or CpIs('!=') or CpIs('||') or CpIs('<<') or CpIs('.')) then
      begin
        Result := False;
        Break;
      end;
      afterCall := CpIs('(') and prevIdent;
      atStart := False;
      if CpIs('[') then Inc(sq)
      else if CpIs(']') and (sq > 0) then Dec(sq);
      if CpIs('=') and (ang = 0) then seenEq := True;
      if CpIs('(') or CpIs('[') or CpIs('{') then Inc(k)
      else if CpIs(')') or CpIs(']') or CpIs('}') then Dec(k)
      else if CpIs('<') and prevIdent then Inc(ang)
      else if CpIs('>') and (ang > 0) then Dec(ang)
      else if CpIs('>>') and (ang > 0) then begin Dec(ang); if ang > 0 then Dec(ang); end
      else if (k = 1) and (ang = 0) and CpIs(',') then begin atStart := True; seenEq := False; end;
      prevIdent := CpIsIdent;
      CpNext;
    end;
  end;
  CpScope := saveScope;
  { a friend `N::f(T)`: T may be the declaration's own template parameter }
  if not Result and (qual >= 0) then Result := CpStartsType;
  CpRestore(save);
end;

{ the declarator proper. `base` is the type from the specifiers; on return
  `ty` is the declared type and `nm` the name. }
{ a function type's parameter types without their top-level cv ([dcl.fct]/5:
  `f (const S)` and `f (S)` are one function; gcc prime-paths declares
  trie::insert (const array_slice<const int>) and defines it without the
  const, which made two overloads and an ambiguous call) }
function CpParamTypesNoTopCv(l: Integer): Integer;
var i, t: Integer; changed: Boolean;
begin
  Result := l;
  if l < 0 then Exit;
  changed := False;
  for i := 0 to CtListLen(l) - 1 do begin
    t := CtListAt(l, i);
    if (t >= 0) and (CtTCv[t] <> 0) and (CtTKind[t] <> ctkArray) and (CtTKind[t] <> ctkPack) then changed := True;
  end;
  if not changed then Exit;
  Result := CtList(CtListLen(l));
  for i := 0 to CtListLen(l) - 1 do begin
    t := CtListAt(l, i);
    if (t >= 0) and (CtTCv[t] <> 0) and (CtTKind[t] <> ctkArray) and (CtTKind[t] <> ctkPack) then t := CtUnqual(t);
    CtListSet(Result, i, t);
  end;
end;

procedure CpSetBoundScope(e: Integer);
var i: Integer;
begin
  if e >= Length(CpBoundScope) then
  begin
    i := Length(CpBoundScope);
    SetLength(CpBoundScope, e * 2 + 256);
    while i < Length(CpBoundScope) do begin CpBoundScope[i] := -1; Inc(i); end;
  end;
  CpBoundScope[e] := CpScope;
end;

{ the class of a pointer-to-member declarator `C::*` whose qualifier is
  class scope sc. A class template's own name there is its injected class
  name, C<its parameters>, which instantiation maps to the instance (a
  partial specialization's, its own arguments). The pattern class stayed in
  the instance's parameter type: llvm IntervalMap's `visitNodes (void
  (IntervalMap::*f) (NodeRef, unsigned))` took no `&IntervalMap::deleteNode`
  of the instance, 10 CodeGen units "no viable function for visitNodes" }
function CpMemPtrClass(sc: Integer): Integer;
var c, k: Integer;
begin
  c := CtSOwner[sc];
  Result := CpTypeOfDecl(c);
  if (CtSKind[sc] <> cskClass) or (CtDKind[c] = cdkTypedef) then Exit;
  k := CpTemplateOf(c);
  if (k < 0) or (CtDKind[k] <> cdkTemplate) then Exit;
  { an explicit specialization (arguments that depend on nothing) is a
    class like any other: no instantiation maps it }
  if (CtDPattern[c] = k) and (CtDTArgs[c] >= 0) then begin
    if CtIsDependent(CtTySpecial(k, CtDTArgs[c])) then Result := CtTySpecial(k, CtDTArgs[c]);
  end else if CtDPattern[k] = c then Result := CtTySpecial(k, -1);
end;

procedure CpDeclarator(base: Integer; var nm: TCpName; var ty: Integer; abstractOk: Boolean);
var ops: array of Integer;     { prefix ops: 1 ptr, 2 lref, 3 rref, 4 memptr; cv/class in opsArg }
    opsArg, opsCls: array of Integer;
    nOps, i, nestedAt, sufAt, endAt, cv, refq, flags, trailing, params, cls, dep, sc, saveParams,
      saveScope, saveAlt: Integer;
    variadic: Boolean;
    bound: Int64;
    sufKind: array of Integer;   { 1 array, 2 function }
    sufA, sufB, sufC, sufD, sufE, sufF: array of Integer;
    nSuf: Integer;
    e: Integer;
    isPackDecl: Boolean;
begin
  isPackDecl := False;
  nm.Ident := ''; nm.Scope := -1; nm.Tok := CpP; nm.IsOp := False; nm.IsDtor := False;
  nm.IsConv := False; nm.ConvTy := -1; nm.SpecOf := -1; nm.SpecArgs := -1;
  nOps := 0;
  SetLength(ops, 4); SetLength(opsArg, 4); SetLength(opsCls, 4);
  CpSkipAttributes;
  { prefix: * & && C::* with cv }
  while True do
  begin
    if nOps >= Length(ops) then
    begin
      SetLength(ops, nOps * 2); SetLength(opsArg, nOps * 2); SetLength(opsCls, nOps * 2);
    end;
    if CpIs('*') then
    begin
      CpNext;
      ops[nOps] := 1; opsArg[nOps] := CpParseCv; Inc(nOps);
    end
    { a reference takes no cv, but `& __restrict` is GNU (cxxabi.h's
      __do_upcast (..., __upcast_result& __restrict __result)) }
    else if CpIs('&') then begin CpNext; CpParseCv; ops[nOps] := 2; Inc(nOps); end
    else if CpIs('&&') then begin CpNext; CpParseCv; ops[nOps] := 3; Inc(nOps); end
    else if (CpIsIdent or CpIs('::') or
             { decltype (l)::* (a lambda's call operator's pointer type) }
             (CpIs('decltype') and (CpPeek(1) = '('))) then
    begin
      { C::* ? }
      i := CpP;
      sc := CpParseQualifier(dep);
      if CpIs('*') and (i <> CpP) then
      begin
        CpNext;
        cls := -1;
        if (sc >= 0) and (CtSOwner[sc] >= 0) then cls := CpMemPtrClass(sc)
        else if sc = -2 then cls := dep;
        ops[nOps] := 4; opsCls[nOps] := cls; opsArg[nOps] := CpParseCv; Inc(nOps);
      end
      else
      begin
        CpRestore(i);
        Break;
      end;
    end
    else
      Break;
  end;
  { the direct declarator: ( nested ) or a name or nothing }
  nestedAt := -1;
  if CpIs('(') and CpParenIsNested(abstractOk) then
  begin
    nestedAt := CpP;
    CpSkipGroup;
  end
  else if CpIs('...') then
  begin
    CpNext;            { a parameter pack declarator: `Ts... args` }
    nm.Tok := CpP;
    if CpIsIdent then CpParseDeclName(nm);
    nm.Ident := nm.Ident;
    isPackDecl := True;   { the whole declared type is the pattern: Ts&&... is (Ts&&)... }
  end
  else if CpIs('[') and (base >= 0) and (CtTKind[CtUnqual(base)] = ctkAuto) then
  begin
    { a structured binding `auto& [a, b]`: named `[a,b]` (sema splits it) }
    CpNext;
    nm.Tok := CpP;
    nm.Ident := '[';
    while not CpIs(']') do
    begin
      if not CpIsIdent then CpError('expected a binding name');
      nm.Ident := nm.Ident + CpTok;
      CpNext;
      if CpAccept(',') then nm.Ident := nm.Ident + ',';
    end;
    CpNext;
    nm.Ident := nm.Ident + ']';
  end
  else if CpIsIdent or CpIs('::') or CpIs('~') or CpIs('operator') then
    CpParseDeclName(nm)
  else if CpIs(':') and (CpScope >= 0) and (CtSKind[CpScope] = cskClass) then
  begin
    { an unnamed bit-field `int :32;` (glibc's struct timex): padding,
      not a member. A name of its own; flagged where its width is read. }
    nm.Tok := CpP;
    nm.Ident := 'cxpad' + CtIntS(CpP);
  end
  else if not abstractOk then
    CpError('expected a declarator');
  CpSkipAttributes;
  { suffixes: [n] and (params) }
  nSuf := 0;
  SetLength(sufKind, 4); SetLength(sufA, 4); SetLength(sufB, 4); SetLength(sufC, 4);
  SetLength(sufD, 4); SetLength(sufE, 4); SetLength(sufF, 4);
  saveParams := -1;
  while True do
  begin
    if nSuf >= Length(sufKind) then
    begin
      SetLength(sufKind, nSuf * 2); SetLength(sufA, nSuf * 2); SetLength(sufB, nSuf * 2);
      SetLength(sufC, nSuf * 2); SetLength(sufD, nSuf * 2); SetLength(sufE, nSuf * 2); SetLength(sufF, nSuf * 2);
    end;
    if CpIs('[') and (CpPeek(1) <> '[') then
    begin
      CpNext;
      bound := -1;
      e := -1;
      if not CpIs(']') then
      begin
        e := CpParseExpr;
        { where its name is looked up: the bound may be folded outside
          the class it is written in (CxsName) }
        if (e >= 0) and (CtNKind[e] = cnkName) then CpSetBoundScope(e);
        if CtNKind[e] = cnkIntLit then bound := CtNIVal[e]
        else bound := -2 - e;   { not folded yet: sema folds node (-2 - bound) }
      end;
      CpExpect(']');
      sufKind[nSuf] := 1; sufA[nSuf] := Integer(bound); Inc(nSuf);
      CpSkipAttributes;
    end
    else if CpIs('(') and (abstractOk or (nm.Ident = '') or CpParenStartsParams(nm.Scope)) then
    begin
      CpNext;
      if nm.Scope >= 0 then CpParamParent := nm.Scope else CpParamParent := -1;
      saveScope := CpScope;
      saveAlt := CpAltScope;
      if nm.Scope >= 0 then
      begin
        { qualified: the rest of the declarator is in the class's scope }
        CpAltScope := saveScope;
        CpScope := CtScope(cskBlock, nm.Scope, -1);
        CpSetAlt(CpScope, saveScope);
      end;
      params := CpParseParams(variadic);
      CpParamParent := -1;
      if saveParams < 0 then saveParams := CpLastParams;
      flags := 0;
      if variadic then flags := ctfVariadic;
      CpParseFuncTail(cv, refq, flags, trailing);
      CpScope := saveScope;
      CpAltScope := saveAlt;
      sufKind[nSuf] := 2; sufA[nSuf] := params; sufB[nSuf] := flags; sufC[nSuf] := cv;
      sufD[nSuf] := refq; sufE[nSuf] := trailing; sufF[nSuf] := CpLastNxNode;
      Inc(nSuf);
    end
    else
      Break;
  end;
  sufAt := CpP;
  { apply: prefix ops left to right, then suffixes right to left }
  ty := base;
  for i := 0 to nOps - 1 do
    case ops[i] of
      1: ty := CtTyCv(CtTyPtr(ty), opsArg[i]);
      2: ty := CtTyLRef(ty);
      3: ty := CtTyRRef(ty);
      4: ty := CtTyCv(CtTyMemPtr(ty, opsCls[i]), opsArg[i]);
    end;
  for i := nSuf - 1 downto 0 do
    if sufKind[i] = 1 then ty := CtTyArray(ty, sufA[i])
    else
    begin
      if sufE[i] >= 0 then ty := sufE[i];   { trailing return type replaces `auto` }
      ty := CtTyFuncNx(ty, CpParamTypesNoTopCv(sufA[i]), sufB[i], sufC[i], sufD[i], sufF[i]);
    end;
  if isPackDecl then ty := CtTyPack(ty);
  if saveParams >= 0 then CpLastParams := saveParams;
  { the nested declarator, with the built type as its base }
  if nestedAt >= 0 then
  begin
    endAt := sufAt;
    CpP := nestedAt + 1;
    saveParams := CpLastParams;
    CpDeclarator(ty, nm, ty, abstractOk);
    CpExpect(')');
    { the innermost function's parameters are the declared function's when
      the nested declarator itself was a function (rare); else keep ours }
    if CpLastParams < 0 then CpLastParams := saveParams;
    CpP := endAt;
  end;
end;

function CpParseTypeId: Integer;
var sp: TCpSpec; nm: TCpName; t: Integer;
begin
  CpParseDeclSpecs(sp);
  if sp.Ty < 0 then CpError('expected a type');
  CpLastMode := sp.Mode;
  t := CtTyCv(CpApplyMode(sp.Ty), sp.Cv);
  CpDeclarator(t, nm, t, True);
  Result := t;
end;
