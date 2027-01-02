{ SPDX-License-Identifier: MPL-2.0 }

{ ===== Error ===== }

{ The token character pool holds need characters: grown by half (at least
  TOKCHAR_INIT) up to TOKCHAR_CAP. False past the ceiling; the caller reports
  its own overflow. Growth moves the pool: nothing keeps a pointer into it
  across an append (offsets only). }
function TokCharFits(need: Int64): Boolean;
var n: Int64;
begin
  Result := need <= Length(TokChars);
  if Result then Exit;
  if need > TOKCHAR_CAP then Exit;
  n := Length(TokChars) + Length(TokChars) div 2;
  if n < TOKCHAR_INIT then n := TOKCHAR_INIT;
  if n < need then n := need;
  if n > TOKCHAR_CAP then n := TOKCHAR_CAP;
  SetLength(TokChars, n);
  Result := True;
end;

procedure WriteTokenContext; forward;   { body sits after GetTokenStrFromRaw, which it uses }

procedure WriteDiagSourceFile; forward;   { body sits after PasSrcOfTok is reachable; see below }

{ `packed array` is `array`, in every place a type can stand. bitpacked is not:
  RefuseBitPackedArray. bug-p-a-packed-array-type-is-refused }
procedure DropPackedBeforeArray;
begin
  if (CurTok.Kind = tkArray) and (TokCount > 0) then
    if (Tokens[TokCount - 1].Kind = tkPacked) and (Tokens[TokCount - 1].SLen = 6) then Dec(TokCount);
end;

procedure LexOne(var tokStart: Integer); forward;   { body is in paslexer.inc, which is
  included right after this file. LexAppend below is SHARED -- pylexer.inc, symtab.inc and
  pasparser_proc.inc all call it -- so it could not follow the Pascal lexer out, and it is
  the one routine here that calls into it. This forward is the whole cost of the split. }

{ ===== The error routines: TWO axes, TWO helpers, four entry points =====

  The axes are independent, which is why there are four names and not one:

    WHERE THE LINE COMES FROM   the current token (the parser is there) vs an
                                AST node's recorded line (an IR-lowering check
                                runs long after the parser reached EOF, so
                                CurTok.Line and the `near:` window would both
                                point at the end of the program and actively
                                mislead)
    WHAT HAPPENS AFTERWARDS     halt, or count and return

  Everything else -- the wording, the optional `(ident)` suffix, clearing
  ErrorIdent, the `in:` line, the `near:` window, the MAX_REPORTED_ERRORS cap --
  is shared, and is shared HERE rather than copied into each of the four.

  It was copied into each of the four. ErrorPrint's comment claimed to be "the
  one place a diagnostic is formatted" while ErrorAt and then ErrorAtRecover
  each carried their own copy of the ident-parens logic, and the cap was written
  out twice. Three copies of one five-line rule is the shape
  devdocs/dev/normalise-dont-special-case.md names, and the third copy arrived
  the moment a fourth entry point was needed -- which is the argument for
  deleting the pattern rather than auditing it.
  feature-a-error-does-not-halt-so-a-parse-can-be-speculative }

procedure ErrorPrintAt(line: Integer; const msg: AnsiString; withContext: Boolean);
{ THE one place a diagnostic is worded. `withContext` is False for a check that
  runs after the parse: the `in:` path and the `near:` window are both read off
  the LEXER's current position, which by then is EOF. }
begin
  { ErrorIdent names the symbol the diagnostic is about; when there is none, the
    old unconditional parens printed a bare "()" that reads like an empty format
    slot (bug-overload-mismatch-dumps-internals-to-stdout). }
  if ErrorIdent <> '' then
    writeln('pascal26:', line, ': error: ', msg, ' (', ErrorIdent, ')')
  else
    writeln('pascal26:', line, ': error: ', msg);
  if withContext then
  begin
    WriteDiagSourceFile;
    WriteTokenContext;
  end;
  { cleared, because a RECOVERED diagnostic is followed by more of them: a stale
    ident would be re-printed beside the next message, naming the wrong symbol. }
  ErrorIdent := '';
end;

procedure ErrorPrint(const msg: AnsiString);
{ The parser-position form of the above, kept as its own name because that is
  what the ~600 Error() sites read as. }
begin
  ErrorPrintAt(CurTok.Line, msg, True);
end;

procedure CountRecoveredError;
{ The tail every recovering diagnostic shares: count it, and stop once the file
  is producing noise rather than information. Past a handful of errors a
  cascading file is not telling the user anything more. }
begin
  Inc(ErrCount);
  if ErrCount >= MAX_REPORTED_ERRORS then
  begin
    writeln('pascal26: too many errors, stopping');
    Halt(1);
  end;
end;

procedure Error(const msg: AnsiString);
begin
  ErrorPrint(msg);
  Halt(1);
end;

procedure ErrorRecover(const msg: AnsiString);
{ A diagnostic the caller can CARRY ON past: it is reported and counted, and the
  parse continues so the next independent mistake in the file is found too. The
  caller owes the parse a well-formed stand-in for whatever failed (see
  PoisonSym in pasparser_lval.inc) -- returning here with a -1 symbol index or
  an unset Result node just moves the crash.

  Only ever a SEMANTIC failure over a well-formed token stream (a name that does
  not resolve). A syntax error still halts: past one, the parser's position is
  no longer meaningful and every later message is noise.

  ErrCount is checked once, after the parse, and no output is written when it is
  nonzero -- so nothing downstream ever sees a poisoned symbol. }
begin
  ErrorPrint(msg);
  CountRecoveredError;
end;

procedure ErrorAt(line: Integer; const msg: AnsiString);
{ Fatal error for a site the CURRENT TOKEN is nowhere near -- an IR-lowering
  check. See the `withContext` note on ErrorPrintAt.

  PREFER ErrorAtTok WHERE A NODE IS IN HAND: this form can print a line and
  nothing else, so a diagnostic from inside a `uses`d unit gives a bare
  `pascal26:18:` and the reader supplies the file they invoked. }
begin
  ErrorPrintAt(line, msg, False);
  Halt(1);
end;

procedure WriteDiagSourceFileOfTok(tok: Integer);
{ The `in:` line for a diagnostic that knows a TOKEN but is not standing on it.

  WriteDiagSourceFile reads the LEXER's position, which after the parse is at
  EOF inside the builtin units -- so for a post-parse check it names a file the
  author never wrote, which is the failure ErrorNoPos's header records two
  agents losing time to. Suppressing it was therefore right GIVEN A LINE AND
  NOTHING ELSE, and this routine is what makes the `else` available: handed the
  node's own token, PasSrcOfTok answers from PasSrcRange*, the same table the
  3119 Error( sites already print a correct `in:` from for a used unit.

  IT IS NOT ASTFile, AND THAT IS THE POINT -- MEASURED 2026-09-11. ASTFile is a
  DWARF file id, and paslexer.inc's LexMarkDbgLines guard DELIBERATELY gives a
  `uses`d Pascal unit none because the RTL would swamp the line table, so
  ASTFile is 0 for exactly the nodes corpus work is made of: probed at the
  assignment check, `astfile=0 dbgfiles=0` with AND without -g. A fix reading
  ASTFile would have printed nothing and looked implemented.

  `near:` stays suppressed and is not an oversight: that window is a run of
  tokens around the LEXER's cursor, and moving it to an arbitrary token would
  print a window the parse never stood in.

  Empty path, or the main file, prints nothing -- the same two silences
  WriteDiagSourceFile keeps, so a main-file diagnostic does not grow a line
  saying what the reader already typed. }
var path: AnsiString;
begin
  if (tok < 0) or (tok >= TokCount) then Exit;
  path := PasSrcOfTok(tok);
  if (path <> '') and (path <> DbgSrcName) then
    writeln('  in: ', path);
end;

procedure ErrorAtTok(line, tok: Integer; const msg: AnsiString);
{ ErrorAt plus the node's token, so the `in:` line can be printed. }
begin
  ErrorPrintAt(line, msg, False);
  WriteDiagSourceFileOfTok(tok);
  Halt(1);
end;

procedure ErrorNoPos(const msg: AnsiString);
{ A WHOLE-PROGRAM diagnostic: one that is true of the output as a unit and has
  no source position at all. Every check in `elfwriter.inc` is one of these,
  because the writer runs after the parse has finished.

  Plain `Error` was wrong for them in a way that reads as CORRECT, which is why
  it survived: `ErrorPrint` passes withContext=True, so the `in:` path and the
  `near:` window are read off the LEXER's position -- and at that point the
  lexer is standing wherever it stopped, which is inside the last builtin unit
  it parsed. So `--emit-obj` on a plain program refused with

    pascal26:2: error: --emit-obj: this object would define no linkable symbol...
      in: ./compiler/builtin/builtinheap.pas
      near: ( 'hi' ) ; end . >>> unit builtinheap ;

  The MESSAGE is right and its COORDINATES are not, which is the expensive
  combination: it names a real file the user never wrote, and a `near:` window
  splicing their tokens onto a builtin's. Two agents read it as "the frontend
  cannot parse this" and one spent a probe on it before checking.

  `line` is 1 rather than absent because the first line is a PARSED INTERFACE --
  garin's builder.pas keys jump-to-error off the number between the first two
  colons (see WriteDiagSourceFile below), so dropping it would make these
  invisible to the IDE. 1 opens the user's main file at the top, which is the
  right place to stand for a diagnostic about the program as a whole. }
begin
  ErrorPrintAt(1, msg, False);
  Halt(1);
end;

procedure ErrorAtRecoverTok(line, tok: Integer; const msg: AnsiString); forward;

procedure ErrorAtRecover(line: Integer; const msg: AnsiString);
{ ErrorAt's recovering twin, and ErrorRecover's out-of-position twin: same
  contract as ErrorRecover -- a SEMANTIC failure whose caller leaves something
  well-formed behind -- reported against an AST node's line because the lowering
  is past the parser's position.

  PREFER ErrorAtRecoverTok WHERE A NODE IS IN HAND, for ErrorAt's reason. }
begin
  ErrorPrintAt(line, msg, False);
  CountRecoveredError;
end;

procedure ErrorAtRecoverTok(line, tok: Integer; const msg: AnsiString);
{ ErrorAtRecover plus the node's token. The `in:` line goes BEFORE
  CountRecoveredError, which can halt on a cascading file -- otherwise the last
  diagnostic before the cutoff is the one that loses its file. }
begin
  ErrorPrintAt(line, msg, False);
  WriteDiagSourceFileOfTok(tok);
  CountRecoveredError;
end;

{ `  in: <path>` under a diagnostic whose token did NOT come from the main
  source — an included .inc, or a `uses`d unit. Silent for the main file, whose
  name the user just typed.

  A SEPARATE LINE, and the `pascal26:<line>:` prefix above is left exactly as it
  was, deliberately. That first line is a parsed interface: apps/ide/garin's
  builder.pas keys off "a number between the first two colons" to drive
  jump-to-error, so folding the path in as `pascal26:<path>:<line>:` would make
  every diagnostic in an include invisible to the IDE — trading one broken half
  of "where" for another. An extra context line is additive, in the same shape
  as the `near:` window that follows it, and anything that does not understand
  it ignores it.
  bug-a-a-parse-error-in-a-used-unit-reports-a-line-in-no-file }
{ Is this path one of the units the compiler appends to every program? They all
  live in a `builtin` directory -- ./compiler/builtin/ when building from the
  tree, ./stable_linux_amd64/<profile>/builtin/ under the pin -- and that is the
  whole test. Deliberately a PATH test rather than a flag on the range: the
  range table is populated by the lexer and carries no notion of provenance, and
  adding one would touch every planting site for a diagnostic-only fact. }
function PathIsAppendedBuiltin(const p: AnsiString): Boolean;
var i: Integer;
begin
  Result := False;
  for i := 1 to Length(p) - 8 do
    if (p[i] = '/') and (p[i+1] = 'b') and (p[i+2] = 'u') and (p[i+3] = 'i') and
       (p[i+4] = 'l') and (p[i+5] = 't') and (p[i+6] = 'i') and (p[i+7] = 'n') and
       (p[i+8] = '/') then
    begin
      Result := True;
      Exit;
    end;
end;

procedure WriteDiagSourceFile;
var path, cpath: AnsiString; t, dbgI, cmod: Integer;
begin
  if Lexing then t := TokCount
  else if TokPos > 0 then t := TokPos - 1
  else t := 0;
  path := PasSrcOfTok(t);
  { PXXDBG=a.srcmap — the token->file range table, plus the token index this
    diagnostic actually asked about. `in:` has been seen naming a 707-line file
    for an error on line 2074, and there is no way to tell from the outside
    whether the RANGES are wrong or the token INDEX is: this prints both.
    bug-a-a-diagnostic-in-a-used-unit-names-the-wrong-source-file }
  if PxxDbgWants('a.srcmap', '*') then
  begin
    writeln('PXXDBG a.srcmap tok=', t, ' srcline=', Tokens[t].Line,
            ' lexing=', Lexing, ' tokcount=', TokCount, ' -> ', path);
    for dbgI := 0 to PasSrcRangeCount - 1 do
      writeln('PXXDBG a.srcmap   [', dbgI, '] start=', PasSrcRangeStart[dbgI],
              ' lines ', Tokens[PasSrcRangeStart[dbgI] - 1].Line, '|',
              Tokens[PasSrcRangeStart[dbgI]].Line, ' ',
              Tokens[PasSrcRangeStart[dbgI] + 1].Line, ' ',
              Tokens[PasSrcRangeStart[dbgI] + 2].Line, '  ',
              GetTokenStr(PasSrcRangeStart[dbgI]), ' ',
              GetTokenStr(PasSrcRangeStart[dbgI] + 1), ' ',
              GetTokenStr(PasSrcRangeStart[dbgI] + 2),
              '  ', KeyStrs[PasSrcRangeId[dbgI]]);
  end;
  { PXXDBG=c.srcmap — the C twin of the probe above. The C answer is reached only
    where the Pascal one is EMPTY, so it is invisible to every Pascal diagnostic
    and to every C diagnostic the Pascal table happens to answer; there is no
    output to be suspicious of when it is wrong. Print what it saw. }
  if PxxDbgWants('c.srcmap', '*') then
  begin
    writeln('PXXDBG c.srcmap tok=', t, ' paspath="', path, '" cmod=', CModuleOfTok(t),
            ' dbgsrc=', DbgSrcName);
    for dbgI := 0 to CModRangeCount - 1 do
      writeln('PXXDBG c.srcmap   [', dbgI, '] start=', CModRangeStart[dbgI],
              '  ', KeyStrs[CModRangeId[dbgI]]);
  end;
  if (path <> '') and (path <> DbgSrcName) then
  begin
    writeln('  in: ', path);
    { ...and when THAT file is one the compiler appends to every program, say
      so, because the reader is otherwise being pointed at the RTL for a mistake
      in their own five-line file.

      The builtin units are lexed into the SAME token array, AFTER the main
      source, with nothing between them. So any parse that runs out of the
      user's tokens carries straight on into `unit builtinheap` and reports --
      truthfully, at correct coordinates -- about a file the author never
      opened. Measured on a 5-line program whose comment contained a close-brace
      inside quotes: the comment ended early, the rest of the line became code,
      the remaining source was swallowed by an unterminated string, and the
      first diagnostic named ./compiler/builtin/builtinheap.pas line 2. The
      driver's own note about an empty source file records the same shape
      ("failed with a bewildering complaint about `unit builtinheap`"), so this
      is a class and not one input.

      The note does not claim WHICH of the two causes it is, because the
      diagnostic cannot tell: a genuine defect in a builtin unit prints exactly
      the same coordinates. It names both and says which to check first, which
      is the part the reader cannot work out and the part that was costing
      people a probe.
      bug-p-a-brace-in-comment-prose-reports-the-wrong-line-and-sometimes-the-wrong-file }
    if PathIsAppendedBuiltin(path) then
    begin
      writeln('  note: that unit is appended to your program by the compiler --',
              ' you did not write it.');
      writeln('        Either the parse ran off the end of ', DbgSrcName,
              ' (an unterminated comment or');
      writeln('        string literal is the usual cause), or this is a compiler bug.',
              ' Check the');
      writeln('        first: the mistake would be at or before that file''s last line.');
    end;
  end
  { The C fallback, and it is an APPENDED arm on purpose: it fires only where
    `path` is EMPTY, i.e. where the Pascal range table has no answer at all, so
    every state that printed something before still prints exactly that, and
    every state that deliberately stayed silent BECAUSE the path was the main
    source still does. Restructuring the condition instead would be invisible to
    every Pascal test, because a test with an answer never reaches this arm.

    CModRange* is populated in every build, not just under -g, so this works
    without debug info. What it names is the C MODULE: a file-scope static in a
    header is attributed to the `.c` that included it (see CMarkTokModule), so an
    error inside an INCLUDED HEADER still prints nothing here when that header
    came from the main source. Naming the header needs an ungated per-token
    source table for C -- PasMarkTokFile's twin -- which is Track A ground:
    bug-a-c-diagnostics-cannot-name-a-header-only-the-module-that-included-it. }
  else if path = '' then
  begin
    cmod := CModuleOfTok(t);
    if cmod >= 0 then
    begin
      cpath := KeyStrs[cmod];
      { the main `.c` stays silent, exactly as the main `.pas` does above -- the
        user typed that name. `<crtl-prototype-pull>` is a synthetic marker, not
        a file, and must never be printed as one -- that arm is DEFENSIVE and
        unreached by anything I could construct: the real `.c` markers inside the
        pulled block refine the synthetic one immediately, so an error there
        reports cmod = -1 (measured, PXXDBG=c.srcmap). It stays because the
        window between the block's start and its first real marker is the crtl
        headers' own prototypes, which is reachable in principle. }
      if (cpath <> '') and (cpath <> DbgSrcName) and (cpath[1] <> '<') then
        writeln('  in: ', cpath);
    end;
  end;
end;

procedure EnsureTokCapacity(need: Integer);
{ Grow the token parallel arrays so index `need-1` is in bounds. Called after every
  Inc(TokCount) append (across all frontend lexers) and once at startup, so the
  invariant TokCapacity > TokCount holds before every write. Doubling from 65536;
  capacity never shrinks across a per-source TokCount reset. ALL 12 token arrays grow
  in lockstep — a missed one is a silent out-of-bounds. See
  feature-dynamic-compiler-tables. }
var n: Integer;
begin
  if need <= TokCapacity then Exit;
  if TokCapacity = 0 then n := 65536 else n := TokCapacity;
  while n < need do n := n * 2;
  SetLength(Tokens, n);          SetLength(TokPackRecords, n);  SetLength(TokQChecks, n);
  SetLength(TokAssertions, n);
  SetLength(TokRChecks, n);      SetLength(TokIChecks, n);      SetLength(TokScopedEnums, n);
  SetLength(TokNChecks, n);      SetLength(TokPackEnum, n);  SetLength(TokHMinus, n);
  SetLength(TokSrcOff, n);       SetLength(TokSrcLen, n);
  SetLength(CAttrFlags, n);      SetLength(CAttrAlignValues, n);
  TokCapacity := n;
end;

procedure MoveTokParallelRun(fromPos, toPos, n: Integer);
{ Block-move `n` entries of the thirteen token-parallel arrays from fromPos to
  toPos, overlap-safe (Move is memmove). The element-at-a-time loop this
  replaced walked thirteen streams in lockstep and was 31% of a compiler
  self-build's samples (InsertTokens + ShiftTokParallel, pxx_pc_sample, 200
  samples, 2026-11-19). Same list as EnsureTokCapacity and the gap fill below:
  a new parallel array goes in all three.
  perf-p-the-pascal-parser-allocates-a-string-per-identifier-token-to-throw-it-away }
begin
  if n <= 0 then Exit;
  Move(TokPackRecords[fromPos], TokPackRecords[toPos], n * SizeOf(TokPackRecords[0]));
  Move(TokQChecks[fromPos], TokQChecks[toPos], n * SizeOf(TokQChecks[0]));
  Move(TokAssertions[fromPos], TokAssertions[toPos], n * SizeOf(TokAssertions[0]));
  Move(TokRChecks[fromPos], TokRChecks[toPos], n * SizeOf(TokRChecks[0]));
  Move(TokIChecks[fromPos], TokIChecks[toPos], n * SizeOf(TokIChecks[0]));
  Move(TokNChecks[fromPos], TokNChecks[toPos], n * SizeOf(TokNChecks[0]));
  Move(TokScopedEnums[fromPos], TokScopedEnums[toPos], n * SizeOf(TokScopedEnums[0]));
  Move(TokPackEnum[fromPos], TokPackEnum[toPos], n * SizeOf(TokPackEnum[0]));
  Move(TokHMinus[fromPos], TokHMinus[toPos], n * SizeOf(TokHMinus[0]));
  Move(TokSrcOff[fromPos], TokSrcOff[toPos], n * SizeOf(TokSrcOff[0]));
  Move(TokSrcLen[fromPos], TokSrcLen[toPos], n * SizeOf(TokSrcLen[0]));
  Move(CAttrFlags[fromPos], CAttrFlags[toPos], n * SizeOf(CAttrFlags[0]));
  Move(CAttrAlignValues[fromPos], CAttrAlignValues[toPos], n * SizeOf(CAttrAlignValues[0]));
end;

procedure ShiftTokParallel(atPos, delta: Integer);
{ Move the ELEVEN token-parallel arrays to match a shift of Tokens[] by `delta` at
  `atPos` -- positive for an insert, negative for a remove. Call it with the OLD
  TokCount still in place, which is what both splice sites do.

  ALL ELEVEN ARE POSITIONAL, checked one at a time rather than assumed: defs.inc
  documents every one of them as state "at this token" -- the seven directive
  states ({$PACKRECORDS}, {$Q}, {$R}, {$I}, {$N}, {$SCOPEDENUMS}, {$ASSERTIONS}), the two
  source-spelling channels and the two C attribute slots. Not one is a side
  table keyed by anything but the token index, so a splice moves all of them or
  desynchronises all of them.

  IT MOVED EXACTLY ONE OF ELEVEN. InsertTokens and RemoveTokens shifted
  Tokens[] and nothing else, so the FIRST splice of a compile desynchronised the
  other ten and they stayed that way for the rest of it. The loud symptom was
  the `near:` window printing the text that used to live at those indices --
  on a generic specialization it printed un-substituted `T`, which cannot occur
  in a substituted body, so the output convicted itself without reading any
  code. The directive states are the quiet half and nobody had looked: a {$R+}
  region's boundary moves by the splice width, and range checking silently
  starts or stops at the wrong token.

  EnsureTokCapacity above already says "ALL 12 token arrays grow in lockstep --
  a missed one is a silent out-of-bounds". This is the same list and the same
  hazard one operation over, which is why the two now sit together: a new
  parallel array must be added to BOTH, and separating them is what let one
  list run ahead of the other.
  bug-a-the-near-context-window-is-stale-after-a-token-splice }
var i, src: Integer;

  { the C attribute side lists hold token INDICES (__attribute__((used)),
    ms_abi, the i386 conventions): they move with the splice too. A copy
    inserted early in the file (rip_rel_ptr's, in asm.h) moved every later
    index, and an EFI ms_abi mark landed on kmsg_dump_desc (arch/x86/mm/
    ioremap.c: "a direct call to ms_abi function kmsg_dump_desc"). A mark
    inside a removed run is dropped (-1). }
  procedure ShiftList(var a: array of Integer; n: Integer);
  var q: Integer;
  begin
    for q := 0 to n - 1 do
      if a[q] >= atPos then
      begin
        if (delta < 0) and (a[q] < atPos - delta) then a[q] := -1
        else a[q] := a[q] + delta;
      end;
  end;

begin
  Inc(TokSpliceGen);
  if CAttrUsedTokCount > 0 then ShiftList(CAttrUsedToks, CAttrUsedTokCount);
  if CAttrMsAbiTokCount > 0 then ShiftList(CAttrMsAbiToks, CAttrMsAbiTokCount);
  if CAttrConvTokCount > 0 then ShiftList(CAttrConvToks, CAttrConvTokCount);
  if delta > 0 then
  begin
    MoveTokParallelRun(atPos, atPos + delta, TokCount - atPos);
    { THE GAP, and the two halves of it are filled DIFFERENTLY on purpose.

      Directive state is LEXICALLY CONTINUOUS, so a spliced token inherits the
      state in effect immediately before it -- the token at atPos-1, or the one
      it displaced when it is being inserted at the very front. Leaving the gap
      as whatever those slots happened to hold is how a {$R+} region acquires a
      hole the source never wrote.

      The SPELLING channels are zeroed instead. For a SYNTHESIZED token that is
      the correct answer and not a default: WriteTokenContext falls back to the
      raw token's own SOffset/SLen when TokSrcLen is 0, and there is no source
      range to point at because the token was never in the file. Copying a
      neighbour's spelling here would reproduce the very bug this procedure
      fixes, one token over. Same for the C attribute slots: a synthesized
      token carries no attribute.

      IT IS NOT THE RIGHT ANSWER FOR EVERY CALLER, AND THAT WAS MEASURED HERE
      RATHER THAN REASONED. A generic specialization splices tokens that are
      VERBATIM COPIES of template tokens, each with a real source range, so
      zeroing lost it and the window inside a specialized body printed its
      identifiers with its punctuation blanked -- the same defect
      TokSrcOff/TokSrcLen exist to fix, one scope down. A caller that HAS real
      spans cannot say so through this procedure, so it does not try to: the
      specializer overwrites these two slots itself, right after this shift,
      carrying the span for verbatim copies and leaving the zero for
      substituted ones (95c98db70). Any future caller splicing real tokens owes
      the same overwrite; a caller splicing synthesized ones owes nothing. }
    src := atPos - 1;
    if src < 0 then src := atPos + delta;
    if (src >= 0) and (src < TokCount + delta) then
      for i := atPos to atPos + delta - 1 do
      begin
        TokPackRecords[i] := TokPackRecords[src];
        TokQChecks[i]     := TokQChecks[src];
        TokAssertions[i]  := TokAssertions[src];
        TokRChecks[i]     := TokRChecks[src];
        TokIChecks[i]     := TokIChecks[src];
        TokNChecks[i]     := TokNChecks[src];
        TokScopedEnums[i] := TokScopedEnums[src];
        TokPackEnum[i]    := TokPackEnum[src];
        TokHMinus[i]      := TokHMinus[src];
        TokSrcOff[i]      := 0;
        TokSrcLen[i]      := 0;
        CAttrFlags[i]     := 0;
        CAttrAlignValues[i] := 0;
      end;
  end
  else if delta < 0 then
    MoveTokParallelRun(atPos - delta, atPos, TokCount + delta - atPos);
end;

procedure StashTokParallel(dst, src: Integer);
{ Copy token `src`'s THIRTEEN parallel channels into PendNest slot `dst`, and
  UnstashTokParallel copies them back onto a token index at the flush.

  THE NESTED-ROUTINE STASH IS THE THIRD TOKEN MOVER AND IT WAS NOT IN THIS
  FILE'S AUDIT. ShiftTokParallel covers a splice WITHIN Tokens[]; a lift copies
  a run OUT to PendNestTok, deletes it, and appends it back at TokCount much
  later, and it carried the TRawToken alone. The two spelling channels were the
  loud half -- every syntax error after a lift named the wrong token and drew
  the window eleven tokens early. The seven directive states were the quiet
  half, and it is not cosmetic: measured 2026-09-08, `{$R+}` was NOT in force
  inside a lifted nested routine's body, so `b[9]` on a `1..3` array stored and
  the program continued where fpc 3.2.2 raises Runtime error 201.

  Same list as EnsureTokCapacity's and ShiftTokParallel's, third copy, and the
  three sit in one file for that reason: a new parallel array must be added to
  all three or it desynchronises at whichever one was missed. }
begin
  PendNestPackRecords[dst] := TokPackRecords[src];
  PendNestQChecks[dst]     := TokQChecks[src];
  PendNestAssertions[dst]  := TokAssertions[src];
  PendNestRChecks[dst]     := TokRChecks[src];
  PendNestIChecks[dst]     := TokIChecks[src];
  PendNestNChecks[dst]     := TokNChecks[src];
  PendNestScopedEnums[dst] := TokScopedEnums[src];
  PendNestPackEnum[dst]    := TokPackEnum[src];
  PendNestHMinus[dst]      := TokHMinus[src];
  PendNestSrcOff[dst]      := TokSrcOff[src];
  PendNestSrcLen[dst]      := TokSrcLen[src];
  PendNestCAttrFlags[dst]  := CAttrFlags[src];
  PendNestCAttrAlign[dst]  := CAttrAlignValues[src];
end;

procedure UnstashTokParallel(dst, src: Integer);
{ The inverse of StashTokParallel: PendNest slot `src` onto token index `dst`.
  The spelling channels are carried VERBATIM and not zeroed -- these are real
  tokens the programmer wrote, moved rather than synthesized, so they have a
  source range and it is the whole point of restoring them. See the note in
  ShiftTokParallel about why its own gap-fill zeroes instead. }
begin
  TokPackRecords[dst]   := PendNestPackRecords[src];
  TokQChecks[dst]       := PendNestQChecks[src];
  TokAssertions[dst]    := PendNestAssertions[src];
  TokRChecks[dst]       := PendNestRChecks[src];
  TokIChecks[dst]       := PendNestIChecks[src];
  TokNChecks[dst]       := PendNestNChecks[src];
  TokScopedEnums[dst]   := PendNestScopedEnums[src];
  TokPackEnum[dst]      := PendNestPackEnum[src];
  TokHMinus[dst]        := PendNestHMinus[src];
  TokSrcOff[dst]        := PendNestSrcOff[src];
  TokSrcLen[dst]        := PendNestSrcLen[src];
  CAttrFlags[dst]       := PendNestCAttrFlags[src];
  CAttrAlignValues[dst] := PendNestCAttrAlign[src];
end;

procedure RecordTokSpan(idx, startPos, endPos: Integer);
{ Record token `idx`'s SOURCE SPELLING -- Source[startPos..endPos-1] -- into
  TokSrcOff/TokSrcLen. THE one implementation, called by every frontend's lexer.

  Shared deliberately, and it is the one thing in this feature that is shared.
  The bug being fixed exists because eleven lexers hand-copied the same "which
  tokens keep their text" if/else and the copies could not be fixed in one
  place; writing this out per lexer would rebuild that exact situation while
  claiming to repair it. What must stay per-language is the DECISION of where a
  token starts and ends -- that is the lexer's own business, and the reason
  `devdocs/dev/the-substrate-is-ast-and-ir-not-the-parser.md` says to duplicate
  parsers and share substrate. This is substrate.

  Shares the bytes already written for the token's SVal when the two are the
  same text, which for an identifier they almost always are. Copying both
  unconditionally took the char pool from 38% to 86% of a FIXED cap on
  compiler.pas; sharing puts it at 51%. Measure with PXXDBG=a.tokpool:*, never
  by counting source bytes -- that proxy has now been wrong twice, in opposite
  directions.
  bug-a-the-token-pool-stores-text-only-for-identifiers-and-strings }
var n, i: Integer; reuse: Boolean;
begin
  n := endPos - startPos;
  if n < 0 then n := 0;
  if startPos + n - 1 > Length(Source) then n := Length(Source) - startPos + 1;
  if n <= 0 then Exit;
  reuse := (Tokens[idx].SLen = n);
  if reuse then
  begin
    i := 1;
    while i <= n do
    begin
      if TokChars[Tokens[idx].SOffset + i - 1] <> Source[startPos + i - 1] then
      begin
        reuse := False;
        i := n;
      end;
      Inc(i);
    end;
  end;
  if reuse then
  begin
    TokSrcOff[idx] := Tokens[idx].SOffset;
    TokSrcLen[idx] := n;
    Exit;
  end;
  if not TokCharFits(TokCharLen + n) then Error('token char pool overflow');
  TokSrcOff[idx] := TokCharLen;
  TokSrcLen[idx] := n;
  i := 1;
  while i <= n do
  begin
    TokChars[TokCharLen] := Source[startPos + i - 1];
    Inc(TokCharLen);
    Inc(i);
  end;
end;

procedure TokPoolReport;
{ PXXDBG=a.tokpool — what the token char pool actually holds, against its cap.
  STRING_CAP is FIXED and overflowing it is a hard Error, so anyone sizing a
  change against it needs the real number rather than a proxy for it. Sizing the
  source-spelling channel from SOURCE bytes gave 7.52 MB (94% of cap) and would
  have killed the feature; sizing it as an ADDITION gave 40% and would have
  waved through something that measured 86%. The quantity is TOKEN bytes, this
  repo is ~68% comment bytes, and only the compiler can count them.

  Deliberately NOT in a lexer: it must read the same number for every frontend,
  and the frontend whose headroom is actually in question is C, whose largest
  real input (sqlite's 257k-line amalgamation) is the file that broke a fixed
  table cap once already.
  bug-a-the-token-pool-stores-text-only-for-identifiers-and-strings }
var i, spell: Integer;
begin
  if not PxxDbgWants('a.tokpool', '*') then Exit;
  spell := 0;
  for i := 0 to TokCount - 1 do spell := spell + TokSrcLen[i];
  writeln('PXXDBG a.tokpool bytes=', TokCharLen, ' cap=', TOKCHAR_CAP,
          ' pct=', (TokCharLen * 100) div TOKCHAR_CAP,
          ' tokens=', TokCount, ' spellings=', spell,
          ' other=', TokCharLen - spell);
end;

{ Non-fatal diagnostic for accepted-but-suspect constructs (a case-insensitive
  C-import match, a narrowing, an ignored attribute). Prints
  `pascal26:<line>: warning: ...` to stdout, in the same shape as Error, and
  keeps compiling. With -Werror (WarnAsError) it is promoted to a fatal Error.
  Use WarnAt when the current token is not at the offending site. }
{ a Python module of our own library? }
function NilPyLibFile(const f: AnsiString): Boolean;
var i: Integer;
begin
  i := Length(f);
  while (i > 0) and (f[i] <> '/') do Dec(i);
  Result := (Copy(f, i + 1, 6) = 'mimic_') or (Pos('/lib/rtl/', f) > 0) or (Pos('/lib/pcl/', f) > 0);
end;

{ A Nil Python warning, by the file the parser is in: one about a module of our
  own library is none of the user's business, one about a module of theirs says
  which, and each is said once -- a method is parsed again for every class that
  inherits it. False: do not print. }
function NilPyWarnWanted(line: Integer; var msg: AnsiString): Boolean;
var f, key, d: AnsiString; n, i, h: Integer;
begin
  Result := True;
  if not isNilPy or (Copy(msg, 1, 11) <> 'Nil Python:') then Exit;
  f := '';
  if TokPos > 0 then f := PasSrcOfTok(TokPos - 1);
  if f <> '' then
  begin
    if NilPyLibFile(f) and not LibWarnings then
    begin
      Result := False;
      Exit;
    end;
    msg := msg + ' (' + f + ')';
  end;
  d := '';
  n := line;
  repeat
    d := Chr(48 + n mod 10) + d;
    n := n div 10;
  until n <= 0;
  key := #10 + d + ':' + msg + #10;
  { by a hash: one text of them all was searched at every warning, and those
    were a seventh of the time a large package took }
  n := Length(key);
  h := n;
  for i := 1 to n do h := (h * 31 + Ord(key[i])) and $FFFFF;
  h := h and 1023;
  Result := Pos(key, WarnSaid[h]) = 0;
  if Result then WarnSaid[h] := WarnSaid[h] + key;
end;

procedure WarnAt(line: Integer; const text: AnsiString);
var msg: AnsiString;
begin
  msg := text;
  if not NilPyWarnWanted(line, msg) then Exit;
  Inc(WarnCount);
  if WarnAsError then
  begin
    writeln('pascal26:', line, ': error: ', msg, ' (warning promoted by -Werror)');
    Halt(1);
  end;
  writeln('pascal26:', line, ': warning: ', msg);
end;

{ One line for all of them at the end of the build; each as it is found with
  --lib-warnings. }
procedure NoteShim(const name, shim: AnsiString);
begin
  if LibWarnings then WriteLn('note: ', name, ' -> ', shim, ' (shim, subset)')
  else if (Copy(name, 1, 4) <> '_pxx') and (Pos(', ' + name + ',', ShimsUsed + ',') = 0) then ShimsUsed := ShimsUsed + ', ' + name;
end;

procedure ReportShims;
begin
  if ShimsUsed <> '' then
    WriteLn('note: Python modules from the library of pxx (subsets): ', Copy(ShimsUsed, 3, Length(ShimsUsed)));
end;

procedure Warn(const msg: AnsiString);
begin
  WarnAt(CurTok.Line, msg);
end;

{ Oversized stack-frame warning. Built with writeln (not Warn) so the byte
  counts format without an int->string helper, matching Error's inline style.
  -Werror promotes it. See feature-warn-oversized-stack-frame. }
procedure WarnStackFrame(line: Integer; const routine: AnsiString; frameBytes, limit: Integer);
begin
  Inc(WarnCount);
  if WarnAsError then
  begin
    writeln('pascal26:', line, ': error: routine ''', routine, ''' uses ', frameBytes,
            ' bytes of stack frame (> ', limit, ') (warning promoted by -Werror)');
    Halt(1);
  end;
  writeln('pascal26:', line, ': warning: routine ''', routine, ''' uses ', frameBytes,
          ' bytes of stack frame (> ', limit, '); large frames risk stack overflow',
          ' — move big buffers to the heap (GetMem) or a global');
end;

{ A C name resolved through FindProc, which spans the C and PASCAL namespaces
  case-insensitively, and landed on a Pascal routine of a DIFFERENT arity. The
  cross-namespace bind itself is deliberate (lua's <math.h> sqrt/sin/cos bind to
  the RTL's Pascal routines), but nothing checked that the two agree, and when
  they do not the call compiles and crashes somewhere else entirely:
  `time(NULL)` bound to sysutils' parameterless `Time` and faulted inside it
  (bug-c-unit-crashes-when-sysutils-is-used), and the same shape made exp(x)
  return e^(previous result) because the argument never arrived (b377).
  bug-cfront-silent-bind-to-pascal-proc-of-different-arity. }
procedure WarnCrossBindArity(line: Integer; const cname, pname: AnsiString;
                             pcount, nargs: Integer);
begin
  Inc(WarnCount);
  if WarnAsError then
  begin
    writeln('pascal26:', line, ': error: C declaration of ''', cname,
            ''' does not match the Pascal routine ''', pname, ''' which takes ',
            pcount, ' parameter(s), not ', nargs,
            ' (warning promoted by -Werror)');
    Halt(1);
  end;
  writeln('pascal26:', line, ': warning: C declaration of ''', cname,
          ''' does not match the Pascal routine ''', pname, ''' which takes ',
          pcount, ' parameter(s), not ', nargs,
          ' — binding to the C declaration, not the Pascal routine');
end;

{ The arity check's sibling: same parameter COUNT, but a parameter (or the
  result) disagrees on whether it is a FLOAT. That class decides the register
  file — XMM vs general-purpose on x86-64, and the whole marshalling path — so a
  disagreement there cannot produce a right answer, unlike int-vs-pointer, which
  share the GP path and are interchanged harmlessly all over the corpora. This
  is the shape that made `exp(x)` return e^(previous result) in b377.
  bug-cfront-silent-bind-to-pascal-proc-of-different-arity, rung 3. }
procedure WarnCrossBindType(line: Integer; const cname, pname, what: AnsiString);
begin
  Inc(WarnCount);
  if WarnAsError then
  begin
    writeln('pascal26:', line, ': error: C declaration of ''', cname,
            ''' disagrees with the Pascal routine ''', pname, ''' on ', what,
            ' (float vs non-float; warning promoted by -Werror)');
    Halt(1);
  end;
  writeln('pascal26:', line, ': warning: C declaration of ''', cname,
          ''' disagrees with the Pascal routine ''', pname, ''' on ', what,
          ' (float vs non-float) — binding to the C declaration');
end;

{ --auto-locals / {$IMPLICITVARS ON}: an assignment to an undeclared name just
  created an implicit routine-local. Warn so the sloppy-mode inference is
  visible (a typo'd name silently becomes a new variable otherwise). }
procedure WarnImplicitVar(line: Integer; const name: AnsiString);
begin
  Inc(WarnCount);
  if WarnAsError then
  begin
    writeln('pascal26:', line, ': error: implicit variable ''', name,
            ''' (warning promoted by -Werror)');
    Halt(1);
  end;
  writeln('pascal26:', line, ': warning: implicit variable ''', name,
          ''' created by --auto-locals (undeclared; type inferred from first assignment)');
end;

{ ===== Lexer ===== }

{ Keyword() moved to paslexer.inc 2026-09-05 (slice 2/3): the Pascal reserved-word
  table is Pascal's alone -- every other frontend has its own -- and nothing left in
  this file calls it. What is still called "Lexer" below is the shared token-stream
  cursor: LexAppend, InsertTokens, RemoveTokens, Next, Eat and Expect, which every
  frontend's parser drives. }

{$ifdef FPC}
procedure AppendChar(var dst: AnsiString; c: Char);
begin
  dst := dst + c;
end;

procedure AppendString(var dst: AnsiString; const src: AnsiString);
begin
  dst := dst + src;
end;

procedure AppendRange(var dst: AnsiString; const src: AnsiString; first, last: Integer);
var oldLen, count, i: Integer;
begin
  if last < first then Exit;
  count := last - first + 1;
  oldLen := Length(dst);
  SetLength(dst, oldLen + count);
  for i := 0 to count - 1 do
    dst[oldLen + i + 1] := src[first + i];
end;
{$else}
procedure AppendChar(var dst: AnsiString; c: Char);
var len: Integer;
begin
  len := Length(dst);
  SetLength(dst, len + 1);
  dst[len + 1] := c;
end;

procedure AppendString(var dst: AnsiString; const src: AnsiString);
var oldLen, i: Integer;
begin
  oldLen := Length(dst);
  SetLength(dst, oldLen + Length(src));
  for i := 1 to Length(src) do
    dst[oldLen + i] := src[i];
end;

procedure AppendRange(var dst: AnsiString; const src: AnsiString; first, last: Integer);
var oldLen, count, i: Integer;
begin
  if last < first then Exit;
  count := last - first + 1;
  oldLen := Length(dst);
  SetLength(dst, oldLen + count);
  for i := 0 to count - 1 do
    dst[oldLen + i + 1] := src[first + i];
end;
{$endif}

{ Token text from the TokChars pool (off, len). Defined here in lexer.inc —
  before its lexer.inc diagnostic use and the pasparser_* uses — so FPC's
  declaration-before-use is satisfied (the pxx self-host prescan is order-
  agnostic, so it built either way). Moved up from the old pasparser_*.inc. }
function GetTokenStrFromRaw(off, len: Integer): AnsiString;
var s: AnsiString; i: Integer;
begin
  { TokChars[off..off+len-1] is contiguous — materialise in one SetLength + fill.
    The old char-at-a-time AppendChar reallocated per char (O(n^2) for the token),
    and this builds every identifier/keyword/string token. Same result string. }
  SetLength(s, len);
  for i := 0 to len - 1 do
    s[i + 1] := TokChars[off + i];
  Result := s;
end;

procedure WriteTokenContext;
{ The source words around the current token, with `>>>` marking exactly where we
  tripped. Expect() has printed this for years and it is the difference between a
  findable error and an unfindable one — a bare line number does NOT track across
  {$i} includes, so "line 19" can be a comment in one file and a directive in
  another. Every Error gets it now, not just the token-mismatch path.

  Token text lives in the TokChars pool; the raw token's SOffset indexes it.

  THE WINDOW STOPS AT A FILE BOUNDARY, and that is the whole of
  bug-p-error-context-near-quotes-an-unrelated-token-stream. There is ONE token
  array and every source goes in it -- the main file first, then each `uses`d
  unit, then the builtin units the compiler appends to every program, with
  nothing between them. So a nine-token window centred on a token near a
  boundary quoted two files spliced together and said nothing about it:

    program m1; begin WriteLn('hi');      { three lines, no `end.` }
    ->  near: ( 'hi' ) ; unit builtinheap >>> ; interface type

  `( 'hi' ) ;` is the user's; `unit builtinheap` is ours; the reader is invited
  to believe they wrote a line that nobody wrote. The line number and the
  message were right in every sighting -- it was only ever the excerpt, which
  is why it does not error and does not look wrong.

  The window ALREADY clips at 1 and TokCount, i.e. at the ends of the array.
  This is the same clip, applied to the thing the array actually holds: the
  anchor's source, from PasSrcOfTok, bounds it on both sides. A shorter window
  is the honest one. Frontends that plant no source ranges (C, NilPy) get ''
  for every token, so every token matches the anchor and their output is
  byte-identical.

  It does NOT try to be clever about which side to keep -- a diagnostic whose
  own anchor sits in a builtin is reported truthfully about a builtin, and the
  `in:` note under it now says so and names the file to look at instead. }
var ctx, anchorSrc: AnsiString; ei: Integer;
begin
  if (TokPos < 1) or (TokPos > TokCount) then Exit;
  ctx := '';
  anchorSrc := PasSrcOfTok(TokPos - 1);
  for ei := TokPos - 6 to TokPos + 2 do
    if (ei >= 1) and (ei <= TokCount) and (PasSrcOfTok(ei - 1) = anchorSrc) then
    begin
      if ei = TokPos then ctx := ctx + '>>> ';
      { TokSrcOff/TokSrcLen -- the token's SOURCE SPELLING, not SOffset/SLen.
        The latter holds text only for identifiers and strings, so this window
        used to print a line's identifiers and silently drop its syntax:
        `x := (1 ;` rendered as `begin x    >>>  end`, losing ':=', '(', '1'
        and ';' -- precisely the characters a syntax error is about. Falls back
        to SOffset/SLen for the frontends whose lexers do not fill the new
        channel yet (TokSrcLen is 0 there), so their output is unchanged rather
        than blank. }
      if TokSrcLen[ei-1] > 0 then
        ctx := ctx + GetTokenStrFromRaw(TokSrcOff[ei-1], TokSrcLen[ei-1]) + ' '
      else
        ctx := ctx + GetTokenStrFromRaw(Tokens[ei-1].SOffset, Tokens[ei-1].SLen) + ' ';
    end;
  writeln('  near: ', ctx);
end;


function StrToDoubleBits(const s: AnsiString): Int64;
{ A float literal's bits, correctly rounded — the nearest double to the decimal
  text, every time.

  What it replaced was a rational N/D scaler that stayed inside Int64 by halving
  with round-to-odd — which composes safely for ONE final rounding of an
  exactly-known value, but not for a chain that introduces error at every step,
  and the chain is the whole algorithm here. At 1e-292 scale that
  chain is ~300 steps against ~7 guard bits, and 23 of 490 sampled literals came
  out 1 ULP off — silently, since the error survives every comparison against a
  nearby value and shows up only in a round trip
  (bug-a-float-literal-lexer-is-not-correctly-rounded).

  ExDecStrToDouble accepts leading/trailing spaces, a sign, a point and an
  exponent — a superset of what the lexers hand it, since they have already
  matched the number's shape. `def` is unreachable for that reason. }
var d: Double;
begin
  d := ExDecStrToDouble(s, 0.0);
  Result := ExDecDoubleToBits(d);
end;

{ ===== The Pascal directive, conditional and lexing machinery lived HERE =====
  Moved to paslexer.inc 2026-09-04, which is included immediately after this
  file, so it still occupies this offset. DecDigitsExceed below did NOT go with
  it: pylexer.inc, ir.inc and pasparser_expr.inc call it and nothing about it is
  Pascal. It is why "everything between these two routines" was the wrong cut. }

{ Is the decimal digit string `d` numerically greater than `limit` (also a
  decimal digit string)? Compared as TEXT so the check itself can never
  overflow the type it is guarding. }
function DecDigitsExceed(const d, limit: AnsiString): Boolean;
var a: AnsiString;
    i: Integer;
begin
  a := d;
  while (Length(a) > 1) and (a[1] = '0') do a := Copy(a, 2, Length(a) - 1);
  if Length(a) <> Length(limit) then
  begin
    DecDigitsExceed := Length(a) > Length(limit);
    Exit;
  end;
  for i := 1 to Length(a) do
    if a[i] <> limit[i] then
    begin
      DecDigitsExceed := a[i] > limit[i];
      Exit;
    end;
  DecDigitsExceed := False;
end;

function IsRedeclarableTypeKeywordKind(k: TTokenKind): Boolean;
begin
  IsRedeclarableTypeKeywordKind :=
    (k = tkInteger_T) or (k = tkBoolean_T) or (k = tkChar_T) or
    (k = tkReal_T) or (k = tkSingle_T) or (k = tkDouble_T) or
    (k = tkExtended_T) or (k = tkLongWord_T);
end;

{ Rewrite every later token that SPELLS `nm` and lexed as a type keyword into a
  plain identifier.

  Keyed on the SPELLING and not on the KIND, and that is load-bearing: `byte`
  and `integer` are ONE kind (tkInteger_T, paslexer.inc), so demoting by kind
  would hand `type Integer = Int64;` a redefined `Byte` as well -- a second
  type silently changing width, from a declaration that never named it. The
  spelling comes out of the token pool, never from CurTok.SVal, which describes
  the CURRENT token and not the one at index i. }
procedure DemoteTypeKeywordToIdent(fromIdx: Integer; const nm: AnsiString);
var i: Integer;
begin
  for i := fromIdx to TokCount - 1 do
    if IsRedeclarableTypeKeywordKind(Tokens[i].Kind) and
       CaseEqual(GetTokenStrFromRaw(Tokens[i].SOffset, Tokens[i].SLen), nm) then
      Tokens[i].Kind := tkIdent;
end;

{ `single: Boolean` as a parameter, variable or field, `const Byte = 3`: the
  builtin type names are identifiers in Pascal, so a declaration may take one.
  Called when a source has been lexed, with the index of its first token: a type
  keyword that stands where a name is declared makes that spelling an identifier
  in the whole source, which then takes the path `longint` always takes (the
  innermost declaration first, the builtin type last). Other sources keep the
  keyword.

  A type keyword directly before `:`, or in a comma list of names that ends in
  `:`, is always a name. Before `=` it is one in a const section; the type
  section asks TypeDeclNameTokIsIdent, whose demotion reaches the units that
  follow as well. A method or property of such a name needs nothing, the member
  parsers accept the keyword; a plain routine is demoted where its heading is
  parsed (ParseSubroutine).
  bug-a-a-parameter-named-like-a-builtin-type-is-refused }
procedure DemoteDeclaredTypeNames(fromIdx: Integer);
var i, j: Integer; prev, sect: TTokenKind; isName: Boolean;
begin
  prev := tkSemicolon;
  sect := tkSemicolon;
  for i := fromIdx to TokCount - 2 do
  begin
    { `default` before one of these is a name, never the property modifier }
    if (Tokens[i].Kind = tkDefault) and (Tokens[i + 1].Kind in [tkColon, tkComma, tkEq, tkAssign]) then
      Tokens[i].Kind := tkIdent;
    if IsRedeclarableTypeKeywordKind(Tokens[i].Kind) then
    begin
      isName := False;
      if Tokens[i + 1].Kind = tkEq then
        isName := (sect = tkConst) and ((prev = tkConst) or (prev = tkSemicolon))
      else if (prev <> tkFunction) and (prev <> tkProcedure) and (prev <> tkColon) then
      begin
        j := i + 1;
        while (j + 1 < TokCount) and (Tokens[j].Kind = tkComma) and
              ((Tokens[j + 1].Kind = tkIdent) or IsRedeclarableTypeKeywordKind(Tokens[j + 1].Kind)) do
          j := j + 2;
        isName := Tokens[j].Kind = tkColon;
      end;
      if isName then
        DemoteTypeKeywordToIdent(fromIdx, GetTokenStrFromRaw(Tokens[i].SOffset, Tokens[i].SLen));
    end;
    prev := Tokens[i].Kind;
    if (prev = tkConst) or (prev = tkType) or (prev = tkVar) or (prev = tkBegin) then sect := prev;
  end;
end;

procedure RemoveTokens(atPos, count: Integer); forward;

procedure RecordNilSelfMethods(from: Integer);
{ A non-virtual method may be called on nil, and `if Self = nil then` at its top
  is how Pascal code handles that. The check emitted at the call would stop it
  before it can. Note, as `class.method`, every method that compares Self with
  nil; a nested routine has no dot in its header, so its method is the one noted.
  bug-p-a-method-that-tests-self-for-nil-cannot-be-called-on-nil }
var i, hdr: Integer; nm: AnsiString; hit: Boolean;
begin
  hdr := -1;
  for i := from to TokCount - 1 do
  begin
    if (Tokens[i].Kind = tkDot) and (i >= from + 2) and (i + 1 < TokCount) and
       ((Tokens[i - 2].Kind in [tkProcedure, tkFunction]) or
        ((hdr = i - 1) and (Tokens[i - 2].Kind = tkDot))) then
      hdr := i + 1;
    if (hdr < 0) or (Tokens[i].SLen <> 4) then Continue;
    if not CaseEqual(GetTokenStr(i), 'Self') then Continue;
    hit := (i + 2 < TokCount) and (Tokens[i + 1].Kind in [tkEq, tkNeq]) and (Tokens[i + 2].Kind = tkNil);
    if not hit then
      hit := (Tokens[i - 1].Kind in [tkEq, tkNeq]) and (Tokens[i - 2].Kind = tkNil);
    if not hit then
      hit := (Tokens[i - 1].Kind = tkLParen) and (i + 1 < TokCount) and (Tokens[i + 1].Kind = tkRParen) and
             CaseEqual(GetTokenStr(i - 2), 'Assigned');
    if hit then
    begin
      nm := '|' + LowerCase(GetTokenStr(hdr - 2) + '.' + GetTokenStr(hdr)) + '|';
      if Pos(nm, NilSelfMethods) = 0 then NilSelfMethods := NilSelfMethods + nm;
      hdr := -1;
    end;
  end;
end;

procedure RecordArraysOfItself(fromIdx: Integer);
{ TNode = record Kids: TArray<TNode>: the specialization would need the record
  before it is there. TArray is an `array of`, which has no such need.
  bug-p-a-generic-record-cannot-hold-a-tarray-of-itself }
var i, j, k, m, nameAt, hdrLen, depth: Integer; same: Boolean;
begin
  j := 0;
  for i := fromIdx to TokCount - 2 do
    if (Tokens[i].Kind = tkIdent) and (Tokens[i].SLen = 6) and (Tokens[i + 1].Kind = tkLt) and
       CaseEqual(GetTokenStrFromRaw(Tokens[i].SOffset, Tokens[i].SLen), 'TArray') then
    begin
      { the file has a TArray of its own }
      if (i > 0) and ((Tokens[i - 1].Kind = tkType) or (Tokens[i - 1].Kind = tkSemicolon)) then Exit;
      Inc(j);
    end;
  if j = 0 then Exit;
  i := fromIdx + 2;
  while i < TokCount do
  begin
    if (Tokens[i].Kind = tkRecord) and
       ((Tokens[i - 1].Kind = tkEq) or ((Tokens[i - 1].Kind = tkPacked) and (Tokens[i - 2].Kind = tkEq))) then
    begin
      { the header: Name or Name<T, S> }
      k := i - 1;
      if Tokens[k].Kind = tkPacked then Dec(k);
      nameAt := k - 1;
      if (nameAt > fromIdx) and (Tokens[nameAt].Kind = tkGt) then
      begin
        while (nameAt > fromIdx) and (Tokens[nameAt].Kind <> tkLt) do Dec(nameAt);
        Dec(nameAt);
      end;
      hdrLen := k - nameAt;
      depth := 1;
      Inc(i);
      if (nameAt >= fromIdx) and (Tokens[nameAt].Kind = tkIdent) then
        while (i < TokCount) and (depth > 0) do
        begin
          if Tokens[i].Kind = tkRecord then Inc(depth)
          else if Tokens[i].Kind = tkEnd then Dec(depth)
          else if (Tokens[i].Kind = tkIdent) and (Tokens[i].SLen = 6) and (i + 2 + hdrLen < TokCount) and
                  (Tokens[i + 1].Kind = tkLt) and
                  CaseEqual(GetTokenStrFromRaw(Tokens[i].SOffset, Tokens[i].SLen), 'TArray') then
          begin
            same := True;
            for m := 0 to hdrLen - 1 do
              if Tokens[i + 2 + m].Kind = tkIdent then
                same := same and CaseEqual(GetTokenStrFromRaw(Tokens[i + 2 + m].SOffset, Tokens[i + 2 + m].SLen),
                                           GetTokenStrFromRaw(Tokens[nameAt + m].SOffset, Tokens[nameAt + m].SLen))
              else if (Tokens[i + 2 + m].Kind = tkShr) and (m = hdrLen - 1) then same := same and (hdrLen > 1)
              else same := same and (Tokens[i + 2 + m].Kind = Tokens[nameAt + m].Kind);
            m := i + 1 + hdrLen;   { the last token of the argument }
            if same and ((Tokens[m].Kind = tkShr) or (Tokens[m + 1].Kind = tkGt)) then
            begin
              Tokens[i].Kind := tkArray;
              Tokens[i + 1].Kind := tkOf;
              if Tokens[m].Kind = tkShr then Tokens[m].Kind := tkGt
              else RemoveTokens(m + 1, 1);
            end;
          end;
          if depth > 0 then Inc(i);
        end;
    end;
    Inc(i);
  end;
end;

function LexAppend(const srcText: AnsiString): Integer;
var
  savedSrcPos, savedSrcLine: Integer;
  len, i, unitStart, tokStart: Integer;
  savedMarkDbg, savedLexing, savedMacroOn: Boolean;
  savedMacroBase, savedMacroEnd, savedFileStart: Integer;
  sval: AnsiString;
begin
  savedFileStart := PasLexFileStart;
  savedMacroOn := PasMacroOn;
  savedMacroBase := PasMacroBase;
  savedMacroEnd := PasMacroEnd;
  PasMacroOn := False;
  PasMacroBase := PasMacroCount;
  PasMacroEnd := 0;
  SavedLexSource := Source;
  savedSrcPos := SrcPos;
  savedSrcLine := SrcLine;
  { A `uses`d unit stays OUT of the DWARF line table — see PasLexLineMarker.
    Saved and restored rather than set to a constant: this runs re-entrantly
    (a unit's own `uses` loads another unit mid-lex). }
  savedMarkDbg := LexMarkDbgLines;
  savedLexing := Lexing;
  LexMarkDbgLines := False;
  Lexing := True;

  Source := srcText;
  SrcPos := 1;
  SrcLine := 1;

  if (MainProgramTokCount = TOK_UNBOUNDED) and (TokCount > 0) and (Tokens[TokCount-1].Kind = tkEOF) then
  begin
    Dec(TokCount);
    unitStart := TokCount;
  end
  else
    unitStart := TokCount;
  PasLexFileStart := unitStart;

  repeat
    LexOne(tokStart);
    DropPackedBeforeArray;
    EnsureTokCapacity(TokCount + 1);
    Tokens[TokCount].Kind    := CurTok.Kind;
    Tokens[TokCount].IVal    := CurTok.IVal;
    Tokens[TokCount].Line    := CurTok.Line;
    TokPackRecords[TokCount] := PackRecordsVal;
    TokScopedEnums[TokCount] := ScopedEnumsVal;
    TokPackEnum[TokCount]    := PackEnumVal;
    TokHMinus[TokCount]      := HMinusVal;
    TokQChecks[TokCount] := QChecksVal;
    TokAssertions[TokCount] := AssertionsVal;
    TokRChecks[TokCount] := RChecksVal;
    TokNChecks[TokCount] := Byte(NChecksVal);
    if ImplicitExcOffVal then
      TokNChecks[TokCount] := TokNChecks[TokCount] or TOKN_IMPLEXC_OFF;
    TokIChecks[TokCount] := IChecksVal;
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
    { and the SOURCE SPELLING, in its own channel — see TokSrcOff/TokSrcLen in
      defs.inc for why it cannot share SOffset/SLen. }
    RecordTokSpan(TokCount, tokStart, SrcPos);
    { nothing behind the last `end.` is Pascal
      bug-p-text-after-the-final-end-of-a-unit-is-read }
    if (CurTok.Kind = tkDot) and (TokCount > unitStart) and (Tokens[TokCount - 1].Kind = tkEnd) then
    begin
      SrcPos := Length(Source) + 1;
      PasCondCount := 0;
    end;
    Inc(TokCount); EnsureTokCapacity(TokCount+1);
  until CurTok.Kind = tkEOF;
  PasLexFileStart := savedFileStart;
  DemoteDeclaredTypeNames(unitStart);
  RecordArraysOfItself(unitStart);
  RecordNilSelfMethods(unitStart);

  Source := SavedLexSource;
  PasMacroOn := savedMacroOn;
  PasMacroCount := PasMacroBase;
  PasMacroBase := savedMacroBase;
  PasMacroEnd := savedMacroEnd;
  SrcPos := savedSrcPos;
  SrcLine := savedSrcLine;
  LexMarkDbgLines := savedMarkDbg;
  Lexing := savedLexing;
  Result := unitStart;
end;

{ Keep the body pass's recorded token indices in sync with a token-stream edit at
  `atPos` of `delta` tokens (positive = insert, negative = removal). Only the still-
  pending DeclItem spans and the body-begin marker matter; entries before the edit
  are unaffected. No-op unless the body pass is active, so the nested-routine-free
  self-build is byte-identical. }
procedure AdjustPass2Spans(atPos, delta: Integer);
var k: Integer;
begin
  for k := 0 to LazyCount - 1 do
    if LazyTok[k] >= atPos then LazyTok[k] := LazyTok[k] + delta;
  if not Pass2Active then
  begin
    { the pre-scan: only the nested routines of the operators and generic routines
      it has parsed in full. They stand at the end of the stream, ahead of every
      edit it makes; what lies behind the cursor is AdjustPreScanSpans' part.
      bug-p-two-operators-the-first-with-a-nested-routine-are-refused }
    for k := 0 to DeclItemCount - 1 do
      if DeclItemOwnerProc[k] >= 0 then
      begin
        if DeclItemStart[k] >= atPos then DeclItemStart[k] := DeclItemStart[k] + delta;
        if DeclItemEnd[k]   >= atPos then DeclItemEnd[k]   := DeclItemEnd[k]   + delta;
      end;
    Exit;
  end;
  for k := 0 to DeclItemCount - 1 do
  begin
    if DeclItemStart[k] >= atPos then DeclItemStart[k] := DeclItemStart[k] + delta;
    if DeclItemEnd[k]   >= atPos then DeclItemEnd[k]   := DeclItemEnd[k]   + delta;
  end;
  if Pass2BodyTok >= atPos then Pass2BodyTok := Pass2BodyTok + delta;
end;

{ The PRE-SCAN twin of AdjustPass2Spans: keep pass 1's own recorded indices in
  sync with a token-stream edit BEHIND the cursor.

  Pass 1 records a DeclItem span per top-level routine and parses no body, so an
  edit behind TokPos silently invalidates both TokPos and every span already
  recorded -- and nothing errors, because every index in range still reads a real
  token. That is the same failure AdjustPass2Spans exists for, one pass earlier,
  and it is why SpecializeInlineGenericFuncUses' rewrite sweep was forward-only:
  the sweep is destructive (it collapses `specialize F<C>(` to `F_C(` through
  RemoveTokens), so reaching backwards to an earlier declaration without this
  would trade a refusal for a desync -- the worse direction, since a refusal has
  a complainant.

  CALLED EXPLICITLY, not from InsertTokens/RemoveTokens like its twin, and that
  asymmetry is deliberate. Those two are called from dozens of sites that edit
  AHEAD of the cursor, where nothing needs adjusting, and several of them already
  compensate by hand from the count they get back -- wiring this in would double
  the correction at every one of them. The behind-cursor edit is the rare case
  and it gets the explicit call.
  bug-p-an-inline-specialize-before-the-generic-routines-body-is-not-rewritten }
procedure AdjustPreScanSpans(atPos, delta: Integer);
var k: Integer;
begin
  if Pass2Active then Exit;   { pass 2 has its own adjuster, wired into the edit }
  for k := 0 to DeclItemCount - 1 do
  if DeclItemOwnerProc[k] < 0 then   { the others: AdjustPass2Spans, at the edit itself }
  begin
    if DeclItemStart[k] >= atPos then DeclItemStart[k] := DeclItemStart[k] + delta;
    if DeclItemEnd[k]   >= atPos then DeclItemEnd[k]   := DeclItemEnd[k]   + delta;
  end;
  if TokPos >= atPos then TokPos := TokPos + delta;
end;

var TokEditGen: Integer;   { one more for each insertion or removal: what was measured in the stream is old }
    { While C's pass 1 walks the main file: the index of the token after its
      last one, moved with each insertion and removal; -1 otherwise. A limit
      measured once fell behind when `extern int a, b;` was split, and the
      file's last declarations were skipped as if they were not its own.
      bug-c-the-end-of-a-file-is-not-read-after-split-declarations }
    CMainTokEnd: Integer = -1;

procedure InsertTokens(insertPos: Integer; const srcTokens: array of TRawToken; count: Integer);
var i: Integer;
begin
  Inc(TokEditGen);
  EnsureTokCapacity(TokCount + count + 1);
  { Shift right }
  if TokCount > insertPos then
    Move(Tokens[insertPos], Tokens[insertPos + count], (TokCount - insertPos) * SizeOf(Tokens[0]));
  { Copy }
  ShiftTokParallel(insertPos, count);
  for i := 0 to count - 1 do
    Tokens[insertPos + i] := srcTokens[i];
  Inc(TokCount, count);
  AdjustPass2Spans(insertPos, count);
  AdjustSrcRanges(insertPos, count);
  if insertPos <= CMainTokEnd then Inc(CMainTokEnd, count);
end;

{ Remove `count` tokens starting at atPos (mirror of InsertTokens). Used by
  the mode-Delphi generics desugar to excise `<...>` groups it rewrote. }
procedure RemoveTokens(atPos, count: Integer);
begin
  Inc(TokEditGen);
  ShiftTokParallel(atPos, -count);
  if TokCount - count > atPos then
    Move(Tokens[atPos + count], Tokens[atPos], (TokCount - count - atPos) * SizeOf(Tokens[0]));
  Dec(TokCount, count);
  AdjustPass2Spans(atPos, -count);
  AdjustSrcRanges(atPos, -count);
  if atPos < CMainTokEnd then Dec(CMainTokEnd, count);
end;

procedure TakeQualifiedType; forward;   { symtab.inc }

procedure Next;
var i, off, len, j: Integer;
begin
  if TokPos >= TokCount then begin CurTok.Kind := tkEOF; Exit; end;
  CurTok.Kind := Tokens[TokPos].Kind;
  CurTok.IVal := Tokens[TokPos].IVal;
  CurTok.Line := Tokens[TokPos].Line;
  off := Tokens[TokPos].SOffset;
  len := Tokens[TokPos].SLen;
  { TokChars[off..off+len-1] is contiguous — one SetLength + fill instead of
    per-char AppendChar realloc. Runs for every token the parser consumes. }
  SetLength(CurTok.SVal, len);
  i := 0;
  while i < len do
  begin
    j := off + i;
    CurTok.SVal[i + 1] := TokChars[j];
    Inc(i);
  end;
  Inc(TokPos);
  if (CurTok.Kind = tkIdent) and (TokPos + 1 < TokCount) then
    if (Tokens[TokPos].Kind = tkDot) and (Tokens[TokPos + 1].Kind = tkIdent) and (TokPos >= 2) then
      TakeQualifiedType;
end;

function Eat(k: TTokenKind): Boolean;
begin Result := CurTok.Kind = k; if Result then Next; end;

procedure Expect(k: TTokenKind; const name: AnsiString);
{ ONE diagnostic, on the path every other diagnostic already uses. This used to
  writeln a raw dump -- `Expected: <close-brace>, but got:  (Kind: 57,
  Line: 2)` -- and THEN
  call Error, so a failed Expect printed two lines: an unprefixed one carrying
  the information and a prefixed one carrying none. Anything keying on `error:`
  (a build script, a test recipe, a harness classifying a run) saw only the half
  that does not say what was expected. Error already prints the `pascal26:<line>:
  error:` prefix, the `in:` path for an include or a used unit, and the `near:`
  window -- the raw line was a second output path that skipped the first one.

  The offending token is named only when the lexer actually HAS its text. It
  stores text for tkIdent and tkString and nothing else, so a keyword, an
  operator or a number has none -- which is why the old line's `but got: ` came
  out empty in precisely the cases where a reader could not identify the token
  themselves. An omitted clause says "not recorded"; an empty one reads as
  "nothing there". Recovering the missing spellings (and with them every `near:`
  window in the compiler) is
  bug-a-the-token-pool-stores-text-only-for-identifiers-and-strings.

  Do NOT answer that by mapping the kind to a spelling: kinds are shared across
  frontends and their words are not. `Expect(tkEnd, <close-brace>)` in cparser.inc
  against `Expect(tkEnd, 'end')` in pasparser_stmt.inc is one kind, two spellings,
  so a table would confidently print the other language's keyword. That is what
  the `name` parameter is for -- only the caller knows the language.

  The ordinal moves behind PXXDBG=a.expect. It is meaningful only against
  TTokenKind's declaration order and it shifts whenever a token is added, so it
  is a debugging aid and never a user-facing one.
  bug-a-a-failed-expect-prints-a-raw-dump-with-no-error-prefix-and-no-source-path }
var spell: AnsiString;
begin
  if CurTok.Kind <> k then
  begin
    if PxxDbgWants('a.expect', '*') then
      writeln('PXXDBG a.expect want=', Ord(k), ' got=', Ord(CurTok.Kind),
              ' line=', CurTok.Line);
    { The token's SOURCE SPELLING where the lexer records one (TokSrcOff/
      TokSrcLen), else its SVal. That order matters: SVal is a NAME or a decoded
      VALUE, and it is empty for exactly the tokens a reader cannot identify --
      keywords and punctuation. The spelling is what was typed, so `;` and `end`
      can finally be named instead of omitted. }
    spell := CurTok.SVal;
    if (TokPos >= 1) and (TokPos <= TokCount) and (TokSrcLen[TokPos - 1] > 0) then
      spell := GetTokenStrFromRaw(TokSrcOff[TokPos - 1], TokSrcLen[TokPos - 1]);
    if spell <> '' then
      Error('expected ''' + name + ''' before ''' + spell + '''')
    else
      Error('expected ''' + name + '''');
  end;
  Next;
end;

{ AddPasUnitDir / AddPasIncDir moved to paslexer.inc 2026-09-05 (slice 3/3).
  They resolve `-Fu` and `-Fi` roots for PASCAL, and the {$include} handling that
  consumes PasIncDirs now lives there. Their comment already recorded one move --
  out of cpreproc.inc, because making `-Fu` depend on the C preprocessor was a
  dependency invisible until someone tried to remove a component. Same reasoning,
  one step further: they do not belong in the file the other frontends share. }
