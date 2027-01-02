{ ===== pasparser_name.inc — Pascal frontend: names, qualifiers, set consts ===

  Carved out of pasparser_*.inc, byte-for-byte, by
  refactor-a-carve-out-plexer-pparser-so-p-owns-its-own-files.

  Owned by Track P (Pascal frontend). Included from compiler.pas at exactly the
  point it used to occupy, so include ORDER is unchanged — that is what makes
  the carve-out provable by the self-host fixedpoint rather than by reading it.

  Contents: deciding what a NAME is before anything is parsed — which tokens may
  serve as a member/method/declaration name (Read and Write are intrinsics, not
  reserved words), unit qualification and dotted `uses` names, `System.`
  qualifiers, enum type lookup, and the set-literal constant machinery that
  type-checks a set against the enum it is built from.

  It ends with the forward block for the parser proper, which must precede the
  slices that define those routines — that ordering is exactly why this file is
  included where it is.

  DO NOT factor anything here into a shared helper with pyparser.inc/cparser.inc.
  What is shared between frontends is the AST and the IR, never the parser:
  devdocs/dev/the-substrate-is-ast-and-ir-not-the-parser.md }

{ Read/Write/Readln/Writeln are intrinsics resolved by context at the call site,
  not true reserved words — FPC lets a user declaration shadow them. Accept them
  (and plain identifiers) where a member/method NAME is expected, so e.g.
  TStream.Read / TStream.Write can be declared. The token's SVal carries the
  text, so name capture is unchanged. }
{ ONE list with three entry points, the same shape IsMethodNameKind already has
  below and for the same reason: the routine-name sites need this question asked
  at the CURRENT token and at an INDEX, and a second hand-written copy of the
  set is the thing that drifts. }
function IsMemberNameKind(k: TTokenKind): Boolean;
begin
  { ParamCount/ParamStr are no longer here: they lex as tkIdent since
    bug-p-nine-intrinsic-spellings-are-hard-keywords-so-they-cannot-be-user-names,
    so the first arm already covers the FPC-custapp member-name case this list
    was widened for -- and covers it in every OTHER name position too, which a
    per-site token list could never do. }
  IsMemberNameKind := (k = tkIdent) or (k = tkRead) or (k = tkDefault) or
    (k = tkwrite) or (k = tkReadln) or (k = tkwriteln);
end;

function IsMemberNameTok: Boolean;
begin
  IsMemberNameTok := IsMemberNameKind(CurTok.Kind);
end;

{ Index-addressed twin, for the nested-routine header, which reads its name out
  of the token array rather than from CurTok. Read the name with GetTokenStr /
  GetTokenStrFromRaw: these four DO carry SVal, but the index sites already read
  the pool and there is no reason for two conventions. }
function IsMemberNameTokAt(idx: Integer): Boolean;
begin
  IsMemberNameTokAt := (idx >= 0) and (idx < TokCount) and
                       IsMemberNameKind(Tokens[idx].Kind);
end;

{ Predefined routines are not reserved words. In declaration-name position they
  must behave like ordinary identifiers so user parameters can shadow Chr/Ord,
  Length, Read/Write, etc. }
{ Method-NAME position: FPC (delphi mode) lets methods be NAMED after built-in
  type keywords — generics.defaults declares `class function Integer(constref
  ALeft, ARight: Integer): Integer;` and ~30 siblings per class. These lex as
  type-keyword tokens whose SVal is EMPTY, so name reads at the sites that
  accept this predicate must go through GetTokenStr, never SVal. }
{ ONE list, because the index-addressed twin below re-stated it and the two had
  already drifted -- its own comment claimed they shared a predicate while it
  carried a private copy of the set. `default` is the drift that mattered.

  `Default` is a METHOD NAME in the wild: `TComparer<T>.Default` is
  rtl-generics' central idiom and Delphi's own RTL spells it the same way. It
  lexes as tkDefault because the word is also a property modifier and an array
  default -- but those are MODIFIER positions, never a method-name position, so
  accepting it here cannot reinterpret them.
  bug-p-a-method-cannot-be-named-Default }
function IsMethodNameKind(k: TTokenKind): Boolean;
begin
  IsMethodNameKind := k in [tkIdent, tkRead, tkwrite, tkReadln, tkwriteln,
                            tkDefault,
                            tkInteger_T, tkBoolean_T, tkChar_T, tkString_T,
                            tkReal_T, tkLongWord_T, tkSingle_T, tkDouble_T,
                            tkExtended_T];
end;

function IsMethodNameTok: Boolean;
begin
  IsMethodNameTok := IsMethodNameKind(CurTok.Kind);
end;

{ A token that may stand as a CONCRETE type argument of a specialization —
  `specialize TBox<Double>`, `TBox<LongWord>`. An identifier, or one of the
  builtin type names the lexer gives its own token kind to.

  ONE predicate, because there were three copies of the list (the template-body
  group scanner, the delphi-mode rewriter, and ParseSpecialization's own check)
  and all three named exactly Integer/Boolean/Char/String — so every FLOAT was
  refused as a type argument: `specialize TBox<Double>` was "expected concrete
  type name", while `TBox<Integer>` and even `TBox<string>` worked. The same
  token-kinds-vs-names split IsMethodNameTok's comment describes, one construct
  on: the list was written once and never grew with the lexer.
  NOTE read these with GetTokenStr(idx) and not CurTok.SVal -- not because a
  keyword token has no text (it does; see defs.inc's TokSrcOff note, which used
  to say otherwise and was measured wrong), but because CurTok describes the
  CURRENT token and these questions are asked at a LOOKAHEAD index. }
function IsConcreteTypeArgKind(k: TTokenKind): Boolean;
begin
  IsConcreteTypeArgKind := k in [tkIdent, tkInteger_T, tkBoolean_T, tkChar_T,
                                 tkString_T, tkReal_T, tkLongWord_T,
                                 tkSingle_T, tkDouble_T, tkExtended_T];
end;

{ THE NINE BUILTIN TYPE NAMES A SOURCE MAY REDECLARE, and the one it may not.

  `type Integer = Int64;` is the portability-unit idiom -- a compat header
  pinning a width the dialect leaves open -- and it did not COMPILE here:
  `expected 'begin' before 'Integer'`. Not because we protect builtins.
  `longint`, `cardinal`, `word` and `uint8` are builtin type names every bit as
  much as `integer` is, and all four could always be redeclared, because they
  lex as tkIdent and reach the type-declaration parser as a NAME. The other
  nine lex as one of the eight kinds below and that parser wants an identifier,
  so they never arrived. `longint` is the sharpest of the controls: a SYNONYM
  of `integer`, same width, same meaning, and the two answered differently.
  Nothing in the type system distinguished them -- only the lexer did.

  `string` is deliberately absent: fpc refuses `type string = ...` too, so it
  is a genuine reserved word and BOTH compilers agree on it. It is the row that
  makes the fixture say something rather than merely pass -- see
  test_a_builtin_type_name_is_redeclared.

  WHY THIS IS A DEMOTION AND NOT A RESOLVER CONSULTED AT EACH KEYWORD ARM,
  which is what compat-p-nine-builtin-type-names-cannot-be-redeclared-at-all
  prescribed. Those arms number about 110 across seven files -- casts, array
  index types, Str/Write formatting, TypeInfo, generic type arguments, the
  const folder's own door 4000 lines from ParseFactorCore's. Teaching each of
  them to ask FindTypeAlias first is a rule spelled per caller, and a rule
  spelled per caller fails by an ABSENT COPY: the arm nobody edited keeps
  meaning the builtin, the declaration compiles, and the program silently gets
  the wrong type. That is the failure this compiler keeps paying for.

  A token that never arrives as a keyword needs no arm to be taught anything.
  After the demotion the name flows the path `longint` has always flowed --
  FindTypeAlias first, builtin second -- so the declaration, a variable of the
  type, SizeOf of the name, and a cast to it all move TOGETHER, which is the
  gate that ticket asked for. Two of the three moving is the
  declared-invariant-that-never-runs shape this tree refuses everywhere else.

  SCOPE, stated because it is narrower than "redeclaration works". The rewrite
  runs FORWARD from the declaration to the end of the token stream, which is
  exactly Pascal's declare-before-use and covers a program's own body and a
  unit's consumers (a unit's tokens are spliced in before the tokens that use
  it). It does NOT model per-unit visibility: it is one token stream, so an
  alias declared in one unit reaches every later token, and a unit spliced in
  AFTER the declaration keeps the builtin meaning. Say that in a ticket rather
  than in a test if it ever bites -- nothing in the corpus writes it. }
{ IsRedeclarableTypeKeywordKind and DemoteTypeKeywordToIdent are in lexer.inc:
  the lexers call them too, for a name that a variable, parameter, field or
  constant takes (DemoteDeclaredTypeNames). }
{ Can the CURRENT token serve as the NAME being declared in a type section --
  and if it is a redeclarable builtin type name, make it so.

  The demotion happens HERE, inside the question, because the answer is what
  changes: ParseTypeSection's loop is gated on tkIdent, so the section would
  end before any body could run. It is idempotent -- the first arm answers for
  every later call -- and it fires only on `<type keyword> =`, which is a type
  DECLARATION and nothing else. A use of the name is never followed by `=` at a
  declaration position. }
function TypeDeclNameTokIsIdent: Boolean;
var nm: AnsiString;
begin
  TypeDeclNameTokIsIdent := True;
  if CurTok.Kind = tkIdent then Exit;
  TypeDeclNameTokIsIdent := False;
  if not IsRedeclarableTypeKeywordKind(CurTok.Kind) then Exit;
  if (TokPos < 1) or (TokPos >= TokCount) or (Tokens[TokPos].Kind <> tkEq) then Exit;
  nm := GetTokenStrFromRaw(Tokens[TokPos - 1].SOffset, Tokens[TokPos - 1].SLen);
  if nm = '' then Exit;
  DemoteTypeKeywordToIdent(TokPos - 1, nm);
  CurTok.Kind := tkIdent;
  TypeDeclNameTokIsIdent := True;
end;

{ Index-addressed IsMethodNameTok, for LOOKAHEAD past the current token — same
  token set, deliberately sharing the predicate above so the two cannot drift.
  A caller that accepts this must read the name with GetTokenStr(idx), because
  CurTok is the CURRENT token and this question is asked at a lookahead index --
  not because a keyword token has no text of its own. It has; the claim that it
  does not was measured wrong on 2026-09-09 and is corrected at its source, in
  defs.inc's TokSrcOff note. }
function IsMethodNameTokAt(idx: Integer): Boolean;
begin
  IsMethodNameTokAt := (idx >= 0) and (idx < TokCount) and
                       IsMethodNameKind(Tokens[idx].Kind);
end;

{ The index of the LAST `.` in the designator that starts at token `startIdent`,
  or -1 if it has none.

  For `@a.b.Foo` the `@` arm has to parse `a.b` as a VALUE and take `Foo` as a
  method REFERENCE, and it cannot know where the value ends without looking:
  the designator may carry subscripts and call parens (`@o.Items[i + 1].Ev`).
  So this walks the same three postfix openers ParseClassRecordSelectors does --
  `.` name, `[ ... ]`, `( ... )` -- and stops at the first token that opens
  none of them. What it returns is fed to AtStopDotTok.

  A LOOKAHEAD AND NOT A PARSE: it does not resolve a single name, so it cannot
  be wrong about types, only about extent. Brackets and parens are counted
  together because the tail is being SKIPPED rather than understood, and a
  program in which they interleave wrongly is refused by the real parse a
  moment later. }
function LastDotOfDesignator(startIdent: Integer): Integer;
var p, depth: Integer;
begin
  LastDotOfDesignator := -1;
  if not IsMethodNameTokAt(startIdent) then Exit;
  p := startIdent + 1;
  while p < TokCount do
  begin
    if Tokens[p].Kind = tkDot then
    begin
      if not IsMethodNameTokAt(p + 1) then Exit;
      LastDotOfDesignator := p;
      p := p + 2;
    end
    else if (Tokens[p].Kind = tkLBrack) or (Tokens[p].Kind = tkLParen) then
    begin
      depth := 0;
      while p < TokCount do
      begin
        if (Tokens[p].Kind = tkLBrack) or (Tokens[p].Kind = tkLParen) then
          Inc(depth)
        else if (Tokens[p].Kind = tkRBrack) or (Tokens[p].Kind = tkRParen) then
        begin
          Dec(depth);
          if depth <= 0 then begin Inc(p); Break; end;
        end
        else if Tokens[p].Kind = tkEOF then Exit;
        Inc(p);
      end;
      if depth > 0 then Exit;
    end
    else Exit;
  end;
end;

function IsDeclNameTok: Boolean;
begin
  if IsMemberNameTok then
  begin
    IsDeclNameTok := True;
    Exit;
  end;
  { The five sys* spellings used to need their own arm here. They lex as
    tkIdent since bug-p-sysopen-intrinsic-shadows-a-user-function-name, so
    IsMemberNameTok above already admits them -- in every name position, not
    just the parameter lists this predicate happens to guard. }
  IsDeclNameTok := False;
end;

{ Resolve a (possibly dotted) unit qualifier at the front of a reference:
  `Unit.Member` or `Posix.SysSocket.Member`. Greedily matches the LONGEST dotted
  prefix that is a compiled unit and still leaves a trailing `.member`, so a
  namespace unit (`Posix.SysSocket`) wins over its first component. Returns the
  unit index and leaves the parser ON the member name; returns -1 and consumes
  nothing when the leading name is not a compiled unit (e.g. `record.field`). }
{ Python attribute names that Pascal reserves. A library exposes them with a
  trailing underscore; this maps the spelling the application writes onto it. }
function PyMapReservedMember(const nm: AnsiString): AnsiString;
begin
  PyMapReservedMember := nm;
  if CaseEqual(nm, 'END') or CaseEqual(nm, 'TYPE') or CaseEqual(nm, 'FILE') or
     CaseEqual(nm, 'LABEL') or CaseEqual(nm, 'SET') or CaseEqual(nm, 'STRING') or
     CaseEqual(nm, 'ARRAY') or CaseEqual(nm, 'RECORD') or CaseEqual(nm, 'TEXT') or
     CaseEqual(nm, 'DIV') or CaseEqual(nm, 'MOD') or CaseEqual(nm, 'IN') or
     CaseEqual(nm, 'IS') or CaseEqual(nm, 'OR') or CaseEqual(nm, 'AND') or
     CaseEqual(nm, 'NOT') or CaseEqual(nm, 'WITH') then
    PyMapReservedMember := nm + '_';
end;

{ A dotted qualifier as NILPY spells its units. Pascal namespace units really
  are named `Posix.SysSocket`, so the candidate below is looked up verbatim; a
  NilPy dotted import is MANGLED to one underscore-joined unit
  (`mypkg.core.origin` -> `mypkg_core_origin`), so the same qualifier text has
  to be tried in that spelling too or `import a.b.c` binds a name no expression
  can then use. Underscore form only under isNilPy, so no Pascal qualifier
  changes meaning. feature-nilpy-dotted-imports-resolve-to-source-files }
{ Does this spelling carry an uppercase letter? The unit and unit-alias tables
  are lowercased on the way in, so an uppercase letter in a lookup key means any
  hit it scores was scored by FOLDING — which is a match Python would not make.
  See the NilPy guard in ConsumeUnitQualifier below. }
function NameHasUpper(const nm: AnsiString): Boolean;
var i: Integer;
begin
  NameHasUpper := False;
  for i := 1 to Length(nm) do
    if nm[i] in ['A'..'Z'] then
    begin
      NameHasUpper := True;
      Exit;
    end;
end;

function PyFindUnitDotted(const cand: AnsiString): Integer;
var m: AnsiString; i: Integer;
begin
  Result := FindUnitOrAlias(cand);
  if (Result >= 0) or (not isNilPy) then Exit;
  m := '';
  for i := 1 to Length(cand) do
    if cand[i] = '.' then m := m + '_' else m := m + cand[i];
  Result := FindUnitOrAlias(m);
  { `import os as o`, `o.path.islink`: the first name by what it stands for }
  i := Pos('.', cand);
  if (Result < 0) and (i > 1) then
  begin
    m := PyUnitAliasRootName(Copy(cand, 1, i - 1));
    if not CaseEqual(m, Copy(cand, 1, i - 1)) then
      Result := PyFindUnitDotted(m + Copy(cand, i, Length(cand)));
  end;
end;

{ Strip a leading `System.` qualifier. pxx has no separate System unit — System
  IS the builtin layer — so FPC's `System.Move(p, q, n)`, `System.Integer(x)` and
  `SizeOf(System.TMethod)` must resolve exactly like the bare name. CurTok sits on
  the candidate `System`; on True the name and its dot are consumed, CurTok is the
  member, and `name` holds the member's spelling. False consumes nothing —
  including when something REAL is named System (a loaded unit, or a local /
  record var), which keeps its own meaning.

  The member may lex as an IDENTIFIER (`System.Move`) or as a builtin TYPE
  KEYWORD (`System.Integer`, `System.LongWord`) — the two are the same
  declaration read two ways, and every hand-rolled dispatch that forgot the
  second half broke on it. ONE function, two callers (the unit-qualifier
  resolver and SizeOf's own type dispatch), because each had to learn the strip
  separately and only the first one ever did: `System.Integer(ALeft)` and
  `SizeOf(System.TMethod)` — adjacent lines in rtl-generics' TCompare — failed
  for the one missing rule. }
function SystemUnitSym(const name: AnsiString): Integer;
{ the global of fpc's System that one of our own runtime units declares, or -1 }
var u: Integer;
begin
  Result := -1;
  if not PasSourceNow then Exit;
  u := FindCompiledUnit('builtin');
  if u >= 0 then Result := FindSymInUnit(name, u);
  if Result >= 0 then Exit;
  u := FindCompiledUnit('builtinheap');
  if u >= 0 then Result := FindSymInUnit(name, u);
  if Result >= 0 then Exit;
  u := FindCompiledUnit('builtinwide');
  if u >= 0 then Result := FindSymInUnit(name, u);
  if Result >= 0 then Exit;
  u := FindCompiledUnit('textfile');
  if u >= 0 then Result := FindSymInUnit(name, u);
  if Result >= 0 then Exit;
  u := FindCompiledUnit('sysutils');
  if u >= 0 then Result := FindSymInUnit(name, u);
  if Result >= 0 then Exit;
  { MaxInt and its kin belong to no unit: the first symbols of the program }
  if (Length(name) > 3) and CaseEqual(Copy(name, 1, 3), 'max') then
    for u := 0 to SymCount - 1 do
      if (Syms[u].Kind = skConst) and CaseEqual(Syms[u].Name, name) then
      begin
        Result := u;
        Exit;
      end;
end;

function EatSystemQualifier(var name: AnsiString): Boolean;
var mk: TTokenKind;
begin
  Result := False;
  if (CurTok.Kind <> tkIdent) or (not CaseEqual(name, 'System')) then Exit;
  if not ((TokPos + 1 < TokCount) and (Tokens[TokPos].Kind = tkDot)) then Exit;
  mk := Tokens[TokPos + 1].Kind;
  if not ((mk = tkIdent) or (mk = tkInteger_T) or (mk = tkLongWord_T) or
          (mk = tkBoolean_T) or (mk = tkChar_T) or (mk = tkString_T) or
          (mk = tkReal_T) or (mk = tkSingle_T) or (mk = tkDouble_T) or
          (mk = tkExtended_T)) then Exit;
  if (FindUnitOrAlias(name) >= 0) or (FindSym(name) >= 0) then Exit;
  Next;                 { consume 'System' (CurTok -> '.') }
  Expect(tkDot, '.');   { consume '.'      (CurTok -> the member) }
  name := CurTok.SVal;
  { a keyword token carries no SVal in every lexer path — fall back to its text }
  if name = '' then name := GetTokenStr(TokPos - 1);
  Result := True;
end;

function UnitQualifierAhead(at: Integer): Integer;
{ Token `at` names a unit, and a member of it follows: `U.Member`. The unit, or
  -1. Pascal; a variable or class of the name wins.
  bug-p-a-unit-qualified-name-is-refused-in-four-places }
var nm: AnsiString;
begin
  UnitQualifierAhead := -1;
  if (not PasSourceNow) or (at + 2 >= TokCount) then Exit;
  if (Tokens[at].Kind <> tkIdent) or (Tokens[at + 1].Kind <> tkDot) or
     not (Tokens[at + 2].Kind in [tkIdent, tkDefault]) then Exit;
  nm := GetTokenStr(at);
  if (FindSym(nm) >= 0) or (FindUClass(nm) >= 0) then Exit;
  UnitQualifierAhead := FindUnitOrAlias(nm);
end;

procedure DropUnitQualifier;
{ CurTok is the U of `U.Name` and the bare name means the same: read on there }
var u: Integer;
begin
  u := UnitQualifierAhead(TokPos - 1);
  if u < 0 then Exit;
  if FindSym(GetTokenStr(TokPos + 1)) <> FindSymInUnit(GetTokenStr(TokPos + 1), u) then Exit;
  Next; Next;
end;

function ConsumeUnitQualifier(var name: AnsiString): Integer;
var cand: AnsiString; bestUnit, bestExtra, extra, ti, k, u: Integer;
begin
  Result := -1;
  if CurTok.Kind <> tkIdent then Exit;
  { `System.X` — stripped, and reported as -2: like unqualified (-1) everywhere,
    but the builtin soft-aliases must WIN over a same-named method of the
    enclosing class — TFPSList.Delete's System.Move(...) names the builtin
    precisely because the class has its own Move(CurIndex, NewIndex). Checked
    BEFORE the `.ident` guard below, because a System member may be a builtin
    TYPE, which lexes as a keyword token rather than an identifier. }
  if EatSystemQualifier(name) then
  begin
    Result := -2;
    Exit;
  end;

  { `U.Default`: the word is a name after the dot }
  if (TokPos + 1 < TokCount) and (Tokens[TokPos + 1].Kind = tkDefault) then
    if UnitQualifierAhead(TokPos - 1) >= 0 then Tokens[TokPos + 1].Kind := tkIdent;

  { Need at least one `.ident` after the name to be a qualifier at all — or, in
    NilPy, a `.KEYWORD`: `tk.END` is written by every tkinter application and
    END is a reserved word here, so the façade spells the constant END_ and the
    member name is mapped to it below. The same trailing-underscore convention
    the reserved METHOD names use (set_, destroy_). }
  if not ((TokPos + 1 < TokCount) and (Tokens[TokPos].Kind = tkDot) and
          ((Tokens[TokPos + 1].Kind = tkIdent) or
           (isNilPy and (Tokens[TokPos + 1].Kind = tkEnd)))) then Exit;
  { `dict.get(d, k)` in a program that has a module dict.py }
  if isNilPy then
    if PyTypeNotUnit(name) then Exit;

  { A local/param/global SYMBOL shadows a same-named unit (FPC scoping):
    `function NetToHost(Net: in_addr)...` must keep `Net.s_addr` a record
    field access even when unit net.pas is loaded — the qualifier greedily
    ate the param and s_addr resolved against the unit (undefined). }
  u := FindSym(name);
  if u >= 0 then
  begin
    { …except a module's OWN global named after the module itself, seen from an
      IMPORTING scope. CPython's `Lib/bisect.py` ends with `bisect =
      bisect_right`, so `import bisect; bisect.bisect_left(a, x)` — what every
      caller writes — found that global instead of the module and reported
      `no class declares a method or callable field .bisect_left()`: a message
      naming a CLASS for what is a module and a function, which sends the reader
      somewhere unhelpful. In the importing scope Python binds `bisect` to the
      MODULE; the module's internal rebinding of its own name is not visible
      there at all.

      As narrow as the collision: the symbol must live in exactly the unit this
      qualifier names, and we must not be compiling that unit (inside it, the
      module's own binding really does win, which is Python's rule too).
      bug-n-a-module-member-named-like-its-module-hides-the-modules-other-members }
    if not (isNilPy and (SymUnitIdx[u] >= 0) and
            (SymUnitIdx[u] <> CurrentUnitIdx) and
            (PyFindUnitDotted(name) = SymUnitIdx[u])) then
      { ...or a global of ANOTHER module, `from random import random` or `json =
        None` over there, while this file says `import random` }
      if not (isNilPy and PyModuleOverSym(name, u)) then Exit;
  end;

  { …and, under NilPy, a CLASS spelled exactly beats a unit that only matched by
    FOLDING CASE. Every unit and alias name in the tables is stored lowercased
    (FindCompiledUnit lowercases its query; all three alias registrations call
    LowerCase), so a `name` carrying an uppercase letter can only have matched
    one of them by folding — and Python does not fold: `Canvas` and `canvas` are
    two different names.

    `from reportlab.graphics.shapes import Canvas` beside `import canvas` is the
    concrete shape: `Canvas.KIND` was consumed here as a qualifier, `KIND` was
    then looked up as a bare symbol of the canvas MODULE, and the error read
    `undefined variable (KIND)` — naming the attribute when the RECEIVER is what
    mis-resolved, which sends the reader to the class body. Construction,
    instance attributes and the fully qualified spelling all kept working, which
    is what pins it to this one arm.

    The EXACT-case collision (a class and a module both spelled `canvas`) is
    deliberately left alone: there the two names really are the same name, so
    which one wins is a rebinding-order question this frontend does not model
    (bug-nilpy-redefining-a-def-rebinds-calls-that-came-before-it), and the
    module keeps winning exactly as before. Restricting to the folded case is
    what makes this a pure repair rather than a trade.

    Fifth site of the family PyIsClassTypeExact heads — typing, construction,
    the two guards beside them, and now the unit qualifier.
    bug-n-importing-both-f-and-F-from-one-module-loses-the-class }
  if isNilPy and NameHasUpper(name) and PyIsClassTypeExact(name) then Exit;

  { `from datetime import datetime`: the name is the class here, whatever the
    module is called }
  if isNilPy and PyIsClassTypeExact(name) then
  begin
    u := PyFindUnitDotted(name);
    if (u >= 0) and (FindUClassInUnit(name, u) >= 0) and PyUnitImportedName(name, CurrentUnitIdx, u) then
      if not PyModuleAgain(name) then Exit;
    { `from .std import tqdm` in the package tqdm, and `from tqdm import tqdm`
      where the package has it from there }
    k := FindUClass(name);
    if (u >= 0) and (k >= 0) and (UClsUnitIdx[k] >= 0) and (UClsUnitIdx[k] <> u) then
      if PyUnitImportedName(name, CurrentUnitIdx, UClsUnitIdx[k]) or
         (PyUnitImportedName(name, CurrentUnitIdx, u) and PyUnitImportedName(name, u, UClsUnitIdx[k])) then Exit;
  end;

  { …and a CLASS DECLARED IN THE UNIT BEING COMPILED beats a unit of the same
    name, which is ordinary Pascal scoping: the unit's own declarations are
    searched before the names of other units. It is reachable because a NilPy
    import marks the name it asked for as compiled BEFORE the shim that
    answers it is parsed, so inside lib/rtl/mimic_socket.pas the qualifier
    `socket` in `socket.Create` found the pending unit entry `socket`, `.`
    was consumed, and `Create` then bound unqualified to the current class's
    method -- the constructor re-run on Self, no new instance, no diagnostic.
    Measured 2026-09-25: a mimic unit whose class zork's method returns
    `zork.Create(n + 1)` printed 0 under `import zork` and 4 imported by path
    or under any other module name, and mimic_socket.accept crashed. The
    exact-case exception above stays as it is: it is about the IMPORTING
    scope, where the module really does win. }
  if (CurrentUnitIdx >= 0) and (FindUClassInUnit(name, CurrentUnitIdx) >= 0) then
    { Python: `import string` beside `class String` are two names }
    if PasSourceNow or not isNilPy or PyIsClassTypeExact(name) then Exit;

  { …and a VISIBLE CLASS beats a unit that this scope never named in its own
    `uses`. In fpc a unit's name is in scope only where that unit is used, so
    for `program r; uses collide;` the unit `widget` that collide uses is not
    a name r can qualify with at all, and `Widget.Create(7)` is the class
    `Widget` collide exports. pxx took it as a unit qualifier and reported
    `undefined variable (Create)`. Pascal only: a NilPy import binds module
    names by its own rules, handled above. Skipped when the uses-edge table
    has saturated, since it can no longer say "never named".
    bug-a-a-class-named-after-a-used-unit-cannot-be-constructed-from-outside-that-unit }
  if (not isNilPy) and (UsesEdgeCount < MAX_USES_EDGES) and (FindUClass(name) >= 0) then
  begin
    u := PyFindUnitDotted(name);
    if (u >= 0) and (u <> CurrentUnitIdx) and (UsesRankOf(CurrentUnitIdx, u) < 0) then Exit;
  end;

  cand := name;
  bestUnit := -1; bestExtra := -1;
  { 0-extra: the bare name is the unit, member = Tokens[TokPos+1]. }
  u := PyFindUnitDotted(cand);
  if u >= 0 then begin bestUnit := u; bestExtra := 0; end;

  { Extend with `.ident` groups; each is a unit-qualifier candidate only while a
    further `.ident` (the member) still remains. }
  ti := TokPos;                       { points at the first '.' }
  extra := 1;
  while (ti + 1 < TokCount) and (Tokens[ti].Kind = tkDot) and
        (Tokens[ti + 1].Kind = tkIdent) do
  begin
    { `pathspec.PathSpec.of(..)`: the class, not a module pathspec.pathspec }
    if isNilPy then
      if NameHasUpper(GetTokenStr(ti + 1)) and PyIsClassTypeExact(GetTokenStr(ti + 1)) then Break;
    AppendChar(cand, '.');
    AppendString(cand, GetTokenStr(ti + 1));
    if (ti + 3 < TokCount) and (Tokens[ti + 2].Kind = tkDot) and
       (Tokens[ti + 3].Kind = tkIdent) then
    begin
      u := PyFindUnitDotted(cand);
      if u >= 0 then begin bestUnit := u; bestExtra := extra; end;
    end;
    Inc(extra);
    ti := ti + 2;
  end;

  if bestUnit < 0 then Exit;
  Result := bestUnit;
  { Consume (bestExtra+1) identifiers, each with its trailing '.', leaving the
    parser on the member name (mirrors the old single-dot behavior). }
  for k := 0 to bestExtra do
  begin
    Next;                 { consume identifier (CurTok -> '.') }
    Expect(tkDot, '.');   { consume '.'        (CurTok -> next ident) }
  end;
  { `import pkg.sub as p`, `p.zero.Z`: sub has `from . import zero` }
  if isNilPy then
    while (CurTok.Kind = tkIdent) and (TokPos + 1 < TokCount) and (Tokens[TokPos].Kind = tkDot) and
          (Tokens[TokPos + 1].Kind = tkIdent) do
    begin
      u := PySubmoduleUnit(Result, CurTok.SVal);
      if u < 0 then Break;
      Result := u;
      Next;
      Next;
    end;
  if CurTok.Kind = tkIdent then
  begin
    name := CurTok.SVal;
    { The trailing-underscore convention is not only for RESERVED words: a
      façade renames any constant whose bare spelling collides with something
      already in the flat namespace, and which names collide depends on what
      else the program links (`tk.X` resolved on its own and stopped resolving
      once the app pulled in a C unit). So when the plain member is not
      declared in the named unit but `NAME_` is, take that — the same rule
      `tk.END` -> END_ already follows, applied where the collision is
      accidental rather than syntactic. Retired by
      [[bug-pascal-uses-is-transitive]], with the rest of the flat namespace. }
    if isNilPy and (FindStrConst(name) < 0) and
       (FindStrConst(name + '_') >= 0) then
      name := name + '_';
    if isNilPy then
    begin
      cand := PyQualClassName(name, Result);
      if cand <> name then begin name := cand; CurTok.SVal := cand; end;
    end;
  end
  else
    name := GetTokenStr(TokPos - 1) + '_';   { `tk.END` -> END_ }
end;

function LastDotName(const s: AnsiString): AnsiString;
{ Part of s after the last '.', else s. }
var i, p: Integer;
begin
  p := 0;
  for i := 1 to Length(s) do
    if s[i] = '.' then p := i;
  if p = 0 then begin Result := s; Exit; end;
  Result := '';
  AppendRange(Result, s, p + 1, Length(s));
end;

{ Read a (possibly dotted) unit name in a `uses` clause: ident('.'ident)* joined
  with dots (`Posix.SysSocket`, `System.Generics.Collections`). A path/string
  token (`uses 'foo/bar'`) is returned as-is. Consumes the whole name, leaving the
  parser on the following token (',' / ';' / next clause). Non-dotted names are
  returned unchanged, so existing lookup is untouched. }
function ReadDottedUsesName: AnsiString;
begin
  Result := CurTok.SVal;
  if CurTok.Kind <> tkIdent then begin Next; Exit; end;
  Next;                                  { consume the first identifier }
  while (CurTok.Kind = tkDot) and (TokPos < TokCount) and
        (Tokens[TokPos].Kind = tkIdent) do
  begin
    Next;                                { consume '.'  (CurTok -> identifier) }
    AppendChar(Result, '.');
    AppendString(Result, CurTok.SVal);
    Next;                                { consume identifier }
  end;
end;

procedure SkipSelectors;
begin
  while CurTok.Kind in [tkDot, tkLBrack] do
  begin
    if CurTok.Kind = tkDot then
    begin
      Next;
      if CurTok.Kind in [tkEOF, tkSemicolon, tkAssign, tkRBrack, tkRParen] then Error('expected field name');
      Next;
    end
    else
    begin
      Next;
      ParseExpr;
      Expect(tkRBrack, ']');
    end;
  end;
end;

function EnumTypeNameOf(eid: Integer): AnsiString;
begin
  if (eid >= 0) and (eid < EnumTypeCount) then
    Result := GetTokenStrFromRaw(EnumTypeNOff[eid], EnumTypeNLen[eid])
  else
    Result := '<anonymous enum>';
end;

procedure SetLitBegin;
{ Open a fresh element tally for one `[...]`. Callers save/restore the three
  globals around it, so a set literal nested inside an element expression
  cannot corrupt the enclosing one's tally. }
begin
  SetLitEnumId := -1;
  SetLitMixed := False;
  SetLitHasPlain := False;
  SetLitNonSet := False;
end;

procedure SetLitNoteEnum(eid: Integer);
{ Tally one element known to be a member of enum `eid`. }
begin
  if SetLitEnumId < 0 then SetLitEnumId := eid
  else if SetLitEnumId <> eid then SetLitMixed := True;
end;

procedure SetLitNoteElem(symIdx: Integer; v: Int64);
{ Tally one CONSTANT element by the symbol it came from (-1 = a literal integer
  or char, which is never an enum member) AND by its VALUE. Runtime elements are
  not tallied: their ordinal type is not knowable here, and being lenient there
  costs a diagnostic rather than producing a wrong value.

  THE VALUE IS WHY THIS TAKES A SECOND ARGUMENT, and taking it here rather than
  checking at the six sites is the whole design. `x in [...]` has TWO lowerings
  and they had two different domains: all-constant elements become a COMPARE
  CHAIN, which inherits the left operand's full Int64 range, while one variable
  element switches the literal to a 256-bit MASK, which is a real Pascal set. So
  `q in [300]` answered TRUE and `q in [r]` with r = 300 answered FALSE -- the
  same operator, the same values, and the arm chosen by nothing more than
  whether an element was spelled as a literal. Nothing was reported either way,
  so replacing a literal with a constant-valued variable silently changed the
  answer, which makes this a REFACTOR-time trap rather than a wrong answer that
  ships.

  A PASCAL SET IS 0..255 -- `tySet` is a 32-byte bitset (defs.inc), one bit per
  ordinal -- so an element outside that range is not a set element on any
  target, at any width. The check therefore asserts a fact about the LANGUAGE
  and not about a backend's compare width, which matters because
  bug-a-set-membership-32-bit-backends-truncate-the-set-constant is open against
  the same function: that is the adjacent and independent question of whether
  the comparison is right once an out-of-domain element has been ACCEPTED.

  WARN, DO NOT CHANGE THE VALUE. fpc answers `q in [300]` FALSE after warning;
  we answer TRUE after warning. Matching the value a compiler produces AFTER it
  has diagnosed its input is explicitly not a goal (CLAUDE.md, "ON PAR WITH THE
  LANGUAGE, NOT WITH FPC") -- 300 is not a set element, the source is already
  wrong, and the compare chain answers what the programmer actually wrote. What
  was the defect is that nobody said anything.

  Six callers, all of which already had the value in hand: three in
  ParseSetConst and three in ParseSetElementAST, which are two copies of the
  same three-arm constant fold. Passing the value INTO the shared tally is what
  makes a seventh caller unable to forget the rule -- it cannot compile without
  supplying one. THE 255 IS NOT PERMANENT: decide-a-what-a-set-costs-bits-bytes-
  bounds-and-what-file-of-t-writes-to-disk has as its live fork whether a set's
  WIDTH should follow its declared bounds, and if that lands the legal range
  becomes the declared type's and this constant is stale in the UNDER-warning
  direction.
  bug-p-the-two-arms-of-in-disagree-about-their-own-domain-silently }
var eid: Integer;
begin
  eid := -1;
  if symIdx >= 0 then eid := SymSemId[symIdx];
  if eid < 0 then SetLitHasPlain := True else SetLitNoteEnum(eid);
  if (v < 0) or (v > 255) then
    Warn('set element ' + AInt64ToStr(v) + ' is outside a set''s 0..255 domain; '
         + 'FPC rejects it, and the same element written as a variable is FALSE here');
end;

procedure SetLitCheckAgainst(targetEnumId: Integer);
{ The one rule, at the one place the target type is known: in a literal bound to
  a `set of TEnum`, every constant element must be a member of THAT enum.

  It subsumes the whole reported surface -- a plain integer, a char, True and an
  out-of-range ordinal are all "not a member of TEnum", and so is a member of a
  DIFFERENT enum with the same ordinal, which was the sharpest case: `[cGreen]`
  silently answered dTue, so swapping one enum for another could not be caught
  anywhere a set literal was involved.

  `[]` is always legal (nothing to check), and a set whose element type is not
  an enum (`set of Char`, `set of Byte`, `set of 0..7`) is left alone entirely.
  bug-p-set-literal-elements-are-not-type-checked }
begin
  if SetLitMixed then
    Error('set literal mixes elements from two different enum types');
  if targetEnumId < 0 then Exit;
  if SetLitHasPlain then
    Error('set element is not a member of ' + EnumTypeNameOf(targetEnumId));
  if (SetLitEnumId >= 0) and (SetLitEnumId <> targetEnumId) then
    Error('set of ' + EnumTypeNameOf(SetLitEnumId) +
          ' element in a set of ' + EnumTypeNameOf(targetEnumId));
end;

procedure SetLitCheckArg(node, procIdx, slot: Integer);
{ The call-argument arm. `node` must be the literal just parsed — the tally the
  check reads is the one left in the globals by its `]`, so anything else would
  be reading a previous literal's.

  Skipped for an OVERLOADED routine: `procIdx` here is the candidate the name
  resolved to first, not necessarily the one the call will bind, so its element
  type is not yet knowable. (A literal that mixes two enums is still rejected —
  that needs no target at all.) }
begin
  if (node < 0) or (ASTKind[node] <> AN_SET_LIT) then Exit;
  if (procIdx < 0) or (slot < 0) or (slot >= MAX_PROC_PARAMS) then Exit;
  if slot >= Procs[procIdx].ParamCount then Exit;
  if ProcOverloadDirective[procIdx] then
  begin
    if SetLitMixed then
      Error('set literal mixes elements from two different enum types');
    Exit;
  end;
  SetLitCheckAgainst(ProcParamSetEnumId[procIdx * MAX_PROC_PARAMS + slot]);
end;

function ParseSetConst: Int64;
var idx: Integer;
begin
  if CurTok.Kind = tkInteger then
  begin
    Result := CurTok.IVal;
    SetLitNoteElem(-1, Result);
    Next;
  end
  else if CurTok.Kind = tkString then
  begin
    if Length(CurTok.SVal) <> 1 then Error('set item must be one character');
    Result := Ord(CurTok.SVal[1]);
    SetLitNoteElem(-1, Result);
    Next;
  end
  else if CurTok.Kind = tkIdent then
  begin
    idx := FindSym(CurTok.SVal);
    if (idx < 0) or (Syms[idx].Kind <> skConst) then Error('set item must be constant');
    Result := Syms[idx].ConstVal;
    SetLitNoteElem(idx, Result);
    Next;
  end
  else Error('expected set item');
end;

procedure ParseSetMembership;
const MAX_SET_JUMPS = 128;
var
  lo, hi: Int64;
  trueJumps: array[0..MAX_SET_JUMPS-1] of Integer;
  trueCount, falseJmp, nextJmp, i: Integer;
  done: Boolean;
begin
  { Left expression is in rax. Keep it in rcx and produce boolean in rax. }
  EmitAsmX64(['mov rcx, rax']);
  Expect(tkLBrack, '[');
  trueCount := 0;
  if CurTok.Kind <> tkRBrack then
  begin
    done := False;
    while not done do
    begin
      lo := ParseSetConst;
      hi := lo;
      if Eat(tkDotDot) then hi := ParseSetConst;

      if lo = hi then
      begin
        EmitAsmX64(['cmp rcx, %', lo]);
        EmitB($0F); EmitB($84);
        if trueCount >= MAX_SET_JUMPS then Error('set expression too large');
        trueJumps[trueCount] := CodeLen; Inc(trueCount);
        EmitI32(0);
      end
      else
      begin
        EmitAsmX64(['cmp rcx, %', lo]);
        EmitB($0F); EmitB($8C); nextJmp := CodeLen; EmitI32(0); { jl next }
        EmitAsmX64(['cmp rcx, %', hi]);
        EmitB($0F); EmitB($8E);
        if trueCount >= MAX_SET_JUMPS then Error('set expression too large');
        trueJumps[trueCount] := CodeLen; Inc(trueCount);
        EmitI32(0);
        Patch32(nextJmp, CodeLen - (nextJmp + 4));
      end;

      if not Eat(tkComma) then done := True;
    end;
  end;
  Expect(tkRBrack, ']');
  MovRaxImm(0);
  EmitB($E9); falseJmp := CodeLen; EmitI32(0);
  for i := 0 to trueCount-1 do
    Patch32(trueJumps[i], CodeLen - (trueJumps[i] + 4));
  MovRaxImm(1);
  Patch32(falseJmp, CodeLen - (falseJmp + 4));
end;

procedure CompileLValueAddressInternal(idx: Integer; var tk: TTypeKind; var recName: Integer); forward;
procedure CompileLValueAddress(const name: AnsiString; var tk: TTypeKind; var recName: Integer); forward;
procedure ParseLValue(const name: AnsiString); forward;
procedure EmitArgvToAddr; forward;

function ParseLValueAST(idx: Integer; identTokIdx: Integer): Integer; forward;
function GenMakeFreeObjectExpr(objNode, ci: Integer): Integer; forward;
function ParseSetMembershipAST(leftExpr: Integer): Integer; forward;
function ParseSetLiteralAST: Integer; forward;
function ParseDynArrayInitElemsAST(nest: Integer): Integer; forward;
function NodeSemIdOf(node: Integer): Integer; forward;
function PasCurRound(n: Integer): Integer; forward;
function PasCurToReal(n: Integer): Integer; forward;
function CurIsArray(n: Integer): Boolean; forward;
function PasCurCompare(node: Integer): Integer; forward;
function PasCurFor(tk: TTypeKind; n: Integer): Integer; forward;
function PasCurWhole(n: Integer; which: Integer): Integer; forward;
function PasCurText(n, widthNode, decNode: Integer): Integer; forward;
function CurIsTree(n: Integer): Boolean; forward;
function ConstEvalCur: Int64; forward;
function CurLitValue(bits: Int64; off, len: Integer): Int64; forward;
{ An enum's STORAGE WIDTH as a kind, and "is this declaration of that enum" --
  bodies in pasparser_decl.inc, which compiler.pas includes AFTER the expression
  and statement parsers that call them. Forwarded for FPC's single pass; pxx
  prescans and does not need it, which is exactly why only the seed canary
  catches a missing one. feature-p-packenum-and-h-minus-for-the-fpc-compiler-corpus }
{ EnumKindMatches's forward MOVED to symtab.inc's block beside
  TypeIsFrozenString: RegisterGeneralAlias now asks it too, and symtab.inc is
  included first. One forward, not two -- a duplicate forward across two .inc
  files passes the build and --tier quick and is caught only by the FPC seed
  canary, which is a class CLAUDE.md names by that description. }
function ParseVarRecLiteralAST: Integer; forward;
{ pasparser_stmt.inc, but ParseVarRecLiteralAST (in _lval.inc, included two
  files earlier) formats `[ x:8:2 ]` elements through it. }
function TextStrArg(exprNode, widthNode, decNode: Integer; const ctx: AnsiString): Integer; forward;
function ParseArrayCtorAST(elemTk: TTypeKind; rowLen, rowLo: Integer): Integer; forward;
function BuildMetaclassNew(crefNode, ci, mmi: Integer): Integer; forward;
function ParseStatementAST: Integer; forward;
procedure EnableCoroutineRuntime; forward;
procedure EnsureTObjectRootMethods; forward;   { real body in pasparser_prog.inc; the per-unit pre-scan in pasparser_proc.inc mints TObject's rows before a unit body parses }
procedure EnsureTObjectRootMethodsEx(withDestroy: Boolean); forward;   { …the unit pre-scan's variant: Equals/GetHashCode/ToString only }
function ParseWithStatementAST: Integer; forward;
function ParseAsmStatementAST: Integer; forward;
function ParseBlockAST: Integer; forward;
procedure CompileAST(node: Integer); forward;
function ParseTypeKind: TTypeKind; forward;
function ParseTypeKindSized(var recId, strCap: Integer): TTypeKind; forward;  { ...and its sizing companions in ONE expression; body beside ParseTypeKind in pasparser_decl.inc }
{ True for a builtin type NAME whose ParseTypeKind arm carries more than a
  KIND -- a capacity, a record id, a pointee. SizeOf consults it to decide
  whether to resolve the name through ParseTypeKind instead of through the
  kind-only table; body beside those arms in pasparser_decl.inc. }
function BuiltinTypeNameNeedsDecl(const nm: AnsiString): Boolean; forward;
{ materialise-and-index for a string VALUE with no addressable base — used from
  two arms in pasparser_lval.inc, one of which sits above its definition }
function GenMakeStringValueIndex(valNode: Integer): Integer; forward;
function GenMakeStringValueIndexAs(valNode: Integer; tmpTk: TTypeKind): Integer; forward;
{ the procedural-type grammar, shared by the named alias (ParseTypeSection) and
  the anonymous inline form (ParseTypeKind) — mutually recursive with the latter,
  since a parameter's type is itself a type }
function ParseProcTypeSignature: Integer; forward;
procedure EatProcTypeCallConv(mpi: Integer); forward;
{ The one field-declaration parser, called from a record body, a class body and
  a variant branch. ParseRecordVariantPart's call sits ABOVE the body, and pxx
  resolves across the unit while FPC resolves in source order -- so without this
  the tree self-hosts, passes --tier quick, and breaks the bootstrap seed. That
  is the declaration-order class the FPC seed canary exists for, and it is what
  caught this one. refactor-p-the-field-declaration-parser-exists-twice }
procedure ParseFieldDeclInto(ci: Integer; var curFieldOff, classAlign: Integer;
                             isPackedRecord, inRecordBody, inVariantPart: Boolean;
                             pub, vis: Integer); forward;
procedure ParseRecordFields(ci: Integer; isPackedRecord, isObjectType: Boolean); forward;
procedure ParseTypeSection; forward;  { body in pasparser_decl.inc; ParseRecordFields' nested-`type` arm sits ABOVE that body, which FPC's declaration order needs — bug-a-fpc-seed-drift-emitasmx64-forward }
function IsHintDirectiveName(const nm: AnsiString): Boolean; forward;
procedure SkipHintDirectives; forward;  { body in pasparser_decl.inc; the var-section and record-field skips CALL it above that body, which FPC's declaration order needs }
procedure ParseRecordMethodDecl(ci: Integer; isObjectType: Boolean; vis: Integer); forward;
var RecordMethodClassPrefix: Boolean = False;  { `class function` in a record/helper body }
procedure ParseRecordPropertyDecl(ci: Integer); forward;
function IsNodePChar(node: Integer): Boolean; forward;  { defined in ir.inc (included later) }
function IsNodePWideChar(node: Integer): Boolean; forward;  { ditto -- the wide sibling, and the Length operand dispatch asks both }
procedure ParseSubroutine; forward;
function NegWidensToInt64(tk: TTypeKind): Boolean; forward;  { FPC: unary minus yields Int64 for EVERY integer operand }
function ASTConstIntValue(node: Integer; var v: Int64; depth: Integer): Boolean; forward;  { ...except a CONSTANT, which FPC types by its folded VALUE }
procedure ParseGenericFunctionDef; forward;
procedure ParseOperatorDef; forward;
procedure ParseNestedRoutine; forward;
procedure FlushPendingNestedProcs; forward;
function ParseParallelFor: Integer; forward;

procedure LabelSpanOfTok(idx: Integer; var noff, nlen: Integer);
{ The source span that IDENTIFIES a goto label at token `idx`.

  Labels are matched by SPAN (TokSlicesMatch over TokChars), which works for an
  identifier label because the lexer copies every token's SVal into the char
  pool. A NUMERIC label -- `label 1; ... 1: ... goto 1` -- has no SVal at all:
  the lexer leaves SVal empty for tkInteger and puts the value in IVal, so its
  span is zero-length and every numeric label would match every other one.

  So synthesise the span from the VALUE. That has the side benefit of matching
  fpc's rule, which compares numeric labels numerically: `007` and `7` are the
  same label, and go through AIntToStr to the same digits here. }
var s: AnsiString; i: Integer;
begin
  if Tokens[idx].Kind = tkInteger then
  begin
    s := AIntToStr(Tokens[idx].IVal);
    if not TokCharFits(TokCharLen + Length(s)) then Error('token char pool overflow');
    noff := TokCharLen;
    nlen := Length(s);
    for i := 1 to Length(s) do
    begin
      TokChars[TokCharLen] := s[i];
      Inc(TokCharLen);
    end;
  end
  else
  begin
    noff := Tokens[idx].SOffset;
    nlen := Tokens[idx].SLen;
  end;
end;

{ GetTokenStrFromRaw moved up to lexer.inc (before its lexer.inc use) for FPC
  declaration-order; see there. }

{ ===== A ONE-CHARACTER LITERAL IS BOTH A CHAR AND A STRING =================

  In Pascal `'-'` is a Char AND a one-character string; the CONTEXT decides
  which. pxx parses it as an AN_INT_LIT tagged tyChar carrying the ORDINAL
  (pasparser_expr.inc's tkString arm, `Length(SVal) = 1`), so every context
  that wants the STRING has to say so and retag the node.

  That rule was open-coded in four places — the direct-call argument loop
  (pasparser_expr.inc), its byte-identical twin in the OVERLOADED-call loop
  (pasparser_stmt.inc), Val's first argument (pasparser_stmt.inc) and the
  assignment path (ir.inc) — and every copy knew about a different set of
  destinations. NONE of them knew about a PChar PARAMETER, so `StrCat(buf,
  '-')` passed the ORDINAL 45 where the pointer goes and the callee
  dereferenced address 45, while `StrCat(buf, '--')` one character longer was
  fine. Nothing in the source distinguishes the two, which is the cruellest
  shape-dependence there is: the program works until someone shortens a
  separator. bug-single-char-literal-as-pchar-argument-segfaults

  So: ONE node predicate, ONE retag, ONE parameter-side rule, and one argument
  walk the call-building sites ask instead of each rolling its own.
  devdocs/dev/normalise-dont-special-case.md }

{ The compile-time CHARACTER-constant node shape: a one-char literal, `#45`, a
  named `const Dash = '-'` folded to its ordinal, or `Chr(45)` folded the same
  way. A Char VARIABLE is deliberately NOT this — FPC refuses a char variable
  where a PChar is wanted, and there is no constant to materialise. }
function IsCharLitNode(node: Integer): Boolean;
begin
  IsCharLitNode := (node >= 0) and (ASTKind[node] = AN_INT_LIT) and
                   (IntToTypeKind(ASTTk[node]) = tyChar);
end;

{ Retag a character constant IN PLACE as the one-character string literal it
  also is. A no-op on anything else, so every caller may ask unconditionally.

  The span is normally already on the node: the tkString arm copies the
  token's, and `#45` arrives DECODED because the lexer stores a token's value
  in the char pool rather than its source text. A NAMED constant is the case
  that has none — `const Dash = '-'` folds to a bare ordinal with SLen = 0 —
  so synthesise the span from the ordinal, the same materialise-a-span move
  LabelSpanOfTok above makes for a numeric goto label. Without it `pv := Dash`
  segfaulted while `pv := '-'` and `pv := #45` were both already right, and a
  shape working in three spellings out of four is the tell that the SHAPE was
  unrecognised rather than the context broken. }
procedure EnsureCharLitSpan(node: Integer);
begin
  if not IsCharLitNode(node) then Exit;
  if ASTSLen[node] > 0 then Exit;
  if not TokCharFits(TokCharLen + 1) then Error('token char pool overflow');
  ASTSOffset[node] := TokCharLen;
  ASTSLen[node]    := 1;
  TokChars[TokCharLen] := Chr(Integer(ASTIVal[node]) and 255);
  Inc(TokCharLen);
end;

procedure RetagCharLitAsStr(node: Integer);
begin
  if not IsCharLitNode(node) then Exit;
  EnsureCharLitSpan(node);
  ASTKind[node] := AN_STR_LIT;
  ASTTk[node]   := Ord(tyString);
end;

{ Does parameter `pi` of Procs[cpi] want a character constant as the one-char
  STRING it also is? Two families, and they are exactly the two the argument
  marshalling already knows how to convert:

    * a FROZEN string parameter (tyString / ShortString / FixedString) — the
      rule that was already here, kept bit-for-bit so nothing that used to
      compile changes shape;

    * a POINTER parameter — PChar and friends. IRLowerCallArg gives a tyString
      argument bound to a pointer parameter the +8 length-prefix skip ("auto
      const char* marshalling"), i.e. the address of the NUL-terminated
      character data. That is precisely what FPC hands a PChar parameter for a
      character constant: measured against FPC 3.2.2, `'-'`, `#45`, a named
      `const Dash = '-'` and `Chr(45)` all print `-` through a PChar parameter,
      and only a char VARIABLE is refused.

  NOT by-ref or open-array (a literal cannot bind one), NOT untyped (that takes
  the ARGUMENT's address, whatever it is), NOT procedural, and NOT a variadic
  slot past ParamCount — a C `...` argument is promoted the way C promotes it,
  and FPC passes a Char there as an integer, so `%c` would break. }
function ParamTakesCharLitAsStr(cpi, pi: Integer): Boolean;
var tk: TTypeKind;
begin
  ParamTakesCharLitAsStr := False;
  if (cpi < 0) or (cpi >= ProcCount) then Exit;
  if (pi < 0) or (pi >= MAX_PROC_PARAMS) or (pi >= Procs[cpi].ParamCount) then Exit;
  { UNDECIDED. This means the parameter's OWN kind: for `array of string`
    the row holds tyString, so a Char literal at that slot is taken as a
    string on the strength of the ELEMENT. Not converted because the change
    is behavioural and no probe wants it yet. See the ticket's suspect list. }
  tk := ParamStoredKind(cpi, pi);
  if TypeIsFrozenString(tk) then
  begin
    ParamTakesCharLitAsStr := True;
    Exit;
  end;
  { AN ANSISTRING VALUE PARAMETER, for SPEED, not meaning: `P('>')` already
    produced the right string, but by storing the ordinal into a ShortString
    temp and converting that -- PXXStrFromLit, one heap block allocated,
    copied and freed per call -- where a string literal takes its static,
    never-freed block (EmitStaticLitHandle) and costs one `mov`. Measured
    2026-09-19: every NilPy `<`/`>` on variants goes through
    `PyOrdCheck(a, b, '>')`, and that allocation was one PXXAlloc per compare
    in lekkerzeilen's chart loop. Same value either way; a string ARGUMENT
    that is not a constant is untouched (only IsCharLitNode is retagged). }
  if (tk = tyAnsiString) and (not Procs[cpi].Params[pi].IsRef) and
     (not Procs[cpi].Params[pi].IsArray) and
     (not ProcParamUntyped[cpi * MAX_PROC_PARAMS + pi]) and
     (ProcParamProcSig[cpi * MAX_PROC_PARAMS + pi] < 0) then
  begin
    ParamTakesCharLitAsStr := True;
    Exit;
  end;
  ParamTakesCharLitAsStr :=
    (tk = tyPointer) and
    (not Procs[cpi].Params[pi].IsRef) and
    (not Procs[cpi].Params[pi].IsArray) and
    (not ProcParamUntyped[cpi * MAX_PROC_PARAMS + pi]) and
    (ProcParamProcSig[cpi * MAX_PROC_PARAMS + pi] < 0);
end;

{ ONE argument slot. Safe to call unconditionally — a no-op unless the argument
  really is a character constant and the parameter really wants the string. }
{ `SizeOf(<literal>)` — the width fpc gives a literal, which is decided by its
  VALUE and not by the type the expression parser would infer. tokIdx names the
  literal's token; negated says a `-` preceded it, which changes the answer
  (`-1` is a ShortInt at 1 byte, `-129` a SmallInt at 2).

  Every number here is measured against fpc 3.2.2; the table lives in
  test/test_sizeof_of_a_literal.pas, which is the spec. Two rows are traps:
  a real literal is SINGLE-typed for this purpose (4, not 8) even though it
  promotes to Double in arithmetic, and a string literal is its own
  `array[1..N] of Char`, so `SizeOf('abc')` is 3 rather than a handle's width.
  Both look harmless to get wrong and would be wrong everywhere.

  feature-p-sizeof-of-a-literal }
function SizeOfLiteralToken(tokIdx: Integer; negated: Boolean): Integer;
var v: Int64;
begin
  SizeOfLiteralToken := TARGET_PTR_SIZE;
  if (tokIdx < 0) or (tokIdx >= TokCount) then Exit;
  if Tokens[tokIdx].Kind = tkFloat then
  begin
    SizeOfLiteralToken := 4;   { Single }
    Exit;
  end;
  if Tokens[tokIdx].Kind = tkString then
  begin
    { the LENGTH; a zero-length literal is one byte, as fpc has it }
    if Tokens[tokIdx].SLen <= 1 then SizeOfLiteralToken := 1
    else SizeOfLiteralToken := Tokens[tokIdx].SLen;
    Exit;
  end;
  if (Tokens[tokIdx].Kind = tkTrue) or (Tokens[tokIdx].Kind = tkFalse) then
  begin
    SizeOfLiteralToken := 1;
    Exit;
  end;
  if Tokens[tokIdx].Kind = tkNil then Exit;   { pointer width }
  if Tokens[tokIdx].Kind <> tkInteger then Exit;
  v := Tokens[tokIdx].IVal;
  if negated then v := -v;
  { the smallest type that HOLDS it, signed or unsigned — which is why 128 and
    255 are one byte (Byte) and -129 is two (SmallInt) }
  if (v >= -128) and (v <= 255) then SizeOfLiteralToken := 1
  else if (v >= -32768) and (v <= 65535) then SizeOfLiteralToken := 2
  else if (v >= -2147483648) and (v <= 4294967295) then SizeOfLiteralToken := 4
  else SizeOfLiteralToken := 8;
end;

{ Stamp a folded Low/High bound with its array's INDEX type.

  The value was always right; only the type was missing, so `Low(c)` over
  `array['a'..'e']` printed 97 instead of 'a' and `Low(e)` over `array[TE]`
  printed 0 instead of eA. WriteLn picks the rendering off the node's type,
  which is the whole of the difference.

  idxTk = 0 means no index type was recorded -- an ordinary integer range, or a
  table slot nothing ever wrote -- and leaves the node exactly as the caller
  built it. That is what keeps every path this does NOT reach (params, record
  fields, the C frontend) answering what it answered before.

  An ENUM index reads back as tyInteger plus an ASTSemId, which is the same
  pair an enum-valued expression carries; there is no tyEnum to stamp.

  ONE function because both fold sites must move together: the type-name arm
  (Low(TC)) and the variable arm (Low(c)) disagreeing is worse than both being
  wrong, and that is exactly what the umbrella ticket warns about.
  bug-p-every-compile-time-intrinsic-hand-rolls-its-own-operand-parser }
procedure StampArrIdxType(node, idxTk, idxEnumId: Integer);
begin
  if (node < 0) or (idxTk = 0) then Exit;
  ASTTk[node] := idxTk;
  if (idxTk = Ord(tyInteger)) and (idxEnumId >= 0) then
    ASTSemId[node] := idxEnumId;
end;

{ Is High(...)/Low(...)'s operand an EXPRESSION rather than a name?

  CurTok sits just past the `(`. A NAME-shaped operand is `ident` optionally
  followed by `.field`, `^` and `[...]` runs — exactly what ParseLValueAST
  consumes — and those arms below carry the array and ordinal rules that an
  expression's static type cannot reproduce. Anything else at paren/bracket
  depth 0 means the operand is an expression: a literal, a parenthesised
  expression, or a name with an OPERATOR after it (`sh + 'x'`, which stopped the
  lvalue parser at `sh` and then died on the `+` with "unexpected token").

  Same shape as SizeOf's own szIsExpr scan a few hundred lines up, and for the
  same reason — dispatch, not replacement. It is not shared with that one
  because the two admit different things: SizeOf's scan accepts a builtin TYPE
  name run and refuses a subscript on a non-array, neither of which applies
  here. Two scans that answer differently on purpose are not one mechanism.
  bug-p-high-and-low-refuse-every-non-identifier-operand }
function HighLowOperandIsExpr: Boolean;
var i, depth: Integer;
begin
  HighLowOperandIsExpr := False;
  if (CurTok.Kind = tkString) or (CurTok.Kind = tkLParen) then
  begin
    HighLowOperandIsExpr := True;
    Exit;
  end;
  if CurTok.Kind <> tkIdent then Exit;   { the arms below give their own error }
  i := TokPos;                           { the token AFTER CurTok }
  depth := 0;
  while i < TokCount do
  begin
    if Tokens[i].Kind = tkLBrack then Inc(depth)
    else if Tokens[i].Kind = tkRBrack then Dec(depth)
    else if depth = 0 then
    begin
      if Tokens[i].Kind = tkRParen then Exit;   { name-shaped all the way }
      if not (Tokens[i].Kind in [tkIdent, tkDot, tkCaret]) then
      begin
        HighLowOperandIsExpr := True;
        Exit;
      end;
    end;
    Inc(i);
  end;
end;

procedure CoerceCharLitArg(cpi, pi, argNode: Integer);
begin
  if not ParamTakesCharLitAsStr(cpi, pi) then Exit;
  if IsCharLitNode(argNode) then
  begin
    RetagCharLitAsStr(argNode);
    Exit;
  end;
  { …and a character VALUE that is NOT a constant does not convert at all.
    FPC says so — "Incompatible type for arg no. 1: Got Char, expected PChar",
    for a `Char` variable and for `Chr(i)` alike — and the reason to say it here
    rather than let it through is that letting it through has no safe meaning:
    the ordinal is passed where a pointer is expected and the callee
    dereferences address 45. It COMPILED and SEGFAULTED, which is the worst of
    the three outcomes available.

    The constant case above is not an exception to FPC's rule, it IS FPC's rule:
    a character constant converts to a pointer to a NUL-terminated one-character
    string, a character variable does not convert.

    Pascal only. C's `f((char)x)` to a `char*` is the caller's business, and the
    Nil-Python frontend never builds this shape.

    AND IT IS ABOUT A POINTER PARAMETER, WHICH IS THE HALF THE MESSAGE NAMES.
    ParamTakesCharLitAsStr answers True for a FROZEN-STRING parameter as well,
    and there `fpc refuses this too` is simply false: measured 2026-09-06,
    `procedure sst(st: string[4])` fed a `Char` VARIABLE prints `sst=[Q] len=1`
    under fpc 3.2.2. A Char converts to a one-character string, it does not
    convert to a pointer -- two different questions that this one predicate
    answers for both. So refuse only where the destination is the pointer, and
    let the frozen-string destination fall through to the ordinary conversion.
    (Spelled as `= tyPointer` rather than `not frozen` since the AnsiString arm
    joined ParamTakesCharLitAsStr: a Char variable to an AnsiString parameter is
    the ordinary conversion too.)
    A static `array of Char` argument has the same tyChar tag on its node (the
    element kind is what the identifier carries), so this refusal was also the
    thing standing in front of `array[1..4] of Char` -> `string[4]`, which fpc
    takes and tarray3.pp exercises four times. }
  if (argNode >= 0) and (IntToTypeKind(ASTTk[argNode]) = tyChar) and
     (cpi >= 0) and (cpi < ProcCount) and
     (pi >= 0) and (pi < Procs[cpi].ParamCount) and
     (ParamStoredKind(cpi, pi) = tyPointer) and
     (not ASTNodeIsWholeArray(argNode)) and   { an array of Char does decay }
     (ASTCharArrayCap(argNode) < 0) and       { a field, a row, p^ as well }
     (not CProgramMode) and (not PyExprMode) then
    Error('argument type: a Char VALUE is not a PChar — only a character '
          + 'CONSTANT converts (fpc refuses this too)');
end;

{ The whole AN_ARG chain of a call whose callee is already resolved. Call it
  AFTER overload selection: retagging earlier would change what the match sees,
  and the match must keep reading the argument as the Char it also is (that is
  how `Ov('-')` picks the PChar overload over the Integer one at all). }
function FrozenStringTemp(node: Integer; tk: TTypeKind; cap: Integer): Integer;
{ `node`, a string, character or PChar, stored into a temporary string[cap] and
  read back from it. No cap (0) is a plain ShortString. }
var t: Integer;
begin
  if IsNodePChar(node) then node := WrapPCharToString(node)
  else if IntToTypeKind(ASTTk[node]) = tyWideChar then node := WrapWideCharToUTF8(node);
  if cap <= 0 then cap := 255;
  LastTypeStrCap := cap;
  t := AllocVar('', tk);
  Result := AllocNode(AN_COMMA);
  ASTLeft[Result] := GenMakeAssign(GenMakeIdent(t, tk), node);
  ASTRight[Result] := GenMakeIdent(t, tk);
  ASTTk[Result] := Ord(tk);
end;

function ImplicitOpArgNode(cpi, slot, node: Integer): Integer; forward;

function OpConvertOperands(op: Integer; var left, right: Integer): Boolean;
{ `p + 5`, `5 + p`, `p = 5` with an operator over two records and an implicit
  `operator :=` from the scalar: the scalar operand is converted first, as a call
  argument is. It was handed over raw, as if it were the record.
  bug-p-a-scalar-operand-of-a-record-operator-is-not-converted }
var i, pi, slot, n, lTk, rTk, recId: Integer;
begin
  Result := False;
  if CProgramMode or PyExprMode or (left < 0) or (right < 0) then Exit;
  lTk := ASTTk[left]; rTk := ASTTk[right];
  if (lTk = Ord(tyRecord)) = (rTk = Ord(tyRecord)) then Exit;
  if TkIsRecordOrClass(lTk) and TkIsRecordOrClass(rTk) then Exit;
  i := FindOpOverload2(op, lTk, OperandRecOfNode(left), rTk, OperandRecOfNode(right));
  if lTk = Ord(tyRecord) then
  begin
    slot := 1; n := right; recId := OperandRecOfNode(left);
    { an operator for exactly this pair needs nothing }
    if (i >= 0) and (Procs[i].Params[1].TypeKind <> tyRecord) then Exit;
  end
  else
  begin
    slot := 0; n := left; recId := OperandRecOfNode(right);
    if i >= 0 then Exit;
  end;
  for i := 0 to OvrlCount - 1 do
    if OvrlOpKind[i] = op then
    begin
      pi := OvrlProcIdx[i];
      if Procs[pi].ParamCount <> 2 then Continue;
      if (Procs[pi].Params[1 - slot].TypeKind <> tyRecord) or
         (ProcParamRecId[pi * MAX_PROC_PARAMS + 1 - slot] <> recId) then Continue;
      if ParamImplicitOpForRec(pi, slot, IntToTypeKind(ASTTk[n]), REC_NONE) < 0 then Continue;
      n := ImplicitOpArgNode(pi, slot, n);
      if slot = 1 then right := n else left := n;
      Result := True;
      Exit;
    end;
end;

function ImplicitOpArgNode(cpi, slot, node: Integer): Integer;
{ A scalar argument to a record parameter goes through the user implicit
  conversion operator that let the overload choice accept it (MatchProcCall's
  Phase 2d for a free call, the method probe for a method): the argument
  becomes the operator's call, as `c := l` does. `slot` is the PARAMETER
  slot, so a method passes its Self-counting index. Returns the node to use.
  At PARSE time, in every argument loop, and not in ir.inc's argument funnel:
  an operator call built during lowering came back with the high half of its
  Int64 field zero (`b.show(l)`, l = -42, read 4294967254), while the same
  node built here is right.
  feature-p-an-implicit-conversion-operator-applies-to-a-call-argument }
var opPi, opArg, opCall, aRec: Integer; aTk: TTypeKind;
begin
  if DelphiMode and not ParamWantsProcValue(cpi, slot) then node := ProcValueCalled(node);
  { a WideChar to a string[N] one }
  if IsPascalFrontend and (node >= 0) and (IntToTypeKind(ASTTk[node]) = tyWideChar) and
     (cpi >= 0) and (cpi < ProcCount) and (slot >= 0) and (slot < Procs[cpi].ParamCount) and
     (slot < MAX_PROC_PARAMS) and TypeIsFrozenString(Procs[cpi].Params[slot].TypeKind) and
     (not Procs[cpi].Params[slot].IsArray) then
  begin
    ImplicitOpArgNode := WrapWideCharToUTF8(node);
    Exit;
  end;
  { a PChar to a string parameter, whatever expression it is }
  if IsPascalFrontend and (cpi >= 0) and (cpi < ProcCount) and (slot >= 0) and
     (slot < Procs[cpi].ParamCount) and (slot < MAX_PROC_PARAMS) and IsNodePChar(node) and
     (not Procs[cpi].Params[slot].IsArray) and (not Procs[cpi].Params[slot].IsRef) and
     (not ProcParamUntyped[cpi * MAX_PROC_PARAMS + slot]) and
     (TypeIsFrozenString(Procs[cpi].Params[slot].TypeKind) or
      (Procs[cpi].Params[slot].TypeKind = tyAnsiString)) then
  begin
    ImplicitOpArgNode := WrapPCharToString(node);
    Exit;
  end;
  Result := node;
  if (node < 0) or CProgramMode or PyExprMode then Exit;
  { After selection the channels are cleared, so a record or class source's
    id is asked of the node itself -- only for those, since this runs on
    every argument. }
  aTk := IntToTypeKind(ASTTk[node]);
  aRec := REC_NONE;
  if (aTk = tyRecord) or (aTk = tyClass) then aRec := ResolveNodeRec(node);
  opPi := ParamImplicitOpForRec(cpi, slot, aTk, aRec);
  if (opPi < 0) and (aTk = tyPointer) and IsNodePChar(node) then
  begin
    opPi := ParamImplicitOpForRec(cpi, slot, tyAnsiString, REC_NONE);
    if opPi >= 0 then node := WrapPCharToString(node);
  end;
  if opPi < 0 then Exit;
  opArg := AllocNode(AN_ARG);
  ASTLeft[opArg] := node;
  opCall := AllocNode(AN_CALL);
  ASTIVal[opCall] := opPi;
  ASTTk[opCall] := Ord(Procs[opPi].RetType);
  ASTLeft[opCall] := opArg;
  Result := opCall;
end;

procedure CoerceCharLitArgs(cpi, argsHead: Integer);
var a, i: Integer;
begin
  if (cpi < 0) or (argsHead < 0) then Exit;
  a := argsHead;
  i := 0;
  while (a >= 0) and (i < MAX_PROC_PARAMS) do
  begin
    ASTLeft[a] := ImplicitOpArgNode(cpi, i, ASTLeft[a]);
    CoerceCharLitArg(cpi, i, ASTLeft[a]);
    a := ASTRight[a];
    Inc(i);
  end;
end;

function DeclHeaderEnd(a: Integer): Integer;
{ the `;` that ends the routine header whose tokens after the name start at a }
var depth: Integer;
begin
  depth := 0;
  while (a < TokCount) and ((depth > 0) or (Tokens[a].Kind <> tkSemicolon)) and (Tokens[a].Kind <> tkEOF) do
  begin
    if Tokens[a].Kind = tkLParen then Inc(depth)
    else if Tokens[a].Kind = tkRParen then Dec(depth);
    Inc(a);
  end;
  DeclHeaderEnd := a;
end;

procedure NoteDeclHeader(const nm: AnsiString);
{ mode Delphi: keep the header of the routine nm being DECLARED, CurTok being
  the first token behind its name; an empty one is kept as such.
  feature-p-a-delphi-body-may-leave-its-header-out }
var a, b: Integer;
begin
  if not DelphiMode then Exit;
  a := TokPos - 1;
  b := DeclHeaderEnd(a);
  if DeclHdrCount >= Length(DeclHdrName) then
  begin
    SetLength(DeclHdrName, DeclHdrCount * 2 + 64);
    SetLength(DeclHdrUnit, DeclHdrCount * 2 + 64);
    SetLength(DeclHdrStart, DeclHdrCount * 2 + 64);
    SetLength(DeclHdrLen, DeclHdrCount * 2 + 64);
  end;
  DeclHdrName[DeclHdrCount] := nm;
  DeclHdrUnit[DeclHdrCount] := CurrentUnitIdx;
  DeclHdrStart[DeclHdrCount] := DeclHdrTokCount;
  DeclHdrLen[DeclHdrCount] := b - a;
  Inc(DeclHdrCount);
  if DeclHdrTokCount + b - a > Length(DeclHdrToks) then SetLength(DeclHdrToks, (DeclHdrTokCount + b - a) * 2 + 256);
  while a < b do
  begin
    DeclHdrToks[DeclHdrTokCount] := Tokens[a];
    Inc(DeclHdrTokCount);
    Inc(a);
  end;
end;

procedure FillDeclHeader(const nm: AnsiString);
{ mode Delphi: the body of nm has no header (CurTok is the `;`): splice the
  declared one in. Not for an overloaded name, whose bodies must say which. }
var i, k, found: Integer; toks: array of TRawToken;
begin
  if (not DelphiMode) or (CurTok.Kind <> tkSemicolon) then Exit;
  if Tokens[TokPos].Kind = tkOverload then Exit;
  found := -1;
  for i := DeclHdrCount - 1 downto 0 do
    if (DeclHdrUnit[i] = CurrentUnitIdx) and CaseEqual(DeclHdrName[i], nm) then
    begin
      { twice the same declaration, by two passes over it, is one }
      if found >= 0 then
        if (DeclHdrLen[i] <> DeclHdrLen[found]) or (DeclHdrLen[i] = 0) or
           (DeclHdrToks[DeclHdrStart[i]].SOffset <> DeclHdrToks[DeclHdrStart[found]].SOffset) or
           (DeclHdrToks[DeclHdrStart[i] + DeclHdrLen[i] - 1].SOffset <> DeclHdrToks[DeclHdrStart[found] + DeclHdrLen[i] - 1].SOffset) then Exit;
      found := i;
    end;
  if found < 0 then Exit;
  if DeclHdrLen[found] = 0 then Exit;
  SetLength(toks, DeclHdrLen[found]);
  for k := 0 to DeclHdrLen[found] - 1 do
  begin
    toks[k] := DeclHdrToks[DeclHdrStart[found] + k];
    toks[k].Line := CurTok.Line;
  end;
  InsertTokens(TokPos - 1, toks, DeclHdrLen[found]);
  Dec(TokPos);
  Next;
end;

function PackedIsBit: Boolean;
{ CurTok is `packed` or `bitpacked`: is it the second }
begin
  PackedIsBit := Tokens[TokPos - 1].SLen = 9;
end;

procedure RefuseBitPackedArray;
begin
  if PackedIsBit then Error('bitpacked arrays are not supported (bitpacked records are)');
end;

function PackedBitsOf(tk: TTypeKind; sem: Integer; var zext: Boolean): Integer;
{ the width in bits of an ordinal field of a bitpacked record whose type
  ParseTypeKind has just read; -1 = no ordinal: whole bytes }
var lo, hi, v: Int64; i, b: Integer;
begin
  zext := False;
  PackedBitsOf := -1;
  if not (tk in [tyBoolean, tyChar, tyInt8, tyUInt8, tyInt16, tyUInt16, tyInt32, tyUInt32, tyInteger,
                 tyInt64, tyUInt64, tyNativeInt, tyNativeUInt, tyWideChar]) then Exit;
  if tk = tyBoolean then begin zext := True; PackedBitsOf := 1; Exit; end;
  if LastTypeIsSub then begin lo := LastTypeSubLo; hi := LastTypeSubHi; end
  else if (sem >= 0) and SemKindMatches(tk, sem) and (sem < EnumTypeCount) then
  begin
    lo := 0; hi := 0;
    for i := EnumTypeValBase[sem] to EnumTypeValBase[sem] + EnumTypeValCount[sem] - 1 do
    begin
      if EnumValOrd[i] < lo then lo := EnumValOrd[i];
      if EnumValOrd[i] > hi then hi := EnumValOrd[i];
    end;
  end
  else
  begin
    zext := not (tk in [tyInt8, tyInt16, tyInt32, tyInteger, tyInt64, tyNativeInt]);
    PackedBitsOf := TypeSlotSize(tk) * 8;
    Exit;
  end;
  zext := lo >= 0;
  v := hi;
  if lo < 0 then
    if -(lo + 1) > hi then v := -(lo + 1);
  b := 0;
  while v > 0 do begin Inc(b); v := v shr 1; end;
  if lo < 0 then Inc(b);
  if b < 1 then b := 1;
  PackedBitsOf := b;
end;

function PlaceBitField(var curOff: Integer; width: Integer; var shift, bytes: Integer): Integer;
{ the next width bits of a bitpacked record that has taken curOff bytes less
  BitPackSpare bits: the byte offset of the unit to access them by, the shift
  in it and its size. An aligned unit when there is one. }
var pos, base: Integer;
begin
  pos := curOff * 8 - BitPackSpare;
  curOff := (pos + width + 7) div 8;
  BitPackSpare := curOff * 8 - (pos + width);
  bytes := 1;
  while bytes <= 8 do
  begin
    base := pos div 8;
    base := base - base mod bytes;
    if pos + width <= (base + bytes) * 8 then
    begin
      shift := pos - base * 8;
      PlaceBitField := base;
      Exit;
    end;
    bytes := bytes * 2;
  end;
  bytes := 4;
  base := pos div 8;
  if pos + width > (base + 4) * 8 then bytes := 8;
  if pos + width > (base + 8) * 8 then
    Error('bitpacked record: a field of ' + AIntToStr(width) + ' bits at bit ' + AIntToStr(pos) +
          ' spans more than 8 bytes, which is not supported');
  shift := pos - base * 8;
  PlaceBitField := base;
end;

procedure FitBitUnits(ci, size: Integer);
{ no access unit may reach past the end of the finished record when it can start
  earlier. (A 3-byte record with a field over all 3 bytes keeps a 4-byte unit.) }
var i, d: Integer;
begin
  for i := UClsFBase[ci] to UClsFBase[ci] + UClsFCount[ci] - 1 do
    if UFldBitWidth[i] > 0 then
    begin
      d := UFldOff_[i] + UFldBitBytes[i] - size;
      if d > UFldOff_[i] then d := UFldOff_[i];
      if d > 0 then
        if UFldBitShift[i] + d * 8 + UFldBitWidth[i] <= UFldBitBytes[i] * 8 then
        begin
          UFldOff_[i] := UFldOff_[i] - d;
          UFldBitShift[i] := UFldBitShift[i] + d * 8;
        end;
    end;
end;

function PackedFieldBits(k: Integer): Integer;
{ tokens at k: `( v . f . g )`: the width of a bit-packed field, else 0 }
var sym, rec, fi: Integer; nm: AnsiString;
begin
  PackedFieldBits := 0;
  if (k + 4 >= TokCount) or (Tokens[k].Kind <> tkLParen) or (Tokens[k + 1].Kind <> tkIdent) then Exit;
  sym := FindSym(GetTokenStr(k + 1));
  if sym < 0 then Exit;
  if Syms[sym].TypeKind <> tyRecord then Exit;
  rec := Syms[sym].RecName;
  k := k + 2;
  fi := -1;
  while (k + 1 < TokCount) and (Tokens[k].Kind = tkDot) and (Tokens[k + 1].Kind = tkIdent) do
  begin
    if rec < REC_UCLASS_BASE then Exit;
    nm := GetTokenStr(k + 1);
    fi := FindUField(rec - REC_UCLASS_BASE, nm);
    if fi < 0 then Exit;
    rec := UFldRec_[fi];
    k := k + 2;
  end;
  if (fi >= 0) and (Tokens[k].Kind = tkRParen) then PackedFieldBits := UFldBitWidth[fi];
end;
