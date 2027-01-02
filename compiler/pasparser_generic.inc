{ ===== pasparser_generic.inc — Pascal frontend: generics =====================

  Carved out of pasparser_*.inc, byte-for-byte, by
  refactor-a-carve-out-plexer-pparser-so-p-owns-its-own-files.

  Owned by Track P (Pascal frontend). Included from compiler.pas at exactly the
  point it used to occupy, so include ORDER is unchanged — that is what makes
  the carve-out provable by the self-host fixedpoint rather than by reading it.

  Contents: `generic` templates and `specialize` in both the FPC and the Delphi
  spellings, the token-stream re-parse that instantiates a template, nested
  specializations (a template naming another template with the enclosing
  template's own type parameters), generic FUNCTIONS, and the buffered
  generic-method bodies flushed when a class specialization closes.

  DO NOT factor anything here into a shared helper with pyparser.inc/cparser.inc.
  What is shared between frontends is the AST and the IR, never the parser:
  devdocs/dev/the-substrate-is-ast-and-ir-not-the-parser.md }

{ ---- nested generic specializations ---------------------------------------

  A template body may name ANOTHER template using the ENCLOSING template's own
  type parameters — as a base class (`generic TDer<T> = class(specialize
  TBase<T>)`), as a field type, anywhere a type may appear. The
  concrete-argument form written inside a template (`specialize TBase<Integer>`)
  already resolves: DelphiRewriteGenericUses sweeps the token stream before the
  enclosing template captures it, mints `TBase$Integer` and inserts the alias
  declaration. The PARAMETER form cannot resolve there — `TBase$T` is not a
  type, and what T is only becomes known when the enclosing template is
  specialized.

  So it resolves at that moment instead. Before streaming TDer<Integer>'s body,
  ParseSpecialization walks the template tokens for `specialize NAME<args>`
  groups, maps each argument through the substitution it is about to apply, and
  mints the same alias name the concrete path would have. If that specialization
  does not exist yet, TDer<Integer> cannot be bound — a parent must exist before
  its child — so the declaration is DEFERRED: emit `TBase$Integer = specialize
  TBase<Integer>;` and then a fresh copy of the declaration we were in the
  middle of, and hand control back to the type-section loop. It parses the
  prerequisite (which defers again if IT nests, so a chain unwinds), then
  re-parses ours, which now finds the alias registered and proceeds. Termination
  is by construction: the retry mints the identical name and finds it.

  Once the prerequisites exist, SpecializeStream collapses each group to the
  single alias identifier, so the body it inserts speaks the ordinary
  non-generic surface the rest of the parser already understands.

  ONE mechanism, both surfaces: the mode-Delphi spelling `TBase<T>` is rewritten
  to `specialize TBase<T>` by DelphiRewriteGenericUses rather than given a
  resolver of its own. }

{ Advance k past any hint directives (`deprecated ['msg']`, `platform`,
  `experimental`, `library`, `unimplemented`) sitting at token index k.

  The token-index twin of pasparser_decl.inc's SkipHintDirectives, which walks
  CurTok and so cannot be used by the template capture -- that capture scans the
  Tokens[] array ahead of the parser. Both consult IsHintDirectiveName, which is
  the point: that function exists so the list lives in ONE place, and a
  hand-rolled copy here would be the drift it was written to prevent.

  Written as a helper rather than inline because the capture needs it at TWO
  terminators (the `end`-counted body and the bodyless form) and the file
  already carries a scar from the alternative -- the `abstract`/`sealed` skip
  next to the bodyless test is a hand-rolled copy of CollectNestedTypeNames'
  skip, and its own comment calls that out as "one decision, two hand-rolled
  copies". Three would not have been better than two.
  bug-p-a-hint-directive-on-a-generic-type-is-a-parse-error }
procedure SkipHintDirectiveToks(var k: Integer);
begin
  while (k < TokCount) and (Tokens[k].Kind = tkIdent) and
        IsHintDirectiveName(GetTokenStr(k)) do
  begin
    if TokenCaseEqual(k, 'deprecated') then
    begin
      Inc(k);
      if (k < TokCount) and (Tokens[k].Kind = tkString) then Inc(k);
    end
    else
      Inc(k);
  end;
end;

{ Is the token at k, or the first token after any hint directives there, a ';'?

  Four lookaheads in this compiler ask "is the next token a ';'" to recognise a
  declaration that ends right here, and a hint directive sits exactly where they
  look. Each one answered NO and fell through to a different branch -- and
  falling through is why this was expensive: `TAlias = TBase deprecated;` did not
  error, it registered TAlias as a SCALAR through RegisterGeneralAlias, so
  `var a: TAlias` compiled and only `TAlias.Create` said anything, and what it
  said was `undefined variable`. A lookahead that fails open does not announce
  itself.
  bug-p-a-hint-directive-defeats-the-declaration-ends-here-lookahead }
function TokAfterHintsIsSemicolon(k: Integer): Boolean;
begin
  SkipHintDirectiveToks(k);
  TokAfterHintsIsSemicolon := (k >= TokCount) or (Tokens[k].Kind = tkSemicolon);
end;

function FindSpecialization(const nm: AnsiString): Integer;
{ VISIBILITY-AWARE, and it has to be. The table is one flat global list, but a
  specialization is not a global fact: SpecializeStream declares an ordinary
  class or record under `nm` in whatever unit is being parsed, and that
  declaration obeys the same one-hop uses rule as every other type. So a row
  written by a unit this scope cannot see is not an answer — reporting it made
  the caller skip the declaration as "already declared" and the very next line,
  `var lt: T;`, then failed with `unknown type` (tgeneric96: two units each
  writing `T = specialize TTest<LongInt>;`, neither using the other).
  Last visible row wins, matching FindUClass's rule that the later unit hides
  the earlier one.

  ...AND SECTION-AWARE, for the same reason one level finer. A specialization
  minted at a unit's IMPLEMENTATION `uses` clause is that unit's own business,
  and the class it declares is already refused to importers by FindUClass. This
  had only the UNIT half of the answer, so the two checks disagreed about one
  declaration -- and that is worse than either rule alone: ParseSpecialization's
  "an exact re-statement is a no-op" shortcut fired on a row the type lookup
  would then not accept, so the importer's OWN declaration was never emitted and
  its `var b: TBox<Integer>` answered `unknown type: TBox$Integer`. A visibility
  question must be asked once.
  bug-p-a-specialization-minted-in-a-units-implementation-is-seen-by-the-importers-duplicate-test

  ...AND ROUTINE-AWARE, which is that same rule one level finer again and was
  the third absent copy. A specialization declared in a routine's `type` section
  declares its class through SpecializeStream like any other, and since
  0221a024a that class is scoped to the routine by UClsOwnerProc. This row was
  still global, so the two halves disagreed in the direction that REFUSES legal
  code: two sibling routines each writing `type TBoxRec = specialize
  TBox<TRec>` over one global TRec had the second consumed as an
  already-declared no-op, against a class only the FIRST routine can see, and
  its own `var b: TBoxRec` then answered `unknown type: TBoxRec`.
  bug-p-a-specializations-concrete-argument-is-keyed-by-its-spelling-so-two-scopes-types-collide }
var i: Integer;
begin
  Result := -1;
  for i := 0 to SpecializationCount - 1 do
    if CaseEqual(Specializations[i].Name, nm) and
       DeclVisibleSect(SpecUnitIdx[i], SpecDeclImpl[i], IMPLTAB_SPEC, i) and
       ScopeReachesProc(SpecOwnerProc[i]) then
      Result := i;
end;

{ The unit that DECLARED the template a specialization was minted from, or -1
  when `nm` does not name a specialization.

  Asked by ParseSubroutine when it is about to parse a method body whose owning
  class is a specialization: the body's tokens were copied from the template and
  spliced here, but they belong to the unit they were written in, and that is
  the unit whose implementation section they must be able to see.

  Goes through SpecTemplateIdx rather than matching Specializations[].Name
  against Templates[].Name, because a name is not an identity — two files may
  each declare a `TBox<T>` and both mint `TBox$Integer`, which is the bug
  SpecTemplateIdx exists to fix. Reading the name back here would reintroduce it
  one level down, and it would pick the WRONG UNIT, which is exactly the kind of
  wrong answer this function is being added to prevent. }
procedure NoteGFSpecBodyUnit(const specName: AnsiString; unitIdx: Integer);
{ Remember that the routine about to be spliced under `specName` is a generic
  ROUTINE's body copied out of `unitIdx`, so ParseSubroutine can parse it AS
  that unit -- the rule specialized METHOD bodies have had since
  bug-p-a-generic-template-body-resolves-its-symbols-at-the-specialization-site.

  Last write wins, and re-specializing the same name is a re-statement of the
  same fact, so a repeat is an update rather than a new row. }
var i: Integer;
begin
  for i := 0 to GFSpecBodyCount - 1 do
    if CaseEqual(GFSpecBodyName[i], specName) then
    begin
      GFSpecBodyUnit[i] := unitIdx;
      Exit;
    end;
  if GFSpecBodyCount >= MAX_SPECIALIZATIONS then Exit;   { advisory table; losing a row costs the old scope, never correctness of the parse }
  GFSpecBodyName[GFSpecBodyCount] := specName;
  GFSpecBodyUnit[GFSpecBodyCount] := unitIdx;
  Inc(GFSpecBodyCount);
end;

function GFSpecBodyDeclUnit(const specName: AnsiString; var found: Boolean): Integer;
{ The declaring unit NoteGFSpecBodyUnit recorded for this spliced routine name,
  with `found` separating "no row" from a row whose unit is legitimately -1 (a
  generic routine declared by the main program, which is most of them). }
var i: Integer;
begin
  GFSpecBodyDeclUnit := -1;
  found := False;
  for i := 0 to GFSpecBodyCount - 1 do
    if CaseEqual(GFSpecBodyName[i], specName) then
    begin
      GFSpecBodyDeclUnit := GFSpecBodyUnit[i];
      found := True;
      Exit;
    end;
end;

function SpecTemplateDeclUnit(const nm: AnsiString): Integer;
var si, ti: Integer;
begin
  Result := -1;
  si := FindSpecialization(nm);
  if si < 0 then Exit;
  ti := SpecTemplateIdx[si];
  if (ti < 0) or (ti >= TemplateCount) then Exit;
  Result := TemplateUnitIdx[ti];
end;

function EnumOfClassTemplate(eid, ci: Integer): Boolean;
{ Is enumeration eid the nested one of the generic that class ci, a class
  around it or an ancestor is made from? Such an enumeration is lifted out of
  the class as `Template$TE$..`, for all specializations at once.
  bug-p-a-class-constant-of-a-generic-from-another-unit-is-not-found }
var si: Integer; full, t, nm: AnsiString;
begin
  Result := False;
  full := GetTokenStrFromRaw(EnumTypeNOff[eid], EnumTypeNLen[eid]);
  if Pos('$', full) <= 1 then Exit;
  t := Copy(full, 1, Pos('$', full) - 1);
  while (ci >= 0) and not Result do
  begin
    { every row of the name: one made in an implementation section is hidden
      from the unit whose body this is }
    nm := GetTokenStrFromRaw(UClsNOff[ci], UClsNLen[ci]);
    for si := 0 to SpecializationCount - 1 do
      if (SpecTemplateIdx[si] >= 0) and (SpecTemplateIdx[si] < TemplateCount) and
         CaseEqual(Specializations[si].Name, nm) and
         CaseEqual(Templates[SpecTemplateIdx[si]].Name, t) then Result := True;
    if UClsEnclosingCi[ci] >= 0 then ci := UClsEnclosingCi[ci]
    else ci := UClsParent[ci];
  end;
end;

{ SpecTemplateDeclUnit for the class row ci. The second `TL` nested in a class
  is registered as `TOwner.TL`, a name no specialization has; and a class nested
  in a specialization has the template's unit too.
  bug-p-a-second-specialization-with-a-nested-list-type-mixes-two-records }
function SpecClassDeclUnit(ci: Integer): Integer;
var i: Integer; nm: AnsiString;
begin
  Result := -1;
  while (ci >= 0) and (Result < 0) do
  begin
    nm := GetTokenStrFromRaw(UClsNOff[ci], UClsNLen[ci]);
    if UClsEnclosingCi[ci] >= 0 then
    begin
      nm := LastDotName(nm);
      for i := 0 to SpecializationCount - 1 do
        if (SpecEnclCi[i] = UClsEnclosingCi[ci]) and (SpecTemplateIdx[i] >= 0) and
           CaseEqual(Specializations[i].Name, nm) then
          Result := TemplateUnitIdx[SpecTemplateIdx[i]];
    end
    else Result := SpecTemplateDeclUnit(nm);
    ci := UClsEnclosingCi[ci];
  end;
end;

function ClassHomeUnit(ci: Integer): Integer;
{ the unit that class ci's source is in: its template's for a specialization,
  also for one that cannot be named from here }
var i: Integer; nm: AnsiString;
begin
  Result := SpecClassDeclUnit(ci);
  if Result >= 0 then Exit;
  nm := GetTokenStrFromRaw(UClsNOff[ci], UClsNLen[ci]);
  for i := SpecializationCount - 1 downto 0 do
    if (SpecTemplateIdx[i] >= 0) and (SpecTemplateIdx[i] < TemplateCount) and
       CaseEqual(Specializations[i].Name, nm) then
    begin
      Result := TemplateUnitIdx[SpecTemplateIdx[i]];
      Exit;
    end;
  Result := UClsUnitIdx[ci];
end;

{ ---- HOISTING a template's own nested types --------------------------------

  `TDict<TKey,TVal>` declaring `type TPair = record K: TKey; V: TVal; end;` and
  then using `specialize TEnum<TPair>` inside its own body. `TPair` names
  something that exists only inside a specialization of TDict, so the group
  cannot be minted concretely -- that half is fixed, and the group is correctly
  deferred to the nested-prerequisite path. The prerequisite is then emitted at
  the TOP LEVEL as `TEnum$TPair = specialize TEnum<TPair>`, where `TPair` does
  not exist.

  ROUTE, chosen after hand-compiling both desugarings rather than reasoning about
  them. The obvious repair -- name it in qualified form,
  `specialize TEnum<TDict$Integer$LongInt.TPair>` -- is IMPOSSIBLE, and not
  because pxx cannot parse it (it can, since
  bug-p-a-qualified-type-name-cannot-be-a-generic-argument). It needs three
  declarations in a cycle: the alias needs the specialized class declared, that
  class body names the TEnum prerequisite, and the prerequisite needs the alias.
  FPC rejects the hand-written desugaring too, so there is no order to find.

  So HOIST instead. The nested type is lifted to its own top-level declaration
  with the substitution applied, and the declaration left behind in the class body
  becomes an ALIAS to it:

    TDict$I$L$TPair = record K: Integer; V: LongInt; end;
    TEnum$TDict$I$L$TPair = specialize TEnum<TDict$I$L$TPair>;
    TDict$I$L = class
    type TPair = TDict$I$L$TPair;              <- alias, NOT a second copy
      ...
    end;

  Each line names only what precedes it.

  AN ALIAS AND NOT A COPY, which is the load-bearing half. Emitting a top-level
  duplicate of the record and leaving the in-class declaration alone is easier and
  is wrong: the two would be structurally identical but DISTINCT types, so `d.P`
  would have one and the specialization's result the other, and assigning between
  them fails. That is a silent-shaped defect, so the rewrite of the in-body
  declaration is the part to get right.

  ONLY WHAT IS ACTUALLY USED AS A GENERIC ARGUMENT IS HOISTED. Hoisting every
  nested type of every specialization would rewrite programs that work today --
  test_generic_nested_type_identity and test_generic_nested_type_field_name are
  both nested-type programs with no generic-argument use in sight -- so the
  trigger is the argument, not the declaration. A template with nested types and
  no such use produces byte-identical output to before. }

{ 32 held while the candidate set was ONE class body. It now spans a class and
  every ancestor it passes its parameters through to, and rtl-generics chains
  are four deep with several nested types a rung. The overflow is SILENT -- the
  scan simply stops recording -- and a dropped candidate degrades to the
  pre-fix `unknown type`, so it fails in the safe direction but with a
  diagnostic that points nowhere near the cap. }
const MAX_HOISTED_NESTED = 96;
var
  { in-body name, e.g. TPair }
  HoistName  : array[0..MAX_HOISTED_NESTED-1] of AnsiString;
  { the top-level name it is lifted to, e.g. TDict$Integer$LongInt$TPair }
  HoistFull  : array[0..MAX_HOISTED_NESTED-1] of AnsiString;
  { ABSOLUTE TemplateTokens indices of the declaration RHS, both inclusive }
  HoistStart : array[0..MAX_HOISTED_NESTED-1] of Integer;
  HoistEnd   : array[0..MAX_HOISTED_NESTED-1] of Integer;
  { set when some generic argument in the body actually named it }
  HoistUsed  : array[0..MAX_HOISTED_NESTED-1] of Boolean;
  HoistCount : Integer;
  { False while the hoisted RHS is itself being substituted, so the replacement
    hook below does not eat its own body }
  HoistActive: Boolean;
  { Every hoisted declaration ALREADY emitted, for the whole compilation.

    Without this the fix does not terminate. Emitting the hoists takes the
    DEFERRAL path, which re-emits `TE = specialize TDict<...>` behind them; the
    re-parse runs CollectHoistCandidates again, NestedSpecArg marks the same
    candidate used again, and it defers again -- redeclaring the hoisted type
    every round until the deferral counter calls it a cycle. The re-parse must
    still SEE the candidate as used, because the class body streaming needs it to
    collapse the in-body RHS to an alias; what it must not do is emit it twice.
    So "used" and "still to emit" are separate questions, and this answers the
    second. }
  HoistEmitted     : array[0..MAX_HOISTED_NESTED*8-1] of AnsiString;
  HoistEmittedCount: Integer;

{ Has this hoisted declaration already been written into the stream? }
function HoistAlreadyEmitted(const nm: AnsiString): Boolean;
var k: Integer;
begin
  HoistAlreadyEmitted := False;
  for k := 0 to HoistEmittedCount - 1 do
    if CaseEqual(HoistEmitted[k], nm) then HoistAlreadyEmitted := True;
end;

{ The hoisted name for an in-body nested type, or '' when the name is not one.
  Marks it used, which is what makes it hoisted at all. }
{ Lift candidate k, and with it the `X = class;` that goes ahead of it. }
procedure HoistMark(k: Integer);
var i: Integer;
begin
  for i := 0 to HoistCount - 1 do
    if CaseEqual(HoistFull[i], HoistFull[k]) then HoistUsed[i] := True;
end;

function HoistedNameFor(const nm: AnsiString): AnsiString;
var k: Integer;
begin
  HoistedNameFor := '';
  for k := 0 to HoistCount - 1 do
    if CaseEqual(HoistName[k], nm) then
    begin
      HoistMark(k);
      HoistedNameFor := HoistFull[k];
      Exit;
    end;
end;

{ Is template token i an argument of `X = specialize G<...>` that names a
  nested type lifted out of the class being streamed? Its hoist row, or -1. }
function HoistedAliasArg(ts, i: Integer): Integer;
var j, k: Integer; nm: AnsiString;
begin
  HoistedAliasArg := -1;
  if HoistCount = 0 then Exit;
  j := i - 1;
  while (j > 3) and (TemplateTokens[ts + j].Kind in [tkIdent, tkComma]) do Dec(j);
  if (j < 3) or (TemplateTokens[ts + j].Kind <> tkLt) or
     (TemplateTokens[ts + j - 1].Kind <> tkIdent) or
     (TemplateTokens[ts + j - 2].Kind <> tkIdent) or
     (TemplateTokens[ts + j - 3].Kind <> tkEq) then Exit;
  if not CaseEqual(GetTokenStrFromRaw(TemplateTokens[ts + j - 2].SOffset,
                                      TemplateTokens[ts + j - 2].SLen), 'specialize') then Exit;
  nm := GetTokenStrFromRaw(TemplateTokens[ts + i].SOffset, TemplateTokens[ts + i].SLen);
  for k := 0 to HoistCount - 1 do
    if HoistUsed[k] and CaseEqual(HoistName[k], nm) then HoistedAliasArg := k;
end;

{ Does TemplateTokens[ts + i] open a `specialize NAME<...>` group naming a
  template we know? Returns the offset of the closing `>`, or -1. A binder
  (`X = specialize ...`, a nested type declaration) is ParseSpecialization's
  own business and is skipped. }
function SelfSpecGroupEnd(ts, i, count: Integer): Integer;
{ `i` indexes an occurrence of the template's OWN name inside its own body. If
  what follows is `<` naming this template's own type parameters, in order,
  closed by `>`, return the index of that `>`; otherwise -1.

  `TOuter<T>` written inside `TOuter<T>`'s body means THIS specialization, whose
  name is `specName` — so once the name has been rewritten to `TOuter$LongInt`
  the argument list is not merely redundant, it is wrong: it survives into the
  output and its `T` is then substituted by the ordinary parameter pass, giving
  `TOuter$LongInt<LongInt>`, which is not a type. NestedSpecGroup would have
  collapsed the whole group, but it requires the literal `specialize` keyword
  and mode-delphi code does not write one, so in mode delphi nothing consumed
  the group and both rewrites ran. bug-p-a-nested-class-naming-its-enclosing-
  template-is-substituted-twice — where the name says "nested class" and the
  measurement says nesting is irrelevant: a plain self-referential field
  (`FNext: TOuter<T>`, the linked-list idiom) fails identically.

  Matching the parameter names IN ORDER is what keeps this from eating a
  reference to a DIFFERENT specialization of the same template: `TOuter<Integer>`
  inside `TOuter<T>`'s body is a nested specialization and must keep its group. }
var j, k: Integer;
begin
  Result := -1;
  if SpecSubCount <= 0 then Exit;
  if TemplateTokens[ts + i + 1].Kind <> tkLt then Exit;
  j := i + 2;
  for k := 0 to SpecSubCount - 1 do
  begin
    if j >= count then Exit;
    if TemplateTokens[ts + j].Kind <> tkIdent then Exit;
    if not CaseEqual(GetTokenStrFromRaw(TemplateTokens[ts + j].SOffset,
                                        TemplateTokens[ts + j].SLen),
                     SpecSubNames[k]) then Exit;
    Inc(j);
    if k < SpecSubCount - 1 then
    begin
      if (j >= count) or (TemplateTokens[ts + j].Kind <> tkComma) then Exit;
      Inc(j);
    end;
  end;
  if (j >= count) or (TemplateTokens[ts + j].Kind <> tkGt) then Exit;
  Result := j;
end;

function NestedSpecAlias(ts, i, gEnd: Integer): AnsiString; forward;
function StreamedSpecCanonName: AnsiString; forward;
var SelfSpecName: AnsiString;   { the specialization whose template is being read }

function NestedSpecGroup(ts, i, count: Integer): Integer;
var j, k, ti: Integer; nm: AnsiString; scanning: Boolean;
begin
  Result := -1;
  if i + 3 >= count then Exit;
  if TemplateTokens[ts + i].Kind <> tkIdent then Exit;
  if not CaseEqual(GetTokenStrFromRaw(TemplateTokens[ts + i].SOffset,
                                     TemplateTokens[ts + i].SLen), 'specialize') then Exit;
  if TemplateTokens[ts + i + 1].Kind <> tkIdent then Exit;
  if TemplateTokens[ts + i + 2].Kind <> tkLt then Exit;
  nm := GetTokenStrFromRaw(TemplateTokens[ts + i + 1].SOffset, TemplateTokens[ts + i + 1].SLen);
  { AFTER `=` THIS IS A DECLARATION, NOT A USE -- `TEnumSpec = specialize
    TEnum<T>` must MINT a class, so it is left for the deferral machinery and
    not collapsed to a name here. That is right for every template but ONE.

    A group naming the template CURRENTLY BEING STREAMED is a self-reference,
    and minting for it is the one thing that cannot be done: the class does not
    exist yet. `generic TTest<T> = class type TTestT = specialize TTest<T>; end`
    is what fpc's own tgeneric99 opens with, and it fell through to the verbatim
    copy -- where the identifier arm renames the template's own name to the
    specialization's, producing `specialize TI<LongInt>` and
    `generic template TI not found`. With the parameter still in it the truncated
    parse reads `expected '<' before ';'` instead; two messages, one exclusion.

    THE BOUNDARY SAYS IT IS THE `=` AND NOT THE SELF-REFERENCE: the identical
    self-reference in a USE position (`Nxt: specialize TTest<T>;`) compiled and
    ran correctly throughout, on this tree and on pin v407. And a template
    carrying such a nested type but never specialized parses fine, so nothing
    here is a capture-time problem.

    Recognising the group is all this does; whether it COLLAPSES is still
    SpecializeToBuffer's decision, which compares the group's canonical name
    against StreamedSpecCanonName. So `TOtherArg = specialize TTest<Double>`
    inside `TTest<LongInt>` -- the same template, a DIFFERENT argument -- is not
    a self-reference, does not collapse, and still fails. NOT A RESIDUAL AND NOT
    FILED: measured 2026-09-07, fpc 3.2.2 REFUSES that program too (`Syntax
    error, "identifier" expected but ";" found`), so a nested type may name its
    own template only at its own arguments. Ours is a differing diagnostic on
    code the language does not accept, which is deferred, not a gap. The check
    stays exact rather than being widened to the template NAME, because widening
    it would accept what fpc refuses AND collapse two different specializations
    to one class.
    bug-p-a-nested-type-that-specializes-its-own-template-is-renamed-to-the-outer-specialization }
  if (i > 0) and (TemplateTokens[ts + i - 1].Kind = tkEq) and
     (not CaseEqual(nm, SpecializeTemplateName)) then Exit;
  ti := -1;
  for k := 0 to TemplateCount - 1 do
    if CaseEqual(Templates[k].Name, nm) then ti := k;
  if ti < 0 then Exit;
  j := i + 3;
  scanning := True;
  while scanning do
  begin
    if j >= count then Exit;
    if not IsConcreteTypeArgKind(TemplateTokens[ts + j].Kind) then Exit;
    k := NestedSpecGroup(ts, j, count);   { `TList<TPair<K, V>>`: a group as the argument }
    if k >= 0 then j := k;
    Inc(j);
    if (j < count) and (TemplateTokens[ts + j].Kind = tkComma) then Inc(j)
    else scanning := False;
  end;
  if (j >= count) or (TemplateTokens[ts + j].Kind <> tkGt) then Exit;
  Result := j;
end;

{ One argument token of such a group, mapped through the substitution set in
  force (SpecSub*): a reference to the enclosing template's parameter becomes
  the concrete type it is being specialized with. }
procedure NestedSpecArg(ts: Integer; var at: Integer; count: Integer; var t: TRawToken);
{ at: left on the argument's last token }
var k: Integer; nm, hn: AnsiString;
begin
  k := NestedSpecGroup(ts, at, count);
  if k >= 0 then
  begin
    { an argument that is a specialization itself goes by its own alias
      bug-p-a-specialization-of-a-specialization-inside-a-generic-class-is-refused }
    nm := NestedSpecAlias(ts, at, k);
    t.Kind := tkIdent;
    t.IVal := 0;
    t.Line := TemplateTokens[ts + at].Line;
    t.SOffset := TokCharsAppend(nm);
    t.SLen := Length(nm);
    at := k;
    Exit;
  end;
  t.Kind := TemplateTokens[ts + at].Kind;
  t.IVal := TemplateTokens[ts + at].IVal;
  t.Line := TemplateTokens[ts + at].Line;
  t.SOffset := TemplateTokens[ts + at].SOffset;
  t.SLen := TemplateTokens[ts + at].SLen;
  if t.Kind <> tkIdent then Exit;
  nm := GetTokenStrFromRaw(t.SOffset, t.SLen);
  for k := 0 to SpecSubCount - 1 do
    if CaseEqual(nm, SpecSubNames[k]) then
    begin
      t.Kind := SpecSubKinds[k];
      t.SOffset := TokCharsAppend(SpecSubValues[k]);
      t.SLen := Length(SpecSubValues[k]);
      Exit;
    end;
  { ...and a name the template declares in its OWN body becomes the top-level
    name that body's declaration is hoisted to. Second mapping, same reason as
    the first: the argument means something only inside a specialization, and a
    prerequisite is emitted OUTSIDE one. See the hoisting note. }
  hn := HoistedNameFor(nm);
  if hn <> '' then
  begin
    t.Kind := tkIdent;
    t.SOffset := TokCharsAppend(hn);
    t.SLen := Length(hn);
  end;
end;

{ The alias name the group resolves to — the SAME minting DelphiRewriteGenericUses
  uses for a concrete use, so the two paths never disagree about a name. }
function NestedSpecAlias(ts, i, gEnd: Integer): AnsiString;
{ The class being built goes by the name it is built under: `TStrNode =
  specialize TNode<string>` holds a TBox$TStrNode.
  bug-p-a-generic-class-cannot-hold-a-generic-of-itself }
var j: Integer; t: TRawToken;
begin
  Result := GetTokenStrFromRaw(TemplateTokens[ts + i + 1].SOffset, TemplateTokens[ts + i + 1].SLen);
  j := i + 3;
  while j < gEnd do
  begin
    if TemplateTokens[ts + j].Kind <> tkComma then
    begin
      NestedSpecArg(ts, j, gEnd, t);
      Result := Result + '$' + GetTokenStrFromRaw(t.SOffset, t.SLen);
    end;
    Inc(j);
  end;
  if (SelfSpecName <> '') and CaseEqual(Result, StreamedSpecCanonName) then Result := SelfSpecName;
end;

{ Is the alias already available as a type? }
function NestedSpecKnown(const nm: AnsiString): Boolean;
begin
  Result := (FindSpecialization(nm) >= 0) or (FindUClass(nm) >= 0);
end;

{ ...or spliced by EmitLateNestedSpecDecls and not parsed yet. Separate from
  NestedSpecKnown on purpose: that predicate also decides whether a prerequisite
  still needs EMITTING, and answering True there for something merely queued
  would drop the declaration this list exists to remember.
  bug-p-a-generic-method-implementation-is-attributed-by-name-not-arity }
function LateSpecEmittedName(const nm: AnsiString): Boolean;
var i: Integer;
begin
  LateSpecEmittedName := False;
  for i := 0 to LateSpecEmittedCount - 1 do
    if CaseEqual(LateSpecEmitted[i], nm) then
    begin
      LateSpecEmittedName := True;
      Exit;
    end;
end;

{ Which template a TemplateTokens[] pool index belongs to, as a KeyStrs id for
  its source file (-1 when unknown). Templates are captured in pool order and
  there are at most MAX_TEMPLATES of them, so a linear scan is the whole
  implementation.

  THE ARENA HOLDS TWO KINDS OF REGION and this must answer for both. A captured
  template is covered by Templates[i].TokStart/TokCount; a generic METHOD BODY
  buffered by BufferGenericMethod is appended to the same arena but is covered
  only by GenericMethods[i].TokStart/TokCount — Templates[].TokCount stops
  growing when the template's own capture ends and never takes the bodies in.
  Scanning only the first table therefore returned -1 for every method body,
  PasSpliceTokFile took its `srcKeyId < 0` early exit, and the pasted region
  silently inherited the DESTINATION file's provenance: the tokens kept the
  template's `.Line` (it rides on the token) under the instantiating unit's name
  (it rides on the index).

  That is why the defect looked shape-dependent rather than total. Splice the
  bodies where ParseSpecialization does — just after the class declaration, still
  inside the region that splice attributed to the template — and inheriting the
  destination is inheriting the right answer, by luck. Splice them anywhere else
  (FlushPendingClassSpecializations puts them past `implementation`) and the
  luck runs out. One arm being accidentally correct is what kept this alive.
  bug-p-a-specialized-body-reports-errors-in-the-wrong-file }
{ Is this template nameable from where we are parsing? The template table's
  twin of the alias table's DeclVisibleSect call -- a template declared in a
  unit's IMPLEMENTATION section is that unit's private business, exactly as a
  specialization minted there is (IMPLTAB_SPEC).

  ONE predicate rather than the test inlined at each lookup, deliberately: there
  are eight loops over TemplateCount and only the two NAME-RESOLUTION ones may
  filter. The rest are internal scans -- token-range lookup, the Delphi rewrite
  passes, the emit-time walk over Specializations[] -- and filtering those would
  break a legitimate cross-unit specialization, whose template is correctly not
  visible at the point it is finally emitted. }
function TemplateNameableHere(i: Integer): Boolean;
begin
  TemplateNameableHere :=
    DeclVisibleSect(TemplateUnitIdx[i], TemplateDeclImpl[i], IMPLTAB_TEMPLATE, i);
end;

{ THE one name-resolution entry point for Templates[]. The visibility rule lives
  HERE and nowhere else, so a new lookup gets it by construction instead of by
  the author remembering.

  This shape is deliberate and it is the lesson of
  bug-p-a-pointer-to-a-generic-nested-type-is-shared-across-specializations,
  measured the same day: ONE scope rule spelled at THREE sibling sites --
  AddClassLikeType had it, RegisterPtrAlias did not, ResolvePendingPointerAliases
  did not -- and the two that were silent agreed with each other perfectly, so
  reading the copies against each other could never find the omission. A rule
  spelled per call site fails by an ABSENT copy, not a divergent one. Putting the
  predicate behind the accessor is what makes forgetting impossible rather than
  merely unlikely.

  nc < 0 means "any arity". Otherwise an exact arity match wins over the first
  hit, because arity-overloaded template names are legal (`TD`, `TD<K>`,
  `TD<K,V>` -- test_generic_name_overload.pas). }
function FindNameableTemplate(const nm: AnsiString; nc: Integer): Integer;
var i, hit, saved, home: Integer; src: AnsiString;
begin
  hit := -1;
  for i := 0 to TemplateCount - 1 do
    if CaseEqual(Templates[i].Name, nm) and TemplateNameableHere(i) then
      if (hit < 0) or ((nc >= 0) and (TemplateNParams[i] = nc)) then hit := i;
  if (hit < 0) and PasSourceNow and (TokPos > 0) then
  begin
    { the body of another unit's template names what that unit can see
      bug-p-a-generic-that-names-a-generic-of-a-third-unit-is-refused }
    src := PasSrcOfTok(TokPos - 1);
    home := -1;
    for i := 0 to TemplateCount - 1 do
      if (home < 0) and (TemplateSrcKey[i] >= 0) and CaseEqual(KeyStrs[TemplateSrcKey[i]], src) then
        home := TemplateUnitIdx[i];
    if home >= 0 then
    begin
      saved := CurrentUnitIdx;
      CurrentUnitIdx := home;
      for i := 0 to TemplateCount - 1 do
        if CaseEqual(Templates[i].Name, nm) and TemplateNameableHere(i) then
          if (hit < 0) or ((nc >= 0) and (TemplateNParams[i] = nc)) then hit := i;
      CurrentUnitIdx := saved;
    end;
  end;
  FindNameableTemplate := hit;
end;

function TemplateSrcKeyOfTok(t: Integer): Integer;
var i: Integer;
begin
  TemplateSrcKeyOfTok := -1;
  for i := 0 to TemplateCount - 1 do
    if (t >= Templates[i].TokStart) and
       (t < Templates[i].TokStart + Templates[i].TokCount) then
    begin
      TemplateSrcKeyOfTok := TemplateSrcKey[i];
      Exit;
    end;
  { a buffered method body carries its owning TEMPLATE's file, which is where its
    tokens were read from -- not the unit that specializes it. }
  for i := 0 to GenericMethodCount - 1 do
    if (t >= GenericMethods[i].TokStart) and
       (t < GenericMethods[i].TokStart + GenericMethods[i].TokCount) and
       (GenericMethods[i].TemplateIdx >= 0) and
       (GenericMethods[i].TemplateIdx < TemplateCount) then
    begin
      TemplateSrcKeyOfTok := TemplateSrcKey[GenericMethods[i].TemplateIdx];
      Exit;
    end;
  { GenericFuncs[] is the THIRD kind of region in this arena. It used to be left
    out with a reason: a `generic function` could not be declared in a unit at
    all, so its body never crossed a file boundary and inheriting the
    destination was always inheriting the right file. That stopped being true
    the moment the declaration became legal -- measured immediately, a bad
    expression inside a unit's generic routine reported `pascal26:7:` with NO
    `in:` line, i.e. line 7 of a three-line PROGRAM.
    bug-p-a-generic-function-cannot-be-declared-in-a-unit }
  for i := 0 to GenericFuncCount - 1 do
    if (t >= GenericFuncs[i].TokStart) and
       (t < GenericFuncs[i].TokStart + GenericFuncs[i].TokCount) then
    begin
      TemplateSrcKeyOfTok := GenericFuncSrcKey[i];
      Exit;
    end;
end;

{ Is the identifier at TemplateTokens[base + i] a DECLARATION NAME rather than a
  use of a type? Substitution is token-based — it rewrites every tkIdent whose
  text matches a type-parameter name — and that is correct only in TYPE
  positions. A template may legally name a field, parameter, local, constant or
  method with the same identifier as one of its own type parameters, and Pascal
  is case-INSENSITIVE, so `record t: T; end` collides too. Rewriting the name
  turned `record t: T` into `record String: String` and the matching `FR.t` into
  `FR.String`, i.e. "no such member" — the declaration and its use were corrupted
  in lockstep, which is why the error surfaced far from the cause.

  Three name positions, each decided from adjacent tokens only (this runs over a
  flat token stream, before any parse):

  1. after `.` — a member selector (`FR.t`, `Self.T`). A type parameter never
     legitimately follows a dot inside a template body.
  2. after `procedure`/`function`/`property`/`constructor`/`destructor` — the
     routine being named. Implementation headers (`procedure TG.T`) are already
     covered by case 1.
  3. a declaration-name list: the identifier is followed by `:`, or by a run of
     `, ident` pairs that ends in `:` — `t: T`, `a, t: T`, `const t: T`. An
     identifier followed by `:` is a name or a label in every Pascal form; a type
     parameter in a genuine type position is followed by `;`, `)`, `of`, `=` or
     `end`, never by `:`.

  Knowing the name positions is only half of it: once a template DECLARES a
  colliding name, its ordinary USES (`t := x`, `Writeln(t)`) are bare
  identifiers that must not be substituted either. Those are indistinguishable
  from a type use by adjacency alone, so SpecializeStream runs this in two
  passes — pass 1 marks a type parameter SHADOWED if the template declares its
  name anywhere, and for a shadowed parameter only pass 2 substitutes just the
  unambiguous type positions (after `:` or `of`).

  The two-pass split is what keeps this from regressing working code: a
  parameter the template does not shadow behaves exactly as before, typecasts
  `T(x)` included. Only a template that declares a colliding name — which was
  broken outright — sees the narrower rule. A shadowed parameter used in a type
  position this rule does not list (a bare `T(x)` cast) stays unsubstituted;
  that is the residual, and it needs scope rather than adjacency. }
function SpecInTypeArgs(base, i: Integer): Boolean;
{ Is token i one of the arguments in `TDictionary<K, V>`? Walks back over names,
  dots, commas and closed argument lists to the `<`, which must follow the name
  of a generic: `a < k` is a comparison.
  bug-p-a-parameter-named-like-a-type-parameter-hides-it-in-a-type-argument-list }
var j, t, depth: Integer; nm: AnsiString;
begin
  Result := False;
  depth := 0;
  j := i - 1;
  while j > 0 do
  begin
    case TemplateTokens[base + j].Kind of
      tkIdent, tkComma, tkDot: ;
      tkGt: Inc(depth);
      tkLt:
        if depth > 0 then Dec(depth)
        else
        begin
          if TemplateTokens[base + j - 1].Kind <> tkIdent then Exit;
          nm := GetTokenStrFromRaw(TemplateTokens[base + j - 1].SOffset,
                                   TemplateTokens[base + j - 1].SLen);
          for t := 0 to TemplateCount - 1 do
            if CaseEqual(Templates[t].Name, nm) then Result := True;
          Exit;
        end;
    else
      Exit;
    end;
    Dec(j);
  end;
end;

{ An unambiguous TYPE position for a SHADOWED type parameter: directly after
  `:` (`t: T`, `function F: T`), after `of` (`array of T`, `set of T`) or in the
  argument list of a generic (`TList<T>`). Kept
  deliberately narrow — it only ever narrows behaviour for a parameter the
  template shadows, and a false negative there costs an unsubstituted token in a
  program that did not compile at all before. }
function SpecTypePosition(base, i: Integer): Boolean;
begin
  SpecTypePosition := False;
  if i <= 0 then Exit;
  SpecTypePosition := (TemplateTokens[base + i - 1].Kind = tkColon) or
                      (TemplateTokens[base + i - 1].Kind = tkOf) or
                      SpecInTypeArgs(base, i);
end;

function SpecSubNamePosition(base, i, count: Integer): Boolean;
var j: Integer; prev: AnsiString;
begin
  SpecSubNamePosition := True;
  if i > 0 then
  begin
    if TemplateTokens[base + i - 1].Kind = tkDot then Exit;
    if (TemplateTokens[base + i - 1].Kind = tkProcedure) or
       (TemplateTokens[base + i - 1].Kind = tkFunction) or
       (TemplateTokens[base + i - 1].Kind = tkProperty) then Exit;
    { `constructor` / `destructor` are SOFT keywords here -- compared by text and
      delivered as tkIdent (pasparser_class.inc), so there is no token kind to
      match on. }
    if TemplateTokens[base + i - 1].Kind = tkIdent then
    begin
      prev := GetTokenStrFromRaw(TemplateTokens[base + i - 1].SOffset,
                                 TemplateTokens[base + i - 1].SLen);
      if CaseEqual(prev, 'constructor') or CaseEqual(prev, 'destructor') then Exit;
    end;
  end;
  { `ident :` and `ident , ident , ... :` }
  j := i + 1;
  while (j + 1 < count) and (TemplateTokens[base + j].Kind = tkComma) and
        (TemplateTokens[base + j + 1].Kind = tkIdent) do
    Inc(j, 2);
  if (j < count) and (TemplateTokens[base + j].Kind = tkColon) then Exit;
  SpecSubNamePosition := False;
end;

{ THE THREE HALVES OF THE DIRECTIVE CHANNEL, kept together because they are one
  mechanism read in three directions: live token -> template pool, template pool
  -> substitution buffer, substitution buffer -> live token. Nine channels, so
  every site that wrote them out inline would be a nine-line block that has to
  grow in lockstep -- which is exactly how the SPELLING channel came to be
  captured at three sites and restored at one.

  Why the pool needs them at all is at TemplatePackRecords in defs.inc.
  bug-p-a-generic-body-takes-its-directive-state-from-the-specialization-site }
procedure CaptureTemplateDirs(dst, srcTok: Integer);
begin
  TemplatePackRecords[dst] := TokPackRecords[srcTok];
  TemplatePackEnum[dst]    := TokPackEnum[srcTok];
  TemplateNChecks[dst]     := TokNChecks[srcTok];
  TemplateQChecks[dst]     := TokQChecks[srcTok];
  TemplateAssertions[dst]  := TokAssertions[srcTok];
  TemplateRChecks[dst]     := TokRChecks[srcTok];
  TemplateIChecks[dst]     := TokIChecks[srcTok];
  TemplateScopedEnums[dst] := TokScopedEnums[srcTok];
  TemplateHMinus[dst]      := TokHMinus[srcTok];
end;

procedure CopyTemplateDirsToSpec(dst, srcTpl: Integer);
begin
  SpecPackRecords[dst] := TemplatePackRecords[srcTpl];
  SpecPackEnum[dst]    := TemplatePackEnum[srcTpl];
  SpecNChecks[dst]     := TemplateNChecks[srcTpl];
  SpecQChecks[dst]     := TemplateQChecks[srcTpl];
  SpecAssertions[dst]  := TemplateAssertions[srcTpl];
  SpecRChecks[dst]     := TemplateRChecks[srcTpl];
  SpecIChecks[dst]     := TemplateIChecks[srcTpl];
  SpecScopedEnums[dst] := TemplateScopedEnums[srcTpl];
  SpecHMinus[dst]      := TemplateHMinus[srcTpl];
end;

procedure RestoreSpecDirs(dstTok, srcSpec: Integer);
begin
  TokPackRecords[dstTok] := SpecPackRecords[srcSpec];
  TokPackEnum[dstTok]    := SpecPackEnum[srcSpec];
  TokNChecks[dstTok]     := SpecNChecks[srcSpec];
  TokQChecks[dstTok]     := SpecQChecks[srcSpec];
  TokAssertions[dstTok]  := SpecAssertions[srcSpec];
  TokRChecks[dstTok]     := SpecRChecks[srcSpec];
  TokIChecks[dstTok]     := SpecIChecks[srcSpec];
  TokScopedEnums[dstTok] := SpecScopedEnums[srcSpec];
  TokHMinus[dstTok]      := SpecHMinus[srcSpec];
end;

{ A SYNTHETIC template token has no source of its own, so its directive state is
  the state in force where the template is being CAPTURED -- the token the
  parser last consumed, which is in the template's own file. That is the same
  lexical-continuity rule ShiftTokParallel applies to a synthesized splice, read
  from the correct file. }
procedure CaptureSyntheticTemplateDirs(dst: Integer);
begin
  if TokPos > 0 then CaptureTemplateDirs(dst, TokPos - 1)
  else CaptureTemplateDirs(dst, 0);
end;

{ The canonical key of the specialization currently being STREAMED --
  `TemplateName$arg1$arg2...`, built from the substitution set in force. The
  same minting NestedSpecAlias uses, so the two cannot disagree about a name,
  which is the reason that function exists at all.

  IT ANSWERS "DOES THIS GROUP NAME THE CLASS WE ARE BUILDING?", a question the
  old test could not ask. `CaseEqual(aliasNm, specName)` compares the CANONICAL
  name against the USER'S ALIAS, so it matched only when the user had not named
  the specialization -- and every alias-declared one is the case where it fails:

      generic TList<_T> = class
        procedure Assign(Source: specialize TList<_T>);
      end;
      type TMyIntList = specialize TList<integer>;   { l2.Assign(l1) }

  The parameter's group substitutes to `TList$integer`, the class being built is
  called `TMyIntList`, the names differ, and the group falls through UNCOLLAPSED
  -- so the stream carries a literal `specialize TList<integer>` that mints a
  SECOND class. `l2.Assign(l1)` then has a TMyIntList argument against a
  TList$integer parameter: `no overload of Assign matches these arguments`,
  `argument types: (class)`. Measured 2026-09-07; spelled inline
  (`var l1: specialize TList<integer>`) the identical program compiles and runs,
  which is what says the defect is the NAME and not the mechanism.
  bug-p-a-nested-specialization-is-named-by-its-alias-so-one-name-serves-every-outer-specialization }
function StreamedSpecCanonName: AnsiString;
var q: Integer;
begin
  { Result, not the bare own name: reading a parameterless function's own name
    on the RHS is the recursive-call spelling in this dialect and the compiler
    warns about it. Accumulating through Result says plainly that this is a
    running string and not a call. }
  Result := SpecializeTemplateName;
  for q := 0 to SpecSubCount - 1 do
    Result := Result + '$' + SpecSubValues[q];
end;

{ The SUBSTITUTION half of SpecializeStream, ending at a filled
  SpecializeTokens[0..Result-1] and touching Tokens[] not at all.

  Split out because a hoisted nested type needs the same substituted token run
  put somewhere ELSE -- into a prerequisite declaration emitted ahead of the
  specialization, rather than spliced at the cursor. The buffer was always
  there; only the splice was welded to it.
  bug-p-a-nested-type-of-the-enclosing-template-is-minted-as-a-concrete-generic-argument }
{ Is nm among the prerequisites being emitted right now? }
function PrereqQueued(const nm: AnsiString): Boolean;
var k: Integer;
begin
  Result := False;
  for k := 0 to NSpecCount - 1 do
    if CaseEqual(NSpecName[k], nm) then Result := True;
end;

function SpecializeToBuffer(tokStart, count: Integer; const specName: AnsiString): Integer;
{ Substitutions come from the SpecSub* globals (param name -> concrete
  name/kind), set by the caller — multi-param generics replace every type
  parameter in one pass. }
var
  i, j, k: Integer;
  subCount: Integer;
  gEnd, hoistHit, gSelf: Integer;
  s, aliasNm: AnsiString;
begin
  SelfSpecName := specName;
  { PASS 1 — which type parameters does this template also declare as a name?
    ACCUMULATES into SpecSubShadowed (reset per specialization in SetSpecSubs):
    the class body and each method body arrive as separate calls, and a field
    declared in the body is used in the methods. }
  for i := 0 to count - 1 do
    if (TemplateTokens[tokStart + i].Kind = tkIdent) and
       SpecSubNamePosition(tokStart, i, count) then
    begin
      s := GetTokenStrFromRaw(TemplateTokens[tokStart + i].SOffset,
                              TemplateTokens[tokStart + i].SLen);
      for k := 0 to SpecSubCount - 1 do
        if CaseEqual(s, SpecSubNames[k]) then SpecSubShadowed[k] := True;
    end;
  subCount := 0;
  i := 0;
  while i < count do
  begin
    { THE DIRECTIVE STATE TRAVELS FOR EVERY ARM, which is what makes this one
      line and not three. The spelling channel below is cleared in the two
      rewrite arms because the token stops saying what the template said; a
      directive region is a property of WHERE the token sits, not of what it
      spells, so a substituted token is still inside the template's {$R+} and
      still outside the specialization site's. Set here, at the top, because
      `i` is the template index in every arm and the arms advance it
      differently afterwards.
      bug-p-a-generic-body-takes-its-directive-state-from-the-specialization-site }
    CopyTemplateDirsToSpec(subCount, tokStart + i);
    { A nested generic use collapses to the single alias identifier naming its
      specialization — `specialize TBase<T>` with T:=Integer becomes
      `TBase$Integer`. ParseSpecialization has already guaranteed the alias
      exists (it defers the whole declaration otherwise), so an unresolved group
      here means a name that is not a type at all: leave it alone and let the
      ordinary error reporting name it. }
    { A hoisted nested type's RHS collapses to the single identifier of the
      top-level declaration it was lifted to, turning `TPair = record ... end`
      into `TPair = TDict$Integer$LongInt$TPair`. An ALIAS, so the in-class name
      and the hoisted name are ONE type -- a second copy would be structurally
      identical and distinct, and assigning between them would fail. Guarded by
      HoistActive so that substituting the hoisted RHS itself does not collapse
      it into a reference to the declaration being written. }
    if HoistActive then
    begin
      hoistHit := -1;
      for k := 0 to HoistCount - 1 do
        if HoistUsed[k] and (tokStart + i = HoistStart[k]) then hoistHit := k;
      if hoistHit >= 0 then
      begin
        SpecializeTokens[subCount].Kind := tkIdent;
        SpecializeTokens[subCount].IVal := 0;
        SpecializeTokens[subCount].Line := TemplateTokens[tokStart + i].Line;
        SpecializeTokens[subCount].SOffset := TokCharsAppend(HoistFull[hoistHit]);
        SpecializeTokens[subCount].SLen := Length(HoistFull[hoistHit]);
        { SUBSTITUTED: the template's span names text this token no longer
          says, so carrying it would print the OLD word -- the same defect one
          token over. Zeroed, and the window falls back to SOffset/SLen, which
          for an identifier IS its text. }
        SpecSrcOff[subCount] := 0;
        SpecSrcLen[subCount] := 0;
        Inc(subCount);
        i := HoistEnd[hoistHit] - tokStart + 1;
        Continue;
      end;
    end;

    gEnd := NestedSpecGroup(tokStart, i, count);
    if gEnd >= 0 then
    begin
      aliasNm := NestedSpecAlias(tokStart, i, gEnd);
      { A group naming THIS specialization collapses to the name the class is
        actually being built under, whatever the user called it -- see
        StreamedSpecCanonName. Tested FIRST so a self-reference can never be
        answered by a same-named row minted for an earlier specialization. }
      if CaseEqual(aliasNm, StreamedSpecCanonName) then aliasNm := specName;
      if CaseEqual(aliasNm, specName) or NestedSpecKnown(aliasNm) or
         LateSpecEmittedName(aliasNm) or PrereqQueued(aliasNm) then
      begin
        SpecializeTokens[subCount].Kind := tkIdent;
        SpecializeTokens[subCount].IVal := 0;
        SpecializeTokens[subCount].Line := TemplateTokens[tokStart + i].Line;
        SpecializeTokens[subCount].SOffset := TokCharsAppend(aliasNm);
        SpecializeTokens[subCount].SLen := Length(aliasNm);
        SpecSrcOff[subCount] := 0;   { SUBSTITUTED -- see the hoist arm above }
        SpecSrcLen[subCount] := 0;
        Inc(subCount);
        i := gEnd + 1;
        Continue;
      end;
    end;
    SpecializeTokens[subCount].Kind := TemplateTokens[tokStart + i].Kind;
    SpecializeTokens[subCount].IVal := TemplateTokens[tokStart + i].IVal;
    SpecializeTokens[subCount].Line := TemplateTokens[tokStart + i].Line;
    SpecializeTokens[subCount].SOffset := TemplateTokens[tokStart + i].SOffset;
    SpecializeTokens[subCount].SLen := TemplateTokens[tokStart + i].SLen;
    { VERBATIM: this token still says exactly what the template said, so its
      span is still true -- and it is the only thing that can print a `:` or a
      `;`, which SOffset/SLen does not hold. The two rewrite arms below change
      the text and clear it again. }
    SpecSrcOff[subCount] := TemplateSrcOff[tokStart + i];
    SpecSrcLen[subCount] := TemplateSrcLen[tokStart + i];

    if SpecializeTokens[subCount].Kind = tkIdent then
    begin
      s := GetTokenStrFromRaw(SpecializeTokens[subCount].SOffset, SpecializeTokens[subCount].SLen);
      { …except in a BASE-CLASS position (`= class(` immediately before it),
        where the template's own name cannot mean this specialization -- a class
        may not inherit from itself -- and so must mean the ordinary class
        sharing the name (rtl-generics' `THashService<T> = class(THashService)`).
        Rewriting it there produced `base type not found: THS$LongInt`, i.e. the
        specialization looking for itself as its own parent.

        Keyed on the two preceding tokens being `class` `(`, so an ordinary
        typecast `TFoo(x)` inside the body -- where the name DOES mean the
        specialization -- is untouched. }
      if CaseEqual(s, SpecializeTemplateName) and (i >= 2) and
         (TemplateTokens[tokStart + i - 1].Kind = tkLParen) and
         (TemplateTokens[tokStart + i - 2].Kind = tkClass) then
      begin
        { leave the token exactly as it is: names the non-generic sibling }
      end
      { ...and the SECOND position where the template's own name cannot mean
        this specialization: immediately after a `.`, when what precedes the dot
        is a VALUE or a UNIT rather than the class a method is being defined on.

        Measured 2026-09-07 at compiler 6e1557edb6cb against fpc 3.2.2. Both
        rows are a REFUSAL of legal code, not a wrong value:

          generic function Test<T>(aArg: T): LongInt;
          begin Result := aArg.Test; end;        { Test is a FIELD }

        gave `"Test_TTestGlobal": no such member on this record/class`, and the
        identical program with the field renamed `Fld` printed 42 -- the rename
        being the only difference is what makes it the lookup and not the
        record. The unit-qualified row is the same defect wearing the other hat:
        `P: uspecdotname.TBox` inside `generic TBox<T>`, where the other unit's
        plain record was rewritten to this specialization and its field vanished.

        THE THIRD READING IS THE ONE THAT MATTERS, and this guard shipped
        without it for one build. A generic method's IMPLEMENTATION HEADER also
        puts the template name after a dot --

          generic class function TTest.Add<T>(aLeft, aRight: T): T;

        -- and there the name IS the routine being defined and MUST be
        rewritten. Dropping it cost `unresolved forward: TTest.Add_LongInt` on
        FOUR corpus rows (tgenfunc3, tgenfunc4, tgenfunc9, tgenfunc12) while
        `gate.sh quick` stayed GREEN, because nothing in the quick tier declares
        a generic method out of line. The conformance corpus is the only
        population that could see it.

        So the test is not "is there a dot" but WHAT THE DOT JOINS, and a header
        is what the two preceding tokens say: `function`/`procedure` then the
        class name. `Result := aArg.Test` has `:=` in that slot and `P:
        uother.TBox` has `:`; neither is a header.

        A qualified TYPE cannot be the third reading either, checked rather than
        assumed: fpc refuses `specialize ugq.TBox<T>` outright -- `Type
        identifier expected` / `Syntax error, "<" expected but "." found`.
        bug-p-a-generic-routines-specialization-renames-a-field-of-the-same-name }
      else if CaseEqual(s, SpecializeTemplateName) and (i >= 1) and
              (TemplateTokens[tokStart + i - 1].Kind = tkDot) and
              not ((i >= 3) and
                   ((TemplateTokens[tokStart + i - 3].Kind = tkFunction) or
                    (TemplateTokens[tokStart + i - 3].Kind = tkProcedure))) then
      begin
        { leave the token exactly as it is: a member name or a unit qualifier }
      end
      else if CaseEqual(s, SpecializeTemplateName) then
      begin
        SpecializeTokens[subCount].SOffset := TokCharLen;
        SpecializeTokens[subCount].SLen := Length(specName);
        SpecSrcOff[subCount] := 0;   { rewritten to the specialization's name }
        SpecSrcLen[subCount] := 0;
        if not TokCharFits(TokCharLen + Length(specName)) then Error('token char pool overflow');
        j := 1;
        while j <= Length(specName) do
        begin
          TokChars[TokCharLen] := specName[j];
          Inc(TokCharLen);
          Inc(j);
        end;
        { ...and drop a `<T>` that merely re-spells this same specialization.
          specName already carries the arguments, so leaving the group behind
          emits `TOuter$LongInt<LongInt>`. The loop tail's Inc(i) lands just
          past the `>`. }
        gSelf := SelfSpecGroupEnd(tokStart, i, count);
        if gSelf >= 0 then i := gSelf;
      end
      { `TSubs = specialize TList<TSub>` beside a plain `TList<TSub>`: the same
        lifted TSub in both, or the alias mints a list of a bare `TSub` that the
        next instance of the outer class then shares
        bug-p-a-nested-alias-of-a-generic-over-a-nested-type-is-shared }
      else if HoistedAliasArg(tokStart, i) >= 0 then
      begin
        s := HoistFull[HoistedAliasArg(tokStart, i)];
        SpecializeTokens[subCount].SOffset := TokCharsAppend(s);
        SpecializeTokens[subCount].SLen := Length(s);
        SpecSrcOff[subCount] := 0;
        SpecSrcLen[subCount] := 0;
      end
      else if not SpecSubNamePosition(tokStart, i, count) then
        for k := 0 to SpecSubCount - 1 do
          if CaseEqual(s, SpecSubNames[k]) and
             ((not SpecSubShadowed[k]) or SpecTypePosition(tokStart, i)) then
          begin
            SpecializeTokens[subCount].Kind := SpecSubKinds[k];
            SpecializeTokens[subCount].SOffset := TokCharLen;
            SpecializeTokens[subCount].SLen := Length(SpecSubValues[k]);
            SpecSrcOff[subCount] := 0;   { rewritten to the concrete argument }
            SpecSrcLen[subCount] := 0;
            if not TokCharFits(TokCharLen + Length(SpecSubValues[k])) then Error('token char pool overflow');
            j := 1;
            while j <= Length(SpecSubValues[k]) do
            begin
              TokChars[TokCharLen] := SpecSubValues[k][j];
              Inc(TokCharLen);
              Inc(j);
            end;
            Break;
          end;
    end;

    Inc(subCount);
    Inc(i);
  end;
  SpecializeToBuffer := subCount;
end;

{ Substitute one template range and SPLICE it at the parse cursor. }
function SpecializeStreamAt(tokStart, count: Integer; const specName: AnsiString;
                            at: Integer): Integer;
{ The splice, at an EXPLICIT index rather than at the parse cursor, returning how
  many tokens it inserted so a caller placing several in a row can advance its own
  anchor. SpecializeStream below is this with `at` = TokPos, which is what every
  caller but the unit-interface deferral wants. }
var i, subCount: Integer;
begin
  subCount := SpecializeToBuffer(tokStart, count, specName);
  EnsureTokCapacity(TokCount + subCount + 1);
  { THE TEN TOKEN-PARALLEL ARRAYS, and this is the SECOND implementation of the
    shift -- fixing InsertTokens alone left this one broken, which is the double
    case devdocs/dev/normalise-dont-special-case.md is about. Measured: with
    InsertTokens repaired and this line absent, the repro's `near:` window was
    UNCHANGED, because a specialization never goes through InsertTokens at all.
    Called while TokCount is still the OLD count, which is what the helper
    expects and what the Tokens[] loop below also assumes.
    bug-a-the-near-context-window-is-stale-after-a-token-splice }
  ShiftTokParallel(at, subCount);
  i := TokCount - 1;
  while i >= at do
  begin
    Tokens[i + subCount].Kind := Tokens[i].Kind;
    Tokens[i + subCount].IVal := Tokens[i].IVal;
    Tokens[i + subCount].Line := Tokens[i].Line;
    Tokens[i + subCount].SOffset := Tokens[i].SOffset;
    Tokens[i + subCount].SLen := Tokens[i].SLen;
    Dec(i);
  end;
  i := 0;
  while i < subCount do
  begin
    Tokens[at + i].Kind := SpecializeTokens[i].Kind;
    Tokens[at + i].IVal := SpecializeTokens[i].IVal;
    Tokens[at + i].Line := SpecializeTokens[i].Line;
    Tokens[at + i].SOffset := SpecializeTokens[i].SOffset;
    Tokens[at + i].SLen := SpecializeTokens[i].SLen;
    { ShiftTokParallel zeroed this slot's spelling, which is the right answer
      for a SYNTHESIZED token and the wrong one here: these are copies of real
      template tokens. Overwrite with what actually travelled -- a real span
      for the verbatim ones, zero for the substituted ones so the fallback
      prints their NEW text. }
    TokSrcOff[at + i] := SpecSrcOff[i];
    TokSrcLen[at + i] := SpecSrcLen[i];
    { AND THE SIBLING CHANNEL, for the same reason one line up. ShiftTokParallel
      filled these nine from the token before the splice, which is the
      SPECIALIZATION SITE's directive state -- right for a synthesized token,
      wrong for a copy of a template token that was lexed inside its own
      {$R}/{$Q}/{$H} regions. See TemplatePackRecords in defs.inc.
      bug-p-a-generic-body-takes-its-directive-state-from-the-specialization-site }
    RestoreSpecDirs(at + i, i);
    Inc(i);
  end;
  Inc(TokCount, subCount);
  { A hand-rolled InsertTokens — so it owes the same bookkeeping. The token->file
    map is keyed on absolute indices, and a specialization splice is by far the
    largest edit any Pascal source sees (rtl-generics' Generics.Defaults grows by
    tens of thousands of tokens), so a missed adjustment here moved every later
    file boundary deep into the WRONG unit: the `in:` line then named a 707-line
    RTL file for an error on line 2074 of the corpus unit.
    bug-a-a-diagnostic-in-a-used-unit-names-the-wrong-source-file }
  AdjustSrcRanges(at, subCount);
  { AND AdjustPass2Spans, exactly as InsertTokens does. It used to be omitted
    here, with the argument below that no splice site is reachable while
    Pass2Active is true. THE ARGUMENT IS FALSE, and the enumeration two
    paragraphs down is where it goes wrong: `ParseSpecialization <-
    ParseTypeSection` is written as though ParseTypeSection had one caller.
    ParseSubroutine's own declaration loop calls it too (pasparser_proc.inc,
    the `tkVar/tkConst/tkType/...` loop), for a ROUTINE-LOCAL `type` section --
    and that loop runs during the BODY pass, because pass 1 only records the
    routine's span. So

        function Test: Integer;
        type TTest_Word = specialize TTest<Word>;   { splice, Pass2Active }
        begin Result := SizeOf(t.f); end;

    spliced N tokens in front of Pass2BodyTok and every later DeclItem without
    moving any of them. Measured 2026-09-06 with a probe at this line: `splice
    at 31 delta 7 while Pass2Active, Pass2BodyTok=38`. Pass2BodyTok stayed 38,
    so the driver re-entered the program body 7 tokens early -- inside the
    routine it had just left -- and the diagnostic was `undefined variable
    (Result)` at the program's `begin`: A DEFECT IN AN INDEX REPORTED AS A
    SCOPE ERROR, seven tokens from the splice and nowhere near it.

    WHY THE ORIGINAL MEASUREMENT MISSED IT, because it was a real measurement
    and it is worth not repeating. `if Pass2Active then Error(...)` was put at
    all five sites and a full self-host fixedpoint, gate.sh quick, 346 Pascal
    conformance tests, 220 C conformance tests and the fgl corpus all passed.
    Every one of those populations EXCLUDES the case: the compiler writes no
    routine-local specialization, and the conformance files that do -- tgeneric94
    and tgeneric95 -- were in test/pascal-conformance/pxx.skip at the time, so
    the suite could not run them. A guard drawn from a population the defect is
    absent from passes, and certifies the reasoning that chose the population.
    The probe was aimed correctly and the sample was the wrong one.

    The call below costs nothing where the old argument WAS right:
    AdjustPass2Spans returns immediately unless Pass2Active, so the
    (routine-local-specialization-free) compiler self-build is byte-identical.

    The rest of the original note stands and is why only ONE of the five sites
    is affected. Pass 2 replays recorded DeclItem spans through ParseSubroutine
    and nothing else, and the other four callers are declaration parsers that
    pass 1 runs to completion:

      ParseSpecialization                 <- ParseTypeSection  <- ParseProgram /
                                             ParseUnit ...AND ParseSubroutine's
                                             local decl loop, which is pass 2
      FlushPendingClassSpecializations    <- ParseTypeSection
      SpecializeInlineGenericFuncUses     <- ParseGenericFunctionDef
      ParseOperatorDef                    <- ParseProgram / ParseUnit
      BufferGenericMethod                 <- ParseSubroutine … but see below

    BufferGenericMethod is the one that looks reachable, and is not:
    GenericMethodBuffered (defs.inc) exists so the pass-1 driver does NOT record
    a generic method impl as a replayable DeclItem — "replaying it in pass 2
    would double-buffer and corrupt the token stream", which is a stronger
    statement than this one and already relied upon.

    A `specialize` written INSIDE a routine BODY still does not splice from the
    body: it resolves a declaration-level specialization, which is why the
    hoisting SpecializeInlineGenericFuncUses does for the function form is the
    same shape the class form has always had. That sentence survives the
    correction above intact -- a routine-local `type` SECTION is not the body,
    and it is the section, not the body, that reaches this splice in pass 2.

    The 2026-08-27 measurement (the `if Pass2Active then Error(...)` sweep and
    the `Warn` variant that reported five reaches, every one with Pass2Active
    false) is the one the WHY-IT-MISSED-IT paragraph above dissects. It is
    reported here as it was made, and its conclusion -- "the sites are never
    reached in pass 2" -- is now known to be false about this site.
    bug-a-the-specialization-splice-does-not-adjust-the-body-pass-spans
    bug-p-a-specialization-in-a-routine-local-type-section-desyncs-the-parse }
  { ...and the pasted region's own provenance, which the adjustment above cannot
    supply: these tokens are the TEMPLATE's, not this file's. Without it the
    specialized body's diagnostics carried fgl.pp's line numbers under the
    program's file name. }
  PasSpliceTokFile(at, subCount, TemplateSrcKeyOfTok(tokStart));
  AdjustPass2Spans(at, subCount);
  SpecializeStreamAt := subCount;
end;

procedure SpecializeStream(tokStart, count: Integer; const specName: AnsiString);
{ Splice at the parse cursor: the parser reads the inserted tokens next. }
var n: Integer;
begin
  n := SpecializeStreamAt(tokStart, count, specName, TokPos);
  if n < 0 then Error('specialize splice');   { n is used; keeps the FPC seed quiet }
end;

{ ONE token of a generic template's source into the template pool.

  Three sites buffered a template token and each wrote out the same five field
  assignments; a sixth field -- the source spelling -- had to be added to all
  three, which is the moment the copies stop being a style question. The
  per-site part is the counter that gets bumped afterwards (a template's
  TokCount, a running local, a generic method's TokCount), and that stays at the
  call site because it genuinely differs.

  The spelling channel is the reason this exists: SOffset/SLen holds text only
  for identifiers and strings, so a template buffered without TokSrcOff/
  TokSrcLen loses every `:` and `;` in its body, and the specialization spliced
  from it can only print a `near:` window full of holes.
  bug-a-the-near-context-window-is-stale-after-a-token-splice }
procedure CaptureTemplateTokenFrom(cur: Integer);
begin
  if TemplateTokenCount >= MAX_TEMPLATE_TOKENS then
    Error('generic template tokens overflow');
  TemplateTokens[TemplateTokenCount].Kind := Tokens[cur].Kind;
  TemplateTokens[TemplateTokenCount].IVal := Tokens[cur].IVal;
  TemplateTokens[TemplateTokenCount].Line := Tokens[cur].Line;
  TemplateTokens[TemplateTokenCount].SOffset := Tokens[cur].SOffset;
  TemplateTokens[TemplateTokenCount].SLen := Tokens[cur].SLen;
  TemplateSrcOff[TemplateTokenCount] := TokSrcOff[cur];
  TemplateSrcLen[TemplateTokenCount] := TokSrcLen[cur];
  CaptureTemplateDirs(TemplateTokenCount, cur);
  Inc(TemplateTokenCount);
end;

function TokSpecGroupEnd(at: Integer): Integer;
{ Tokens[at] is `<`: the index of the `>` that closes it when what lies between
  is a comma-separated list of CONCRETE type-argument tokens, else -1. The same
  question NestedSpecGroup asks of the template arena, asked of the live token
  stream. }
var j: Integer; scanning: Boolean;
begin
  TokSpecGroupEnd := -1;
  if (at >= TokCount) or (Tokens[at].Kind <> tkLt) then Exit;
  j := at + 1;
  scanning := True;
  while scanning do
  begin
    if j >= TokCount then Exit;
    if not IsConcreteTypeArgKind(Tokens[j].Kind) then Exit;
    Inc(j);
    if (j < TokCount) and (Tokens[j].Kind = tkComma) then Inc(j)
    else scanning := False;
  end;
  if (j >= TokCount) or (Tokens[j].Kind <> tkGt) then Exit;
  TokSpecGroupEnd := j;
end;

function TokGroupIsTemplateOwnParams(ti, at: Integer): Boolean;
{ Tokens[at] is `<`: does the group spell template ti's OWN type parameters, in
  order? `TOuter<T>` inside `TOuter<T>` means THIS specialization and is handled
  by SelfSpecGroupEnd at substitution time; `TOuter<ShortInt>` and, for two
  parameters, `TPair<V, K>` do not -- order is part of the identity. }
var j, k, np: Integer;
begin
  TokGroupIsTemplateOwnParams := False;
  np := TemplateNParams[ti];
  if np <= 0 then Exit;
  if (at >= TokCount) or (Tokens[at].Kind <> tkLt) then Exit;
  j := at + 1;
  for k := 0 to np - 1 do
  begin
    if j >= TokCount then Exit;
    if Tokens[j].Kind <> tkIdent then Exit;
    if not TokenCaseEqual(j,
                     TemplateParamNames[ti * MAX_TEMPLATE_PARAMS + k]) then Exit;
    Inc(j);
    if k < np - 1 then
    begin
      if (j >= TokCount) or (Tokens[j].Kind <> tkComma) then Exit;
      Inc(j);
    end;
  end;
  if (j >= TokCount) or (Tokens[j].Kind <> tkGt) then Exit;
  TokGroupIsTemplateOwnParams := True;
end;

function TokInSpecArgs(at: Integer): Boolean;
{ Is Tokens[at] an argument of a `specialize G<...>`? `TBox<TNode<T>>` in the
  body of TNode<T>: the inner group is part of the outer one's name. }
var j, depth: Integer;
begin
  TokInSpecArgs := False;
  j := at - 1;
  depth := 0;
  while j > 1 do
  begin
    if Tokens[j].Kind = tkGt then Inc(depth)
    else if Tokens[j].Kind = tkLt then
    begin
      if depth = 0 then
      begin
        TokInSpecArgs := (Tokens[j - 2].Kind = tkIdent) and TokenCaseEqual(j - 2, 'specialize');
        Exit;
      end;
      Dec(depth);
    end
    else if (Tokens[j].Kind <> tkComma) and not IsConcreteTypeArgKind(Tokens[j].Kind) then Exit;
    Dec(j);
  end;
end;

function DelphiSelfSpecNeedsKeyword(ti, cur, limit: Integer; const templateName: AnsiString): Boolean;
{ Does Tokens[cur] open a mode-Delphi reference to a DIFFERENT specialization of
  the template being captured, from inside that template's own body?

  A different TEMPLATE's group (`TBox<ShortInt>`) is already collapsed to an
  alias before capture: DelphiRewriteGenericUses sweeps the rest of the stream
  from each template's own end, so TBox's sweep reaches TOuter's body. The
  template's OWN name is the one case no sweep covers -- ParseGenericTemplateNamed
  starts its sweep AFTER its own tokens, deliberately, because `TOuter<T>` in
  there means this specialization and must NOT become an alias.

  That left `TOuter<ShortInt>` with no owner at all. SpecializeToBuffer rewrote
  the bare name to the specialization being built and SelfSpecGroupEnd correctly
  declined to drop the argument list, so the output was `TOuter$LongInt<ShortInt>`
  and the diagnostic was `expected ':' before '>'` -- an internal minted name
  leaking at the user.

  The objfpc spelling of the same declaration, `specialize TOuter<ShortInt>`,
  has always worked: the literal keyword is what NestedSpecGroup keys on, so the
  prerequisite is registered and the group collapses to `TOuter$ShortInt`. So
  this is not a missing feature, it is one surface not reaching the machinery
  the other one reaches -- and the fix is to normalise the surface at capture
  rather than to grow a second recognizer downstream.
  bug-p-a-different-specialization-of-the-same-template-inside-its-own-body }
var gEnd: Integer;
begin
  DelphiSelfSpecNeedsKeyword := False;
  if Tokens[cur].Kind <> tkIdent then Exit;
  if not TokenCaseEqual(cur, templateName) then Exit;
  if (cur + 1 >= limit) or (Tokens[cur + 1].Kind <> tkLt) then Exit;
  { already spelled `specialize TOuter<...>`: nothing to normalise }
  if (cur > 0) and (Tokens[cur - 1].Kind = tkIdent) and
     TokenCaseEqual(cur - 1, 'specialize') then Exit;
  gEnd := TokSpecGroupEnd(cur + 1);
  if (gEnd < 0) or (gEnd >= limit) then Exit;
  if TokGroupIsTemplateOwnParams(ti, cur + 1) and not TokInSpecArgs(cur) then Exit;
  DelphiSelfSpecNeedsKeyword := True;
end;

procedure CaptureSyntheticSpecializeKeyword;
{ Append the identifier `specialize` to the template arena. SYNTHETIC: no source
  range exists for it, so the spelling channel stays empty and the `near:` window
  falls back to SOffset/SLen -- which for an identifier IS its text. }
const kw = 'specialize';
var j: Integer;
begin
  if TemplateTokenCount >= MAX_TEMPLATE_TOKENS then
    Error('generic template tokens overflow');
  if not TokCharFits(TokCharLen + Length(kw)) then Error('token char pool overflow');
  TemplateTokens[TemplateTokenCount].Kind := tkIdent;
  TemplateTokens[TemplateTokenCount].IVal := 0;
  TemplateTokens[TemplateTokenCount].Line := 0;
  TemplateTokens[TemplateTokenCount].SOffset := TokCharLen;
  TemplateTokens[TemplateTokenCount].SLen := Length(kw);
  TemplateSrcOff[TemplateTokenCount] := 0;
  TemplateSrcLen[TemplateTokenCount] := 0;
  CaptureSyntheticTemplateDirs(TemplateTokenCount);
  for j := 1 to Length(kw) do
  begin
    TokChars[TokCharLen] := kw[j];
    Inc(TokCharLen);
  end;
  Inc(TemplateTokenCount);
end;

procedure ParseGenericTemplateNamed(const templateNameIn: AnsiString; delphiForm: Boolean); forward;
function OrdinalNameToTk(const nm: AnsiString): TTypeKind; forward;
function BuiltinTypeNameTk(const nm: AnsiString): TTypeKind; forward;   { body in pasparser_lval.inc, which also CALLS it above the body (the type-helper type-name receiver). pxx pre-scans and does not need this; FPC does. }
function StringTypeNameKind(const nm: AnsiString): TTypeKind; forward;   { same file, same reason, and the operator-operand door in pasparser_call.inc calls it EARLIER than either — `shortstring` is the one builtin string name BuiltinTypeNameTk deliberately excludes, so the operand resolver has to ask this one too. Caught by gate.sh quick's FPC seed canary, which is the only instrument that sees a declaration-order break: pxx prescans headers and compiles it happily. }
function QualArgAliasName(const path: AnsiString): AnsiString; forward;
procedure EmitQualAliasDecl(const aliasNm, path: AnsiString); forward;   { both bodies live below their first CALL (the qualified-type-name-as-generic-argument arms). pxx resolves across the unit; FPC resolves in source order and the seed build fails without these. }
procedure QualPush(k: TTokenKind; const txt: AnsiString; ln: Integer); forward;   { same reason again: the class-nested hoist above DelphiRewriteGenericUses is a fifth filler of the prerequisite buffer and sits above every one of its routines. }
procedure PrereqPushRaw(const t: TRawToken); forward;
procedure BeginPrereqs; forward;
procedure FlushPrereqs(at: Integer; needsTypeKeyword: Boolean; var nInserted: Integer); forward;   { same reason: DelphiRewriteGenericUses is the one prerequisite door ABOVE the buffer's own routines. }

{ Every name whose meaning DEPENDS ON A SPECIALIZATION, read straight out of
  Tokens[] rather than out of Templates[]. Two kinds, one concept:

    - a template's PARAMETER names          -- `TDict<TKey, TValue>`
    - the type names its BODY declares      -- `TDict<..> = class type TPair = ..`

  Both are meaningless until the template that owns them is specialized, and a
  generic argument spelled with either must go down the deferred / nested-
  prerequisite path instead of being minted into a concrete alias. They are
  collected by ONE procedure on purpose: the parameter case was fixed first and
  the nested-type case walked straight through it, which is the two-mechanisms-
  for-one-concept smell from root-cause-over-microfix.md.
  bug-p-a-nested-type-of-the-enclosing-template-is-minted-as-a-concrete-generic-argument

  Why it cannot come from Templates[]: the sweep for template ti runs the moment
  ti is DECLARED, and a use of ti inside a LATER template's body carries that
  later template's parameters and nested types. `TCmp<TKey>` written in `TDict<TKey, TValue>`'s
  body is swept while TDict does not exist yet, so TKey is nobody's registered
  parameter, the group reads as concrete, and `TCmp$TKey` is minted -- a class
  whose streamed body says `Val: TKey` and reports `unknown type: TKey` from
  TCmp's own line, which the user did not ask to be specialized.
  bug-p-a-generic-argument-that-is-another-templates-parameter-is-minted-as-a-concrete-type

  The enabling fact is the one wall 6 used: LexAll fills Tokens[] COMPLETELY
  before the parser starts, so the later template's header is already there as
  tokens. It is unparsed, not unavailable.

  A header is `Name < ... > =` -- the `=` is what separates it from a USE, which
  is followed by `;`, `)`, `.` or a type opener, never by `=`. (`a < b >= c`
  lexes `>=` as tkGe, so a comparison cannot spell this shape.) Constraints are
  skipped: in `<T: TObject; U>` only T and U are parameter names.

  A REJECTED alternative, recorded because it looks like the tidier answer: flip
  the test to a whitelist -- mint only what is CONCRETE at sweep time (a builtin,
  or a type already declared). It is wrong for the reason this whole ticket is
  about. "Concrete" and "already parsed" are not the same property, and a
  whitelist conflates them: a perfectly concrete top-level type declared AFTER
  the template would fail the test and be deferred, with nothing to re-trigger
  the sweep. That is the parse-order dependence this collector exists to remove,
  reintroduced from the other side.

  Deliberately UNSCOPED -- it is every such name in the file, not just the ones
  in scope at the use. That over-approximates toward "defer to the nested
  path", which yields an honest error rather than a wrong class, and is the
  opposite of the direction wall 6's ticket warns about
  (`do not weaken the prerequisite scan`). The cost is a real type that happens
  to share a name with somebody's type parameter; the benefit is that the check
  does not depend on parse order, which is the whole defect. }
const MAX_SPEC_BOUND_NAMES = 512;
var
  SpecBoundNameOff : array[0..MAX_SPEC_BOUND_NAMES-1] of Integer;
  SpecBoundNameLen : array[0..MAX_SPEC_BOUND_NAMES-1] of Integer;
  SpecBoundNameCount : Integer;

{ Harvest the type names declared INSIDE one template's body, and report where
  that body ends so the caller can resume past it. `afterEq` is the token just
  after the header's `=`.

  Body extent by depth, not by a second parser: `class` / `record` / `object` /
  `interface` / `case` open, `end` closes. `class` opens only when it is not
  `class function|procedure|var|operator|of` -- the modifier spelling, which is
  everywhere in a real class body. A header with no body at all (`= class;` or
  an alias `= TBar<T>;`) simply runs to its `;`.

  Inside the extent, a name is declared when a `type` section is open and an
  identifier is followed by `=`. The section state is what keeps
  `procedure P(a: Integer = 0)` from registering `Integer` as a nested type --
  the `procedure` closes the section before the default value is reached, and
  registering `Integer` would have deferred every `TBox<Integer>` in the file.
  `public type PT = ^T;` works because the visibility keyword precedes `type`.

  Not shared with GenericMethodBodyEnd: that one matches begin/case/end over a
  STATEMENT body, which is a different grammar with a different opener set. }
{ A `class` token met while COUNTING BODY DEPTH: does it open a body that an
  `end` will close?

  Three answers, and the two hand-rolled copies of this decision each got a
  DIFFERENT two of them right, which is why it is one function now
  (devdocs/dev/normalise-dont-special-case.md):

    Result = True                   -- a real body; the caller counts it.
    Result = False, bodilessEnd < 0 -- a MEMBER PREFIX: `class function`,
                                       `class procedure`, `class var`,
                                       `class const`, `class property`,
                                       `class of`, and the soft-keyword
                                       `class constructor/destructor/operator`.
                                       Nothing to skip.
    Result = False, bodilessEnd >= 0 -- a BODILESS DECLARATION that closes on
                                       its own semicolon, whose index this is.
                                       All four spellings: `class;`,
                                       `class(TBase);`, `class abstract(TBase);`,
                                       `class sealed(TBase);`.

  A THIRD copy of the question sits just above the template capture's depth loop
  and is deliberately NOT routed here: it asks whether the WHOLE declaration is
  bodyless starting from the `=`, and it answers for `interface` and for
  `class of T;` as well, which are not this function's subject.

  Getting the bodiless arm wrong at a NESTED level is what walled the
  rtl-generics corpus. `TEnumerator = class(TCustomListEnumerator<T>);` inside
  TList's own `type` section left depth one too high, so TList's `end` closed
  the wrong level and the capture ran on for 10,914 tokens (every other template
  in that corpus captures at most 1,677). It swallowed TCustomDictionary, whose
  `FEqualityComparer: IEqualityComparer<TKey>` was then registered as a nested
  prerequisite OF TList, under TList's substitution set -- where `TKey` is not a
  parameter, so it stayed literal and was minted as the alias
  `IEqualityComparer$TKey`, and `unknown type: TKey` was raised inside the
  specialized body in generics.defaults.pas.
  bug-p-the-rtl-generics-corpus-stops-on-tkey-in-a-tlist-body }
function ClassTokIsModifier(at: Integer): Boolean;
{ `class function`, `class var`, `class of`: this `class` is no type of its own.
  Behind a `=` it always is, whatever its first member is: `T = class procedure
  P; end`.
  bug-p-a-class-that-starts-with-a-method-loses-the-generic-uses-behind-it }
begin
  if at + 1 >= TokCount then Result := False
  else if Tokens[at + 1].Kind = tkOf then Result := True
  else if (at > 0) and (Tokens[at - 1].Kind = tkEq) then Result := False
  else
    Result := (Tokens[at + 1].Kind = tkFunction) or (Tokens[at + 1].Kind = tkProcedure) or
              (Tokens[at + 1].Kind = tkVar) or (Tokens[at + 1].Kind = tkConst) or
              (Tokens[at + 1].Kind = tkProperty) or
              ((Tokens[at + 1].Kind = tkIdent) and
               (TokenCaseEqual(at + 1, 'operator') or
                TokenCaseEqual(at + 1, 'constructor') or
                TokenCaseEqual(at + 1, 'destructor')));
end;

function ClassTokOpensBody(at: Integer; var bodilessEnd: Integer): Boolean;
var k, pdepth: Integer;
begin
  bodilessEnd := -1;
  ClassTokOpensBody := True;
  if at + 1 >= TokCount then Exit;
  if ClassTokIsModifier(at) then
  begin
    ClassTokOpensBody := False;
    Exit;
  end;
  k := at + 1;
  while (k < TokCount) and (Tokens[k].Kind = tkIdent) and
        (TokenCaseEqual(k, 'abstract') or
         TokenCaseEqual(k, 'sealed')) do Inc(k);
  if (k < TokCount) and (Tokens[k].Kind = tkLParen) then
  begin
    pdepth := 0;
    while k < TokCount do
    begin
      if Tokens[k].Kind = tkLParen then Inc(pdepth)
      else if Tokens[k].Kind = tkRParen then
      begin
        Dec(pdepth);
        if pdepth <= 0 then begin Inc(k); Break; end;
      end;
      Inc(k);
    end;
  end;
  { ...and past a hint directive: `TB = class(TBase) deprecated;` is bodiless
    and was read as opening a body. Non-generic sibling of the same omission in
    the template capture's bodyless arm. }
  SkipHintDirectiveToks(k);
  if (k < TokCount) and (Tokens[k].Kind = tkSemicolon) then
  begin
    bodilessEnd := k;
    ClassTokOpensBody := False;
  end;
end;

procedure CollectNestedTypeNames(afterEq: Integer; var resumeAt: Integer);
var j, depth, bEnd: Integer;
    inTypeSec: Boolean;
begin
  j := afterEq;
  { `packed record`, `bitpacked record` }
  while (j < TokCount) and (Tokens[j].Kind = tkIdent) and
        (TokenCaseEqual(j, 'packed') or TokenCaseEqual(j, 'bitpacked')) do
    Inc(j);
  if j >= TokCount then begin resumeAt := TokCount; Exit; end;

  if (Tokens[j].Kind = tkClass) or (Tokens[j].Kind = tkRecord) or
     ((Tokens[j].Kind = tkIdent) and
      (TokenCaseEqual(j, 'interface') or TokenCaseEqual(j, 'object'))) then
  begin
    depth := 0;
    inTypeSec := False;
    while j < TokCount do
    begin
      if Tokens[j].Kind = tkEnd then
      begin
        Dec(depth);
        if depth <= 0 then begin resumeAt := j; Exit; end;
      end
      else if (Tokens[j].Kind = tkRecord) or (Tokens[j].Kind = tkCase) then
        Inc(depth)
      else if (Tokens[j].Kind = tkIdent) and (Tokens[j - 1].Kind <> tkOf) and
              (TokenCaseEqual(j, 'interface') or TokenCaseEqual(j, 'object')) then
        Inc(depth)
      { `TFn = function(a: T): U`, `F: procedure of object`: a type, the section
        goes on behind it
        bug-p-a-nested-type-behind-a-function-type-in-a-generic-is-unknown }
      else if (Tokens[j].Kind in [tkFunction, tkProcedure]) and
              (Tokens[j - 1].Kind in [tkEq, tkColon]) then
      begin
        { past its parameters: `const a: T` is no const section }
        if (j + 1 < TokCount) and (Tokens[j + 1].Kind = tkLParen) then
        begin
          bEnd := 0;
          repeat
            Inc(j);
            if Tokens[j].Kind = tkLParen then Inc(bEnd)
            else if Tokens[j].Kind = tkRParen then Dec(bEnd);
          until (bEnd = 0) or (j >= TokCount - 1);
        end;
      end
      else if Tokens[j].Kind = tkClass then
      begin
        { `= class;` / `= class(TBase);` / `= class abstract(TBase);` opens NO
          body, so it must not touch depth -- at ANY nesting level. Handling
          only the outermost one was one arm of this bug: rtl-generics nests
          `TEnumerator = class(TCustomListEnumerator<T>);` inside TList's own
          `type` section, which inflated depth by one and made TList's `end`
          close the wrong level. The decision itself now lives in exactly one
          place; see ClassTokOpensBody, and the bug it cost:
          bug-p-a-bodiless-class-with-a-parent-swallows-the-rest-of-the-type-section }
        if ClassTokOpensBody(j, bEnd) then
          Inc(depth)
        else if bEnd >= 0 then
        begin
          if depth = 0 then begin resumeAt := bEnd; Exit; end;
          j := bEnd;
        end;
      end
      else if Tokens[j].Kind = tkType then inTypeSec := True
      else if (Tokens[j].Kind = tkVar) or (Tokens[j].Kind = tkConst) or
              (Tokens[j].Kind = tkProcedure) or (Tokens[j].Kind = tkFunction) or
              (Tokens[j].Kind = tkProperty) then inTypeSec := False
      else if (Tokens[j].Kind = tkIdent) and
              (TokenCaseEqual(j, 'constructor') or
               TokenCaseEqual(j, 'destructor')) then inTypeSec := False
      else if inTypeSec and (Tokens[j].Kind = tkIdent) and
              (j + 1 < TokCount) and (Tokens[j + 1].Kind = tkEq) then
      begin
        if SpecBoundNameCount < MAX_SPEC_BOUND_NAMES then
        begin
          SpecBoundNameOff[SpecBoundNameCount] := Tokens[j].SOffset;
          SpecBoundNameLen[SpecBoundNameCount] := Tokens[j].SLen;
          Inc(SpecBoundNameCount);
        end;
      end;
      Inc(j);
    end;
    { Ran off the end without depth returning to 0. resumeAt := TokCount makes
      the CALLER's scan jump to the end of the stream, silently abandoning every
      declaration after this one. }
    if PxxDbgEnabled('p.specbound') then
      writeln('PXXDBG p.specbound RUNAWAY from tok=', afterEq,
              ' depth=', depth, ' -- rest of stream (', TokCount - afterEq,
              ' tokens) NOT scanned');
    resumeAt := TokCount;
  end
  else
  begin
    { an alias header -- no body, nothing nested to declare }
    while (j < TokCount) and (Tokens[j].Kind <> tkSemicolon) do Inc(j);
    resumeAt := j;
  end;
end;

procedure DropKnownBoundNames(from: Integer);
{ keep of the names from `from` on those not in the table already }
var i, k: Integer; known: Boolean;
begin
  i := from;
  while i < SpecBoundNameCount do
  begin
    known := False;
    for k := 0 to from - 1 do
      if CaseEqual(GetTokenStrFromRaw(SpecBoundNameOff[k], SpecBoundNameLen[k]),
                   GetTokenStrFromRaw(SpecBoundNameOff[i], SpecBoundNameLen[i])) then known := True;
    if known then
    begin
      Dec(SpecBoundNameCount);
      SpecBoundNameOff[i] := SpecBoundNameOff[SpecBoundNameCount];
      SpecBoundNameLen[i] := SpecBoundNameLen[SpecBoundNameCount];
    end
    else
      Inc(i);
  end;
end;

procedure CollectSpecializationBoundNamesFromTokens;
var i, j, savedCount: Integer;
    ok, wantName: Boolean;
    dbgI: Integer;
    dbgArg: AnsiString;
begin
  SpecBoundNameCount := 0;
  i := 0;
  while i + 2 < TokCount do
  begin
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkLt) then
    begin
      { walk the group, collecting the names that start each entry. Collected
        speculatively and rolled back below if the group turns out to be a USE
        -- which is why savedCount exists rather than a two-pass scan. }
      savedCount := SpecBoundNameCount;
      j := i + 2;
      ok := True;
      wantName := True;
      while ok and (j < TokCount) and (Tokens[j].Kind <> tkGt) do
      begin
        if Tokens[j].Kind = tkIdent then
        begin
          if wantName then
          begin
            if SpecBoundNameCount < MAX_SPEC_BOUND_NAMES then
            begin
              SpecBoundNameOff[SpecBoundNameCount] := Tokens[j].SOffset;
              SpecBoundNameLen[SpecBoundNameCount] := Tokens[j].SLen;
              Inc(SpecBoundNameCount);
            end;
            wantName := False;
          end;
          Inc(j);
        end
        else if Tokens[j].Kind = tkComma then begin wantName := True; Inc(j); end
        else if Tokens[j].Kind = tkSemicolon then begin wantName := True; Inc(j); end
        else if Tokens[j].Kind = tkColon then
        begin
          { a constraint list runs to the next `;` or `>` and names no parameter }
          Inc(j);
          while (j < TokCount) and (Tokens[j].Kind <> tkSemicolon) and
                (Tokens[j].Kind <> tkGt) do Inc(j);
        end
        else ok := False;
      end;
      { A HEADER is followed by `=` -- but so are several USES, so the `=` alone
        is not enough and treating it as enough is
        regression-test-pascal-conformance-shard0-6-2:

            const P: ^specialize TTest<LongInt> = Nil;

        is `Ident < Ident > =`, so `LongInt` was harvested as though it were a
        template PARAMETER name. Every later specialization spelled with that
        name then looked like a param form and was left un-rewritten. It bit
        only the type names that lex as tkIdent -- longint, cardinal, int64,
        qword, smallint, word, shortint and every user alias -- because the walk
        below only records tkIdent. Exactly ten spellings get a dedicated kind
        in lexer.inc (boolean byte char double extended integer longword real
        single string -- ten spellings over nine kinds, `byte` shares
        tkInteger_T), and those can never be harvested. That is why the failure
        looked like it cared which type it was: the failing set and the passing
        set are two disjoint lists of NAMES.

        A declaration's left-hand side can only follow the `type` keyword, the
        `;` that ended the previous declaration, or -- in objfpc mode -- the
        `generic` keyword that introduces it. Test for those, rather than trying
        to enumerate the ways a use can be spelled.

        THE `generic` ARM IS NOT OPTIONAL AND ITS ABSENCE WAS A REGRESSION.
        The first version of this whitelist listed only `type` and `;`, in a
        comment that asserted those were the only two. That is true of the
        Delphi surface (`TDict<TKey, TValue> = class`) and false of objfpc
        (`generic TDict<TKey, TValue> = class`), where the name is preceded by
        `generic` and nothing else. Every objfpc header therefore failed the
        test, its parameters were never harvested, and a use of one of them as
        an argument -- `C: specialize TCmp<TKey>` -- was minted as a CONCRETE
        specialization instead of being deferred, so the template's own `Val: T`
        came back as `unknown type: TKey`.
        regression-test-core-test-generic-arg-is-enclosing-template-param-objfpc.
        `generic` carries no dedicated token kind; it lexes as tkIdent. }
      if ok and (j + 1 < TokCount) and (Tokens[j].Kind = tkGt) and
         (Tokens[j + 1].Kind = tkEq) and
         ((i = 0) or (Tokens[i-1].Kind = tkType) or
          (Tokens[i-1].Kind = tkSemicolon) or
          ((Tokens[i-1].Kind = tkIdent) and
           TokenCaseEqual(i-1, 'generic'))) then
      begin
        { a header -- keep the parameter names, then harvest the names its BODY
          declares, and resume past the whole declaration }
        savedCount := i;
        CollectNestedTypeNames(j + 2, i);
        if PxxDbgEnabled('p.specbound') and (i > savedCount + 1) then
          writeln('PXXDBG p.specbound JUMP ', savedCount, ' -> ', i,
                  ' (skipped ', i - savedCount, ' tokens) header=', GetTokenStr(savedCount));
      end
      { a generic ROUTINE's header, `function TU.Group<K, V>(`, names its
        parameters too  bug-p-a-generic-routines-second-parameter-is-an-unknown-type }
      else if ok and (j < TokCount) and (Tokens[j].Kind = tkGt) and (i > 0) and
              ((Tokens[i-1].Kind = tkFunction) or (Tokens[i-1].Kind = tkProcedure) or
               ((i > 2) and (Tokens[i-1].Kind = tkDot) and
                ((Tokens[i-3].Kind = tkFunction) or (Tokens[i-3].Kind = tkProcedure)))) then
        DropKnownBoundNames(savedCount)
      else
        SpecBoundNameCount := savedCount;   { a use, or malformed -- forget them }
    end;
    Inc(i);
  end;
  { The cap is silent: past MAX_SPEC_BOUND_NAMES a real type-parameter name is
    simply not recorded, and the only symptom is a specialization later taking
    the alias path instead of the deferred one -- i.e. an alias minted into the
    TEMPLATE's unit naming a parameter that does not exist there. Report the
    occupancy so a near-miss is visible before it becomes a wall. }
  if PxxDbgEnabled('p.specbound') then
  begin
    writeln('PXXDBG p.specbound names=', SpecBoundNameCount,
            ' cap=', MAX_SPEC_BOUND_NAMES,
            ' overflow=', Ord(SpecBoundNameCount >= MAX_SPEC_BOUND_NAMES),
            ' tokcount=', TokCount);
  end;
  { ...and WHICH names, because the count answers the wrong half of the question.
    An occupancy of 294/512 says the table did not overflow; it does not say the
    name you care about is IN it, and a name that was never collected and a name
    that was collected but not consulted produce the identical symptom -- a
    specialization taking the alias path instead of the deferred one. Two
    mechanisms, one wall, and the count cannot separate them.
    `PXXDBG=p.specbound:names` to list, `:<Name>` to ask about one. }
  if PxxDbgArg('p.specbound') <> '' then
  begin
    dbgArg := PxxDbgArg('p.specbound');
    for dbgI := 0 to SpecBoundNameCount - 1 do
      if (dbgArg = 'names') or
         CaseEqual(dbgArg, GetTokenStrFromRaw(SpecBoundNameOff[dbgI],
                                              SpecBoundNameLen[dbgI])) then
        writeln('PXXDBG p.specbound   [', dbgI, '] ',
                GetTokenStrFromRaw(SpecBoundNameOff[dbgI], SpecBoundNameLen[dbgI]));
  end;
end;

{ Does Tokens[k] spell this identifier? `object`, `interface`, `implementation`
  and friends are tkIdent -- there is no token kind for them. }
var
  { where an identifier has a `<` or a `=` behind it, in stream order: the
    generic sweeps below ask about nothing else, and they cross the whole stream
    once per template per round. Of TokSpliceGen and TokCount.
    perf-p-uses-generics-collections-takes-24-seconds-to-compile }
  GenLtPos, GenEqPos: array of Integer;
  GenLtN, GenEqN: Integer;
  GenIdxGen: Integer = -1;
  GenIdxToks: Integer = -1;

procedure GenIndexSync;
var i: Integer;
begin
  if (GenIdxGen = TokSpliceGen) and (GenIdxToks = TokCount) then Exit;
  GenIdxGen := TokSpliceGen;
  GenIdxToks := TokCount;
  GenLtN := 0;
  GenEqN := 0;
  for i := 0 to TokCount - 2 do
    if Tokens[i+1].Kind = tkLt then
    begin
      if GenLtN >= Length(GenLtPos) then SetLength(GenLtPos, GenLtN * 2 + 1024);
      GenLtPos[GenLtN] := i;
      Inc(GenLtN);
    end
    else if Tokens[i+1].Kind = tkEq then
    begin
      if GenEqN >= Length(GenEqPos) then SetLength(GenEqPos, GenEqN * 2 + 1024);
      GenEqPos[GenEqN] := i;
      Inc(GenEqN);
    end;
end;

function NextLtAt(i: Integer): Integer;
{ the first token from i on with a `<` behind it; TokCount when there is none }
var lo, hi, m: Integer;
begin
  GenIndexSync;
  lo := 0;
  hi := GenLtN;
  while lo < hi do
  begin
    m := (lo + hi) div 2;
    if GenLtPos[m] < i then lo := m + 1 else hi := m;
  end;
  if lo < GenLtN then Result := GenLtPos[lo] else Result := TokCount;
end;

function NamedDeclBetween(a, b, u: Integer): Boolean;
{ is there a `name =` in Tokens[a..b-1] with the name of token u }
var lo, hi, m: Integer; nm: AnsiString;
begin
  Result := True;
  GenIndexSync;
  lo := 0;
  hi := GenEqN;
  while lo < hi do
  begin
    m := (lo + hi) div 2;
    if GenEqPos[m] < a then lo := m + 1 else hi := m;
  end;
  nm := GetTokenStrFromRaw(Tokens[u].SOffset, Tokens[u].SLen);
  while (lo < GenEqN) and (GenEqPos[lo] < b) do
  begin
    if (Tokens[GenEqPos[lo]].Kind = tkIdent) and TokenCaseEqual(GenEqPos[lo], nm) then Exit;
    Inc(lo);
  end;
  Result := False;
end;

function DGenIdentIs(k: Integer; const s: AnsiString): Boolean;
begin
  { asked of every token of every unit, once per template: no string is built }
  DGenIdentIs := (Tokens[k].Kind = tkIdent) and TokenCaseEqual(k, s);
end;

{ `X = object ... end` / `X = packed object`: t opens a body. prev is the kind
  of the token before it. }
function RawOpensObject(const t: TRawToken; prev: TTokenKind): Boolean;
begin
  RawOpensObject := (t.Kind = tkIdent) and ((prev = tkEq) or (prev = tkPacked)) and
                    CaseEqual(GetTokenStrFromRaw(t.SOffset, t.SLen), 'object');
end;

{ Does the `class` at k open a BODY? A modifier (`class function`, `class of`,
  ...) opens nothing, and a bodiless `TFwd = class;` / `TD = class(TB);` closes
  on its own semicolon. Same two exemptions CollectNestedTypeNames documents,
  and the same bug they exist for
  (bug-p-a-bodiless-class-with-a-parent-swallows-the-rest-of-the-type-section). }
function DGenClassOpensBody(k, limit: Integer): Boolean;
var kk, pd: Integer;
begin
  DGenClassOpensBody := False;
  if (k + 1 < limit) and ClassTokIsModifier(k) then Exit;
  kk := k + 1;
  while (kk < limit) and (DGenIdentIs(kk, 'abstract') or DGenIdentIs(kk, 'sealed')) do Inc(kk);
  if (kk < limit) and (Tokens[kk].Kind = tkLParen) then
  begin
    pd := 0;
    while kk < limit do
    begin
      if Tokens[kk].Kind = tkLParen then Inc(pd)
      else if Tokens[kk].Kind = tkRParen then
      begin
        Dec(pd);
        if pd <= 0 then begin Inc(kk); Break; end;
      end;
      Inc(kk);
    end;
  end;
  DGenClassOpensBody := (kk >= limit) or (Tokens[kk].Kind <> tkSemicolon);
end;

{ Where a minted alias declaration for the use at useIdx must go: immediately
  BEFORE the top-level declaration that contains that use, or -1 when the use is
  not in the same open type section as fromIdx.

  The alias is pinned between two constraints and only one position satisfies
  both. Measured on the identical program with the declaration hand-written in
  all three positions (frankP, 2026-08-30):

    A  behind the TEMPLATE (what this rewrite did)   `unknown type: TOuter`
    B  before the declaration that USES it           compiles, prints 8
    C  at the END of the type section                `unknown type: TBox_TOuter`

  A fails because the alias names types declared later in the section; C fails
  because the alias is named by a declaration that comes earlier. B is the only
  anchor that can satisfy both, and it does so by construction: the use site is
  legal Pascal, so everything the alias names is already declared there, and
  nothing that refers to the alias can precede its own declaration.

  So: forward walk to useIdx tracking class/record body depth, remembering the
  position after every depth-0 `;`. The last one at or before the use is the
  anchor. It is NOT "scan back to the previous `;`" -- a use can sit in a class
  field (`F: TBox<TOuter>;`) where the nearest preceding `;` is inside the class
  body and a type declaration spliced there is nonsense.

  When the use is OUTSIDE fromIdx's type section (a `var` section, a routine
  body), the walk stops at the section's end and returns that -- position C,
  which is wrong for an in-section use and right here, because every user of the
  alias is then later by construction. One walk answers both: it stops at the
  use or at the section, whichever comes first. When fromIdx is not in a type
  section at all (the imported-unit caller splices after a `uses` clause) no
  depth-0 `;` is ever recorded and the answer is fromIdx -- today's position,
  with the callers' leading `type` keyword still doing its job.

  `case` is NOT counted -- a record variant part introduces no `end` of its own
  -- and `interface`/`object` are, because in a type section they are type
  constructors.

  ...EXCEPT that `of object` is not one. `TCb = function(x: Integer): Integer of
  object;` is a method-pointer type and its `object` opens NOTHING, so counting
  it added a depth this walk could never take back. ONE is enough to break a
  whole unit: with depth stuck above 0 the `implementation` arm below -- which
  is guarded on depth = 0 -- never fires, so the walk leaves the type section it
  exists to stop at, and the routine bodies it then crosses each Dec on their
  own `end` until the count happens to reach 0 again somewhere in the middle of
  the implementation. A depth-0 `;` there looks exactly like a type declaration
  boundary, so the minted alias was spliced BETWEEN TWO ROUTINE BODIES with no
  `type` in force: `unexpected token in a unit implementation section`, reported
  ~1750 lines before the use that caused it.

  NOT counting `object` at all is the wrong fix and the test says so: a real
  `TOld = object F: Integer; G: Integer; end` IS a body, and with it uncounted
  the `;` between its fields becomes a candidate anchor -- measured, the alias
  landed there (`; G : Integer ; TBox3$TArg specialize`). The discriminator is
  the PRECEDING TOKEN, not the word.

  This is the third entry in this walk's keyword list to be wrong and the third
  in a different direction: `constructor`/`destructor` were soft keywords absent
  from a list of hard ones; `implementation` is correctly soft; `object` is a
  real type constructor that is ALSO a modifier word.

  Found on rtl-generics' Generics.Defaults, which has five `of object` and had
  compiled end to end at 4f42b78b9 -- a corpus rung recorded green by two
  independent sessions with byte-identical figures, six days stale.
  bug-p-a-method-pointer-type-derails-the-delphi-generic-alias-anchor
  bug-p-a-delphi-mode-generic-argument-must-be-declared-before-the-template }
{ The closing `>` of a `< ... >` generic parameter list or argument group that
  starts at the tkLt at k, or -1 when this `<` does not start one.

  DGenDeclAnchor needs it because a generic PARAMETER LIST is not a type body
  and nothing inside it may feed the body-depth count. `TBox<T: class>` and
  `TRec<T: record>` both put a real tkClass / tkRecord token in the walk's path,
  one that opens nothing and has no `end`; each one crossed left the depth
  permanently high, with the same consequences `of object` had -- the walk ran
  past the section it exists to stop at and anchored the minted alias inside a
  routine body. `<T: constructor>` did not, only because `constructor` reaches a
  different arm; the three constraint spellings are one concept and are now
  handled as one.

  Skipping the whole group rather than special-casing each keyword also covers
  the argument form (`TBox<TArg>`), where the same reasoning applies for the
  same reason.

  Deliberately CONSERVATIVE about what it will call a group: preceded by an
  identifier, and containing nothing but identifiers, `,` `:` `.` and the two
  constraint keywords that are token kinds, with nesting counted so
  `TBox<TBox<T>>` closes correctly. Anything else -- notably a real `<`
  comparison -- returns -1 and the walk treats the token exactly as before. A
  guard that widened here would silently swallow declarations. }
function DGenAngleGroupEnd(k, limit: Integer): Integer;
var j, ad: Integer;
begin
  DGenAngleGroupEnd := -1;
  if (k <= 0) or (k >= limit) then Exit;
  if Tokens[k].Kind <> tkLt then Exit;
  if Tokens[k - 1].Kind <> tkIdent then Exit;
  ad := 0;
  j := k;
  while j < limit do
  begin
    if Tokens[j].Kind = tkLt then Inc(ad)
    else if Tokens[j].Kind = tkGt then
    begin
      Dec(ad);
      if ad = 0 then
      begin
        DGenAngleGroupEnd := j;
        Exit;
      end;
    end
    else if not ((Tokens[j].Kind = tkIdent) or (Tokens[j].Kind = tkComma) or
                 (Tokens[j].Kind = tkColon) or (Tokens[j].Kind = tkDot) or
                 (Tokens[j].Kind = tkClass) or (Tokens[j].Kind = tkRecord)) then Exit;
    Inc(j);
  end;
end;

function DGenDeclAnchor(fromIdx, useIdx: Integer): Integer;
var k, depth, paren, angEnd: Integer;
begin
  DGenDeclAnchor := fromIdx;
  depth := 0; paren := 0;
  k := fromIdx;
  while k < useIdx do
  begin
    angEnd := DGenAngleGroupEnd(k, useIdx);
    if angEnd > k then k := angEnd   { the Inc(k) below steps past the `>` }
    else if Tokens[k].Kind = tkLParen then Inc(paren)
    else if Tokens[k].Kind = tkRParen then Dec(paren)
    else if (Tokens[k].Kind = tkRecord) or
            (DGenIdentIs(k, 'object') and ((k = 0) or (Tokens[k-1].Kind <> tkOf))) or
            DGenIdentIs(k, 'interface') then
      Inc(depth)
    else if Tokens[k].Kind = tkClass then
    begin
      if DGenClassOpensBody(k, useIdx) then Inc(depth);
    end
    else if Tokens[k].Kind = tkEnd then
    begin
      Dec(depth);
      if depth < 0 then Exit;   { left the section -- keep what we have }
    end
    else if (depth = 0) and (paren = 0) then
    begin
      { The section ENDS here. Stop and keep the last position recorded, which
        is the end of the type section -- position C. C is wrong for a use
        INSIDE the section (the alias would come after a declaration that names
        it) and right for a use after it, because then every user is later by
        construction. The two cases are the same walk: it stops at the use, or
        it stops at the section, whichever comes first. }
      if (Tokens[k].Kind = tkVar) or (Tokens[k].Kind = tkConst) or
         (Tokens[k].Kind = tkBegin) or (Tokens[k].Kind = tkType) or
         (Tokens[k].Kind = tkUses) or (Tokens[k].Kind = tkAsm) or
         DGenIdentIs(k, 'implementation') or DGenIdentIs(k, 'threadvar') or
         DGenIdentIs(k, 'resourcestring') or DGenIdentIs(k, 'label') or
         DGenIdentIs(k, 'initialization') or DGenIdentIs(k, 'finalization') then
        Exit;
      { `X = procedure(...)` is a procedural TYPE and stays in the section; a
        bare `procedure`/`function` at depth 0 is a heading and ends it.

        `constructor` and `destructor` are headings too, and they were missing.
        They are SOFT keywords -- tkIdent, not a token kind -- so they did not
        read as absent the way a missing tkConstructor would have; there is no
        tkConstructor in this file to grep for and notice. The walk therefore
        ran straight past `constructor TFoo<T>.Create;`, through its body, and
        anchored the minted alias somewhere after it, so `var F: TFoo<Integer>`
        answered `unknown type: TFoo$Integer`. A template whose out-of-line
        method was a `procedure` was unaffected, which is what made it look
        like a specialization bug rather than a list with two of its four
        entries. There is no `X = constructor` form, so the tkEq guard cannot
        matter for these two; it is applied anyway so all four read alike and a
        fifth entry inherits the right shape.
        Regression from b613b5fcf, bisected: GOOD at b613b5fcf^ (binary
        8cb1778e7539), BAD at b613b5fcf (binary 5175d0569e42), both forced to
        recompute rather than accept a stamp.
        bug-p-an-out-of-line-generic-constructor-breaks-specialization }
      if ((Tokens[k].Kind = tkProcedure) or (Tokens[k].Kind = tkFunction) or
          DGenIdentIs(k, 'constructor') or DGenIdentIs(k, 'destructor')) and
         ((k = 0) or (Tokens[k-1].Kind <> tkEq)) then
        Exit;
      if Tokens[k].Kind = tkSemicolon then DGenDeclAnchor := k + 1;
    end;
    Inc(k);
  end;
end;

function LTypeHeaderEnd(h: Integer; var hasBody: Boolean): Integer; forward;
procedure LiftLocalTypeArgsOf(const fname: AnsiString; fromTok: Integer); forward;

function DGenIsRoutineHeading(k: Integer): Boolean;
{ Tokens[k] starts a routine's heading: not a procedural type, not a method
  named after a keyword. }
begin
  Result := False;
  if (k > 0) and (Tokens[k-1].Kind in [tkEq, tkColon, tkDot, tkLParen, tkComma, tkOf]) then Exit;
  if (Tokens[k].Kind = tkProcedure) or (Tokens[k].Kind = tkFunction) then Result := True
  else if DGenIdentIs(k, 'constructor') or DGenIdentIs(k, 'destructor') then
    Result := Tokens[k+1].Kind = tkIdent
  else if DGenIdentIs(k, 'operator') then
    Result := (k > 0) and ((Tokens[k-1].Kind = tkSemicolon) or (Tokens[k-1].Kind = tkClass));
end;

function DGenDeclEnd(d: Integer): Integer;
{ The `;` that ends the declaration Tokens[d] is in, class and record bodies
  stepped over; the last token when there is none. }
var q, dep, par: Integer;
begin
  q := d; dep := 0; par := 0;
  while (q < TokCount) and (Tokens[q].Kind <> tkEOF) do
  begin
    if Tokens[q].Kind = tkLParen then Inc(par)
    else if Tokens[q].Kind = tkRParen then Dec(par)
    else if (Tokens[q].Kind = tkRecord) or
            (DGenIdentIs(q, 'object') and (Tokens[q-1].Kind <> tkOf)) or
            (DGenIdentIs(q, 'interface') and (Tokens[q-1].Kind = tkEq) and
             (Tokens[q+1].Kind <> tkSemicolon)) then
      Inc(dep)
    else if Tokens[q].Kind = tkClass then
    begin
      if DGenClassOpensBody(q, TokCount) then Inc(dep);
    end
    else if Tokens[q].Kind = tkEnd then Dec(dep)
    else if (Tokens[q].Kind = tkSemicolon) and (dep <= 0) and (par <= 0) then Break;
    Inc(q);
  end;
  Result := q;
end;

function DGenRoutineEnd(k: Integer): Integer;
{ The last token of the routine whose local declarations or body start at
  Tokens[k], nested routines included. }
var q, dep: Integer; hasBody: Boolean;
begin
  q := k;
  while (q < TokCount) and (Tokens[q].Kind <> tkEOF) do
  begin
    if DGenIsRoutineHeading(q) then
    begin
      q := LTypeHeaderEnd(q, hasBody);
      if hasBody then q := DGenRoutineEnd(q) + 1;
    end
    else if (Tokens[q].Kind = tkBegin) or (Tokens[q].Kind = tkAsm) then
    begin
      dep := 0;
      while (q < TokCount) and (Tokens[q].Kind <> tkEOF) do
      begin
        if Tokens[q].Kind in [tkBegin, tkCase, tkTry, tkAsm] then Inc(dep)
        else if Tokens[q].Kind = tkEnd then
        begin
          Dec(dep);
          if dep = 0 then Break;
        end;
        Inc(q);
      end;
      if (q + 1 < TokCount) and (Tokens[q+1].Kind = tkSemicolon) then Inc(q);
      Result := q;
      Exit;
    end
    else if (Tokens[q].Kind = tkIdent) and (Tokens[q+1].Kind in [tkEq, tkLt, tkColon, tkComma]) then
      q := DGenDeclEnd(q) + 1
    else
      Inc(q);
  end;
  Result := q;
end;

function DGenItemAnchor(fromIdx, useIdx: Integer; var ownType: Boolean): Integer;
{ Where to declare the alias for the use at useIdx: in front of the top-level
  item it is in, which comes after every type the use can name. A type
  declaration takes it in its own section; a var/const section, a routine and
  the main block get a `type` section in front of them (ownType). fromIdx is at
  the top level, in a type section or just behind a uses clause. -1: not found.
  Declaring it at the sweep start put `TList<TRec>` of a unit's template ahead
  of the program's TRec, whenever the first use was in a routine, in the main
  block or in a later type section.
  bug-p-a-units-generic-of-a-program-type-first-used-in-code-is-an-unknown-type }
var i, k, h, secAt, implAt: Integer; hasBody, inType: Boolean;
begin
  Result := -1;
  ownType := False;
  implAt := -1;
  i := fromIdx;
  while (i < TokCount) and (Tokens[i].Kind <> tkEOF) do
  begin
    if DGenIdentIs(i, 'implementation') and (Tokens[i+1].Kind <> tkEq) then
    begin
      if PasSrcOfTok(i) = PasSrcOfTok(fromIdx) then implAt := i;   { else a later file's }
      Break;
    end;
    Inc(i);
  end;
  i := fromIdx;
  secAt := fromIdx;
  inType := True;
  while (i <= useIdx) and (Tokens[i].Kind <> tkEOF) do
  begin
    if DGenIsRoutineHeading(i) then
    begin
      h := i;
      if (h > fromIdx) and ((Tokens[h-1].Kind = tkClass) or DGenIdentIs(h - 1, 'generic')) then Dec(h);
      k := LTypeHeaderEnd(i, hasBody);
      if hasBody and (i > implAt) then k := DGenRoutineEnd(k) + 1;
      if useIdx < k then begin Result := h; ownType := True; Exit; end;
      i := k;
    end
    else if (Tokens[i].Kind = tkBegin) or (Tokens[i].Kind = tkAsm) or
            ((Tokens[i+1].Kind <> tkEq) and
             (DGenIdentIs(i, 'initialization') or DGenIdentIs(i, 'finalization'))) then
    begin
      Result := i; ownType := True;
      Exit;
    end
    else if (Tokens[i].Kind = tkType) or (Tokens[i].Kind = tkVar) or (Tokens[i].Kind = tkConst) or
            ((Tokens[i+1].Kind = tkIdent) and
             (DGenIdentIs(i, 'threadvar') or DGenIdentIs(i, 'resourcestring'))) then
    begin
      secAt := i;
      inType := Tokens[i].Kind = tkType;
      Inc(i);
    end
    else if (Tokens[i].Kind = tkIdent) and (Tokens[i+1].Kind in [tkEq, tkLt, tkColon, tkComma]) then
    begin
      k := DGenDeclEnd(i);
      if useIdx <= k then
      begin
        if inType then
        begin
          Result := i;
          if (i > fromIdx) and DGenIdentIs(i - 1, 'generic') then Dec(Result);
        end
        else begin Result := secAt; ownType := True; end;
        Exit;
      end;
      i := k + 1;
    end
    else
      Inc(i);
  end;
end;

function DGenSelfForwardNeeded(fromIdx, at: Integer): Boolean;
{ Tokens[at] starts `X = class ...` or `X = interface ...` with a body, and no
  `X = class;` stands between fromIdx and there }
var i: Integer;
begin
  DGenSelfForwardNeeded := False;
  if (at + 3 >= TokCount) or (Tokens[at].Kind <> tkIdent) or (Tokens[at + 1].Kind <> tkEq) then Exit;
  if (Tokens[at + 2].Kind <> tkClass) and not DGenIdentIs(at + 2, 'interface') then Exit;
  if (Tokens[at + 3].Kind = tkSemicolon) or (Tokens[at + 3].Kind = tkOf) then Exit;
  for i := fromIdx to at - 4 do
    if (Tokens[i + 1].Kind = tkEq) and (Tokens[i + 3].Kind = tkSemicolon) and
       (Tokens[i + 2].Kind = Tokens[at + 2].Kind) and (Tokens[i].Kind = tkIdent) then
      if CaseEqual(GetTokenStr(i), GetTokenStr(at)) then Exit;
  DGenSelfForwardNeeded := True;
end;

{ mode-Delphi generics desugar. After template ti (`TFoo<T> = class...`) is
  captured, rewrite every later use of the Delphi surface into the objfpc
  surface the existing template/specialization machinery parses:
  - `TFoo<Concrete,...>`  -> a minted alias ident `TFoo$Concrete$...`, with
    ONE alias declaration `TFoo$... = specialize TFoo<Concrete,...>;` inserted
    at insertAt (right after the template declaration, still inside the type
    section) per distinct argument tuple;
  - `TFoo<T>` spelled with the template's OWN param names (method impls:
    `procedure TFoo<T>.M;`) -> the `<...>` group is removed, leaving
    `procedure TFoo.M;` which BufferGenericMethod already handles.
  Guards: the name must match ti's, the `<...>` group must be a plain
  comma-separated list of type idents closed by `>`, and the arity must match
  — anything else (e.g. a real `a < b` comparison) is left untouched. }
{ ===== A NESTED TYPE OF A NON-GENERIC CLASS, USED AS A GENERIC ARGUMENT =====

  `TDerived = class public type PT = ^Integer; function F: TEnum<PT>; end;`
  fpc compiles and runs it. We minted `TEnum$PT = specialize TEnum<PT>;` ahead
  of TDerived and the template body then failed on `unknown type: PT`: the
  argument travelled as a SPELLING to a place where that spelling means nothing.
  Give the unit a namesake and the refusal becomes a WRONG ANSWER instead --
  measured 44 where fpc prints 300, a 300 stored through a unit-scope `Byte`
  while the source meant the class's own `Int64`. The wrong answer is the
  expensive half and it is the one a size probe cannot see, because both
  compilers answer 8 for `SizeOf`; only the VALUE separates them.
  bug-p-a-class-nested-type-as-a-specialization-argument-resolves-at-unit-scope

  The sibling door -- a nested type of the TEMPLATE's own body -- is
  CollectHoistCandidates / HoistedNameFor / EmitHoistedDecls, over
  TemplateTokens and with a substitution to apply. This one is over Tokens and
  has none. They are deliberately DISJOINT rather than shared: this collector
  matches `Name = class` only, and a generic header is `Name<T> = class`, so the
  tkEq test excludes it and a name reachable from both doors is hoisted by
  exactly one.

  A THIRD DOOR REMAINS OPEN AND IS NOT THIS ONE: a nested type inherited from a
  GENERIC ancestor (`TListWithPointers<T> = class(TEnumerable<T>)` naming
  TEnumerable's `PT = ^T`). There NestedSpecArg finds the name in neither
  SpecSubNames nor HoistedNameFor and the bare spelling survives into the alias
  -- the rtl-generics ladder. Its ancestor is a generic header, which this
  collector skips by construction, so the two do not overlap and neither covers
  the other.

  Same remedy as the template-side door and the same load-bearing half: hoist
  the DECLARATION and leave an ALIAS behind, never a second copy.

    TDerived$PT = ^Integer;                    <- lifted, above TDerived
    TEnum$TDerived$PT = specialize TEnum<TDerived$PT>;
    TDerived = class
      type PT = TDerived$PT;                   <- alias, NOT a second copy
      function F: TEnum$TDerived$PT;
    end;

  A top-level DUPLICATE of the RHS would be structurally identical but a
  DISTINCT type, so `d.P` and the specialization's result would not assign to
  each other. That is the silent shape, which is why collapsing the in-body
  declaration is the part to get right and not an optimisation.

  ONLY WHAT IS ACTUALLY USED AS A GENERIC ARGUMENT IS HOISTED -- the trigger is
  the argument, not the declaration, for the reason the template-side door
  already gives: hoisting every nested type would rewrite programs that work
  today.

  AND ONLY WHEN THE RHS IS CLOSED OVER WHAT PRECEDES THE CLASS. `PT = ^TDerived`
  lifted above TDerived is a forward reference we would be creating ourselves,
  so the RHS is refused when it names anything declared at or after the class.
  A refused hoist leaves the program exactly as broken as it already was, which
  is the right failure: it does not invent a second one. }

const
  MAX_CLASS_NESTED = 64;
  MAX_CNEST_CLASSES = 256;
var
  { every NON-GENERIC class/record/object body in the stream, its ancestor (''
    when it has none or the ancestor is not a plain name), and its extent }
  CClsName  : array[0..MAX_CNEST_CLASSES-1] of AnsiString;
  CClsParent: array[0..MAX_CNEST_CLASSES-1] of AnsiString;
  { the class's own declaration index and the token past its `end` -- a use is
    inside this body only when it lies strictly between them }
  CClsB0    : array[0..MAX_CNEST_CLASSES-1] of Integer;
  CClsB1    : array[0..MAX_CNEST_CLASSES-1] of Integer;
  CClsCount : Integer;

  { the in-body name, e.g. PT }
  CNestName : array[0..MAX_CLASS_NESTED-1] of AnsiString;
  { the top-level name it is lifted to, e.g. TDerived$PT }
  CNestFull : array[0..MAX_CLASS_NESTED-1] of AnsiString;
  { which CCls declares it }
  CNestCi   : array[0..MAX_CLASS_NESTED-1] of Integer;
  { the declaration RHS, both inclusive }
  CNestR0   : array[0..MAX_CLASS_NESTED-1] of Integer;
  CNestR1   : array[0..MAX_CLASS_NESTED-1] of Integer;
  CNestCount: Integer;

{ The arena index of the last token of the declaration RHS starting at d,
  stepping over any nested record/class/case body. -1 when it never closes.
  Tokens-side sibling of HoistDeclEndAt. }
function CNestDeclEnd(d: Integer): Integer;
var q, dep: Integer;
begin
  CNestDeclEnd := -1;
  q := d; dep := 0;
  while q < TokCount do
  begin
    if (Tokens[q].Kind = tkRecord) or (Tokens[q].Kind = tkCase) or
       (Tokens[q].Kind = tkClass) or
       ((q > d) and RawOpensObject(Tokens[q], Tokens[q-1].Kind)) then
      Inc(dep)
    else if Tokens[q].Kind = tkEnd then
    begin
      Dec(dep);
      if dep < 0 then Exit;
    end
    else if (Tokens[q].Kind = tkSemicolon) and (dep <= 0) then
    begin
      CNestDeclEnd := q - 1;
      Exit;
    end;
    Inc(q);
  end;
end;

{ Walk Tokens for NON-GENERIC class/record/object bodies. Records every one of
  them (the ancestor chain needs the classes that declare nothing too) and every
  nested type declaration they hold. Nothing is hoisted here -- the argument
  decides, which is the trigger rule the template-side door already states. }
procedure CollectClassNestedTypesFromTokens;
var i, j, depth, r1, ci: Integer;
    inTypeSec, opens: Boolean;
    cname: AnsiString;
begin
  CNestCount := 0;
  CClsCount := 0;
  i := 1;
  while i + 2 < TokCount do
  begin
    opens := (Tokens[i].Kind = tkIdent) and (Tokens[i+1].Kind = tkEq) and
             ((Tokens[i-1].Kind = tkType) or (Tokens[i-1].Kind = tkSemicolon));
    j := i + 2;
    if opens then
    begin
      while (j < TokCount) and (DGenIdentIs(j, 'packed') or DGenIdentIs(j, 'bitpacked')) do
        Inc(j);
      opens := (j < TokCount) and
               ((Tokens[j].Kind = tkRecord) or DGenIdentIs(j, 'object') or
                ((Tokens[j].Kind = tkClass) and DGenClassOpensBody(j, TokCount)));
    end;
    if opens and (CClsCount >= MAX_CNEST_CLASSES) then opens := False;
    if opens then
    begin
      cname := GetTokenStrFromRaw(Tokens[i].SOffset, Tokens[i].SLen);
      ci := CClsCount;
      CClsName[ci]   := cname;
      CClsParent[ci] := '';
      CClsB0[ci]     := i;
      CClsB1[ci]     := TokCount;   { backfilled below }
      Inc(CClsCount);
      { `class(TBase)` -- one plain ancestor name. An interface list after it is
        ignored on purpose: a nested TYPE comes from the class ancestor. }
      if (Tokens[j].Kind = tkClass) and (j + 2 < TokCount) and
         (Tokens[j+1].Kind = tkLParen) and (Tokens[j+2].Kind = tkIdent) then
        CClsParent[ci] := GetTokenStrFromRaw(Tokens[j+2].SOffset, Tokens[j+2].SLen);
      depth := 1;
      inTypeSec := False;
      Inc(j);
      while (j < TokCount) and (depth > 0) do
      begin
        if Tokens[j].Kind = tkEnd then
        begin
          Dec(depth);
          inTypeSec := False;
        end
        else if (Tokens[j].Kind = tkRecord) or (Tokens[j].Kind = tkCase) or
                (DGenIdentIs(j, 'object') and (Tokens[j - 1].Kind <> tkOf)) then
          Inc(depth)
        else if (Tokens[j].Kind = tkClass) and DGenClassOpensBody(j, TokCount) then
          Inc(depth)
        else if Tokens[j].Kind = tkType then
          inTypeSec := (depth = 1)
        else if (Tokens[j].Kind = tkVar) or (Tokens[j].Kind = tkConst) or
                (Tokens[j].Kind = tkProcedure) or (Tokens[j].Kind = tkFunction) or
                (Tokens[j].Kind = tkProperty) then
          inTypeSec := False
        else if inTypeSec and (depth = 1) and (Tokens[j].Kind = tkIdent) and
                (j + 2 < TokCount) and (Tokens[j+1].Kind = tkEq) then
        begin
          r1 := CNestDeclEnd(j + 2);
          if (r1 >= j + 2) and (CNestCount < MAX_CLASS_NESTED) then
          begin
            CNestName[CNestCount] := GetTokenStrFromRaw(Tokens[j].SOffset, Tokens[j].SLen);
            CNestFull[CNestCount] := cname + '$' + CNestName[CNestCount];
            CNestCi[CNestCount]   := ci;
            CNestR0[CNestCount]   := j + 2;
            CNestR1[CNestCount]   := r1;
            Inc(CNestCount);
            j := r1;
          end;
        end;
        Inc(j);
      end;
      CClsB1[ci] := j;
      i := j;
    end
    else Inc(i);
  end;
end;

{ The index of the class whose SCOPE covers a use at token k, or -1.

  TWO scopes, and the second one is where a first attempt stopped short. A use
  inside the class BODY is the obvious half. The other is a method
  IMPLEMENTATION header -- `function TDerived.GetPtrEnum: TEnum<PT>;` sits at
  unit level, outside every body, and Delphi still resolves its signature in
  TDerived's scope. Missing it left the declaration rewritten and the
  implementation not, so the two headers named different types and the template
  was still minted on the bare spelling: the symptom did not move at all.

  The backward walk is BOUNDED rather than open: a header is a few dozen tokens
  and an unbounded walk would make this quadratic on a large unit. Running off
  the budget means "no qualifier", which refuses the hoist. }
function CNestScopeAt(k: Integer): Integer;
var c, q, budget: Integer;
begin
  CNestScopeAt := -1;
  { innermost body wins, so a nested class shadowing an outer one's member name
    resolves the way the source reads }
  for c := 0 to CClsCount - 1 do
    if (k > CClsB0[c]) and (k < CClsB1[c]) and
       ((CNestScopeAt < 0) or (CClsB0[c] > CClsB0[CNestScopeAt])) then
      CNestScopeAt := c;
  if CNestScopeAt >= 0 then Exit;
  q := k;
  budget := 400;
  while (q > 2) and (budget > 0) do
  begin
    { `constructor` / `destructor` are SOFT keywords and lex as tkIdent -- the
      same two DGenClassOpensBody spells out by name for the same reason. }
    if (Tokens[q].Kind = tkFunction) or (Tokens[q].Kind = tkProcedure) or
       DGenIdentIs(q, 'constructor') or DGenIdentIs(q, 'destructor') then
    begin
      if (q + 2 < TokCount) and (Tokens[q+2].Kind = tkDot) then
        for c := 0 to CClsCount - 1 do
          if DGenIdentIs(q + 1, CClsName[c]) then CNestScopeAt := c;
      Exit;
    end;
    Dec(q);
    Dec(budget);
  end;
end;

{ Does the class at scope index `sc` see the nested type `c`? Its own, or any
  its ANCESTOR CHAIN reaches -- `TDerived = class(TBase)` naming TBase's `PT` is
  the v3/v4 rung of the ticket's ladder and fails identically without this. The
  walk is bounded by the class count, so a cycle in a malformed chain stops
  rather than spinning. }
function CNestVisible(sc, c: Integer): Boolean;
var hops, k: Integer;
    cur: AnsiString;
begin
  CNestVisible := False;
  if sc < 0 then Exit;
  hops := 0;
  while (sc >= 0) and (hops <= CClsCount) do
  begin
    if sc = CNestCi[c] then
    begin
      CNestVisible := True;
      Exit;
    end;
    cur := CClsParent[sc];
    if cur = '' then Exit;
    sc := -1;
    for k := 0 to CClsCount - 1 do
      if CaseEqual(CClsName[k], cur) then sc := k;
    Inc(hops);
  end;
end;

{ Is anything the RHS of `c` names declared at or after its class? The closure
  guard, and it is deliberately crude: an `nm =` pair anywhere from the class's
  own declaration onwards is enough, so a `const nm = 3` counts too. A false
  positive costs a refused hoist -- a program that stays exactly as broken as it
  was -- and a false negative would cost a forward reference we created
  ourselves, so the asymmetry is the right way round. }
function CNestRhsEscapes(c: Integer): Boolean;
var q, k: Integer;
    nm: AnsiString;
begin
  CNestRhsEscapes := False;
  for q := CNestR0[c] to CNestR1[c] do
    if Tokens[q].Kind = tkIdent then
    begin
      nm := GetTokenStrFromRaw(Tokens[q].SOffset, Tokens[q].SLen);
      k := CClsB0[CNestCi[c]];
      while k + 1 < TokCount do
      begin
        if (Tokens[k+1].Kind = tkEq) and DGenIdentIs(k, nm) then
        begin
          CNestRhsEscapes := True;
          Exit;
        end;
        Inc(k);
      end;
    end;
end;

{ Has an earlier round already lifted this one? Then its RHS IS the hoisted
  name, and re-emitting would declare `TDerived$PT = TDerived$PT`. Asked of the
  TOKENS rather than of a name list, because a list would have to survive across
  units and the tokens cannot go stale. }
function CNestAlreadyHoisted(c: Integer): Boolean;
begin
  CNestAlreadyHoisted := (CNestR1[c] = CNestR0[c]) and
                         (Tokens[CNestR0[c]].Kind = tkIdent) and
                         DGenIdentIs(CNestR0[c], CNestFull[c]);
end;

{ Rewrite every use of a class-nested type as an argument of THIS template into
  the hoisted name, collapse the declaration it names into an alias, and emit
  the hoisted declaration at insertAt. Returns the tokens emitted, so the
  fixed-point loop takes another round and the ordinary sweep below then sees an
  argument that resolves where it lands.

  Returning 0 does NOT mean nothing happened: an argument whose type an earlier
  round already lifted is rewritten here and emits nothing, and the caller falls
  through to the ordinary sweep in the same call, which is what must happen. }
function HoistClassNestedGenericArgs(const tname: AnsiString; var insertAt: Integer): Integer;
var i, gEnd, k, c, sc, best, q, ln, nIns, hits, at: Integer;
    ownType: Boolean;
    pend: array[0..MAX_CLASS_NESTED-1] of Boolean;
    nm: AnsiString;
begin
  HoistClassNestedGenericArgs := 0;
  if CNestCount = 0 then Exit;
  for c := 0 to CNestCount - 1 do pend[c] := False;
  hits := 0;
  { a use ahead of the sweep belongs to a file that uses this one; its own sweep
    comes behind its uses clause }
  i := insertAt;
  if i < 1 then i := 1;
  while i + 1 < TokCount do
  begin
    i := NextLtAt(i);
    if i + 1 >= TokCount then Break;
    if (Tokens[i+1].Kind = tkLt) and DGenIdentIs(i, tname) then
    begin
      gEnd := DGenAngleGroupEnd(i + 1, TokCount);
      if gEnd > i + 1 then
      begin
        for k := i + 2 to gEnd - 1 do
          { A member selector, not a bare name: the `PT` of `TEnum<TDerived.PT>`
            is already qualified and belongs to the qualified-argument arm.
            Rewriting it produced `TDerived.TDerived$PT`, a name the source
            never wrote and a worse diagnostic than the one it replaced. }
          if (Tokens[k].Kind = tkIdent) and (Tokens[k-1].Kind <> tkDot) then
          begin
            nm := GetTokenStrFromRaw(Tokens[k].SOffset, Tokens[k].SLen);
            sc := CNestScopeAt(k);
            best := -1;
            for c := 0 to CNestCount - 1 do
              if CaseEqual(nm, CNestName[c]) and CNestVisible(sc, c) and
                 ((best < 0) or (CClsB0[CNestCi[c]] > CClsB0[CNestCi[best]])) then
                best := c;
            if (best >= 0) and (not CNestRhsEscapes(best)) then
            begin
              Tokens[k].Kind := tkIdent;
              Tokens[k].IVal := 0;
              Tokens[k].SOffset := TokCharsAppend(CNestFull[best]);
              Tokens[k].SLen := Length(CNestFull[best]);
              if not CNestAlreadyHoisted(best) then pend[best] := True;
              Inc(hits);
            end;
          end;
        i := gEnd;
      end;
    end;
    Inc(i);
  end;
  if hits = 0 then Exit;

  ln := 0;
  if TokPos > 0 then ln := Tokens[TokPos - 1].Line;
  nIns := 0;
  { Class by class and BACKWARDS, so that no index still to be used moves. The
    declarations go in front of the class they came from, behind every type they
    can name; at insertAt when that class is no top-level type behind it.
    bug-p-a-nested-type-that-names-a-generic-record-is-declared-ahead-of-it }
  for sc := CClsCount - 1 downto 0 do
  begin
    BeginPrereqs;
    for c := 0 to CNestCount - 1 do
      if pend[c] and (CNestCi[c] = sc) then
      begin
        QualPush(tkIdent, CNestFull[c], ln);
        QualPush(tkEq, '', ln);
        for q := CNestR0[c] to CNestR1[c] do PrereqPushRaw(Tokens[q]);
        QualPush(tkSemicolon, '', ln);
      end;
    if NSpecInsCnt = 0 then Continue;
    for c := CNestCount - 1 downto 0 do
    if pend[c] and (CNestCi[c] = sc) then
    begin
      Tokens[CNestR0[c]].Kind := tkIdent;
      Tokens[CNestR0[c]].IVal := 0;
      Tokens[CNestR0[c]].SOffset := TokCharsAppend(CNestFull[c]);
      Tokens[CNestR0[c]].SLen := Length(CNestFull[c]);
      if CNestR1[c] > CNestR0[c] then
        RemoveTokens(CNestR0[c] + 1, CNestR1[c] - CNestR0[c]);
    end;
    at := insertAt;
    if CClsB0[sc] > insertAt then
    begin
      at := DGenItemAnchor(insertAt, CClsB0[sc], ownType);
      if ownType or (at <> CClsB0[sc]) then at := insertAt;
    end;
    FlushPrereqs(at, False, k);
    if at <= insertAt then insertAt := insertAt + k;
    nIns := nIns + k;
  end;
  if nIns = 0 then Exit;
  { every recorded index is stale now; the next round rebuilds the table }
  CNestCount := 0;
  CClsCount := 0;
  if PxxDbgEnabled('p.cnest') then
    writeln('PXXDBG p.cnest tmpl=', tname, ' rewrote=', hits, ' tokens=', nIns);
  HoistClassNestedGenericArgs := nIns;
end;

{ Where the alias of a qualified argument (`TD.TE`) goes: behind the `;` of
  TD's own declaration when this file makes it after fromIdx, else at fromIdx.
  Unqualified arguments declared after the template already work (DGenDeclAnchor
  puts the tuple's alias at its use); the alias for TD.TE went behind the
  template, ahead of TD.
  bug-p-a-class-nested-type-as-a-specialization-argument-resolves-at-unit-scope }
function DGenInRoutine(fromIdx, useIdx: Integer): Boolean;
var at: Integer; ownType: Boolean;
begin
  at := DGenItemAnchor(fromIdx, useIdx, ownType);
  DGenInRoutine := (at >= 0) and ownType and
                   (DGenIsRoutineHeading(at) or DGenIsRoutineHeading(at + 1));
end;

function DGenParamGroupEnd(j: Integer): Integer;
{ Tokens[j] starts `X<...>` or `specialize X<...>` with a template parameter's
  name inside: the index of its `>`. -1 otherwise. A group of concrete types is
  left out: it becomes a plain alias in a round of its own. }
var q, dep, kk: Integer; bound: Boolean;
begin
  Result := -1;
  q := j;
  if (Tokens[q].Kind = tkIdent) and (Tokens[q+1].Kind = tkIdent) and TokenCaseEqual(q, 'specialize') then Inc(q);
  if (Tokens[q].Kind <> tkIdent) or (Tokens[q+1].Kind <> tkLt) then Exit;
  dep := 0;
  bound := False;
  Inc(q);
  while q < TokCount do
  begin
    if Tokens[q].Kind = tkLt then Inc(dep)
    else if Tokens[q].Kind = tkGt then
    begin
      Dec(dep);
      if dep = 0 then Break;
    end
    else if Tokens[q].Kind = tkIdent then
    begin
      for kk := 0 to SpecBoundNameCount - 1 do
        if CaseEqual(GetTokenStrFromRaw(Tokens[q].SOffset, Tokens[q].SLen),
                     GetTokenStrFromRaw(SpecBoundNameOff[kk], SpecBoundNameLen[kk])) then bound := True;
    end
    else if (Tokens[q].Kind <> tkComma) and (Tokens[q].Kind <> tkDot) and
            not IsConcreteTypeArgKind(Tokens[q].Kind) then Exit;
    Inc(q);
  end;
  if bound and (q < TokCount) then Result := q;
end;

function DGenQualAnchor(fromIdx: Integer; const path: AnsiString): Integer;
var i, j, depth, paren: Integer;
    root: AnsiString;
    hit, body: Boolean;
begin
  DGenQualAnchor := fromIdx;
  root := Copy(path, 1, Pos('.', path) - 1);
  i := fromIdx;
  if i < 1 then i := 1;
  while i + 2 < TokCount do
  begin
    if (Tokens[i].Kind = tkIdent) and (Tokens[i+1].Kind = tkEq) and
       ((Tokens[i-1].Kind = tkType) or (Tokens[i-1].Kind = tkSemicolon)) then
    begin
      hit := DGenIdentIs(i, root) and
             not ((Tokens[i+2].Kind = tkClass) and (Tokens[i+3].Kind = tkSemicolon));
      j := i + 2;
      while (j < TokCount) and (DGenIdentIs(j, 'packed') or DGenIdentIs(j, 'bitpacked')) do
        Inc(j);
      body := (Tokens[j].Kind = tkRecord) or DGenIdentIs(j, 'object') or
              ((Tokens[j].Kind = tkClass) and DGenClassOpensBody(j, TokCount));
      { to the `;` that ends the declaration, over any body it opens }
      depth := Ord(body); paren := 0;
      if body then Inc(j);
      while (j < TokCount) and
            ((depth > 0) or (paren > 0) or (Tokens[j].Kind <> tkSemicolon)) do
      begin
        if Tokens[j].Kind = tkEnd then Dec(depth)
        else if Tokens[j].Kind = tkLParen then Inc(paren)
        else if Tokens[j].Kind = tkRParen then Dec(paren)
        else if (Tokens[j].Kind = tkRecord) or (Tokens[j].Kind = tkCase) or
                (DGenIdentIs(j, 'object') and (Tokens[j-1].Kind <> tkOf)) then Inc(depth)
        else if (Tokens[j].Kind = tkClass) and DGenClassOpensBody(j, TokCount) then
          Inc(depth);
        if depth < 0 then Exit;
        Inc(j);
      end;
      if hit then
      begin
        if (j < TokCount) and (PasSrcOfTok(i) = PasSrcOfTok(fromIdx)) then
          DGenQualAnchor := j + 1;
        Exit;
      end;
      i := j;
    end
    else Inc(i);
  end;
end;

function DelphiRewriteGenericUses(ti: Integer; var insertAt: Integer; delphiPattern: Boolean): Integer;
{ insertAt is VAR so a caller can run this to a FIXED POINT: each round leaves it
  past the alias declarations that round emitted, so the next round's aliases land
  AFTER them -- which is the whole ordering requirement, since an outer alias
  refers to an inner one. See the nested-specialization note at the call site.
  bug-a-a-nested-inline-specialize-is-refused-outside-a-type-section }
const MAX_DGEN_TUPLES = 512;
var
  i, j, k, kk, na, np, seenCnt, insCnt, aOff, sOff, tOff, nIns: Integer;
  tname, aname, key: AnsiString;
  argTok: array[0..MAX_TEMPLATE_PARAMS-1] of TRawToken;
  seenKey: array[0..MAX_DGEN_TUPLES-1] of AnsiString;
  seenOff: array[0..MAX_DGEN_TUPLES-1] of Integer;
  seenLen: array[0..MAX_DGEN_TUPLES-1] of Integer;
  seenUse: array[0..MAX_DGEN_TUPLES-1] of Integer;   { first use's token index -- the anchor }
  seenArg: array[0..MAX_DGEN_TUPLES*MAX_TEMPLATE_PARAMS-1] of TRawToken;
  ins: array[0..MAX_TEMPLATE_PARAMS*2+11] of TRawToken;
  ok, isParamForm, specB, dgDbg: Boolean;
  mintFlt: AnsiString;   { PXXDBG p.mint filter, see DbgMintTrace }
  si: Integer;
  { qualified arguments minted by THIS rewrite, emitted at insertAt below.
    Local, not the QNeed* set ParseSpecialization uses: this runs at rewrite
    time and that runs later, and sharing one pending list would let whichever
    ran second clear the other's. }
  dgQName: array[0..MAX_DGEN_TUPLES-1] of AnsiString;
  dgQPath: array[0..MAX_DGEN_TUPLES-1] of AnsiString;
  dgQCount: Integer;
  qPath, qMint: AnsiString;
  anchor: Integer;
  ownType: Boolean;    { the alias goes in front of a var section, behind its own `type` }
  grpArg: Boolean;     { an argument is itself a group -- DGenParamGroupEnd }
begin
  DelphiRewriteGenericUses := 0;
  dgQCount := 0;
  tname := Templates[ti].Name;
  np := TemplateNParams[ti];
  { The class-nested-argument door runs FIRST and, when it fires, shifts every
    index the sweep below would record -- so it returns instead of falling
    through, and the fixed-point loop re-enters with an argument that resolves. }
  nIns := HoistClassNestedGenericArgs(tname, insertAt);
  if nIns > 0 then
  begin
    DelphiRewriteGenericUses := nIns;
    Exit;
  end;
  { a type local to a routine goes to the top level first: the alias, and the
    method bodies behind it, cannot be declared inside the routine }
  LiftLocalTypeArgsOf(tname, insertAt);
  seenCnt := 0;
  i := insertAt;
  { `PXXDBG=p.dgen:<TemplateName>` — one template's whole sweep. The sweep is
    FORWARD-ONLY from insertAt, so a use of this template that sits EARLIER in
    the token stream than the sweep start is never seen at all, and the symptom
    of that is identical to the symptom of a use that was seen and classified as
    concrete: an alias minted with a name that is really a parameter. Printing
    the sweep window is the only way to tell the two apart, so print it. }
  dgDbg := CaseEqual(PxxDbgArg('p.dgen'), tname);
  mintFlt := PxxDbgArg('p.mint');
  if dgDbg then
    writeln('PXXDBG p.dgen sweep ', tname, ' ti=', ti, ' from=', insertAt,
            ' tokcount=', TokCount, ' delphiPattern=', Ord(delphiPattern),
            ' np=', np);
  while i < TokCount - 1 do
  begin
    { both patterns end in a `<`, one or two tokens on }
    k := NextLtAt(i);
    if k >= TokCount then Break;
    if k - 1 > i then i := k - 1;
    { Pattern A (mode-Delphi only): bare `TFoo<Args>`. Pattern B (both modes):
      INLINE `specialize TFoo<Args>` in a non-binder position (^specialize
      pointer decls, `var x: specialize TFoo<T>`, typed consts — tgeneric33/
      87/88). The binder form `X = specialize TFoo<...>;` stays with the
      native ParseSpecialization path (previous token = '='), unless it is a
      type of a routine: the methods cannot be declared in there.
      bug-p-a-local-specialization-with-methods-is-refused }
    specB := (i + 2 < TokCount) and (Tokens[i+2].Kind = tkLt) and
             (Tokens[i].Kind = tkIdent) and (Tokens[i+1].Kind = tkIdent) and
             TokenCaseEqual(i, 'specialize') and TokenCaseEqual(i+1, tname) and
             ((i = 0) or (Tokens[i-1].Kind <> tkEq) or DGenInRoutine(insertAt, i));
    if specB or
       (delphiPattern and (Tokens[i].Kind = tkIdent) and (Tokens[i+1].Kind = tkLt) and
        TokenCaseEqual(i, tname) and
        { ...but NOT when the previous round already put `specialize` in front of
          this very group. The paramform arm below REWRITES `TFoo<T>` into
          `specialize TFoo<T>` in place; on the next round specB matches the new
          keyword and correctly does nothing, but the loop's Inc(i) then lands on
          the `TFoo` `<` immediately after it and pattern A matched all over
          again, inserting a second `specialize`, then a third. Two tokens per
          round, forever, until the runaway guard fired with "nested deeper than
          16 levels" on a file nested one level deep.

          Harmless while each template was swept EXACTLY ONCE, which is what it
          was until this procedure was run to a fixed point for nested inline
          specializations. A rewrite that a fixed-point loop calls repeatedly has
          to be IDEMPOTENT, and this one silently was not.
          bug-a-the-delphi-generic-rewrite-is-not-idempotent }
        ((i = 0) or (Tokens[i-1].Kind <> tkIdent) or
         (not TokenCaseEqual(i-1, 'specialize')))) then
    begin
      { collect the <...> argument list }
      ok := True; na := 0; grpArg := False;
      if specB then j := i + 3 else j := i + 2;
      while ok do
      begin
        if (j < TokCount) and (na < MAX_TEMPLATE_PARAMS) and
           IsConcreteTypeArgKind(Tokens[j].Kind) then
        begin
          { A QUALIFIED argument -- `TBox<TOuter.TPair>` -- is normalised to the
            same minted single identifier the objfpc arm uses, and its alias
            declaration is emitted at insertAt below, ahead of the tuple
            declarations that name it. Without this the group simply failed to
            match, the rewrite left it alone, and the parser reported `unknown
            type: TBox`.
            bug-p-a-qualified-type-name-cannot-be-a-generic-argument }
          if (Tokens[j].Kind = tkIdent) and (j + 1 < TokCount) and
             (Tokens[j + 1].Kind = tkDot) then
          begin
            qPath := GetTokenStr(j);
            while (j + 2 < TokCount) and (Tokens[j + 1].Kind = tkDot) and
                  (Tokens[j + 2].Kind = tkIdent) do
            begin
              qPath := qPath + '.' + GetTokenStr(j + 2);
              j := j + 2;
            end;
            qMint := QualArgAliasName(qPath);
            argTok[na].Kind := tkIdent;
            argTok[na].IVal := 0;
            argTok[na].Line := Tokens[j].Line;
            argTok[na].SOffset := TokCharsAppend(qMint);
            argTok[na].SLen := Length(qMint);
            if dgQCount < MAX_DGEN_TUPLES then
            begin
              dgQName[dgQCount] := qMint;
              dgQPath[dgQCount] := qPath;
              Inc(dgQCount);
            end;
          end
          else
          begin
            argTok[na] := Tokens[j];
            { an argument that is a group over an enclosing template's parameters }
            k := DGenParamGroupEnd(j);
            if k > j then begin grpArg := True; j := k; end;
          end;
          Inc(na); Inc(j);
          if (j < TokCount) and (Tokens[j].Kind = tkComma) then Inc(j)
          else Break;
        end
        else ok := False;
      end;
      if ok and ((j >= TokCount) or (Tokens[j].Kind <> tkGt)) then ok := False;
      if ok and (na <> np) then ok := False;
      { A DECLARATION, not a use: `TFoo<T> = record ...`. `j` is the closing
        `>`, so a following `=` means this group is the LEFT-HAND SIDE of a type
        declaration that happens to reuse a name already registered as a
        template -- a unit shadowing a generic it imported (legal, and FPC
        compiles it), or a redeclaration in one unit. Rewriting it injects
        `specialize` in FRONT of a declaration and the parse dies with
        `Expected: =, but got: <name>`.
        The preceding token is a WHITELIST, not a blacklist, and that is the
        whole point: several genuine USES are also followed by `=`. A typed
        constant `x: TFoo<Integer> = (V: 1)` is one; `const P: ^specialize
        TTest<LongInt> = Nil` is another, and it is preceded by `specialize`,
        not by `:`. An earlier version of this guard excluded only `:` and so
        suppressed the rewrite for the `^specialize` spelling, widening
        regression-test-pascal-conformance-shard0-6-2 from the handful of type
        names that lex as tkIdent to EVERY type name. A declaration's left-hand
        side can only follow the `type` keyword or the `;` that ended the
        previous declaration, so test for those instead of trying to enumerate
        the ways a use can be spelled.
        bug-p-the-delphi-generic-rewrite-rewrites-a-shadowing-declaration-as-a-use }
      if ok and ((j + 1) < TokCount) and (Tokens[j+1].Kind = tkEq) and
         (i > 0) and
         ((Tokens[i-1].Kind = tkType) or (Tokens[i-1].Kind = tkSemicolon)) then
        ok := False;
      if ok then
      begin
        { A `<...>` group can be resolved EAGERLY into an alias only when every
          argument is a concrete type. An argument spelled with one of this
          template's own parameter names is not concrete: inside another
          template's body it stands for whatever that outer template is
          specialized with, and the two spellings MIX in one group --
          rtl-generics writes
            `TGStringComparer<T> = class(TGStringComparer<T, TDelphiQuadrupleHashFactory>)`.
          So one parameter name anywhere in the group sends the whole group down
          the deferred path (method impls) or the nested-specialization path
          (type references). Matching is by name against ANY parameter, not
          position: `TBar<V, K>` forwards the same names in the other order. }
        isParamForm := grpArg;
        for k := 0 to na - 1 do
          for kk := 0 to np - 1 do
            if (argTok[k].Kind = tkIdent) and
               CaseEqual(GetTokenStrFromRaw(argTok[k].SOffset, argTok[k].SLen),
                         TemplateParamNames[ti * MAX_TEMPLATE_PARAMS + kk]) then
              isParamForm := True;
        { ...and any OTHER template's parameter name, read from the token stream
          rather than from Templates[] -- the enclosing template that gives the
          name its meaning is usually not parsed yet when this runs. See
          CollectSpecializationBoundNamesFromTokens. }
        for k := 0 to na - 1 do
          for kk := 0 to SpecBoundNameCount - 1 do
            if (argTok[k].Kind = tkIdent) and
               CaseEqual(GetTokenStrFromRaw(argTok[k].SOffset, argTok[k].SLen),
                         GetTokenStrFromRaw(SpecBoundNameOff[kk], SpecBoundNameLen[kk])) then
              isParamForm := True;
        if DebugTrace then writeln('DGEN match at ', i, ' na=', na, ' paramform=', isParamForm);
        if dgDbg then
        begin
          write('PXXDBG p.dgen   group at=', i, ' line=', Tokens[i].Line,
                ' na=', na, ' paramform=', Ord(isParamForm), ' args=');
          for k := 0 to na - 1 do
            write(GetTokenStrFromRaw(argTok[k].SOffset, argTok[k].SLen), ' ');
          writeln;
        end;
        if isParamForm then
        begin
          if not specB then
          begin
            { `TFoo<T>` spelled with TFoo's OWN parameter names. Only a METHOD
              IMPLEMENTATION header — `procedure TFoo<T>.M` — means "this
              template's own methods", and only there is dropping the `<T>`
              right. Everywhere else it is a TYPE reference carrying the
              ENCLOSING template's parameters (`class(TOrdinalComparer<T,
              THashFactory>)`, a field, a local), which resolves only once that
              enclosing template is specialized: give it the objfpc spelling and
              let ParseSpecialization's nested-prerequisite pass do it. Stripping
              `<T>` there left a bare template name behind and produced
              `base type not found` on rtl-generics. }
            { A method-implementation header is identified by what PRECEDES
              the name -- `procedure` / `function` / `constructor` /
              `destructor` (the last two are SOFT keywords, lexed as tkIdent,
              so they are compared by text) -- NOT by the dot that follows it.
              `TCmp<T>.Default` in EXPRESSION position also has a dot after the
              group, so the follow-test classified a USE as a header, deleted
              its `<T>`, and left a bare template name behind: `undefined
              variable (TCmp)` on rtl-generics' dominant comparer idiom.
              bug-p-a-generic-class-method-call-is-undefined-inside-another-generics-body }
            if (j + 1 < TokCount) and (Tokens[j + 1].Kind = tkDot) and
               (i > 0) and
               ((Tokens[i - 1].Kind = tkProcedure) or
                (Tokens[i - 1].Kind = tkFunction) or
                { `class operator TV<T>.Add`
                  bug-p-an-operator-body-cannot-use-an-operator-whose-body-comes-later }
                ((i > 1) and (Tokens[i - 2].Kind = tkClass) and
                 TokenCaseEqual(i - 1, 'operator')) or
                ((Tokens[i - 1].Kind = tkIdent) and
                 (CaseEqual(GetTokenStrFromRaw(Tokens[i - 1].SOffset,
                                               Tokens[i - 1].SLen), 'constructor') or
                  CaseEqual(GetTokenStrFromRaw(Tokens[i - 1].SOffset,
                                               Tokens[i - 1].SLen), 'destructor')))) then
            begin
              { Deleting `<T>` here makes this header indistinguishable from the
                impl of a same-named NON-generic class's method, and the resolver
                downstream then picks by name. Record the class-name token's
                source offset first so it can pick by fact instead. See
                GenMethImplSOff in defs.inc. }
              if GenMethImplCount < MAX_GEN_METH_IMPL then
              begin
                GenMethImplSOff[GenMethImplCount] := Tokens[i].SOffset;
                { the arity of the group being deleted -- the only place it is
                  still visible. See GenMethImplNArgs in defs.inc. }
                GenMethImplNArgs[GenMethImplCount] := na;
                Inc(GenMethImplCount);
              end;
              RemoveTokens(i + 1, j - i);   { method impl reference }
            end
            else
            begin
              ins[0].Kind := tkIdent; ins[0].IVal := 0; ins[0].Line := Tokens[i].Line;
              ins[0].SOffset := TokCharsAppend('specialize'); ins[0].SLen := 10;
              { The rewrite's only observable is the token stream it edits, so a
                test that merely compiles cannot tell a correct rewrite from one
                that injects in the wrong place. Print every in-place injection.
                bug-p-the-delphi-generic-rewrite-rewrites-a-shadowing-declaration-as-a-use }
              if PxxDbgEnabled('p.dgen') then
                writeln('PXXDBG p.dgen inject specialize before ', tname,
                        ' tok=', i, ' line=', Tokens[i].Line);
              InsertTokens(i, ins, 1);
              i := j + 1;   { the loop's Inc(i) lands past the inserted group }
            end;
          end;
          { specB paramform (inside a later generic body): already objfpc }
        end
        else
        begin
          key := '';
          for k := 0 to na - 1 do
          begin
            key := key + '$';
            key := key + GetTokenStrFromRaw(argTok[k].SOffset, argTok[k].SLen);
          end;
          si := -1;
          for k := 0 to seenCnt - 1 do
            if seenKey[k] = key then si := k;
          if si < 0 then
          begin
            if seenCnt >= MAX_DGEN_TUPLES then Error('too many distinct generic specializations (MAX_DGEN_TUPLES)');
            si := seenCnt;
            aname := tname + key;
            seenKey[si] := key;
            seenOff[si] := TokCharsAppend(aname);
            seenLen[si] := Length(aname);
            { The USE's own index, which is where this alias has to be declared
              in front of. Recorded here and still valid later: the sweep only
              ever REMOVES tokens after i (the `<Args>` group it just
              rewrote), so nothing shifts a position already recorded. }
            seenUse[si] := i;
            for k := 0 to na - 1 do
              seenArg[si * MAX_TEMPLATE_PARAMS + k] := argTok[k];
            Inc(seenCnt);
          end;
          Tokens[i].SOffset := seenOff[si];
          Tokens[i].SLen := seenLen[si];
          { for specB, Tokens[i] was the 'specialize' keyword ident — it
            becomes the alias ident and the whole `TFoo<...>` tail goes }
          RemoveTokens(i + 1, j - i);
        end;
      end;
    end;
    Inc(i);
  end;

  { qualified-argument aliases FIRST -- a tuple declaration below names one }
  for si := 0 to dgQCount - 1 do
  begin
    anchor := DGenQualAnchor(insertAt, dgQPath[si]);
    BeginPrereqs;
    EmitQualAliasDecl(dgQName[si], dgQPath[si]);
    FlushPrereqs(anchor, False, nIns);
    if nIns > 0 then
    begin
      if anchor <= insertAt then insertAt := insertAt + nIns;
      for k := 0 to seenCnt - 1 do
        if seenUse[k] >= anchor then seenUse[k] := seenUse[k] + nIns;
      DelphiRewriteGenericUses := DelphiRewriteGenericUses + nIns;
    end;
  end;

  { one alias declaration per distinct tuple, inserted in first-seen order }
  for si := 0 to seenCnt - 1 do
  begin
    if dgDbg or (mintFlt = '*') or CaseEqual(mintFlt, tname) or
       ((mintFlt <> '') and
        (Pos(mintFlt, GetTokenStrFromRaw(seenOff[si], seenLen[si])) > 0)) then
    begin
      write('PXXDBG p.mint dgen alias=',
            GetTokenStrFromRaw(seenOff[si], seenLen[si]), ' tmpl=', tname, ' args=');
      for k := 0 to np - 1 do
        write(GetTokenStrFromRaw(seenArg[si * MAX_TEMPLATE_PARAMS + k].SOffset,
                                 seenArg[si * MAX_TEMPLATE_PARAMS + k].SLen), ' ');
      writeln;
    end;
    { Position B: immediately before the declaration that USES this tuple, not
      behind the template. -1 means the use is outside insertAt's type section
      and today's position is the only one that can work there -- see
      DGenDeclAnchor. }
    anchor := DGenItemAnchor(insertAt, seenUse[si], ownType);
    if anchor < insertAt then
    begin
      ownType := False;
      anchor := DGenDeclAnchor(insertAt, seenUse[si]);
      if (anchor < insertAt) or (anchor > seenUse[si]) then anchor := insertAt;
    end;
    sOff := TokCharsAppend('specialize');
    tOff := TokCharsAppend(tname);
    insCnt := 0;
    { `TNode = class Kids: TList<TNode>`: the alias goes in front of the class it
      names, so that is declared forward first
      bug-p-a-class-cannot-hold-a-delphi-generic-of-itself }
    if not ownType and DGenSelfForwardNeeded(insertAt, anchor) then
      for k := 0 to np - 1 do
        if (insCnt = 0) and (seenArg[si * MAX_TEMPLATE_PARAMS + k].Kind = tkIdent) and
           CaseEqual(GetTokenStr(anchor),
                     GetTokenStrFromRaw(seenArg[si * MAX_TEMPLATE_PARAMS + k].SOffset,
                                        seenArg[si * MAX_TEMPLATE_PARAMS + k].SLen)) then
        begin
          ins[0] := Tokens[anchor];
          ins[1] := Tokens[anchor + 1];
          ins[2] := Tokens[anchor + 2];
          ins[3].Kind := tkSemicolon; ins[3].IVal := 0; ins[3].Line := ins[0].Line;
          ins[3].SOffset := 0; ins[3].SLen := 0;
          insCnt := 4;
        end;
    if ownType then
    begin
      ins[insCnt].Kind := tkType; ins[insCnt].IVal := 0; ins[insCnt].Line := Tokens[anchor].Line;
      ins[insCnt].SOffset := 0; ins[insCnt].SLen := 0; Inc(insCnt);
    end;
    ins[insCnt].Kind := tkIdent; ins[insCnt].IVal := 0; ins[insCnt].Line := Tokens[anchor].Line;
    ins[insCnt].SOffset := seenOff[si]; ins[insCnt].SLen := seenLen[si]; Inc(insCnt);
    ins[insCnt].Kind := tkEq; ins[insCnt].IVal := 0; ins[insCnt].Line := ins[0].Line;
    ins[insCnt].SOffset := 0; ins[insCnt].SLen := 0; Inc(insCnt);
    ins[insCnt].Kind := tkIdent; ins[insCnt].IVal := 0; ins[insCnt].Line := ins[0].Line;
    ins[insCnt].SOffset := sOff; ins[insCnt].SLen := 10; Inc(insCnt);
    ins[insCnt].Kind := tkIdent; ins[insCnt].IVal := 0; ins[insCnt].Line := ins[0].Line;
    ins[insCnt].SOffset := tOff; ins[insCnt].SLen := Length(tname); Inc(insCnt);
    ins[insCnt].Kind := tkLt; ins[insCnt].IVal := 0; ins[insCnt].Line := ins[0].Line;
    ins[insCnt].SOffset := 0; ins[insCnt].SLen := 0; Inc(insCnt);
    for k := 0 to np - 1 do
    begin
      if k > 0 then
      begin
        ins[insCnt].Kind := tkComma; ins[insCnt].IVal := 0; ins[insCnt].Line := ins[0].Line;
        ins[insCnt].SOffset := 0; ins[insCnt].SLen := 0; Inc(insCnt);
      end;
      ins[insCnt] := seenArg[si * MAX_TEMPLATE_PARAMS + k]; Inc(insCnt);
    end;
    ins[insCnt].Kind := tkGt; ins[insCnt].IVal := 0; ins[insCnt].Line := ins[0].Line;
    ins[insCnt].SOffset := 0; ins[insCnt].SLen := 0; Inc(insCnt);
    ins[insCnt].Kind := tkSemicolon; ins[insCnt].IVal := 0; ins[insCnt].Line := ins[0].Line;
    ins[insCnt].SOffset := 0; ins[insCnt].SLen := 0; Inc(insCnt);
    InsertTokens(anchor, ins, insCnt);
    { insertAt is the SWEEP START and the caller's cursor; it moves only for a
      splice at or before it. Every later use shifts by what was inserted ahead
      of it, including this tuple's own -- the next tuple's anchor walk reads
      the token stream as it now stands. }
    if anchor <= insertAt then insertAt := insertAt + insCnt;
    for k := si to seenCnt - 1 do
      if seenUse[k] >= anchor then seenUse[k] := seenUse[k] + insCnt;
    DelphiRewriteGenericUses := DelphiRewriteGenericUses + insCnt;
  end;
end;

{ Desugar Delphi-surface uses of templates that came in through a USES clause.
  Called once per uses clause, immediately after it is consumed.

  Tokens[] is ONE array shared by every unit, and the main program is lexed
  FIRST -- units are appended after it. So a template declared in a used unit
  sits at a token index ABOVE every use of it in the program, and the sweep
  ParseGenericTemplateNamed runs (anchored at the template's own declaration,
  rewriting only what follows) can never reach those uses. The name then falls
  through to ParseTypeKind's recovery arm as `unknown type: TOne`.
  bug-p-a-delphi-mode-generic-from-a-used-unit-cannot-be-specialized

  The obvious repair -- start that sweep at 0 -- is wrong, and measurably so:
  every enclosing ParseUsesUnitBody frame has a savedTokPos into a region lexed
  EARLIER, and neither InsertTokens nor RemoveTokens adjusts it. A unit that
  itself uses another unit then resumes several tokens off (measured: `program
  nest / uses ua / ua uses ub` reported "unexpected token in a unit interface
  section" from ua, three tokens past where it stopped).

  So sweep from HERE instead. Every edit then lands strictly above the live
  cursor and above every saved one, because a use of an imported template cannot
  precede the `uses` that imports it. The same procedure does the work with the
  same minting -- this is a second CALL SITE, not a second implementation.

  The aliases land in the file that uses them, which is also where they belong:
  DelphiRewriteGenericUses splices bare `X = specialize T<Args>;` and relies on
  an open type section, and after a uses clause there is none -- hence the `type`
  token in front, added only when a round actually emitted something. }
function FileDeclaresTemplateAhead(const nm: AnsiString; fromTok: Integer): Boolean;
{ Does the FILE that `fromTok` belongs to declare a generic template named `nm`
  at or after fromTok? The shape is `nm < ...params... > =` -- the `=` is what
  separates a DECLARATION from a use, which has none.

  The file test is not decoration. Every used unit is APPENDED to Tokens[] after
  the file that used it, so a plain forward scan from a program's uses clause
  walks straight into the imported unit's own declaration of the name and
  answers "yes, this file declares it" about the wrong file. PasSrcOfTok is the
  discriminator, and it is only asked once the cheap name test has matched. }
var i, j, depth: Integer; here: AnsiString; hit: Boolean;
begin
  FileDeclaresTemplateAhead := False;
  here := PasSrcOfTok(fromTok);
  i := fromTok;
  while i + 2 < TokCount do
  begin
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkLt) and
       TokenCaseEqual(i, nm) and (PasSrcOfTok(i) = here) and
       { A TYPED CONST has the same shape -- `ce: specialize TArray<LongInt> =
         nil`, Delphi's `ce: TArray<LongInt> = nil` -- and is a USE. A
         declaration follows `type`, `;` or `generic`, never `:` or
         `specialize`; without this the const read as the program declaring
         its own TArray, the ambient desugar sweep was skipped for the whole
         file, and every use became `unknown type: specialize`.
         bug-p-a-typed-const-of-an-inline-specialize-tarray-is-an-unknown-type }
       not ((i > 0) and ((Tokens[i - 1].Kind = tkColon) or
                         TokenCaseEqual(i - 1, 'specialize'))) then
    begin
      { walk the `<...>` group; a parameter list may carry `,` `;` `:`, the
        `class`/`record` constraint keywords and nested `<`, and nothing else.
        (`constructor` is an IDENT in this dialect, not a token kind, so it
        needs no arm of its own.) Anything else means this was not one. }
      depth := 1;
      j := i + 2;
      hit := False;
      while (j < TokCount) and (depth > 0) and (not hit) do
      begin
        if Tokens[j].Kind = tkLt then Inc(depth)
        else if Tokens[j].Kind = tkGt then Dec(depth)
        else if not ((Tokens[j].Kind = tkIdent) or (Tokens[j].Kind = tkComma) or
                     (Tokens[j].Kind = tkSemicolon) or (Tokens[j].Kind = tkColon) or
                     (Tokens[j].Kind = tkClass) or (Tokens[j].Kind = tkRecord)) then
          hit := True;   { not a parameter list -- abandon this candidate }
        Inc(j);
      end;
      if (not hit) and (depth = 0) and (j < TokCount) and (Tokens[j].Kind = tkEq) then
      begin
        FileDeclaresTemplateAhead := True;
        Exit;
      end;
    end;
    Inc(i);
  end;
end;

function TemplateShadowedByThisFile(t, fromTok: Integer): Boolean;
{ Template `t` was imported, and the file at `fromTok` declares its own template
  of the same name -- so the imported one must NOT have its uses rewritten here.

  DesugarImportedDelphiGenericUses runs at the end of ParseUsesClause and mints
  `Name$Args = specialize Name<Args>;` right there (DGenDeclAnchor returns the
  clause itself for this caller, by design and with the reason written down).
  That alias is therefore PARSED before the importing file's own type section
  exists, and the by-name template lookup resolves it against the only candidate
  registered at that moment -- the import. The file's own declaration was parsed
  and then lost, and `b.Local` answered `no such member` while FPC printed 42.

  Skipping is the whole fix: the local declaration's own desugar sweep runs
  after it is registered, and the lookup in ParseSpecialization already prefers
  the LAST arity-matching template, which is the local one. Ordinary Pascal
  scoping, arrived at by not resolving the name too early.

  A template from THIS file is never skipped -- a unit's implementation `uses`
  sits below its own interface types, so its own templates are registered by
  then and rewriting their uses is exactly this sweep's job.
  bug-p-a-generic-declaration-does-not-shadow-an-imported-one-of-the-same-name }
begin
  TemplateShadowedByThisFile := False;
  if TemplateSrcKey[t] < 0 then Exit;   { no range mark: the main file itself }
  if CaseEqual(KeyStrs[TemplateSrcKey[t]], PasSrcOfTok(fromTok)) then Exit;
  TemplateShadowedByThisFile := FileDeclaresTemplateAhead(Templates[t].Name, fromTok);
end;

procedure DesugarImportedDelphiGenericUses;
var
  at, rounds, before, atBefore, t, resume, emitted: Integer;
  ins: array[0..0] of TRawToken;
begin
  if (TemplateCount = 0) or (CurTok.Kind = tkEOF) or (TokPos < 1) then Exit;
  { CurTok holds Tokens[TokPos-1] -- step back so the splice lands in FRONT of
    the token already read, and the Next at the end reads the first spliced one.
    Same idiom as SpecializeInlineGenericFuncUses. }
  Dec(TokPos);
  at := TokPos;
  resume := TokPos;
  rounds := 0;
  repeat
    before := TokCount;
    atBefore := at;
    CollectSpecializationBoundNamesFromTokens;
    CollectClassNestedTypesFromTokens;
    emitted := 0;
    for t := 0 to TemplateCount - 1 do
      if not TemplateShadowedByThisFile(t, TokPos) then
        emitted := emitted + DelphiRewriteGenericUses(t, at, TemplateIsDelphi[t] or DelphiMode);
    Inc(rounds);
    if rounds > 16 then
      Error('generic specialization nested deeper than 16 levels (or a rewrite loop)');
  { An unchanged TokCount is NOT "nothing happened": a round both inserts alias
    declarations and removes the `<Args>` groups it rewrote, and the two cancel
    exactly when one tuple is used twice. `at` advances only on an alias, so the
    pair of them is what "this round was idle" actually means. }
  { An unchanged `at` is no longer "nothing was emitted": since aliases anchor
    at their USE, a round can splice several declarations without moving the
    cursor at all. The emitted-token count is the direct answer the `at`
    comparison was standing in for. }
  until (TokCount = before) and (at = atBefore) and (emitted = 0);
  { `at` advances by exactly the alias tokens each round emits, so `at > resume`
    is "something was declared" -- TokCount is NOT, because the same round also
    REMOVES each rewritten `<Args>` group and the two cancel: one tuple used
    twice removes 8 tokens and inserts 8, and the type section went missing. }
  if at > resume then
  begin
    ins[0].Kind := tkType; ins[0].IVal := 0; ins[0].Line := Tokens[TokPos].Line;
    ins[0].SOffset := 0; ins[0].SLen := 0;
    InsertTokens(TokPos, ins, 1);
  end;
  Next;
end;

{ ===== Generic type-parameter CONSTRAINTS =====

  `TFoo<T: class>` / `<T: record>` / `<T: constructor>` / `<T: TBase>` /
  `<T: IThing>`, combinable per parameter (`<T: class, IThing, constructor>`)
  and shared across a comma group -- `<T1, T2: IThing>` constrains BOTH.

  These used to be parsed and thrown away: a `while ... do Next` consumed the
  list to keep the parse moving and recorded nothing, so there was nothing for
  a specialization to be checked against and every constraint in the language
  meant exactly nothing. All 35 FAIL-marked fpc-testsuite tgenconstraint tests
  were wrongly ACCEPTED
  (bug-p-generic-type-constraints-are-parsed-and-discarded).

  Stored per (template, parameter) as a flag word plus a short list of named
  type constraints, keyed on the same flat ti*MAX_TEMPLATE_PARAMS+k layout as
  TemplateParamNames. Names go through TokChars rather than AnsiString slots,
  following SpecBoundName* above: the table is MAX_TEMPLATES*MAX_TEMPLATE_PARAMS
  wide and defs.inc keeps these integer-only for fixedpoint safety.

  CHECKED at specialization, not at template declaration, because pxx generics
  are token substitution: the template body has no concrete types to check, and
  the argument only exists once ParseSpecialization holds it. That is also the
  single choke point for BOTH spellings -- DelphiRewriteGenericUses rewrites a
  mode-Delphi `TFoo<TBar>` into a `specialize` alias declaration that lands
  right back here, so mode-objfpc and mode-delphi share one check. }
const
  TPC_CLASS  = 1;   { T: class       -- must be a class type }
  TPC_RECORD = 2;   { T: record      -- must be a value type }
  TPC_CTOR   = 4;   { T: constructor -- must be a class; see CheckTemplateConstraint }
  TPC_OPAQUE = 8;   { a constraint FORM this parser does not model: check nothing
                      for that parameter rather than enforce a partial reading }
  MAX_TPC_TYPES = 4;  { named class/interface constraints per parameter --
                        tgenconstraint27's TTest15 uses three plus `constructor` }
var
  TPConFlags   : array[0..MAX_TEMPLATES*MAX_TEMPLATE_PARAMS-1] of Integer;
  TPConNTypes  : array[0..MAX_TEMPLATES*MAX_TEMPLATE_PARAMS-1] of Integer;
  TPConTypeOff : array[0..MAX_TEMPLATES*MAX_TEMPLATE_PARAMS*MAX_TPC_TYPES-1] of Integer;
  TPConTypeLen : array[0..MAX_TEMPLATES*MAX_TEMPLATE_PARAMS*MAX_TPC_TYPES-1] of Integer;

function GCIsDescOrSelf(c, target: Integer): Boolean;
{ `c` is `target` or descends from it. Local rather than ir.inc's
  IsClassDescOrSelf, which is included AFTER this file. }
var guard: Integer;
begin
  Result := False;
  guard := 0;
  while (c >= 0) and (guard < MAX_UCLASS) do
  begin
    if c = target then
    begin
      Result := True;
      Exit;
    end;
    c := UClsParent[c];
    Inc(guard);
  end;
end;

function GCIntfDescends(dsc, anc: Integer): Boolean;
{ Interface `dsc` is `anc` or descends from it, walking UClsParent. }
var c, guard: Integer;
begin
  Result := False;
  c := dsc;
  guard := 0;
  while (c >= 0) and (guard < MAX_UCLASS) do
  begin
    if c = anc then
    begin
      Result := True;
      Exit;
    end;
    c := UClsParent[c];
    Inc(guard);
  end;
end;

function GCSupportsIntf(ci, intfCi: Integer): Boolean;
{ Does class `ci`, or an ancestor CLASS of it, DECLARE intfCi?

  "Declare" is the whole difficulty. The (class, interface) pairs live in the
  IMT rows, but pasparser_decl.inc does not store the declared list as written:
  having collected it, it appends every ANCESTOR of each declared interface so
  that `is`/`as`/`Supports` and base-interface assignment work
  (pasparser_decl.inc, "A class implementing a derived interface also
  implements every ancestor interface"). The IMT is therefore the CLOSURE, and
  the constraint rule needs the generating set: a class listing only ITest2
  (= interface(ITest1)) does NOT satisfy `T: ITest1`. The corpus pins that from
  three sides -- tgenconstraint18, 23 and 25 are all FAIL-marked and all accept
  under the closure.

  The generating set is recoverable without touching pasparser_decl.inc,
  because that flattening appends: `implOrig` freezes the declared count before
  the ancestor walk runs, and IMT rows are emitted in implIntf order. So the
  declared interfaces are a PREFIX, and a row is flattened-in exactly when some
  EARLIER row of the same class descends from it. That reconstruction is exact
  for every shape here; its one blind spot is a class that redundantly lists
  both a derived interface and its ancestor in that order
  (`class(TFoo, ITest2, ITest1)`), where the second is read as flattened. No
  test in the corpus writes that, and the effect is a refusal rather than a
  wrong acceptance. Recording implOrig in defs.inc would make it exact -- see
  the note filed with the ticket.

  ANCESTOR CLASSES are walked: a descendant really does implement what its base
  declares, and tgenconstraint1's TTest15<TTestClass8> needs it (TTestClass8
  declares only ITest2; its ITest1 comes from the base class TTestClass7). }
var c, i, j, guard: Integer;
    flattened: Boolean;
begin
  Result := False;
  c := ci;
  guard := 0;
  while (c >= 0) and (guard < MAX_UCLASS) do
  begin
    for i := 0 to IMTCount - 1 do
      if (IMTClass[i] = c) and (IMTIntf[i] = intfCi) then
      begin
        flattened := False;
        for j := 0 to i - 1 do
          if (IMTClass[j] = c) and (IMTIntf[j] <> intfCi) and
             GCIntfDescends(IMTIntf[j], intfCi) then
            flattened := True;
        if not flattened then
        begin
          Result := True;
          Exit;
        end;
      end;
    c := UClsParent[c];
    Inc(guard);
  end;
end;

procedure ConstraintError(const msg: AnsiString);
{ A constraint diagnostic, reported at the right LINE whether it fires during
  the parse or during the end-of-section drain. While draining, the parser sits
  at the token that closed the type section, which can be hundreds of lines from
  the specialization the message is about -- and a diagnostic that names the
  wrong line is worse than one with no line at all, because it sends the reader
  somewhere real. PendConCurLine is >0 only inside DrainPendingConstraints. }
begin
  if PendConCurLine > 0 then
    ErrorAt(PendConCurLine, msg)
  else
    Error(msg);
end;

procedure RecordPendingConstraint(ti, k: Integer; const specArg: AnsiString);
{ Park one (template, parameter, argument) triple for re-checking when the type
  section closes. The name is copied into TokChars rather than held as an
  AnsiString, matching PendingSpec*'s reason: a frozen AnsiString array of this
  width costs real BSS in the compiler's own image. }
var i: Integer;
begin
  if PendConCount >= MAX_PENDING_CONSTRAINTS then
    Error('too many deferred generic constraint checks (MAX_PENDING_CONSTRAINTS)');
  PendConTi[PendConCount]   := ti;
  PendConK[PendConCount]    := k;
  PendConOff[PendConCount]  := TokCharLen;
  PendConLen[PendConCount]  := Length(specArg);
  PendConLine[PendConCount] := CurTok.Line;
  for i := 1 to Length(specArg) do
  begin
    if not TokCharFits(TokCharLen + 1) then Error('token char buffer overflow');
    TokChars[TokCharLen] := specArg[i];
    Inc(TokCharLen);
  end;
  Inc(PendConCount);
end;

procedure CheckTemplateConstraint(ti, k: Integer; const specArg: AnsiString;
                                  specArgKind: TTokenKind; final: Boolean);
{ Check one specialization argument against the constraint recorded for
  parameter k of template ti. Errors name the constraint that was violated --
  the point of the exercise is a diagnostic about the CONSTRAINT, not about
  whatever the argument later fails to do. }
var
  base, flags, nT, j, argCi, conCi: Integer;
  isClass, isIntf, conOk: Boolean;
  conName, pfx, what: AnsiString;
begin
  base := ti * MAX_TEMPLATE_PARAMS + k;
  flags := TPConFlags[base];
  nT := TPConNTypes[base];
  { Unconstrained, or a form this parser chose not to model: nothing to check.
    Every generic in lib/, examples/ and the compiler's own source takes this
    exit -- not one of them constrains a parameter -- so everything below is
    reachable only from code that actually wrote a constraint. }
  if ((flags and TPC_OPAQUE) <> 0) or ((flags = 0) and (nT = 0)) then Exit;

  argCi := -1;
  if specArgKind = tkIdent then argCi := FindUClass(specArg);
  isClass := (argCi >= 0) and (not UClsIsRecord[argCi]) and (not UClsIsInterface[argCi]);
  isIntf := (argCi >= 0) and UClsIsInterface[argCi];

  { ONLY a fully declared class type is judged here. Everything else -- a name
    not in the class table, or a forward stub whose real declaration is still
    ahead -- is left alone, because at THIS point in the parse "not a class" and
    "not declared yet" are the same observation, and refusing on it rejects
    ordinary code:

      type TInner<T: class> = class end;
           TC = class end;              { declared BEFORE the use, and still
           TA = TInner<TC>;               unknown when the check runs }

    DelphiRewriteGenericUses desugars `TInner<TC>` by inserting an alias
    declaration at insertAt -- immediately after the TEMPLATE -- so the
    specialization is parsed AHEAD of TC, and TC is not in the table yet. The
    objfpc spelling has the same hazard through a forward `TC = class;`, whose
    stub carries no parent link, so a `T: TObject` constraint sees no ancestor
    chain to walk. Both were measured as false rejections before this guard.

    The cost is that a constraint is not enforced against an argument the parse
    has not reached: tgenconstraint4 (`LongInt`) and 5 (`TClass`) name types
    that are not classes and never will be, and both are still accepted. Fixing
    those means checking constraints AFTER the type section closes rather than
    mid-parse, which is where this check belongs -- see the ticket. It is a
    missed rejection, never a wrong one, which is the right way round. }
  pfx := 'generic constraint violated: ' + Templates[ti].Name + '<' +
         TemplateParamNames[base] + '> ';

  { NOT in the class table. The bail above is right for a name the parse has
    not REACHED yet, but two kinds of name are not "not yet" -- they are
    settled now and stay settled, so a constraint that requires a class can be
    refused on them without waiting for anything:

      * a builtin scalar (`LongInt`, `Double`, ...). BuiltinTypeNameTk answers
        from a fixed table, not from the symbol table, so its answer cannot
        change later in the parse. A user type may SHADOW the name, but then
        FindUClass above already found it and we never get here.
      * `TClass`, the metaclass. ParseTypeKind (pasparser_decl.inc:729) lowers
        a bare `TClass` to a class REFERENCE -- tyPointer with a tyClass
        element -- and a class reference is not a class instance type, which is
        what `T: class` asks for. A user-declared TClass wins there too, and
        would likewise have been found above.

    Only the constraints that REQUIRE a class or interface are enforced here
    (`class`, `constructor`, and any named-type constraint): none of those can
    ever be satisfied by a scalar or a metaclass. `record` is deliberately left
    alone -- whether a builtin scalar satisfies a value-type constraint is a
    separate question this ticket did not measure, and the failure mode stays
    laxness, which is the right way round.
    Fixes tgenconstraint4 (`TTest1<LongInt>`) and 5 (`TTest1<TClass>`), both
    `T: class`, both previously accepted. }
  if argCi < 0 then
  begin
    { NOT FINAL: the type section is still open, so this name may still be
      DECLARED below us -- including a user type that shadows a builtin scalar
      name, which is legal and which fpc 3.2.2 accepts. Judging here rejects it.
      Record and re-ask at the section's end, where FindUClass sees everything.

      This is not a refinement, it is the fix for a FALSE REJECTION this
      function shipped with on 2026-08-31: `type LongInt = class end;` declared
      after the template, then `TNeedsClass<LongInt>`, was refused as "a value
      type" because the builtin table answered for a name the user had taken.
      DelphiRewriteGenericUses puts the specialization AHEAD of anything below
      the template, so "declared later" is the common case, not the exotic one. }
    if not final then
    begin
      RecordPendingConstraint(ti, k, specArg);
      Exit;
    end;

    if BuiltinTypeNameTk(specArg) <> tyUnknown then
      what := 'a value type'
    else if CaseEqual(specArg, 'tclass') then
      what := 'a class reference'
    else
      Exit;   { not declared anywhere, and not a builtin -- stays lax }

    if (flags and TPC_CLASS) <> 0 then
      ConstraintError(pfx + 'is constrained to `class`, but ' + specArg +
                      ' is ' + what);
    if (flags and TPC_CTOR) <> 0 then
      ConstraintError(pfx + 'is constrained to `constructor`, but ' + specArg +
                      ' is ' + what + ' and only a class can have one');
    if nT > 0 then
      ConstraintError(pfx + 'is constrained to ' +
            GetTokenStrFromRaw(TPConTypeOff[base * MAX_TPC_TYPES],
                               TPConTypeLen[base * MAX_TPC_TYPES]) +
            ', but ' + specArg + ' is ' + what);
    Exit;
  end;
  { A FORWARD stub is not unknown -- it is a class whose ancestry is TObject and
    which implements nothing YET, and fpc 3.2.2 judges it on exactly that, at the
    specialization point, without waiting for the real declaration below. So this
    is not a case to skip and not a case to defer: it is a case to answer, and
    the checks below already answer it correctly once they are allowed to run.

    Measured against fpc 3.2.2 on one shape (`TTest = class;` forward, the
    specialization, then `TTest = class(TSomeClass)`), one row per constraint:

      | constraint      | fpc      | why                                     |
      | (none)          | ACCEPT   | nothing to check                        |
      | `class`         | ACCEPT   | a stub IS a class                       |
      | `TObject`       | ACCEPT   | every class descends from TObject       |
      | `record`        | REJECT   | "Record type expected"                  |
      | `TSomeClass`    | REJECT   | the stub carries no parent yet          |
      | `IInterface`    | REJECT   | the stub implements nothing yet         |

    isClass is True for a stub, its parent chain is empty and its interface list
    is empty, so every row above falls out of the existing checks. The rule is
    NOT "a forward stub is an error in its own right", which is what this
    ticket's fix section proposed before the measurement -- `T: class` against a
    stub is legal and common. Fixes tgenconstraint38 and 39.
    bug-p-generic-constraints-are-checked-before-the-type-section-closes }

  { argCi >= 0 past the guard above, so these three are the whole space:
    `object` and `record` both arrive as UClsIsRecord and read as a value type. }
  if isClass then what := 'a class type'
  else if isIntf then what := 'an interface type'
  else what := 'a value type';

  if ((flags and TPC_CLASS) <> 0) and (not isClass) then
    Error(pfx + 'is constrained to `class`, but ' + specArg + ' is ' + what);

  { `record` is the VALUE-type constraint: a class or an interface fails it and
    everything else passes. `object` reaches here as UClsIsRecord (it lowers as
    an advanced record since d23f52948), which is the right answer for it. }
  if ((flags and TPC_RECORD) <> 0) and (isClass or isIntf) then
    Error(pfx + 'is constrained to `record`, but ' + specArg + ' is ' + what);

  { `constructor` is enforced only as far as "must be a class". The corpus
    pins exactly that much -- tgenconstraint13/34/35/36 all pass a non-class --
    and no test anywhere requires a CLASS to be refused for lacking a
    parameterless constructor, so the second half would be an unverified
    rejection path over real code. Left deliberately, and noted in the ticket. }
  if ((flags and TPC_CTOR) <> 0) and (not isClass) then
    Error(pfx + 'is constrained to `constructor`, but ' + specArg + ' is ' +
          what + ' and only a class can have one');

  for j := 0 to nT - 1 do
  begin
    conName := GetTokenStrFromRaw(TPConTypeOff[base * MAX_TPC_TYPES + j],
                                  TPConTypeLen[base * MAX_TPC_TYPES + j]);
    conCi := FindUClass(conName);
    { The constraint names a type we cannot resolve here -- unchecked, for the
      same reason an unresolved argument is. }
    if conCi < 0 then Continue;
    if UClsIsInterface[conCi] then
    begin
      { Satisfied by a CLASS that declares the interface, or by an INTERFACE
        that is it or descends from it -- tgenconstraint1 accepts
        TTest5<IInterface>, TTest5<ITest1> and TTest5<ITest2> against
        `T: IInterface`, while tgenconstraint17 rejects TTest7<IInterface>
        against `T: ITest1` because IInterface is the ancestor, not a
        descendant. The direction is the whole distinction. }
      if isIntf then
      begin
        { `T: IInterface` is the interface ROOT constraint and it is the exact
          mirror of `T: TObject` in the else-branch below, for the same reason
          and with the same fix. An interface's UClsParent is -1 unless it names
          a parent explicitly, so GCIntfDescends walks a chain that structurally
          never reaches IInterface: it answered True only when argCi = conCi.
          A FORWARD stub (`ITestInterface = interface;`) makes that visible,
          because a stub has no chain at all -- which is why nothing hit it
          until the forward declaration started parsing.

          In Pascal every interface descends from IInterface, so answer it in
          the coordinate system where that is expressible. Not a loosening: the
          DIRECTION still matters everywhere else, and tgenconstraint17's
          rejection of TTest7<IInterface> against `T: ITest1` goes through
          GCIntfDescends unchanged.
          bug-p-a-forward-interface-declaration-is-not-parsed (the landmine its
          own ticket predicted, credit frankwasm) }
        if CaseEqual(conName, 'IInterface') or CaseEqual(conName, 'IUnknown') then
          conOk := True
        else
          conOk := GCIntfDescends(argCi, conCi);
      end
      else
        conOk := isClass and GCSupportsIntf(argCi, conCi);
      if not conOk then
        Error(pfx + 'is constrained to `' + conName + '`, but ' + specArg +
              ' does not implement or descend from it');
    end
    else
    begin
      { `T: TObject` is the ROOT constraint, and it cannot be answered by
        walking UClsParent: pasparser_decl.inc:4594-4606 deliberately leaves
        parentCi = -1 for `class(TObject)` AND for a plain `class`, because a
        real parent link would relocate every `class(TObject)` VMT and break the
        implicit-root model. TObject is nonetheless a registered builtin class
        ROW, so FindUClass finds it here and the walk below then looks for a row
        the chain structurally never reaches -- terminating at -1 for every user
        class. `TBox<TObject>` passed only because argCi = conCi matched on the
        first iteration; every descendant, implicit or explicit, was rejected.

        Two representations of "descends from TObject" that were never
        reconciled -- the parent chain says -1, the class table says a row --
        and the check asked in the coordinate system where the answer is
        unreachable. Answer it in the other one: in Pascal EVERY class descends
        from TObject, so this constraint means exactly `isClass`, which is
        already computed. Not a loosening -- a non-class still fails, so the
        FAIL-marked tgenconstraint tests stay rejected.
        regression-p-generic-constraint-check-rejects-a-class-declared-in-the-same-type-section }
      if CaseEqual(conName, 'TObject') then
        conOk := isClass
      else
        conOk := isClass and GCIsDescOrSelf(argCi, conCi);
      if not conOk then
        Error(pfx + 'is constrained to `' + conName + '`, but ' + specArg +
              ' is not ' + conName + ' or a descendant of it');
    end;
  end;
end;

procedure DrainPendingConstraints;
{ Re-ask every constraint whose argument did not resolve mid-parse, now that the
  type section has closed and FindUClass can see everything declared in it.
  Called unconditionally -- an empty list costs one comparison, and making the
  call conditional on a counter is how the sibling flush came to be unreachable
  for the common case.

  `final` is True here, so an argument that STILL does not resolve is judged
  rather than skipped: at this point "not in the class table" no longer means
  "not yet". That is what makes `TTest1<LongInt>` a rejection while
  `TNeedsClass<LongInt>` with a user `LongInt = class` below the template stays
  an acceptance -- the same name, and the only thing separating them is whether
  we asked before or after the section closed. }
var i: Integer;
begin
  for i := 0 to PendConCount - 1 do
  begin
    PendConCurLine := PendConLine[i];
    CheckTemplateConstraint(PendConTi[i], PendConK[i],
                            GetTokenStrFromRaw(PendConOff[i], PendConLen[i]),
                            tkIdent, True);
  end;
  PendConCurLine := 0;
  PendConCount := 0;
end;

procedure ParseGenericTemplate;
begin
  Next; { consume 'generic' }
  if CurTok.Kind <> tkIdent then Error('expected generic class name');
  ParseGenericTemplateNamed(CurTok.SVal, False);
end;

procedure ParseGenericTemplateNamed(const templateNameIn: AnsiString; delphiForm: Boolean);
var
  templateName: AnsiString;
  depth, startTok, cur, finalCur, np, gi, scan, bEnd: Integer;
  hintLo, hintHi: Integer;   { the hint-directive span, excluded from the arena }
  hLo: Integer;              { candidate span start, promoted only if the arm commits }
  dgenAt, dgenRounds, dgenBefore, dgenAtBefore, dgenT, dgenEmitted: Integer;   { the nested-specialize fixed point }
  pnames: array[0..MAX_TEMPLATE_PARAMS-1] of AnsiString;
  doneParams, bodyless: Boolean;
  { per-parameter constraints, flushed into TPCon* with the names below }
  pconFlags   : array[0..MAX_TEMPLATE_PARAMS-1] of Integer;
  pconNTypes  : array[0..MAX_TEMPLATE_PARAMS-1] of Integer;
  pconTypeOff : array[0..MAX_TEMPLATE_PARAMS*MAX_TPC_TYPES-1] of Integer;
  pconTypeLen : array[0..MAX_TEMPLATE_PARAMS*MAX_TPC_TYPES-1] of Integer;
  cFlags, cNTypes, groupStart, cgi, cj: Integer;
  cTypeOff, cTypeLen: array[0..MAX_TPC_TYPES-1] of Integer;
begin
  hintLo := -1; hintHi := -1;
  { Copy BEFORE Next: callers pass CurTok.SVal, and a const AnsiString param
    aliases it by reference — Next would mutate the name out from under us. }
  templateName := templateNameIn;
  Next; { consume the template name (caller verified it) }

  { <T> / <TKey, TData> / <T: TObject> / <TKey; TData: TObject> — groups of
    comma-separated names, each group with an optional `: constraint` (the
    constraint list runs to the next `;` or `>`), groups separated by `;`.
    Constraints are RECORDED here and checked at each specialization: pxx
    generics are token substitution, so the template body has nothing concrete
    to check against and the argument is the only place the question can be
    asked. They used to be skipped outright, which meant no constraint was ever
    enforced at all -- see the TPCon* block above. }
  Expect(tkLt, '<');
  np := 0;
  doneParams := False;
  for cj := 0 to MAX_TEMPLATE_PARAMS - 1 do
  begin
    pconFlags[cj] := 0;
    pconNTypes[cj] := 0;
  end;
  repeat
    groupStart := np;
    repeat
      if CurTok.Kind <> tkIdent then Error('expected generic parameter name');
      if np >= MAX_TEMPLATE_PARAMS then Error('too many generic parameters (MAX_TEMPLATE_PARAMS)');
      pnames[np] := CurTok.SVal; Inc(np); Next;
    until not Eat(tkComma);
    if Eat(tkColon) then
    begin
      { The constraint list belongs to the whole comma group just parsed:
        `<T1, T2: ITest1>` constrains BOTH parameters (tgenconstraint31-33). }
      cFlags := 0;
      cNTypes := 0;
      repeat
        if CurTok.Kind = tkClass then cFlags := cFlags or TPC_CLASS
        else if CurTok.Kind = tkRecord then cFlags := cFlags or TPC_RECORD
        else if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'constructor') then
          cFlags := cFlags or TPC_CTOR
        else if CurTok.Kind = tkIdent then
        begin
          { a named class or interface constraint }
          if cNTypes >= MAX_TPC_TYPES then cFlags := cFlags or TPC_OPAQUE
          else
          begin
            cTypeOff[cNTypes] := TokCharsAppend(CurTok.SVal);
            cTypeLen[cNTypes] := Length(CurTok.SVal);
            Inc(cNTypes);
          end;
        end
        else
          { a form this parser does not model (a qualified name, a nested
            specialization): enforce NOTHING for these parameters rather than
            act on half a reading }
          cFlags := cFlags or TPC_OPAQUE;
        Next;
      until not Eat(tkComma);
      { Anything still standing before the `;`/`>` is a shape we did not model
        either -- skip it exactly as this loop always did, and mark it opaque so
        the partial reading above is never enforced. }
      if (CurTok.Kind <> tkSemicolon) and (CurTok.Kind <> tkGt) then
      begin
        cFlags := cFlags or TPC_OPAQUE;
        while (CurTok.Kind <> tkSemicolon) and (CurTok.Kind <> tkGt) and
              (CurTok.Kind <> tkEOF) do
          Next;
      end;
      for cgi := groupStart to np - 1 do
      begin
        pconFlags[cgi] := cFlags;
        pconNTypes[cgi] := cNTypes;
        for cj := 0 to cNTypes - 1 do
        begin
          pconTypeOff[cgi * MAX_TPC_TYPES + cj] := cTypeOff[cj];
          pconTypeLen[cgi * MAX_TPC_TYPES + cj] := cTypeLen[cj];
        end;
      end;
    end;
    if not Eat(tkSemicolon) then doneParams := True;
  until doneParams;
  { `generic TList<_T>=class(...)` -- no space before the `=`. The lexer's
    maximal munch makes that ONE tkGe token, and the grammar here wants `>`
    then `=`, so the header was refused with "expected '>' before '>='". A
    space cannot change what a program means, and fpc 3.2.2 accepts both
    spellings; the FPC test suite writes the tight one throughout (8 rows of
    the generics cluster: tgeneric1/3/5/6/8/10/11/92).

    Unambiguous HERE and only here. By this point the header has already been
    recognised as a template declaration and the parser is committed to it, so
    the sequence `>` `=` is the only thing the grammar admits -- a `>=`
    COMPARISON cannot occur at this position. That matters because the tkGe
    spelling is load-bearing elsewhere: the header collector's own comment
    (see ParseGenericTemplateNamed's caller, `a < b >= c` lexes `>=` as tkGe)
    uses exactly this distinction to tell a template header from a comparison,
    so tkGe must NOT be split globally or that discriminator is destroyed.
    That is why this is a consumer-side fix and not a lexer change.

    The two token-scanning detectors that ALSO test for tkGt-then-tkEq are
    left alone deliberately: they are not on this path (the diagnostic proves
    detection had already succeeded and the parser had reached this Expect).
    Widening them without a row that needs it would be a guard whose necessity
    was never shown. feature-pascal-corpus-fpc-testsuite }
  if CurTok.Kind = tkGe then
    Next
  else
  begin
    Expect(tkGt, '>');
    Expect(tkEq, '=');
  end;

  { Generic templates: class / record / packed record (depth-counted to the
    matching `end`), or array / procedure / function types (run to the
    terminating `;`) — feature-pascal-generic-nonclass-templates. Generics are
    token substitution, so capture is purely lexical; the specialization
    streams the body and ParseTypeSection's ordinary type-decl dispatch
    (class/record/array/procvar branches) parses it. }
  if not ((CurTok.Kind in [tkClass, tkRecord, tkPacked, tkArray,
                            tkProcedure, tkFunction]) or
          ((CurTok.Kind = tkIdent) and
           (CaseEqual(CurTok.SVal, 'interface') or CaseEqual(CurTok.SVal, 'object')))) then
    Error('generic templates must be class, record, object, interface, array or procedure declarations');

  startTok := TokPos - 1;
  if CurTok.Kind = tkPacked then
  begin
    Next;   { capture includes 'packed'; depth-count from the 'record' }
    if CurTok.Kind <> tkRecord then Error('generic packed template must be a record');
  end;
  if (Tokens[startTok].Kind = tkArray) or (Tokens[startTok].Kind = tkProcedure) or
     (Tokens[startTok].Kind = tkFunction) then
  begin
    { no `end`: the body runs to the first ';' outside (),[] — and outside an
      inline `record ... end` element type (tgeneric25's
      `array[0..1] of record A: T; B: String; end`), whose own semicolons
      must not terminate the capture. }
    depth := 0;
    cur := TokPos;
    while cur < TokCount do
    begin
      if (Tokens[cur].Kind = tkLParen) or (Tokens[cur].Kind = tkLBrack) then Inc(depth)
      else if (Tokens[cur].Kind = tkRParen) or (Tokens[cur].Kind = tkRBrack) then Dec(depth)
      else if (Tokens[cur].Kind = tkRecord) or (Tokens[cur].Kind = tkClass) then
      begin
        { skip the whole record/class body: end-depth count }
        gi := 1;   { reuse gi as the end-depth counter }
        Inc(cur);
        while (cur < TokCount) and (gi > 0) do
        begin
          if (Tokens[cur].Kind = tkRecord) or (Tokens[cur].Kind = tkClass) then Inc(gi)
          else if Tokens[cur].Kind = tkEnd then Dec(gi);
          Inc(cur);
        end;
        continue;
      end
      else if (Tokens[cur].Kind = tkSemicolon) and (depth = 0) then Break;
      Inc(cur);
    end;
    if cur < TokCount then Inc(cur);   { include the ';' }
    finalCur := cur;
  end
  else
  begin
  { A class or interface declaration need not HAVE a body: a forward
    `class;`, a bodyless derived class `class(TBase);`, or a metaclass
    `class of T;`. There is no `end` to count down to, so the depth loop
    below would run on and swallow whatever declaration ends next --
    rtl-generics' one-line
      `TGStringComparer<T> = class(TGStringComparer<T, TDelphiQuadrupleHashFactory>);`
    captured 126 further lines into the template and reported the damage as
    an error deep inside the swallowed text. Detect the bodyless forms up
    front; only a real body goes through the depth count. }
  bodyless := False;
  cur := TokPos;
  if (Tokens[startTok].Kind = tkClass) or
     ((Tokens[startTok].Kind = tkIdent) and TokenCaseEqual(startTok, 'interface')) then
  begin
    if (Tokens[startTok].Kind = tkClass) and (cur < TokCount) and (Tokens[cur].Kind = tkOf) then
    begin
      while (cur < TokCount) and (Tokens[cur].Kind <> tkSemicolon) do Inc(cur);
      bodyless := True;
    end
    else
    begin
      scan := cur;
      { `class abstract;` / `class sealed(TBase);` -- the Delphi modifiers sit
        between `class` and the heritage list or the `;`. Unskipped, the
        bodyless test below looks at `abstract` rather than at the `;`, decides
        the declaration HAS a body, and hands it to the depth loop -- which has
        no `end` to count down to and swallows every following declaration
        until it finds one. That is what walled rtl-generics at
        `TCustomPointersEnumerator<T, PT> = class abstract(TEnumerator<PT>);`
        and reported the damage 24 lines EARLIER, on a line that was fine.
        Needs all three of generic + modifier + bodyless: the non-generic path
        consumes the modifiers itself (pasparser_decl.inc ~4449) and a real
        body ends at its own `end`.
        This is the sibling of the same omission in CollectNestedTypeNames
        above -- one decision, two hand-rolled copies. }
      while (scan < TokCount) and (Tokens[scan].Kind = tkIdent) and
            (TokenCaseEqual(scan, 'abstract') or
             TokenCaseEqual(scan, 'sealed')) do Inc(scan);
      if (scan < TokCount) and (Tokens[scan].Kind = tkLParen) then
      begin
        depth := 0;
        repeat
          if Tokens[scan].Kind = tkLParen then Inc(depth)
          else if Tokens[scan].Kind = tkRParen then Dec(depth);
          Inc(scan);
        until (scan >= TokCount) or (depth = 0);
      end;
      { ...and past a hint directive, for the same reason the modifiers are
        skipped above: this test asks "is the next token a ';'", so anything
        legal in between makes a BODYLESS declaration read as one with a body.
        Measured pre-fix on binary 39e033c85335: `class(TObject) deprecated;`
        swallowed to EOF and blamed the final '.'. }
      { The span is recorded ONLY if this arm commits. Setting it before the
        test looked equivalent and was not: `TG<T> = class(TObject) library:
        Integer; end;` is a class with a FIELD named `library` -- a hint
        directive name is an ordinary identifier -- so the skip runs, the ';'
        test fails, bodyless stays False, and a span covering that field would
        then have been excluded from the arena and the field would vanish. It
        survived only because the `end`-bodied arm overwrites both variables
        further down, which is ordering luck rather than a guarantee. }
      hLo := scan; SkipHintDirectiveToks(scan);
      if (scan < TokCount) and (Tokens[scan].Kind = tkSemicolon) then
      begin
        cur := scan;
        bodyless := True;
        hintLo := hLo; hintHi := scan;
      end;
    end;
  end;

  if bodyless then
  begin
    if cur < TokCount then Inc(cur);   { include the ';' }
    finalCur := cur;
  end
  else
  begin
  depth := 1;
  cur := TokPos;
  while (cur < TokCount) and (depth > 0) do
  begin
    if Tokens[cur].Kind = tkClass then
    begin
      { Three cases, one decision, one implementation -- ClassTokOpensBody.
        A member prefix (`class function/var/property/of`, soft
        `class constructor`) opens no body; so does a BODILESS declaration
        (`TEnumerator = class(TCustomListEnumerator<T>);`, nested inside
        TList's own `type` section in rtl-generics), and counting either as an
        opener leaves depth one too high, so this template's `end` closes the
        wrong level and the capture swallows every declaration up to the next
        stray `end`. Measured: TList captured 10,914 tokens against a corpus
        maximum of 1,677 everywhere else.
        bug-p-the-rtl-generics-corpus-stops-on-tkey-in-a-tlist-body }
      if ClassTokOpensBody(cur, bEnd) then
        Inc(depth)
      else if bEnd >= 0 then
        cur := bEnd;   { the Inc(cur) below steps past the ';' }
    end
    else if (Tokens[cur].Kind = tkRecord) or RawOpensObject(Tokens[cur], Tokens[cur-1].Kind) then
      Inc(depth)
    else if Tokens[cur].Kind = tkEnd then
      Dec(depth);
    Inc(cur);
  end;

  { A hint directive sits BETWEEN the closing `end` and the ';' --
    `TTest<T> = class end deprecated 'M';`. The depth loop above stops on the
    `end`, so the ';' test below was looking at `deprecated`, never consumed
    the ';', and left the outer parser resuming ON the directive. Every
    generic type carrying a hint answered `expected 'begin' before
    'deprecated'`; dropping the `<T>` compiled, because the non-generic path
    has gone through SkipHintDirectives since it was written. This is that
    procedure's template arm, over token INDICES rather than CurTok, and it
    shares IsHintDirectiveName so the two cannot drift apart -- which is the
    whole reason that function exists.
    The directives land INSIDE the captured span, like the ';' does, so a
    specialization re-emits them and the non-generic path parses them there.
    Of the two sibling terminators only ONE was safe, and testing rather than
    reasoning is what said so. The no-`end` arm breaks at the first ';' at
    depth 0, already past any directive. The BODYLESS arm was not safe: it
    tests for ';' at a fixed point, so `TB<T> = class(TObject) deprecated;`
    failed its test, was ruled to HAVE a body, and went to a depth loop with no
    `end` to find -- swallowing the rest of the file and reporting `expected
    'begin' before '.'`. That is a worse failure than the one being fixed here
    and it is fixed at that arm.
    bug-p-a-hint-directive-on-a-generic-type-is-a-parse-error }
  hintLo := cur; SkipHintDirectiveToks(cur); hintHi := cur;

  if (cur < TokCount) and (Tokens[cur].Kind = tkSemicolon) then
    Inc(cur);

  finalCur := cur;  { save before for-loop clobbers 'cur' }
  end;
  end;

  if TemplateCount >= MAX_TEMPLATES then Error('too many generic templates');
  Templates[TemplateCount].Name := templateName;
  for gi := 0 to np - 1 do
  begin
    TemplateParamNames[TemplateCount * MAX_TEMPLATE_PARAMS + gi] := pnames[gi];
    TPConFlags[TemplateCount * MAX_TEMPLATE_PARAMS + gi] := pconFlags[gi];
    TPConNTypes[TemplateCount * MAX_TEMPLATE_PARAMS + gi] := pconNTypes[gi];
    for cj := 0 to pconNTypes[gi] - 1 do
    begin
      TPConTypeOff[(TemplateCount * MAX_TEMPLATE_PARAMS + gi) * MAX_TPC_TYPES + cj] :=
        pconTypeOff[gi * MAX_TPC_TYPES + cj];
      TPConTypeLen[(TemplateCount * MAX_TEMPLATE_PARAMS + gi) * MAX_TPC_TYPES + cj] :=
        pconTypeLen[gi * MAX_TPC_TYPES + cj];
    end;
  end;
  TemplateNParams[TemplateCount] := np;
  if PxxDbgEnabled('p.tmpl') then
    writeln('PXXDBG p.tmpl reg idx=', TemplateCount, ' name=', templateName,
            ' np=', np, ' delphi=', Ord(delphiForm));
  TemplateIsDelphi[TemplateCount] := delphiForm;
  { The one place a template is registered, so the one place these are set.
    Spelling the rule per caller is how the pointer arm of the nested-type case
    went missing three times over -- a rule spelled per caller fails by an
    ABSENT copy, and absent copies do not show up in a diff of the copies that
    are there. }
  TemplateUnitIdx[TemplateCount] := CurrentUnitIdx;
  TemplateDeclImpl[TemplateCount] := DeclInImplNow;
  Templates[TemplateCount].TokStart := TemplateTokenCount;
  Templates[TemplateCount].TokCount := 0;
  { Where this template's tokens CAME from, captured now because it is the only
    moment the answer is available: at splice time the body has been copied into
    the template pool and its origin index is gone. }
  if PasSrcOfTok(startTok) <> '' then
    TemplateSrcKey[TemplateCount] := InternKey(PasSrcOfTok(startTok))
  else
    TemplateSrcKey[TemplateCount] := -1;

  for cur := startTok to finalCur - 1 do
  begin
    { The hint directive is an annotation on the DECLARATION, not part of the
      type, so it is consumed above but never enters the arena. Uniform across
      both arms deliberately: with `deprecated` left in, a bodyless template
      re-emitted `TBodyless$Integer = class(TBase) deprecated;` at the
      specialization site and the emitter answered `expected ':' before 'end'`.
      The `end`-bodied arm happened to survive the same treatment, which is
      exactly why it should not be left to happen -- one concept, one rule.
      bug-p-a-hint-directive-on-a-generic-type-is-a-parse-error }
    if (hintLo >= 0) and (cur >= hintLo) and (cur < hintHi) then continue;
    { Normalise the mode-Delphi spelling of a reference to a DIFFERENT
      specialization of this same template into the objfpc one, by giving it the
      `specialize` keyword the rest of the machinery keys on. See
      DelphiSelfSpecNeedsKeyword for why this one case has no other owner. }
    if delphiForm and
       DelphiSelfSpecNeedsKeyword(TemplateCount, cur, finalCur, templateName) then
    begin
      CaptureSyntheticSpecializeKeyword;
      Templates[TemplateCount].TokCount := Templates[TemplateCount].TokCount + 1;
    end;
    CaptureTemplateTokenFrom(cur);
    Templates[TemplateCount].TokCount := Templates[TemplateCount].TokCount + 1;
  end;

  Inc(TemplateCount);

  if DebugTrace then
    writeln('TEMPLATE ', templateName, ' startTok=', startTok, ' endTok=', finalCur,
            ' endLine=', Tokens[finalCur-1].Line);

  { mode-Delphi form (`TFoo<T> = class`): desugar the rest of the token stream
    to the objfpc surface the machinery above already speaks — rewrite each
    concrete use `TFoo<Args>` to a minted alias ident (registering the alias
    declaration tokens `alias = specialize TFoo<Args>;` right after this
    template), and strip `<T>` from method impls `procedure TFoo<T>.M`. }
  { Run to a FIXED POINT, not once. One round can only collapse a `<...>` group
    whose arguments are already plain idents, so
    `specialize TBox<specialize TBox<Integer>>` needs two: round 1 rewrites the
    INNER group (its own arguments are concrete) to the alias `TBox$Integer`,
    which leaves the outer group in the collapsible shape for round 2. The
    outer's arm bailed out on the inner `specialize` ident and left the literal
    word in the stream, so every position except a type section reported
    `unknown type: specialize` -- var, local, field, parameter and function
    result alike, all five of which FPC accepts.

    A round is idle when it neither changed TokCount nor advanced dgenAt -- both,
    because an alias insertion and the removal of the group it replaced cancel
    exactly when one tuple is used twice, and TokCount alone then reads "idle" on
    a round that did work. The cap is a runaway guard,
    not a real limit: depth is the nesting depth of the source expression.
    bug-a-a-nested-inline-specialize-is-refused-outside-a-type-section }
  dgenAt := finalCur;
  dgenRounds := 0;
  repeat
    dgenBefore := TokCount;
    { EVERY template each round, not just the one that was just parsed. The
      nesting crosses templates as readily as it repeats one --
      `specialize TList<specialize TPair<Integer, AnsiString>>` -- and TList's
      own sweep ran before TPair existed, so it could not have collapsed the
      inner group then. Re-sweeping the earlier templates once TPair's round has
      turned the inner group into a plain ident is what finishes the outer one. }
    dgenAtBefore := dgenAt;
    CollectSpecializationBoundNamesFromTokens;
    CollectClassNestedTypesFromTokens;
    dgenEmitted := 0;
    for dgenT := 0 to TemplateCount - 1 do
      dgenEmitted := dgenEmitted +
                     DelphiRewriteGenericUses(dgenT, dgenAt, TemplateIsDelphi[dgenT]);
    Inc(dgenRounds);
    if dgenRounds > 16 then
      Error('generic specialization nested deeper than 16 levels (or a rewrite loop)');
  { …and dgenAt, for the reason spelled out in DesugarImportedDelphiGenericUses:
    inserted aliases and removed `<Args>` groups cancel in TokCount, so TokCount
    alone can read "idle" on a round that did work. }
  until (TokCount = dgenBefore) and (dgenAt = dgenAtBefore) and (dgenEmitted = 0);

  TokPos := finalCur;
  Next;
end;

{ Load the SpecSub* substitution set from a (template, specialization) pair. }
procedure SetSpecSubs(ti, si: Integer);
var k: Integer;
begin
  SpecSubCount := TemplateNParams[ti];
  { Shadowing is a property of the TEMPLATE's own declarations, so it is
    computed once per template and survives every stream of it. Resetting per
    specialization cleared the class body's findings before the method bodies
    streamed, which is exactly the case a field named after a type parameter
    hits. }
  if (not SpecSubShadowValid) or (ti <> SpecSubShadowTi) then
  begin
    for k := 0 to SpecSubCount - 1 do SpecSubShadowed[k] := False;
    SpecSubShadowTi := ti;
    SpecSubShadowValid := True;
  end;
  for k := 0 to SpecSubCount - 1 do
  begin
    SpecSubNames[k]  := TemplateParamNames[ti * MAX_TEMPLATE_PARAMS + k];
    SpecSubValues[k] := SpecConcreteNames[si * MAX_TEMPLATE_PARAMS + k];
    SpecSubKinds[k]  := SpecConcreteKinds[si * MAX_TEMPLATE_PARAMS + k];
  end;
end;

{ ---- QUALIFIED generic arguments, normalised to one token ------------------

  `specialize TEnum<TOuter.TPair>` is legal Pascal and FPC compiles it. Every
  mechanism here reads an argument as exactly ONE TOKEN -- five
  IsConcreteTypeArgKind tests, NestedSpecAlias, NestedSpecArg, the SpecSub*
  substitution set, and the storage type NSpecArg: array of TRawToken. A
  qualified name is three tokens and fits none of them.

  So it is NORMALISED, not special-cased: the dotted form is rewritten at the
  one place it is read into a single minted identifier naming an ordinary type
  alias, and the alias declaration is emitted through the prerequisite path that
  already exists for nested specializations. Nothing downstream ever sees a dot.
  The alternative -- teach all five tests and the storage type about token
  RANGES -- adds a second argument shape to six places, and per
  devdocs/dev/normalise-dont-special-case.md the second path is the one that
  stays broken.

  The target form is measured, not assumed: `TAlias = TOuter.TPair;` followed by
  `specialize TEnum<TAlias>` compiles and runs identically on pxx and FPC.

  NAME SPELLING, and why it carries a leading `$`. The specialization minter
  produces `Name$Arg1$Arg2`, so a plain `TOuter$TPair` here would be exactly what
  `TOuter<TPair>` mints -- a real collision between two different types under
  arity overloading, which is the failure that is silent. A leading `$` cannot be
  produced by that minter and cannot be written in source, so `$qual$TOuter$TPair`
  collides with nothing by construction. It is a synthetic tkIdent and is only
  ever compared as a string, so the character never has to be lexable.

  DECLARED ONCE PER COMPILATION. Two specializations naming the same qualified
  type would otherwise emit the alias twice and get a duplicate-type error, so a
  mint is recorded in QualAliasName the moment its declaration is emitted and is
  never emitted again. }

const MAX_QUAL_ARG_ALIASES = 128;
var
  QualAliasName : array[0..MAX_QUAL_ARG_ALIASES-1] of AnsiString;
  QualAliasCount: Integer;
  { pending for the specialization currently being parsed }
  QNeedName : array[0..MAX_TEMPLATE_PARAMS-1] of AnsiString;
  QNeedPath : array[0..MAX_TEMPLATE_PARAMS-1] of AnsiString;
  QNeedCount: Integer;

{ The mint for one dotted path: `TOuter.TPair` -> `$qual$TOuter$TPair`. }
function QualArgAliasName(const path: AnsiString): AnsiString;
var i: Integer; r: AnsiString;
begin
  r := '$qual$';
  for i := 1 to Length(path) do
    if path[i] = '.' then r := r + '$' else r := r + path[i];
  QualArgAliasName := r;
end;

{ Record that this specialization needs `aliasNm = path;` declared ahead of it.
  Silent no-op when the alias already exists -- that is the common case once a
  program names the same qualified type twice. }
procedure NoteQualArgNeed(const aliasNm, path: AnsiString);
var k: Integer;
begin
  for k := 0 to QualAliasCount - 1 do
    if CaseEqual(QualAliasName[k], aliasNm) then Exit;
  for k := 0 to QNeedCount - 1 do
    if CaseEqual(QNeedName[k], aliasNm) then Exit;
  if QNeedCount >= MAX_TEMPLATE_PARAMS then Exit;
  QNeedName[QNeedCount] := aliasNm;
  QNeedPath[QNeedCount] := path;
  Inc(QNeedCount);
end;

{ One token into NSpecIns. Flat, not nested inside EmitQualAliasDecl: nested
  routines appear nowhere else in this file. }
{ ===== The prerequisite buffer: ONE reservation rule, ONE push =====

  NSpecIns carries "declarations that must exist before this specialization".
  Four sites fill it and three emitters feed them, and until now each carried its
  own capacity arithmetic and its own idea of how to write a slot -- EmitSpecDecl
  open-coded the same six-line push ten times and EmitHoistedDecls copied raw
  tokens past every guard. Three encodings of one limit is how the fourth writer
  ends up with none.
  refactor-p-one-prerequisite-emitter-not-four-doors-into-nspecins }

procedure PrereqReserve(n: Integer);
begin
  if NSpecInsCnt + n > PREREQ_CAP then
    Error('nested specialization token buffer overflow');
end;

procedure PrereqPushRaw(const t: TRawToken);
begin
  PrereqReserve(1);
  NSpecIns[NSpecInsCnt] := t;
  Inc(NSpecInsCnt);
end;

{ Open the buffer. Every filler below appends, and QUEUE ORDER IS THE ORDERING
  RULE -- hoisted nested types, then qualified-argument aliases, then nested
  specializations, then the re-emitted declaration itself. That sequence is
  load-bearing and each step names the one before it: a nested prerequisite may
  take a qualified alias as its own argument, and a hoisted type may be named by
  either. It used to exist only as the statement order inside one begin/end,
  where the other three doors could not see it. }
procedure BeginPrereqs;
begin
  NSpecInsCnt := 0;
end;

{ Splice whatever is queued at `at` and report how many tokens went in, so a
  caller that must shift its own indices has the number rather than reading
  NSpecInsCnt back out.

  `needsTypeKeyword` is the decision that used to live at exactly one of the four
  doors. EmitLateNestedSpecDecls splices after the type-section loop has EXITED,
  where a bare `X = specialize Y<Z>;` is not a declaration -- the parser reads it
  where it expects begin/procedure/type and reports *Expected: begin*. The other
  three splice INTO a live type section, or insert `procedure` bodies, which are
  valid as they stand. Making it an argument means the fifth door has to answer
  the question instead of inheriting whichever answer its author happened to
  test. The keyword goes on at flush rather than at open so that a queue which
  ends up empty cannot splice a lone `type`. }
procedure FlushPrereqs(at: Integer; needsTypeKeyword: Boolean; var nInserted: Integer);
var q: Integer;
begin
  nInserted := 0;
  if NSpecInsCnt = 0 then Exit;
  if needsTypeKeyword then
  begin
    PrereqReserve(1);
    for q := NSpecInsCnt downto 1 do NSpecIns[q] := NSpecIns[q - 1];
    NSpecIns[0].Kind := tkType; NSpecIns[0].IVal := 0;
    NSpecIns[0].Line := Tokens[TokPos].Line;
    NSpecIns[0].SOffset := 0; NSpecIns[0].SLen := 0;
    Inc(NSpecInsCnt);
  end;
  InsertTokens(at, NSpecIns, NSpecInsCnt);
  nInserted := NSpecInsCnt;
  NSpecInsCnt := 0;
end;

{ "Something must be declared ahead of this." THREE counters mean it -- nested
  specializations, qualified-argument aliases and hoisted nested types -- each
  added by a different change with its own reset points, and a fourth kind of
  prerequisite meant a fourth clause at every site that asks. Forgetting one is
  silent: the declaration streams before its dependency exists. Asked in one
  place now, so the next kind is one edit.
  hoistPending is a parameter rather than a global because it is recomputed per
  declaration from HoistUsed/HoistAlreadyEmitted -- "still to emit", not "used". }
function PrereqsPending(hoistPending: Boolean): Boolean;
begin
  PrereqsPending := (NSpecCount > 0) or (QNeedCount > 0) or hoistPending;
end;

procedure QualPush(k: TTokenKind; const txt: AnsiString; ln: Integer);
begin
  PrereqReserve(1);
  NSpecIns[NSpecInsCnt].Kind := k;
  NSpecIns[NSpecInsCnt].IVal := 0;
  NSpecIns[NSpecInsCnt].Line := ln;
  if txt = '' then
  begin
    NSpecIns[NSpecInsCnt].SOffset := 0;
    NSpecIns[NSpecInsCnt].SLen := 0;
  end
  else
  begin
    NSpecIns[NSpecInsCnt].SOffset := TokCharsAppend(txt);
    NSpecIns[NSpecInsCnt].SLen := Length(txt);
  end;
  Inc(NSpecInsCnt);
end;

{ Emit `HoistFull = <the RHS, substituted>;` into NSpecIns for every candidate a
  generic argument actually named. Runs with HoistActive False so the RHS is not
  collapsed into a reference to the declaration being written. }
{ The candidate the identifier s names, or -1. }
function HoistIndexOf(const s: AnsiString): Integer;
var k: Integer;
begin
  Result := -1;
  for k := 0 to HoistCount - 1 do
    if CaseEqual(HoistName[k], s) then
    begin
      Result := k;
      Exit;
    end;
end;

{ An identifier behind one of these names a type, unless a `:` follows it. }
function HoistTypePos(prev, next: TTokenKind): Boolean;
begin
  HoistTypePos := (prev in [tkColon, tkCaret, tkOf, tkEq, tkLParen]) and (next <> tkColon);
end;

procedure HoistMarkNamed;
var k, q, m: Integer; again: Boolean;
begin
  { and every enumeration: a method body says `kB`, and with one type per
    specialization that is a member of some other one's
    bug-p-a-second-specialization-with-a-nested-enumeration-mixes-two-types }
  for k := 0 to HoistCount - 1 do
    if TemplateTokens[HoistStart[k]].Kind = tkLParen then HoistMark(k);
  { A nested type a lifted one names has to be lifted with it: its old name means
    nothing outside. bug-p-a-nested-class-as-a-generic-argument-cannot-name-itself }
  repeat
    again := False;
    for k := 0 to HoistCount - 1 do
      if HoistUsed[k] then
        for q := HoistStart[k] to HoistEnd[k] do
          if (TemplateTokens[q].Kind = tkIdent) and
             ((q = HoistStart[k]) or HoistTypePos(TemplateTokens[q - 1].Kind, TemplateTokens[q + 1].Kind)) then
          begin
            m := HoistIndexOf(GetTokenStrFromRaw(TemplateTokens[q].SOffset, TemplateTokens[q].SLen));
            if (m >= 0) and not HoistUsed[m] then
            begin
              HoistMark(m);
              again := True;
            end;
          end;
  until not again;
end;

{ Lifted candidate k is a class with a body: `X = class;` can go ahead of it. }
function HoistIsClass(k: Integer): Boolean;
begin
  HoistIsClass := (TemplateTokens[HoistStart[k]].Kind = tkClass) and (HoistEnd[k] > HoistStart[k]) and
                  (TemplateTokens[HoistStart[k] + 1].Kind <> tkOf);
end;

{ pass 0: `X = class;` for every class, the whole of everything else. pass 1,
  behind the specializations these name: the classes. A class may hold a list of
  itself. bug-p-a-nested-class-as-a-generic-argument-cannot-name-itself }
{ `X = class;` in the template: EmitHoistedDecls writes its own. }
function HoistIsForward(k: Integer): Boolean;
begin
  HoistIsForward := (TemplateTokens[HoistStart[k]].Kind = tkClass) and (HoistEnd[k] = HoistStart[k]);
end;

procedure EmitHoistedDecls(const specName: AnsiString; pass: Integer);
var k, n, q, ln, m: Integer; nxt: TTokenKind;
begin
  ln := 0;
  if TokPos > 0 then ln := Tokens[TokPos - 1].Line;
  for k := 0 to HoistCount - 1 do
    if HoistUsed[k] and (pass = 0) and HoistIsClass(k) and not HoistAlreadyEmitted(HoistFull[k]) then
    begin
      QualPush(tkIdent, HoistFull[k], ln);
      QualPush(tkEq, '', ln);
      QualPush(tkClass, '', ln);
      QualPush(tkSemicolon, '', ln);
    end
    else if HoistUsed[k] and ((pass = 0) or HoistIsClass(k)) and (not HoistIsForward(k)) and
            not HoistAlreadyEmitted(HoistFull[k]) then
    begin
      HoistActive := False;
      n := SpecializeToBuffer(HoistStart[k], HoistEnd[k] - HoistStart[k] + 1, specName);
      HoistActive := False;
      for q := 0 to n - 1 do
        if SpecializeTokens[q].Kind = tkIdent then
        begin
          nxt := tkSemicolon;
          if q < n - 1 then nxt := SpecializeTokens[q + 1].Kind;
          if (q = 0) or HoistTypePos(SpecializeTokens[q - 1].Kind, nxt) then
          begin
            m := HoistIndexOf(GetTokenStrFromRaw(SpecializeTokens[q].SOffset, SpecializeTokens[q].SLen));
            if (m >= 0) and HoistUsed[m] then
            begin
              SpecializeTokens[q].SOffset := TokCharsAppend(HoistFull[m]);
              SpecializeTokens[q].SLen := Length(HoistFull[m]);
            end;
          end;
        end;
      if HoistEmittedCount < MAX_HOISTED_NESTED * 8 then
      begin
        HoistEmitted[HoistEmittedCount] := HoistFull[k];
        Inc(HoistEmittedCount);
      end;
      { Its own message, because this is the one overflow a USER can hit with
        ordinary source and the remedy names a constant. Still one rule: the
        bound is PrereqReserve's. }
      if NSpecInsCnt + n + 4 > PREREQ_CAP then
        Error('hoisted nested type is too large for the prerequisite buffer ' +
              '(raise MAX_NESTED_SPECS): ' + HoistFull[k]);
      QualPush(tkIdent, HoistFull[k], ln);
      QualPush(tkEq, '', ln);
      for q := 0 to n - 1 do PrereqPushRaw(SpecializeTokens[q]);
      QualPush(tkSemicolon, '', ln);
    end;
end;

{ Emit `alias = A.B.C;` into NSpecIns, and mark the alias as declared so no
  later specialization emits it a second time. }
procedure EmitQualAliasDecl(const aliasNm, path: AnsiString);
var ln, i, start: Integer;
begin
  { Declared once per compilation, and the check lives HERE rather than in each
    caller: the Delphi rewrite reaches this with duplicates by construction (one
    entry per OCCURRENCE of the group, and it runs to a fixed point), while the
    objfpc path filters in NoteQualArgNeed. Two filters for one rule is how the
    second one goes stale, so there is one, and it is the one nothing can skip. }
  for i := 0 to QualAliasCount - 1 do
    if CaseEqual(QualAliasName[i], aliasNm) then Exit;
  ln := 0;
  if TokPos > 0 then ln := Tokens[TokPos - 1].Line;
  QualPush(tkIdent, aliasNm, ln);
  QualPush(tkEq, '', ln);
  start := 1;
  for i := 1 to Length(path) + 1 do
    if (i > Length(path)) or (path[i] = '.') then
    begin
      if start > 1 then QualPush(tkDot, '', ln);
      QualPush(tkIdent, Copy(path, start, i - start), ln);
      start := i + 1;
    end;
  QualPush(tkSemicolon, '', ln);
  if QualAliasCount < MAX_QUAL_ARG_ALIASES then
  begin
    QualAliasName[QualAliasCount] := aliasNm;
    Inc(QualAliasCount);
  end;
end;

{ PROBE (p.mint): every nested-specialization alias declaration this compiler
  mints, tagged with the SITE that minted it and printed with the ARGUMENT
  TOKENS exactly as they will be emitted. The defect shape it exists to catch is
  an argument that is still a template PARAMETER name -- `IEqualityComparer$TKey`
  -- which means the mapping through SpecSub* in NestedSpecArg did not happen or
  ran under the wrong substitution set. PXXDBG=p.mint:* prints all;
  p.mint:<text> prints only aliases containing <text> or minted from that
  template. bug-p-the-rtl-generics-corpus-stops-on-tkey-in-a-tlist-body }
procedure DbgMintTrace(const site, aliasNm, tmplNm: AnsiString; base, nArgs: Integer);
var k: Integer; flt: AnsiString;
begin
  flt := PxxDbgArg('p.mint');
  if flt = '' then Exit;
  if (flt <> '*') and (Pos(flt, aliasNm) = 0) and (not CaseEqual(flt, tmplNm)) then Exit;
  write('PXXDBG p.mint ', site, ' alias=', aliasNm, ' tmpl=', tmplNm, ' args=');
  for k := 0 to nArgs - 1 do
    write(GetTokenStrFromRaw(NSpecArg[base + k].SOffset, NSpecArg[base + k].SLen), ' ');
  writeln;
end;

{ Emit one `alias = specialize NAME<args>;` declaration into NSpecIns, reading
  the argument tokens from NSpecArg[base..base+nArgs-1]. }
procedure EmitSpecDecl(const aliasNm, tmplNm: AnsiString; base, nArgs: Integer);
var k: Integer; ln: Integer;
begin
  ln := 0;
  if TokPos > 0 then ln := Tokens[TokPos - 1].Line;
  { Reserve the whole declaration up front, so a partial one can never be
    spliced: 8 fixed tokens plus a comma and an argument per parameter. }
  PrereqReserve(8 + 2 * nArgs);
  QualPush(tkIdent, aliasNm, ln);
  QualPush(tkEq, '', ln);
  QualPush(tkIdent, 'specialize', ln);
  NSpecIns[NSpecInsCnt - 1].IVal := SPEC_DECL_EMITTED;
  QualPush(tkIdent, tmplNm, ln);
  QualPush(tkLt, '', ln);
  for k := 0 to nArgs - 1 do
  begin
    if k > 0 then QualPush(tkComma, '', ln);
    PrereqPushRaw(NSpecArg[base + k]);
  end;
  QualPush(tkGt, '', ln);
  QualPush(tkSemicolon, '', ln);
end;

{ Result = True means the declaration was DEFERRED: its nested generic
  prerequisites have been emitted ahead of a fresh copy of it, nothing was
  registered, and the caller must go round the type-section loop again rather
  than bind a class. See the nested-specialization note above SpecializeStream. }
{ Sweep this template's mode-Delphi method impls for nested prerequisites,
  bounded by the header offsets DelphiRewriteGenericUses RECORDED when it deleted
  a `<T>` (GenMethImplSOff). Attribution is by construction: a range is scanned
  only when its offset is a recorded header of THIS template, never by matching
  argument names -- `T` and `U` are the commonest parameter names there are, and
  matching on shape would register a prerequisite under the wrong substitution.

  The copy is SCRATCH. BufferGenericMethod keeps "each (method, specialization)
  pair is materialised exactly once" by a before/after split, so registering
  these as buffered methods would make the parser's own later call the second
  buffering of the same body. TemplateTokenCount is restored.

  Called twice, at two different times, and the second time is the point:
  from ParseSpecialization (the method impls the parser has not reached yet) and
  from EmitLateNestedSpecDecls at the end of the type section, by which time the
  rewrite has run over bodies it had not reached the first time. }
{ The start index of the method-IMPLEMENTATION header whose class name sits at
  nameIdx, or -1 when nameIdx is not a header's class name at all.

  THE `-1` IS THE POINT, AND IT IS WHY THIS IS A FUNCTION AND NOT TWO COPIES.
  A qualified impl of a NESTED class -- `constructor TQueue<T>.TEnumerator.Create`
  -- has its class name at the HEAD of the dotted path, and after the `<T>` strip
  the stream reads `constructor TQueue . TEnumerator . Create`. Every `<ident> .`
  in that path answers a name match, so a scan keyed on the name alone matched
  `TEnumerator` too and captured a range starting at the DOT. Specializing the
  unit-level `TEnumerator<T>` then scanned TQueue's nested class body and minted
  a `TQueue<...>` nobody asked for -- which on rtl-generics closes a cycle and
  climbs a 55-rung ladder of ever-longer alias names until
  `too many deferred specializations`.
  The tell is what PRECEDES the name: only `procedure` / `function` /
  `constructor` / `destructor` (the last two are soft keywords, lexed as
  tkIdent, so compared by text) begin a header. A preceding tkDot says
  qualifier, never header.
  bug-p-a-specialization-alias-grows-one-segment-per-round-when-an-argument-never-resolves }
function DelphiMethImplHdrStart(nameIdx: Integer): Integer;
var r: Integer;
begin
  r := -1;
  if nameIdx >= 1 then
  begin
    if (Tokens[nameIdx - 1].Kind = tkProcedure) or
       (Tokens[nameIdx - 1].Kind = tkFunction) then
      r := nameIdx - 1
    else if (Tokens[nameIdx - 1].Kind = tkIdent) and
            (CaseEqual(GetTokenStrFromRaw(Tokens[nameIdx - 1].SOffset,
                                          Tokens[nameIdx - 1].SLen), 'constructor') or
             CaseEqual(GetTokenStrFromRaw(Tokens[nameIdx - 1].SOffset,
                                          Tokens[nameIdx - 1].SLen), 'destructor')) then
      r := nameIdx - 1
    { `class operator TM.*`: without it a specialization above the bodies had
      every method but its operators
      bug-p-a-generic-records-operators-are-lost-when-a-method-comes-first }
    else if (nameIdx >= 2) and (Tokens[nameIdx - 1].Kind = tkIdent) and
            (Tokens[nameIdx - 2].Kind = tkClass) and
            CaseEqual(GetTokenStrFromRaw(Tokens[nameIdx - 1].SOffset,
                                         Tokens[nameIdx - 1].SLen), 'operator') then
      r := nameIdx - 1;
    if (r >= 1) and (Tokens[r - 1].Kind = tkClass) then r := r - 1;
  end;
  DelphiMethImplHdrStart := r;
end;

{ Forwards for the three helpers below. All three are DEFINED later in this file
  and CALLED here, by ScanDelphiMethodImplsForNestedSpecs. pxx's own self-host
  resolves that either way; the FPC seed build does not, and fails with
  `Identifier not found`. See bug-a-fpc-seed-drift-emitasmx64-forward -- `make
  compiler/pascal26` is green in exactly this situation, so gate.sh quick is what
  catches it. Keep these ABOVE the first caller, not merely somewhere in the file. }
function GenericMethodBodyEnd(startTokIdx: Integer): Integer; forward;
function TokHeaderSemi(at: Integer): Integer; forward;
procedure AppendTokenRangeToTemplateArena(fromIdx, toIdx: Integer;
                                         var ts, tc: Integer); forward;
procedure ScanRangeForNestedSpecs(ts, tc: Integer; const specName: AnsiString); forward;
function IsDelphiGenMethImplHdr(soff: Integer): Boolean; forward;
function DelphiGenMethImplHdrOfTemplate(soff, ti: Integer): Boolean; forward;
{ DEFINED further down, USED by EmitLateNestedSpecDecls above it. pxx's own
  self-host resolves that either way; the FPC seed build does not -- the seed
  canary in gate.sh quick is what catches it, and it caught this one.
  See bug-a-fpc-seed-drift-emitasmx64-forward. }
procedure CollectHoistCandidates(ti: Integer; const specName: AnsiString); forward;

procedure ScanDelphiMethodImplsForNestedSpecs(ti: Integer; const specName: AnsiString);
var dScan, dHdr, dBase, ts, tc: Integer;
begin
  if GenMethImplCount = 0 then Exit;
  for dScan := 0 to TokCount - 1 do
    if (Tokens[dScan].Kind = tkIdent) and (dScan + 1 < TokCount) and
       (Tokens[dScan + 1].Kind = tkDot) and (dScan >= 1) and
       CaseEqual(GetTokenStrFromRaw(Tokens[dScan].SOffset, Tokens[dScan].SLen),
                 Templates[ti].Name) and
       DelphiGenMethImplHdrOfTemplate(Tokens[dScan].SOffset, ti) then
    begin
      { the captured range starts at `procedure`/`function`, one earlier for a
        `class` method -- the same two shapes BufferGenericMethod is called with,
        and -1 when this name is a QUALIFIER rather than a header's class name.
        See DelphiMethImplHdrStart: this arm used to assume dScan - 1 was the
        keyword and captured from the dot of `TQueue.TEnumerator.Create`. }
      dHdr := DelphiMethImplHdrStart(dScan);
      if dHdr >= 0 then
      begin
        dBase := TemplateTokenCount;
        AppendTokenRangeToTemplateArena(dHdr, GenericMethodBodyEnd(dHdr), ts, tc);
        ScanRangeForNestedSpecs(ts, tc, specName);
        TemplateTokenCount := dBase;   { scratch only: NOT a buffered method }
      end;
    end;
end;

function TemplateHasBufferedMethods(ti: Integer): Boolean;
var gm: Integer;
begin
  TemplateHasBufferedMethods := False;
  for gm := 0 to GenericMethodCount - 1 do
    if GenericMethods[gm].TemplateIdx = ti then
    begin
      TemplateHasBufferedMethods := True;
      Exit;
    end;
end;

{ Buffer this template's method IMPLEMENTATIONS before the parser has reached
  them, so a specialization can materialise its bodies where the specialization
  itself is VISIBLE.

  WHY THIS IS NEEDED AT ALL, and it is one situation. Normally a template's
  methods are buffered when the parser walks over them, and the before/after
  split in BufferGenericMethod keeps each (method, specialization) pair
  materialised exactly once. That split assumes the specializing unit is parsed
  either wholly before or wholly after the template's bodies. Under a CIRCULAR
  implementation-`uses` it is neither: unit A's implementation says `uses B` on
  a line ABOVE its own template bodies, so B is parsed NESTED INSIDE A, B
  specializes A's template, and A's method bodies do not exist yet. Nothing is
  buffered, so nothing is pended, and the body is instead streamed much later --
  when A's parse resumes and finally reaches the template body -- into A, where
  B's specialization NAME is not visible. `expected 'begin' before '.'`, against
  a file whose text is fine, because the spliced tokens carry the template's
  source offsets.

  Only ONE side of the cycle needs to specialize; the ticket's "each specializes
  the other's" is the shape it was found in, not the boundary.

  ATTRIBUTION is by the name the CURRENT scope resolves, which is the same rule
  FindSpecialization and FindUClass use ("last visible row wins"): the header's
  class name must match this template's name.

  THAT IS NOT SUFFICIENT, AND THE PARAGRAPH HERE NAMED THE WRONG RISK UNTIL
  2026-09-09. It hedged about "two templates of one name in two unrelated
  units", which is remote. The case that actually bites is NEAR: **two templates
  of one name in ONE unit, differing only in ARITY**, which is legal and which
  rtl-generics uses four times over --

      TGStringComparer<T, THashFactory> = class ...
      TGStringComparer<T> = class(TGStringComparer<T, TDelphiQuadrupleHashFactory>)

  -- so the two-parameter body is streamed for a one-parameter specialization
  under a substitution binding only `T`. FOUR sites take the last name match,
  and THIS ROUTINE IS ONE OF THEM -- the loop below matches on
  Templates[ti].Name and nothing else:

      EmitLateNestedSpecDecls              pasparser_generic.inc
      ScanDelphiMethodImplsForNestedSpecs  pasparser_generic.inc
      ParseSubroutine's `X.M` branch       pasparser_proc.inc
      BufferTemplateMethodsAhead           HERE

  The convention is inherited rather than introduced, and the fix is one ticket
  for all four, because the header's arity is recoverable --
  DelphiRewriteGenericUses deletes the group and can record it.
  Found by frankS. This list said THREE until 2026-09-09 and named the wrong
  three -- it counted this routine and omitted
  ScanDelphiMethodImplsForNestedSpecs, which sits fifty lines above it in this
  same file. With all four made arity-aware
  (via a DelphiGenMethImplHdrOfTemplate that answers True when no arity was
  recorded, so objfpc is untouched) the ticket's 30-line repro compiles again,
  so the "half the fix breaks a compiling unit" warning is about a THREE-site
  patch specifically, not about arity work in general.
  bug-p-a-generic-method-implementation-is-attributed-by-name-not-arity

  THE COPY THIS FUNCTION TAKES IS A SNAPSHOT, AND THAT IS A SECOND DEFECT ON
  THE SAME TICKET. `DelphiRewriteGenericUses` runs to a fixed point PER
  TEMPLATE, so "the stream has been rewritten" is only ever true of the
  templates declared SO FAR. Buffering ahead exists precisely to get in front
  of the parser, which is the same thing as getting in front of later
  declarations -- so any copy taken here is correct about the rewrite state at
  its moment and silently stale about every template declared after it.
  Measured by frankS in generics.defaults: the body at :3247 is copied while
  the parser sits at line 994, `TGOrdinalStringComparer` is not declared until
  line 1002, and its `specialize` marker is then injected into the MAIN stream
  at :3250 with nothing revisiting the arena copy. NestedSpecGroup needs that
  marker, returns gEnd=-1, the group is never collapsed, and the surviving `<`
  reaches the expression parser as less-than.
  DO NOT AIM AT THE EXPRESSION PARSER. It is behaving correctly on the tokens
  it is handed; the ticket said "a group in expression position is never
  collapsed" for a day and that was the symptom.

  The alternative attribution -- matching on parameter SHAPE -- stays refused
  for the reason ScanDelphiMethodImplsForNestedSpecs gives: `T` is the commonest
  parameter name there is. Arity is a different question from shape and is the
  one to ask.

  AND THE ORIGINAL PARAGRAPH WAS WORSE THAN SILENCE, WHICH IS THE PART TO CARRY
  AWAY. A missing caveat leaves a reader to find the question themselves. A
  caveat naming the WRONG risk reads as CONSIDERED, so the next reader takes the
  question as asked and answered and moves on -- it buys the same silence a
  stale hazard block buys, and buys it without ever having been true. It
  succeeds at stopping the reader, and a reader who stops generates nothing that
  could reveal it was wrong. When you hedge, name the population you actually
  checked; a hedge about a remote case is not evidence that the near one was
  looked for. (CLAUDE.md, "hedge the premise, not just the inference" and "the
  most expensive stale row is a hazard block".)
  bug-p-a-specialized-method-body-splices-into-an-illegal-place-under-circular-uses }
{ The SECOND half of ParseSubroutine's `X.M` predicate, which the lookahead
  below did not have. Name and arity say the header COULD be this template's;
  they cannot say it is not the same-named ORDINARY class's own impl, because
  the two are spelled identically by construction -- in objfpc always, and in
  mode Delphi as soon as DelphiRewriteGenericUses has deleted the `<T>` group.

  Ask which class DECLARES the method, exactly as pasparser_proc.inc does, and
  for the same reason its comment gives: with `TSvc` and `TSvc<T>` both declaring
  `Sel`, matching on the spelling silently hands the ordinary class's body to
  the template.

  A header the rewrite RECORDED skips the test: the source did write `<T>`, so
  it was never ambiguous, and asking would give the template's body away instead.
  That asymmetry is the parser's too (`wasDelphiGenHdr`).

  WHY THE LOOKAHEAD NEEDED ITS OWN COPY. The parser reaches this header later
  and decides correctly -- but by then the row is already in the arena and the
  pend has streamed it, so the correct decision changes nothing. A predicate
  that lives on one side of a lookahead/parse pair fails by AGREEING with the
  other side about every header except the one that matters.
  bug-p-a-generic-methods-out-of-line-header-binds-to-a-same-named-non-generic-class }
function TemplateOwnsMethodImplHdr(scan, ti: Integer): Boolean;
var nonGenCi: Integer; src: AnsiString;
begin
  TemplateOwnsMethodImplHdr := True;
  if IsDelphiGenMethImplHdr(Tokens[scan].SOffset) then Exit;
  if scan + 2 >= TokCount then Exit;
  nonGenCi := FindUClass(Templates[ti].Name);
  if nonGenCi < 0 then Exit;
  if UClsUnitIdx[nonGenCi] <> TemplateUnitIdx[ti] then
  begin
    { a class of another unit: the bodies in that unit's source are its own,
      operators included, and the ones beside the template are the template's.
      bug-p-a-generic-class-named-as-a-used-units-class-is-refused }
    src := '';
    if TemplateSrcKey[ti] >= 0 then src := KeyStrs[TemplateSrcKey[ti]];
    TemplateOwnsMethodImplHdr := CaseEqual(src, PasSrcOfTok(scan));
    Exit;
  end;
  if Tokens[scan + 2].Kind <> tkIdent then Exit;
  if FindUMeth(nonGenCi, GetTokenStrFromRaw(Tokens[scan + 2].SOffset,
                                            Tokens[scan + 2].SLen)) >= 0 then
    TemplateOwnsMethodImplHdr := False;
end;

procedure BufferTemplateMethodsAhead(ti: Integer);
var scan, hdr, fin, ts, tc, gm: Integer; dup: Boolean;
begin
  scan := 1;
  while scan < TokCount - 1 do
  begin
    { NAME AND ARITY -- see DelphiGenMethImplHdrOfTemplate. Buffering by name
      alone attached a two-parameter template's bodies to the one-parameter
      template of the same name, and the pend then streamed them under a
      substitution leaving the second parameter unbound.
      bug-p-a-generic-method-implementation-is-attributed-by-name-not-arity

      ...and NAME AND ARITY ARE NOT ENOUGH -- see TemplateOwnsMethodImplHdr just
      above, which is the half ParseSubroutine has and this scan did not. }
    if (Tokens[scan].Kind = tkIdent) and (Tokens[scan + 1].Kind = tkDot) and
       CaseEqual(GetTokenStrFromRaw(Tokens[scan].SOffset, Tokens[scan].SLen),
                 Templates[ti].Name) and
       DelphiGenMethImplHdrOfTemplate(Tokens[scan].SOffset, ti) and
       TemplateOwnsMethodImplHdr(scan, ti) then
    begin
      { the same two header shapes BufferGenericMethod is called with, plus the
        constructor/destructor spelling, which are identifiers in this dialect.
        ONE body, shared with ScanDelphiMethodImplsForNestedSpecs, which had a
        second copy of this shape that was missing the test entirely. }
      hdr := DelphiMethImplHdrStart(scan);
      if hdr >= 0 then
      begin
        dup := False;
        for gm := 0 to GenericMethodCount - 1 do
          if (GenericMethods[gm].TemplateIdx = ti) and
             (GenericMethodSrcOff[gm] = TokSrcOff[hdr]) then dup := True;
        if not dup then
        begin
          fin := GenericMethodBodyEnd(hdr);
          AppendTokenRangeToTemplateArena(hdr, fin, ts, tc);
          if GenericMethodCount >= MAX_GENERIC_METHODS then
            Error('too many generic methods');
          GenericMethods[GenericMethodCount].TemplateIdx := ti;
          GenericMethods[GenericMethodCount].TokStart := ts;
          GenericMethods[GenericMethodCount].TokCount := tc;
          GenericMethodSrcOff[GenericMethodCount] := TokSrcOff[hdr];
          GenericMethodAhead[GenericMethodCount] := True;   { snapshot; see defs.inc }
          Inc(GenericMethodCount);
        end;
      end;
    end;
    Inc(scan);
  end;
end;

{ End of a top-level type section: emit alias declarations for nested
  specializations that could not be seen when the class was specialized.

  WHY THIS TIME AND NOT EARLIER. In mode Delphi the rewrite emits a template's
  alias right behind THAT template's own declaration, so ParseSpecialization can
  run before a template mentioned in its method bodies has even been declared --
  and until that template is declared, `TDeriv<T>` in the body has not been
  rewritten to `specialize TDeriv<T>`, so there is nothing for any scan to match
  (the trace shows a bare `nested=0`). By the end of the section every template
  in it is declared and the rewrite has swept the bodies, so the same scan now
  finds them.

  WHY EMITTING HERE IS ENOUGH. The alias only has to be REGISTERED before the
  method is streamed, not before the class is specialized: `NestedSpecKnown`
  consults registered specializations, and the method impls sit after this
  section, so a declaration inserted at TokPos is parsed first. Verified
  directly before this was written -- adding a plain `TDeriv<UnicodeString>`
  instantiation by hand ahead of the method impl makes the failing program
  compile and match FPC.
  bug-p-a-generic-specialized-before-its-declaration-is-unresolvable }
procedure EmitLateNestedSpecDecls;
var si, ti, k, kk, m, a, nIns: Integer; ready: Boolean;
begin
  if (GenMethImplCount = 0) or (SpecializationCount = 0) then Exit;
  NSpecCount := 0;
  BeginPrereqs;
  for si := 0 to SpecializationCount - 1 do
  begin
    { SpecTemplateIdx, not a name match -- the identity this row was built from.
      SpecTemplateDeclUnit's header already says why ("a name is not an identity
      ... which is the bug SpecTemplateIdx exists to fix"); this site kept the old
      lookup, and with an arity overload it scanned the wrong template's bodies.
      bug-p-a-generic-method-implementation-is-attributed-by-name-not-arity }
    ti := SpecTemplateIdx[si];
    if (ti < 0) or (ti >= TemplateCount) then Continue;
    { An instance made in another unit is that unit's to finish, or the
      template's: a third unit need not see the argument types.
      bug-p-an-unrelated-unit-finishes-another-units-generic-instance }
    if PasSourceNow and (SpecUnitIdx[si] <> CurrentUnitIdx) and (TemplateUnitIdx[ti] <> CurrentUnitIdx) then Continue;
    SpecializeTemplateName := Templates[ti].Name;
    SetSpecSubs(ti, si);
    { BOTH HALVES. SetSpecSubs and CollectHoistCandidates are two pieces of ONE
      per-specialization state, and until 2026-09-09 only ParseSpecialization
      set both -- the other three sites set the substitution and left the hoist
      table holding whichever specialization ran last. See the note above
      CollectHoistCandidates.
      bug-p-a-hoisted-nested-type-name-leaks-between-two-specializations-of-one-template }
    CollectHoistCandidates(ti, Specializations[si].Name);
    ScanDelphiMethodImplsForNestedSpecs(ti, Specializations[si].Name);
  end;
  if NSpecCount > 0 then
  begin
    for kk := 0 to NSpecCount - 1 do
    begin
      { An instance another one takes as its argument comes first:
        TPair$A$B before TEnumerator$TPair$A$B. The first row left goes if
        nothing is ready. An emitted row has the template name ''.
        bug-p-a-late-nested-instance-is-declared-before-its-argument }
      k := -1;
      for si := 0 to NSpecCount - 1 do
        if (NSpecTmpl[si] <> '') and (k < 0) then
        begin
          ready := True;
          for m := 0 to NSpecCount - 1 do
            if (m <> si) and (NSpecTmpl[m] <> '') then
              for a := 0 to NSpecNArg[si] - 1 do
                if CaseEqual(GetTokenStrFromRaw(NSpecArg[si * MAX_TEMPLATE_PARAMS + a].SOffset,
                                                NSpecArg[si * MAX_TEMPLATE_PARAMS + a].SLen), NSpecName[m]) then ready := False;
          if ready then k := si;
        end;
      si := 0;
      while k < 0 do
      begin
        if NSpecTmpl[si] <> '' then k := si;
        Inc(si);
      end;
      DbgMintTrace('late', NSpecName[k], NSpecTmpl[k], k * MAX_TEMPLATE_PARAMS, NSpecNArg[k]);
      EmitSpecDecl(NSpecName[k], NSpecTmpl[k], k * MAX_TEMPLATE_PARAMS, NSpecNArg[k]);
      { spliced but not parsed -- see LateSpecEmitted in defs.inc }
      if LateSpecEmittedCount < MAX_SPECIALIZATIONS then
      begin
        LateSpecEmitted[LateSpecEmittedCount] := NSpecName[k];
        Inc(LateSpecEmittedCount);
      end;
      NSpecTmpl[k] := '';
    end;
    { THE one site that needs the leading `type` -- the reason is on FlushPrereqs. }
    FlushPrereqs(TokPos, True, nIns);
  end;
  NSpecCount := 0;
end;

{ Forwards: both are DEFINED beside BufferGenericMethod, further down this file,
  and USED by ParseSpecialization above it. pxx's own self-host resolves that
  either way; the FPC seed build does not, and fails with `Identifier not found`.
  See bug-a-fpc-seed-drift-emitasmx64-forward -- `make compiler/pascal26` is
  green in exactly this situation, so gate.sh quick is what catches it. }

{ Was this class-name token offset recorded by DelphiRewriteGenericUses as a
  method-impl header it stripped a `<T>` from? See GenMethImplSOff in defs.inc. }
function IsDelphiGenMethImplHdr(soff: Integer): Boolean;
var i: Integer;
begin
  IsDelphiGenMethImplHdr := False;
  for i := 0 to GenMethImplCount - 1 do
    if GenMethImplSOff[i] = soff then
    begin
      IsDelphiGenMethImplHdr := True;
      Exit;
    end;
end;

{ ...and is it THIS template's, not merely one of this NAME's? Two templates may
  share a name and differ in arity in one unit -- legal, and rtl-generics does it
  four times over. True when the header's stripped `<...>` had exactly this
  template's parameter count.

  A header with no recorded arity answers True deliberately: that is objfpc
  source, which spells the header `TFoo.M` with nothing to strip, and it must
  keep resolving exactly as before.
  bug-p-a-generic-method-implementation-is-attributed-by-name-not-arity }
function DelphiGenMethImplHdrOfTemplate(soff, ti: Integer): Boolean;
var i: Integer;
begin
  DelphiGenMethImplHdrOfTemplate := True;
  for i := 0 to GenMethImplCount - 1 do
    if GenMethImplSOff[i] = soff then
    begin
      DelphiGenMethImplHdrOfTemplate := (GenMethImplNArgs[i] < 0) or
                                        (GenMethImplNArgs[i] = TemplateNParams[ti]);
      Exit;
    end;
end;

{ The arena index of the `;` that ends the declaration whose RHS starts at d,
  stepping over any nested record/class/case body. -1 when it never closes.
  Flat, not nested inside CollectHoistCandidates: nested routines appear nowhere
  else in this file. }
function HoistDeclEndAt(d, limit: Integer): Integer;
var q, dep: Integer;
begin
  q := d; dep := 0;
  while q < limit do
  begin
    if (TemplateTokens[q].Kind = tkRecord) or (TemplateTokens[q].Kind = tkCase) or
       (TemplateTokens[q].Kind = tkClass) or
       ((q > d) and RawOpensObject(TemplateTokens[q], TemplateTokens[q-1].Kind)) then
      Inc(dep)
    else if TemplateTokens[q].Kind = tkEnd then
    begin
      Dec(dep);
      if dep < 0 then Break;
    end
    else if (TemplateTokens[q].Kind = tkSemicolon) and (dep <= 0) then
    begin
      HoistDeclEndAt := q;
      Exit;
    end;
    Inc(q);
  end;
  HoistDeclEndAt := -1;
end;

{ Find the nested TYPE declarations of one template's class body and record each
  one's name and RHS extent, under a given top-level PREFIX. Nothing is hoisted
  here -- this only builds the candidate set; HoistUsed decides.

  APPENDS. The prefix is a parameter and the reset is the caller's, because the
  candidate set spans a class AND ITS ANCESTORS and each rung carries its own
  name. See CollectHoistCandidates below. }
procedure ScanTemplateBodyForHoists(ti: Integer; const specName: AnsiString);
var ts, tc, j, depth, k, pdepth: Integer;
    inTypeSec, isModifier: Boolean;
    nm: AnsiString;

begin
  ts := Templates[ti].TokStart;
  tc := Templates[ti].TokCount;
  depth := 0;
  inTypeSec := False;
  j := ts;
  while j < ts + tc do
  begin
    if TemplateTokens[j].Kind = tkEnd then
    begin
      Dec(depth);
      if depth <= 0 then Break;
      inTypeSec := False;
    end
    else if (TemplateTokens[j].Kind = tkRecord) or (TemplateTokens[j].Kind = tkCase) or
            ((j > ts) and RawOpensObject(TemplateTokens[j], TemplateTokens[j-1].Kind)) then
      Inc(depth)
    else if TemplateTokens[j].Kind = tkClass then
    begin
      { `class function` / `class var` / `class of` etc. is a MODIFIER and opens
        no body -- the same distinction CollectNestedTypeNames documents. }
      isModifier := (j + 1 < ts + tc) and
                    ((TemplateTokens[j + 1].Kind = tkFunction) or
                     (TemplateTokens[j + 1].Kind = tkProcedure) or
                     (TemplateTokens[j + 1].Kind = tkVar) or
                     (TemplateTokens[j + 1].Kind = tkConst) or
                     (TemplateTokens[j + 1].Kind = tkOf) or
                     ((TemplateTokens[j + 1].Kind = tkIdent) and
                      (CaseEqual(GetTokenStrFromRaw(TemplateTokens[j + 1].SOffset,
                                                    TemplateTokens[j + 1].SLen), 'operator') or
                       CaseEqual(GetTokenStrFromRaw(TemplateTokens[j + 1].SOffset,
                                                    TemplateTokens[j + 1].SLen), 'constructor') or
                       CaseEqual(GetTokenStrFromRaw(TemplateTokens[j + 1].SOffset,
                                                    TemplateTokens[j + 1].SLen), 'destructor'))));
      if not isModifier then
      begin
        { a BODILESS class opens nothing -- see the same case in
          CollectNestedTypeNames, and the bug it cost:
          bug-p-a-bodiless-class-with-a-parent-swallows-the-rest-of-the-type-section }
        k := j + 1;
        while (k < ts + tc) and (TemplateTokens[k].Kind = tkIdent) and
              (CaseEqual(GetTokenStrFromRaw(TemplateTokens[k].SOffset,
                                            TemplateTokens[k].SLen), 'abstract') or
               CaseEqual(GetTokenStrFromRaw(TemplateTokens[k].SOffset,
                                            TemplateTokens[k].SLen), 'sealed')) do Inc(k);
        if (k < ts + tc) and (TemplateTokens[k].Kind = tkLParen) then
        begin
          pdepth := 0;
          while k < ts + tc do
          begin
            if TemplateTokens[k].Kind = tkLParen then Inc(pdepth)
            else if TemplateTokens[k].Kind = tkRParen then
            begin
              Dec(pdepth);
              if pdepth <= 0 then begin Inc(k); Break; end;
            end;
            Inc(k);
          end;
        end;
        if (k >= ts + tc) or (TemplateTokens[k].Kind <> tkSemicolon) then
          Inc(depth);
      end;
    end
    else if TemplateTokens[j].Kind = tkType then
      inTypeSec := (depth = 1)
    else if (TemplateTokens[j].Kind = tkVar) or (TemplateTokens[j].Kind = tkConst) or
            (TemplateTokens[j].Kind = tkProcedure) or (TemplateTokens[j].Kind = tkFunction) or
            (TemplateTokens[j].Kind = tkProperty) then
      inTypeSec := False
    else if inTypeSec and (depth = 1) and (TemplateTokens[j].Kind = tkIdent) and
            (j + 2 < ts + tc) and (TemplateTokens[j + 1].Kind = tkEq) then
    begin
      k := HoistDeclEndAt(j + 2, ts + tc);
      if (k > j + 2) and (HoistCount < MAX_HOISTED_NESTED) then
      begin
        nm := GetTokenStrFromRaw(TemplateTokens[j].SOffset, TemplateTokens[j].SLen);
        HoistName[HoistCount]  := nm;
        HoistFull[HoistCount]  := specName + '$' + nm;
        { an enumeration is one type for all specializations made in one scope:
          the bodies name its members, and those are names of the whole scope }
        if TemplateTokens[j + 2].Kind = tkLParen then
          HoistFull[HoistCount] := Templates[ti].Name + '$' + nm + '$' + AIntToStr(CurrentUnitIdx + 1) +
                                   '$' + AIntToStr(ParsingClassBodyCi + 1) + '$' + AIntToStr(CurProc + 1);
        HoistStart[HoistCount] := j + 2;
        HoistEnd[HoistCount]   := k - 1;
        HoistUsed[HoistCount]  := False;
        Inc(HoistCount);
        j := k;
      end;
    end;
    Inc(j);
  end;
end;

{ The ANCESTOR of one template, when that ancestor is a template specialized on
  exactly this template's own parameters in order -- `TListWithPointers<T> =
  class(TEnumerable<T>)`. Returns its index and its name, or -1.

  DELIBERATELY NARROW, and the narrowness is the whole safety argument. The
  substitution in force (SpecSub*) is this template's, and it carries over to
  the ancestor UNCHANGED only when the ancestor's argument list is this
  template's parameter list verbatim. `class(TEnumerable<Integer>)` or a
  reordering binds the ancestor's parameters to something else, and hoisting its
  members under the wrong substitution is a silent wrong type rather than a
  refusal. So: same names, same order, same count, or nothing. }
function TemplateSelfParamAncestor(ti: Integer; var aName: AnsiString): Integer;
var ts, tc, j, k, np: Integer;
begin
  TemplateSelfParamAncestor := -1;
  aName := '';
  ts := Templates[ti].TokStart;
  tc := Templates[ti].TokCount;
  np := TemplateNParams[ti];
  if (tc < 6) or (np <= 0) then Exit;
  if TemplateTokens[ts].Kind <> tkClass then Exit;
  { `class abstract(TEnumerator<PT>)` -- the hint words sit BETWEEN the keyword
    and the parenthesis, and rtl-generics writes nearly every one of these
    classes that way. Testing ts+1 for tkLParen refused the whole corpus while
    passing every hand-written reduction, because nobody writes `abstract` in a
    fifteen-line repro. Same two words DGenClassOpensBody skips, same reason. }
  j := ts + 1;
  while (j < ts + tc) and (TemplateTokens[j].Kind = tkIdent) and
        (CaseEqual(GetTokenStrFromRaw(TemplateTokens[j].SOffset,
                                      TemplateTokens[j].SLen), 'abstract') or
         CaseEqual(GetTokenStrFromRaw(TemplateTokens[j].SOffset,
                                      TemplateTokens[j].SLen), 'sealed')) do Inc(j);
  if (j >= ts + tc) or (TemplateTokens[j].Kind <> tkLParen) then Exit;
  Inc(j);
  { `specialize` is present in objfpc source and is INSERTED by the Delphi
    rewrite, so both spellings arrive here and neither is the interesting part. }
  if (TemplateTokens[j].Kind = tkIdent) and
     CaseEqual(GetTokenStrFromRaw(TemplateTokens[j].SOffset,
                                  TemplateTokens[j].SLen), 'specialize') then Inc(j);
  if (j + 2 >= ts + tc) or (TemplateTokens[j].Kind <> tkIdent) then Exit;
  aName := GetTokenStrFromRaw(TemplateTokens[j].SOffset, TemplateTokens[j].SLen);
  Inc(j);
  if TemplateTokens[j].Kind <> tkLt then Exit;
  Inc(j);
  for k := 0 to np - 1 do
  begin
    if j >= ts + tc then begin aName := ''; Exit; end;
    if TemplateTokens[j].Kind <> tkIdent then begin aName := ''; Exit; end;
    if not CaseEqual(GetTokenStrFromRaw(TemplateTokens[j].SOffset,
                                        TemplateTokens[j].SLen),
                     TemplateParamNames[ti * MAX_TEMPLATE_PARAMS + k]) then
      begin aName := ''; Exit; end;
    Inc(j);
    if k < np - 1 then
    begin
      if (j >= ts + tc) or (TemplateTokens[j].Kind <> tkComma) then
        begin aName := ''; Exit; end;
      Inc(j);
    end;
  end;
  if (j >= ts + tc) or (TemplateTokens[j].Kind <> tkGt) then begin aName := ''; Exit; end;
  TemplateSelfParamAncestor := FindNameableTemplate(aName, np);
  { ...and the ancestor's OWN parameter names must be the same names, not just
    the same COUNT. `TEnumerable<TItem> = class type PT = ^TItem` inherited by
    `TWithPointers<T> = class(TEnumerable<T>)` passes every test above -- the
    argument list is `T` and it is this template's parameter list verbatim --
    and its body still says `TItem`, which is not in SpecSubNames. The hoisted
    RHS would come out `^TItem` and declare a type out of a name that does not
    exist at unit scope. Refuse instead: the substitution carries over only when
    both ends spell the parameters the same way. }
  for k := 0 to np - 1 do
    if (TemplateSelfParamAncestor >= 0) and
       (not CaseEqual(TemplateParamNames[TemplateSelfParamAncestor * MAX_TEMPLATE_PARAMS + k],
                      TemplateParamNames[ti * MAX_TEMPLATE_PARAMS + k])) then
      TemplateSelfParamAncestor := -1;
  if TemplateSelfParamAncestor < 0 then aName := '';
end;

{ The candidate set for one specialization: this template's own nested types,
  and then those of every ANCESTOR it passes its parameters straight through to.

  THE ANCESTOR RUNGS ARE NOT OPTIONAL AND THEIR ABSENCE WAS THE rtl-generics
  WALL. `TCustomListWithPointers<T> = class(TEnumerable<T>)` names TEnumerable's
  `PT = ^T` as a generic argument; NestedSpecArg asks SpecSubNames (PT is not a
  parameter) and HoistedNameFor (PT is not in THIS body), misses both, and the
  bare spelling `PT` survives into the minted alias and then into the template
  body that materialises at unit scope -- `unknown type: PT`, which is
  generics.collections.pas:119/120 and the last wall on the Collections driver.
  bug-p-a-class-nested-type-as-a-specialization-argument-resolves-at-unit-scope

  THE HOISTED NAME IS STABLE ACROSS RUNGS, which is what makes this terminate.
  The ancestor's member is lifted to `<ancestor>$<the same argument values>$<nm>`
  -- exactly the name a specialization of the ancestor ITSELF would mint -- so
  HoistEmitted, which is keyed on the name, recognises it. A scheme whose name
  grew per rung would defeat that guard and re-emit forever; that is the shape
  an earlier attempt at this hung on.

  The walk is bounded by the template count, so a malformed or cyclic chain
  stops rather than spinning. }
procedure CollectHoistCandidates(ti: Integer; const specName: AnsiString);
var cur, ai, hops, k: Integer;
    aName, aSpec: AnsiString;
begin
  HoistCount := 0;
  ScanTemplateBodyForHoists(ti, specName);
  cur := ti;
  hops := 0;
  while hops <= TemplateCount do
  begin
    ai := TemplateSelfParamAncestor(cur, aName);
    if ai < 0 then Exit;
    if ai = cur then Exit;
    aSpec := aName;
    for k := 0 to SpecSubCount - 1 do aSpec := aSpec + '$' + SpecSubValues[k];
    ScanTemplateBodyForHoists(ai, aSpec);
    cur := ai;
    Inc(hops);
  end;
end;


{ Record every `specialize NAME<args>` in one template-arena range as a nested
  prerequisite, skipping this declaration itself and anything already known or
  already queued. One body, three callers (the class body, each buffered method,
  and each not-yet-buffered mode-Delphi method impl) -- a second copy per source
  is how the method-body arm came to be missing in the first place. }
procedure ScanRangeForNestedSpecs(ts, tc: Integer; const specName: AnsiString);
var i, j, k, na, gEnd: Integer; aliasNm, nsDbg: AnsiString; dup: Boolean;
begin
  SelfSpecName := specName;
  i := 0;
  while i < tc do
  begin
    gEnd := NestedSpecGroup(ts, i, tc);
    if gEnd >= 0 then
    begin
      ScanRangeForNestedSpecs(ts + i + 3, gEnd - i - 3, specName);   { its arguments' own, first }
      aliasNm := NestedSpecAlias(ts, i, gEnd);
      if (not CaseEqual(aliasNm, specName)) and (not NestedSpecKnown(aliasNm)) then
      begin
        dup := False;
        for k := 0 to NSpecCount - 1 do
          if CaseEqual(NSpecName[k], aliasNm) then dup := True;
        if not dup then
        begin
          if NSpecCount >= MAX_NESTED_SPECS - 1 then
            Error('too many nested generic specializations (MAX_NESTED_SPECS)');
          NSpecName[NSpecCount] := aliasNm;
          NSpecTmpl[NSpecCount] := GetTokenStrFromRaw(TemplateTokens[ts + i + 1].SOffset,
                                                     TemplateTokens[ts + i + 1].SLen);
          na := 0;
          j := i + 3;
          while j < gEnd do
          begin
            if TemplateTokens[ts + j].Kind <> tkComma then
            begin
              NestedSpecArg(ts, j, gEnd, NSpecArg[NSpecCount * MAX_TEMPLATE_PARAMS + na]);
              Inc(na);
            end;
            Inc(j);
          end;
          NSpecNArg[NSpecCount] := na;
          { PROBE (p.nspec): the SUBSTITUTION SET in force at the moment a
            prerequisite is registered, printed beside the alias it minted. An
            argument that comes out as a template PARAMETER name means the name
            was not in SpecSubNames here -- and this line says which names were.
            bug-p-the-rtl-generics-corpus-stops-on-tkey-in-a-tlist-body }
          nsDbg := PxxDbgArg('p.nspec');
          if (nsDbg = '*') or ((nsDbg <> '') and (Pos(nsDbg, aliasNm) > 0)) then
          begin
            write('PXXDBG p.nspec reg alias=', aliasNm,
                  ' under=', specName, ' tmplName=', SpecializeTemplateName,
                  ' nsub=', SpecSubCount, ' subs=');
            for k := 0 to SpecSubCount - 1 do
              write(SpecSubNames[k], '->', SpecSubValues[k], ' ');
            { WHICH RANGE the group was found in -- the caller passes ts/tc and
              nothing else identifies it, so print the range and its first
              tokens. A range whose head is a different template's declaration
              is the defect. }
            write(' ts=', ts, ' tc=', tc, ' head=');
            for k := 0 to 7 do
              if k < tc then
                write(GetTokenStrFromRaw(TemplateTokens[ts + k].SOffset,
                                         TemplateTokens[ts + k].SLen), ' ');
            write(' at=');
            for k := -2 to 4 do
              if (i + k >= 0) and (i + k < tc) then
                write(GetTokenStrFromRaw(TemplateTokens[ts + i + k].SOffset,
                                         TemplateTokens[ts + i + k].SLen), ' ');
            writeln;
          end;
          Inc(NSpecCount);
        end;
      end;
      i := gEnd + 1;
    end
    else
      Inc(i);
  end;
end;

{ WHICH DECLARATION a concrete generic argument's NAME denotes from here, as a
  number that changes when the same spelling denotes a different type.

  Asked by the already-declared shortcut in ParseSpecialization, which compared
  SPELLINGS and so read two routines' own `TRec` as one type. The bare name one
  line above the specialization already resolves correctly -- routine-local
  declarations are scoped in all five name tables since 0221a024a -- so the
  answer was available and simply not asked for.

  TWO TABLES, NOT FIVE, AND THAT IS THE MEASURED REACH. A routine-local `type`
  section writes a record or class into the UCls registry and everything else
  into the alias table, and those are the two a `type TRec = ...` inside a
  routine can produce. `EnumType*` and `ArrType*` carry NO OWNER COLUMN at all
  (see ClassDeclaresTypeNamed's header for the same four-table split from the
  other side), so a routine-local enum or array type is not scoped anywhere yet
  and two of them still share one identity here -- the status quo, not a
  regression, and it cannot be fixed in this function alone.

  0 = "the spelling IS the identity": a builtin spelled as a keyword
  (`Integer`, `string`), or a name nothing has declared yet. Both scopes then
  agree, which is what keeps a re-emitted prerequisite declaration a no-op --
  see the already-declared shortcut. The two tables are given DISJOINT ranges
  rather than both counting from 0, because a UCls index and an alias index are
  different facts that would otherwise compare equal. }
function SpecArgIdentity(const nm: AnsiString): Integer;
var k: Integer;
begin
  k := FindUClass(nm);
  if k >= 0 then begin SpecArgIdentity := 1 + k; Exit; end;
  k := FindTypeAlias(nm);
  if k >= 0 then begin SpecArgIdentity := -(1 + k); Exit; end;
  SpecArgIdentity := 0;
end;

{ A type nested in a class, given as a generic argument, under one name for the
  whole program, `TOwner$TItem`: the helpers a specialization needs are named by
  their arguments, and two classes may each have a TItem.
  bug-p-a-second-specialization-with-a-nested-list-type-mixes-two-records }
function NestedArgAlias(const nm: AnsiString): AnsiString;
var ci, c, i: Integer; full: AnsiString;
begin
  Result := nm;
  if not PasSourceNow then Exit;
  ci := NestedTypeInScope(nm);
  if ci < 0 then Exit;
  full := LastDotName(nm);
  c := UClsEnclosingCi[ci];
  if c < 0 then                           { declared `TNode = class;` so far }
    for i := 0 to NestedTypeCount - 1 do
      if NestedTypeCi[i] = ci then c := NestedTypeOwner[i];
  if c < 0 then Exit;
  while c >= 0 do
  begin
    full := LastDotName(GetTokenStrFromRaw(UClsNOff[c], UClsNLen[c])) + '$' + full;
    c := UClsEnclosingCi[c];
  end;
  Result := full;
  for i := 0 to UClsAliasCount - 1 do
    if (UClsAliasCi[i] = ci) and CaseEqual(GetTokenStrFromRaw(UClsAliasNOff[i], UClsAliasNLen[i]), full) then Exit;
  RegisterUClassAlias(TokCharsAppend(full), Length(full), ci);
  UClsAliasUnitIdx[UClsAliasCount - 1] := UClsUnitIdx[ci];
  UClsAliasOwnerCi[UClsAliasCount - 1] := -1;
  UClsAliasOwnerProc[UClsAliasCount - 1] := UClsOwnerProc[ci];
end;

function SpecNeedsSelfForward(ti: Integer; const specName: AnsiString): Boolean;
{ Does a prerequisite of this specialization take the class itself as an
  argument? Then `X = class;` goes ahead of it. }
var k, a: Integer;
begin
  SpecNeedsSelfForward := False;
  a := Templates[ti].TokStart;
  if (TemplateTokens[a].Kind <> tkClass) and
     not CaseEqual(GetTokenStrFromRaw(TemplateTokens[a].SOffset, TemplateTokens[a].SLen), 'interface') then Exit;
  if FindUClass(specName) >= 0 then Exit;
  for k := 0 to NSpecCount - 1 do
    for a := 0 to NSpecNArg[k] - 1 do
      if (NSpecArg[k * MAX_TEMPLATE_PARAMS + a].Kind = tkIdent) and
         CaseEqual(GetTokenStrFromRaw(NSpecArg[k * MAX_TEMPLATE_PARAMS + a].SOffset,
                                      NSpecArg[k * MAX_TEMPLATE_PARAMS + a].SLen), specName) then
        SpecNeedsSelfForward := True;
end;

function ParseSpecialization(const specName: AnsiString): Boolean;
var
  templateName, aliasNm: AnsiString;
  cNames: array[0..MAX_TEMPLATE_PARAMS-1] of AnsiString;
  cKinds: array[0..MAX_TEMPLATE_PARAMS-1] of TTokenKind;
  nc, ti, i, j, k, na, ts, tc, gEnd, si, dfIdx, nIns: Integer;
  gmScan: Integer;   { -1 = the class body, >= 0 = a buffered method body }
  eqSi, eqCi: Integer;   { an equivalent specialization already declared under another name }
  nDeclEdges: Integer;   { NSpec entries below this came from the CLASS BODY }
  dup: Boolean;
  qPath: AnsiString;     { non-empty while the current argument is a dotted name }
  emitted: Boolean;      { written by EmitSpecDecl, not by the user }
  hoistPending: Boolean; { some nested type of this template must be lifted out }
begin
  Result := False;
  emitted := CurTok.IVal = SPEC_DECL_EMITTED;
  Next; { consume 'specialize' }
  if CurTok.Kind <> tkIdent then Error('expected generic template name');
  templateName := CurTok.SVal; Next;

  Expect(tkLt, '<');
  nc := 0;
  NSpecCount := 0;
  QNeedCount := 0;
  repeat
    if not IsConcreteTypeArgKind(CurTok.Kind) then
      Error('expected concrete type name');
    if nc >= MAX_TEMPLATE_PARAMS then Error('too many specialization arguments (MAX_TEMPLATE_PARAMS)');
    { A QUALIFIED argument -- `specialize TEnum<TOuter.TPair>` -- is consumed
      whole here and replaced by the single minted identifier of an ordinary
      alias, so every mechanism below this loop keeps seeing one token per
      argument. See the QualArgAliasName block above for why it is normalised
      here rather than taught to the six places that read an argument. }
    qPath := '';
    if (CurTok.Kind = tkIdent) and (TokPos < TokCount) and
       (Tokens[TokPos].Kind = tkDot) then
    begin
      qPath := GetTokenStr(TokPos - 1);
      while (TokPos < TokCount) and (Tokens[TokPos].Kind = tkDot) do
      begin
        Next;   { the '.' }
        Next;   { the name after it }
        if CurTok.Kind <> tkIdent then
          Error('expected a type name after "." in a generic argument');
        qPath := qPath + '.' + GetTokenStr(TokPos - 1);
      end;
    end;
    if qPath <> '' then
    begin
      cNames[nc] := QualArgAliasName(qPath);
      cKinds[nc] := tkIdent;
      NSpecArg[(MAX_NESTED_SPECS - 1) * MAX_TEMPLATE_PARAMS + nc].Kind := tkIdent;
      NSpecArg[(MAX_NESTED_SPECS - 1) * MAX_TEMPLATE_PARAMS + nc].IVal := 0;
      NSpecArg[(MAX_NESTED_SPECS - 1) * MAX_TEMPLATE_PARAMS + nc].Line := Tokens[TokPos - 1].Line;
      NSpecArg[(MAX_NESTED_SPECS - 1) * MAX_TEMPLATE_PARAMS + nc].SOffset := TokCharsAppend(cNames[nc]);
      NSpecArg[(MAX_NESTED_SPECS - 1) * MAX_TEMPLATE_PARAMS + nc].SLen := Length(cNames[nc]);
      NoteQualArgNeed(cNames[nc], qPath);
    end
    else
    begin
      { GetTokenStr, not SVal: a builtin type spelled as a KEYWORD token carries an
        EMPTY SVal (see IsMethodNameTok's note), so every keyword-spelled argument
        recorded the same empty name — which is what the duplicate-specialization
        check below compares, so `TA = specialize TBox<Integer>` and a later
        `TA = specialize TBox<Double>` read as the same declaration. }
      if CurTok.SVal <> '' then cNames[nc] := CurTok.SVal
      else cNames[nc] := GetTokenStr(TokPos - 1);
      cKinds[nc] := CurTok.Kind;
      { keep the raw token too — a deferral re-emits this declaration verbatim }
      NSpecArg[(MAX_NESTED_SPECS - 1) * MAX_TEMPLATE_PARAMS + nc] := Tokens[TokPos - 1];
      if CurTok.Kind = tkIdent then
      begin
        qPath := NestedArgAlias(cNames[nc]);
        if qPath <> cNames[nc] then
        begin
          cNames[nc] := qPath;
          NSpecArg[(MAX_NESTED_SPECS - 1) * MAX_TEMPLATE_PARAMS + nc].SOffset := TokCharsAppend(qPath);
          NSpecArg[(MAX_NESTED_SPECS - 1) * MAX_TEMPLATE_PARAMS + nc].SLen := Length(qPath);
        end;
      end;
    end;
    Inc(nc);
    Next;
  until not Eat(tkComma);
  Expect(tkGt, '>');
  { Leave CurTok on the trailing ';' (do NOT Eat) so SpecializeStream inserts
    the class-body tokens right after it; the final Next then lands CurTok on
    the inserted 'class', and the caller falls through to the class-binding
    branch (which names the concrete class from the saved tnOff/tnLen). }

  { Arity-overloaded template names are legal (`TD`, `TD<K>`, `TD<K,V>` — see
    test_generic_name_overload.pas), so the ARGUMENT COUNT is part of the
    lookup. Order alone used to be enough because a concrete use's alias
    declaration is inserted right behind its own template, and so is parsed
    before the next arity is even captured; a nested prerequisite is emitted
    much further down the stream, where every arity is visible at once. }
  ti := FindNameableTemplate(templateName, nc);
  { A declaration this compiler wrote names a template that ANOTHER template
    uses, whose unit the code here need not know: `uses Generics.Collections`
    alone, with TList<T> built on Generics.Defaults' IComparer<T>.
    bug-p-a-generic-built-on-another-units-generic-needs-that-unit-too }
  if (ti < 0) and emitted then
    for k := 0 to TemplateCount - 1 do
      if CaseEqual(Templates[k].Name, templateName) and (TemplateNParams[k] = nc) then ti := k;
  if ti < 0 then Error('generic template ' + templateName + ' not found');
  if nc <> TemplateNParams[ti] then
    Error('specialize ' + templateName + ': wrong number of type arguments');

  { Every constraint the template declared, against the arguments it actually
    got. Here because this is the one point both spellings reach: mode-delphi
    `TFoo<TBar>` is rewritten into a `specialize` alias by
    DelphiRewriteGenericUses and arrives back through this function. }
  for i := 0 to nc - 1 do
    CheckTemplateConstraint(ti, i, cNames[i], cKinds[i], False);

  { The substitution set is established HERE, before anything is registered,
    because the prerequisite scan below decides whether this declaration gets
    registered at all this time round. }
  SpecSubCount := nc;
  for i := 0 to nc - 1 do
  begin
    SpecSubNames[i]  := TemplateParamNames[ti * MAX_TEMPLATE_PARAMS + i];
    SpecSubValues[i] := cNames[i];
    SpecSubKinds[i]  := cKinds[i];
  end;

  { NestedSpecGroup asks which template is being read. An earlier one left here
    took `TL = specialize TList<TItem>` for a reference of TList to itself.
    bug-p-a-second-specialization-with-a-nested-list-type-mixes-two-records }
  SpecializeTemplateName := Templates[ti].Name;

  { The template's OWN nested type declarations, as hoist CANDIDATES only --
    nothing is hoisted unless a generic argument in the body names one, which
    NestedSpecArg decides while the prerequisite scan runs below. A template with
    nested types and no such use is untouched. See the hoisting note. }
  CollectHoistCandidates(ti, specName);

  { Nested generic prerequisites: every `specialize NAME<args>` in the body,
    with args mapped through the substitution, that is not a type yet.

    Swept over the class body AND every buffered METHOD body of this template
    (gmScan = -1 is the class body, >= 0 each GenericMethods[] entry). Method
    bodies are buffered separately by BufferGenericMethod, so scanning only
    Templates[ti] missed any nested specialization that appears solely inside a
    method -- no prerequisite was registered, no alias declaration emitted,
    SpecializeStream's collapse found NestedSpecKnown false, and the literal
    word `specialize` survived into the stream: `undefined variable
    (specialize)`. That is rtl-generics' dominant comparer idiom, which lives in
    a class constructor body and nowhere else.
    bug-p-a-generic-class-method-call-is-undefined-inside-another-generics-body }
  { THE CLASS BODY FIRST, AND SEPARATELY -- the order is the classification.

    A `specialize X<..>` in the class body is a DECLARATION-TIME dependency:
    `TDel<T> = class(specialize TEq<T>)` cannot be declared before its parent
    exists. One in a METHOD BODY is a MATERIALISATION-TIME reference: it has to
    exist by the time that method is streamed, which is after this class is
    declared. Treating the second as the first manufactures a cycle out of a
    program that has none -- bug-p-mutually-referencing-generics-are-rejected-as-circular.

    The distinction needs no new state: the scans already run class body first,
    so the boundary is an index. Everything below nDeclEdges is
    declaration-time; everything at or above it is materialisation-time. }
  ScanRangeForNestedSpecs(Templates[ti].TokStart, Templates[ti].TokCount, specName);
  nDeclEdges := NSpecCount;

  for gmScan := 0 to GenericMethodCount - 1 do
  begin
    if GenericMethods[gmScan].TemplateIdx <> ti then Continue;
    ScanRangeForNestedSpecs(GenericMethods[gmScan].TokStart,
                            GenericMethods[gmScan].TokCount, specName);
  end;   { gmScan }

  { MODE DELPHI: the same sweep over this template's method impls that the
    parser HAS NOT REACHED YET.

    The rewrite emits its alias declaration right behind the template
    declaration, so ParseSpecialization runs while GenericMethodCount is still 0
    -- the method bodies exist as TOKENS (LexAll fills Tokens[] completely before
    parsing starts) but are not buffered, so the loop above has nothing to scan
    and reported nested=0 where objfpc reported nested=1. The literal word
    `specialize` then survived into the stream: `undefined variable (specialize)`.

    BOUNDED BY RECORDED FACT, WHICH IS THE WHOLE DIFFICULTY. The tempting
    version of this sweep -- walk raw Tokens[] for `specialize X<...>` whose
    arguments match this template's parameter names -- OVER-APPROXIMATES, because
    `T` and `U` are the commonest parameter names there are, so a nested
    specialization inside a DIFFERENT template's method matches just as well and
    would be registered under THIS substitution. That is a silently wrong
    specialization, strictly worse than the honest error it replaces. So the
    ranges come from GenMethImplSOff -- the class-name token offsets the Delphi
    rewrite RECORDED when it deleted a `<T>` from a method-impl header -- and a
    range is scanned only when that offset is a recorded header of THIS template.
    Attribution is by construction, never by argument shape.

    The copy is SCRATCH: TemplateTokenCount is restored, so no GenericMethods
    entry is created. That matters -- BufferGenericMethod maintains "each
    (method, specialization) pair is materialised exactly once" by a
    before/after split, and buffering here would make the parser's own later
    call the second buffering of the same body and emit it twice. }
  ScanDelphiMethodImplsForNestedSpecs(ti, specName);

  { A prerequisite queued by one deferral may already have been satisfied by
    another: rtl-generics reaches TCustomComparer$string through BOTH
    TGStringComparer and TOrdinalComparer, and each deferral emits its own copy
    of the alias declaration. The second copy is an exact re-statement of the
    first -- same template, same arguments, and the name is minted from exactly
    those -- so it is a no-op, not a redeclaration. Consume it and let the
    type-section loop go round again. A name that collides with a DIFFERENT
    template or different arguments still falls through to the ordinary
    duplicate-class diagnosis. }
  { ...and the same template, BY INDEX. `TemplateName` is a name, and a name is
    not an identity: a program declaring its own `TBox<T>` while importing a unit
    that declares one mints `TBox$Integer` for both, from two DIFFERENT templates
    that happen to share a spelling. Compared by name this read as an exact
    re-statement, the program's own declaration was consumed as a no-op, and
    `b.Local` answered `no such member` against the IMPORT's record while FPC
    printed 42.
    bug-p-a-generic-declaration-does-not-shadow-an-imported-one-of-the-same-name }
  si := FindSpecialization(specName);
  if (si >= 0) and (SpecTemplateIdx[si] = ti) and
     (SpecNParams[si] = nc) then
  begin
    { ...and by what each argument NAME actually DENOTES here, not only by how it
      is spelled. `TRec` in one routine and `TRec` in another are two types, and
      comparing the spellings alone consumed the second declaration as an exact
      re-statement of the first: the inner `TBoxRec` became the outer one, so
      `ib.f.s` answered `no such member` against a record that has p, q, r.
      A genuine re-statement -- the copy a deferral emits behind its own
      prerequisites -- is parsed in the SAME scope, so every argument resolves to
      the same declaration and it stays the no-op it has to be. The names are
      still compared: SpecArgIdentity answers 0 for a keyword-spelled builtin,
      where the spelling is the only identity there is.
      bug-p-a-specializations-concrete-argument-is-keyed-by-its-spelling-so-two-scopes-types-collide }
    dup := True;
    for i := 0 to nc - 1 do
      if (not CaseEqual(SpecConcreteNames[si * MAX_TEMPLATE_PARAMS + i], cNames[i])) or
         (SpecConcreteIds[si * MAX_TEMPLATE_PARAMS + i] <> SpecArgIdentity(cNames[i])) then
        dup := False;
    if dup then
    begin
      if DebugTrace then writeln('SPEC ', specName, ' = ', templateName, ' (already declared)');
      NSpecCount := 0;
      QNeedCount := 0;
      Next;
      Result := True;
      Exit;
    end;
  end;

  { AN EQUIVALENT SPECIALIZATION UNDER ANOTHER NAME IS THE SAME TYPE, AND MUST
    BE THE SAME CLASS.

    `TIntBox = specialize TBox<Integer>` and `TIntBox2 = specialize TBox<Integer>`
    are ONE type in Pascal. Minting a second class for the second alias made them
    two, so `a1 is TIntBox2` answered FALSE where fpc 3.2.2 answers TRUE -- while
    `a2 := a1` was accepted by BOTH compilers, which is the combination that hides
    it: the assignment agrees and only the identity test disagrees.
    bug-p-a-nested-specialization-is-named-by-its-alias-so-one-name-serves-every-outer-specialization

    Registered as a UCLASS ALIAS and NOT as a second Specializations[] row, and
    the difference is not bookkeeping: BufferGenericMethod walks that table and
    streams each buffered method body once per matching row, so a duplicate row
    would emit `TIntBox2.Foo` beside `TIntBox.Foo` -- which is the
    `duplicate definition ...; the later body wins` warning this is fixing.
    The alias table is where a plain `TOptionList = TList;` already lands, and
    FindUClass resolves through it, so var decls, X.Create, casts and is/as all
    reach the one class.

    THE EQUALITY IS THE ONE THIS FILE NOW USES EVERYWHERE: same template BY
    INDEX (a name is not an identity -- two files may each declare a `TBox<T>`),
    same arity, same argument spellings AND same SpecArgIdentity, so two scopes'
    own `TRec` are still two specializations. And it is asked only of rows this
    scope can actually SEE, by the same two predicates FindSpecialization
    applies: a row in a unit's implementation, or in another routine, is not an
    answer here. }
  eqSi := -1;
  for k := 0 to SpecializationCount - 1 do
    if (SpecTemplateIdx[k] = ti) and (SpecNParams[k] = nc) and
       (not CaseEqual(Specializations[k].Name, specName)) and
       DeclVisibleSect(SpecUnitIdx[k], SpecDeclImpl[k], IMPLTAB_SPEC, k) and
       ScopeReachesProc(SpecOwnerProc[k]) then
    begin
      dup := True;
      for i := 0 to nc - 1 do
        if (SpecConcreteIds[k * MAX_TEMPLATE_PARAMS + i] <> SpecArgIdentity(cNames[i])) or
           ((SpecConcreteIds[k * MAX_TEMPLATE_PARAMS + i] <= 0) and   { a class is its row, whatever its names }
            not CaseEqual(SpecConcreteNames[k * MAX_TEMPLATE_PARAMS + i], cNames[i])) then
          dup := False;
      if dup then eqSi := k;
    end;
  if eqSi >= 0 then
  begin
    { a type of a class is found in that class: another may have its own XX }
    eqCi := -1;
    if SpecEnclCi[eqSi] >= 0 then eqCi := FindNestedType(SpecEnclCi[eqSi], Specializations[eqSi].Name);
    if eqCi < 0 then eqCi := FindUClass(Specializations[eqSi].Name);
    { `>= 0` and not an assert: a row whose class is not declared here is one
      whose declaration was deferred or lives where this scope cannot reach it,
      and minting normally is the right answer for both. }
    if eqCi >= 0 then
    begin
      if DebugTrace then
        writeln('SPEC ', specName, ' = ', templateName, ' (alias of ',
                Specializations[eqSi].Name, ')');
      RegisterUClassAlias(TokCharsAppend(specName), Length(specName), eqCi);
      NSpecCount := 0;
      QNeedCount := 0;
      Next;
      Result := True;
      Exit;
    end;
  end;

  if DebugTrace then
  begin
    writeln('SPEC ', specName, ' = ', templateName, ' nested=', NSpecCount);
    for k := 0 to NSpecCount - 1 do
      writeln('  needs ', NSpecName[k], ' from ', NSpecTmpl[k]);
  end;

  { MATERIALISATION-TIME ONLY: emit the prerequisites and DO NOT defer.

    Deferring would re-emit this declaration behind them, and on the re-parse the
    method-body reference is still undeclared -- it now sits AFTER this
    declaration in the stream -- so the scan finds it again, defers again, and
    the round counter eventually calls it a cycle. That is the false circularity:
    two specializations each waiting for the other to be declared first, when
    only one of them actually needs to be.

    So register THIS specialization now (fall through) and put the prerequisite
    declarations at TokPos, where they are parsed straight after it and well
    before FlushPendingClassSpecializations streams any method that needs them.
    A genuine cycle is unaffected: both its edges are declaration-time, so
    nDeclEdges > 0 on at least one side and the deferral path below still runs.
    test/test_generic_cycle_fail.pas is the control and must keep failing. }
  { "still to emit", NOT "used" -- see HoistEmitted. On the re-parse behind its
    own hoists this is False, which is what ends the deferral. }
  HoistMarkNamed;
  hoistPending := False;
  for k := 0 to HoistCount - 1 do
    if HoistUsed[k] and not HoistAlreadyEmitted(HoistFull[k]) then hoistPending := True;

  if (NSpecCount > 0) and (nDeclEdges = 0) and (QNeedCount = 0) and (not hoistPending) then
  begin
    BeginPrereqs;
    for k := 0 to NSpecCount - 1 do
    begin
      DbgMintTrace('immediate', NSpecName[k], NSpecTmpl[k], k * MAX_TEMPLATE_PARAMS, NSpecNArg[k]);
      EmitSpecDecl(NSpecName[k], NSpecTmpl[k], k * MAX_TEMPLATE_PARAMS, NSpecNArg[k]);
    end;
    FlushPrereqs(TokPos, False, nIns);
    NSpecCount := 0;
  end;

  { A pending qualified-argument alias forces the DEFERRAL path and cannot use
    the fast one above. The fast path leaves this declaration registered and puts
    the prerequisites AFTER it, which is right for a materialisation-time nested
    spec and wrong here: the alias is a DECLARATION-time dependency -- the
    argument is substituted into the class body that gets streamed immediately,
    so the alias has to be a type before this declaration is parsed at all, not
    after. Deferring re-emits the declaration behind the alias, and the re-parse
    sees the minted identifier and takes the ordinary single-token path. }
  if PrereqsPending(hoistPending) then
  begin
    { Defer. CurTok is this declaration's trailing ';', so TokPos is exactly
      where the type-section loop reads next: put the prerequisites there,
      followed by a fresh copy of this declaration. Nothing has been registered,
      so the retry is a clean re-parse. }
    dfIdx := -1;
    for k := 0 to SpecDeferCount - 1 do
      if CaseEqual(SpecDeferName[k], specName) then dfIdx := k;
    if dfIdx < 0 then
    begin
      if SpecDeferCount >= MAX_SPECIALIZATIONS then Error('too many deferred specializations');
      dfIdx := SpecDeferCount;
      SpecDeferName[dfIdx] := specName;
      SpecDeferRound[dfIdx] := 0;
      Inc(SpecDeferCount);
    end;
    Inc(SpecDeferRound[dfIdx]);
    { A deferral is only progress while the unmet prerequisite set shrinks, and
      it cannot legitimately take more rounds than there are specializations in
      the whole program. More than that means a CYCLE -- two specializations
      requiring each other -- which used to spin forever, inserting a fresh copy
      of both declarations into the token stream every round with no diagnostic
      and no end. Name both sides: the cycle is what the author has to break. }
    if SpecDeferRound[dfIdx] > MAX_SPECIALIZATIONS then
      if NSpecCount > 0 then
        Error('circular generic specialization: ' + specName + ' requires ' +
              NSpecName[0] + ', which requires ' + specName + ' back')
      else
        Error('circular generic specialization: ' + specName);
    BeginPrereqs;
    { QUEUE ORDER IS THE ORDERING RULE -- see BeginPrereqs.
      HOISTED nested types first of all -- the nested prerequisite emitted below
      names one as its argument, and the re-emitted declaration's own class body
      aliases to it. }
    if hoistPending then EmitHoistedDecls(specName, 0);
    { qualified-argument aliases next: a nested prerequisite emitted below may
      name one of them as its own argument. }
    for k := 0 to QNeedCount - 1 do
      EmitQualAliasDecl(QNeedName[k], QNeedPath[k]);
    QNeedCount := 0;
    if SpecNeedsSelfForward(ti, specName) then
    begin
      QualPush(tkIdent, specName, Tokens[TokPos - 1].Line);
      QualPush(tkEq, '', Tokens[TokPos - 1].Line);
      PrereqPushRaw(TemplateTokens[Templates[ti].TokStart]);
      QualPush(tkSemicolon, '', Tokens[TokPos - 1].Line);
    end;
    for k := 0 to NSpecCount - 1 do
    begin
      DbgMintTrace('deferred', NSpecName[k], NSpecTmpl[k], k * MAX_TEMPLATE_PARAMS, NSpecNArg[k]);
      EmitSpecDecl(NSpecName[k], NSpecTmpl[k], k * MAX_TEMPLATE_PARAMS, NSpecNArg[k]);
    end;
    if hoistPending then EmitHoistedDecls(specName, 1);
    EmitSpecDecl(specName, templateName, (MAX_NESTED_SPECS - 1) * MAX_TEMPLATE_PARAMS, nc);
    FlushPrereqs(TokPos, False, nIns);
    NSpecCount := 0;
    Next;
    Result := True;
    Exit;
  end;

  if SpecializationCount >= MAX_SPECIALIZATIONS then Error('too many specializations');
  Specializations[SpecializationCount].Name := specName;
  Specializations[SpecializationCount].TemplateName := templateName;
  for i := 0 to nc - 1 do
  begin
    SpecConcreteKinds[SpecializationCount * MAX_TEMPLATE_PARAMS + i] := cKinds[i];
    SpecConcreteNames[SpecializationCount * MAX_TEMPLATE_PARAMS + i] := cNames[i];
    SpecConcreteIds[SpecializationCount * MAX_TEMPLATE_PARAMS + i] := SpecArgIdentity(cNames[i]);
  end;
  SpecNParams[SpecializationCount] := nc;
  SpecUnitIdx[SpecializationCount] := CurrentUnitIdx;
  SpecOwnerProc[SpecializationCount] := CurProc;
  SpecDeclImpl[SpecializationCount] := DeclInImplNow;
  SpecTemplateIdx[SpecializationCount] := ti;
  SpecMethodsDone[SpecializationCount] := False;
  SpecEnclCi[SpecializationCount] := ParsingClassBodyCi;
  Inc(SpecializationCount);

  { The template's method bodies may not have been walked yet -- see
    BufferTemplateMethodsAhead, which is only ever reached under a circular
    implementation-`uses`. Buffering them HERE is what lets the pend below fire,
    so the bodies are streamed at this specialization site, where this
    specialization's name is visible, instead of inside the template's own unit
    where it is not.
    bug-p-a-specialized-method-body-splices-into-an-illegal-place-under-circular-uses }
  if not TemplateHasBufferedMethods(ti) then BufferTemplateMethodsAhead(ti);

  { Stream the concrete class body inline so the fall-through binds the alias
    name. Methods that were buffered BEFORE this specialization (template in a
    used unit) cannot be streamed here — a `procedure` token would close the
    type section and orphan any following specialization — so defer them to a
    pending queue that ParseTypeSection flushes once the section ends. Methods
    buffered AFTER this point are streamed by BufferGenericMethod, so each
    (method, specialization) pair is materialised exactly once. }
  if GenericMethodCount > 0 then
  begin
    if PendingSpecCount >= MAX_PENDING_SPECS then Error('too many pending specializations');
    PendingSpecTi[PendingSpecCount] := ti;
    PendingSpecIdx[PendingSpecCount] := SpecializationCount - 1;
    Inc(PendingSpecCount);
  end;

  SpecializeTemplateName := Templates[ti].Name;
  SetSpecSubs(ti, SpecializationCount - 1);
  { The collapse of a hoisted declaration's RHS applies to the CLASS BODY and
    nowhere else, so the gate is opened around this one call rather than left on.
    HoistStart/HoistEnd are absolute arena indices belonging to ONE template, and
    SpecializeToBuffer has other callers (generic functions, the pending-method
    flush) whose ranges are in the same arena — a stale candidate set could
    otherwise collide with an unrelated range at the same index. Method bodies
    need no collapse: they refer to the nested type by NAME, and the name is
    still declared in the class, now as an alias. }
  HoistActive := True;
  SpecializeStream(Templates[ti].TokStart, Templates[ti].TokCount, specName);
  HoistActive := False;
  Next;
end;

{ Materialise the methods of every class specialization buffered during the
  type section just parsed. Called once the section's token loop exits, so the
  streamed `procedure`/`function` bodies land after the whole `type` block and
  are parsed as ordinary top-level subroutines. Inserting at TokPos prepends
  before the section-terminating token, which was un-read by the caller. }
function UnitImplAnchor: Integer;
{ Where a method body must land when the specialization that needs it was
  written in a unit's INTERFACE: just inside the implementation section, past
  its `uses` clause if it has one. -1 when there is no implementation ahead.

  `implementation` is a plain tkIdent here, not a keyword token -- ParseUnit
  scans for it exactly this way (pasparser_proc.inc: `(CurTok.SVal =
  'implementation') or (CurTok.SVal = 'Implementation')`), and this must agree
  with that scan or the two disagree about where the section starts.

  Skipping a leading `uses` is not a detail: `implementation uses ugm;` is the
  ordinary spelling for an impl-private import, and a method body spliced in
  front of it produces a `uses` that is no longer the first thing in the
  section. }
var i, guard: Integer;
begin
  Result := -1;
  i := TokPos;
  while i < TokCount do
  begin
    if (Tokens[i].Kind = tkIdent) and
       CaseEqual(GetTokenStrFromRaw(Tokens[i].SOffset, Tokens[i].SLen), 'implementation') then
    begin
      Inc(i);   { past `implementation` }
      if (i < TokCount) and (Tokens[i].Kind = tkUses) then
      begin
        guard := 0;
        while (i < TokCount) and (Tokens[i].Kind <> tkSemicolon) and (guard < TokCount) do
        begin
          Inc(i);
          Inc(guard);
        end;
        if i < TokCount then Inc(i);   { past the `;` }
      end;
      Result := i;
      Exit;
    end;
    Inc(i);
  end;
end;

{ Re-capture a body that was buffered AHEAD of the parser, from the token stream
  as it stands NOW.

  BufferGenericMethod's own comment says the ahead copy "is identical by
  construction". It is not, and that is this rung's wall.
  DelphiRewriteGenericUses injects the objfpc `specialize` marker in front of a
  generic USE when the template naming it is DECLARED, and it runs to a fixed
  point PER TEMPLATE -- so the stream is only ever rewritten with respect to the
  templates seen so far. Buffering ahead exists precisely to get in front of the
  parser, which is the same thing as getting in front of later declarations.

  Measured 2026-09-09, generics.defaults.pas: the body of
  `TGStringComparer<T, THashFactory>.Ordinal` (:3247) is captured while the parse
  cursor is at line 994 -- `TStringComparer = class(TGStringComparer<string>)` --
  and `TGOrdinalStringComparer` is not declared until line 1002. Its sweep then
  injects the marker at :3250 into the MAIN stream, never into the copy. Without
  the marker NestedSpecGroup cannot see the group at all (gEnd = -1), so nothing
  collapses it to the alias that was duly minted, and the surviving `<` reaches
  the expression parser as less-than: `undefined variable (TGOrdinalStringComparer)`
  against a line whose text is fine.

  RE-CAPTURING AT FLUSH TIME AND NOT AT CAPTURE TIME is the whole point: the
  flush runs at the END of the type section, by which time every template the
  section declares has swept. The header is re-found by SOURCE OFFSET, which is
  the stable key -- token INDICES move under the rewrite's own inserts, which is
  why GenericMethodSrcOff exists.

  Idempotent: the flag is cleared, so a body is re-captured at most once, and the
  stale arena range is simply left behind (the arena is append-only and this is
  one range per ahead-buffered method).
  bug-p-a-generic-method-implementation-is-attributed-by-name-not-arity }
procedure RefreshAheadBufferedMethod(gm: Integer);
var k, hdr, ts, tc: Integer;
begin
  if not GenericMethodAhead[gm] then Exit;
  GenericMethodAhead[gm] := False;
  hdr := -1;
  for k := 0 to TokCount - 1 do
    if TokSrcOff[k] = GenericMethodSrcOff[gm] then
    begin
      hdr := k;
      Break;
    end;
  if hdr < 0 then Exit;   { the stream moved out from under the key: keep the snapshot }
  AppendTokenRangeToTemplateArena(hdr, GenericMethodBodyEnd(hdr), ts, tc);
  GenericMethods[gm].TokStart := ts;
  GenericMethods[gm].TokCount := tc;
end;

function QualifySpecBody(at, si: Integer): Integer;
{ The method body spliced at `at` belongs to specialization si. When that is a
  type of a class (`type TSpec = specialize TEn<T>;` in one), its header is
  `function TSpec.M` and names whichever class has a TSpec first: write
  `TOuter.TSpec.M`. The tokens added; fgl's lists all have such a type.
  bug-p-two-classes-with-a-nested-specialization-of-one-name-share-its-bodies }
var k, c, n, i: Integer; toks: array[0..31] of TRawToken; nm, part: AnsiString;
begin
  QualifySpecBody := 0;
  c := SpecEnclCi[si];
  if c < 0 then Exit;
  if FindNestedType(c, Specializations[si].Name) < 0 then Exit;
  k := at;
  while (k < at + 4) and not ((Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkDot)) do Inc(k);
  if k >= at + 4 then Exit;
  if not CaseEqual(GetTokenStr(k), Specializations[si].Name) then Exit;
  nm := GetTokenStrFromRaw(UClsNOff[c], UClsNLen[c]) + '.';
  part := '';
  n := 0;
  for i := 1 to Length(nm) do
    if nm[i] <> '.' then AppendChar(part, nm[i])
    else if n < 30 then
    begin
      toks[n] := Tokens[k]; toks[n].SOffset := NestStrOff(part); toks[n].SLen := Length(part);
      toks[n + 1] := Tokens[k + 1];
      n := n + 2;
      part := '';
    end;
  InsertTokens(k, toks, n);
  QualifySpecBody := n;
end;

procedure FlushPendingClassSpecializations;
var p, gm, ti, si, anchor: Integer;
begin
  { A specialization written in a unit's INTERFACE cannot have its method bodies
    materialised where it stands: an interface section holds signatures, and a
    `procedure TFoo$LongInt.M; begin ... end;` spliced into one is
    `unexpected token in a unit interface section` -- reported against the
    TEMPLATE's file, because the streamed tokens carry the template's source
    offsets, so the diagnostic names a file whose text is fine.

    Only the CROSS-UNIT case reaches here in an interface, and the reason is the
    `GenericMethodCount > 0` gate on the pend above. When the template is in
    THIS unit its method bodies are still unparsed while the interface is being
    read, so nothing is pended and BufferGenericMethod materialises them later,
    from the implementation, once it has both halves. When the template came
    from a USED unit its methods are already buffered, the pend fires, and this
    flush runs inside the interface. Same-unit worked and cross-unit did not for
    exactly that reason -- and a fields-only template worked cross-unit too,
    because with no methods there is nothing to splice.
    bug-p-a-cross-unit-specialization-streams-method-bodies-into-the-interface }
  anchor := -1;
  if InInterface then anchor := UnitImplAnchor;
  for p := 0 to PendingSpecCount - 1 do
  begin
    ti := PendingSpecTi[p];
    si := PendingSpecIdx[p];
    { PXXDBG=p.specsplice:* -- WHERE a specialized body is about to be spliced,
      and in whose token stream. The near-window cannot answer this: spliced
      tokens carry the TEMPLATE's source offsets, so a splice that lands in the
      wrong unit is reported against the template's file and reads as a defect
      in a file whose text is fine. Printing the splice site beside the unit
      the parse cursor is actually in is the only readout that separates them.
      bug-p-a-specialized-method-body-splices-into-an-illegal-place-under-circular-uses }
    if PxxDbgWants('p.specsplice', '*') then
      WriteLn('PXXDBG p.specsplice spec=', Specializations[si].Name,
              ' tmpl=', Templates[ti].Name,
              ' cursrc=', CurSrcBaseName,
              ' curunit=', CurrentUnitIdx,
              ' inintf=', Ord(InInterface),
              ' tokpos=', TokPos, ' anchor=', anchor, ' tokcount=', TokCount);
    SpecializeTemplateName := Templates[ti].Name;
    SetSpecSubs(ti, si);
    { ...and the hoist table with it -- see EmitLateNestedSpecDecls. The stream
      collapse below reads it through NestedSpecAlias, so a stale table makes a
      group's alias resolve to another specialization's hoisted name and the
      collapse silently declines.
      bug-p-a-hoisted-nested-type-name-leaks-between-two-specializations-of-one-template }
    CollectHoistCandidates(ti, Specializations[si].Name);
    for gm := 0 to GenericMethodCount - 1 do
      if GenericMethods[gm].TemplateIdx = ti then
      begin
        RefreshAheadBufferedMethod(gm);
        if anchor >= 0 then
          { Advance the anchor by what each splice inserted, so several bodies
            keep their order instead of each landing in front of the last. }
          anchor := anchor + SpecializeStreamAt(GenericMethods[gm].TokStart,
                      GenericMethods[gm].TokCount, Specializations[si].Name, anchor)
                    + QualifySpecBody(anchor, si)
        else
        begin
          SpecializeStream(GenericMethods[gm].TokStart, GenericMethods[gm].TokCount,
            Specializations[si].Name);
          QualifySpecBody(TokPos, si);
        end;
      end;
    { Materialised here, at the specialization site. BufferGenericMethod must
      not stream a second copy when the parser reaches the template body -- see
      SpecMethodsDone. }
    SpecMethodsDone[si] := True;
  end;
  PendingSpecCount := 0;
end;

{ One token past a generic method impl's terminating `end;`, given the token
  index its header starts at. Factored out of BufferGenericMethod because the
  mode-Delphi prerequisite scan needs the SAME range for a method the parser has
  not reached yet -- and a second, independently-written range finder is exactly
  the drift this file has been bitten by before. }
function GenericMethodBodyEnd(startTokIdx: Integer): Integer;
var depth, cur: Integer;
begin
  { behind the header, over nested routines: the first `begin` may be theirs
    bug-p-a-nested-routine-in-a-generic-method-cuts-the-method-short }
  cur := TokHeaderSemi(startTokIdx);
  if cur < 0 then cur := startTokIdx;
  cur := NestBodyBeginAt(cur);
  if cur >= TokCount then Error('expected begin in generic method');

  depth := 1;
  Inc(cur);
  while (cur < TokCount) and (depth > 0) do
  begin
    { `try` and `asm` each close with an `end`, so a counter that knows only
      begin/case runs out of depth one `end` EARLY and hands back a SHORT body.
      The routine's own closing `end` is then left in the token stream, the unit
      loop's silent tkEnd arm eats it, and the unit terminates in the wrong
      place -- reported at EOF, for a defect anywhere above it.

      Both arms are MEASURED against the pinned binary, separately: a generic
      method containing `try`, and one containing `asm`, each alone.

      This set is deliberately NOT identical to PreScanSkipRoutineBody's
      (pasparser_proc.inc:324), which also counts tkRecord. That one scans from
      the routine HEADER and so walks the local declaration part; this one skips
      to the first `begin` (see the loop above) and starts counting after it, and
      Pascal has no record inside a statement part. tkRecord here would be a
      token that can never fire -- measured: a generic method with a local
      `type R = record ... end` compiles correctly on the PRE-FIX binary.
      bug-p-a-generic-method-body-with-try-loses-its-closing-end }
    if Tokens[cur].Kind in [tkBegin, tkCase, tkTry, tkAsm] then
      Inc(depth)
    else if Tokens[cur].Kind = tkEnd then
      Dec(depth);
    Inc(cur);
  end;

  if (cur < TokCount) and (Tokens[cur].Kind = tkSemicolon) then
    Inc(cur);
  GenericMethodBodyEnd := cur;
end;

{ Copy Tokens[fromIdx .. toIdx-1] into the TemplateTokens arena, reporting the
  span. The arena is append-only, so a caller that does NOT want a permanent
  buffered method (the prerequisite scan) restores TemplateTokenCount afterwards
  and the copy is pure scratch. }
procedure AppendTokenRangeToTemplateArena(fromIdx, toIdx: Integer;
                                         var ts, tc: Integer);
var cur: Integer;
begin
  ts := TemplateTokenCount;
  tc := 0;
  for cur := fromIdx to toIdx - 1 do
  begin
    CaptureTemplateTokenFrom(cur);
    tc := tc + 1;
  end;
end;

function LastOperatorBodyEnd(startTokIdx, bodyEnd: Integer): Integer;
{ Where the instances of a generic record's operator go: behind the template's
  last operator, so that the operators of one instance stand together and
  DeclareClassOperatorsAhead finds all of them. bodyEnd for anything else. }
var i: Integer; q: AnsiString;
begin
  Result := bodyEnd;
  if (Tokens[startTokIdx].Kind <> tkClass) or
     not TokenCaseEqual(startTokIdx + 1, 'operator') then Exit;
  q := GetTokenStr(startTokIdx + 2);
  i := bodyEnd;
  while (i + 3 < TokCount) and (Tokens[i].Kind <> tkEOF) and
        not ((Tokens[i].Kind = tkEnd) and (Tokens[i + 1].Kind = tkDot)) do
  begin
    if (Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) and
       ((Tokens[i + 3].Kind = tkDot) or (Tokens[i + 3].Kind = tkLt)) and
       TokenCaseEqual(i + 1, 'operator') and TokenCaseEqual(i + 2, q) then
    begin
      i := GenericMethodBodyEnd(i);
      Result := i;
    end
    else
      Inc(i);
  end;
end;

procedure BufferGenericMethod(ti, startTokIdx: Integer);
var
  finalCur: Integer;
  si, mStart, mCount: Integer;
begin
  finalCur := GenericMethodBodyEnd(startTokIdx);

  { Already buffered? Only BufferTemplateMethodsAhead can have done it, and then
    this is the suspended parse of the template's own unit finally walking over
    a body that was read ahead on a nested unit's behalf. Re-appending would put
    a SECOND row for one body in the table, and the pending flush streams per
    row -- so every specialization declared after this point would get the body
    twice. Reuse the row instead; the arena copy is identical by construction.
    bug-p-a-specialized-method-body-splices-into-an-illegal-place-under-circular-uses }
  mStart := -1;
  mCount := 0;
  for si := 0 to GenericMethodCount - 1 do
    if (GenericMethods[si].TemplateIdx = ti) and
       (GenericMethodSrcOff[si] = TokSrcOff[startTokIdx]) then
    begin
      mStart := GenericMethods[si].TokStart;
      mCount := GenericMethods[si].TokCount;
    end;

  if mStart < 0 then
  begin
    AppendTokenRangeToTemplateArena(startTokIdx, finalCur, mStart, mCount);

    { Remember the buffered method so a later specialization (parsed after this
      method, e.g. template in a unit + `specialize` in the program) can still
      materialise it. See ParseSpecialization. }
    if GenericMethodCount >= MAX_GENERIC_METHODS then Error('too many generic methods');
    GenericMethods[GenericMethodCount].TemplateIdx := ti;
    GenericMethods[GenericMethodCount].TokStart := mStart;
    GenericMethods[GenericMethodCount].TokCount := mCount;
    GenericMethodSrcOff[GenericMethodCount] := TokSrcOff[startTokIdx];
    GenericMethodAhead[GenericMethodCount] := False;  { the parser is AT the body }
    Inc(GenericMethodCount);
  end;

  { Insert specializations AFTER the template method body, not at the dot
    position. Only specializations already registered are streamed here; ones
    declared later stream this method from ParseSpecialization, so each
    (method, specialization) pair is materialised exactly once. }
  TokPos := LastOperatorBodyEnd(startTokIdx, finalCur);
  for si := 0 to SpecializationCount - 1 do
  begin
    if PxxDbgWants('p.specsplice', '*') and
       CaseEqual(Specializations[si].TemplateName, Templates[ti].Name) then
      WriteLn('PXXDBG p.specsplice buffer spec=', Specializations[si].Name,
              ' tmpl=', Templates[ti].Name,
              ' specunit=', SpecUnitIdx[si], ' specimpl=', Ord(SpecDeclImpl[si]),
              ' sameTmpl=', Ord(SpecTemplateIdx[si] = ti),
              ' visible=', Ord(DeclVisibleSect(SpecUnitIdx[si], SpecDeclImpl[si],
                                               IMPLTAB_SPEC, si)),
              ' curunit=', CurrentUnitIdx, ' cursrc=', CurSrcBaseName, ' at=', finalCur);
    { SpecTemplateIdx, not the NAME -- the predicate the debug line above already
      prints as `sameTmpl`. A name match streamed a two-parameter template's body
      for a one-parameter specialization of the same name.
      bug-p-a-generic-method-implementation-is-attributed-by-name-not-arity }
    if (SpecTemplateIdx[si] = ti) and (not SpecMethodsDone[si]) then
    begin
      SpecializeTemplateName := Templates[ti].Name;
      SetSpecSubs(ti, si);
      { ...and the hoist table with it -- see EmitLateNestedSpecDecls. }
      CollectHoistCandidates(ti, Specializations[si].Name);
      SpecializeStream(mStart, mCount, Specializations[si].Name);
      QualifySpecBody(TokPos, si);
    end;
  end;

  { InsertTokens doesn't change TokPos; the parser reads on behind the body }
  TokPos := finalCur;
  Next;
end;

function FindGenericFunc(const name: AnsiString): Integer;
var i: Integer;
begin
  Result := -1;
  for i := 0 to GenericFuncCount - 1 do
    if CaseEqual(GenericFuncs[i].Name, name) then begin Result := i; Exit; end;
end;

function IsGenericTemplateName(const name: AnsiString): Boolean;
{ True when the name is a registered generic TEMPLATE (`TFoo<T>`), i.e. not a type on
  its own — it has no size and no zero value until it is specialized. A specialization
  is registered under its own concrete name, so this never fires for one. }
var i: Integer;
begin
  Result := FindNameableTemplate(name, -1) >= 0;
end;

{ Parses: generic function Max<T>(A, B: T): T; begin...end;
  Called when CurTok = tkIdent('generic') }

{ FPC lets a generic ROUTINE be specialized INLINE at the call site --
  `specialize MaxOf<Integer>(3, 9)` in an expression, `specialize Swp<Integer>(x, y)`
  as a statement -- as well as in the DECLARATION form ParseTopLevelSpecialize
  handles (`specialize MaxOf<Integer> as MaxIntF;`). Those are one
  specialization under two spellings, so this rewrites the inline spelling INTO
  the declaration one rather than growing a second specialization path:

    - every `specialize F<C>(` group still in the token stream collapses to the
      single identifier `F_C` — the very name the declaration form
      auto-generates when no `as` clause is given;
    - one declaration-form specialization is emitted per DISTINCT C, right here,
      immediately after F's template, which is exactly where a hand-written
      `specialize F<C> as F_C;` would have sat.

  Everything downstream then sees an ordinary call of an ordinary routine — no
  call site, overload rule or diagnostic has to learn about generics.

  The `(` in the pattern is load-bearing: it is what separates a CALL from the
  declaration form (`... > as Name;`), which must keep its own path, and from a
  bare `a < b` comparison that happens to sit beside the word.

  Called from ParseGenericFunc, so the scan sees the whole rest of the unit and
  a routine used before it is declared is refused as it always was.
  compat-pascal-inline-generic-specialization }
function SpecFuncAlreadyEmitted(const nm: AnsiString; nValParams: Integer): Boolean;
{ Is a routine called `nm` taking exactly `nValParams` parameters already
  registered AND VISIBLE FROM HERE? The guard on materialising a generic
  routine's specialization, and it has to answer both halves.

  THE ARITY HALF is why this is not plain FindProc, which answers about the NAME
  alone. That was right while one template owned a mangled name and is wrong now
  that siblings share one: `Add<T>(a, b: T)` and `Add<T>(a: T)` both mangle to
  `Add_LongInt`, and a name-only guard let the first template's body suppress
  the second's, leaving the one-argument call to fail against the two-argument
  signature.

  THE VISIBILITY HALF is why it is not a plain scan of Procs[] either, and the
  first cut was exactly that. A specialization emitted for an IN-UNIT use lands
  in that unit's implementation section, where the importing program cannot see
  it -- so the program's own use must emit its own copy, which is what FindProc
  answering -1 across that boundary had always arranged. A raw scan finds the
  invisible one, reports "already there", emits nothing, and the program is told
  `undefined variable (GB_Integer)` about a routine that exists.
  test_generic_body_end_counting caught it, and it is the arm of that test whose
  whole point is that the specializing use lives in the PROGRAM body.

  So: the same visibility gate FindProc applies, asked over the whole same-named
  SET rather than about its representative. }
var i: Integer;
begin
  SpecFuncAlreadyEmitted := False;
  for i := 0 to ProcCount - 1 do
    if CaseEqual(Procs[i].Name, nm) and (Procs[i].ParamCount = nValParams) and
       DeclVisibleBareRoutine(ProcUnitIdx[i], ProcDeclImpl[i], i, nm) then
    begin
      SpecFuncAlreadyEmitted := True;
      Exit;
    end;
end;

function PendFuncQueued(const nm: AnsiString; nValParams: Integer): Boolean;
{ Is a body for this mangled name and parameter count already WAITING to be
  parsed? SpecFuncAlreadyEmitted asks Procs[], which is the right question while
  bodies are spliced immediately and the wrong one once they are queued: nothing
  is registered until the flush, so two sweeps that both reach one use -- a local
  template's own sweep and SpecializeImportedGenericFuncUses' re-sweep of the
  same stream -- would each queue it and the second parse would be a duplicate
  routine. Asked on the PAIR for the same reason SpecFuncAlreadyEmitted is:
  siblings share a mangled name and are told apart by their arity. }
var i: Integer;
begin
  PendFuncQueued := False;
  for i := 0 to PendFuncCount - 1 do
    if CaseEqual(PendFuncName[i], nm) and (PendFuncNValPar[i] = nValParams) then
    begin
      PendFuncQueued := True;
      Exit;
    end;
end;

{ ===== A ROUTINE-LOCAL TYPE AS A GENERIC ROUTINE'S ARGUMENT =====

  `procedure P; type TT = record .. end; begin specialize F<TT>(t) end;`
  F's body for TT is materialised at unit level, where P's TT does not exist
  (`unknown type: TT`), and a second routine with a TT of its own would have
  shared the mangled name F_TT. The local declaration is lifted in front of P
  under a name of its own, the local name becomes an alias of it, and the
  argument is spelled with the lifted name:

    type P$1$TT = record .. end;
    procedure P; type TT = P$1$TT; begin specialize F<P$1$TT>(t) end;

  the remedy HoistClassNestedGenericArgs uses for a class's nested type. A
  local type the lifted one names is lifted with it. Left alone (and refused as
  before): a right-hand side that names a local constant.

  A lifted enumeration is a scoped one, so its names stay out of the unit; the
  routine gets them as constants: type E = P$1$E; const a = P$1$E.a;
  bug-p-a-local-enumeration-as-a-generic-argument-is-unknown
  bug-p-a-specializations-concrete-argument-is-keyed-by-its-spelling-so-two-scopes-types-collide }
const
  MAX_LTYPES = 128;
  MAX_LROUT = 32;
var
  LTypeSerial: Integer;

{ The next token index after the routine header at h (its `procedure` or
  `function`), past the directives; hasBody False for forward/external. }
function LTypeHeaderEnd(h: Integer; var hasBody: Boolean): Integer;
var q, par: Integer;
begin
  hasBody := True;
  q := h + 1; par := 0;
  while q < TokCount do
  begin
    if Tokens[q].Kind = tkLParen then Inc(par)
    else if Tokens[q].Kind = tkRParen then Dec(par)
    else if (Tokens[q].Kind = tkSemicolon) and (par <= 0) then Break;
    Inc(q);
  end;
  Inc(q);
  while (q + 1 < TokCount) and (Tokens[q].Kind = tkIdent) and
        not (DGenIdentIs(q, 'implementation') or DGenIdentIs(q, 'initialization') or
             DGenIdentIs(q, 'finalization') or DGenIdentIs(q, 'threadvar') or
             DGenIdentIs(q, 'resourcestring') or DGenIdentIs(q, 'generic') or
             DGenIdentIs(q, 'constructor') or DGenIdentIs(q, 'destructor') or
             DGenIdentIs(q, 'operator')) do
  begin
    if DGenIdentIs(q, 'forward') or DGenIdentIs(q, 'external') then hasBody := False;
    while (q < TokCount) and (Tokens[q].Kind <> tkSemicolon) do Inc(q);
    Inc(q);
  end;
  LTypeHeaderEnd := q;
end;

{ The argument at token u of a generic routine's use: the token to spell it
  with, u's own unless it names a type of a routine around it. Tokens may be
  inserted and removed; u follows them, and the result is False when nothing
  changed. }
function LiftRoutineLocalTypeArg(fromTok: Integer; var u: Integer): Boolean;
var
  tNm: array[0..MAX_LTYPES-1] of AnsiString;
  tR0, tR1, tLev: array[0..MAX_LTYPES-1] of Integer;   { the right-hand side; the routine level }
  tLift: array[0..MAX_LTYPES-1] of Boolean;
  tFull: array[0..MAX_LTYPES-1] of AnsiString;
  cNm: array[0..MAX_LTYPES-1] of AnsiString;           { local constants }
  cLev: array[0..MAX_LTYPES-1] of Integer;
  rHdr, rDep: array[0..MAX_LROUT-1] of Integer;        { open routines: header, begin depth }
  nT, nC, nR, i, k, q, m, want, r1, n, body, nAt, n0, par: Integer;
  enumAt: array of Integer;     { the open parens of lifted enumerations, in buf }
  sec: TTokenKind;
  hasBody, inIntf, more: Boolean;
  nm, src, rn: AnsiString;
  buf: array of TRawToken;
  one: array[0..0] of TRawToken;
  nmTok: array of TRawToken;

  procedure Put(kd: TTokenKind; const txt: AnsiString; ln: Integer);
  begin
    if n >= Length(buf) then SetLength(buf, n * 2 + 64);
    buf[n].Kind := kd; buf[n].IVal := 0; buf[n].Line := ln;
    buf[n].SOffset := 0; buf[n].SLen := 0;
    if txt <> '' then
    begin
      buf[n].SOffset := TokCharsAppend(txt);
      buf[n].SLen := Length(txt);
    end;
    Inc(n);
  end;

  { the innermost local type called as token t reads, or -1 }
  function LocalAt(t: Integer): Integer;
  var c: Integer;
  begin
    Result := -1;
    if (Tokens[t].Kind <> tkIdent) or (Tokens[t-1].Kind = tkDot) then Exit;
    for c := nT - 1 downto 0 do
      if DGenIdentIs(t, tNm[c]) then begin Result := c; Exit; end;
  end;

begin
  LiftRoutineLocalTypeArg := False;
  if Tokens[u].Kind <> tkIdent then Exit;
  if not NamedDeclBetween(fromTok, u, u) then Exit;
  nT := 0; nC := 0; nR := 0;
  src := PasSrcOfTok(u);
  inIntf := False;
  i := fromTok;
  while i < u do
  begin
    if DGenIdentIs(i, 'implementation') then begin inIntf := True; Break; end;
    Inc(i);
  end;
  i := fromTok;
  sec := tkBegin;
  while i < u do
  begin
    if inIntf then
    begin
      if DGenIdentIs(i, 'implementation') then inIntf := False;
      Inc(i);
      Continue;
    end;
    if (nR > 0) and (rDep[nR-1] > 0) then
    begin
      { statements }
      if (Tokens[i].Kind = tkBegin) or (Tokens[i].Kind = tkCase) or
         (Tokens[i].Kind = tkTry) or (Tokens[i].Kind = tkAsm) then Inc(rDep[nR-1])
      else if Tokens[i].Kind = tkEnd then
      begin
        Dec(rDep[nR-1]);
        if rDep[nR-1] = 0 then
        begin
          Dec(nR);
          while (nT > 0) and (tLev[nT-1] > nR) do Dec(nT);
          while (nC > 0) and (cLev[nC-1] > nR) do Dec(nC);
          sec := tkEnd;
        end;
      end;
      Inc(i);
      Continue;
    end;
    if ((Tokens[i].Kind = tkProcedure) or (Tokens[i].Kind = tkFunction) or
        ((Tokens[i].Kind = tkIdent) and (Tokens[i+1].Kind = tkIdent) and
         (DGenIdentIs(i, 'constructor') or DGenIdentIs(i, 'destructor')))) and
       (i > 0) and (Tokens[i-1].Kind <> tkEq) and (Tokens[i-1].Kind <> tkColon) then
    begin
      k := LTypeHeaderEnd(i, hasBody);
      if hasBody then
      begin
        if nR >= MAX_LROUT then Exit;
        rHdr[nR] := i; rDep[nR] := 0;
        { `class function T.F` and `generic function F<T>`: the declaration
          starts a token earlier }
        if (Tokens[i-1].Kind = tkClass) or DGenIdentIs(i - 1, 'generic') then rHdr[nR] := i - 1;
        Inc(nR);
      end;
      sec := tkEnd;
      i := k;
      Continue;
    end;
    if (Tokens[i].Kind = tkBegin) or (Tokens[i].Kind = tkAsm) then
    begin
      if nR = 0 then Exit;              { the program's own body }
      rDep[nR-1] := 1;
      Inc(i);
      Continue;
    end;
    if (Tokens[i].Kind = tkType) or (Tokens[i].Kind = tkVar) or (Tokens[i].Kind = tkConst) or
       DGenIdentIs(i, 'label') or DGenIdentIs(i, 'threadvar') or DGenIdentIs(i, 'resourcestring') then
    begin
      sec := Tokens[i].Kind;
      Inc(i);
      Continue;
    end;
    if (Tokens[i].Kind = tkIdent) and (Tokens[i+1].Kind in [tkEq, tkLt, tkColon, tkComma]) then
    begin
      { one declaration, to its `;` }
      r1 := CNestDeclEnd(i + 2);
      if r1 < 0 then Exit;
      if (nR > 0) and (sec = tkType) and (Tokens[i+1].Kind = tkEq) then
      begin
        if nT >= MAX_LTYPES then Exit;
        tNm[nT] := GetTokenStr(i); tR0[nT] := i + 2; tR1[nT] := r1; tLev[nT] := nR;
        tLift[nT] := False;
        Inc(nT);
      end
      else if (nR > 0) and (sec = tkConst) then
      begin
        if nC >= MAX_LTYPES then Exit;
        cNm[nC] := GetTokenStr(i); cLev[nC] := nR;
        Inc(nC);
      end;
      i := r1 + 2;
      Continue;
    end;
    Inc(i);
  end;
  if (nR = 0) or (nT = 0) then Exit;
  want := LocalAt(u);
  if want < 0 then Exit;
  if (tR1[want] = tR0[want]) and
     ((Tokens[tR0[want]].Kind <> tkIdent) or (LocalAt(tR0[want]) < 0)) then
  begin
    { an alias of something not local (or of a type an earlier use lifted) }
    Tokens[u] := Tokens[tR0[want]];
    LiftRoutineLocalTypeArg := True;
    Exit;
  end;
  { what has to go along }
  tLift[want] := True;
  repeat
    more := False;
    for k := 0 to nT - 1 do
      if tLift[k] then
      begin
        for q := tR0[k] to tR1[k] do
          if (Tokens[q].Kind = tkIdent) and (Tokens[q-1].Kind <> tkDot) then
          begin
            for m := 0 to nC - 1 do
              if DGenIdentIs(q, cNm[m]) then Exit;
            m := LocalAt(q);
            if (m >= 0) and (Tokens[q+1].Kind <> tkColon) and not tLift[m] then
            begin
              tLift[m] := True;
              more := True;
            end;
          end;
      end;
  until not more;
  body := rHdr[0];
  k := body;
  while (Tokens[k].Kind <> tkProcedure) and (Tokens[k].Kind <> tkFunction) and
        not DGenIdentIs(k, 'constructor') and not DGenIdentIs(k, 'destructor') do Inc(k);
  rn := GetTokenStr(k + 1);
  Inc(LTypeSerial);
  n := 0;
  nAt := 0;
  SetLength(buf, 256);
  SetLength(enumAt, nT);
  Put(tkType, '', Tokens[body].Line);
  for k := 0 to nT - 1 do
    if tLift[k] then tFull[k] := rn + '$' + AIntToStr(LTypeSerial) + '$' + tNm[k] + '$' + AIntToStr(k);
  for k := 0 to nT - 1 do
    if tLift[k] then
    begin
      Put(tkIdent, tFull[k], Tokens[tR0[k]].Line);
      Put(tkEq, '', Tokens[tR0[k]].Line);
      if Tokens[tR0[k]].Kind = tkLParen then begin enumAt[nAt] := n; Inc(nAt); end;
      for q := tR0[k] to tR1[k] do
      begin
        m := LocalAt(q);
        if (m >= 0) and (Tokens[q+1].Kind <> tkColon) then Put(tkIdent, tFull[m], Tokens[q].Line)
        else
        begin
          Put(Tokens[q].Kind, '', Tokens[q].Line);
          buf[n-1] := Tokens[q];
        end;
      end;
      Put(tkSemicolon, '', Tokens[tR0[k]].Line);
    end;
  nm := tFull[want];
  Tokens[u].SOffset := TokCharsAppend(nm);
  Tokens[u].SLen := Length(nm);
  { the local declarations become aliases, last first so the indices hold }
  for k := nT - 1 downto 0 do
    if tLift[k] then
    begin
      { the names of an enumeration, as constants behind it }
      n0 := n;
      if (Tokens[tR0[k]].Kind = tkLParen) and not TokScopedEnums[tR0[k]] then
      begin
        Put(tkConst, '', Tokens[tR0[k]].Line);
        par := 0;
        for q := tR0[k] to tR1[k] do
        begin
          if (par = 1) and (Tokens[q].Kind = tkIdent) and
             ((Tokens[q-1].Kind = tkLParen) or (Tokens[q-1].Kind = tkComma)) then
          begin
            Put(tkIdent, GetTokenStr(q), Tokens[q].Line);
            Put(tkEq, '', Tokens[q].Line);
            Put(tkIdent, tFull[k], Tokens[q].Line);
            Put(tkDot, '', Tokens[q].Line);
            Put(tkIdent, GetTokenStr(q), Tokens[q].Line);
            Put(tkSemicolon, '', Tokens[q].Line);
          end;
          if Tokens[q].Kind = tkLParen then Inc(par)
          else if Tokens[q].Kind = tkRParen then Dec(par);
        end;
        Put(tkType, '', Tokens[tR0[k]].Line);
      end;
      one[0].SOffset := TokCharsAppend(tFull[k]);
      Tokens[tR0[k]].Kind := tkIdent;
      Tokens[tR0[k]].IVal := 0;
      Tokens[tR0[k]].SOffset := one[0].SOffset;
      Tokens[tR0[k]].SLen := Length(tFull[k]);
      if tR1[k] > tR0[k] then
      begin
        RemoveTokens(tR0[k] + 1, tR1[k] - tR0[k]);
        u := u - (tR1[k] - tR0[k]);
      end;
      if n > n0 then
      begin
        SetLength(nmTok, n - n0);
        for q := n0 to n - 1 do nmTok[q - n0] := buf[q];
        InsertTokens(tR0[k] + 2, nmTok, n - n0);
        u := u + n - n0;
        n := n0;
      end;
    end;
  InsertTokens(body, buf, n);
  for k := 0 to nAt - 1 do TokScopedEnums[body + enumAt[k]] := True;
  u := u + n;
  LiftRoutineLocalTypeArg := True;
end;

{ Every use of the generic routine called fname from fromTok on: the arguments
  that name a routine-local type are lifted. }
procedure LiftLocalTypeArgsOf(const fname: AnsiString; fromTok: Integer);
var i, j: Integer; src: AnsiString;
begin
  src := PasSrcOfTok(fromTok);
  i := fromTok;
  while i + 3 < TokCount do
  begin
    i := NextLtAt(i);
    if i + 3 >= TokCount then Break;
    if (Tokens[i].Kind = tkIdent) and (Tokens[i+1].Kind = tkLt) and TokenCaseEqual(i, fname) and
       (Tokens[i-1].Kind <> tkFunction) and (Tokens[i-1].Kind <> tkProcedure) and
       (PasSrcOfTok(i) = src) then
    begin
      j := i + 2;
      while (j + 1 < TokCount) and IsConcreteTypeArgKind(Tokens[j].Kind) and
            ((Tokens[j+1].Kind = tkComma) or (Tokens[j+1].Kind = tkGt)) do
      begin
        LiftRoutineLocalTypeArg(fromTok, j);
        if Tokens[j+1].Kind = tkGt then Break;
        j := j + 2;
      end;
      if j > i then i := j;
    end;
    Inc(i);
  end;
end;

procedure SpecializeInlineGenericFuncUses(gfi: Integer);
const MAX_INLINE_SPECS = 64;
var i, k, q, j, nSpec, nArg, base, sweepEnd, sg: Integer;
    fname, specName: AnsiString;
    seen, hasKw, isDecl, matched, isLast: Boolean;
    argNm: array[0..MAX_TEMPLATE_PARAMS-1] of AnsiString;
    argKd: array[0..MAX_TEMPLATE_PARAMS-1] of TTokenKind;
    { one ROW per specialization, MAX_TEMPLATE_PARAMS wide -- a routine's
      argument list is a tuple now, not a single name }
    specArgs: array[0..MAX_INLINE_SPECS*MAX_TEMPLATE_PARAMS-1] of AnsiString;
    specArgKinds: array[0..MAX_INLINE_SPECS*MAX_TEMPLATE_PARAMS-1] of TTokenKind;
    specNArgs: array[0..MAX_INLINE_SPECS-1] of Integer;
    specNames: array[0..MAX_INLINE_SPECS-1] of AnsiString;
    { which arities this NAME is declared at, anywhere in the unit -- index is
      the type-parameter count, slot 0 unused }
    declArity: array[0..MAX_TEMPLATE_PARAMS] of Boolean;
    sweepStart: Integer;   { the EARLIEST declaration of this name at this arity }
begin
  fname := GenericFuncs[gfi].Name;
  { A generic routine name may be OVERLOADED on its type-parameter count, and
    the registrations are one per DECLARATION, so `gfi` speaks for exactly one
    of them. Without this pre-pass the arity diagnostic below reads a use of a
    sibling overload as a wrong-arity use of THIS one and states a count that
    is false about the program -- tgenfunc8.pp declares Add<T>, Add<S,T> and
    Add<T> and was told `Add takes 1 type argument(s), not 2` while two lines
    away sat the overload that takes exactly 2. Scan the whole stream, not just
    forward from TokPos: an overload declared BEFORE this one is as real as one
    declared after. bug-p-... (see the skip row for tgenfunc8.pp) }
  { from CurTok, which may be the `procedure` the types are lifted in front of:
    step back over it and read it (or what now stands there) again }
  if (TokPos > 0) and (CurTok.Kind <> tkEOF) and (Tokens[TokPos-1].Kind = CurTok.Kind) then
  begin
    Dec(TokPos);
    LiftLocalTypeArgsOf(fname, TokPos);
    Next;
  end;
  for q := 0 to MAX_TEMPLATE_PARAMS do declArity[q] := False;
  sweepEnd := TokCount;
  sweepStart := TokPos;
  i := 0;
  while i + 2 < TokCount do
  begin
    if (i > 0) and (Tokens[i].Kind = tkIdent) and
       ((Tokens[i - 1].Kind = tkFunction) or (Tokens[i - 1].Kind = tkProcedure)) and
       TokenCaseEqual(i, fname) and (Tokens[i + 1].Kind = tkLt) then
    begin
      k := 1;
      j := i + 2;
      while (j < TokCount) and (Tokens[j].Kind <> tkGt) and
            (Tokens[j].Kind <> tkSemicolon) and (Tokens[j].Kind <> tkLParen) do
      begin
        if Tokens[j].Kind = tkComma then Inc(k);
        Inc(j);
      end;
      if (j < TokCount) and (Tokens[j].Kind = tkGt) and
         (k >= 1) and (k <= MAX_TEMPLATE_PARAMS) then
      begin
        declArity[k] := True;
        { ...AND WHERE THIS NAME IS FIRST DECLARED, which is where the rewrite
          sweep has to begin.

          It began at TokPos -- immediately after this routine's DEFINITION --
          so a use written between an INTERFACE header and the implementation's
          body was never rewritten and reached the reader as the literal token
          run: `undefined variable (specialize)`. FPC accepts that program; the
          header is what makes the name visible, and a unit is the only place
          the two can be apart. In a PROGRAM there is no earlier header, so
          sweepStart stays at TokPos and use-before-declaration goes on being
          refused exactly as fpc refuses it -- the bound is a scope rule, not a
          workaround.
          bug-p-an-inline-specialize-before-the-generic-routines-body-is-not-rewritten }
        if (k = GenericFuncNParams[gfi]) and ((i - 1) < sweepStart) then
          sweepStart := i - 1;
        { …and WHERE the next sibling at THIS arity is declared, which is where
          this template's claim on the token stream ends.

          A use written after a sibling's declaration belongs to the overload
          SET, not to whichever template happened to be declared first -- and
          the sweep is destructive: it collapses `specialize Add<String>('x')`
          to the identifier `Add_String`, so the sibling declared ten lines
          later sweeps a stream in which its own uses no longer exist. That is
          how tgenfunc8's third overload came to emit nothing at all while its
          call site reported a mismatch against the FIRST overload's signature.

          Uses BEFORE the sibling stay with this template alone, which is
          ordinary Pascal scope: nothing declared below is a candidate yet. So
          the bound is a real boundary and not a workaround for the sweep
          order. }
        if (k = GenericFuncNParams[gfi]) and (i - 1 >= TokPos) and
           ((i - 1) < sweepEnd) then
          sweepEnd := i - 1;
      end;
    end;
    Inc(i);
  end;
  { The LAST sibling at this arity is the one that sees the whole rest of the
    stream, and it is the one that must emit a body for EVERY sibling -- the
    others have already had their turn and consumed only what preceded it. }
  isLast := sweepEnd >= TokCount;
  nSpec := 0;
  i := sweepStart;
  while i + 4 < sweepEnd do
  begin
    { Two surfaces for the same use. `specialize F<C>(` is the objfpc spelling
      and is accepted for any generic routine. `F<C>(` -- no keyword -- is the
      mode-Delphi one, and it is accepted ONLY for a routine that was itself
      declared in the Delphi spelling, because at a USE position the bare form
      is genuinely ambiguous with `a < b > (c)`. Restricting it to a name that
      was declared as a Delphi generic routine is the same gate
      DelphiRewriteGenericUses uses on the type side (TemplateIsDelphi), and it
      is what keeps an objfpc program's comparisons from being eaten.
      feature-p-generic-routines-in-a-class-body-and-in-delphi-spelling }
    hasKw := (i + 5 < TokCount) and
             (Tokens[i].Kind = tkIdent) and TokenCaseEqual(i, 'specialize');
    if hasKw then base := i + 1 else base := i;
    { A DECLARATION is not a use, and in the Delphi surface the two are spelled
      identically: `function UAdd<T>(` in a unit matches the use pattern token
      for token. The `specialize` surface never collided because the keyword is
      absent from a declaration. `function`/`procedure` immediately before the
      name is the whole discriminator -- nothing else can put it there -- and
      without it a unit's own header was rewritten to `UAdd_T` and then compiled
      as a real routine, which surfaced as `unknown type: T` inside the unit.
      Measured 2026-09-05 on the cross-unit probe, not reasoned about. }
    isDecl := (base > 0) and
              ((Tokens[base - 1].Kind = tkFunction) or (Tokens[base - 1].Kind = tkProcedure));
    { The ARGUMENT LIST, not a single argument. `F<A>` was the only shape read
      here; `F<A, B>` fell through the match entirely and was left in the stream
      as `a < b > (c)` would be. The trailing `(` is still required and is what
      keeps a real comparison chain from being eaten.
      bug-p-a-generic-routine-supports-exactly-one-type-parameter }
    matched := False;
    nArg := 0;
    if (hasKw or GenericFuncIsDelphi[gfi]) and (not isDecl) and
       (base + 4 < TokCount) and
       (Tokens[base].Kind = tkIdent) and TokenCaseEqual(base, fname) and
       (Tokens[base + 1].Kind = tkLt) then
    begin
      j := base + 2;
      while (j < TokCount) and IsConcreteTypeArgKind(Tokens[j].Kind) and
            (nArg < MAX_TEMPLATE_PARAMS) do
      begin
        argNm[nArg] := GetTokenStr(j);
        argKd[nArg] := Tokens[j].Kind;
        Inc(nArg);
        if (j + 1 < TokCount) and (Tokens[j + 1].Kind = tkComma) then
          j := j + 2
        else
        begin
          { The trailing `(` is required for the BARE surface and must not be
            for the keyword one, and this predicate applied it to both. A
            parameterless generic routine is CALLED WITHOUT PARENTHESES in
            Pascal -- `specialize DoTest<TTest> <> 2` (tgenfunc19.pp:28) is a
            call, not a comparison -- so requiring `(` refused the one spelling
            the language has for that call.
            The `(` was never the point: it is a proxy for "this is not a
            comparison chain", and the KEYWORD already settles that question
            outright. `specialize` cannot appear in `a < b > (c)`; the arity
            diagnostic thirty lines down says so in its own words ("without it
            the same tokens are a legal comparison chain, which is why the bare
            surface stays quiet"). Two surfaces, one predicate, and the weaker
            surface's guard was being charged to the stronger one.
            The bare Delphi form keeps needing `(` -- there it is genuinely
            ambiguous and nothing in the token stream can tell the two apart.
            That asymmetry is the reason the objfpc spelling exists.
            SYMPTOM WORTH RECOGNISING: declining here leaves the run in the
            stream to be read as an expression, and the reader is told
            `undefined variable (specialize)` -- the exact diagnostic the
            arity-mismatch note below was written to eliminate, reached by the
            other route it did not cover.
            bug-p-a-parameterless-generic-routine-cannot-be-called-because-the-
            call-site-predicate-requires-parentheses }
          { ...BUT `as` AFTER THE `>` IS A DECLARATION, NOT A CALL, and dropping
            the `(` requirement is what exposed it. `specialize Max<Integer> as
            MaxIntF;` is the specialization-ALIAS form (ParseSpecialize's
            "Optional 'as Name'" arm, ~900 lines below); the call-site sweep now
            matched it, rewrote the run to `Max_Integer` and ate the keyword,
            leaving `Max_Integer as MaxIntF;` where a declaration had been. The
            reader then reported `expected 'begin' before 'Max_Integer'` -- a
            diagnostic about the declaration section ENDING, for a rewrite that
            happened three phases earlier.

            THE `(` WAS ACCIDENTAL COVER FOR A SECOND, UNRELATED CONSTRUCT. It
            was introduced to keep `a < b > (c)` from being eaten, and the alias
            declaration was protected only because it happens to have `as` where
            a call has `(`. Nothing said so, no test named it, and the guard's
            own comment described the comparison chain alone -- so removing it
            for a good reason took the undocumented second job with it. The
            isDecl check above covers the OTHER declaration shape (a
            `function`/`procedure` header) and had the same character.

            Excluding `as` restores the pre-eb2447470 behaviour for this shape
            exactly: it required `(` then too, so a genuine `specialize F<T> as
            TFoo` cast of a parameterless call did not work before this and does
            not work now -- it is unchanged, not newly refused, and if anyone
            wants it the alias declaration is what has to be told apart first.
            regression-test-core-test-generic-func,
            regression-test-core-test-inline-generic-specialization }
          matched := (j + 2 < TokCount) and (Tokens[j + 1].Kind = tkGt) and
                     ((Tokens[j + 2].Kind = tkLParen) or
                      (hasKw and not ((Tokens[j + 2].Kind = tkIdent) and
                                      TokenCaseEqual(j + 2, 'as'))));
          j := j + 1;   { j now indexes the `>` }
          Break;
        end;
      end;
    end;
    { An arity MISMATCH must not be rewritten -- a use asking for a different
      number of type arguments is not this routine's specialization, and
      mangling it anyway would invent a name nothing declares.

      With the `specialize` KEYWORD written it is at least not a comparison, so
      it is worth a word. Declining silently left the run in the stream to be
      read as an expression, and the reader was told `undefined variable
      (specialize)` -- a true statement about the token that survived, naming
      neither the routine nor the count. The keyword is the whole
      discriminator: without it the same tokens are a legal comparison chain
      (`a < b > (c)`), which is why the bare surface stays quiet and falls
      through.

      But the keyword does NOT make this routine the only candidate, which is
      what `declArity` is for. A name match at the wrong arity is a wrong-arity
      use only if NOTHING declares that name at that arity; when something does,
      the use belongs to a sibling overload and that overload's own pass over
      this same stream will rewrite it. Saying `takes 1, not 2` about a program
      that declares a 2-parameter overload two lines down is a false statement
      about the source, and it is worse than the silence it replaced because it
      sounds specific. }
    if matched and (nArg <> GenericFuncNParams[gfi]) and hasKw and
       (not declArity[nArg]) then
      Error('generic routine ' + fname + ' takes ' +
            AIntToStr(GenericFuncNParams[gfi]) + ' type argument(s), not ' +
            AIntToStr(nArg));
    if matched and (nArg = GenericFuncNParams[gfi]) then
    begin
      specName := fname;
      for q := 0 to nArg - 1 do specName := specName + '_' + argNm[q];
      seen := False;
      for k := 0 to nSpec - 1 do
        if CaseEqual(specNames[k], specName) then seen := True;
      if not seen then
      begin
        if nSpec >= MAX_INLINE_SPECS then
          Error('too many inline specializations of ' + fname);
        for q := 0 to nArg - 1 do
        begin
          specArgs[nSpec * MAX_TEMPLATE_PARAMS + q]     := argNm[q];
          specArgKinds[nSpec * MAX_TEMPLATE_PARAMS + q] := argKd[q];
        end;
        specNArgs[nSpec] := nArg;
        specNames[nSpec] := specName;
        Inc(nSpec);
      end;
      { collapse `specialize F < A , B >` (or the keyword-less form) to the one
        identifier F_A_B. The token count is `j - i`: j indexes the `>` and i is
        the first token of the whole run, so this covers both surfaces AND every
        arity without a per-shape constant -- the two literals it replaced (4
        with the keyword, 3 without) were the only place the distinction
        survived past the match. }
      Tokens[i].Kind := tkIdent;
      Tokens[i].IVal := 0;
      Tokens[i].SOffset := TokCharsAppend(specName);
      Tokens[i].SLen := Length(specName);
      TokSrcOff[i] := 0;   { it says F_C now -- see the note in ExpandGenericMethod }
      TokSrcLen[i] := 0;
      RemoveTokens(i + 1, j - i);
      { ...and so does everything PASS 1 has recorded, once the sweep can reach
        behind the cursor. TokPos and the DeclItem spans of routines already
        walked are indices into the same array, and RemoveTokens' own adjuster
        is a no-op outside the body pass. See AdjustPreScanSpans for why it is
        called here rather than wired into RemoveTokens. }
      AdjustPreScanSpans(i + 1, -(j - i));
      { The bound is an INDEX into the same array RemoveTokens just shortened,
        so it moves with it. Left unadjusted it would walk forward past the
        sibling declaration by exactly the number of tokens collapsed so far --
        silently, since every index in range still reads a real token. }
      sweepEnd := sweepEnd - (j - i);
    end;
    Inc(i);
  end;

  for k := 0 to nSpec - 1 do
  begin
    { ONE MANGLED NAME, ONE BODY PER TEMPLATE THAT ANSWERS TO IT. `Add_LongInt`
      names an overload SET when several templates share a name and a type
      arity, exactly as the un-specialized `Add` does in the source -- so the
      last sibling emits a body from each of them and ordinary overload
      resolution picks by argument count at the call. FPC reaches the same place
      by never mangling at all; we mangle and then let the set re-form.

      Only the last sibling does this (see isLast): the earlier ones have
      already emitted for the uses that preceded the later declaration, and
      re-emitting for those would collide. }
    for sg := 0 to GenericFuncCount - 1 do
    begin
      if not CaseEqual(GenericFuncs[sg].Name, fname) then Continue;
      if GenericFuncNParams[sg] <> GenericFuncNParams[gfi] then Continue;
      if (sg <> gfi) and (not isLast) then Continue;
      { A name already taken AT THIS PARAMETER COUNT means this body is already
        here -- the DECLARATION form (`specialize Max<Integer> as MaxInt`) got
        here first, or an earlier sweep of this same template did. Asked on the
        PAIR and not on the name, because with siblings the name alone is
        exactly what cannot tell those apart from a sibling's body. }
      if SpecFuncAlreadyEmitted(specNames[k], GenericFuncNValParams[sg]) then Continue;
      { ...and against the QUEUE as well, which the disk guard above cannot see.
        Two sweeps of one stream (a local template, then the imported re-sweep)
        both reach this line before either body has been parsed, so a check that
        only asks Procs[] answers "not yet" twice and queues the same body twice.
        The second parse is then a duplicate routine. }
      if PendFuncQueued(specNames[k], GenericFuncNValParams[sg]) then Continue;
      { QUEUED, NOT SPLICED HERE -- this is the whole fix. TokPos is the
        TEMPLATE's own declaration position (or the `uses` clause, for an
        imported one), and a concrete body spliced there can only see types
        declared ABOVE it. FlushPendingFuncSpecializations empties this where the
        declaration section ENDS, which is the first point every top-level type
        of the compilation unit exists.
        bug-p-an-imported-generic-routine-is-spliced-before-the-programs-own-type-section }
      if PendFuncCount >= MAX_PENDING_SPECS then
        Error('too many pending generic-routine specializations');
      PendFuncGfi[PendFuncCount]     := sg;
      PendFuncName[PendFuncCount]    := specNames[k];
      PendFuncNValPar[PendFuncCount] := GenericFuncNValParams[sg];
      PendFuncNSub[PendFuncCount]    := specNArgs[k];
      { The substitution set, one entry per type parameter. The engine has always
        been MAX_TEMPLATE_PARAMS wide -- this site simply never filled more than
        slot 0. Copied into the queue rather than left in the SpecSub* globals:
        the flush happens much later and every other specialization in between
        overwrites them. }
      for q := 0 to specNArgs[k] - 1 do
      begin
        PendFuncSubNm[PendFuncCount * MAX_TEMPLATE_PARAMS + q]  :=
          GenericFuncParams[sg * MAX_TEMPLATE_PARAMS + q];
        PendFuncSubVal[PendFuncCount * MAX_TEMPLATE_PARAMS + q] :=
          specArgs[k * MAX_TEMPLATE_PARAMS + q];
        PendFuncSubKd[PendFuncCount * MAX_TEMPLATE_PARAMS + q]  :=
          specArgKinds[k * MAX_TEMPLATE_PARAMS + q];
      end;
      Inc(PendFuncCount);
    end;
  end;
end;

{ Splice and parse every generic-routine specialization body queued by
  SpecializeInlineGenericFuncUses, at the CURRENT position.

  Called where a compilation unit's declaration section ends -- ParseProgram just
  before `afterDeclTok`, ParseUnit just before `afterImpTok` -- because that is
  the first token at which every top-level type of that section is declared, and
  the concrete body's whole problem is that it names one of them.

  SPLICING HERE MOVES NO RECORDED INDEX, which is why it is safe at a point the
  pre-scan has already walked: every DeclItem span was recorded BEHIND this
  token, and pass 2 has not started (Pass2Active is False), so nothing that
  AdjustPass2Spans exists for is live yet. That is the same reasoning
  SpecializeStreamAt's own note gives from the other side.

  A `while` over a count that the loop body can GROW, deliberately: parsing one
  concrete body can register another specialization -- a generic routine that
  calls a second one -- and a `for` snapshots the bound. }
function EmitQueuedNestedSpecs(at: Integer; needsTypeKeyword: Boolean): Boolean; forward;

procedure FlushPendingFuncSpecializations;
var p, q: Integer;
begin
  p := 0;
  while p < PendFuncCount do
  begin
    SpecializeTemplateName := GenericFuncs[PendFuncGfi[p]].Name;
    SpecSubCount := PendFuncNSub[p];
    for q := 0 to SpecSubCount - 1 do
    begin
      SpecSubNames[q]  := PendFuncSubNm[p * MAX_TEMPLATE_PARAMS + q];
      SpecSubValues[q] := PendFuncSubVal[p * MAX_TEMPLATE_PARAMS + q];
      SpecSubKinds[q]  := PendFuncSubKd[p * MAX_TEMPLATE_PARAMS + q];
    end;
    { SpecializeStream splices at TokPos, and CurTok is holding the token AT
      TokPos-1 — so step back, splice in front of it, and the `Next` below reads
      the first spliced token. When ParseSubroutine finishes, CurTok is back on
      the token it was holding, which is what the caller expects. }
    { `TList<T>` in the header or body is a type of its own, declared first
      bug-p-a-generic-routine-cannot-name-another-generic-of-its-parameter }
    NSpecCount := 0;
    ScanRangeForNestedSpecs(GenericFuncs[PendFuncGfi[p]].TokStart,
                            GenericFuncs[PendFuncGfi[p]].TokCount, PendFuncName[p]);
    if NSpecCount > 0 then
      if EmitQueuedNestedSpecs(TokPos - 1, True) then
      begin
        Dec(TokPos);
        Next;
        while (CurTok.Kind = tkType) or (CurTok.Kind = tkProcedure) or (CurTok.Kind = tkFunction) or
              (CurTok.Kind = tkClass) or
              ((CurTok.Kind = tkIdent) and
               (CaseEqual(CurTok.SVal, 'constructor') or CaseEqual(CurTok.SVal, 'destructor'))) do
          if CurTok.Kind = tkType then ParseTypeSection else ParseSubroutine;
        { parsing them replaced the substitution set }
        SpecializeTemplateName := GenericFuncs[PendFuncGfi[p]].Name;
        SpecSubCount := PendFuncNSub[p];
        for q := 0 to SpecSubCount - 1 do
        begin
          SpecSubNames[q]  := PendFuncSubNm[p * MAX_TEMPLATE_PARAMS + q];
          SpecSubValues[q] := PendFuncSubVal[p * MAX_TEMPLATE_PARAMS + q];
          SpecSubKinds[q]  := PendFuncSubKd[p * MAX_TEMPLATE_PARAMS + q];
        end;
      end;
    Dec(TokPos);
    NoteGFSpecBodyUnit(PendFuncName[p], GenericFuncUnitIdx[PendFuncGfi[p]]);
    SpecializeStream(GenericFuncs[PendFuncGfi[p]].TokStart,
                     GenericFuncs[PendFuncGfi[p]].TokCount, PendFuncName[p]);
    Next;
    ParseSubroutine;
    Inc(p);
  end;
  PendFuncCount := 0;
end;

procedure SpecializeImportedGenericFuncUses;
{ Re-run the inline-use rewrite over the MAIN PROGRAM'S BODY, once, for every
  generic routine registered so far.

  SpecializeInlineGenericFuncUses scans forward from the template's own position
  and that is correct within one file -- a use before the declaration is refused,
  as Pascal requires. Across a `uses` it is not a scoping question at all: every
  unit's tokens are APPENDED after the main program's, so a program body calling
  `specialize F<Integer>(4)` on a unit-declared F sits BEHIND the template in
  Tokens[] while being ahead of it in scope. The forward scan simply never
  reached it, and the call died as `expected ')' before 'F'` -- which reads like
  a syntax error and is a visibility one.

  Called at the end of ParseUsesClause -- the one site where "every template
  this clause just imported is registered, and every use of one lies ahead of
  here" is true, which is exactly why the CLASS-side desugar
  (DesugarImportedDelphiGenericUses) is called from there too. Ahead of TokPos
  is the only safe direction to edit in: RemoveTokens shifts token indices and
  AdjustPass2Spans is a no-op outside the body pass, so a removal BEHIND TokPos
  would silently invalidate TokPos and every DeclItem span already recorded.

  Being on the uses clause rather than on the program is what covers a UNIT
  calling another unit's generic routine: B's tokens are appended while A is
  still being parsed, so there is no later point in A from which a forward sweep
  would reach A's body -- but A's own `uses B;` is before it.

  Templates declared in the importing file itself are swept again here and match
  nothing -- their uses were already collapsed to `F_C` identifiers -- and a
  specialization already emitted is skipped by the FindProc guard inside.
  bug-p-a-generic-function-cannot-be-declared-in-a-unit }
var gfi: Integer;
begin
  gfi := 0;
  while gfi < GenericFuncCount do
  begin
    SpecializeInlineGenericFuncUses(gfi);
    Inc(gfi);
  end;
end;

function TokGenericParamGt(at: Integer): Integer;
{ Tokens[at] is the `<` opening a generic ROUTINE's type-parameter list; the
  index of the `>` that closes it, or -1.

  A CONSTRAINT (`<T: class>`) is inside the group and is skipped with it: pxx
  does not check constraints, and refusing to PARSE one would turn an unchecked
  rule into a syntax error, which is the worse of the two answers. }
var j: Integer; constr: Boolean;
begin
  TokGenericParamGt := -1;
  j := at + 1;
  constr := False;
  while j < TokCount do
  begin
    if Tokens[j].Kind = tkGt then begin TokGenericParamGt := j; Exit; end;
    if Tokens[j].Kind = tkColon then constr := True;
    if ((Tokens[j].Kind = tkSemicolon) and not constr) or (Tokens[j].Kind = tkLParen) or
       (Tokens[j].Kind = tkBegin) or (Tokens[j].Kind = tkEOF) then Exit;
    Inc(j);
  end;
end;

function IsGenericRoutineHeaderAhead: Boolean;
{ CurTok is `function` or `procedure` at a declaration position: does a
  mode-Delphi generic-routine header (`function Add<T>(...)`) start here?

  The discriminator is not the `<` alone -- it is what CLOSES the group. A
  generic ROUTINE's type-parameter list is followed by its parameter list, its
  return type or its semicolon; a generic CLASS's is followed by `.` and a
  method name:

    function Add<T>(a, b: T): T;              a routine     `>` then `(`
    function TGenericClass<T1,T2>.Do(a: T1);  a class METHOD `>` then `.`

  The `<` alone was the first spelling of this test and it was wrong: it matched
  `function TGenericClass<T1>.DoSomething` and handed a mode-Delphi generic
  class's method implementation to the routine parser, which read the CLASS name
  as the routine's and ACCEPTED it. tgeneric31 is a `%FAIL` row precisely
  because that header names one type parameter where the class declared two, so
  pxx went from refusing it to accepting it.

  WHAT THE CONTROL ACTUALLY SAID, because the obvious worry is not what
  happened. Built with the loose predicate on purpose (2026-09-05), an ORDINARY
  mode-Delphi generic class -- `TBox<T>`, `function TBox<T>.Echo`, specialized
  and called -- still compiled and still printed fpc's answer. The loose test
  only misfires on a header whose class is never specialized, which is exactly
  tgeneric31's shape and is why no corpus row caught it: the specialized case is
  desugared before this dispatcher sees it and is immune by coincidence, so the
  only witness is a program that declares a generic class and does nothing with
  it. Do not read the tightening as repairing a broken corpus; read it as the
  test saying NO to something, which the `<` alone never did.
  a-guard-that-flags-everything.

  Says NO to `function TTest.Add<T>` for a second, independent reason -- the
  token after the name is `.` -- and that form is a separate question.

  (The USE position is the ambiguous one, and it is gated on a declared name
  instead; see SpecializeInlineGenericFuncUses.)

  One predicate rather than a three-token test spelled at each of the three
  top-level declaration dispatchers, because those three arms have already
  drifted apart once: `generic` was handled at program level only, and the same
  declaration was rejected in a unit for a fortnight.
  bug-p-a-generic-function-cannot-be-declared-in-a-unit
  feature-p-generic-routines-in-a-class-body-and-in-delphi-spelling }
var gt: Integer;
begin
  IsGenericRoutineHeaderAhead := False;
  if ((CurTok.Kind <> tkFunction) and (CurTok.Kind <> tkProcedure)) or
     (TokPos + 1 >= TokCount) or
     (Tokens[TokPos].Kind <> tkIdent) or
     (Tokens[TokPos + 1].Kind <> tkLt) then Exit;
  gt := TokGenericParamGt(TokPos + 1);
  if (gt < 0) or (gt + 1 >= TokCount) then Exit;
  IsGenericRoutineHeaderAhead :=
    (Tokens[gt + 1].Kind = tkLParen) or (Tokens[gt + 1].Kind = tkColon) or
    (Tokens[gt + 1].Kind = tkSemicolon);
end;

function TokHeaderSemi(at: Integer): Integer;
{ Index of the `;` that ends the routine HEADER starting at Tokens[at], or -1.
  Paren depth is tracked for the reason SkipDeclHeaderToSemicolon tracks it:
  `(a: Double; b: TCx)` puts a semicolon inside the parameter list. }
var j, depth: Integer;
begin
  TokHeaderSemi := -1;
  j := at; depth := 0;
  while j < TokCount do
  begin
    if Tokens[j].Kind = tkLParen then Inc(depth)
    else if Tokens[j].Kind = tkRParen then Dec(depth)
    else if Tokens[j].Kind = tkEOF then Exit
    else if (Tokens[j].Kind = tkSemicolon) and (depth <= 0) then
    begin
      TokHeaderSemi := j;
      Exit;
    end;
    Inc(j);
  end;
end;

function TokRoutineBodyEnd(at: Integer): Integer;
{ Index of the `;` after the final `end` of the routine DEFINITION starting at
  Tokens[at], or -1. Same opener set as GenericMethodBodyEnd and the generic
  FUNCTION's own body counter -- see the note at ParseGenericFunctionDef for why
  the set is what it is and what a miscount costs. }
var j, depth: Integer;
begin
  TokRoutineBodyEnd := -1;
  j := TokHeaderSemi(at);
  if j < 0 then j := at;
  j := NestBodyBeginAt(j);
  if j >= TokCount then Exit;
  depth := 1; Inc(j);
  while (j < TokCount) and (depth > 0) do
  begin
    if (Tokens[j].Kind = tkBegin) or (Tokens[j].Kind = tkCase) or
       (Tokens[j].Kind = tkTry) or (Tokens[j].Kind = tkAsm) then Inc(depth)
    else if Tokens[j].Kind = tkEnd then Dec(depth);
    Inc(j);
  end;
  if (j < TokCount) and (Tokens[j].Kind = tkSemicolon) then
    TokRoutineBodyEnd := j;
end;

function IsGenericKwTok(at: Integer): Boolean;
begin
  IsGenericKwTok := (Tokens[at].Kind = tkIdent) and
                    TokenCaseEqual(at, 'generic');
end;

function GenericKwAt(at: Integer): Integer;
{ The FIRST token of the routine header at `at`, walking back over the modifier
  keywords that precede it.

  It used to step over `generic` only, and a CLASS method is spelled
  `class generic function Twice<T>` -- FPC's own order, and the one fgl and the
  testsuite use. Stepping over only `generic` left the `class` behind, so the
  expansion re-read the member from `function` and the emitted specialization
  was an ORDINARY method: `TZ.specialize Twice<Integer>(21)` then failed with
  `cannot call non-static method on class type directly`, in ONE FILE, at the
  pin. A `class generic` method has therefore never worked on this surface.

  THREE BOUNDED STEPS, NOT A LOOP, and the bound is the whole point. A loop
  walking back over every `generic`/`class` eats the CLASS DECLARATION'S OWN
  keyword when a generic method is the first member:

      type TZ = class            <- this `class` ...
             class generic function Twice<T>(a: T): T;   <- ... is two back

  and removing it deletes the type. Taking at most one `class` makes that
  unreachable while still covering both orders the surfaces write:
  `generic function`, `class generic function`, `generic class function`. }
begin
  GenericKwAt := at;
  if (GenericKwAt > 0) and IsGenericKwTok(GenericKwAt - 1) then Dec(GenericKwAt);
  if (GenericKwAt > 0) and (Tokens[GenericKwAt - 1].Kind = tkClass) then Dec(GenericKwAt);
  if (GenericKwAt > 0) and IsGenericKwTok(GenericKwAt - 1) then Dec(GenericKwAt);
end;

procedure SetGenericRoutineSubs(const templateName: AnsiString; row: Integer);
{ The substitution set of the generic method being expanded for its
  specialization `row`, loaded directly rather than through SetSpecSubs -- which
  is keyed on a TEMPLATE ROW, and a generic ROUTINE has no row: it is a token
  range, not a type. SpecSubShadowed is cleared explicitly because it
  ACCUMULATES across the streams of one class template, so a finding from the
  last class specialization would otherwise be read as this routine's. }
var k: Integer;
begin
  SpecializeTemplateName := templateName;
  SpecSubCount := GMNPar;
  for k := 0 to GMNPar - 1 do
  begin
    SpecSubNames[k]  := GMPar[k];
    SpecSubValues[k] := GMArg[row * MAX_TEMPLATE_PARAMS + k];
    SpecSubKinds[k]  := GMKind[row * MAX_TEMPLATE_PARAMS + k];
  end;
  for k := 0 to MAX_TEMPLATE_PARAMS - 1 do SpecSubShadowed[k] := False;
  SpecSubShadowValid := False;
end;

function GenParamCount(lt, gt: Integer; keep: Boolean): Integer;
{ How many type parameters `<T: class; U, V>` between lt and gt declares; keep
  stores the names in GMPar. }
var i, n: Integer; wantName, constr: Boolean;
begin
  n := 0; wantName := True; constr := False;
  for i := lt + 1 to gt - 1 do
    if Tokens[i].Kind = tkColon then constr := True
    else if Tokens[i].Kind = tkSemicolon then begin constr := False; wantName := True; end
    else if Tokens[i].Kind = tkComma then wantName := not constr
    else if wantName and (Tokens[i].Kind = tkIdent) and (not constr) then
    begin
      if keep then
      begin
        if n >= MAX_TEMPLATE_PARAMS then Error('too many generic type parameters');
        GMPar[n] := GetTokenStr(i);
      end;
      Inc(n);
      wantName := False;
    end;
  GenParamCount := n;
end;

function GenUseGroupEnd(lt: Integer; var n: Integer): Integer;
{ `<A, B>` at a use: the index of its `>` and the number of arguments, or -1. }
var j: Integer;
begin
  GenUseGroupEnd := -1;
  n := 0;
  j := lt + 1;
  while (j + 1 < TokCount) and IsConcreteTypeArgKind(Tokens[j].Kind) do
  begin
    Inc(n);
    if Tokens[j + 1].Kind = tkGt then begin GenUseGroupEnd := j + 1; Exit; end;
    if Tokens[j + 1].Kind <> tkComma then Exit;
    j := j + 2;
  end;
end;

function GenUseSuffix(lt, n: Integer): AnsiString;
var k: Integer; r: AnsiString;
begin
  r := '';
  for k := 0 to n - 1 do r := r + '_' + GetTokenStr(lt + 1 + 2 * k);
  GenUseSuffix := r;
end;

procedure ParseGenericFunctionDef;
{ Both surfaces, one parser. The objfpc spelling opens with `generic`; the
  mode-Delphi spelling (`function Add<T>(...)`) has no keyword at all and is
  told apart from an ordinary routine by the `<` after the name --
  IsGenericRoutineHeaderAhead is the one place that test is written.

  Entering with the keyword already absent is why the consume below is
  conditional rather than unconditional: adding a second entry point for the
  Delphi form would have duplicated the whole token-buffering body, which is
  exactly the second path that stays broken.
  feature-p-generic-routines-in-a-class-body-and-in-delphi-spelling }
var isFunc, isDelphi, moreParams: Boolean; funcName: AnsiString;
    paramNames: array[0..MAX_TEMPLATE_PARAMS-1] of AnsiString;
    nParam, nValParam, gfi, j, cur, finalCur, depth: Integer;
begin
  isDelphi := not ((CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'generic'));
  if not isDelphi then Next; { consume 'generic' }
  if (CurTok.Kind <> tkFunction) and (CurTok.Kind <> tkProcedure) then
    Error('expected function or procedure after generic');
  isFunc := CurTok.Kind = tkFunction;
  Next; { consume function/procedure }

  if CurTok.Kind <> tkIdent then Error('expected generic function name');
  funcName := CurTok.SVal; Next;

  Expect(tkLt, '<');
  { The parameter LIST. `<T>` was the only accepted shape and `<T, S>` died here
    with `expected '>' before ','` -- at the IMPLEMENTATION header, which made
    the diagnostic point at the wrong section, because the interface line is
    buffered rather than parsed through here.
    bug-p-a-generic-routine-supports-exactly-one-type-parameter }
  nParam := 0;
  moreParams := True;
  while moreParams do
  begin
    if CurTok.Kind <> tkIdent then Error('expected generic type parameter');
    if nParam >= MAX_TEMPLATE_PARAMS then
      Error('too many type parameters on generic routine ' + funcName);
    paramNames[nParam] := CurTok.SVal;
    Inc(nParam);
    Next;
    { An optional CONSTRAINT -- `<T: class>`, `<T: IInterface>`, `<T: TBase>`.
      pxx does not check constraints, so it is consumed and dropped; refusing to
      PARSE one turns an unchecked rule into a syntax error, which is the worse
      of the two answers and is what `expected '>' before ':'` on tgenfunc12
      was. The method path reads the same group through TokGenericParamGt, which
      skips a constraint for the same reason.

      The scan stops at a COMMA as well as at `>` now: with one parameter there
      was nothing after the constraint but the close, so `<T: class, S>` would
      have swallowed the rest of the list. }
    if CurTok.Kind = tkColon then
      while (CurTok.Kind <> tkGt) and (CurTok.Kind <> tkComma) and
            (CurTok.Kind <> tkEOF) do Next;
    moreParams := CurTok.Kind = tkComma;
    if moreParams then Next;
  end;
  Expect(tkGt, '>');
  { CurTok = '(' of param list, or ';' / ':' if no params }

  { The VALUE-parameter count, counted here because here is the one place the
    list is still in front of us as tokens and has not yet been buffered into
    the template pool.

    INDIVIDUAL PARAMETERS, NOT GROUPS -- both separators count. `(a, b: T)` is
    TWO and `(a: T; b: S)` is two as well; no `(` at all is 0. The first draft
    counted only `;` and answered 1 for `(aLeft, aRight: T)`, which is the
    number of type GROUPS and not the number Procs[].ParamCount holds -- so the
    "already emitted" guard below asked about a signature that did not exist,
    declined to match, and emitted the template a second time. It surfaced as
    `duplicate definition of 'Add_LongInt' with the same parameter types`, which
    is the compiler's own warning doing exactly the job it is there for.

    Depth-tracked, so a default value containing a call or a set literal cannot
    be miscounted: a separator only counts at depth 1. }
  nValParam := 0;
  if CurTok.Kind = tkLParen then
  begin
    nValParam := 1;
    j := TokPos - 1;   { index of the '(' CurTok is holding }
    depth := 0;
    while j < TokCount do
    begin
      if Tokens[j].Kind in [tkLParen, tkLBrack] then Inc(depth)
      else if Tokens[j].Kind in [tkRParen, tkRBrack] then
      begin
        Dec(depth);
        if depth = 0 then Break;
      end
      else if (depth = 1) and
              ((Tokens[j].Kind = tkSemicolon) or (Tokens[j].Kind = tkComma)) then
        Inc(nValParam);
      Inc(j);
    end;
  end;

  if GenericFuncCount >= MAX_GENERIC_FUNCS then Error('too many generic functions');
  gfi := GenericFuncCount;
  GenericFuncs[gfi].Name     := funcName;
  GenericFuncNParams[gfi]    := nParam;
  GenericFuncNValParams[gfi] := nValParam;
  for j := 0 to nParam - 1 do
    GenericFuncParams[gfi * MAX_TEMPLATE_PARAMS + j] := paramNames[j];
  GenericFuncs[gfi].IsFunc   := isFunc;
  GenericFuncIsDelphi[gfi]   := isDelphi;   { parallel array -- see its declaration }
  GenericFuncUnitIdx[gfi]    := CurrentUnitIdx;   { parallel array -- see its declaration }
  GenericFuncs[gfi].TokStart := TemplateTokenCount;
  GenericFuncs[gfi].TokCount := 0;
  { Where this body CAME from -- captured now for the same reason
    ParseGenericTemplateNamed captures it: at splice time the tokens have been
    copied into the pool and the origin index is gone. TokPos-1 is the token the
    header stopped on, which is in this routine's own file. }
  if (TokPos > 0) and (PasSrcOfTok(TokPos - 1) <> '') then
    GenericFuncSrcKey[gfi] := InternKey(PasSrcOfTok(TokPos - 1))
  else
    GenericFuncSrcKey[gfi] := -1;

  { Prepend synthetic 'function/procedure funcName' tokens into template buffer }
  TemplateTokens[TemplateTokenCount].IVal := 0;
  TemplateTokens[TemplateTokenCount].Line := 0;
  if isFunc then TemplateTokens[TemplateTokenCount].Kind := tkFunction
  else TemplateTokens[TemplateTokenCount].Kind := tkProcedure;
  TemplateTokens[TemplateTokenCount].SOffset := TokCharLen;
  TemplateTokens[TemplateTokenCount].SLen := 0;
  { SYNTHETIC: no source range exists, so the spelling channel stays empty and
    the window falls back to SOffset/SLen. }
  TemplateSrcOff[TemplateTokenCount] := 0;
  TemplateSrcLen[TemplateTokenCount] := 0;
  CaptureSyntheticTemplateDirs(TemplateTokenCount);
  Inc(TemplateTokenCount);
  GenericFuncs[gfi].TokCount := GenericFuncs[gfi].TokCount + 1;

  TemplateTokens[TemplateTokenCount].Kind := tkIdent;
  TemplateTokens[TemplateTokenCount].IVal := 0;
  TemplateTokens[TemplateTokenCount].Line := 0;
  TemplateTokens[TemplateTokenCount].SOffset := TokCharLen;
  TemplateTokens[TemplateTokenCount].SLen := Length(funcName);
  TemplateSrcOff[TemplateTokenCount] := 0;   { SYNTHETIC -- see above }
  TemplateSrcLen[TemplateTokenCount] := 0;
  CaptureSyntheticTemplateDirs(TemplateTokenCount);
  if not TokCharFits(TokCharLen + Length(funcName)) then Error('token char pool overflow');
  for j := 1 to Length(funcName) do
  begin
    TokChars[TokCharLen] := funcName[j];
    Inc(TokCharLen);
  end;
  Inc(TemplateTokenCount);
  GenericFuncs[gfi].TokCount := GenericFuncs[gfi].TokCount + 1;

  { Buffer remaining tokens: (A,B:T):T; begin...end; }
  { TokPos-1 = index of current token '(' in Tokens array }
  cur := TokPos - 1;
  while (cur < TokCount) and (Tokens[cur].Kind <> tkBegin) do Inc(cur);
  depth := 1; Inc(cur);
  while (cur < TokCount) and (depth > 0) do
  begin
    { Same opener set as GenericMethodBodyEnd -- see the note there. A generic
      FUNCTION's body has the same shapes as a method's.

      This used to be unverifiable BY CONSTRUCTION -- a `generic function` was
      rejected in both of a unit's sections, and those are the only places a
      short body can be mis-terminated. It has a positive control now
      (test_generic_body_end_counting, second output line), and the control is
      narrower than it looks: only a call from the PROGRAM BODY exposes a
      miscount. An IN-UNIT call does not, because the truncated template ends
      one `end` early and the specialization is spliced at exactly the position
      that leftover `end` occupies, so the two cancel and the routine parses
      correctly by accident.
      bug-p-a-generic-function-cannot-be-declared-in-a-unit }
    if Tokens[cur].Kind in [tkBegin, tkCase, tkTry, tkAsm] then Inc(depth)
    else if Tokens[cur].Kind = tkEnd then Dec(depth);
    Inc(cur);
  end;
  if (cur < TokCount) and (Tokens[cur].Kind = tkSemicolon) then Inc(cur);
  finalCur := cur;

  for cur := TokPos - 1 to finalCur - 1 do
  begin
    CaptureTemplateTokenFrom(cur);
    GenericFuncs[gfi].TokCount := GenericFuncs[gfi].TokCount + 1;
  end;

  Inc(GenericFuncCount);
  TokPos := finalCur;
  Next;
  SpecializeInlineGenericFuncUses(gfi);
end;

function GenRoutineHeaderAt(at: Integer): Boolean;
{ Tokens[at] is the name in `function Name<` or `function TFoo.Name<` }
begin
  GenRoutineHeaderAt := (at > 0) and
    ((Tokens[at - 1].Kind = tkFunction) or (Tokens[at - 1].Kind = tkProcedure) or
     ((at > 2) and (Tokens[at - 1].Kind = tkDot) and (Tokens[at - 2].Kind = tkIdent) and
      ((Tokens[at - 3].Kind = tkFunction) or (Tokens[at - 3].Kind = tkProcedure))));
end;

function GenMethodUseAt(i: Integer; var n: Integer): Boolean;
{ Tokens[i] is the name in `x.Name<A, B>`, `x.specialize Name<A>`, or, inside
  the class, `Name<A>(`. n = the number of type arguments. }
var g: Integer;
begin
  GenMethodUseAt := False;
  if (i < 1) or (i + 3 >= TokCount) then Exit;
  if (Tokens[i].Kind <> tkIdent) or (Tokens[i + 1].Kind <> tkLt) then Exit;
  g := GenUseGroupEnd(i + 1, n);
  if (g < 0) or GenRoutineHeaderAt(i) then Exit;
  if Tokens[i - 1].Kind = tkDot then GenMethodUseAt := True
  else if (Tokens[i - 1].Kind = tkIdent) and TokenCaseEqual(i - 1, 'specialize') then
    GenMethodUseAt := True
  else
    GenMethodUseAt := (g + 1 < TokCount) and (Tokens[g + 1].Kind = tkLParen);
end;

function GenUseEnclosing(i, n: Integer): Integer;
{ The name token of the generic routine around the use at i whose own parameter
  is one of the n arguments, -1 when they are all concrete. }
var h, a, q, gt: Integer; hit: Boolean;
begin
  GenUseEnclosing := -1;
  h := i - 1;
  while h > 0 do
  begin
    if (Tokens[h].Kind = tkIdent) and (Tokens[h + 1].Kind = tkLt) then
      if GenRoutineHeaderAt(h) then
      begin
        gt := TokGenericParamGt(h + 1);
        if (gt > 0) and (gt < i) then
        begin
          hit := False;
          for q := h + 2 to gt - 1 do
            if Tokens[q].Kind = tkIdent then
              for a := 0 to n - 1 do
                if CaseEqual(GetTokenStr(q), GetTokenStr(i + 2 + 2 * a)) then hit := True;
          if hit then
            if TokRoutineBodyEnd(gt) >= i then begin GenUseEnclosing := h; Exit; end;
        end;
      end;
    Dec(h);
  end;
end;

function GMSpecRow(const cls, meth, sfx: AnsiString): Integer;
var k: Integer;
begin
  GMSpecRow := -1;
  for k := 0 to GMSpecCount - 1 do
    if CaseEqual(GMSpecMeth[k], meth) and CaseEqual(GMSpecSfx[k], sfx) and
       CaseEqual(GMSpecCls[k], cls) then begin GMSpecRow := k; Exit; end;
end;

function AddGMSpec(const cls: AnsiString; useIdx, n, encHdr, encRow: Integer): Boolean;
{ Record what the use at useIdx asks of cls's method, its arguments read through
  specialization encRow of the generic method headed at encHdr (-1: as written).
  True when that is new. }
var q, p, np, k: Integer; nm, sfx: AnsiString; kd: TTokenKind;
begin
  AddGMSpec := False;
  if GMSpecCount >= MAX_GENERIC_METHOD_SPECS then Error('too many generic method specializations');
  k := GMSpecCount;
  if encHdr >= 0 then np := GenParamCount(encHdr + 1, TokGenericParamGt(encHdr + 1), True) else np := 0;
  sfx := '';
  for q := 0 to n - 1 do
  begin
    nm := GetTokenStr(useIdx + 2 + 2 * q);
    kd := Tokens[useIdx + 2 + 2 * q].Kind;
    for p := 0 to np - 1 do
      if CaseEqual(GMPar[p], GetTokenStr(useIdx + 2 + 2 * q)) then
      begin
        nm := GMSpecArg[encRow * MAX_TEMPLATE_PARAMS + p];
        kd := GMSpecKind[encRow * MAX_TEMPLATE_PARAMS + p];
      end;
    GMSpecArg[k * MAX_TEMPLATE_PARAMS + q] := nm;
    GMSpecKind[k * MAX_TEMPLATE_PARAMS + q] := kd;
    sfx := sfx + '_' + nm;
  end;
  if GMSpecRow(cls, GetTokenStr(useIdx), sfx) >= 0 then Exit;
  GMSpecCls[k] := cls;
  GMSpecMeth[k] := GetTokenStr(useIdx);
  GMSpecSfx[k] := sfx;
  GMSpecNArg[k] := n;
  Inc(GMSpecCount);
  AddGMSpec := True;
end;

function ClassDeclaresGenMethod(bodyFrom, bodyTo: Integer; const nm: AnsiString; n: Integer): Boolean;
var i: Integer;
begin
  ClassDeclaresGenMethod := False;
  for i := bodyFrom to bodyTo do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkLt) then
      if ((Tokens[i - 1].Kind = tkFunction) or (Tokens[i - 1].Kind = tkProcedure)) and
         TokenCaseEqual(i, nm) then
        if GenParamCount(i + 1, TokGenericParamGt(i + 1), False) = n then
        begin ClassDeclaresGenMethod := True; Exit; end;
end;

procedure CollectGenMethodSpecs(const cls: AnsiString; bodyFrom, bodyTo: Integer);
{ Every specialization the generic methods of cls are asked for, through the
  bodies of its other generic methods too: `Rev2<Integer>`, whose body calls
  `Rev<T>`, asks for `Rev<Integer>`.
  bug-p-a-generic-method-cannot-call-another-with-its-own-parameter }
const MAX_SITES = 512;
var site, siteN, siteEnc: array[0..MAX_SITES - 1] of Integer;
    i, n, k, r, cnt: Integer; more: Boolean;
begin
  cnt := 0;
  for i := 1 to TokCount - 4 do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkLt) then
      if GenMethodUseAt(i, n) then
        if ClassDeclaresGenMethod(bodyFrom, bodyTo, GetTokenStr(i), n) then
        begin
          if cnt >= MAX_SITES then Error('too many uses of the generic methods of ' + cls);
          site[cnt] := i; siteN[cnt] := n; siteEnc[cnt] := GenUseEnclosing(i, n);
          Inc(cnt);
        end;
  repeat
    more := False;
    for k := 0 to cnt - 1 do
      if siteEnc[k] < 0 then
      begin
        if AddGMSpec(cls, site[k], siteN[k], -1, -1) then more := True;
      end
      else
      begin
        r := 0;
        while r < GMSpecCount do
        begin
          if CaseEqual(GMSpecMeth[r], GetTokenStr(siteEnc[k])) and
             (GMSpecNArg[r] = GenParamCount(siteEnc[k] + 1, TokGenericParamGt(siteEnc[k] + 1), False)) and
             (Tokens[siteEnc[k] - 1].Kind = tkDot) and CaseEqual(GMSpecCls[r], GetTokenStr(siteEnc[k] - 2)) then
            if AddGMSpec(cls, site[k], siteN[k], siteEnc[k], r) then more := True;
          Inc(r);
        end;
      end;
  until not more;
end;

procedure RenameGenUses(const cls: AnsiString; at, count: Integer);
{ `Rev<Integer>` in the bodies just spliced at `at` names the method Rev_Integer }
var i, n, g: Integer; sn: AnsiString;
begin
  i := at + count - 1;
  while i >= at do
  begin
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkLt) then
      if GenMethodUseAt(i, n) then
        if GMSpecRow(cls, GetTokenStr(i), GenUseSuffix(i + 1, n)) >= 0 then
        begin
          sn := GetTokenStr(i) + GenUseSuffix(i + 1, n);
          g := GenUseGroupEnd(i + 1, n);
          Tokens[i].SOffset := TokCharsAppend(sn);
          Tokens[i].SLen := Length(sn);
          TokSrcOff[i] := 0;
          TokSrcLen[i] := 0;
          RemoveTokens(i + 1, g - i);
          if (Tokens[i - 1].Kind = tkIdent) and TokenCaseEqual(i - 1, 'specialize') then
          begin
            RemoveTokens(i - 1, 1);
            Dec(i);
          end;
        end;
    Dec(i);
  end;
end;

procedure ExpandGenericMethodOf(const cls: AnsiString; startIdx, ltIdx: Integer; prereqsOnly: Boolean);
{ A generic METHOD, rewritten in the token stream into one ORDINARY method per
  concrete type argument the program actually uses -- before the class-body
  parser sees any of it.

  Three halves, two surfaces each:

    declaration   TTest = class [generic] [class] function Add<T>(..): T; end;
    definition            [generic] [class] function TTest.Add<T>(..): T; ..
    use                   t.specialize Add<LongInt>(..)  /  t.Add<LongInt>(..)

  Afterwards the stream says `function Add_LongInt(..): LongInt;`,
  `function TTest.Add_LongInt(..)` and `t.Add_LongInt(..)`, which is ordinary
  Pascal every path below already handles. That is the point: a generic method
  is not a new KIND of member, it is a member the program spells once and means
  several times, so normalising it here is what keeps the class parser, the
  method registrar, the VMT builder and the call path from each growing an arm.
  devdocs/dev/normalise-dont-special-case.md

  WHY THE USE SITES DECIDE. A generic routine has no code until something asks
  for a type, so the set of methods to emit is a property of the whole token
  stream, not of the declaration -- the same sweep-then-emit shape
  SpecializeInlineGenericFuncUses uses for the free routine, with the same
  consequence: a type argument nothing asks for emits nothing, and an unused
  generic method's body is never type-checked.

  SCOPE, AND IT IS A MEASURED LIMIT NOT A STYLISTIC ONE. Every edit here is at
  or above the class body and the caller re-reads from `startIdx`. A use sitting
  BELOW the declaration -- which is what a program calling a USED UNIT's generic
  method looks like, since a unit's tokens are appended after the program's --
  would need TokPos and every recorded DeclItem span moved with it, and
  AdjustPass2Spans is a no-op outside the body pass. So that shape is left
  entirely alone and still reports the old parse error rather than being half
  rewritten. tgenfunc7 and tgenfunc9 are that shape and stay skipped.
  feature-p-generic-routines-in-a-class-body-and-in-delphi-spelling

  prereqsOnly edits nothing: it queues, as nested specializations, every
  `TList<T>` the signature or body of a specialization names, so that they are
  declared ahead of the class.
  bug-p-a-generic-routine-cannot-name-another-generic-of-its-parameter }
const MAX_GM_USES  = 128;
var
  mname, sn, sfx: AnsiString;
  gtIdx, declEnd, i, j, k, n, u, q, gEnd, nSpec, nUse, removeFrom: Integer;
  implStart, implNameIdx, implGt, implEnd, implRemove: Integer;
  declTS, declTC, implTS, implTC: Integer;
  useName: array[0..MAX_GM_USES-1] of Integer;
  useKw: array[0..MAX_GM_USES-1] of Boolean;
  useSfx: array[0..MAX_GM_USES-1] of AnsiString;
  own: Boolean;
begin
  mname := GetTokenStr(ltIdx - 1);
  gtIdx := TokGenericParamGt(ltIdx);
  if gtIdx < 0 then Error('unterminated type parameter list on ' + mname);
  if Tokens[ltIdx + 1].Kind <> tkIdent then Error('expected generic type parameter');
  GMNPar := GenParamCount(ltIdx, gtIdx, True);
  declEnd := TokHeaderSemi(gtIdx);
  if declEnd < 0 then Error('unterminated declaration of ' + mname);
  { its directives belong to it: `static;` stayed behind when nothing called the
    method, and was read as a field; of two instances only one was static.
    bug-p-an-unused-generic-static-method-is-refused }
  while (declEnd + 2 < TokCount) and (Tokens[declEnd + 2].Kind = tkSemicolon) and
        (TokenCaseEqual(declEnd + 1, 'static') or TokenCaseEqual(declEnd + 1, 'inline') or
         (Tokens[declEnd + 1].Kind = tkOverload) or TokenCaseEqual(declEnd + 1, 'reintroduce') or
         TokenCaseEqual(declEnd + 1, 'cdecl') or TokenCaseEqual(declEnd + 1, 'stdcall') or
         TokenCaseEqual(declEnd + 1, 'register') or TokenCaseEqual(declEnd + 1, 'deprecated')) do
    Inc(declEnd, 2);

  { The DEFINITION, found by its own spelling: the class body is parsed before
    any table knows the implementation exists. }
  implStart := -1; implNameIdx := -1;
  j := declEnd + 1;
  while (j + 4 < TokCount) and (implStart < 0) do
  begin
    i := j;
    if (Tokens[i].Kind = tkIdent) and TokenCaseEqual(i, 'generic') then Inc(i);
    if Tokens[i].Kind = tkClass then Inc(i);
    if ((Tokens[i].Kind = tkFunction) or (Tokens[i].Kind = tkProcedure)) and
       (i + 4 < TokCount) and
       (Tokens[i + 1].Kind = tkIdent) and TokenCaseEqual(i + 1, cls) and
       (Tokens[i + 2].Kind = tkDot) and
       (Tokens[i + 3].Kind = tkIdent) and TokenCaseEqual(i + 3, mname) and
       (Tokens[i + 4].Kind = tkLt) and
       (GenParamCount(i + 4, TokGenericParamGt(i + 4), False) = GMNPar) then
    begin
      implStart := i;
      if (i > 0) and (Tokens[i - 1].Kind = tkClass) then implStart := i - 1;
      implNameIdx := i + 3;
    end;
    Inc(j);
  end;
  if (implStart < 0) and prereqsOnly then Exit;
  if implStart < 0 then
    Error('no definition found for generic method ' + cls + '.' + mname);
  implGt := TokGenericParamGt(implNameIdx + 1);
  if implGt < 0 then Error('unterminated type parameter list on ' + cls + '.' + mname);
  implEnd := TokRoutineBodyEnd(implGt);
  if implEnd < 0 then Error('unterminated body of ' + cls + '.' + mname);

  { The USES. `.`-prefixed, so a free routine of the same name is not swept up.
    A DEFINITION header is `.`-prefixed too -- `function TTest.Add<T>` -- and is
    excluded by the shape that makes it a definition: an ident and a
    `function`/`procedure` behind the dot. Excluding only THIS method's own
    header by index was the first spelling and it was not enough: a SECOND class
    declaring a method of the same name has a header of exactly the same shape,
    so `function TDelphi.Add<T>` was read as a use of `TObjFpc.Add` with the
    concrete type `T`, and the expansion emitted `Add_T` -- `unknown type: T`,
    reported on the definition, from a defect in the sweep. }
  nSpec := 0; nUse := 0; k := 0;
  i := 1;
  while i + 3 < TokCount do
  begin
    if (Tokens[i].Kind = tkIdent) and TokenCaseEqual(i, mname) and (Tokens[i + 1].Kind = tkLt) then
      if GenMethodUseAt(i, n) then
        if (n = GMNPar) and (GenUseEnclosing(i, n) < 0) then
        begin
          if nUse >= MAX_GM_USES then Error('too many uses of generic method ' + mname);
          sfx := GenUseSuffix(i + 1, GMNPar);
          useName[nUse] := i;
          useKw[nUse]   := (Tokens[i - 1].Kind = tkIdent) and TokenCaseEqual(i - 1, 'specialize');
          useSfx[nUse]  := sfx;
          Inc(nUse);
        end;
    Inc(i);
  end;

  { CollectGenMethodSpecs recorded what this class is asked for. A USE SITE
    NAMES A METHOD, NOT A CLASS: when two classes declare a generic method of
    one name, the first expansion rewrites the uses of both, and the second
    finds none of its own and takes every class's. That emits methods nobody
    calls, which is dead code; not emitting one is a program that does not
    compile. }
  own := False;
  for k := 0 to GMSpecCount - 1 do
    if CaseEqual(GMSpecMeth[k], mname) and (GMSpecNArg[k] = GMNPar) and
       CaseEqual(GMSpecCls[k], cls) then own := True;
  for k := 0 to GMSpecCount - 1 do
    if CaseEqual(GMSpecMeth[k], mname) and (GMSpecNArg[k] = GMNPar) and
       (CaseEqual(GMSpecCls[k], cls) or not own) then
    begin
      n := 0;
      while (n < nSpec) and not CaseEqual(GMSfx[n], GMSpecSfx[k]) do Inc(n);
      if n < nSpec then Continue;
      if nSpec >= MAX_GM_SPECS then Error('too many specializations of ' + mname);
      GMSfx[nSpec] := GMSpecSfx[k];
      for q := 0 to GMNPar - 1 do
      begin
        GMArg[nSpec * MAX_TEMPLATE_PARAMS + q]  := GMSpecArg[k * MAX_TEMPLATE_PARAMS + q];
        GMKind[nSpec * MAX_TEMPLATE_PARAMS + q] := GMSpecKind[k * MAX_TEMPLATE_PARAMS + q];
      end;
      Inc(nSpec);
    end;
  if (nSpec = 0) and prereqsOnly then Exit;
  if nSpec = 0 then
  begin
    { NOTHING ASKS FOR IT -- SO EMIT NOTHING, WHICH MEANS ERASING THE
      DECLARATION AND NOT MERELY DECLINING TO EXPAND IT.

      "A type argument nothing asks for emits nothing" (see WHY THE USE SITES
      DECIDE, above) was implemented as Exit, and Exit leaves `generic function
      Add<T>` sitting in the stream for the class-body parser, which reads it as
      an ordinary member and dies on the `<`. So emitting nothing cost the whole
      compilation: a unit declaring a generic method its own code never calls
      could not be compiled AT ALL, standalone, with no use site anywhere and no
      uses clause involved -- and neither could a PROGRAM that declares one and
      does not call it. The generic FREE routine, built on the same
      uses-decide design, compiles both shapes; the method did not.
      feature-p-a-generic-method-cannot-be-used-from-across-a-uses-clause

      Removing both halves is what the expansion below does anyway before it
      splices; with no specializations there is simply nothing to splice back,
      and the same descending order applies -- the definition first, so removing
      the declaration cannot shift indices the definition still needs.

      This does NOT make a cross-unit USE work, and does not change its
      diagnostic either -- measured, because the guess that it would was wrong.
      The sweep scans the WHOLE token stream, so a use in the importing program
      IS found even though it sits at a lower index; nSpec is therefore >= 1,
      this block is never reached, and the SCOPE Exit further down still leaves
      the declaration in place and still reports it. Zero uses and a
      below-the-declaration use are two different Exits that produced one
      identical error message; only the first is fixed here. }
    implRemove := GenericKwAt(implStart);
    RemoveTokens(implRemove, implEnd - implRemove + 1);
    removeFrom := GenericKwAt(startIdx);
    RemoveTokens(removeFrom, declEnd - removeFrom + 1);
    TokPos := removeFrom;
    Next;
    Exit;
  end;

  { Every edit must be at or above the class body -- see SCOPE above -- and
    that is a statement about THIS construct, not about the whole stream.

    A use BELOW startIdx is the importing program's: `t.specialize Add<Integer>`
    in a program body, which sits behind the unit's tokens in Tokens[] while
    being ahead of it in scope. Rewriting it HERE would shift startIdx and every
    index this expansion still needs, so it is left in place and swept at the
    end of the uses clause instead -- SpecializeImportedGenericMethodUses, the
    same window and the same reason as the free routine's
    SpecializeImportedGenericFuncUses. The DECLARATION and the DEFINITION are
    both above that point, so they expand here and now, and by the time the
    deferred sweep runs the class already HAS its Add_Integer member.

    A use BETWEEN the two is rewritten like one behind them, and moves the
    definition down; one inside the definition goes with it. }

  { Capture both halves as templates WITHOUT their `<T>` groups: the
    substitution engine renames the template name and every occurrence of the
    parameter, and a group left behind comes out as `Add_LongInt<LongInt>`. }
  { CAPTURE FROM THE SAME TOKEN THE REMOVAL WILL START AT, minus `generic`.
    Capturing from startIdx while removing from GenericKwAt(startIdx) drops
    whatever sits between them -- which is exactly the `class` keyword -- so the
    two indices have to be the same one. `generic` is the only token skipped:
    it is what makes the header generic, and the splice is not. }
  declTS := TemplateTokenCount;
  for i := GenericKwAt(startIdx) to ltIdx - 1 do
    if not IsGenericKwTok(i) then CaptureTemplateTokenFrom(i);
  for i := gtIdx + 1 to declEnd do CaptureTemplateTokenFrom(i);
  declTC := TemplateTokenCount - declTS;

  implTS := TemplateTokenCount;
  for i := GenericKwAt(implStart) to implNameIdx do
    if not IsGenericKwTok(i) then CaptureTemplateTokenFrom(i);
  for i := implGt + 1 to implEnd do CaptureTemplateTokenFrom(i);
  implTC := TemplateTokenCount - implTS;

  if prereqsOnly then
  begin
    for k := 0 to nSpec - 1 do
    begin
      SetGenericRoutineSubs(mname, k);
      ScanRangeForNestedSpecs(declTS, declTC, mname + GMSfx[k]);
      ScanRangeForNestedSpecs(implTS, implTC, mname + GMSfx[k]);
    end;
    TemplateTokenCount := declTS;
    Exit;
  end;

  { Descending, so no edit invalidates an index a later edit still needs. }
  u := nUse - 1;
  while u >= 0 do
  begin
    if (useName[u] < startIdx) or ((useName[u] >= implStart) and (useName[u] <= implEnd)) then
    begin
      { Deferred -- see the note on the guard above. Left EXACTLY as written, so
        the later sweep finds it by the same spelling this one did. }
      Dec(u);
      Continue;
    end;
    sn := mname + useSfx[u];
    Tokens[useName[u]].Kind := tkIdent;
    Tokens[useName[u]].IVal := 0;
    Tokens[useName[u]].SOffset := TokCharsAppend(sn);
    Tokens[useName[u]].SLen := Length(sn);
    { The token now SAYS something else, so its source span no longer describes
      it. Left behind, the `near:` window prints the original `Add` while the
      token is `Add_Integer` -- a diagnostic naming an identifier that is no
      longer there, which is the exact failure TokSrcOff/TokSrcLen exist to fix
      and which SpecializeToBuffer already clears for every token it rewrites. }
    TokSrcOff[useName[u]] := 0;
    TokSrcLen[useName[u]] := 0;
    RemoveTokens(useName[u] + 1, 1 + 2 * GMNPar);      { `<` A, B `>` }
    if useKw[u] then RemoveTokens(useName[u] - 1, 1);  { the `specialize` keyword }
    if useName[u] < implStart then
    begin
      n := 1 + 2 * GMNPar + Ord(useKw[u]);
      implStart := implStart - n;
      implEnd := implEnd - n;
    end;
    Dec(u);
  end;

  implRemove := GenericKwAt(implStart);
  RemoveTokens(implRemove, implEnd - implRemove + 1);
  k := nSpec - 1;
  while k >= 0 do
  begin
    SetGenericRoutineSubs(mname, k);
    n := SpecializeStreamAt(implTS, implTC, mname + GMSfx[k], implRemove);
    if n < 0 then Error('generic method splice');
    RenameGenUses(cls, implRemove, n);
    Dec(k);
  end;

  removeFrom := GenericKwAt(startIdx);
  RemoveTokens(removeFrom, declEnd - removeFrom + 1);
  k := nSpec - 1;
  while k >= 0 do
  begin
    SetGenericRoutineSubs(mname, k);
    n := SpecializeStreamAt(declTS, declTC, mname + GMSfx[k], removeFrom);
    if n < 0 then Error('generic method splice');
    Dec(k);
  end;

  { Re-read the member from the first token just written. }
  TokPos := removeFrom;
  Next;
end;

procedure ExpandGenericMethod(startIdx, ltIdx: Integer);
begin
  if ParsingClassBodyCi < 0 then Error('a generic method outside a class body');
  ExpandGenericMethodOf(GetTokenStrFromRaw(UClsNOff[ParsingClassBodyCi], UClsNLen[ParsingClassBodyCi]),
                        startIdx, ltIdx, False);
end;

function EmitQueuedNestedSpecs(at: Integer; needsTypeKeyword: Boolean): Boolean;
{ Declare the queued nested specializations at `at`, each once. }
var k, nIns: Integer;
begin
  BeginPrereqs;
  for k := 0 to NSpecCount - 1 do
    if not LateSpecEmittedName(NSpecName[k]) then
    begin
      EmitSpecDecl(NSpecName[k], NSpecTmpl[k], k * MAX_TEMPLATE_PARAMS, NSpecNArg[k]);
      if LateSpecEmittedCount < MAX_SPECIALIZATIONS then
      begin
        LateSpecEmitted[LateSpecEmittedCount] := NSpecName[k];
        Inc(LateSpecEmittedCount);
      end;
    end;
  NSpecCount := 0;
  FlushPrereqs(at, needsTypeKeyword, nIns);
  EmitQueuedNestedSpecs := nIns > 0;
end;

function DeclareGenMethodPrereqs(nameIdx: Integer): Boolean;
{ nameIdx is the name of a `TFoo = class` in a type section. Declares ahead of it
  the generic types its generic methods will need; True when it did, and the
  section has to go on from nameIdx again. }
var i, lt, dEnd: Integer;
begin
  DeclareGenMethodPrereqs := False;
  dEnd := DGenDeclEnd(nameIdx);
  i := nameIdx + 3;
  while (i < dEnd) and not ((Tokens[i].Kind = tkLt) and (Tokens[i - 1].Kind = tkIdent) and
        ((Tokens[i - 2].Kind = tkFunction) or (Tokens[i - 2].Kind = tkProcedure))) do Inc(i);
  if i >= dEnd then Exit;
  CollectGenMethodSpecs(GetTokenStr(nameIdx), nameIdx + 3, dEnd);
  NSpecCount := 0;
  i := nameIdx + 3;
  while i < dEnd do
  begin
    if ((Tokens[i].Kind = tkFunction) or (Tokens[i].Kind = tkProcedure)) and
       (Tokens[i + 1].Kind = tkIdent) and (Tokens[i + 2].Kind = tkLt) then
    begin
      lt := i + 2;
      if Tokens[i - 1].Kind = tkClass then
        ExpandGenericMethodOf(GetTokenStr(nameIdx), i - 1, lt, True)
      else
        ExpandGenericMethodOf(GetTokenStr(nameIdx), i, lt, True);
      i := lt;
    end;
    Inc(i);
  end;
  if NSpecCount > 0 then DeclareGenMethodPrereqs := EmitQueuedNestedSpecs(nameIdx, False);
end;

procedure SpecializeImportedGenericMethodUses;
{ Rewrite every REMAINING `recv.Add<Integer>` / `recv.specialize Add<Integer>`
  into `recv.Add_Integer`, once, at the end of a uses clause.

  The METHOD half of SpecializeImportedGenericFuncUses, at the same site and for
  the same geometry: a unit's tokens are appended AFTER the importing program's,
  so a program body calling a unit-declared generic method sits BEHIND the
  declaration in Tokens[] while being ahead of it in scope. ExpandGenericMethod
  runs while the unit's class body is parsed, and at that moment those use sites
  are behind TokPos, where RemoveTokens would invalidate TokPos and every
  DeclItem span already recorded. So it deliberately leaves them, and this is
  the point where they are ahead again.

  IT REWRITES ONLY, AND EMITS NOTHING -- which is what makes it small. The
  expansion has already spliced `function Add_Integer` into the class body and
  `function TTest.Add_Integer` into the unit's implementation, because both of
  those are ABOVE the class body and were always safe to edit. The class does
  not have to gain a member after ParseTypeSection closed it; it gained the
  member at declaration time, from a specialization set the sweep could already
  see, and only the CALL was left spelled generically.

  The set is read back from GMSpec*, which ExpandGenericMethod maintains by NAME
  for its own two-classes-one-name case. A name is the only thing a use site
  offers -- the token stream cannot say what type the receiver has -- so a use
  of another class's like-named method is rewritten too, which is exactly the
  over-approximation that entry documents: both classes get a method per type
  argument either was asked for.

  AHEAD OF TokPos ONLY, and that bound is load-bearing rather than an
  optimisation. This runs at the end of EVERY uses clause, including a clause
  INSIDE an imported unit -- and when unit B's own `uses A` finishes, the
  importing program's body lies at LOWER indices. Sweeping the whole stream
  there removes tokens behind TokPos, which shifts TokPos itself: measured as
  `expected ':' before ';'` in the middle of a `var` section three lines further
  on, a diagnostic with nothing whatever to do with generics.

  Nothing is lost by stopping at TokPos. A use behind this point is ahead of
  some LATER uses clause -- the importing file's own -- and is rewritten there;
  the program's body is ahead of the program's own clause, which is the last one
  to run. Same window as SpecializeInlineGenericFuncUses, which scans forward
  from the template for the same reason.

  Descending, so a removal cannot invalidate an index still to be visited. }
var i, k, n: Integer;
    nm, sn: AnsiString;
    kwAt: Boolean;
begin
  if GMSpecCount = 0 then Exit;
  i := TokCount - 4;
  while i >= TokPos do
  begin
    if (Tokens[i].Kind = tkIdent) and
       (Tokens[i + 1].Kind = tkLt) and
       (GenUseGroupEnd(i + 1, n) >= 0) and
       not ((i >= 3) and (Tokens[i - 1].Kind = tkDot) and
            (Tokens[i - 2].Kind = tkIdent) and
            ((Tokens[i - 3].Kind = tkFunction) or
             (Tokens[i - 3].Kind = tkProcedure))) then
    begin
      { `.`-prefixed, so a free routine of the same name is not swept up; the
        excluded shape above is a DEFINITION header, which is dot-prefixed too. }
      kwAt := (i >= 2) and (Tokens[i - 1].Kind = tkIdent) and
              TokenCaseEqual(i - 1, 'specialize') and
              (Tokens[i - 2].Kind = tkDot);
      if (Tokens[i - 1].Kind = tkDot) or kwAt then
      begin
        nm := GetTokenStr(i);
        sn := GenUseSuffix(i + 1, n);
        k := 0;
        while k < GMSpecCount do
        begin
          if CaseEqual(GMSpecMeth[k], nm) and
             (GMSpecNArg[k] = n) and CaseEqual(GMSpecSfx[k], sn) then
          begin
            sn := nm + GMSpecSfx[k];
            Tokens[i].Kind := tkIdent;
            Tokens[i].IVal := 0;
            Tokens[i].SOffset := TokCharsAppend(sn);
            Tokens[i].SLen := Length(sn);
            { The token now SAYS something else, so its source span no longer
              describes it -- same clearing the in-place rewrite does. }
            TokSrcOff[i] := 0;
            TokSrcLen[i] := 0;
            RemoveTokens(i + 1, 1 + 2 * n);         { `<` A, B `>` }
            if kwAt then RemoveTokens(i - 1, 1);    { the `specialize` keyword }
            Break;
          end;
          Inc(k);
        end;
      end;
    end;
    Dec(i);
  end;
end;

{ Parses: specialize Max<Integer> as MaxInt;
  Called when CurTok = tkIdent('specialize') at top level }
procedure ParseTopLevelSpecialize;
var templateName, specName: AnsiString;
    concreteNames: array[0..MAX_TEMPLATE_PARAMS-1] of AnsiString;
    concreteKinds: array[0..MAX_TEMPLATE_PARAMS-1] of TTokenKind;
    nArg, gfi, i, q: Integer; moreArgs: Boolean;
begin
  Next; { consume 'specialize' }
  if CurTok.Kind <> tkIdent then Error('expected generic function name after specialize');
  templateName := CurTok.SVal; Next;

  Expect(tkLt, '<');
  { The argument LIST. One argument was the only accepted shape here, matching
    the one type parameter the routine could declare; both limits were the same
    single field. IsConcreteTypeArgKind is the shared predicate the two other
    argument scanners use -- it replaces the five-way test written out here,
    which had drifted from it (it did not accept every kind they did).
    bug-p-a-generic-routine-supports-exactly-one-type-parameter }
  nArg := 0;
  moreArgs := True;
  while moreArgs do
  begin
    if not IsConcreteTypeArgKind(CurTok.Kind) then
      Error('expected concrete type in specialize');
    if nArg >= MAX_TEMPLATE_PARAMS then
      Error('too many type arguments in specialize ' + templateName);
    concreteNames[nArg] := CurTok.SVal;
    concreteKinds[nArg] := CurTok.Kind;
    Inc(nArg);
    Next;
    moreArgs := CurTok.Kind = tkComma;
    if moreArgs then Next;
  end;
  Expect(tkGt, '>');

  { Optional 'as Name' }
  if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'as') then
  begin
    Next;
    if CurTok.Kind <> tkIdent then Error('expected name after as');
    specName := CurTok.SVal; Next;
  end
  else
  begin
    { Auto-generate: Max_Integer, or Pair_Integer_string for a list }
    specName := templateName;
    for q := 0 to nArg - 1 do
    begin
      AppendChar(specName, '_');
      i := 1;
      while i <= Length(concreteNames[q]) do
      begin AppendChar(specName, concreteNames[q][i]); Inc(i); end;
    end;
  end;
  { CurTok = ';' — do NOT Eat here. Insert at TokPos (after ';') so that
    after ParseSubroutine finishes its own 'end;', CurTok lands on the next
    top-level token (next specialize/begin/etc.) rather than skipping it. }

  gfi := FindGenericFunc(templateName);
  if gfi < 0 then Error('generic function ' + templateName + ' not found');

  if nArg <> GenericFuncNParams[gfi] then
    Error('generic routine ' + templateName + ' takes a different number of type arguments');
  SpecializeTemplateName := GenericFuncs[gfi].Name;
  SpecSubCount := nArg;
  for q := 0 to nArg - 1 do
  begin
    SpecSubNames[q]  := GenericFuncParams[gfi * MAX_TEMPLATE_PARAMS + q];
    SpecSubValues[q] := concreteNames[q];
    SpecSubKinds[q]  := concreteKinds[q];
  end;
  NoteGFSpecBodyUnit(specName, GenericFuncUnitIdx[gfi]);
  SpecializeStream(GenericFuncs[gfi].TokStart, GenericFuncs[gfi].TokCount, specName);
  Next;
  ParseSubroutine;
end;
