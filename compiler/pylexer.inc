{ SPDX-License-Identifier: MPL-2.0 }
{ ===== Nil Python Lexer ===== }

function PyIsIdentStart(ch: Char): Boolean;
{ What may BEGIN a NilPy identifier.

  The non-ASCII half is PEP 3131: Python 3 identifiers are Unicode, and this
  is unmodified third-party source we are not free to rename — tinycss2's
  color4.py/color5.py name their CIE Lab constants `_κ` and `_ε`, which is what
  the spec itself calls them. `Source` is a byte string, so a UTF-8 identifier
  arrives as a run of bytes >= #128 and the whole run is simply taken as part
  of the name. Names are compared as bytes everywhere downstream, so two
  spellings of the same character compare equal exactly when they are the same
  bytes — which is what a lexer that never decodes can promise.

  This is DELIBERATELY laxer than CPython, which admits only XID_Start /
  XID_Continue and would reject, say, an identifier starting with a combining
  mark. Being laxer is not a defect under Track N's upward-compatibility rule
  (CLAUDE.md): no program CPython accepts and runs can observe it. Classifying
  the bytes properly would mean carrying a Unicode category table in the lexer
  to buy nothing but a different error message on source that is already
  invalid. Noted in devdocs/dev/nilpy-semantics-divergences.md.

  It is a FUNCTION because the byte set was written out six times across this
  file — the identifier scan, its continuation, the imaginary-suffix guard, the
  two f-string/bytes-prefix "not the tail of a longer identifier" guards, and
  the trailing-dot-float lookahead — in four different spellings. Teaching only
  the scan about UTF-8 would leave the other five disagreeing with it, which is
  exactly the second path that stays broken
  (devdocs/dev/normalise-dont-special-case.md).
  bug-n-a-unicode-identifier-is-rejected-by-the-lexer }
begin
  PyIsIdentStart := (ch in ['a'..'z', 'A'..'Z', '_']) or (Ord(ch) >= 128);
end;

function PyIsIdentCont(ch: Char): Boolean;
{ ...and what may CONTINUE one: the same set plus digits. See PyIsIdentStart. }
begin
  PyIsIdentCont := PyIsIdentStart(ch) or (ch in ['0'..'9']);
end;

function PyKeyword(const s: AnsiString): TTokenKind;
{ Python keywords are case-SENSITIVE and all-lowercase (except the three
  capitalised literals True/False/None), so the comparison below is EXACT.
  It used to case-fold first, which made `For`, `Not`, `If`, `Print` lex as
  keywords — they are ordinary identifiers in Python, and a program that binds
  one failed to parse at all (bug-nilpy-identifiers-are-case-insensitive). }
var
  lower: AnsiString;
begin
  lower := s;

  Result := tkIdent;
  case Length(lower) of
    2: begin
      if lower = 'if' then Result := tkIf;
      if lower = 'in' then Result := tkIn;
      if lower = 'or' then Result := tkOr;
    end;
    3: begin
      if lower = 'def' then Result := tkFunction;
      if lower = 'and' then Result := tkAnd;
      if lower = 'not' then Result := tkNot;
      if lower = 'try' then Result := tkTry;
    end;
    4: begin
      if lower = 'else' then Result := tkElse;
      if lower = 'elif' then Result := tkIdent;
      if lower = 'pass' then Result := tkIdent;
      if lower = 'True' then Result := tkTrue;
      if lower = 'None' then Result := tkNil;
    end;
    5: begin
      if lower = 'while' then Result := tkWhile;
      if lower = 'False' then Result := tkFalse;
      { `print` stays an ORDINARY IDENTIFIER. It used to lex as Pascal's
        tkwriteln, which cost the one thing a keyword costs: `def print(x)` was
        refused with "expected function name", because by the time the parser
        saw the name it was not a name. CPython lets a def shadow print like
        any other builtin, and PyParsePrint — NilPy's OWN print statement,
        which has existed all along — is reached by name from pyparser, so the
        shared token bought nothing and hid a divergence.
        print() is not writeln(): different defaults, different separator
        rules, different argument model. Duplicate, do not over-abstract
        (feedback_duplicate_helpers_per_language_shared_ast). }
      if lower = 'break' then Result := tkBreak;
      if lower = 'class' then Result := tkClass;
      if lower = 'raise' then Result := tkRaise;
    end;
    6: begin
      if lower = 'return' then Result := tkExit;
      if lower = 'except' then Result := tkExcept;
      if lower = 'import' then Result := tkUses;
    end;
    7: begin
      if lower = 'finally' then Result := tkFinally;
    end;
    9: begin
      if lower = '__debug__' then Result := tkTrue;   { there is no -O; and it takes no assignment }
    end;
  end;
end;

procedure PyEmitToken(k: TTokenKind; ival: Int64; line: Integer; const sval: AnsiString);
var
  off, len, i: Integer;
begin
  EnsureTokCapacity(TokCount + 1);
  Tokens[TokCount].Kind := k;
  Tokens[TokCount].IVal := ival;
  Tokens[TokCount].Line := line;
  { A tkInteger carries text only when the literal is wider than Int64: the
    exact decimal digits, for the promotable-int lowering (the Pascal lexer's
    CurTok.SVal convention, ferried through the NilPy token pool).
    A tkFloat carries its EXACT SOURCE SPELLING, for the same reason one step
    further on: a lambda body is reconstructed as TEXT and re-lexed, so the
    only rendering of a double guaranteed to re-read as the same bits is the
    one the programmer wrote. Rendering it from the bits would need 17
    significant digits to round-trip and would still be a second
    implementation of something the source already says. Underscores are
    already stripped by the caller, so `1_000.5` is stored as `1000.5` —
    a spelling that re-lexes to the identical value. }
  if (k = tkIdent) or (k = tkString) or
     ((k = tkInteger) and (sval <> '')) or ((k = tkFloat) and (sval <> '')) then
  begin
    off := TokCharLen;
    len := Length(sval);
    if not TokCharFits(TokCharLen + len + 1) then
    begin
      CurTok.Line := line;
      Error('token char buffer overflow');
    end;
    Tokens[TokCount].SOffset := off;
    Tokens[TokCount].SLen := len;
    for i := 1 to len do
    begin
      TokChars[TokCharLen] := sval[i];
      Inc(TokCharLen);
    end;
  end
  else
  begin
    Tokens[TokCount].SOffset := 0;
    Tokens[TokCount].SLen := 0;
  end;
  Inc(TokCount); EnsureTokCapacity(TokCount+1);
end;

{ `1j` / `2.5J` — Python's imaginary literal. CPython has no integer complex,
  so the imaginary PART is a double whichever way the digits were written.

  Consumes the suffix and emits the token sequence for
  `pycomplex_make(0.0, <value>)`, so the literal needs no new token kind, no
  parser arm and no constant folding of its own -- it IS a call from the moment
  it is lexed, which is also what makes `1j` usable in every expression
  position for free. The RADIX path deliberately does not call this: CPython
  rejects `0x1j`. bug-nilpy-no-complex-number-type }
function PyImaginarySuffix(var P: Integer): Boolean;
begin
  Result := (P <= Length(Source)) and ((Source[P] = 'j') or (Source[P] = 'J'));
  { A suffix must END the literal -- `1jj` and `1john` are not imaginaries. }
  if Result and (P < Length(Source)) and PyIsIdentCont(Source[P+1]) then
    Result := False;
  if Result then Inc(P);
end;

procedure PyEmitImaginary(bits: Int64; line: Integer; const txt: AnsiString);
begin
  PyEmitToken(tkIdent, 0, line, 'pycomplex_make');
  PyEmitToken(tkLParen, 0, line, '');
  PyEmitToken(tkFloat, StrToDoubleBits('0.0'), line, '0.0');
  PyEmitToken(tkComma, 0, line, '');
  PyEmitToken(tkFloat, bits, line, txt);
  PyEmitToken(tkRParen, 0, line, '');
end;

{ dec := dec*base + digit, on a decimal digit string (`''` = 0). Carries the
  exact value of a radix literal (0x/0o/0b) wider than Int64: the promotable-int
  runtime takes DECIMAL text (PXXPromoFromStr), so the base conversion happens
  here where the digits stream by. Literals are short; the quadratic string
  arithmetic is irrelevant. }
procedure PyDecMulAdd(var dec: AnsiString; base, digit: Integer);
var i, carry, v: Integer;
begin
  carry := digit;
  for i := Length(dec) downto 1 do
  begin
    v := (Ord(dec[i]) - 48) * base + carry;
    dec[i] := Chr(48 + v mod 10);
    carry := v div 10;
  end;
  while carry > 0 do
  begin
    dec := Chr(48 + carry mod 10) + dec;
    carry := carry div 10;
  end;
end;

function PyCharByName(const nm: AnsiString): Integer; forward;     { pyparser.inc }

{ ===== f-string expansion =====

  Rewrites the SOURCE before lexing: f"a{x}b" becomes ("a" + str(x) + "b").
  A source-level rewrite, not a lexer mode, for one reason — the text inside a
  hole is ordinary Python source, and the only thing that can tokenise it
  correctly is the ordinary lexer. Anything else re-implements the expression
  grammar a second time, which is the exact duplication this frontend keeps
  paying for elsewhere.

  Line count is PRESERVED: the rewrite never adds or removes a newline, so
  every later line number is unaffected. A hole containing a newline is
  therefore refused rather than silently shifting the whole file.

  v1 covers a plain hole. A conversion or a format spec is a clean error
  naming the construct: both change what is PRINTED, so emitting str() for
  them would be quietly wrong OUTPUT rather than an honest missing feature. }

{ The expander copies the WHOLE source, so its output has to be built with a
  growable buffer rather than by repeated concatenation: appending one
  character at a time is quadratic in file size, and it showed — 30 KB took a
  second and uforth.py's 150 KB took 107. Capacity doubles; PyFsDone trims. }
var
  PyFsOut: AnsiString;
  PyFsLen: Integer;
  PyFsCap: Integer;
  PyFsRunOpen: Boolean;    { a run of adjacent string literals is being wrapped }

procedure PyFsReset(hint: Integer);
begin
  PyFsCap := hint + 64;
  SetLength(PyFsOut, PyFsCap);
  PyFsLen := 0;
  PyFsRunOpen := False;
end;

procedure PyFsPut(const t: AnsiString);
var k, n: Integer;
begin
  n := Length(t);
  if n = 0 then Exit;
  while PyFsLen + n > PyFsCap do
  begin
    PyFsCap := PyFsCap * 2;
    SetLength(PyFsOut, PyFsCap);
  end;
  for k := 1 to n do PyFsOut[PyFsLen + k] := t[k];
  PyFsLen := PyFsLen + n;
end;

procedure PyFsPutCh(c: Char);
begin
  if PyFsLen + 1 > PyFsCap then
  begin
    PyFsCap := PyFsCap * 2;
    SetLength(PyFsOut, PyFsCap);
  end;
  PyFsOut[PyFsLen + 1] := c;
  PyFsLen := PyFsLen + 1;
end;

function PyFsDone: AnsiString;
begin
  SetLength(PyFsOut, PyFsLen);
  Result := PyFsOut;
  PyFsOut := '';
  PyFsCap := 0;
  PyFsLen := 0;
end;

const
  QuoteCh = #39;   { a single quote, spelled by code point to keep this
                     source readable inside a Pascal string }

function PyFStrIsQuote(c: Char): Boolean;
begin
  Result := (c = '"') or (c = QuoteCh);
end;

procedure PyFStrFlush(var lit: AnsiString; var wroteAny: Boolean);
begin
  if Length(lit) = 0 then Exit;
  if wroteAny then PyFsPut(' + ');
  PyFsPutCh('"');
  PyFsPut(lit);
  PyFsPutCh('"');
  lit := '';
  wroteAny := True;
end;

{ Turn the innermost still-open pystr_of( into pyrepr_of( — the hole's call
  was appended by this same pass, so the LAST occurrence is that hole's. Done
  by rewriting rather than by deciding up front because the conversion suffix
  (!r) appears only at the END of the hole, after the expression text has
  already been emitted. }
{ Rewrite the innermost still-open pystr_of( in the buffer to newCall. The
  hole's call was appended by this same pass, so the LAST occurrence is that
  hole's, and both names are 9 or 10 characters — the tail is shifted rather
  than the buffer rebuilt. }
{ Does the emitted text hold `lit` starting at i? }
function PyFsHasAt(i: Integer; const lit: AnsiString): Boolean;
var k: Integer;
begin
  Result := False;
  if i + Length(lit) - 1 > PyFsLen then Exit;
  for k := 1 to Length(lit) do
    if PyFsOut[i + k - 1] <> lit[k] then Exit;
  Result := True;
end;

{ Replace the most recently emitted hole call with `newCall`.

  It must recognise BOTH openers, not just `pystr_of(`: a hole normally starts
  as pystr_of, but the self-documenting `expr=` form starts as `pyrepr_of`
  because that form defaults to repr. Searching only for the pystr_of spelling
  meant a `:` format spec after `=` found nothing to swap and the spec was
  handed to pyrepr_of as a SECOND ARGUMENT — "no overload of pyrepr_of matches
  (Double, ShortString)". The two spellings are different LENGTHS, so the shift
  has to be driven by the matched one rather than by a constant 9. }
procedure PyFStrSwapLastCall(const newCall: AnsiString);
var i, k, delta, oldLen, oldCallLen: Integer;
begin
  for i := PyFsLen downto 1 do
  begin
    oldCallLen := 0;
    if PyFsHasAt(i, 'pystr_of(') then oldCallLen := 9
    else if PyFsHasAt(i, 'pyrepr_of(') then oldCallLen := 10;
    if oldCallLen > 0 then
    begin
      delta := Length(newCall) - oldCallLen;
      oldLen := PyFsLen;
      if delta > 0 then
      begin
        for k := 1 to delta do PyFsPutCh(' ');
        for k := oldLen downto i + oldCallLen do PyFsOut[k + delta] := PyFsOut[k];
      end
      else if delta < 0 then
      begin
        for k := i + oldCallLen to oldLen do PyFsOut[k + delta] := PyFsOut[k];
        PyFsLen := oldLen + delta;
      end;
      for k := 1 to Length(newCall) do PyFsOut[i + k - 1] := newCall[k];
      Exit;
    end;
  end;
end;

{ rb, br, in any case }
function PyIsRawBytesPrefix(a, b: Char): Boolean;
begin
  Result := (((a = 'r') or (a = 'R')) and ((b = 'b') or (b = 'B'))) or
            (((a = 'b') or (a = 'B')) and ((b = 'r') or (b = 'R')));
end;

{ Python concatenates adjacent string/f-string literals: `"a" "b"` and, across
  lines inside parentheses, `f"a"\n f"b"`. After a literal is emitted, peek past
  the whitespace that follows; if another string literal begins (optionally
  prefixed f/r/b), splice in a ` + `. Newlines only count as "still adjacent"
  inside brackets — at statement level a newline separates a docstring from the
  next string, so pdepth guards that. `src`/`ln` are threaded so line counting
  and the comment skip stay correct. Returns the index of the first char NOT
  consumed (the whitespace is left for the main loop to copy/count). }
function PyFsAdjacentStringAt(src: AnsiString; from, srcLen, pdepth: Integer): Boolean;
var j: Integer; ch: Char;
begin
  Result := False;
  j := from;
  while j <= srcLen do
  begin
    ch := src[j];
    if (ch = ' ') or (ch = #9) or (ch = #13) then Inc(j)
    else if ch = '\' then
    begin
      { A BACKSLASH CONTINUATION keeps the next line adjacent, exactly as an
        open bracket does — `"x" \` then `"y"` is one string in Python. The
        pdepth test below is the bracket half of the same rule; without this
        arm the continuation form joined nothing and `"x" \ / "y"` evaluated to
        just "x", silently losing the second half. }
      Inc(j);
      while (j <= srcLen) and ((src[j] = ' ') or (src[j] = #9) or (src[j] = #13)) do
        Inc(j);
      if (j > srcLen) or (src[j] <> #10) then Exit;
      Inc(j);
    end
    else if ch = #10 then
    begin
      if pdepth <= 0 then Exit;   { statement-level newline: not adjacent }
      Inc(j);
    end
    else if ch = '#' then
    begin
      { A COMMENT is whitespace to the join, as it is to CPython:
        `("ab"  # one` then `"cd")` is one literal. The header above always
        promised this skip and the loop never had it, so a comment after the
        first piece -- trailing or on its own line -- broke on `#`, the join
        never happened, and the parse died on "expected ')' before '"cd"'".
        Only up to the newline; whether the newline keeps the pieces adjacent
        stays the pdepth rule's decision. }
      while (j <= srcLen) and (src[j] <> #10) do Inc(j);
    end
    else break;
  end;
  if j > srcLen then Exit;
  ch := src[j];
  { an optional string prefix letter directly before the quote }
  if (ch = 'f') or (ch = 'F') or (ch = 'r') or (ch = 'R') or
     (ch = 'b') or (ch = 'B') then
  begin
    if (j + 1 <= srcLen) and PyFStrIsQuote(src[j + 1]) then Result := True;
    if (j + 2 <= srcLen) and PyFStrIsQuote(src[j + 2]) and
       ((((ch = 'r') or (ch = 'R')) and ((src[j + 1] = 'f') or (src[j + 1] = 'F'))) or
        (((ch = 'f') or (ch = 'F')) and ((src[j + 1] = 'r') or (src[j + 1] = 'R'))) or
        PyIsRawBytesPrefix(ch, src[j + 1])) then Result := True;
  end
  else if ((ch = 'u') or (ch = 'U')) and (j + 1 <= srcLen) and PyFStrIsQuote(src[j + 1]) then
    Result := True
  else if PyFStrIsQuote(ch) then Result := True;
end;

{ ADJACENT STRING LITERALS ARE ONE LITERAL IN CPYTHON, AND A SPLICED `+` IS NOT.
  CPython concatenates them in the TOKENISER, so the join binds tighter than
  every operator. This pass splices ` + ` instead, and `+` sits at additive
  precedence — so anything binding tighter took only the LAST literal as its
  left operand. Measured: `"x" "y" * 3` gave 'xyyy' against CPython's 'xyxyxy',
  `2 * "x" "y"` gave 'xxy' against 'xyxy', and lekkerzeilen's

      print("  controller: %s -- left stick helm, triggers ahead and "
            "astern" % self.pad.name)

  raised `TypeError: not all arguments converted during string formatting`,
  because the `%` bound to "astern" alone. Every row but the `%` one is SILENT.
  The earlier ticket's fixture swept seven POSITIONS and no row put an operator
  after the pair, so position was covered and precedence was not.

  The repair is to wrap the whole RUN in parentheses, which is what the
  parenthesised spelling always did correctly: the splice stays, and the pair
  binds as a unit. The open paren is INSERTED at the position the run's first
  literal began, because whether a run exists at all is only known after that
  literal has been emitted.
  bug-n-adjacent-string-literals-splice-a-plus-so-a-tighter-operator-binds-wrong }
procedure PyFsInsertAt(pos: Integer; c: Char);
var k, oldLen: Integer;
begin
  oldLen := PyFsLen;
  PyFsPutCh(' ');                       { grow by one; the value is overwritten }
  for k := oldLen downto pos do PyFsOut[k + 1] := PyFsOut[k];
  PyFsOut[pos] := c;
end;

{ Called immediately after a string literal has been emitted. `startPos` is the
  buffer position that literal began at (including its f/b/r prefix), and `more`
  says whether another literal follows adjacently. The run always closes,
  because the last literal of a run is by definition the one with no follower. }
procedure PyFsJoinAdjacent(startPos: Integer; more: Boolean);
begin
  if more then
  begin
    if not PyFsRunOpen then
    begin
      PyFsInsertAt(startPos, '(');
      PyFsRunOpen := True;
    end;
    PyFsPut(' + ');
  end
  else if PyFsRunOpen then
  begin
    PyFsPutCh(')');
    PyFsRunOpen := False;
  end;
end;

{ Python's self-documenting f-string hole — the `expr=` form, which prints the
  EXPRESSION TEXT, an `=`, and then the value: f"n=" with n in the hole gives
  `n=42`. (Braces are spelled out in this comment rather than written, because
  Pascal comments do not nest and a literal closing brace would end it early —
  which is exactly how this function first failed to compile.)

  Returns the index of the `=` that ends the expression, or 0 when this hole is
  not that form. The whole point is that it must be answered BEFORE the hole is
  emitted: the expression text becomes LITERAL text, and the literal is flushed
  ahead of the call that produces the value, so there is no going back once the
  hole has started.

  The `=` must be the last thing in the hole — before the closing brace, a `:`
  format spec or a `!r` conversion — and must not be part of a comparison:
  `a == b`, `a != b`, `x <= 1` and the augmented spellings all have to keep
  meaning what they say. Quotes and nesting are skipped the same way the hole
  scanner skips them, so `d["a=b"]` and `f(a=1)` are not mistaken for it (a
  keyword argument is inside parentheses, hence the depth test). }
function PyFStrSelfDocEq(const src: AnsiString; st, n: Integer): Integer;
var j, d: Integer; qq: Char;
begin
  Result := 0;
  d := 0;
  j := st;
  while j <= n do
  begin
    if PyFStrIsQuote(src[j]) then
    begin
      qq := src[j];
      Inc(j);
      while (j <= n) and (src[j] <> qq) do
      begin
        if src[j] = '\' then Inc(j);
        Inc(j);
      end;
      if j > n then Exit;
      Inc(j);
      continue;
    end;
    if src[j] = #10 then Exit;
    if (src[j] = '(') or (src[j] = '[') or (src[j] = '{') then Inc(d)
    else if (src[j] = ')') or (src[j] = ']') or (src[j] = '}') then
    begin
      if (src[j] = '}') and (d = 0) then Exit;   { hole ended without one }
      Dec(d);
    end
    else if (d = 0) and (src[j] = '=') then
    begin
      if (j + 1 <= n) and (src[j + 1] = '=') then begin Inc(j, 2); continue; end;
      if (j > st) and
         ((src[j - 1] = '=') or (src[j - 1] = '!') or (src[j - 1] = '<') or
          (src[j - 1] = '>') or (src[j - 1] = '+') or (src[j - 1] = '-') or
          (src[j - 1] = '*') or (src[j - 1] = '/') or (src[j - 1] = '%') or
          (src[j - 1] = '&') or (src[j - 1] = '|') or (src[j - 1] = '^')) then
      begin Inc(j); continue; end;
      { trailing spaces are part of the printed text: f"{n = }" gives `n = 42` }
      d := j + 1;
      while (d <= n) and (src[d] = ' ') do Inc(d);
      if (d <= n) and ((src[d] = '}') or (src[d] = ':') or (src[d] = '!')) then
      begin
        Result := j;
        Exit;
      end;
      Exit;
    end;
    Inc(j);
  end;
end;

procedure PyExpandFStrings;
var
  lit: AnsiString;
  i, n, depth, ln, pdepth: Integer;
  runStart: Integer;       { where the current literal began in the output }
  sdEq, sdK: Integer;      { `{expr=}`: index of the `=`, and a copy cursor }
  q, c, hq: Char;
  inHole, wroteAny, sawTriple: Boolean;
  fraw: Boolean;           { rf"..." }
  nlHeld: Integer;         { line ends inside a triple-quoted f-string }
  convCall: AnsiString;    { a `!r`/`!s` that a format spec follows; see the ':' arm }
  nested: Boolean;         { a hole held an f-string of its own; see the tail }
begin
  nested := False;
  pdepth := 0;
  convCall := '';
  n := Length(Source);
  PyFsReset(n);
  i := 1;
  { This pass runs BEFORE the lexer, so nothing else is counting lines yet and
    an Error here would report line 1 for a file of any size. }
  ln := 1;
  while i <= n do
  begin
    c := Source[i];
    { a comment runs to end of line, copied verbatim }
    if c = '#' then
    begin
      while (i <= n) and (Source[i] <> #10) do
      begin PyFsPutCh(Source[i]); Inc(i); end;
      continue;
    end;
    { an ORDINARY string literal is copied verbatim, escapes and all, so a
      brace inside one is never mistaken for a hole }
    if PyFStrIsQuote(c) then
    begin
      q := c;
      { where THIS literal starts in the output, so a run can be parenthesised.
        A raw prefix has already been copied verbatim by the generic path, so
        back up over it -- otherwise `r"a" "b"` would wrap as `r("a" + "b")`,
        which is a CALL. }
      runStart := PyFsLen + 1;
      if (i > 1) and ((Source[i - 1] = 'r') or (Source[i - 1] = 'R')) and
         ((i = 2) or (not PyIsIdentCont(Source[i - 2]))) and (PyFsLen > 0) then
        runStart := PyFsLen;
      sawTriple := (i + 2 <= n) and (Source[i + 1] = q) and (Source[i + 2] = q);
      if sawTriple then
      begin
        PyFsPutCh(q); PyFsPutCh(q); PyFsPutCh(q);
        Inc(i, 3);
        while i <= n do
        begin
          if (Source[i] = q) and (i + 2 <= n) and (Source[i + 1] = q) and
             (Source[i + 2] = q) then
          begin
            PyFsPutCh(q); PyFsPutCh(q); PyFsPutCh(q);
            Inc(i, 3);
            break;
          end;
          if Source[i] = #10 then Inc(ln);
          PyFsPutCh(Source[i]);
          Inc(i);
        end;
      end
      else
      begin
        PyFsPutCh(q);
        Inc(i);
        while i <= n do
        begin
          if Source[i] = '\' then
          begin
            PyFsPutCh(Source[i]);
            Inc(i);
            if i <= n then begin PyFsPutCh(Source[i]); Inc(i); end;
            continue;
          end;
          if Source[i] = q then begin PyFsPutCh(q); Inc(i); break; end;
          if Source[i] = #10 then break;
          PyFsPutCh(Source[i]);
          Inc(i);
        end;
      end;
      { adjacent literal after this plain string -> implicit concatenation, so
        `"a" "b"` and a plain string followed by an f-string both join }
      PyFsJoinAdjacent(runStart, PyFsAdjacentStringAt(Source, i, n, pdepth));
      continue;
    end;
    { b"..." / b'...' — a BYTES literal, rewritten to bytes("...") so it lands
      on the pylib bytes(str) overload. Same not-tail-of-an-ident guard as f. }
    { u"..." is "..." }
    if ((c = 'u') or (c = 'U')) and (i + 1 <= n) and PyFStrIsQuote(Source[i + 1]) and
       ((i = 1) or (not PyIsIdentCont(Source[i - 1]))) then
    begin
      Inc(i);
      continue;
    end;
    fraw := (i + 2 <= n) and PyFStrIsQuote(Source[i + 2]) and
            PyIsRawBytesPrefix(c, Source[i + 1]) and
            ((i = 1) or (not PyIsIdentCont(Source[i - 1])));
    if fraw or
       (((c = 'b') or (c = 'B')) and (i + 1 <= n) and PyFStrIsQuote(Source[i + 1]) and
        ((i = 1) or (not PyIsIdentCont(Source[i - 1])))) then
    begin
      if fraw then Inc(i);       { rb"..." }
      q := Source[i + 1];
      sawTriple := (i + 3 <= n) and (Source[i + 2] = q) and (Source[i + 3] = q);
      runStart := PyFsLen + 1;
      PyFsPut('bytes(');
      { #1 marks the literal as a BYTES body for the main lexer, which strips
        it: there a numeric escape is one raw byte, not a code point, and \u,
        \U and \N are not escapes. A user-written bytes("\xe9", "utf-8") gets
        no marker and so keeps str semantics, as in CPython. }
      PyFsPutCh(#1);
      if fraw then PyFsPutCh('r');
      PyFsPutCh(q);
      Inc(i, 2);
      if sawTriple then
      begin
        PyFsPutCh(q); PyFsPutCh(q);
        Inc(i, 2);
      end;
      while i <= n do
      begin
        if Source[i] = '\' then
        begin
          PyFsPutCh(Source[i]); Inc(i);
          if i <= n then begin PyFsPutCh(Source[i]); Inc(i); end;
          continue;
        end;
        if sawTriple then
        begin
          if (Source[i] = q) and (i + 2 <= n) and (Source[i + 1] = q) and (Source[i + 2] = q) then
          begin
            PyFsPutCh(q); PyFsPutCh(q); PyFsPutCh(q);
            Inc(i, 3);
            break;
          end;
          if Source[i] = #10 then Inc(ln);
        end
        else
        begin
          if Source[i] = q then begin PyFsPutCh(q); Inc(i); break; end;
          if Source[i] = #10 then break;
        end;
        PyFsPutCh(Source[i]); Inc(i);
      end;
      PyFsPutCh(')');
      PyFsJoinAdjacent(runStart, PyFsAdjacentStringAt(Source, i, n, pdepth));
      continue;
    end;
    { f"..." — the prefix must not be the tail of a longer identifier. In
      rf"..." / fr"..." a backslash is itself. }
    fraw := (i + 2 <= n) and PyFStrIsQuote(Source[i + 2]) and
            ((((c = 'r') or (c = 'R')) and ((Source[i + 1] = 'f') or (Source[i + 1] = 'F'))) or
             (((c = 'f') or (c = 'F')) and ((Source[i + 1] = 'r') or (Source[i + 1] = 'R')))) and
            ((i = 1) or (not PyIsIdentCont(Source[i - 1])));
    if fraw or
       (((c = 'f') or (c = 'F')) and (i + 1 <= n) and PyFStrIsQuote(Source[i + 1]) and
        ((i = 1) or (not PyIsIdentCont(Source[i - 1])))) then
    begin
      if fraw then Inc(i);
      q := Source[i + 1];
      runStart := PyFsLen + 1;
      sawTriple := (i + 3 <= n) and (Source[i + 2] = q) and (Source[i + 3] = q);
      i := i + 2;
      if sawTriple then i := i + 2;
      nlHeld := 0;
      PyFsPutCh('(');
      lit := '';
      wroteAny := False;
      inHole := False;
      depth := 0;
      sdEq := 0;
      while i <= n do
      begin
        c := Source[i];
        if not inHole then
        begin
          if (c = q) and not sawTriple then begin Inc(i); break; end;
          if (c = q) and (i + 2 <= n) and (Source[i + 1] = q) and (Source[i + 2] = q) then
          begin
            Inc(i, 3);
            break;
          end;
          { the literal is written out between double quotes }
          if c = '"' then begin lit := lit + '\"'; Inc(i); continue; end;
          if c = #10 then
          begin
            if not sawTriple then ErrorAt(ln, 'Nil Python: an unterminated f-string');
            { an escape in the text; the line itself is put back at the end,
              inside the parentheses, so later lines keep their numbers }
            lit := lit + '\n';
            Inc(nlHeld); Inc(ln); Inc(i);
            continue;
          end;
          if (c = '\') and fraw then
          begin
            lit := lit + '\\';
            Inc(i);
            { the quote behind it, or a second one, does not end the string }
            if (i <= n) and (Source[i] in ['\', '''', '"']) then
            begin
              lit := lit + '\' + Source[i];
              Inc(i);
            end;
            continue;
          end;
          if (c = '\') and (i + 1 <= n) and (Source[i + 1] = #10) then
          begin
            Inc(nlHeld); Inc(ln); Inc(i, 2);     { a line continued }
            continue;
          end;
          if c = '\' then
          begin
            lit := lit + c;
            Inc(i);
            if i <= n then begin lit := lit + Source[i]; Inc(i); end;
            { `\N` and a name in braces is a character, no hole }
            if (i <= n) and (Source[i] = '{') and (Source[i - 1] = 'N') then
              while (i <= n) and not (Source[i - 1] in ['}', #10]) do begin lit := lit + Source[i]; Inc(i); end;
            continue;
          end;
          if (c = '{') and (i + 1 <= n) and (Source[i + 1] = '{') then
          begin lit := lit + '{'; Inc(i, 2); continue; end;
          if (c = '}') and (i + 1 <= n) and (Source[i + 1] = '}') then
          begin lit := lit + '}'; Inc(i, 2); continue; end;
          if c = '{' then
          begin
            { The self-documenting `expr=` form is decided HERE, before
              anything is emitted: the expression TEXT joins the literal, and
              the literal is flushed ahead of the call producing the value. }
            sdEq := PyFStrSelfDocEq(Source, i + 1, n);
            if sdEq > 0 then
            begin
              for sdK := i + 1 to sdEq do lit := lit + Source[sdK];
              sdK := sdEq + 1;
              while (sdK <= n) and (Source[sdK] = ' ') do
              begin lit := lit + ' '; Inc(sdK); end;
            end;
            PyFStrFlush(lit, wroteAny);
            if wroteAny then PyFsPut(' + ');
            { the `=` form defaults to REPR, not str — it yields s='hi', not
              s=hi. An explicit !s or a `:` spec still overrides it below,
              because both swap the call rather than wrapping it. }
            if sdEq > 0 then PyFsPut('pyrepr_of(') else PyFsPut('pystr_of(');
            wroteAny := True;
            inHole := True;
            depth := 0;
            Inc(i);
            continue;
          end;
          lit := lit + c;
          Inc(i);
          continue;
        end;
        { inside a hole }
        if PyFStrIsQuote(c) then
        begin
          hq := c;
          { an f-prefixed string INSIDE the hole is copied through as written
            (prefix and all) and expanded by a second pass -- see the tail }
          if (i > 1) and ((Source[i - 1] = 'f') or (Source[i - 1] = 'F')) and
             ((i = 2) or not PyIsIdentCont(Source[i - 2])) then
            nested := True;
          PyFsPutCh(c);
          Inc(i);
          while (i <= n) and (Source[i] <> hq) do
          begin
            { an ESCAPED quote does not close the string — without this,
              f"...{d['a\'b']}..." ended the hole's string early and the rest
              of the expression was copied as literal text }
            if Source[i] = '\' then
            begin
              PyFsPutCh(Source[i]);
              Inc(i);
              if i > n then Break;
            end;
            PyFsPutCh(Source[i]);
            Inc(i);
          end;
          if i <= n then begin PyFsPutCh(Source[i]); Inc(i); end;
          continue;
        end;
        { the self-documenting `=` is text, not part of the expression — skip
          it and any spaces after it. Matched by POSITION, so the guard that
          decided it (comparison operators, quotes, nesting) lives in exactly
          one place and cannot drift. }
        if (sdEq > 0) and (i = sdEq) then
        begin
          Inc(i);
          while (i <= n) and (Source[i] = ' ') do Inc(i);
          sdEq := 0;
          continue;
        end;
        if (c = '(') or (c = '[') or (c = '{') then Inc(depth)
        else if (c = ')') or (c = ']') or (c = '}') then
        begin
          if (c = '}') and (depth = 0) then
          begin
            PyFsPutCh(')');
            inHole := False;
            Inc(i);
            continue;
          end;
          Dec(depth);
        end
        else if (depth = 0) and (c = '!') and (i + 1 <= n) and
                (Source[i + 1] in ['r', 's', 'a']) and
                (i + 2 <= n) and (Source[i + 2] = '}') then
        begin
          { !r / !s. !s is str(), which is what the hole already emits; !r has
            to quote a STRING and leave everything else alone, so it swaps the
            call rather than wrapping it — pyrepr_of carries the same per-type
            overload set as pystr_of. }
          if Source[i + 1] = 'r' then
            PyFStrSwapLastCall('pyrepr_of(')
          else if Source[i + 1] = 'a' then
            PyFStrSwapLastCall('ascii(')
          else
            { !s used to be a no-op, because the hole was always pystr_of
              already. The self-documenting `expr=` form opens as pyrepr_of, so
              an explicit !s now has to UNDO that default rather than assume it.
              This is what makes `s=` with !s print s=hi, not s='hi'. }
          begin
            { twice: the inner one is str(), and the outer one, a bare hole,
              leaves a string alone. A bare hole asks __format__, !s does not. }
            PyFStrSwapLastCall('pystr_of(pystr_of(');
            PyFsPutCh(')');
          end;
          PyFsPutCh(')');
          inHole := False;
          Inc(i, 3);
          continue;
        end
        else if (depth = 0) and (c = '!') and (i + 1 <= n) and (Source[i + 1] = '=') then
        begin
          { `!=` is the INEQUALITY OPERATOR, not a conversion. Every f-string
            containing one failed to compile — `f"...{a != b}..."` — because the
            conversion arm claims any `!` at depth 0. The `!r`/`!s` arm above
            requires the hole to END right after, so reaching here with a `=`
            next means an operator, unambiguously.
            bug-nilpy-fstring-hole-cannot-contain-an-inequality }
          PyFsPutCh(c);
          PyFsPutCh('=');
          Inc(i, 2);
          continue;
        end
        else if (depth = 0) and (c = '!') and (i + 2 <= n) and
                (Source[i + 1] in ['r', 's', 'a']) and
                (Source[i + 2] = ':') then
        begin
          { `{x!r:>8}` -- a conversion AND a format spec, which CPython applies
            in that order: the spec formats the converted STRING. Remembered
            here and applied by the ':' arm below, which wraps the hole as
            pyformat_of(pyrepr_of(x), ">8"). }
          if Source[i + 1] = 'r' then convCall := 'pyrepr_of'
          else if Source[i + 1] = 'a' then convCall := 'ascii' else convCall := 'pystr_of';
          Inc(i, 2);       { onto the ':' }
          continue;
        end
        else if (depth = 0) and (c = '!') then
          ErrorAt(ln, 'Nil Python: an f-string conversion is !r, !s or !a')
        else if (depth = 0) and (c = ':') then
        begin
          { A format spec. Captured verbatim and passed to the runtime as a
            STRING rather than compiled here: the spec mini-language belongs
            with the formatting code, and keeping it in one place is what
            stops the parser and the formatter from disagreeing about what
            "05x" means. pyformat_of rejects anything it does not implement,
            at run time, by name. }
          if convCall <> '' then
          begin
            PyFStrSwapLastCall('pyformat_of(' + convCall + '(');
            PyFsPutCh(')');
            convCall := '';
          end
          else
            PyFStrSwapLastCall('pyformat_of(');
          PyFsPut(', "');
          Inc(i);
          while (i <= n) and (Source[i] <> '}') do
          begin
            if (Source[i] = #10) or (Source[i] = '"') then
              ErrorAt(ln, 'Nil Python: an f-string format spec must be a plain literal');
            { A NESTED replacement field inside the spec — a computed
              precision, which is how a report makes its decimal places
              configurable. The spec is still a string handed to the formatter,
              so the nested hole becomes a CONCATENATION rather than a second
              grammar: a spec of dot, open-brace, n, close-brace, f emits
              '"." + pystr_of(n) + "f"'. Taken literally before this, the
              formatter met a spec ending mid-field and said so at run time.
              (The shape is spelled out in words here on purpose: a brace
              comment ENDS at the first closing brace it contains, which is how
              this very block first failed to compile.)
              bug-nilpy-builtin-surface-gaps-found-by-the-2026-08-12-sweep item 3 }
            if Source[i] = '{' then
            begin
              PyFsPut('" + pystr_of(');
              Inc(i);
              while (i <= n) and (Source[i] <> '}') do
              begin
                if (Source[i] = #10) or (Source[i] = '"') then
                  ErrorAt(ln, 'Nil Python: a nested f-string spec field must be '
                            + 'a plain expression');
                PyFsPutCh(Source[i]);
                Inc(i);
              end;
              if i > n then ErrorAt(ln, 'Nil Python: an unterminated f-string hole');
              PyFsPut(') + "');
              Inc(i);        { step past the nested field's closing brace }
            end
            else
            begin
              PyFsPutCh(Source[i]);
              Inc(i);
            end;
          end;
          if i > n then ErrorAt(ln, 'Nil Python: an unterminated f-string hole');
          PyFsPut('")');
          inHole := False;
          Inc(i);
          continue;
        end;
        if c = #10 then Inc(ln);                 { inside the call's parentheses }
        PyFsPutCh(c);
        Inc(i);
      end;
      if inHole then ErrorAt(ln, 'Nil Python: an unterminated f-string hole');
      PyFStrFlush(lit, wroteAny);
      if not wroteAny then PyFsPut('""');
      while nlHeld > 0 do begin PyFsPutCh(#10); Dec(nlHeld); end;
      PyFsPutCh(')');
      { adjacent literal after this f-string -> implicit concatenation }
      PyFsJoinAdjacent(runStart, PyFsAdjacentStringAt(Source, i, n, pdepth));
      continue;
    end;
    if c = #10 then Inc(ln);
    { Braces count too: a dict/set display continues a logical line exactly as
      parentheses and brackets do, so a string literal wrapped across lines
      inside one is still ADJACENT. Without `{`/`}` here,
      `{"k": "aa "\n      "bb"}` spliced nothing and the parser met the second
      literal where it wanted the closing brace — a compile error, and the
      idiom html5lib/constants.py is written in. }
    if (c = '(') or (c = '[') or (c = '{') then Inc(pdepth)
    else if (c = ')') or (c = ']') or (c = '}') then begin if pdepth > 0 then Dec(pdepth); end;
    PyFsPutCh(c);
    Inc(i);
  end;
  Source := PyFsDone;
  { A NESTED f-string, f"{f'{w}x':>8}": the inner one sat in a hole, where a
    quoted string is copied verbatim, so it came out as the identifier `f`
    beside a plain string ("undefined variable (f)"). The output is ordinary
    source again, so one more pass expands what the first left behind; each
    pass removes one level of nesting.
    feature-nilpy-fstring-nested-spec-and-nested-fstring }
  if nested then PyExpandFStrings;
end;

function PyTrailingDotFloat(P: Integer): Boolean;
{ At a '.' that ends a digit run: does the dot belong to the number? True when
  it terminates the literal (`5.`, `5.)`, `5. + 1`) or introduces an exponent
  (`5.e3`); false for `5.real`, which stays an integer and a selector the way
  it does today. bug-nilpy-bare-dot-float-literals-do-not-lex }
begin
  PyTrailingDotFloat := False;
  if (P > Length(Source)) or (Source[P] <> '.') then Exit;
  if P >= Length(Source) then begin PyTrailingDotFloat := True; Exit; end;
  if (Source[P + 1] = 'e') or (Source[P + 1] = 'E') then
  begin
    PyTrailingDotFloat := ((P + 2 <= Length(Source)) and
                           (Source[P + 2] in ['0'..'9'])) or
                          ((P + 3 <= Length(Source)) and
                           ((Source[P + 2] = '+') or (Source[P + 2] = '-')) and
                           (Source[P + 3] in ['0'..'9']));
    Exit;
  end;
  PyTrailingDotFloat := not ((Source[P + 1] = '.') or PyIsIdentCont(Source[P + 1]));
end;

{ `cnt` hex digits at src[at..], as a value; False (v untouched) unless all
  `cnt` are present and hex. Serves the \x, \u and \U escapes. }
function PyHexRun(const src: AnsiString; at, cnt: Integer; var v: Int64): Boolean;
var k: Integer; d: Int64;
begin
  Result := False;
  if at + cnt - 1 > Length(src) then Exit;
  d := 0;
  for k := at to at + cnt - 1 do
    case src[k] of
      '0'..'9': d := d * 16 + Ord(src[k]) - Ord('0');
      'a'..'f': d := d * 16 + Ord(src[k]) - Ord('a') + 10;
      'A'..'F': d := d * 16 + Ord(src[k]) - Ord('A') + 10;
    else Exit;
    end;
  v := d;
  Result := True;
end;

{ Append a numeric escape's value. In a BYTES literal it is one raw byte. In a
  STR literal it is a CODE POINT, and a NilPy str is UTF-8, so anything past
  ASCII is its UTF-8 sequence: "\xe9" is the same one-character string as a
  literal e-acute, and encodes to [195, 169] exactly as CPython's does. It
  used to append the raw byte for every literal, which made "\xe9" a lone
  invalid byte that encode("utf-8") passed through as [233]. }
procedure PyAppendCodePoint(var s: AnsiString; cp: Int64; asByte: Boolean);
begin
  if asByte or (cp < $80) then AppendChar(s, Chr(cp and $FF))
  else if cp < $800 then
  begin
    AppendChar(s, Chr($C0 or (cp shr 6)));
    AppendChar(s, Chr($80 or (cp and $3F)));
  end
  else if cp < $10000 then
  begin
    AppendChar(s, Chr($E0 or (cp shr 12)));
    AppendChar(s, Chr($80 or ((cp shr 6) and $3F)));
    AppendChar(s, Chr($80 or (cp and $3F)));
  end
  else
  begin
    AppendChar(s, Chr($F0 or (cp shr 18)));
    AppendChar(s, Chr($80 or ((cp shr 12) and $3F)));
    AppendChar(s, Chr($80 or ((cp shr 6) and $3F)));
    AppendChar(s, Chr($80 or (cp and $3F)));
  end;
end;

{ `class P:` with a body line `k = 1; j = 2`. Python allows several simple
  statements on one line, and at a class body's own level each is a separate
  member. The program loop, PyParseBlock and the module loop consume the ';',
  but a class body is read by TOKEN-LEVEL scanners as well as by its parser --
  the member pre-pass (PyRegisterClassMembers) keys every attribute on "an
  identifier at the start of a line", and every skip in it runs to the next
  NEWLINE -- so `j` was never registered and `P.j` failed with "class method
  not found: j" (and a method alias or annotated attribute after a ';' would
  be lost the same way). As with the one-line suite above, the shape is
  normalised here, once, for every reader: within a class body at the body's
  own indentation, on a line that begins with a name or a string, a ';'
  outside brackets IS a NEWLINE, and becomes one.

  Not a one-line `def f(self): a; b` -- the lexer already made that an indented
  suite, one level deeper, where the ';' belongs to the def and PyParseBlock
  handles it -- and not a line opened by a compound keyword spelled as a name
  (`with`, `async`, `match`), whose ';' belongs to its suite.
  bug-n-semicolon-separated-class-attributes-lose-all-but-the-first }
procedure PyClassBodySemicolons(lo, hi: Integer);
var i, k, depth, brackets: Integer; lineFirst: TTokenKind; lineOk, atStart: Boolean;
    w: AnsiString;
begin
  for i := lo to hi - 1 do
  begin
    if Tokens[i].Kind <> tkClass then Continue;
    { the header's ':' then NEWLINE INDENT; anything else is not a class body }
    k := i + 1;
    brackets := 0;
    while (k < hi) and not ((brackets = 0) and (Tokens[k].Kind = tkColon)) and
          (Tokens[k].Kind <> tkNewline) do
    begin
      if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(brackets)
      else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(brackets);
      Inc(k);
    end;
    if (k + 2 >= hi) or (Tokens[k].Kind <> tkColon) or
       (Tokens[k + 1].Kind <> tkNewline) or (Tokens[k + 2].Kind <> tkIndent) then Continue;
    k := k + 3;
    depth := 0; brackets := 0; atStart := True; lineOk := False;
    lineFirst := tkEOF;
    while k < hi do
    begin
      case Tokens[k].Kind of
        tkIndent: begin Inc(depth); atStart := True; end;
        tkDedent: begin Dec(depth); atStart := True; if depth < 0 then Break; end;
        tkNewline: atStart := True;
      else
        begin
          if atStart then
          begin
            atStart := False;
            lineFirst := Tokens[k].Kind;
            lineOk := (depth = 0) and (lineFirst in [tkIdent, tkString]);
            if lineOk and (lineFirst = tkIdent) then
            begin
              w := GetTokenStrFromRaw(Tokens[k].SOffset, Tokens[k].SLen);
              if (w = 'with') or (w = 'async') or (w = 'match') then lineOk := False;
            end;
            brackets := 0;
          end;
          if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(brackets)
          else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(brackets)
          else if (Tokens[k].Kind = tkSemicolon) and lineOk and (brackets = 0) then
          begin
            Tokens[k].Kind := tkNewline;
            atStart := True;
          end;
        end;
      end;
      Inc(k);
    end;
  end;
end;

{ ---- user decorators (feature-nilpy-user-defined-decorators) -------------
  `@d` over `def g(...)` IS `g = d(g)` after the def; that is the whole of
  Python's semantics, stacking included (`@a` then `@b` is `a(b(g))`) and the
  `@d(arg)` factory form, whose decorator expression is itself a call. So the
  lexer lowers it: the decorator lines are held back instead of emitted, the
  def's NAME is emitted as a hidden one, and when the DEDENT that closes the
  body is emitted the line `g = d(<hidden>)` follows it. Everything after the
  lexer sees an ordinary def and an ordinary assignment of a callable value;
  inside the body a recursive `g(...)` names the DECORATED binding, exactly as
  in CPython.

  The recognised decorators keep their own lowering and are never touched
  here (@dataclass, @overload, @property, @staticmethod, @classmethod and the
  `.setter` family), nor is anything in a CLASS body: a method is not a name
  that can be rebound by a later statement in this compiler. `@contextmanager`
  is DROPPED.

  What the rename is visible in: `__name__` of an undecorated-through function
  (a decorator that returns its argument) reads the hidden name. }

{ The text a token carries in the shared pool (identifiers, strings, and the
  spelled numbers), or '' for a punctuation token. }
function PyLexTokText(i: Integer): AnsiString;
var k: Integer;
begin
  SetLength(Result, Tokens[i].SLen);
  for k := 1 to Tokens[i].SLen do Result[k] := TokChars[Tokens[i].SOffset + k - 1];
end;

{ The decorator line Tokens[lo] = '@' .. hi-1: 0 = leave it alone (recognised,
  or not a dotted name at all), 1 = a general decorator to lower, 2 = a
  `contextmanager` to drop. Keyed on the LAST name of the dotted chain, so
  `@dataclasses.dataclass` and `@typing.overload` stay recognised. }
{ Is the `deprecated` of the decorator at lo the one of module warnings? }
function PyLexDeprecatedIs(lo: Integer): Boolean;
var k: Integer;
begin
  Result := (Tokens[lo + 2].Kind = tkDot) and (PyLexTokText(lo + 1) = 'warnings');
  if Result or (Tokens[lo + 2].Kind = tkDot) then Exit;
  for k := lo - 1 downto 3 do
    if (Tokens[k].Kind = tkIdent) and (PyLexTokText(k) = 'deprecated') then
    begin
      if Tokens[k - 1].Kind = tkFunction then Exit;       { the program's own }
      lo := k;
      while (lo > 1) and not (Tokens[lo].Kind in [tkUses, tkNewline]) do Dec(lo);
      if (Tokens[lo].Kind = tkUses) and (Tokens[lo - 1].Kind = tkIdent) then
      begin
        Result := PyLexTokText(lo - 1) = 'warnings';
        Exit;
      end;
    end;
end;

function PyLexDecoratorKind(lo, hi: Integer): Integer;
var i: Integer; last: AnsiString;
begin
  Result := 0;
  i := lo + 1;
  if (i >= hi) or (Tokens[i].Kind <> tkIdent) then Exit;
  last := PyLexTokText(i);
  Inc(i);
  while (i + 1 < hi) and (Tokens[i].Kind = tkDot) and (Tokens[i + 1].Kind = tkIdent) do
  begin
    last := PyLexTokText(i + 1);
    Inc(i, 2);
  end;
  if (last = 'dataclass') or (last = 'overload') or (last = 'property') or
     (last = 'staticmethod') or (last = 'classmethod') or (last = 'setter') or
     (last = 'getter') or (last = 'deleter') or (last = 'abstractproperty') or
     (last = 'abstractclassmethod') or (last = 'abstractstaticmethod') then Exit;
  { warnings.deprecated: PySubDeprecated }
  if (last = 'deprecated') and (i < hi) and (Tokens[i].Kind = tkLParen) and PyLexDeprecatedIs(lo) then Exit;
  { a generator's cursor is a context manager as it is (TPyIter.__enter__) }
  if last = 'contextmanager' then begin Result := 2; Exit; end;
  Result := 1;
end;

{ Does the next CODE line after position p (the end of a decorator line) start
  with `def`, skipping blank lines, comment lines and further decorator lines?
  Asked before a decorator is held back, so a decorated CLASS (or anything
  else) keeps today's path and today's diagnostic. }
function PyLexNextCodeIsDef(p: Integer): Boolean;
var q: Integer;
begin
  Result := False;
  q := p;
  while q <= Length(Source) do
  begin
    while (q <= Length(Source)) and (Source[q] <> #10) do Inc(q);
    Inc(q);
    while (q <= Length(Source)) and ((Source[q] = ' ') or (Source[q] = #9)) do Inc(q);
    if q > Length(Source) then Exit;
    if (Source[q] = #10) or (Source[q] = #13) or (Source[q] = '#') or (Source[q] = '@') then
      Continue;
    { `async def` }
    if (Copy(Source, q, 5) = 'async') and (Source[q + 5] in [' ', #9]) then
    begin
      q := q + 5;
      while (Source[q] = ' ') or (Source[q] = #9) do Inc(q);
    end;
    Result := (q + 3 <= Length(Source)) and (Source[q] = 'd') and
              (Source[q + 1] = 'e') and (Source[q + 2] = 'f') and
              ((Source[q + 3] = ' ') or (Source[q + 3] = #9));
    Exit;
  end;
end;

procedure PyDecStore(k: TTokenKind; iv: Int64; const sv: AnsiString);
begin
  if PyDecTokCount > High(PyDecTokK) then Error('Nil Python: too many decorator tokens in one file');
  PyDecTokK[PyDecTokCount] := k;
  PyDecTokI[PyDecTokCount] := iv;
  PyDecTokS[PyDecTokCount] := sv;
  Inc(PyDecTokCount);
end;

{ Hold the decorator line Tokens[lo+1 .. hi-1] (the expression after '@'). }
procedure PyDecHold(lo, hi: Integer);
var i: Integer;
begin
  if PyDecPendCount > High(PyDecPendLo) then Error('Nil Python: too many stacked decorators');
  PyDecPendLo[PyDecPendCount] := PyDecTokCount;
  for i := lo + 1 to hi - 1 do
    PyDecStore(Tokens[i].Kind, Tokens[i].IVal, PyLexTokText(i));
  PyDecPendHi[PyDecPendCount] := PyDecTokCount;
  Inc(PyDecPendCount);
end;

{ The def header whose name is Tokens[nameTok]: rename it, and queue
  `name = d1(d2(..(hidden)..))` for the DEDENT that returns to `level`. }
procedure PyDecBindDef(nameTok, level: Integer);
var name, hidden: AnsiString; d, i, lo: Integer;
begin
  name := PyLexTokText(nameTok);
  Inc(PyDecSeq);
  hidden := '__pxxdec' + PyIntLiteralText(PyDecSeq) + '_' + name;
  { the name token, re-pointed at the hidden spelling in the pool }
  Tokens[nameTok].SOffset := TokCharLen;
  Tokens[nameTok].SLen := Length(hidden);
  if not TokCharFits(TokCharLen + Length(hidden) + 1) then Error('token char buffer overflow');
  for i := 1 to Length(hidden) do
  begin
    TokChars[TokCharLen] := hidden[i];
    Inc(TokCharLen);
  end;
  if PyDecCloseCount > High(PyDecCloseLo) then Error('Nil Python: decorated defs nested too deeply');
  lo := PyDecTokCount;
  PyDecStore(tkIdent, 0, name);
  PyDecStore(tkAssign, 0, '');
  for d := 0 to PyDecPendCount - 1 do
  begin
    for i := PyDecPendLo[d] to PyDecPendHi[d] - 1 do
      PyDecStore(PyDecTokK[i], PyDecTokI[i], PyDecTokS[i]);
    PyDecStore(tkLParen, 0, '');
  end;
  PyDecStore(tkIdent, 0, hidden);
  for d := 0 to PyDecPendCount - 1 do PyDecStore(tkRParen, 0, '');
  PyDecStore(tkNewline, 0, '');
  PyDecCloseLevel[PyDecCloseCount] := level;
  PyDecCloseLo[PyDecCloseCount] := lo;
  PyDecCloseHi[PyDecCloseCount] := PyDecTokCount;
  PyDecCloseLine[PyDecCloseCount] := Tokens[nameTok].Line;
  Inc(PyDecCloseCount);
  PyDecPendCount := 0;
end;

{ After a DEDENT: emit every queued assignment whose def sat at `level`. }
procedure PyDecFlush(level: Integer);
var i: Integer;
begin
  while (PyDecCloseCount > 0) and (PyDecCloseLevel[PyDecCloseCount - 1] = level) do
  begin
    Dec(PyDecCloseCount);
    for i := PyDecCloseLo[PyDecCloseCount] to PyDecCloseHi[PyDecCloseCount] - 1 do
      PyEmitToken(PyDecTokK[i], PyDecTokI[i], PyDecCloseLine[PyDecCloseCount], PyDecTokS[i]);
  end;
end;

{ A METHOD'S RECEIVER IS ITS FIRST PARAMETER, WHATEVER IT IS CALLED.

  Python binds an instance method's receiver by POSITION; `self` is only a
  convention. The compiler reads the spelling in some twenty places -- field
  discovery in `__init__`, the receiver type of `self.x`, the implicit-self
  parameter itself -- so `def get(zz): return zz.x` segfaulted and
  `def __init__(s, v): s.x = v` never created `x`. The @classmethod path was
  already right for any spelling because it binds by position.

  One rule, served once, here: in a class body, an undecorated (or
  @property-family) def whose first parameter is not `self` has that name
  renamed to `self` throughout its own body, so every downstream reader sees
  the conventional spelling. @staticmethod has no receiver and @classmethod
  binds its own by position; both are left alone.

  Not renamed: an attribute (`x.zz`, preceded by '.'), a keyword-argument
  label (`f(zz=1)`, '=' inside brackets), and nothing at all when the body
  already says `self` for something else -- renaming would merge two names.
  bug-n-a-method-receiver-parameter-must-be-literally-named-self-or-every-argument-shifts }
procedure PyClassReceiverSelf(lo, hi: Integer);
var i, k, j, e, depth, brackets, bodyEnd, d, selfOff: Integer;
    atStart, skipNext, hasSelf: Boolean; rname, w: AnsiString;
begin
  selfOff := -1;
  for i := lo to hi - 1 do
  begin
    if Tokens[i].Kind <> tkClass then Continue;
    k := i + 1;
    brackets := 0;
    while (k < hi) and not ((brackets = 0) and (Tokens[k].Kind = tkColon)) and
          (Tokens[k].Kind <> tkNewline) do
    begin
      if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(brackets)
      else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(brackets);
      Inc(k);
    end;
    if (k + 2 >= hi) or (Tokens[k].Kind <> tkColon) or
       (Tokens[k + 1].Kind <> tkNewline) or (Tokens[k + 2].Kind <> tkIndent) then Continue;
    k := k + 3;
    depth := 0; atStart := True; skipNext := False;
    while k < hi do
    begin
      case Tokens[k].Kind of
        tkIndent: begin Inc(depth); atStart := True; end;
        tkDedent: begin Dec(depth); atStart := True; if depth < 0 then Break; end;
        tkNewline: atStart := True;
      else
        begin
          if atStart and (depth = 0) then
          begin
            atStart := False;
            if Tokens[k].Kind = tkAt then
            begin
              { the decorator's last dotted name }
              w := '';
              j := k + 1;
              while (j < hi) and (Tokens[j].Kind in [tkIdent, tkDot]) do
              begin
                if Tokens[j].Kind = tkIdent then w := PyLexTokText(j);
                Inc(j);
              end;
              if (w = 'staticmethod') or (w = 'classmethod') then skipNext := True;
            end
            else if Tokens[k].Kind = tkFunction then
            begin
              if (not skipNext) and (k + 4 < hi) and
                 (Tokens[k + 1].Kind = tkIdent) and (Tokens[k + 2].Kind = tkLParen) and
                 (Tokens[k + 3].Kind = tkIdent) and
                 (Tokens[k + 4].Kind in [tkComma, tkRParen, tkColon]) then
              begin
                rname := PyLexTokText(k + 3);
                if rname <> 'self' then
                begin
                  { the def's extent: its header line, then an indented suite
                    or the rest of a one-line body }
                  e := k + 2; brackets := 0;
                  while (e < hi) and not ((brackets = 0) and (Tokens[e].Kind = tkColon)) do
                  begin
                    if Tokens[e].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(brackets)
                    else if Tokens[e].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(brackets);
                    Inc(e);
                  end;
                  if (e + 2 < hi) and (Tokens[e + 1].Kind = tkNewline) and
                     (Tokens[e + 2].Kind = tkIndent) then
                  begin
                    bodyEnd := e + 3; d := 1;
                    while (bodyEnd < hi) and (d > 0) do
                    begin
                      if Tokens[bodyEnd].Kind = tkIndent then Inc(d)
                      else if Tokens[bodyEnd].Kind = tkDedent then Dec(d);
                      Inc(bodyEnd);
                    end;
                  end
                  else
                  begin
                    bodyEnd := e;
                    while (bodyEnd < hi) and (Tokens[bodyEnd].Kind <> tkNewline) do Inc(bodyEnd);
                  end;
                  hasSelf := False;
                  for j := k + 3 to bodyEnd - 1 do
                    if (Tokens[j].Kind = tkIdent) and (PyLexTokText(j) = 'self') then
                      hasSelf := True;
                  if not hasSelf then
                  begin
                    if selfOff < 0 then
                    begin
                      if not TokCharFits(TokCharLen + 4 + 1) then Error('token char buffer overflow');
                      selfOff := TokCharLen;
                      TokChars[TokCharLen] := 's'; TokChars[TokCharLen + 1] := 'e';
                      TokChars[TokCharLen + 2] := 'l'; TokChars[TokCharLen + 3] := 'f';
                      Inc(TokCharLen, 4);
                    end;
                    brackets := 0;
                    for j := k + 2 to bodyEnd - 1 do
                    begin
                      if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(brackets)
                      else if Tokens[j].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(brackets)
                      else if (Tokens[j].Kind = tkIdent) and (PyLexTokText(j) = rname) and
                              (Tokens[j - 1].Kind <> tkDot) and
                              not ((brackets > 0) and (j > k + 3) and (j + 1 < hi) and
                                   (Tokens[j + 1].Kind = tkAssign)) then
                      begin
                        Tokens[j].SOffset := selfOff;
                        Tokens[j].SLen := 4;
                      end;
                    end;
                  end;
                end;
              end;
              skipNext := False;
            end
            else
              skipNext := False;
          end;
        end;
      end;
      Inc(k);
    end;
  end;
end;

{ ---- conditional module-level defs (bug-n-a-def-inside-a-taken-branch-does-not-rebind-the-name)
  A module name bound by TWO OR MORE `def` statements, at least one of them
  inside a module-level suite (`if`/`else`/`try`/`except`/`for`/`while`/`with`),
  is bound by whichever def statement RAN LAST:

      if sys.platform == "win32":
          def plat(): return "w"
      else:
          def plat(): return "p"

  The compiler resolves a def name statically (one shell per def, ordered by
  position), and no position can say which arm ran, so the call silently took
  the first arm. Lowered here the way a decorator is: each such def gets a
  hidden name and the line `plat = <hidden>` follows its body, so the name is a
  module variable holding a callable value, rebound when the def statement
  executes, as in CPython. `__name__` still reads `plat` (PySigDisplayName strips
  the __pxxdec prefix).

  Only names with a CONDITIONAL def among several. A single conditional def
  keeps its shell (it works, and stays a direct call). Two depth-0 defs keep the
  positional machinery. A name is left alone entirely when any of its defs is
  decorated (the decorator lowering already owns that binding). A generator
  def is fine: its value is its factory (PyGenFactoryFor). }
function PyNcIs(k: Integer; const nm: AnsiString): Boolean; forward;
procedure PyNcSetName(k: Integer; const nm: AnsiString); forward;

{ ...and one conditional def of a name that an import binds as well: `from os
  import startfile` with a def in the `except ImportError:`. }
function PyImportsName(lo, hi: Integer; const nm: AnsiString): Boolean;
var i, u: Integer;
begin
  Result := False;
  u := -1;
  for i := lo to hi - 2 do
    if Tokens[i].Kind = tkUses then u := i
    else if Tokens[i].Kind in [tkNewline, tkSemicolon] then u := -1
    else if (u >= 0) and PyNcIs(i, nm) and (Tokens[i - 1].Kind <> tkDot) and
            (Tokens[i + 1].Kind <> tkDot) and not PyNcIs(i + 1, 'as') then
    begin
      Result := True;
      Exit;
    end;
end;

procedure PyCondDefRebind(lo, hi: Integer);
const CDR_MAX = 256;
var k, m, depth, n, a, b, bdepth, br, insPos, i: Integer;
    opq: array[0..255] of Boolean;
    lineKind: TTokenKind;
    dTok, dIns: array[0..CDR_MAX-1] of Integer;
    dName: array[0..CDR_MAX-1] of AnsiString;
    dCond, dBad, dDo: array[0..CDR_MAX-1] of Boolean;
    anyCond, anyBad: Boolean; cnt: Integer;
    hidden, nm: AnsiString;
    ins: array[0..3] of TRawToken;
begin
  n := 0;
  depth := 0;
  opq[0] := False;
  lineKind := tkEOF;
  k := lo;
  while k < hi do
  begin
    if ((k = lo) or (Tokens[k - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon])) and
       not (Tokens[k].Kind in [tkIndent, tkDedent, tkNewline]) then
    begin
      lineKind := Tokens[k].Kind;
      if (lineKind = tkIdent) and (k + 1 < hi) and (Tokens[k + 1].Kind = tkFunction) and
         (PyLexTokText(k) = 'async') then
        lineKind := tkFunction
      else if (lineKind = tkFunction) and (depth <= 255) and (not opq[depth]) and
              (k + 1 < hi) and (Tokens[k + 1].Kind = tkIdent) and (n < CDR_MAX) then
      begin
        nm := PyLexTokText(k + 1);
        if Copy(nm, 1, 8) <> '__pxxdec' then
        begin
          dTok[n] := k;
          dName[n] := nm;
          dCond[n] := depth > 0;
          dDo[n] := False;
          { decorated: the previous line starts with '@' }
          dBad[n] := False;
          if (k - 1 >= lo) and (Tokens[k - 1].Kind = tkNewline) then
          begin
            m := k - 2;
            while (m >= lo) and not (Tokens[m].Kind in [tkNewline, tkIndent, tkDedent]) do Dec(m);
            if (m + 1 < k) and (Tokens[m + 1].Kind = tkAt) then dBad[n] := True;
          end;
          { the header's ':' at bracket depth 0, then the body }
          m := k + 2;
          br := 0;
          while (m < hi) and not ((br = 0) and (Tokens[m].Kind = tkColon)) do
          begin
            if Tokens[m].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
            else if Tokens[m].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br);
            Inc(m);
          end;
          insPos := -1;
          if (m + 2 < hi) and (Tokens[m + 1].Kind = tkNewline) and (Tokens[m + 2].Kind = tkIndent) then
          begin
            bdepth := 0;
            i := m + 2;
            while i < hi do
            begin
              if Tokens[i].Kind = tkIndent then Inc(bdepth)
              else if Tokens[i].Kind = tkDedent then
              begin
                Dec(bdepth);
                if bdepth = 0 then begin insPos := i + 1; Break; end;
              end;
              Inc(i);
            end;
          end
          else
          begin
            i := m + 1;
            while (i < hi) and (Tokens[i].Kind <> tkNewline) do Inc(i);
            if i < hi then insPos := i + 1;
          end;
          if insPos < 0 then dBad[n] := True;
          dIns[n] := insPos;
          Inc(n);
        end;
      end;
    end;
    if Tokens[k].Kind = tkIndent then
    begin
      if depth < 255 then
        opq[depth + 1] := opq[depth] or (lineKind = tkFunction) or (lineKind = tkClass);
      Inc(depth);
    end
    else if Tokens[k].Kind = tkDedent then Dec(depth);
    Inc(k);
  end;
  { which names qualify }
  for a := 0 to n - 1 do
  begin
    cnt := 0; anyCond := False; anyBad := False;
    for b := 0 to n - 1 do
      if dName[b] = dName[a] then
      begin
        Inc(cnt);
        if dCond[b] then anyCond := True;
        if dBad[b] then anyBad := True;
      end;
    dDo[a] := (cnt >= 2) and anyCond and not anyBad;
    if (cnt = 1) and anyCond and not anyBad then dDo[a] := PyImportsName(lo, hi, dName[a]);
  end;
  { rewrite, LAST def first, so an insertion never moves a def still to do }
  for a := n - 1 downto 0 do
    if dDo[a] then
    begin
      k := dTok[a];
      Inc(PyDecSeq);
      hidden := '__pxxdec' + PyIntLiteralText(PyDecSeq) + '_' + dName[a];
      if not TokCharFits(TokCharLen + 2 * Length(hidden) + Length(dName[a]) + 1) then
        Error('token char buffer overflow');
      Tokens[k + 1].SOffset := TokCharLen;
      Tokens[k + 1].SLen := Length(hidden);
      for i := 1 to Length(hidden) do
      begin
        TokChars[TokCharLen] := hidden[i];
        Inc(TokCharLen);
      end;
      { `name = hidden NEWLINE` }
      ins[0].Kind := tkIdent; ins[0].IVal := 0; ins[0].Line := Tokens[k].Line;
      ins[0].SOffset := TokCharLen; ins[0].SLen := Length(dName[a]);
      for i := 1 to Length(dName[a]) do
      begin
        TokChars[TokCharLen] := dName[a][i];
        Inc(TokCharLen);
      end;
      ins[1].Kind := tkAssign; ins[1].IVal := 0; ins[1].Line := Tokens[k].Line;
      ins[1].SOffset := 0; ins[1].SLen := 0;
      ins[2].Kind := tkIdent; ins[2].IVal := 0; ins[2].Line := Tokens[k].Line;
      ins[2].SOffset := Tokens[k + 1].SOffset; ins[2].SLen := Tokens[k + 1].SLen;
      ins[3].Kind := tkNewline; ins[3].IVal := 0; ins[3].Line := Tokens[k].Line;
      ins[3].SOffset := 0; ins[3].SLen := 0;
      InsertTokens(dIns[a], ins, 4);
      hi := hi + 4;
    end;
  { `from os import getuid as f` beside such a def: the import gets the hidden
    name, and `f = <hidden>` behind it stores the variable }
  for a := 0 to n - 1 do
  begin
    if not dDo[a] then Continue;
    k := hi - 2;
    while k > lo + 2 do
    begin
      if PyNcIs(k, dName[a]) and PyNcIs(k - 1, 'as') and (Tokens[k - 2].Kind = tkIdent) and
         (Tokens[k + 1].Kind in [tkNewline, tkComma, tkRParen, tkSemicolon]) then
      begin
        m := k;
        while (m > lo) and not (Tokens[m - 1].Kind in [tkNewline, tkIndent, tkDedent, tkSemicolon, tkColon]) do Dec(m);
        i := k;
        while (i < hi) and not (Tokens[i].Kind in [tkNewline, tkEOF]) do Inc(i);
        if PyNcIs(m, 'from') and (Tokens[i].Kind = tkNewline) then
        begin
          Inc(PyDecSeq);
          hidden := '_pxxdi' + PyIntLiteralText(PyDecSeq) + '_' + dName[a];
          for m := 0 to 3 do begin ins[m].IVal := 0; ins[m].Line := Tokens[k].Line; ins[m].SOffset := 0; ins[m].SLen := 0; end;
          ins[0] := Tokens[k];
          PyNcSetName(k, hidden);
          ins[1].Kind := tkAssign;
          ins[2] := Tokens[k];
          ins[3].Kind := tkNewline;
          InsertTokens(i + 1, ins, 4);
          hi := hi + 4;
        end;
      end;
      Dec(k);
    end;
  end;
end;

{ ---- nested and function-local classes -----------------------------------
  The class namespace is flat, so a class statement inside another class body
  was registered under its bare name (`Outer.Inner` was refused, and two
  classes with a `Meta` each shared one), and one inside a def was refused.

  Both are lowered here, on the tokens, before anything records a position:

    class Outer:                      class Outer.Inner:
        class Inner:           =>         ...
            ...                       class Outer:
        kind = Inner                      Inner = Outer.Inner
                                          kind = Outer.Inner

  where `Outer.Inner` is ONE identifier token -- CPython's __qualname__, so
  repr is right for free and __name__ is what follows the last dot. The class
  attribute carries `self.Inner(..)`, `obj.Inner` and an override in a
  subclass; the three tokens `Outer . Inner` elsewhere in the module become the
  one token, so the positions that need a class by name (a base, an annotation,
  an except clause) have one. That is skipped when the module stores to
  `Outer.Inner`.

  A class inside a def moves in front of the outermost enclosing statement,
  under a hidden name every use in that def is renamed to -- when nothing can
  tell: its body reads no local of an enclosing def, its class-level values
  are immutable literals and nothing stores to them through the class.
  Otherwise the statement stays where it is and the parser refuses it. What
  differs from CPython: two calls of the def give the same class object.
  bug-n-a-nested-class-is-hoisted-to-module-scope-and-is-not-an-attribute-of-its-enclosing-class
  feature-n-a-class-statement-inside-a-def-is-refused }

const NC_SKIP = -77;   { IVal of a class token the hoist leaves where it is }
      NC_RESET = -79;  { the dot of a store PySubLocalVals wrote behind the class }
      NC_CAPS = -78;   { one whose captures PySubCaptureClass turned into attributes }
      PY_LOCAL_CLS = '__pxxloc_';   { `make__pxxloc_P` is `make.<locals>.P` }

function PyNcIs(k: Integer; const nm: AnsiString): Boolean;
var i: Integer;
begin
  Result := False;
  if (Tokens[k].Kind <> tkIdent) or (Tokens[k].SLen <> Length(nm)) then Exit;
  for i := 1 to Length(nm) do
    if TokChars[Tokens[k].SOffset + i - 1] <> nm[i] then Exit;
  Result := True;
end;

procedure PyNcSetName(k: Integer; const nm: AnsiString);
var i: Integer;
begin
  if not TokCharFits(TokCharLen + Length(nm) + 1) then Error('token char buffer overflow');
  Tokens[k].Kind := tkIdent;
  Tokens[k].SOffset := TokCharLen;
  Tokens[k].SLen := Length(nm);
  for i := 1 to Length(nm) do
  begin
    TokChars[TokCharLen] := nm[i];
    Inc(TokCharLen);
  end;
end;

function PyNcLineStart(k, lo: Integer): Boolean;
begin
  Result := (k = lo) or (Tokens[k - 1].Kind in [tkNewline, tkIndent, tkDedent]);
end;

{ The token after the suite of the class or def statement at k; -1 if it has
  no indented suite. The token passes ask it over and over while they walk a
  class, so an answer is kept until the stream changes. }
var
  PyNcEndAt: array[0..255] of Integer;     { k + 1; 0 = nothing kept }
  PyNcEndIs: array[0..255] of Integer;
  PyNcEndGen: array[0..255] of Integer;
  PyNcEndCnt: array[0..255] of Integer;

function PyNcEnd(k: Integer): Integer;
var br, d, slot, k0: Integer;
begin
  Result := -1;
  slot := k and 255;
  k0 := k;
  if (PyNcEndAt[slot] = k + 1) and (PyNcEndGen[slot] = TokEditGen) and (PyNcEndCnt[slot] = TokCount) then
  begin
    Result := PyNcEndIs[slot];
    Exit;
  end;
  br := 0;
  while (k < TokCount) and not ((br = 0) and (Tokens[k].Kind = tkColon)) do
  begin
    if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
    else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
    else if Tokens[k].Kind in [tkIndent, tkEOF] then Exit;
    Inc(k);
  end;
  if (k + 2 >= TokCount) or (Tokens[k + 1].Kind <> tkNewline) or
     (Tokens[k + 2].Kind <> tkIndent) then Exit;
  k := k + 3;
  d := 1;
  while (k < TokCount) and (d > 0) do
  begin
    if Tokens[k].Kind = tkIndent then Inc(d)
    else if Tokens[k].Kind = tkDedent then Dec(d);
    Inc(k);
  end;
  if d <> 0 then Exit;
  Result := k;
  PyNcEndAt[slot] := k0 + 1;
  PyNcEndIs[slot] := k;
  PyNcEndGen[slot] := TokEditGen;
  PyNcEndCnt[slot] := TokCount;
end;

{ Do the statements in [a, b), outside [xa, xb), bind the name? Parameters,
  assignment and loop targets, `as`, def, class and import names. May say yes
  for a name that is only read, never no for one that is bound. }
{ The ':' of an annotated target `x: T`, `self.x: T`, `d[k]: T` on the line
  [k, e), or e. A one-line suite (`if c: x = 1`) opens with a keyword. }
function PyNcAnnColon(k, e: Integer): Integer;
var j, br: Integer;
begin
  Result := e;
  if (Tokens[k].Kind <> tkIdent) or PyNcIs(k, 'else') or PyNcIs(k, 'try') or
     PyNcIs(k, 'finally') then Exit;
  j := k + 1;
  br := 0;
  while j < e do
  begin
    if Tokens[j].Kind = tkLBrack then Inc(br)
    else if Tokens[j].Kind = tkRBrack then Dec(br)
    else if br = 0 then
    begin
      if Tokens[j].Kind = tkColon then begin Result := j; Exit; end;
      if (Tokens[j].Kind <> tkDot) and (Tokens[j - 1].Kind <> tkDot) then Exit;
    end;
    Inc(j);
  end;
end;

function PyNcCaptures(k, j: Integer): Boolean;
{ `case ("name", n):` at k: does its pattern bind the name at j? }
var i, br: Integer;
begin
  Result := False;
  if not PyNcIs(k, 'case') or (j <= k) or (Tokens[k + 1].Kind in [tkAssign, tkDot, tkComma, tkColon, tkNewline]) then Exit;
  if (Tokens[j - 1].Kind = tkDot) or (Tokens[j + 1].Kind in [tkDot, tkLParen, tkAssign]) then Exit;
  br := 0;
  for i := k + 1 to j - 1 do
    if Tokens[i].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
    else if Tokens[i].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
    else if (Tokens[i].Kind = tkNewline) or (br = 0) and (Tokens[i].Kind in [tkColon, tkIf]) then Exit;
  Result := True;
end;

function PyNcBinds(a, b, xa, xb: Integer; const nm: AnsiString): Boolean;
var k, j, e, br, use, ann: Integer; hdr, past: Boolean;
begin
  { the word of `import a as b`, an identifier for the lexer }
  if (nm = 'as') or (nm = 'lambda') then begin Result := False; Exit; end;
  Result := True;
  k := a;
  while k < b do
  begin
    if (k >= xa) and (k < xb) then begin k := xb; Continue; end;
    { one logical line }
    e := k;
    hdr := False;
    while (e < b) and not ((e >= xa) and (e < xb)) and
          not (Tokens[e].Kind in [tkNewline, tkSemicolon, tkIndent, tkDedent]) do
    begin
      if Tokens[e].Kind = tkFunction then hdr := True;
      Inc(e);
    end;
    if PyNcIs(k, 'case') then
      for j := k + 1 to e - 1 do
        if PyNcIs(j, nm) and PyNcCaptures(k, j) then Exit;
    ann := PyNcAnnColon(k, e);
    br := 0;
    past := False;              { `def f(self): return a, b`: behind its header }
    for j := k to e - 1 do
    begin
      if hdr and (br = 0) and (Tokens[j].Kind = tkColon) then past := True;
      if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
      else if Tokens[j].Kind in [tkRParen, tkRBrack, tkEnd] then
      begin
        Dec(br);
        if hdr and (br = 0) then past := True;   { `-> Callable[..., T]` has no parameters }
      end
      else if (j < ann) and PyNcIs(j, nm) and ((j = a) or (Tokens[j - 1].Kind <> tkDot)) then
      begin
        if hdr and not past and (br <= 1) and (j > k) and
           (Tokens[j - 1].Kind in [tkFunction, tkLParen, tkComma, tkStar]) then Exit;
        if (j > k) and ((Tokens[j - 1].Kind = tkClass) or PyNcIs(j - 1, 'for')) then Exit;
        if (j > k) and PyNcIs(j - 1, 'as') then Exit;
        if (br = 0) and (j + 1 < TokCount) and
           ((Tokens[j + 1].Kind = tkAssign) or (Tokens[j + 1].Kind in
            [tkPlusEq, tkMinusEq, tkStarEq, tkSlashEq, tkModEq, tkTrueDivEq, tkAmpEq,
             tkPipeEq, tkXorEq, tkShlEq, tkShrEq, tkPowEq])) then Exit;
      end;
    end;
    { targets left of a depth-0 `=`, of a `for .. in`, and import names }
    br := 0;
    for j := e - 1 downto k do
      if Tokens[j].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(br)
      else if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then Dec(br)
      else if (Tokens[j].Kind = tkAssign) and (br = 0) and not hdr then
      begin
        { not the annotation of `x: T = v`, nor what a subscript or a call on
          the left evaluates: `d[T] = v` and `f(T).x = v` bind no T }
        br := k;
        use := 0;
        { `for x in xs: v = x`: the line of a suite starts behind its colon }
        if (Tokens[k].Kind in [tkIf, tkWhile, tkFor, tkElse, tkTry, tkExcept, tkFinally]) or
           PyNcIs(k, 'for') or PyNcIs(k, 'elif') or PyNcIs(k, 'with') then
        begin
          while br < j do
          begin
            if Tokens[br].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(use)
            else if Tokens[br].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(use)
            else if (use = 0) and (Tokens[br].Kind = tkColon) then Break;
            Inc(br);
          end;
          if br = j then br := k else Inc(br);
          use := 0;
        end;
        while br < j do
        begin
          if br = ann then Break;
          if Tokens[br].Kind in [tkLParen, tkLBrack] then
          begin
            if (use > 0) or ((br > k) and
               ((Tokens[br - 1].Kind in [tkIdent, tkRParen, tkRBrack]))) then Inc(use);
          end
          else if Tokens[br].Kind in [tkRParen, tkRBrack] then
          begin
            if use > 0 then Dec(use);
          end
          else if (use = 0) and PyNcIs(br, nm) and
                  ((br = k) or (Tokens[br - 1].Kind <> tkDot)) and
                  not (Tokens[br + 1].Kind in [tkDot, tkLBrack, tkLParen]) then Exit;
          Inc(br);
        end;
        Break;
      end;
    hdr := False;
    for j := k to e - 1 do
    begin
      if PyNcIs(j, 'for') or (Tokens[j].Kind = tkFor) or (Tokens[j].Kind = tkUses) or
         ((j = k) and (PyNcIs(j, 'global') or PyNcIs(j, 'nonlocal'))) then hdr := True   { `from m import a`: a, not m }
      else if (Tokens[j].Kind = tkIn) or PyNcIs(j, 'in') then hdr := False
      else if hdr and PyNcIs(j, nm) then
      begin
        { `import a.b as c` binds no a }
        br := j;
        if Tokens[k].Kind = tkUses then
          while (br + 2 < e) and (Tokens[br + 1].Kind = tkDot) do br := br + 2;
        if (br = j) or not PyNcIs(br + 1, 'as') then Exit;
      end
      { a walrus: `(n := v)` }
      else if PyNcIs(j, nm) and (j + 2 < e) and (Tokens[j + 1].Kind = tkColon) and
              (Tokens[j + 2].Kind = tkAssign) then Exit;
    end;
    k := e + 1;
  end;
  Result := False;
end;

function PySubOuter(i, lo: Integer): Integer; forward;   { pysub.inc: the statement that owns the block }
function PySubDefOwn(m, me: Integer; const w: AnsiString): Boolean; forward;
{ IVal of a parameter's name, or of the `)` of a def, whose `int` annotation
  PyAnnIntsAway took out: __annotations__ and inspect still tell it (PyNoteHdr) }
const PY_INT_SAID = 1349077332;
var PyDcKwOnly: AnsiString = '';      { `:Cls.fld:` the keyword-only fields of dataclasses }
var PyDcAgain: AnsiString = '';     { `:Cls.fld/rc:` fields said again, with repr=False, compare=False }
var PyDcFieldFlags: AnsiString = '';  { `:Cls.fld/rci:` field(repr=False, compare=False, init=False), as asked by fields() }
var PyDcTextOrder: AnsiString = '';   { `:Cls=a,b,` the fields of a dataclass as written, where that is not the order they have }
function PySubBody(i: Integer): Integer; forward;
function PySubOwnFrom(m, k, me: Integer; const w: AnsiString): Boolean; forward;
procedure PyNcWhy(const nm: AnsiString; r, k: Integer);
begin
  if PxxDbgEnabled('n.move') then
    if (k >= 0) and (k < TokCount) then WriteLn('PXXDBG n.move ', nm, ' reason=', r, ' line=', Tokens[k].Line, ' tok=', PyLexTokText(k))
    else WriteLn('PXXDBG n.move ', nm, ' reason=', r);
end;

{ `dict.get NEWLINE` at k: a method of a built-in type }
function PyNcBuiltinMember(k: Integer): Boolean;
begin
  Result := (Tokens[k].Kind = tkIdent) and (Tokens[k + 1].Kind = tkDot) and (Tokens[k + 2].Kind = tkIdent) and
            (Tokens[k + 3].Kind = tkNewline);
  if Result then
    Result := Pos(':' + PyLexTokText(k) + ':', ':dict:list:str:int:float:bytes:set:tuple:object:frozenset:bool:') > 0;
end;

{ May the class statement at c (its block is [s, e)) leave the def whose
  statement is [da, db)? [oa, ob) is the outermost enclosing statement. }
function PyNcLocalMayMove(c, s, e, da, db, oa: Integer; const nm: AnsiString): Boolean;
var k, j, g, depth, mA, mB, ob: Integer; w: AnsiString; first: TTokenKind;
begin
  Result := False;
  k := s;
  first := tkNewline;
  if PyNcBinds(da, db, s, e, nm) then begin PyNcWhy(nm, 1, k); Exit; end;     { the name is rebound }
  { a store to a class attribute through the class would outlive the call }
  for k := da to db - 1 do
    if (Tokens[k].Kind = tkDot) and (Tokens[k].IVal <> NC_RESET) and (PyNcIs(k - 1, nm) or PyNcIs(k - 1, 'cls') or
        PyNcIs(k - 1, '__class__')) and
       (Tokens[k + 1].Kind = tkIdent) and
       (Tokens[k + 2].Kind in [tkAssign, tkPlusEq, tkMinusEq, tkStarEq, tkSlashEq,
        tkModEq, tkTrueDivEq, tkAmpEq, tkPipeEq, tkXorEq, tkShlEq, tkShrEq, tkPowEq]) then begin PyNcWhy(nm, 2, k); Exit; end;
  ob := PyNcEnd(oa);
  if ob < e then ob := db;
  depth := 0;
  mA := -1; mB := -1;
  k := s;
  while k < e do
  begin
    if Tokens[k].Kind = tkIndent then Inc(depth)
    else if Tokens[k].Kind = tkDedent then Dec(depth)
    else
    begin
      if (k >= mB) and (depth = 1) and PyNcLineStart(k, s) then
      begin
        first := Tokens[k].Kind;
        if first = tkFunction then
        begin
          mA := k;
          mB := PyNcEnd(k);
          if mB < 0 then begin PyNcWhy(nm, 3, k); Exit; end;
        end
        else if (first = tkIdent) and PyNcIs(k, 'async') then begin PyNcWhy(nm, 4, k); Exit; end
        else if first = tkIdent then
        begin
          { `x = <literal>`, `x: T`, `x: T = <literal>`, `pass` }
          j := k;
          while (j < e) and not (Tokens[j].Kind in [tkNewline, tkAssign]) do Inc(j);
          if Tokens[j].Kind = tkAssign then
          begin
            Inc(j);
            if Tokens[j].Kind = tkMinus then Inc(j);
            if (Tokens[j].Kind = tkIdent) and (Pos(PY_LOCAL_CLS, PyLexTokText(j)) > 0) and (Tokens[j + 1].Kind = tkNewline) then
            begin                     { `In = Q.In`: a class of its own, moved }
              Inc(k);
              Continue;
            end;
            { `field(default_factory=list)`: names of the def are looked for below }
            if (PyNcIs(j, 'field') or PyNcIs(j, '_pxxdf')) and (Tokens[j + 1].Kind = tkLParen) then
            begin
              Inc(k);
              Continue;
            end;
            if PyNcIs(j, 'auto') and (Tokens[j + 1].Kind = tkLParen) and (Tokens[j + 2].Kind = tkRParen) then Inc(j, 2)
            else if Tokens[j].Kind = tkLParen then
              while Tokens[j + 1].Kind in [tkComma, tkString, tkInteger, tkRParen] do Inc(j);
            if PyNcBuiltinMember(j) then
            begin
              k := j + 3;
              Continue;
            end;
            { `__radd__ = __add__` }
            if (Tokens[j].Kind = tkIdent) and (Tokens[j + 1].Kind = tkNewline) and
               PySubOwnFrom(c, PySubBody(c), e - 1, PyLexTokText(j)) then
            begin
              k := j + 1;
              Continue;
            end;
            if (Tokens[j].Kind <> tkRParen) and not (Tokens[j].Kind in [tkInteger, tkFloat, tkString, tkTrue, tkFalse, tkNil]) or
               (Tokens[j + 1].Kind <> tkNewline) then begin PyNcWhy(nm, 5, k); Exit; end;
          end;
        end
        else if not (first in [tkString, tkAt, tkNewline]) then begin PyNcWhy(nm, 6, k); Exit; end;
      end;
      { a name read from an enclosing def }
      if (Tokens[c].IVal <> NC_CAPS) and
         (Tokens[k].Kind = tkIdent) and (k <> c + 1) and not PyNcIs(k, nm) and
         (Tokens[k - 1].Kind <> tkDot) and
         { an attribute that the class body makes }
         not ((k >= mB) and (Tokens[k + 1].Kind in [tkAssign, tkColon]) and
              (Tokens[k - 1].Kind in [tkNewline, tkIndent, tkDedent])) and
         not ((k < mB) and (Tokens[k - 1].Kind = tkFunction)) then
      begin
        w := PyLexTokText(k);
        if not ((k < mB) and not PyNcIs(mA + 1, w) and PyNcBinds(mA, mB, -1, -1, w)) and
           { `@x.setter`: of the class body }
           not ((k >= mB) and (first = tkAt) and PySubOwnFrom(c, PySubBody(c), e - 1, w)) then
          if PyNcBinds(oa, ob, s, e, w) then
          begin
            { by a def on the way in: a capture. What an enclosing or another
              class body binds is not visible here. }
            g := PySubOuter(c, oa);
            while g >= 0 do
            begin
              if Tokens[g].Kind = tkFunction then
                if PySubDefOwn(g, PyNcEnd(g), w) then begin PyNcWhy(nm, 7, k); Exit; end;
              g := PySubOuter(g, oa);
            end;
          end;
      end;
    end;
    Inc(k);
  end;
  Result := True;
end;

const PY_LOCAL_ALT = '__pxxu';     { PySubLocalNames }

function PyNcPlainLeaf(const leaf: AnsiString): AnsiString;
{ `Q__pxxu3.In` is `Q.In` }
var p, e: Integer;
begin
  Result := leaf;
  p := Pos(PY_LOCAL_ALT, leaf);
  if p <= 1 then Exit;
  e := p + Length(PY_LOCAL_ALT);
  while (e <= Length(leaf)) and (leaf[e] in ['0'..'9']) do Inc(e);
  Result := Copy(leaf, 1, p - 1) + Copy(leaf, e, Length(leaf));
end;

{ In a table `:leaf.name:..` (or `:leaf=name,..`): the entries of the class leaf
  whose statement is [s, e) }
procedure PyNcTableAs(var tab: AnsiString; s, e: Integer; const leaf, full: AnsiString);
var k, p, q: Integer; w: AnsiString; mine: Boolean;
begin
  p := 1;
  while p + Length(leaf) + 1 < Length(tab) do
  begin
    if (tab[p] = ':') and ((tab[p + Length(leaf) + 1] = '.') or (tab[p + Length(leaf) + 1] = '=')) and
       (Copy(tab, p + 1, Length(leaf)) = leaf) then
    begin
      w := '';
      q := p + Length(leaf) + 2;
      while (q <= Length(tab)) and (tab[q] <> ':') and (tab[q] <> ',') do
      begin
        AppendChar(w, tab[q]);
        Inc(q);
      end;
      mine := False;
      for k := s to e - 1 do
        if (Tokens[k].Kind = tkIdent) and PyNcIs(k, w) then begin mine := True; Break; end;
      if mine then tab := Copy(tab, 1, p) + full + Copy(tab, p + Length(leaf) + 1, Length(tab));
    end;
    Inc(p);
  end;
end;

{ The class leaf is called full from here on, in the tables too }
procedure PyNcTablesAs(s, e: Integer; const leaf, full: AnsiString);
begin
  if leaf = full then Exit;
  PyNcTableAs(PyAbstractMeths, s, e, leaf, full);
  PyNcTableAs(PyDcKwOnly, s, e, leaf, full);
  PyNcTableAs(PyDcFieldFlags, s, e, leaf, full);
  PyNcTableAs(PyDcTextOrder, s, e, leaf, full);
end;

{ Move [s, e) to before `at` (at <= s). }
procedure PyNcMove(at, s, e: Integer);
var tmp: array of TRawToken; n, i: Integer;
begin
  n := e - s;
  if (n <= 0) or (at >= s) then Exit;
  SetLength(tmp, n);
  for i := 0 to n - 1 do tmp[i] := Tokens[s + i];
  Inc(TokEditGen);
  for i := s - 1 downto at do Tokens[i + n] := Tokens[i];
  for i := 0 to n - 1 do Tokens[at + i] := tmp[i];
end;

procedure PyNestedClassHoist(lo: Integer);
const NC_DEPTH = 64; NC_MAX = 512;
var k, i, j, d, best, bStart, bEnd, at, eEnd, encl, dTok, oTok, n, br, defD: Integer;
    sk: array[0..NC_DEPTH] of Integer;          { suite kind: 0 other 1 class 2 def }
    sTok, sSt: array[0..NC_DEPTH] of Integer;   { its keyword, its first token }
    pend, decSt, pTok, pSt, bestTop: Integer;
    bk, bt, bs: array[0..NC_DEPTH] of Integer;
    leaf, full, q: AnsiString;
    pPar, pLeaf, pFull: array[0..NC_MAX - 1] of AnsiString;
    isA, inHdr, inBody: Boolean;
    ins: array[0..3] of TRawToken;
begin
  n := 0;
  repeat
    { the first nested class statement that contains no other: siblings keep
      their order, so a base still precedes the class that names it }
    best := -1; bestTop := 0; bStart := 0;
    d := 0; sk[0] := 0; sTok[0] := -1; sSt[0] := -1;
    pend := 0; decSt := -1; pTok := -1; pSt := -1;
    for k := lo to TokCount - 1 do
    begin
      if Tokens[k].Kind = tkIndent then
      begin
        Inc(d);
        if d > NC_DEPTH then Exit;
        sk[d] := pend; sTok[d] := pTok; sSt[d] := pSt;
        pend := 0;
      end
      else if Tokens[k].Kind = tkDedent then
      begin
        if d > 0 then Dec(d);
        pend := 0;
      end
      else if (Tokens[k].Kind <> tkNewline) and PyNcLineStart(k, lo) then
      begin
        i := k;
        if PyNcIs(k, 'async') and (k + 1 < TokCount) then i := k + 1;
        if Tokens[k].Kind = tkAt then
        begin
          if decSt < 0 then decSt := k;
          pend := 0;
        end
        else
        begin
          pend := 0; pTok := i; pSt := k;
          if decSt >= 0 then pSt := decSt;
          decSt := -1;
          if Tokens[i].Kind = tkFunction then pend := 2
          else if Tokens[i].Kind = tkClass then
          begin
            pend := 1;
            isA := False;
            for j := 1 to d do if sk[j] = 2 then isA := True;
            if (d > 0) and ((sk[d] = 1) or isA) and (Tokens[i].IVal <> NC_SKIP) and
               (Tokens[i + 1].Kind = tkIdent) then
            begin
              if (best >= 0) and (i >= bEnd) then Break;
              bEnd := PyNcEnd(i);
              best := i; bStart := pSt; bestTop := d;
              for j := 0 to d do begin bk[j] := sk[j]; bt[j] := sTok[j]; bs[j] := sSt[j]; end;
            end;
          end;
        end;
      end;
    end;
    if best < 0 then Break;
    bEnd := PyNcEnd(best);
    if bEnd < 0 then begin Tokens[best].IVal := NC_SKIP; Continue; end;
    leaf := PyLexTokText(best + 1);
    if bk[bestTop] = 1 then
    begin
      { in a class body }
      full := leaf;
      encl := bt[bestTop];
      at := bs[bestTop];
      if Pos('.', leaf) = 0 then
      begin
        q := '';
        j := bestTop;
        while (j > 0) and (bk[j] = 1) do
        begin
          if q = '' then q := PyLexTokText(bt[j] + 1)
          else q := PyLexTokText(bt[j] + 1) + '.' + q;
          Dec(j);
        end;
        full := q + '.' + leaf;
        PyNcTablesAs(bStart, bEnd, leaf, full);
        PyNcSetName(best + 1, full);
        { bare uses in the rest of the enclosing body, outside its defs' bodies }
        eEnd := PyNcEnd(encl);
        br := 0; defD := 0; inHdr := False; inBody := False;
        for k := bEnd to eEnd - 1 do
        begin
          if PyNcLineStart(k, lo) and (defD = 0) and not (Tokens[k].Kind in [tkNewline, tkIndent, tkDedent]) then
          begin
            inHdr := (Tokens[k].Kind = tkFunction) or PyNcIs(k, 'async');
            inBody := False;
          end;
          if inHdr and (br = 0) and (Tokens[k].Kind = tkColon) then inBody := True;   { `def f(self): return x` }
          case Tokens[k].Kind of
            tkIndent: if inHdr or (defD > 0) then Inc(defD);
            tkDedent: if defD > 0 then begin Dec(defD); if defD = 0 then inHdr := False; end;
            tkLParen, tkLBrack, tkBegin: Inc(br);
            tkRParen, tkRBrack, tkEnd: Dec(br);
          end;
          if (defD = 0) and not inBody and PyNcIs(k, leaf) and
             not (Tokens[k - 1].Kind in [tkDot, tkFunction, tkClass]) and
             (Tokens[k + 1].Kind <> tkAssign) and
             not (inHdr and (br = 1) and (Tokens[k - 1].Kind in [tkLParen, tkComma, tkStar])) then
            PyNcSetName(k, full);
        end;
        if n < NC_MAX then
        begin
          pPar[n] := q; pLeaf[n] := leaf; pFull[n] := full;
          Inc(n);
        end;
        { `leaf = full NEWLINE` stays behind }
        ins[0] := Tokens[best]; ins[0].Kind := tkIdent; ins[0].IVal := 0;
        ins[1] := ins[0]; ins[1].Kind := tkAssign; ins[1].SOffset := 0; ins[1].SLen := 0;
        ins[2] := ins[0];
        ins[3] := ins[1]; ins[3].Kind := tkNewline;
        InsertTokens(bEnd, ins, 4);
        PyNcSetName(bEnd, leaf);
        PyNcSetName(bEnd + 2, full);
      end;
      PyNcMove(at, bStart, bEnd);
    end
    else
    begin
      { in a def, possibly inside an `if` / `with` there }
      dTok := -1; oTok := -1; at := -1; q := '';
      for j := 1 to bestTop do
        if bk[j] <> 0 then
        begin
          if oTok < 0 then begin oTok := bt[j]; at := bs[j]; end;
          if bk[j] = 2 then dTok := bt[j];
          if (q <> '') and (Copy(q, Length(q) - Length(PY_LOCAL_CLS) + 1, Length(PY_LOCAL_CLS)) <> PY_LOCAL_CLS) then q := q + '.';
          q := q + PyLexTokText(bt[j] + 1);
          if bk[j] = 2 then q := q + PY_LOCAL_CLS;
        end;
      eEnd := PyNcEnd(dTok);
      if (eEnd < 0) or (Pos('.', q) > 0) and (Pos('.', leaf) > 0) or
         not PyNcLocalMayMove(best, bStart, bEnd, dTok, eEnd, oTok, leaf) then
      begin
        Tokens[best].IVal := NC_SKIP;
        Continue;
      end;
      { an identifier: a lambda's text is lexed again }
      full := '';
      for j := 1 to Length(q) do
        if q[j] = '.' then full := full + '__pxxdot_' else AppendChar(full, q[j]);
      full := full + PyNcPlainLeaf(leaf);
      PyNcTablesAs(bStart, bEnd, leaf, full);
      br := 0;
      for k := dTok to eEnd - 1 do
      begin
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
        else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br);
        if PyNcIs(k, leaf) and (Tokens[k - 1].Kind <> tkDot) and
           not ((br > 0) and (Tokens[k + 1].Kind = tkAssign)) then
          PyNcSetName(k, full);
      end;
      { a suite needs a statement: `pass NEWLINE` stays behind }
      ins[0] := Tokens[best]; ins[0].Kind := tkIdent; ins[0].IVal := 0;
      ins[1] := ins[0]; ins[1].Kind := tkNewline; ins[1].SOffset := 0; ins[1].SLen := 0;
      InsertTokens(bEnd, ins, 2);
      PyNcSetName(bEnd, 'pass');
      PyNcMove(at, bStart, bEnd);
      { one that uses this class may follow now }
      for k := lo to TokCount - 4 do
        if (Tokens[k].Kind = tkClass) and (Tokens[k].IVal = NC_SKIP) then Tokens[k].IVal := 0;
    end;
  until False;
  { `Outer . Inner` -> one token, parents first: a parent was recorded after
    its children }
  for i := n - 1 downto 0 do
  begin
    isA := True;
    for k := lo to TokCount - 4 do
      if PyNcIs(k, pPar[i]) and (Tokens[k + 1].Kind = tkDot) and PyNcIs(k + 2, pLeaf[i]) and
         (Tokens[k + 3].Kind = tkAssign) then isA := False;
    if not isA then Continue;
    k := lo;
    while k < TokCount - 3 do
    begin
      if PyNcIs(k, pPar[i]) and (Tokens[k + 1].Kind = tkDot) and PyNcIs(k + 2, pLeaf[i]) and
         ((k = lo) or (Tokens[k - 1].Kind <> tkDot)) then
      begin
        PyNcSetName(k, pFull[i]);
        RemoveTokens(k + 1, 2);
      end;
      Inc(k);
    end;
  end;
end;

{ ---- a class name bound by more than one statement -----------------------
  The class table holds one row per name and unit, with no notion of a program
  point. Three shapes are given one name per statement here, `A__pxxc<n>`
  (ClassRttiName drops the suffix, so `__name__` and repr are right):

  1. `class A` twice at module level: the first gets the hidden name up to and
     including the header of the second (`class A(A):` extends the first).
     Refused as before when a def or lambda before the second one names A: it
     means whichever A is bound when it RUNS.
     bug-n-a-class-defined-twice-at-module-level-fails-with-unresolved-forward
  2. `from a import T` .. `from b import T`: the second becomes
     `from b import T as T__pxxc<n>`, and so do the uses after it. The same
     refusal rule leaves the old behaviour.
     bug-n-a-class-from-imported-twice-binds-every-use-to-the-later-one
  3. a class under a module-level `if` / `try`: it moves in front of the
     statement; when several arms define it, each has its hidden name and
     `A = A__pxxc<n>` stays in the arm.
     bug-n-a-class-statement-under-a-module-level-if-or-try-is-refused }
const PY_CLS_ALT = '__pxxc';
      PY_IV_PRE = '_pxx_iv_';   { an InitVar of a dataclass, as a field (PySubDataFields) }

function PyNcAltName(const nm: AnsiString): AnsiString;
begin
  Inc(PyDecSeq);
  Result := nm + PY_CLS_ALT + PyIntLiteralText(PyDecSeq);
end;

{ Is nm, outside [xa, xb), bound only by class statements (and by the
  assignments rule 3 leaves)? top: no such class statement at depth 0. Imports
  in [PyNcGuardA, PyNcGuardB) do not count: see PyNcFallbackArm. }
var PyNcGuardA, PyNcGuardB: Integer;

function PyNcOnlyClassBinds(lo, xa, xb: Integer; const nm: AnsiString; top: Boolean): Boolean;
var k, d: Integer; imp: Boolean; p: AnsiString;
begin
  Result := False;
  d := 0;
  imp := False;
  k := lo;
  while k < TokCount - 1 do
  begin
    if Tokens[k].Kind = tkIndent then Inc(d)
    else if Tokens[k].Kind = tkDedent then Dec(d);
    if PyNcLineStart(k, lo) then
      imp := PyNcIs(k, 'from') or (Tokens[k].Kind = tkUses) or PyNcIs(k, 'global') or
             PyNcIs(k, 'del');
    if ((k < xa) or (k >= xb)) and PyNcIs(k, nm) and (k > lo) then
    begin
      if imp and (k >= PyNcGuardA) and (k < PyNcGuardB) then begin end
      else if imp or (Tokens[k - 1].Kind = tkFunction) or PyNcIs(k - 1, 'as') or
         PyNcIs(k - 1, 'for') then Exit;
      if Tokens[k - 1].Kind = tkClass then
      begin
        if top and (d = 0) then Exit;
      end
      else if (Tokens[k + 1].Kind = tkAssign) and PyNcLineStart(k, lo) then
      begin
        p := PyLexTokText(k + 2);
        if Copy(p, 1, Length(nm) + Length(PY_CLS_ALT)) <> nm + PY_CLS_ALT then Exit;
      end
      else if (Tokens[k + 1].Kind = tkAssign) and (d = 0) and
              (Tokens[k - 1].Kind = tkComma) then Exit;
    end;
    Inc(k);
  end;
  Result := True;
end;

{ Does a def body or a lambda in [a, b) name nm? }
function PyNcLateUse(a, b: Integer; const nm: AnsiString): Boolean;
var k, d, defAt: Integer; lam, hdr: Boolean;
begin
  Result := True;
  d := 0; defAt := -1; lam := False; hdr := False;
  for k := a to b - 1 do
  begin
    if PyNcLineStart(k, a) then
    begin
      lam := False;
      hdr := (Tokens[k].Kind = tkFunction) or PyNcIs(k, 'async');
    end;
    if Tokens[k].Kind = tkIndent then
    begin
      Inc(d);
      if (defAt < 0) and hdr then defAt := d;
      hdr := False;
    end
    else if Tokens[k].Kind = tkDedent then
    begin
      if d = defAt then defAt := -1;
      Dec(d);
    end
    else if Tokens[k].Kind = tkFunction then hdr := True
    else if PyNcIs(k, 'lambda') then lam := True
    else if (lam or (defAt >= 0)) and PyNcIs(k, nm) and (Tokens[k - 1].Kind <> tkDot) then Exit;
  end;
  Result := False;
end;

procedure PyNcRename(a, b, skip: Integer; const nm, alt: AnsiString);
var k, br: Integer;
begin
  br := 0;
  for k := a to b - 1 do
  begin
    if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
    else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br);
    if (k <> skip) and PyNcIs(k, nm) and ((k = 0) or (Tokens[k - 1].Kind <> tkDot)) and
       not ((br > 0) and (Tokens[k + 1].Kind = tkAssign)) then PyNcSetName(k, alt);
  end;
end;

{ The class statement at h, under the module-level `try:` at `at`, sits in its
  `except ImportError:` arm: the fallback for a class the try body imports. The
  try body becomes the guard range, whose imports are not a second binding: the
  frontend compiles one of the two arms and knows which before it looks at a
  name. PyRegisterClassAliases gives the public name to the hidden class when
  the arm is the live one; else the import has it.
  bug-n-a-fallback-class-in-an-except-importerror-arm-is-refused }
function PyNcFallbackArm(at, h: Integer): Boolean;
var k, d, ex: Integer;
begin
  Result := False;
  if (Tokens[at].Kind <> tkTry) or (Tokens[at + 1].Kind <> tkColon) then Exit;
  d := 0;
  ex := -1;
  for k := at to h - 1 do
    if Tokens[k].Kind = tkIndent then Inc(d)
    else if Tokens[k].Kind = tkDedent then Dec(d)
    else if (d = 0) and (Tokens[k].Kind = tkExcept) then
    begin
      if ex >= 0 then Exit;
      ex := k;
    end
    else if (d = 0) and (ex >= 0) and (Tokens[k].Kind in [tkElse, tkFinally]) then Exit;
  if (ex < 0) or (d <> 1) or not PyNcIs(ex + 1, 'ImportError') then Exit;
  PyNcGuardA := at;
  PyNcGuardB := ex;
  Result := True;
end;

{ `if TYPE_CHECKING:` with a class in it: its `from typing import ..` lines go
  above the `if`, where that class goes too (a base must exist there).
  And `from dataclasses import dataclass` under any `if` of the module with a
  class in it, when nothing else binds its names. }
procedure PyTypingLinesUp(lo: Integer);
var i, k, e, z, n, j: Integer; has, tc: Boolean; t: array of TRawToken; ps: array[0..1] of TRawToken;
begin
  i := lo;
  while i < TokCount - 6 do
  begin
    if (Tokens[i].Kind = tkIf) and PyNcLineStart(i, lo) then
    begin
      tc := PyNcIs(i + 1, 'TYPE_CHECKING') and (Tokens[i + 2].Kind = tkColon);
      e := PyNcEnd(i);
      has := False;
      if e > 0 then
        for k := i + 3 to e - 1 do
          if (Tokens[k].Kind = tkClass) and PyNcLineStart(k, lo) then has := True;
      if has and not tc then has := PySubOuter(i, lo) < 0;
      k := i + 3;
      if has then
        while k < e - 1 do
        begin
          if PyNcIs(k, 'from') and PyNcLineStart(k, lo) and (Tokens[k + 2].Kind = tkUses) and
             (PyNcIs(k + 1, 'typing') or PyNcIs(k + 1, 'typing_extensions') or
              not tc and (PyNcIs(k + 1, 'dataclasses') or PyNcIs(k + 1, 'enum') or PyNcIs(k + 1, 'abc'))) then
          begin
            z := k;
            while not (Tokens[z].Kind in [tkNewline, tkSemicolon, tkEOF]) do Inc(z);
            j := z;
            if not tc then
              for n := k + 3 to z - 1 do
                if Tokens[n].Kind = tkIdent then
                  if not PyNcIs(n, 'as') and PyNcBinds(lo, TokCount, k, z, PyLexTokText(n)) then j := -1;
            if (j >= 0) and (Tokens[z].Kind = tkNewline) then
            begin
              n := z - k + 1;
              SetLength(t, n);
              for j := 0 to n - 1 do t[j] := Tokens[k + j];
              RemoveTokens(k, n);
              ps[0] := t[0];
              ps[1] := t[n - 1];
              InsertTokens(k, ps, 2);
              PyNcSetName(k, 'pass');
              InsertTokens(i, t, n);
              Inc(i, n);
              Inc(k, n);
              e := PyNcEnd(i);
            end;
          end;
          Inc(k);
        end;
    end;
    Inc(i);
  end;
end;

{ Token q of a class statement about to move from h to `at` is evaluated by it.
  Fine when nothing in [at, h) binds the name. When all that does is a class
  moved before it out of the same arm (`A = A__pxxc3`), q reads the hidden
  name, which exists at `at`: `class A: ...` / `class B(A): ...`. }
function PyNcSettle(at, h, q: Integer): Boolean;
var j, d: Integer; nm, p: AnsiString;
begin
  nm := PyLexTokText(q);
  Result := not PyNcBinds(at, h, -1, -1, nm);
  if Result then Exit;
  { the nearest such line above in the same suite, and nothing after it }
  d := 0;
  j := h - 1;
  while j > at do
  begin
    if Tokens[j].Kind = tkDedent then Inc(d)
    else if Tokens[j].Kind = tkIndent then
    begin
      if d = 0 then Exit;
      Dec(d);
    end
    else if (d = 0) and PyNcIs(j, nm) and PyNcLineStart(j, at) and
            (Tokens[j + 1].Kind = tkAssign) then
    begin
      p := PyLexTokText(j + 2);
      if (Copy(p, 1, Length(nm) + Length(PY_CLS_ALT)) <> nm + PY_CLS_ALT) or
         ((j + 4 < h) and PyNcBinds(j + 4, h, -1, -1, nm)) then Exit;
      PyNcSetName(q, p);
      Result := True;
      Exit;
    end;
    Dec(j);
  end;
end;

procedure PyClassRebind(lo: Integer);
var k, j, d, d2, e, h, at, st, decSt, sEnd, i: Integer;
    nm, alt: AnsiString; ok, again, solo: Boolean; opq: Integer;
    ins: array[0..3] of TRawToken;
  br: Integer; ann: Boolean;
begin
  { 1. twice at module level }
  repeat
    again := False;
    d := 0;
    for k := lo to TokCount - 2 do
    begin
      if Tokens[k].Kind = tkIndent then Inc(d)
      else if Tokens[k].Kind = tkDedent then Dec(d);
      if (d <> 0) or (Tokens[k].Kind <> tkClass) or (Tokens[k + 1].Kind <> tkIdent) then Continue;
      nm := PyLexTokText(k + 1);
      j := PyNcEnd(k);
      if j < 0 then Continue;
      d2 := 0;
      while j < TokCount - 1 do
      begin
        if Tokens[j].Kind = tkIndent then Inc(d2)
        else if Tokens[j].Kind = tkDedent then Dec(d2);
        if (d2 = 0) and (Tokens[j].Kind = tkClass) and PyNcIs(j + 1, nm) then Break;
        Inc(j);
      end;
      if j >= TokCount - 1 then Continue;
      if (not PyNcOnlyClassBinds(lo, -1, -1, nm, False)) or PyNcLateUse(lo, j, nm) then Continue;
      h := j;
      while (h < TokCount) and (Tokens[h].Kind <> tkNewline) do Inc(h);
      PyNcRename(k, h, j + 1, nm, PyNcAltName(nm));
      again := True;
      Break;
    end;
  until not again;
  { 2. from-imported twice, main program only: another module may import the
    name from a module }
  if not PyLexAppending then
    repeat
      again := False;
      d := 0;
      for k := lo to TokCount - 4 do
      begin
        if Tokens[k].Kind = tkIndent then Inc(d)
        else if Tokens[k].Kind = tkDedent then Dec(d);
        if (d <> 0) or (Tokens[k].Kind <> tkIdent) or (Tokens[k].SLen = 0) or
           (TokChars[Tokens[k].SOffset] < 'A') or (TokChars[Tokens[k].SOffset] > 'Z') then Continue;
        st := k;
        while (st > lo) and not PyNcLineStart(st, lo) do Dec(st);
        if (not PyNcIs(st, 'from')) or not ((Tokens[k - 1].Kind in [tkUses, tkComma, tkLParen])) or
           not (Tokens[k + 1].Kind in [tkComma, tkNewline, tkRParen]) then Continue;
        nm := PyLexTokText(k);
        { an earlier module-level import of it, from another module }
        ok := False;
        d2 := 0;
        for j := lo to st - 1 do
        begin
          if Tokens[j].Kind = tkIndent then Inc(d2)
          else if Tokens[j].Kind = tkDedent then Dec(d2);
          if (d2 = 0) and PyNcIs(j, nm) and (Tokens[j - 1].Kind in [tkUses, tkComma, tkLParen]) then
          begin
            e := j;
            while (e > lo) and not PyNcLineStart(e, lo) do Dec(e);
            if PyNcIs(e, 'from') then
            begin
              i := 1;
              ok := False;
              while (Tokens[e + i].Kind <> tkUses) and (e + i < j) do
              begin
                if (Tokens[e + i].Kind <> Tokens[st + i].Kind) or
                   (PyLexTokText(e + i) <> PyLexTokText(st + i)) then ok := True;
                Inc(i);
              end;
              if Tokens[st + i].Kind <> tkUses then ok := True;
            end;
          end;
        end;
        if (not ok) or PyNcLateUse(lo, st, nm) then Continue;
        { nothing else binds it after the import }
        e := k + 1;
        while Tokens[e].Kind <> tkNewline do Inc(e);
        if PyNcBinds(e, TokCount, -1, -1, nm) then Continue;
        alt := PyNcAltName(nm);
        PyNcRename(e, TokCount, -1, nm, alt);
        ins[0] := Tokens[k];
        ins[1] := Tokens[k];
        InsertTokens(k + 1, ins, 2);
        PyNcSetName(k + 1, 'as');
        PyNcSetName(k + 2, alt);
        again := True;
        Break;
      end;
    until not again;
  { 3. under a module-level compound statement }
  repeat
    again := False;
    d := 0; opq := -1; at := lo; decSt := -1; st := lo;
    for k := lo to TokCount - 2 do
    begin
      if Tokens[k].Kind = tkIndent then
      begin
        Inc(d);
        if (opq < 0) and ((Tokens[st].Kind in [tkClass, tkFunction]) or PyNcIs(st, 'async')) then opq := d;
      end
      else if Tokens[k].Kind = tkDedent then
      begin
        if d = opq then opq := -1;
        Dec(d);
      end
      else if (Tokens[k].Kind <> tkNewline) and PyNcLineStart(k, lo) then
      begin
        st := k;
        if (d = 0) and not ((Tokens[k].Kind in [tkElse, tkExcept, tkFinally]) or PyNcIs(k, 'elif')) then
          at := k;
        if Tokens[k].Kind = tkAt then
        begin
          if decSt < 0 then decSt := k;
        end
        else
        begin
          if (Tokens[k].Kind = tkClass) and (d > 0) and (opq < 0) and
             (Tokens[k].IVal = 0) and (Tokens[k + 1].Kind = tkIdent) then
          begin
            again := True;
            h := k;
            if decSt >= 0 then h := decSt;
            Break;
          end;
          decSt := -1;
        end;
      end;
    end;
    if not again then Break;
    sEnd := PyNcEnd(k);
    nm := PyLexTokText(k + 1);
    solo := (sEnd >= 0) and not PyNcBinds(lo, TokCount, h, sEnd, nm);
    ok := solo or ((sEnd >= 0) and PyNcOnlyClassBinds(lo, h, sEnd, nm, True));
    if (not ok) and (sEnd >= 0) and PyNcFallbackArm(at, h) then
    begin
      ok := PyNcOnlyClassBinds(lo, h, sEnd, nm, True);
      PyNcGuardA := 0; PyNcGuardB := 0;
    end;
    { what the class statement itself evaluates must exist before `at` }
    if ok then
    begin
      d2 := 0; e := h;
      while e < sEnd do
      begin
        if (Tokens[e].Kind = tkFunction) and PyNcLineStart(e, lo) and (d2 = 1) then
        begin
          { the def's header is evaluated, its body and its annotations are not }
          j := e;
          br := 0;
          ann := False;
          while Tokens[j].Kind <> tkNewline do
          begin
            if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
            else if Tokens[j].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
            else if (br = 1) and (Tokens[j].Kind = tkColon) then ann := True
            else if (br = 1) and (Tokens[j].Kind in [tkComma, tkAssign]) then ann := False
            else if (br = 0) and (Tokens[j].Kind = tkMinus) and (Tokens[j + 1].Kind = tkGt) then ann := True
            else if (br = 0) and (Tokens[j].Kind = tkColon) then ann := False
            else if (Tokens[j].Kind = tkIdent) and (Tokens[j - 1].Kind <> tkDot) and not ann and
               (j > e + 1) and not PyNcSettle(at, h, j) then ok := False;
            Inc(j);
          end;
          e := PyNcEnd(e);
          if e < 0 then begin ok := False; Break; end;
          Continue;
        end;
        if Tokens[e].Kind = tkIndent then Inc(d2)
        else if Tokens[e].Kind = tkDedent then Dec(d2)
        else if (Tokens[e].Kind = tkLBrack) and (d2 = 0) and (e > k) then
        begin
          { `class A(Base[T])`: the T says nothing here }
          br := 1;
          while br > 0 do
          begin
            Inc(e);
            if Tokens[e].Kind = tkLBrack then Inc(br)
            else if (Tokens[e].Kind = tkRBrack) or (Tokens[e].Kind = tkNewline) then Dec(br);
          end;
        end
        else if (Tokens[e].Kind = tkIdent) and (e <> k + 1) and (Tokens[e - 1].Kind <> tkDot) and
                not PyNcSettle(at, h, e) then ok := False;
        Inc(e);
      end;
    end;
    if not ok then begin Tokens[k].IVal := NC_SKIP; Continue; end;
    ins[0] := Tokens[k]; ins[0].Kind := tkIdent;
    ins[1] := ins[0]; ins[1].Kind := tkAssign; ins[1].SOffset := 0; ins[1].SLen := 0;
    ins[2] := ins[0];
    ins[3] := ins[1]; ins[3].Kind := tkNewline;
    if solo then
    begin
      ins[1].Kind := tkNewline;
      InsertTokens(sEnd, ins, 2);
      PyNcSetName(sEnd, 'pass');
    end
    else
    begin
      alt := PyNcAltName(nm);
      PyNcRename(h, sEnd, -1, nm, alt);
      InsertTokens(sEnd, ins, 4);
      PyNcSetName(sEnd, nm);
      PyNcSetName(sEnd + 2, alt);
    end;
    PyNcMove(at, h, sEnd);
  until False;
end;

{ A PARAMETER named like a class of the module (or a name a module-level
  `k = C` / `from m import C` gives one) is the parameter inside its def:

      def f(A): return A().v

  constructed the module's A, because a construction is recognised from the
  class table alone, by the parser and by type inference both. So the
  body gets a local copy of such a parameter under a name no class has,
  `A__pxxp = A`, and reads that; the signature and a keyword call stay as
  written. A lambda's parameter, and a LOCAL of such a name, are renamed
  instead. A def that rebinds the parameter is left alone. An imported name
  counts only when capitalised: what it names is not known here, and
  `from m import config` beside `def f(config)` is ordinary code.
  bug-n-a-parameter-named-like-a-class-constructs-the-class }
procedure PyParamOverClass(lo: Integer);
const PO_MAX = 1024;
var k, j, e, d, br, n, i, bA, bB: Integer;
    names: array[0..PO_MAX - 1] of Integer;   { a token carrying the name }
    nm: AnsiString; used, isLam, impLine: Boolean;
    ins: array[0..3] of TRawToken;

  function IsUse(q: Integer): Boolean;   { neither an attribute nor a keyword label }
  begin
    Result := PyNcIs(q, nm) and (Tokens[q - 1].Kind <> tkDot) and
              not ((Tokens[q + 1].Kind = tkAssign) and
                   (Tokens[q - 1].Kind in [tkLParen, tkComma]));
  end;

begin
  n := 0;
  d := 0;
  impLine := False;
  for k := lo to TokCount - 2 do
  begin
    if Tokens[k].Kind = tkIndent then Inc(d)
    else if Tokens[k].Kind = tkDedent then Dec(d);
    if PyNcLineStart(k, lo) then impLine := (d = 0) and PyNcIs(k, 'from');
    if (d = 0) and (n < PO_MAX) then
    begin
      if (Tokens[k].Kind = tkClass) and (Tokens[k + 1].Kind = tkIdent) then
      begin names[n] := k + 1; Inc(n); end
      else if (Tokens[k].Kind = tkIdent) and PyNcLineStart(k, lo) and
              (Tokens[k + 1].Kind = tkAssign) and (k + 3 < TokCount) and
              (Tokens[k + 2].Kind = tkIdent) and (Tokens[k + 3].Kind = tkNewline) then
      begin
        nm := PyLexTokText(k + 2);
        for j := 0 to n - 1 do
          if PyNcIs(names[j], nm) then begin names[n] := k; Inc(n); Break; end;
      end
      else if impLine and (Tokens[k].Kind = tkIdent) and (Tokens[k].SLen > 0) and
              (TokChars[Tokens[k].SOffset] >= 'A') and (TokChars[Tokens[k].SOffset] <= 'Z') and
              (Tokens[k + 1].Kind in [tkComma, tkNewline, tkRParen]) then
      begin names[n] := k; Inc(n); end;
    end;
  end;
  if n = 0 then Exit;
  k := lo;
  while k < TokCount - 4 do
  begin
    isLam := PyNcIs(k, 'lambda') and ((k = lo) or (Tokens[k - 1].Kind <> tkDot));
    if not (isLam or ((Tokens[k].Kind = tkFunction) and
                      (Tokens[k + 1].Kind = tkIdent) and (Tokens[k + 2].Kind = tkLParen))) then
    begin Inc(k); Continue; end;
    { the header: e = its ':' }
    if isLam then e := k + 1 else e := k + 2;
    br := 0;
    while (e < TokCount) and not ((br = 0) and (Tokens[e].Kind in [tkColon, tkNewline, tkEOF])) do
    begin
      if Tokens[e].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
      else if Tokens[e].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br);
      Inc(e);
    end;
    if (e >= TokCount) or (Tokens[e].Kind <> tkColon) then begin Inc(k); Continue; end;
    { the body [bA, bB) }
    bA := e + 1;
    if isLam then
    begin
      bB := bA; br := 0;
      while bB < TokCount do
      begin
        if Tokens[bB].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
        else if Tokens[bB].Kind in [tkRParen, tkRBrack, tkEnd] then
        begin
          Dec(br);
          if br < 0 then Break;
        end
        else if (Tokens[bB].Kind in [tkNewline, tkEOF]) or
                ((br = 0) and ((Tokens[bB].Kind = tkComma) or PyNcIs(bB, 'for'))) then Break;
        Inc(bB);
      end;
    end
    else
    begin
      bA := e + 3;
      bB := PyNcEnd(k);
      if bB < 0 then begin Inc(k); Continue; end;
    end;
    br := 0;
    j := k + 1;
    while j < e do
    begin
      if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
      else if Tokens[j].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
      else if (Tokens[j].Kind = tkIdent) and
              ((isLam and (br = 0) and ((j = k + 1) or (Tokens[j - 1].Kind = tkComma))) or
               ((not isLam) and (br = 1) and (Tokens[j - 1].Kind in [tkLParen, tkComma]) and
                (Tokens[j + 1].Kind in [tkColon, tkComma, tkAssign, tkRParen]))) then
      begin
        nm := PyLexTokText(j);
        used := False;
        for i := 0 to n - 1 do
          if PyNcIs(names[i], nm) then begin used := True; Break; end;
        if used then
        begin
          used := False;
          for i := bA to bB - 1 do if IsUse(i) then begin used := True; Break; end;
        end;
        if used and isLam then
        begin
          for i := bA to bB - 1 do
            if PyNcIs(i, nm) and (Tokens[i - 1].Kind <> tkDot) and
               (Tokens[i + 1].Kind <> tkAssign) then PyNcSetName(i, nm + '__pxxp');
          PyNcSetName(j, nm + '__pxxp');
        end
        else if used and not PyNcBinds(bA, bB, -1, -1, nm) then
        begin
          for i := bA to bB - 1 do
            if IsUse(i) then PyNcSetName(i, nm + '__pxxp');
          ins[0] := Tokens[j]; ins[0].IVal := 0;
          ins[1] := ins[0]; ins[1].Kind := tkAssign; ins[1].SOffset := 0; ins[1].SLen := 0;
          ins[2] := ins[0];
          ins[3] := ins[1]; ins[3].Kind := tkNewline;
          InsertTokens(bA, ins, 4);
          PyNcSetName(bA, nm + '__pxxp');
          for i := 0 to n - 1 do if names[i] >= bA then names[i] := names[i] + 4;
          bB := bB + 4;
        end;
      end;
      Inc(j);
    end;
    { a LOCAL of that name is the local throughout the def: renamed whole }
    if not isLam then
      for j := 0 to n - 1 do
      begin
        nm := PyLexTokText(names[j]);
        if (names[j] >= k) and (names[j] < bB) then Continue;
        used := False;
        for i := bA to bB - 1 do
          if IsUse(i) then begin used := True; Break; end;
        if not used or PyNcBinds(k, bA, -1, -1, nm) or
           not PyNcBinds(bA, bB, -1, -1, nm) then Continue;
        impLine := False;
        for i := bA to bB - 1 do
        begin
          if PyNcLineStart(i, lo) then
            impLine := PyNcIs(i, 'from') or PyNcIs(i, 'global') or PyNcIs(i, 'nonlocal') or
                       (Tokens[i].Kind = tkUses);
          if PyNcIs(i, nm) and (impLine or
             (Tokens[i - 1].Kind in [tkFunction, tkClass])) then begin used := False; Break; end;
        end;
        if not used then Continue;
        br := 0;
        for i := bA to bB - 1 do
        begin
          if Tokens[i].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
          else if Tokens[i].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br);
          if PyNcIs(i, nm) and (Tokens[i - 1].Kind <> tkDot) and
             not ((br > 0) and (Tokens[i + 1].Kind = tkAssign)) then
            PyNcSetName(i, nm + '__pxxp');
        end;
      end;
    Inc(k);
  end;
end;

{ A stdlib name the compiler serves at the CALL (PyStdlibCallProc: argument
  guards, arity, defaults) has no routine to hand out as a value, so
  `key=os.path.basename` or `f = os.getcwd` becomes the lambda that makes that
  call. Its parameters, '|' between them: 'y=' has the default None, '*r'
  collects, 'exist_ok:' is a keyword with the default False. '-' = not one. }
function PyShimValueParams(const dotted: AnsiString): AnsiString;
begin
  Result := '-';
  if (dotted = 'os.getcwd') or (dotted = 'os.getpid') or (dotted = 'os.getuid') or
     (dotted = 'os.geteuid') or (dotted = 'os.getgid') or
     (dotted = 'sys.stdin.read') or (dotted = 'sys.stdin.readline') or
     (dotted = 'sys.stdin.isatty') or (dotted = 'sys.stdout.flush') or
     (dotted = 'sys.stdout.isatty') or (dotted = 'sys.stderr.flush') or
     (dotted = 'sys.stderr.isatty') or (dotted = 'random.random') then
    Result := ''
  else if (dotted = 'os.path.isabs') or (dotted = 'os.path.exists') or
     (dotted = 'os.path.abspath') or (dotted = 'os.path.dirname') or
     (dotted = 'os.path.basename') or (dotted = 'os.path.isdir') or
     (dotted = 'os.path.isfile') or (dotted = 'os.path.splitext') or
     (dotted = 'os.path.split') or (dotted = 'os.path.normpath') or
     (dotted = 'os.path.getsize') or (dotted = 'os.path.getmtime') or
     (dotted = 'os.path.expanduser') or (dotted = 'os.remove') or
     (dotted = 'os.stat') or (dotted = 'os.mkdir') or
     (dotted = 'os.rmdir') or (dotted = 'sys.stdout.write') or
     (dotted = 'sys.stderr.write') or
     (dotted = 'random.choice') or (dotted = 'random.shuffle') or
     (dotted = 'random.seed') then
    Result := 'x'
  else if dotted = 'os.listdir' then
    Result := 'x='
  else if (dotted = 'os.rename') or (dotted = 'os.replace') or
     (dotted = 'os.read') or (dotted = 'os.write') or (dotted = 'os.access') or
     (dotted = 'random.randint') or (dotted = 'random.uniform') then
    Result := 'x|y'
  else if (dotted = 'os.environ.get') or (dotted = 'os.getenv') then
    Result := 'x|y='
  else if dotted = 'os.path.join' then
    Result := 'x|*r'
  else if dotted = 'os.makedirs' then
    Result := 'x|exist_ok:'
  { builtins whose call picks a helper from its arguments' types }
  else if (dotted = 'divmod') or (dotted = 'filter') or (dotted = 'map') then
    Result := 'x|y'
  else if dotted = 'zip' then
    Result := '*r'
  else if dotted = 'enumerate' then
    Result := 'x|y@';
end;

{ Replace Tokens[at .. at+n-1], the name as written, by the lambda. }
procedure PyShimValueLambda(at, n: Integer; const params: AnsiString);
var out: array of TRawToken; cnt, pass, i, line: Integer; rest, p: AnsiString; first: Boolean;

  procedure Add(k: TTokenKind; const sv: AnsiString);
  begin
    PyEmitToken(k, 0, line, sv);        { into the pool, then lifted off the end }
    Dec(TokCount);
    out[cnt] := Tokens[TokCount];
    Inc(cnt);
  end;

begin
  SetLength(out, 40);
  cnt := 0;
  line := Tokens[at].Line;
  Add(tkLParen, '');
  Add(tkIdent, 'lambda');
  for pass := 0 to 1 do
  begin
    if pass = 1 then
    begin
      Add(tkColon, '');
      for i := 0 to n - 1 do begin out[cnt] := Tokens[at + i]; Inc(cnt); end;
      Add(tkLParen, '');
    end;
    rest := params;
    first := True;
    while rest <> '' do
    begin
      i := Pos('|', rest);
      if i = 0 then begin p := rest; rest := ''; end
      else begin p := Copy(rest, 1, i - 1); rest := Copy(rest, i + 1, Length(rest) - i); end;
      if not first then Add(tkComma, '');
      first := False;
      if p[1] = '*' then
      begin
        Add(tkStar, '');
        Add(tkIdent, Copy(p, 2, Length(p) - 1));
      end
      else if p[Length(p)] = '=' then
      begin
        Add(tkIdent, Copy(p, 1, Length(p) - 1));
        if pass = 0 then begin Add(tkAssign, ''); Add(tkNil, ''); end;
      end
      else if p[Length(p)] = '@' then
      begin
        Add(tkIdent, Copy(p, 1, Length(p) - 1));
        if pass = 0 then
        begin
          Add(tkAssign, '');
          Add(tkInteger, '');
          out[cnt - 1].IVal := 0;
        end;
      end
      else if p[Length(p)] = ':' then
      begin
        Add(tkIdent, Copy(p, 1, Length(p) - 1));
        Add(tkAssign, '');
        if pass = 0 then Add(tkFalse, '') else Add(tkIdent, Copy(p, 1, Length(p) - 1));
      end
      else
        Add(tkIdent, p);
    end;
  end;
  Add(tkRParen, '');
  Add(tkRParen, '');
  { the first n over the name itself, the rest inserted after it }
  Inc(TokEditGen);
  for i := 0 to n - 1 do Tokens[at + i] := out[i];
  for i := n to cnt - 1 do out[i - n] := out[i];
  InsertTokens(at + n, out, cnt - n);
end;

{ Is the imported name nm bound any other way in this file (an assignment, a
  parameter, a loop or `as` target)? Then a bare `nm` may not mean the import.
  What a class body binds (`def replace`, `fields = 4`) is an attribute, not
  the name. }
function PyShimNameRebound(lo: Integer; const nm: AnsiString; importTok: Integer): Boolean;
var i, j, depth: Integer; opensClass, inClass, colon: Boolean; clsAt: array[0..63] of Boolean;
begin
  Result := True;
  i := lo;
  depth := 0;
  clsAt[0] := False;
  opensClass := False;
  while i < TokCount do
  begin
    if PyNcLineStart(i, lo) and not (Tokens[i].Kind in [tkIndent, tkDedent, tkNewline]) then
      opensClass := Tokens[i].Kind = tkClass;
    if Tokens[i].Kind = tkIndent then
    begin
      Inc(depth);
      if depth <= High(clsAt) then clsAt[depth] := opensClass;
    end
    else if (Tokens[i].Kind = tkDedent) and (depth > 0) then Dec(depth);
    inClass := (depth <= High(clsAt)) and clsAt[depth];
    if (i <> importTok) and PyNcIs(i, nm) and
       not ((i > lo) and (Tokens[i - 1].Kind = tkDot)) then
    begin
      if (i > lo) and (((Tokens[i - 1].Kind in [tkFunction, tkClass]) and not inClass) or
         PyNcIs(i - 1, 'as') or PyNcIs(i - 1, 'for') or PyNcIs(i - 1, 'lambda') or
         PyNcIs(i - 1, 'global') or PyNcIs(i - 1, 'del')) then Exit;
      if (i + 1 < TokCount) and (Tokens[i + 1].Kind in [tkAssign, tkColon]) and
         PyNcLineStart(i, lo) and not inClass then Exit;
      { anywhere in a line that opens a def, or among a lambda's parameters }
      j := i;
      colon := False;
      while not PyNcLineStart(j, lo) do
      begin
        Dec(j);
        if Tokens[j].Kind = tkColon then colon := True;    { past a lambda's parameters }
        if PyNcIs(j, 'lambda') and not colon then Exit;
      end;
      if (Tokens[j].Kind = tkFunction) and (i <> j + 1) then Exit;
      if (j = i) and (Tokens[i + 1].Kind = tkComma) then Exit;   { a, b = .. }
    end;
    Inc(i);
  end;
  Result := False;
end;

{ the program names dataclasses.fields / asdict / astuple / is_dataclass }
var PyDcFieldsWanted: Boolean;

{ The pylib routine behind a dataclasses function that is not compile-time }
function PyDcRuntimeName(const nm: AnsiString): AnsiString;
begin
  Result := '';
  if (nm = 'asdict') or (nm = 'astuple') or (nm = 'fields') or (nm = 'is_dataclass') then
    Result := 'pydc_' + nm;
end;


{ `dataclasses.asdict` and an imported `asdict` become pylib's pydc_asdict, an
  imported `replace` the `dataclasses.replace` the parser compiles. }
procedure PyDcFuncNames(lo: Integer);
var i, j, k: Integer; nm, own: AnsiString; ins: array of TRawToken;
begin
  i := lo;
  while i + 2 < TokCount do
  begin
    if PyNcIs(i, 'dataclasses') and (Tokens[i + 1].Kind = tkDot) and
       not ((i > lo) and (Tokens[i - 1].Kind in [tkDot, tkUses])) and
       (Tokens[i + 2].Kind = tkIdent) and (PyDcRuntimeName(PyLexTokText(i + 2)) <> '') then
    begin
      PyDcFieldsWanted := True;
      PyNcSetName(i, PyDcRuntimeName(PyLexTokText(i + 2)));
      RemoveTokens(i + 1, 2);
    end
    else if PyNcIs(i, 'from') and PyNcLineStart(i, lo) and PyNcIs(i + 1, 'dataclasses') and
            (Tokens[i + 2].Kind = tkUses) then
    begin
      j := i + 3;
      while (j < TokCount) and (Tokens[j].Kind in [tkIdent, tkLParen, tkComma, tkRParen]) do
      begin
        if Tokens[j].Kind = tkIdent then
        begin
          nm := PyLexTokText(j);
          if (j + 2 < TokCount) and PyNcIs(j + 1, 'as') then Inc(j, 2);
          own := PyLexTokText(j);
          if ((nm = 'replace') or (PyDcRuntimeName(nm) <> '')) and
             not PyShimNameRebound(lo, own, j) then
          begin
            if nm <> 'replace' then PyDcFieldsWanted := True;
            { a def above the import calls it too }
            k := j + 1;
            if PySubOuter(i, lo) < 0 then k := lo + 1;
            while k < TokCount do
            begin
              if PyNcIs(k, own) and not (Tokens[k - 1].Kind in [tkDot, tkFunction]) and
                 not (Tokens[k + 1].Kind = tkAssign) then
              begin
                if nm <> 'replace' then PyNcSetName(k, PyDcRuntimeName(nm))
                else if Tokens[k + 1].Kind = tkLParen then
                begin
                  SetLength(ins, 2);
                  PyEmitToken(tkDot, 0, Tokens[k].Line, '');
                  Dec(TokCount); ins[0] := Tokens[TokCount];
                  PyEmitToken(tkIdent, 0, Tokens[k].Line, 'replace');
                  Dec(TokCount); ins[1] := Tokens[TokCount];
                  PyNcSetName(k, 'dataclasses');
                  InsertTokens(k + 1, ins, 2);
                  if k < i then begin Inc(i, 2); Inc(j, 2); end;
                  Inc(k, 2);
                end;
              end;
              Inc(k);
              if k = i then k := j + 1;
            end;
          end;
        end;
        Inc(j);
      end;
    end;
    Inc(i);
  end;
end;

{ Is the builtin named at i read as a TYPE: `isinstance(x, map)`, `type(x) is
  zip`, a class's base? Then it stays a type. }
function PyBuiltinReadAsType(i, lo: Integer): Boolean;
var j, br: Integer;
begin
  Result := (i <= lo) or (Tokens[i - 1].Kind in [tkEq, tkNeq, tkIn, tkNot]) or
            PyNcIs(i - 1, 'is');
  br := 0;
  j := i - 1;
  while (j > lo) and not Result and not (Tokens[j].Kind in [tkNewline, tkIndent, tkDedent]) do
  begin
    if Tokens[j].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(br)
    else if Tokens[j].Kind in [tkLParen, tkLBrack, tkBegin] then
    begin
      if br > 0 then Dec(br)
      else if PyNcIs(j - 1, 'isinstance') or PyNcIs(j - 1, 'issubclass') or
              PyNcIs(j - 1, 'callable') or (Tokens[j - 2].Kind = tkClass) then Result := True
      { `x: map` is an annotation, `{"m": map}` a value }
      else if Tokens[j].Kind = tkBegin then Exit;
    end;
    Dec(j);
  end;
  if Tokens[i - 1].Kind = tkColon then Result := True;
end;

procedure PyShimValues(lo: Integer);
var i, n, j, k, na: Integer; dotted, params, modName: AnsiString;
    aName, aParams: array[0..31] of AnsiString; asValue: Boolean;
begin
  na := 0;
  i := lo;
  while i < TokCount do
  begin
    { `from os.path import basename, join as j` }
    if PyNcIs(i, 'from') and PyNcLineStart(i, lo) then
    begin
      modName := '';
      j := i + 1;
      while (j < TokCount) and (Tokens[j].Kind in [tkIdent, tkDot]) do
      begin
        if Tokens[j].Kind = tkDot then modName := modName + '.'
        else modName := modName + PyLexTokText(j);
        Inc(j);
      end;
      if (j < TokCount) and (Tokens[j].Kind = tkUses) and
         ((modName = 'os') or (modName = 'os.path') or (modName = 'random')) then
        while (j + 1 < TokCount) and (Tokens[j + 1].Kind in [tkIdent, tkLParen, tkComma, tkRParen]) do
        begin
          Inc(j);
          if Tokens[j].Kind <> tkIdent then Continue;
          params := PyShimValueParams(modName + '.' + PyLexTokText(j));
          if (j + 2 < TokCount) and PyNcIs(j + 1, 'as') then Inc(j, 2);
          if (params <> '-') and (na <= High(aName)) and
             not PyShimNameRebound(lo, PyLexTokText(j), j) then
          begin
            aName[na] := PyLexTokText(j);
            aParams[na] := params;
            Inc(na);
          end;
        end;
      while (j < TokCount) and not (Tokens[j].Kind in [tkNewline, tkEOF]) do Inc(j);
      i := j;
      Continue;
    end;
    if (Tokens[i].Kind <> tkIdent) or ((i > lo) and
       ((Tokens[i - 1].Kind in [tkDot, tkFunction, tkClass, tkUses]) or PyNcIs(i - 1, 'as'))) then
    begin
      Inc(i);
      Continue;
    end;
    { the whole dotted name }
    n := 1;
    params := '-';
    if PyNcIs(i, 'os') or PyNcIs(i, 'sys') or PyNcIs(i, 'random') then
    begin
      dotted := PyLexTokText(i);
      while (i + n + 1 < TokCount) and (n < 5) and (Tokens[i + n].Kind = tkDot) and
            (Tokens[i + n + 1].Kind = tkIdent) do
      begin
        dotted := dotted + '.' + PyLexTokText(i + n + 1);
        Inc(n, 2);
      end;
      if n > 1 then params := PyShimValueParams(dotted);
    end
    else if (PyNcIs(i, 'divmod') or PyNcIs(i, 'map') or PyNcIs(i, 'filter') or
             PyNcIs(i, 'zip') or PyNcIs(i, 'enumerate')) then
    begin
      if not (Tokens[i + 1].Kind in [tkLParen, tkDot, tkAssign, tkColon]) and
         not PyBuiltinReadAsType(i, lo) and not PyShimNameRebound(lo, PyLexTokText(i), -1) then
        params := PyShimValueParams(PyLexTokText(i));
    end
    else
      for k := 0 to na - 1 do
        if PyNcIs(i, aName[k]) then params := aParams[k];
    { not a call, a member of it, a keyword label or a store }
    asValue := (params <> '-') and (i + n < TokCount) and
               not (Tokens[i + n].Kind in [tkLParen, tkDot, tkAssign]);
    if asValue then
    begin
      j := TokCount;
      PyShimValueLambda(i, n, params);
      Inc(i, n + (TokCount - j));
    end
    else
      Inc(i, n);
  end;
end;

{ `for b.s in xs:` and `for i, xs[1] in ..`: the loop binds a hidden name and
  the body starts by storing it, which is the order CPython stores in. }
procedure PyForTargets(lo: Integer);
var i, j, e, br, inAt, body, n, cnt, line, names: Integer; hid: AnsiString;
    els: array of TRawToken; oneLine, compound: Boolean;

  procedure Add(k: TTokenKind; const sv: AnsiString);
  begin
    PyEmitToken(k, 0, line, sv);
    Dec(TokCount);
    if cnt > High(els) then SetLength(els, cnt * 2 + 16);
    els[cnt] := Tokens[TokCount];
    Inc(cnt);
  end;

begin
  n := 0;
  i := lo;
  while i + 2 < TokCount do
  begin
    if PyNcIs(i, 'for') and PyNcLineStart(i, lo) then
    begin
      inAt := i + 1;
      br := 0;
      names := 0;
      compound := False;
      while (inAt < TokCount) and not (Tokens[inAt].Kind in [tkNewline, tkEOF]) and
            not ((br = 0) and (Tokens[inAt].Kind = tkIn)) do
      begin
        if Tokens[inAt].Kind in [tkLParen, tkLBrack] then Inc(br)
        else if Tokens[inAt].Kind in [tkRParen, tkRBrack] then Dec(br);
        if Tokens[inAt].Kind = tkComma then Inc(names);
        if (Tokens[inAt].Kind = tkDot) or (names > 6) or
           ((Tokens[inAt].Kind = tkLBrack) and (Tokens[inAt - 1].Kind in [tkIdent, tkRBrack, tkRParen])) then
          compound := True;
        Inc(inAt);
      end;
      { `for x in "a", b:`: a tuple without its parentheses }
      if Tokens[inAt].Kind = tkIn then
      begin
        br := 0;
        e := inAt + 1;
        body := -1;
        while (e < TokCount) and not (Tokens[e].Kind in [tkNewline, tkEOF]) and
              not ((br = 0) and (Tokens[e].Kind = tkColon)) do
        begin
          if Tokens[e].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
          else if Tokens[e].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
          else if (br = 0) and (Tokens[e].Kind = tkComma) then body := e
          { a lambda's own colon }
          else if (br = 0) and PyNcIs(e, 'lambda') then begin body := -1; Break; end;
          Inc(e);
        end;
        if (body > 0) and (Tokens[e].Kind = tkColon) then
        begin
          line := Tokens[i].Line;
          cnt := 0;
          SetLength(els, 4);
          Add(tkRParen, '');
          InsertTokens(e, els, 1);
          cnt := 0;
          Add(tkLParen, '');
          InsertTokens(inAt + 1, els, 1);
        end;
      end;
      if compound and (Tokens[inAt].Kind = tkIn) then
      begin
        line := Tokens[i].Line;
        cnt := 0;
        SetLength(els, 32);
        j := i + 1;
        while j < inAt do
        begin
          if Tokens[j].Kind in [tkComma, tkLParen, tkRParen, tkLBrack, tkRBrack, tkStar] then
          begin
            Inc(j);
            Continue;
          end;
          { one target: to the comma or closing bracket that ends it }
          e := j;
          br := 0;
          while e < inAt do
          begin
            if (br = 0) and (Tokens[e].Kind in [tkComma, tkRParen, tkRBrack]) then Break;
            if Tokens[e].Kind in [tkLParen, tkLBrack] then Inc(br)
            else if Tokens[e].Kind in [tkRParen, tkRBrack] then Dec(br);
            Inc(e);
          end;
          if e > j + 1 then
          begin
            Inc(n);
            hid := '__pxxfor' + AIntToStr(n) + '_' + AIntToStr(line);
            for br := j to e - 1 do
            begin
              if cnt > High(els) then SetLength(els, cnt * 2 + 16);
              els[cnt] := Tokens[br];
              Inc(cnt);
            end;
            Add(tkAssign, '');
            Add(tkIdent, hid);
            Add(tkNewline, '');
            PyNcSetName(j, hid);
            RemoveTokens(j + 1, e - j - 1);
            inAt := inAt - (e - j - 1);
          end;
          Inc(j);
        end;
        body := inAt;
        br := 0;
        while (body < TokCount) and not ((br = 0) and (Tokens[body].Kind = tkColon)) do
        begin
          if Tokens[body].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
          else if Tokens[body].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br);
          Inc(body);
        end;
        oneLine := (body + 2 >= TokCount) or (Tokens[body + 1].Kind <> tkNewline);
        if oneLine then
        begin
          for br := 0 to cnt - 1 do
            if els[br].Kind = tkNewline then els[br].Kind := tkSemicolon;
          InsertTokens(body + 1, els, cnt);
        end
        else if Tokens[body + 2].Kind = tkIndent then
          InsertTokens(body + 3, els, cnt);
      end;
    end;
    Inc(i);
  end;
end;

{ ---- `match` / `case` ----

  A token pass turns the statement into an if chain over a hidden name that
  holds the subject:

      match v:                       __pxxmatchN: Any = (v)
          case [x, 0] if x > 1:      if pymatch_seq(__pxxmatchN, 2, False) and
              body                      __pxxmatchN[1] == 0 and
          case _:                       [x := __pxxmatchN[0]] and (x > 1):
              body2                      body
                                     else:
                                         body2

  A pattern gives two lists of conditions: its tests, and the names it binds,
  which come after all of the tests because a pattern that fails binds
  nothing. `[x := v]` is a non-empty list and so always true. }
procedure PyTbTok(var b: TPyTokBuf; const t: TRawToken);
begin
  if b.N > High(b.T) then SetLength(b.T, b.N * 2 + 16);
  b.T[b.N] := t;
  Inc(b.N);
end;

procedure PyTbAdd(var b: TPyTokBuf; k: TTokenKind; const sv: AnsiString; line: Integer);
begin
  PyEmitToken(k, 0, line, sv);
  Dec(TokCount);
  PyTbTok(b, Tokens[TokCount]);
end;

procedure PyTbInt(var b: TPyTokBuf; v: Int64; line: Integer);
begin
  if v < 0 then
  begin
    PyTbAdd(b, tkMinus, '', line);
    v := -v;
  end;
  PyEmitToken(tkInteger, v, line, '');
  Dec(TokCount);
  PyTbTok(b, Tokens[TokCount]);
end;

procedure PyTbCat(var b: TPyTokBuf; const c: TPyTokBuf);
var i: Integer;
begin
  for i := 0 to c.N - 1 do PyTbTok(b, c.T[i]);
end;

procedure PyTbPool(var b: TPyTokBuf; a, e: Integer);
var i: Integer;
begin
  for i := a to e - 1 do PyTbTok(b, Tokens[i]);
end;

{ the `and` in front of the next condition }
procedure PyTbAnd(var b: TPyTokBuf; line: Integer);
begin
  if b.N > 0 then PyTbAdd(b, tkAnd, '', line);
end;

procedure PyTbInit(var b: TPyTokBuf);
begin
  SetLength(b.T, 0);
  b.N := 0;
end;

procedure PyMatchError(at: Integer; const msg: AnsiString);
begin
  CurTok.Line := Tokens[at].Line;
  TokPos := at;
  Error('Nil Python: match: ' + msg);
end;

{ The names a class pattern's positional arguments stand for: __match_args__,
  or the fields of a dataclass or NamedTuple, its bases' first. False when the
  class is not in this file or declares neither. }
function PyMatchArgs(const cls: AnsiString; lo, depth: Integer;
                     var names: array of AnsiString; var n: Integer): Boolean;
var i, j, e, d, k, deco: Integer; auto, kwAll, kwOnly: Boolean; nm: AnsiString;
begin
  Result := False;
  if depth > 16 then Exit;
  for i := lo to TokCount - 3 do
    if (Tokens[i].Kind = tkClass) and PyNcLineStart(i, lo) and PyNcIs(i + 1, cls) then
    begin
      e := PyNcEnd(i);
      if e < 0 then Exit;
      { the decorator lines above }
      auto := False;
      kwAll := False;
      deco := i - 1;
      while (deco > lo) and not (Tokens[deco].Kind in [tkIndent, tkDedent]) do
      begin
        k := deco;
        while (k > lo) and not (Tokens[k - 1].Kind in [tkNewline, tkIndent, tkDedent]) do Dec(k);
        if Tokens[k].Kind <> tkAt then Break;
        for j := k to deco do
          if PyNcIs(j, 'dataclass') then auto := True
          else if PyNcIs(j, 'kw_only') and (Tokens[j + 2].Kind = tkTrue) then kwAll := True;
        deco := k - 1;
      end;
      j := i + 2;
      if Tokens[j].Kind = tkLParen then
        while Tokens[j].Kind <> tkColon do
        begin
          Inc(j);
          if Tokens[j].Kind = tkIdent then
          begin
            nm := PyLexTokText(j);
            if nm = 'NamedTuple' then auto := True
            else if (nm <> cls) and PyMatchArgs(nm, lo, depth + 1, names, n) then Result := True;
          end;
        end;
      while Tokens[j].Kind <> tkIndent do Inc(j);
      d := 0;
      while j < e do
      begin
        if Tokens[j].Kind = tkIndent then Inc(d)
        else if Tokens[j].Kind = tkDedent then Dec(d)
        else if (d = 1) and PyNcLineStart(j, lo) then
        begin
          if PyNcIs(j, '__match_args__') then
          begin
            n := 0;
            while not (Tokens[j].Kind in [tkNewline, tkEOF]) do
            begin
              if (Tokens[j].Kind = tkString) and (n <= High(names)) then
              begin
                names[n] := PyLexTokText(j);
                Inc(n);
              end;
              Inc(j);
            end;
            Result := True;
            Exit;
          end
          else if auto and (Tokens[j].Kind = tkIdent) and (Tokens[j + 1].Kind = tkColon) and
                  not PyNcIs(j + 2, 'ClassVar') then
          begin
            Result := True;
            nm := PyLexTokText(j);
            { a keyword-only field has no position }
            kwOnly := kwAll or (Pos(':' + cls + '.' + nm + ':', PyDcKwOnly) > 0);
            k := j + 2;
            while not (Tokens[k].Kind in [tkNewline, tkEOF]) do
            begin
              if PyNcIs(k, 'KW_ONLY') then begin kwAll := True; kwOnly := True; end
              else if PyNcIs(k, 'kw_only') and (Tokens[k + 1].Kind = tkAssign) then kwOnly := Tokens[k + 2].Kind = tkTrue;
              Inc(k);
            end;
            if kwOnly then begin Inc(j); Continue; end;
            k := 0;
            while (k < n) and (names[k] <> nm) do Inc(k);
            if (k = n) and (n <= High(names)) then
            begin
              names[n] := nm;
              Inc(n);
            end;
          end;
        end;
        Inc(j);
      end;
      Exit;
    end;
end;

procedure PyMatchPattern(var p: Integer; stop, lo: Integer; const path: TPyTokBuf;
                         var tests, caps: TPyTokBuf); forward;

{ `[name := path]` }
procedure PyMatchBind(at: Integer; const path: TPyTokBuf; var caps: TPyTokBuf);
var line: Integer;
begin
  line := Tokens[at].Line;
  PyTbAnd(caps, line);
  PyTbAdd(caps, tkLBrack, '', line);
  PyTbTok(caps, Tokens[at]);
  PyTbAdd(caps, tkColon, '', line);
  PyTbAdd(caps, tkAssign, '', line);
  PyTbCat(caps, path);
  PyTbAdd(caps, tkRBrack, '', line);
end;

{ The patterns of a sequence at p, to the token `close` (or to stop). }
procedure PyMatchSeq(var p: Integer; stop, lo: Integer; close: TTokenKind;
                     const path: TPyTokBuf; var tests, caps: TPyTokBuf);
var q, br, n, star, k, line: Integer; sub, rest: TPyTokBuf; fresh: Boolean;
begin
  line := Tokens[p].Line;
  { how many, and which is the star }
  n := 0;
  star := -1;
  br := 0;
  fresh := True;
  q := p;
  while (q < stop) and not ((br = 0) and (Tokens[q].Kind = close)) do
  begin
    if fresh then
    begin
      if Tokens[q].Kind = tkStar then
      begin
        if star >= 0 then PyMatchError(q, 'two starred names in one sequence pattern');
        star := n;
      end;
      Inc(n);
      fresh := False;
    end;
    if Tokens[q].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
    else if Tokens[q].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
    else if (br = 0) and (Tokens[q].Kind = tkComma) then fresh := True;
    Inc(q);
  end;
  PyTbAnd(tests, line);
  PyTbAdd(tests, tkIdent, 'pymatch_seq', line);
  PyTbAdd(tests, tkLParen, '', line);
  PyTbCat(tests, path);
  PyTbAdd(tests, tkComma, '', line);
  if star >= 0 then PyTbInt(tests, n - 1, line) else PyTbInt(tests, n, line);
  PyTbAdd(tests, tkComma, '', line);
  if star >= 0 then PyTbInt(tests, 1, line) else PyTbInt(tests, 0, line);
  PyTbAdd(tests, tkRParen, '', line);
  for k := 0 to n - 1 do
  begin
    if k = star then
    begin
      Inc(p);
      if Tokens[p].Kind <> tkIdent then PyMatchError(p, 'a name is expected after *');
      if not PyNcIs(p, '_') then
      begin
        PyTbInit(rest);
        PyTbAdd(rest, tkIdent, 'pymatch_rest', line);
        PyTbAdd(rest, tkLParen, '', line);
        PyTbCat(rest, path);
        PyTbAdd(rest, tkComma, '', line);
        PyTbInt(rest, star, line);
        PyTbAdd(rest, tkComma, '', line);
        PyTbInt(rest, n - 1 - star, line);
        PyTbAdd(rest, tkRParen, '', line);
        PyMatchBind(p, rest, caps);
      end;
      Inc(p);
    end
    else
    begin
      PyTbInit(sub);
      PyTbCat(sub, path);
      PyTbAdd(sub, tkLBrack, '', line);
      if (star >= 0) and (k > star) then PyTbInt(sub, k - n, line) else PyTbInt(sub, k, line);
      PyTbAdd(sub, tkRBrack, '', line);
      PyMatchPattern(p, q, lo, sub, tests, caps);
    end;
    if p < q then
    begin
      if Tokens[p].Kind <> tkComma then PyMatchError(p, 'this pattern is not supported');
      Inc(p);
    end;
  end;
end;

procedure PyMatchMapping(var p: Integer; stop, lo: Integer; const path: TPyTokBuf;
                         var tests, caps: TPyTokBuf);
var line, a: Integer; key, keys, sub: TPyTokBuf;
begin
  line := Tokens[p].Line;
  PyTbInit(keys);
  PyTbAnd(tests, line);
  PyTbAdd(tests, tkIdent, 'isinstance', line);
  PyTbAdd(tests, tkLParen, '', line);
  PyTbCat(tests, path);
  PyTbAdd(tests, tkComma, '', line);
  PyTbAdd(tests, tkIdent, 'dict', line);
  PyTbAdd(tests, tkRParen, '', line);
  Inc(p);
  while (p < stop) and (Tokens[p].Kind <> tkEnd) do
  begin
    if (Tokens[p].Kind = tkStar) and (Tokens[p + 1].Kind = tkStar) then
    begin
      Inc(p, 2);
      PyTbInit(sub);
      PyTbAdd(sub, tkIdent, 'pymatch_dictrest', line);
      PyTbAdd(sub, tkLParen, '', line);
      PyTbCat(sub, path);
      PyTbAdd(sub, tkComma, '', line);
      PyTbAdd(sub, tkLBrack, '', line);
      PyTbCat(sub, keys);
      PyTbAdd(sub, tkRBrack, '', line);
      PyTbAdd(sub, tkRParen, '', line);
      if Tokens[p].Kind <> tkIdent then PyMatchError(p, 'a name is expected after **');
      PyMatchBind(p, sub, caps);
      Inc(p);
    end
    else
    begin
      a := p;
      while (p < stop) and
            (Tokens[p].Kind in [tkIdent, tkDot, tkString, tkInteger, tkFloat, tkMinus, tkTrue, tkFalse, tkNil]) do
        Inc(p);
      if (p = a) or (Tokens[p].Kind <> tkColon) then
        PyMatchError(p, 'this mapping key is not supported');
      PyTbInit(key);
      PyTbPool(key, a, p);
      Inc(p);
      PyTbAdd(tests, tkAnd, '', line);
      PyTbCat(tests, key);
      PyTbAdd(tests, tkIn, '', line);
      PyTbCat(tests, path);
      PyTbCat(keys, key);
      PyTbAdd(keys, tkComma, '', line);
      PyTbInit(sub);
      PyTbCat(sub, path);
      PyTbAdd(sub, tkLBrack, '', line);
      PyTbCat(sub, key);
      PyTbAdd(sub, tkRBrack, '', line);
      PyMatchPattern(p, stop, lo, sub, tests, caps);
    end;
    if Tokens[p].Kind = tkComma then Inc(p)
    else if Tokens[p].Kind <> tkEnd then PyMatchError(p, 'this pattern is not supported');
  end;
  Inc(p);
end;

{ `Cls(P, name=P)`: the class is Tokens[a..p-1], p is at its '('. }
procedure PyMatchClass(a: Integer; var p: Integer; stop, lo: Integer; const path: TPyTokBuf;
                       var tests, caps: TPyTokBuf);
var line, np, nn: Integer; sub: TPyTokBuf; cls, attr: AnsiString;
    names: array[0..63] of AnsiString; known: Boolean;
begin
  line := Tokens[a].Line;
  cls := PyLexTokText(p - 1);
  PyTbAnd(tests, line);
  PyTbAdd(tests, tkIdent, 'isinstance', line);
  PyTbAdd(tests, tkLParen, '', line);
  PyTbCat(tests, path);
  PyTbAdd(tests, tkComma, '', line);
  PyTbPool(tests, a, p);
  PyTbAdd(tests, tkRParen, '', line);
  Inc(p);
  np := 0;
  nn := 0;
  known := False;
  while (p < stop) and (Tokens[p].Kind <> tkRParen) do
  begin
    if (Tokens[p].Kind = tkIdent) and (Tokens[p + 1].Kind = tkAssign) then
    begin
      attr := PyLexTokText(p);
      Inc(p, 2);
    end
    else
    begin
      attr := '';
      if (np = 0) and (p = a + 2) and
         ((cls = 'int') or (cls = 'str') or (cls = 'float') or (cls = 'bool') or
          (cls = 'bytes') or (cls = 'bytearray') or (cls = 'list') or (cls = 'tuple') or
          (cls = 'dict') or (cls = 'set') or (cls = 'frozenset')) then
        { `int(x)`: the argument is the value itself }
      else
      begin
        if np = 0 then known := PyMatchArgs(cls, lo, 0, names, nn);
        if np > 0 then
          if not known then PyMatchError(p, cls + '() accepts 1 positional pattern');
        if not known then
          PyMatchError(p, 'a positional argument needs ' + cls + ' to be a dataclass or to have __match_args__ in this file; write name=pattern');
        if np >= nn then
          PyMatchError(p, cls + '() accepts fewer positional patterns');
        attr := names[np];
      end;
      Inc(np);
    end;
    PyTbInit(sub);
    PyTbCat(sub, path);
    if attr <> '' then
    begin
      PyTbAdd(tests, tkAnd, '', line);
      PyTbAdd(tests, tkIdent, 'hasattr', line);
      PyTbAdd(tests, tkLParen, '', line);
      PyTbCat(tests, path);
      PyTbAdd(tests, tkComma, '', line);
      PyTbAdd(tests, tkString, attr, line);
      PyTbAdd(tests, tkRParen, '', line);
      PyTbAdd(sub, tkDot, '', line);
      PyTbAdd(sub, tkIdent, attr, line);
    end;
    PyMatchPattern(p, stop, lo, sub, tests, caps);
    if Tokens[p].Kind = tkComma then Inc(p)
    else if Tokens[p].Kind <> tkRParen then PyMatchError(p, 'this pattern is not supported');
  end;
  Inc(p);
end;

{ One pattern without a top-level `|` or `as`. }
procedure PyMatchClosed(var p: Integer; stop, lo: Integer; const path: TPyTokBuf;
                        var tests, caps: TPyTokBuf);
var a, q, br, line: Integer; comma: Boolean;
begin
  if p >= stop then PyMatchError(p, 'a pattern is expected');
  line := Tokens[p].Line;
  a := p;
  case Tokens[p].Kind of
    tkTrue, tkFalse, tkNil:
      begin
        PyTbAnd(tests, line);
        PyTbCat(tests, path);
        PyTbAdd(tests, tkIdent, 'is', line);
        PyTbTok(tests, Tokens[p]);
        Inc(p);
      end;
    tkString, tkInteger, tkFloat, tkMinus:
      begin
        while (p < stop) and (Tokens[p].Kind in [tkString, tkInteger, tkFloat, tkMinus, tkPlus]) do Inc(p);
        { `2 + 3j`: the lexer has made the 3j a call }
        if (p < stop) and PyNcIs(p, 'pycomplex_make') then
          while (p < stop) and (Tokens[p - 1].Kind <> tkRParen) do Inc(p);
        PyTbAnd(tests, line);
        PyTbCat(tests, path);
        PyTbAdd(tests, tkEq, '', line);
        PyTbAdd(tests, tkLParen, '', line);
        PyTbPool(tests, a, p);
        PyTbAdd(tests, tkRParen, '', line);
      end;
    tkLBrack:
      begin
        Inc(p);
        PyMatchSeq(p, stop, lo, tkRBrack, path, tests, caps);
        Inc(p);
      end;
    tkBegin: PyMatchMapping(p, stop, lo, path, tests, caps);
    tkLParen:
      begin
        { a group, or with a comma (or nothing) inside a sequence }
        q := p + 1;
        br := 0;
        comma := Tokens[q].Kind = tkRParen;
        while (q < stop) and not ((br = 0) and (Tokens[q].Kind = tkRParen)) do
        begin
          if Tokens[q].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
          else if Tokens[q].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
          else if (br = 0) and (Tokens[q].Kind = tkComma) then comma := True;
          Inc(q);
        end;
        Inc(p);
        if comma then PyMatchSeq(p, stop, lo, tkRParen, path, tests, caps)
        else PyMatchPattern(p, q, lo, path, tests, caps);
        if (p >= stop) or (Tokens[p].Kind <> tkRParen) then PyMatchError(p, 'this pattern is not supported');
        Inc(p);
      end;
    tkIdent:
      begin
        Inc(p);
        while (p + 1 < stop) and (Tokens[p].Kind = tkDot) do Inc(p, 2);
        if PyNcIs(a, 'pycomplex_make') then
        begin
          { `2j` }
          while (p < stop) and (Tokens[p - 1].Kind <> tkRParen) do Inc(p);
          PyTbAnd(tests, line);
          PyTbCat(tests, path);
          PyTbAdd(tests, tkEq, '', line);
          PyTbPool(tests, a, p);
        end
        else if PyNcIs(a, 'bytes') and (p + 2 < stop) and (Tokens[p].Kind = tkLParen) and
           (Tokens[p + 1].Kind = tkString) and (Tokens[p + 2].Kind = tkRParen) then
        begin
          { b"ab", which the lexer has made bytes("ab") }
          Inc(p, 3);
          PyTbAnd(tests, line);
          PyTbCat(tests, path);
          PyTbAdd(tests, tkEq, '', line);
          PyTbPool(tests, a, p);
        end
        else if (p < stop) and (Tokens[p].Kind = tkLParen) then
          PyMatchClass(a, p, stop, lo, path, tests, caps)
        else if p > a + 1 then
        begin
          PyTbAnd(tests, line);
          PyTbCat(tests, path);
          PyTbAdd(tests, tkEq, '', line);
          PyTbPool(tests, a, p);
        end
        else if not PyNcIs(a, '_') then
          PyMatchBind(a, path, caps);
      end;
  else
    PyMatchError(p, 'this pattern is not supported');
  end;
end;

procedure PyMatchPattern(var p: Integer; stop, lo: Integer; const path: TPyTokBuf;
                         var tests, caps: TPyTokBuf);
var t, c, grp: TPyTokBuf; line, alts: Integer; more, binds: Boolean;
begin
  line := Tokens[p].Line;
  PyTbInit(grp);
  alts := 0;
  binds := False;
  repeat
    PyTbInit(t);
    PyTbInit(c);
    PyMatchClosed(p, stop, lo, path, t, c);
    more := (p < stop) and (Tokens[p].Kind = tkPipe);
    Inc(alts);
    if more or (alts > 1) then
    begin
      if alts > 1 then PyTbAdd(grp, tkOr, '', line);
      PyTbAdd(grp, tkLParen, '', line);
      if c.N > 0 then
      begin
        binds := True;
        PyTbAnd(t, line);
        PyTbCat(t, c);
      end;
      if t.N = 0 then PyTbAdd(t, tkTrue, '', line);
      PyTbCat(grp, t);
      PyTbAdd(grp, tkRParen, '', line);
    end;
    if more then Inc(p);
  until not more;
  if alts > 1 then
  begin
    PyTbInit(t);
    PyTbInit(c);
    if binds then
    begin
      PyTbAdd(c, tkLParen, '', line);
      PyTbCat(c, grp);
      PyTbAdd(c, tkRParen, '', line);
    end
    else
    begin
      PyTbAdd(t, tkLParen, '', line);
      PyTbCat(t, grp);
      PyTbAdd(t, tkRParen, '', line);
    end;
  end;
  if t.N > 0 then
  begin
    PyTbAnd(tests, line);
    PyTbCat(tests, t);
  end;
  if c.N > 0 then
  begin
    PyTbAnd(caps, line);
    PyTbCat(caps, c);
  end;
  if (p + 1 < stop) and PyNcIs(p, 'as') then
  begin
    PyMatchBind(p + 1, path, caps);
    Inc(p, 2);
  end;
end;

{ The ':' that ends the statement head starting at i, or -1. }
function PyMatchColon(i: Integer): Integer;
var br: Integer;
begin
  Result := -1;
  br := 0;
  while (i < TokCount) and not (Tokens[i].Kind in [tkNewline, tkEOF, tkIndent, tkDedent]) do
  begin
    if Tokens[i].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
    else if Tokens[i].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
    else if (br = 0) and (Tokens[i].Kind = tkColon) then
    begin
      Result := i;
      Exit;
    end;
    Inc(i);
  end;
end;

procedure PyMatchStatements(lo: Integer);
var i, j, c, d, p, q, g, br, nCase, serial, line: Integer;
    subj, tests, caps, head: TPyTokBuf; comma, wild: Boolean;
begin
  serial := 0;
  i := lo;
  while i + 5 < TokCount do
  begin
    c := -1;
    { a soft keyword: only `match ...:` over an indented `case` is one }
    if PyNcIs(i, 'match') and PyNcLineStart(i, lo) then
    begin
      c := PyMatchColon(i);
      if (c <= i + 1) or (c + 3 >= TokCount) or (Tokens[c + 1].Kind <> tkNewline) or
         (Tokens[c + 2].Kind <> tkIndent) or not PyNcIs(c + 3, 'case') then c := -1;
    end;
    if c > 0 then
    begin
      Inc(serial);
      line := Tokens[i].Line;
      PyTbInit(subj);
      PyTbAdd(subj, tkIdent, '__pxxmatch' + AIntToStr(serial) + '_' + AIntToStr(line), line);
      PyTbInit(head);
      PyTbCat(head, subj);
      PyTbAdd(head, tkColon, '', line);
      PyTbAdd(head, tkIdent, 'Any', line);
      PyTbAdd(head, tkAssign, '', line);
      PyTbAdd(head, tkLParen, '', line);
      PyTbPool(head, i + 1, c);
      PyTbAdd(head, tkRParen, '', line);
      PyTbAdd(head, tkNewline, '', line);
      RemoveTokens(i, c + 3 - i);
      InsertTokens(i, head.T, head.N);
      j := i + head.N;
      nCase := 0;
      while (j < TokCount) and (Tokens[j].Kind <> tkDedent) do
      begin
        if not PyNcIs(j, 'case') then PyMatchError(j, 'a case is expected');
        c := PyMatchColon(j);
        if c < 0 then PyMatchError(j, 'a case needs a '':''');
        line := Tokens[j].Line;
        { the guard, and whether the pattern is an open sequence }
        g := c;
        br := 0;
        comma := False;
        for q := c - 1 downto j + 1 do
        begin
          if Tokens[q].Kind in [tkRParen, tkRBrack, tkEnd] then Inc(br)
          else if Tokens[q].Kind in [tkLParen, tkLBrack, tkBegin] then Dec(br)
          else if (br = 0) and (Tokens[q].Kind = tkIf) then g := q;
        end;
        br := 0;
        for q := j + 1 to g - 1 do
          if Tokens[q].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(br)
          else if Tokens[q].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(br)
          else if (br = 0) and (Tokens[q].Kind = tkComma) then comma := True;
        wild := (g = c) and (g = j + 2) and PyNcIs(j + 1, '_') and (nCase > 0);
        PyTbInit(tests);
        PyTbInit(caps);
        PyTbInit(head);
        if wild then
          PyTbAdd(head, tkElse, '', line)
        else
        begin
          p := j + 1;
          if comma or (Tokens[p].Kind = tkStar) then
            PyMatchSeq(p, g, lo, tkEOF, subj, tests, caps)
          else
            PyMatchPattern(p, g, lo, subj, tests, caps);
          if p <> g then PyMatchError(p, 'this pattern is not supported');
          if nCase = 0 then PyTbAdd(head, tkIf, '', line)
          else PyTbAdd(head, tkIdent, 'elif', line);
          if caps.N > 0 then
          begin
            PyTbAnd(tests, line);
            PyTbCat(tests, caps);
          end;
          if g < c then
          begin
            PyTbAnd(tests, line);
            PyTbAdd(tests, tkLParen, '', line);
            PyTbPool(tests, g + 1, c);
            PyTbAdd(tests, tkRParen, '', line);
          end;
          if tests.N = 0 then PyTbAdd(tests, tkTrue, '', line);
          PyTbCat(head, tests);
        end;
        RemoveTokens(j, c - j);
        InsertTokens(j, head.T, head.N);
        c := j + head.N;
        Inc(nCase);
        { past the body: a one-line suite, or an indented one }
        j := c + 1;
        while not (Tokens[j].Kind in [tkNewline, tkEOF]) do Inc(j);
        Inc(j);
        if (j < TokCount) and (Tokens[j].Kind = tkIndent) then
        begin
          d := 0;
          repeat
            if Tokens[j].Kind = tkIndent then Inc(d)
            else if Tokens[j].Kind = tkDedent then Dec(d);
            Inc(j);
          until (d = 0) or (j >= TokCount);
        end;
        if wild and (Tokens[j].Kind <> tkDedent) then
          PyMatchError(j, 'wildcard makes remaining patterns unreachable');
      end;
      if j < TokCount then RemoveTokens(j, 1);
    end;
    Inc(i);
  end;
end;

{ Does the file just read redirect a standard stream? Its own tokens say so:
  `redirect_stdout`, or `sys.stdout = x` with an x that is not None. Kept for
  the files read after it; one read before the first that does writes to the
  descriptor. }
procedure PyNoteStreamsMove(lo: Integer);
var i, k: Integer; t: AnsiString;
begin
  if PyStreamsMove then Exit;
  for i := lo to TokCount - 1 do
    if Tokens[i].Kind = tkIdent then
    begin
      t := GetTokenStr(i);
      if (t = 'redirect_stdout') or (t = 'redirect_stderr') then
      begin
        { contextlib's own definition is not a use }
        if (i = lo) or (GetTokenStr(i - 1) <> 'class') then PyStreamsMove := True;
      end
      else if ((t = 'stdout') or (t = 'stderr') or (t = 'stdin')) and (i > lo + 1) and (i + 2 < TokCount) and
              (Tokens[i - 1].Kind = tkDot) and (Tokens[i + 1].Kind = tkAssign) and
              ((Tokens[i + 2].Kind <> tkNil) or (t = 'stdin')) and (GetTokenStr(i - 2) = 'sys') then
        PyStreamsMove := True
      else if ((t = 'stdout') or (t = 'stderr') or (t = 'stdin')) and (i > lo + 1) and
              (Tokens[i - 1].Kind = tkDot) and (Tokens[i + 1].Kind = tkComma) and (GetTokenStr(i - 2) = 'sys') then
      begin
        { a target of `sys.stdout, keep = ...`: nothing open before it }
        k := i - 2;
        while (k > lo) and not PyNcLineStart(k, lo) and not (Tokens[k].Kind in [tkLParen, tkAssign]) do Dec(k);
        if PyNcLineStart(k, lo) then
        begin
          k := i + 1;
          while (k < TokCount - 1) and not (Tokens[k].Kind in [tkNewline, tkEOF, tkAssign, tkLParen]) do Inc(k);
          PyStreamsMove := Tokens[k].Kind = tkAssign;
        end;
      end;
      if PyStreamsMove then Exit;
    end;
end;

{ `def f(a, b=2, /, c=3, **kw)`: the slash is a marker, not a parameter (PEP
  570), and every scan of a parameter list would have to step over it, so it
  goes here. What is lost is what a bare `*` loses too, the refusal: a, b can
  also be passed by name, and with a `**kw` such a name binds the parameter
  where CPython puts it in kw. }
procedure PySlashMarkers(lo: Integer);
var i, k, d, depth: Integer;
begin
  i := lo;
  while i + 2 < TokCount do
  begin
    if (Tokens[i].Kind = tkFunction) and (Tokens[i + 2].Kind = tkLParen) then
    begin
      depth := 0;
      k := i + 2;
      while k < TokCount do
      begin
        if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(depth)
        else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then
        begin
          Dec(depth);
          if depth = 0 then Break;
        end
        else if (depth = 1) and (Tokens[k].Kind = tkSlash) and
                (Tokens[k - 1].Kind = tkComma) and (k + 1 < TokCount) and
                (Tokens[k + 1].Kind in [tkComma, tkRParen]) then
        begin
          { how many stand before it: PyNoteHdr }
          Tokens[i].IVal := 1;
          for d := i + 3 to k - 2 do
          begin
            if Tokens[d].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(depth)
            else if Tokens[d].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(depth)
            else if (depth = 1) and (Tokens[d].Kind = tkComma) then Inc(Tokens[i].IVal);
          end;
          RemoveTokens(k - 1, 2);      { the comma before it and the slash }
          Break;
        end;
        Inc(k);
      end;
    end;
    Inc(i);
  end;
end;

procedure PyLexAll(SupportLineNumbers: Boolean);
var
  P: Integer;
  { The pending token's source span. NilPy has 65 PyEmitToken call sites and
    some of them are SYNTHETIC (the complex-literal expansion, the inline-suite
    INDENT/DEDENT pair), which have no source text at all -- so the span is
    taken here, in the one place the scanner knows where a real token began,
    and finalised at the top of the next iteration once P has moved past it.
    Only when the branch appended EXACTLY ONE token: a multi-token expansion
    leaves TokSrcLen at 0 and the diagnostics fall back, which is right --
    those tokens are not in the source.
    bug-a-the-token-pool-stores-text-only-for-identifiers-and-strings }
  pyTokStart, pyTokBase: Integer;
  pyTokPending: Boolean;
  IndentStack: array[0..1024] of Integer;
  IndentStackTop: Integer;
  parenDepth: Integer;
  { `def f(x): return x + 1` — Python's one-line suite. Rather than teach the
    PARSER a second body shape, the lexer normalises it here into the canonical
    NEWLINE INDENT ... NEWLINE DEDENT the multi-line form already produces. That
    matters because a def body is read by several TOKEN-LEVEL scanners as well
    as by the parser (PyRegisterDefShells, PyCollectModuleLocalsAST,
    PyScanDefGlobals — all of which hunt for the body's tkIndent), and every one
    of them would otherwise need the second shape too. Getting one of them wrong
    is silent: the scan finds a different region and the def is typed from it.

    Restricted to `def`, `class`, `try`, `except` and `finally`. The try
    parser reads its clauses as `: NEWLINE INDENT` with no inline branch, and
    so does the `except ... as e` binder scan, so `except OSError: pass` was a
    parse error (bug-nilpy-one-line-except-body-does-not-parse). `if c: break`
    and `while n < 3: n += 1` already work through PyParseSuite's own inline
    branch, and routing them through a synthetic block instead would change
    paths that are not broken.

    The IndentStack is deliberately untouched: the INDENT/DEDENT pair is emitted
    and closed within one physical line, so the next line's real indentation is
    measured against exactly the stack it would have seen. }
  lineIsDefClass: Boolean;   { this logical line opened with `def`, `class`, `try`, `except` or `finally` }
  lineSawColon: Boolean;     { ...and its depth-0 `:` has been passed }
  walrus, headWalrus: Boolean;   { at a `:=`; a bare one is open in this header }
  swapTok: TRawToken;
  inlineSuite: Boolean;      { ...and an INDENT was synthesised, so a DEDENT is owed }
  peekP: Integer;
  { where THIS lex started writing. Not always 0: PyLexAppend leaves the stream
    in place and appends a `.py` module after it, so "no token emitted yet, hence
    a line start" has to be asked about this invocation, not about the stream. }
  streamBase, savedTbLo: Integer;
  AltWidth: Integer;      { the same with a tab of one column: CPython's test of a mix }
  AltStack: array[0..1024] of Integer;
  IndentWidth: Integer;
  IsBlankOrComment: Boolean;
  IsLogicalLine: Boolean;
  contLine, wasCont: Boolean;   { backslash line continuation }
  c, quoteChar, c2: Char;
  s: AnsiString;
  n: Int64;
  floatStart, fpos: Integer;
  k: TTokenKind;
  numBase, digit, startLine: Integer;
  hasDigit, isTriple, rawStr, bytesStr: Boolean;
  cpv: Int64;
  decText: AnsiString;   { the literal's exact decimal digits, for the over-Int64 case }
  { user decorators -- see PyDecBindDef above }
  lineStartTok: Integer;            { first token of the current logical line }
  lastLineFirstKind: TTokenKind;    { ...and of the last one that ended }
  blockIsClass: array[0..1024] of Boolean;   { per IndentStack level: a class body }
  decKind: Integer;
begin
  if not PyLexAppending then
  begin
    TokCount := 0;
    TokCharLen := 0;
  end;
  streamBase := TokCount;
  P := 1;
  SrcLine := 1;

  { Skip a leading UTF-8 BOM. CPython accepts one and ignores it, and .py files
    written on Windows routinely carry it; without this the first token is the
    BOM's first byte and the file dies at "unexpected character" on line 1. }
  if (Length(Source) >= 3) and (Source[1] = #$EF) and (Source[2] = #$BB) and
     (Source[3] = #$BF) then
    P := 4;

  IndentStack[0] := 0;
  IndentStackTop := 0;
  parenDepth := 0;
  contLine := False;
  lineIsDefClass := False;
  lineSawColon := False;
  inlineSuite := False;
  headWalrus := False;
  PyDecTokCount := 0;
  PyDecPendCount := 0;
  PyDecCloseCount := 0;
  blockIsClass[0] := False;
  { a module begins with an empty line, as the main file does: a pass that looks
    at the token before a statement can start at the second one }
  if PyLexAppending and (PySnippetDepth = 0) then PyEmitToken(tkNewline, 0, SrcLine, '');
  { the program starts with an empty line: a pass that looks at the token before
    the one it is at must not leave the array }
  if TokCount = 0 then PyEmitToken(tkNewline, 0, SrcLine, '');
  lineStartTok := TokCount;
  lastLineFirstKind := tkEOF;
  AltStack[0] := 0;
  pyTokPending := False;

  while P <= Length(Source) do
  begin
    { A backslash-continued line is a CONTINUATION of the previous one, so it
      has no indentation of its own and ends no logical line — exactly the two
      things being inside parentheses already suppresses. Taken (and cleared)
      here so the flag set while tokenizing line N governs line N+1. }
    wasCont := contLine;
    contLine := False;
    { 1. Measure indentation width at the start of a physical line }
    IndentWidth := 0;
    AltWidth := 0;
    while (P <= Length(Source)) and ((Source[P] = ' ') or (Source[P] = #9)) do
    begin
      if Source[P] = ' ' then Inc(IndentWidth) else IndentWidth := (IndentWidth div 8 + 1) * 8;
      Inc(AltWidth);
      Inc(P);
    end;

    { 2. Check if the line is blank or comment-only }
    IsBlankOrComment := False;
    if P > Length(Source) then
      IsBlankOrComment := True
    else if (Source[P] = #10) or (Source[P] = #13) then
      IsBlankOrComment := True
    else if Source[P] = '#' then
      IsBlankOrComment := True;

    if not IsBlankOrComment then
    begin
      { If parenDepth = 0, process indentation changes }
      if (parenDepth = 0) and (not wasCont) then
      begin
        if (IndentWidth > IndentStack[IndentStackTop]) and (AltWidth <= AltStack[IndentStackTop]) or
           (IndentWidth = IndentStack[IndentStackTop]) and (AltWidth <> AltStack[IndentStackTop]) then
        begin
          CurTok.Line := SrcLine;
          Error('mixing tabs and spaces for indentation');
        end;
        if IndentWidth > IndentStack[IndentStackTop] then
        begin
          Inc(IndentStackTop);
          if IndentStackTop > 1024 then
          begin
            CurTok.Line := SrcLine;
            Error('indentation stack overflow');
          end;
          IndentStack[IndentStackTop] := IndentWidth;
          AltStack[IndentStackTop] := AltWidth;
          PyEmitToken(tkIndent, 0, SrcLine, '');
          blockIsClass[IndentStackTop] := lastLineFirstKind = tkClass;
        end
        else if IndentWidth < IndentStack[IndentStackTop] then
        begin
          while IndentWidth < IndentStack[IndentStackTop] do
          begin
            Dec(IndentStackTop);
            PyEmitToken(tkDedent, 0, SrcLine, '');
            PyDecFlush(IndentStackTop);
          end;
          if IndentWidth <> IndentStack[IndentStackTop] then
          begin
            CurTok.Line := SrcLine;
            Error('inconsistent dedent');
          end;
          if AltWidth <> AltStack[IndentStackTop] then
          begin
            CurTok.Line := SrcLine;
            Error('mixing tabs and spaces for indentation');
          end;
        end;
      end;
    end;

    if (parenDepth = 0) and (not wasCont) then lineStartTok := TokCount;
    { 3. Tokenize the physical line until we hit a newline or EOF }
    IsLogicalLine := False;
    if parenDepth = 0 then
    begin
      lineIsDefClass := False;
      lineSawColon := False;
    end;
    while (P <= Length(Source)) and (Source[P] <> #10) and (Source[P] <> #13) do
    begin
      if pyTokPending then
      begin
        if TokCount = pyTokBase + 1 then RecordTokSpan(pyTokBase, pyTokStart, P);
        pyTokPending := False;
      end;
      c := Source[P];

      { Skip non-newline whitespace }
      if (c = ' ') or (c = #9) then
      begin
        Inc(P);
        continue;
      end;

      { Skip comment to end of line }
      if c = '#' then
      begin
        while (P <= Length(Source)) and (Source[P] <> #10) and (Source[P] <> #13) do
          Inc(P);
        break;
      end;

      { An actual token is about to be read, making this a logical line }
      IsLogicalLine := True;
      pyTokStart := P;
      pyTokBase := TokCount;
      pyTokPending := True;

      { A RAW string prefix: r'...' / R"..." keeps every backslash literal, which
        is what regex patterns are written with (`re.match(r'^([A-G][b#]?)')`).
        Checked BEFORE the identifier branch, which would otherwise lex the
        prefix as a one-letter name followed by an ordinary string. }
      rawStr := False;
      bytesStr := False;
      if (c = #1) and (P + 2 <= Length(Source)) and
         ((Source[P + 1] = '"') or (Source[P + 1] = '''') or (Source[P + 1] = 'r')) then
      begin
        bytesStr := True;       { the pre-pass's BYTES-literal marker }
        Inc(P);
        c := Source[P];
      end;
      if ((c = 'r') or (c = 'R')) and (P + 1 <= Length(Source)) and
         ((Source[P + 1] = '"') or (Source[P + 1] = '''')) then
      begin
        rawStr := True;
        Inc(P);
        c := Source[P];
      end;

      { Identifiers and Keywords }
      if (not rawStr) and PyIsIdentStart(c) then
      begin
        s := '';
        while (P <= Length(Source)) and PyIsIdentCont(Source[P]) do
        begin
          AppendChar(s, Source[P]);
          Inc(P);
        end;
        k := PyKeyword(s);
        { There is DELIBERATELY no `Exception` -> `PyException` rename here any
          more. It existed while pylib's root had to carry a different name
          from sysutils', and it renamed the identifier on the way IN but never
          on the way out — so `repr(e)` and `type(e).__name__` printed
          `PyException('x')` where CPython says `Exception('x')`
          (bug-nilpy-exception-repr-and-type-name-say-pyexception). That
          asymmetry is the lesson: a rename at the token boundary is invisible
          to the user until something prints the name back.

          Both units now declare their OWN class named `Exception` under the
          shared `ExceptionBase` (compiler/builtin/exceptions.pas), so the
          spelling no longer needs to be unique — the LOOKUP does. pyparser
          resolves NilPy's `Exception` with FindUClassInUnit against pylib
          rather than by flat first match, which is precise where this was
          merely early. }
        { the FIRST token of the logical line decides whether an inline suite is
          possible at all — `x = {1: 2}` must not be mistaken for a header }
        if (parenDepth = 0) and (not lineSawColon) and
           ((k = tkFunction) or (k = tkClass) or
            (k = tkTry) or (k = tkExcept) or (k = tkFinally)) and
           ((TokCount = streamBase) or
            (Tokens[TokCount - 1].Kind in [tkNewline, tkIndent, tkDedent]) or
            (k = tkFunction) and (Tokens[TokCount - 1].Kind = tkIdent) and PyNcIs(TokCount - 1, 'async')) then
          lineIsDefClass := True;
        PyEmitToken(k, 0, SrcLine, s);
        continue;
      end;

      { Numbers (Integers or Floats). `.5` also enters here: NilPy accepts
        Python's two dot-edge float spellings, `.5` and `5.`, which the SHARED
        Pascal scanner cannot (it starts only on a digit and only makes a float
        when the dot is followed by one — both load-bearing there, since `5.`
        must not swallow the first dot of `5..10` nor the selector in
        `5.Field`). NilPy has neither subranges nor a numeric-literal selector,
        and it lexes here rather than in lexer.inc, so this costs Pascal
        nothing. bug-nilpy-bare-dot-float-literals-do-not-lex }
      if (c in ['0'..'9']) or
         ((c = '.') and (P < Length(Source)) and (Source[P+1] in ['0'..'9'])) then
      begin
        n := 0;
        floatStart := P;
        { Hex / octal / binary prefixes (0x / 0o / 0b), Python 3 style.
          Underscore digit separators are permitted and ignored. }
        if (c = '0') and (P < Length(Source)) and
           (Source[P+1] in ['x','X','o','O','b','B']) then
        begin
          case Source[P+1] of
            'x', 'X': numBase := 16;
            'o', 'O': numBase := 8;
            else numBase := 2;
          end;
          Inc(P, 2);
          hasDigit := False;
          decText := '';
          while P <= Length(Source) do
          begin
            c2 := Source[P];
            if c2 = '_' then begin Inc(P); continue; end;
            if c2 in ['0'..'9'] then digit := Ord(c2) - 48
            else if c2 in ['a'..'f'] then digit := Ord(c2) - 87
            else if c2 in ['A'..'F'] then digit := Ord(c2) - 55
            else break;
            if digit >= numBase then break;
            n := n * numBase + digit;
            PyDecMulAdd(decText, numBase, digit);
            hasDigit := True;
            Inc(P);
          end;
          if not hasDigit then
          begin
            CurTok.Line := SrcLine;
            Error('invalid numeric literal');
          end;
          { Wider than Int64: the wrapped n has no correct signed reading, so
            carry the exact decimal for the promotable-int lowering (same
            convention as the Pascal lexer's decimal path). }
          if DecDigitsExceed(decText, '9223372036854775807') then
            PyEmitToken(tkInteger, n, SrcLine, decText)
          else
            PyEmitToken(tkInteger, n, SrcLine, '');
          continue;
        end;
        decText := '';
        while (P <= Length(Source)) and (Source[P] in ['0'..'9','_']) do
        begin
          if Source[P] <> '_' then
          begin
            n := n * 10 + (Ord(Source[P]) - 48);
            AppendChar(decText, Source[P]);
          end;
          Inc(P);
        end;
        { detect float: '.' followed by digit, a TRAILING '.' (`5.`, `5.e3` —
          see PyTrailingDotFloat), or an e/E exponent }
        if ((P < Length(Source)) and (Source[P] = '.') and (Source[P+1] in ['0'..'9'])) or
           PyTrailingDotFloat(P) or
           ((P <= Length(Source)) and ((Source[P] = 'e') or (Source[P] = 'E'))) then
        begin
          if (P < Length(Source)) and (Source[P] = '.') and (Source[P+1] in ['0'..'9']) then
          begin
            Inc(P);
            while (P <= Length(Source)) and (Source[P] in ['0'..'9']) do Inc(P);
          end
          else if PyTrailingDotFloat(P) then
            Inc(P);   { `5.` / `5.e3`: take the dot; the exponent follows below }
          if (P <= Length(Source)) and ((Source[P] = 'e') or (Source[P] = 'E')) then
          begin
            Inc(P);
            if (P <= Length(Source)) and ((Source[P] = '+') or (Source[P] = '-')) then Inc(P);
            while (P <= Length(Source)) and (Source[P] in ['0'..'9']) do Inc(P);
          end;
          s := ''; fpos := floatStart;
          while fpos < P do
          begin
            if Source[fpos] <> '_' then AppendChar(s, Source[fpos]);
            Inc(fpos);
          end;
          if PyImaginarySuffix(P) then
            PyEmitImaginary(StrToDoubleBits(s), SrcLine, s)
          else
            PyEmitToken(tkFloat, StrToDoubleBits(s), SrcLine, s);
        end
        else if PyImaginarySuffix(P) then
          { `2j` — an INTEGER with the imaginary suffix. CPython has no integer
            complex, so the part is a float either way. }
          PyEmitImaginary(StrToDoubleBits(decText), SrcLine, decText)
        else if DecDigitsExceed(decText, '9223372036854775807') then
          { decimal wider than Int64: carry the exact digits (promo lowering) }
          PyEmitToken(tkInteger, n, SrcLine, decText)
        else
        begin
          PyEmitToken(tkInteger, n, SrcLine, '');
        end;
        continue;
      end;

      { String Literals — single- and triple-quoted. Newlines inside a body
        (triple-quoted, or a stray one) must bump SrcLine or every later
        error/line number drifts. Token carries the START line. }
      if (c = '"') or (c = '''') then
      begin
        quoteChar := c;
        startLine := SrcLine;
        isTriple := (P + 2 <= Length(Source)) and
                    (Source[P+1] = quoteChar) and (Source[P+2] = quoteChar);
        if isTriple then Inc(P, 3) else Inc(P);
        s := '';
        while P <= Length(Source) do
        begin
          if Source[P] = quoteChar then
          begin
            if not isTriple then begin Inc(P); break; end;
            if (P + 2 <= Length(Source)) and
               (Source[P+1] = quoteChar) and (Source[P+2] = quoteChar) then
            begin
              Inc(P, 3);
              break;
            end;
            AppendChar(s, Source[P]);
            Inc(P);
          end
          else if (Source[P] = '\') and rawStr then
          begin
            { raw: the backslash is DATA, and it still stops the next character
              from closing the string — Python's own rule for r'a\'b' }
            AppendChar(s, Source[P]);
            Inc(P);
            if P <= Length(Source) then
            begin
              AppendChar(s, Source[P]);
              Inc(P);
            end;
          end
          else if Source[P] = '\' then
          begin
            Inc(P);
            if P <= Length(Source) then
            begin
              case Source[P] of
                'n': AppendChar(s, #10);
                't': AppendChar(s, #9);
                'r': AppendChar(s, #13);
                'a': AppendChar(s, #7);
                'b': AppendChar(s, #8);
                'f': AppendChar(s, #12);
                'v': AppendChar(s, #11);
                '\': AppendChar(s, '\');
                '''': AppendChar(s, '''');
                '"': AppendChar(s, '"');
                { A backslash immediately before a NEWLINE is a line
                  continuation: CPython consumes both and emits nothing. With no
                  arm here it fell to the lax `else` below and emitted a literal
                  backslash AND the newline, so a wrapped literal silently
                  gained two characters -- webencodings/mklabels.py generated a
                  file with a stray leading backslash line
                  (bug-n-backslash-newline-in-a-string-literal-is-not-a-line-continuation).

                  SrcLine still has to move: this arm consumes the newline
                  instead of the ordinary body arm below, and this scanner's
                  header comment is explicit that a swallowed newline drifts
                  every later line number. CRLF is ONE line ending, so eat the
                  #10 of a #13#10 pair before the shared Inc(P) past it.

                  RAW literals are deliberately NOT affected: Python keeps
                  backslash-newline verbatim in an r-string, which the rawStr
                  arm above already does. }
                #10: Inc(SrcLine);
                #13:
                  begin
                    if (P + 1 <= Length(Source)) and (Source[P+1] = #10) then
                      Inc(P);
                    Inc(SrcLine);
                  end;
                'x':
                  begin
                    { \xHH -- two hex digits (bug-nilpy-bytes-literal-escapes-
                      not-decoded): a byte in bytes, a code point in str. A
                      malformed \x stays literal text, the lax-dialect fallback
                      below. }
                    if PyHexRun(Source, P + 1, 2, cpv) then
                    begin
                      PyAppendCodePoint(s, cpv, bytesStr);
                      Inc(P, 2);
                    end
                    else begin AppendChar(s, '\'); AppendChar(s, 'x'); end;
                  end;
                'u', 'U':
                  begin
                    { \uXXXX and \UXXXXXXXX: a code point, str only. In bytes
                      they are not escapes and CPython keeps them as text, as
                      does a malformed or out-of-range one here. }
                    if Source[P] = 'u' then digit := 4 else digit := 8;
                    if (not bytesStr) and PyHexRun(Source, P + 1, digit, cpv) and
                       (cpv <= $10FFFF) then
                    begin
                      PyAppendCodePoint(s, cpv, False);
                      Inc(P, digit);
                    end
                    else begin AppendChar(s, '\'); AppendChar(s, Source[P]); end;
                  end;
                'N':
                  begin
                    { \N plus a braced NAME: lib/rtl/unicodenames.txt has the
                      names in common use. Another one is refused LOUDLY: it
                      used to stay literal text, a silently wrong string. Bytes
                      keep it as text, as CPython does. }
                    if (not bytesStr) and (P + 1 <= Length(Source)) and
                       (Source[P + 1] = '{') then
                    begin
                      digit := P + 2;
                      while (digit <= Length(Source)) and not (Source[digit] in ['}', #10, '"', '''']) do Inc(digit);
                      cpv := PyCharByName(Copy(Source, P + 2, digit - P - 2));
                      if (digit > Length(Source)) or (Source[digit] <> '}') or (cpv < 0) then
                        ErrorAt(SrcLine, 'Nil Python: \N{' + Copy(Source, P + 2, digit - P - 2) +
                                '}: no character of this name in lib/rtl/unicodenames.txt'
                                + ' -- write the character, or \u / \U with its code point');
                      PyAppendCodePoint(s, cpv, False);
                      P := digit;
                    end
                    else begin AppendChar(s, '\'); AppendChar(s, 'N'); end;
                  end;
                '0'..'7':
                  begin
                    { \ooo -- one to three octal digits (\0 = NUL): a byte in
                      bytes, a code point in str, like \x. }
                    digit := Ord(Source[P]) - Ord('0');
                    if (P + 1 <= Length(Source)) and (Source[P+1] in ['0'..'7']) then
                    begin
                      digit := digit * 8 + Ord(Source[P+1]) - Ord('0');
                      Inc(P);
                      if (P + 1 <= Length(Source)) and (Source[P+1] in ['0'..'7']) and
                         (digit * 8 + Ord(Source[P+1]) - Ord('0') <= 255) then
                      begin
                        digit := digit * 8 + Ord(Source[P+1]) - Ord('0');
                        Inc(P);
                      end;
                    end;
                    PyAppendCodePoint(s, digit, bytesStr);
                  end;
                else begin AppendChar(s, '\'); AppendChar(s, Source[P]); end;
              end;
              Inc(P);
            end;
          end
          else
          begin
            if Source[P] = #10 then Inc(SrcLine);
            AppendChar(s, Source[P]);
            Inc(P);
          end;
        end;
        PyEmitToken(tkString, 0, startLine, s);
        continue;
      end;

      { Operators and Punctuation }
      Inc(P);
      case c of
        '+': begin
          if (P <= Length(Source)) and (Source[P] = '=') then
          begin Inc(P); PyEmitToken(tkPlusEq, 0, SrcLine, ''); end
          else PyEmitToken(tkPlus, 0, SrcLine, '');
        end;
        '-': begin
          if (P <= Length(Source)) and (Source[P] = '=') then
          begin Inc(P); PyEmitToken(tkMinusEq, 0, SrcLine, ''); end
          else PyEmitToken(tkMinus, 0, SrcLine, '');
        end;
        '*': begin
          { `**=` must be ONE token — `**` itself is two tkStar the parser pairs
            up, but the augmented form would otherwise read as `*` then `*=`.
            Checked before the plain `*=` so the longer spelling wins. }
          if (P + 1 <= Length(Source)) and (Source[P] = '*') and
             (Source[P + 1] = '=') then
          begin Inc(P); Inc(P); PyEmitToken(tkPowEq, 0, SrcLine, ''); end
          else if (P <= Length(Source)) and (Source[P] = '=') then
          begin Inc(P); PyEmitToken(tkStarEq, 0, SrcLine, ''); end
          else PyEmitToken(tkStar, 0, SrcLine, '');
        end;
        '/': begin
          if (P <= Length(Source)) and (Source[P] = '/') then
          begin
            Inc(P);
            if (P <= Length(Source)) and (Source[P] = '=') then
            begin Inc(P); PyEmitToken(tkSlashEq, 0, SrcLine, ''); end
            else PyEmitToken(tkDiv, 0, SrcLine, '');
          end
          else if (P <= Length(Source)) and (Source[P] = '=') then
          begin Inc(P); PyEmitToken(tkTrueDivEq, 0, SrcLine, ''); end
          else
            PyEmitToken(tkSlash, 0, SrcLine, '');
          end;
        '%': begin
          if (P <= Length(Source)) and (Source[P] = '=') then
          begin Inc(P); PyEmitToken(tkModEq, 0, SrcLine, ''); end
          else PyEmitToken(tkMod, 0, SrcLine, '');
        end;
        '&': begin
          if (P <= Length(Source)) and (Source[P] = '=') then
          begin Inc(P); PyEmitToken(tkAmpEq, 0, SrcLine, ''); end
          else PyEmitToken(tkAmp, 0, SrcLine, '');
        end;
        '|': begin
          if (P <= Length(Source)) and (Source[P] = '=') then
          begin Inc(P); PyEmitToken(tkPipeEq, 0, SrcLine, ''); end
          else PyEmitToken(tkPipe, 0, SrcLine, '');
        end;
        '^': begin
          if (P <= Length(Source)) and (Source[P] = '=') then
          begin Inc(P); PyEmitToken(tkXorEq, 0, SrcLine, ''); end
          else PyEmitToken(tkXor, 0, SrcLine, '');
        end;
        { `~` reuses tkLogNot as a shape token (C's `!`); NilPy-side meaning
          is bitwise not. tkNot stays the `not` keyword. }
        '~': PyEmitToken(tkLogNot, 0, SrcLine, '');
        '(': begin PyEmitToken(tkLParen, 0, SrcLine, ''); Inc(parenDepth); end;
        ')': begin
          PyEmitToken(tkRParen, 0, SrcLine, '');
          Dec(parenDepth);
          if parenDepth < 0 then
          begin
            CurTok.Line := SrcLine;
            Error('unmatched closing parenthesis');
          end;
        end;
        '[': begin PyEmitToken(tkLBrack, 0, SrcLine, ''); Inc(parenDepth); end;
        ']': begin
          PyEmitToken(tkRBrack, 0, SrcLine, '');
          Dec(parenDepth);
          if parenDepth < 0 then
          begin
            CurTok.Line := SrcLine;
            Error('unmatched closing bracket');
          end;
        end;
        { set/dict literal braces: distinct kinds (tkBegin/tkEnd reused as
          shape tokens) so the parser can desugar them; still counted for
          implicit line continuation }
        '{': begin PyEmitToken(tkBegin, 0, SrcLine, ''); Inc(parenDepth); end;
        '}': begin
          PyEmitToken(tkEnd, 0, SrcLine, '');
          Dec(parenDepth);
          if parenDepth < 0 then
          begin
            CurTok.Line := SrcLine;
            Error('unmatched closing brace');
          end;
        end;
        { `@` is BOTH the decorator prefix and the infix matrix-multiply
          operator; they are told apart by position (statement start), not by
          the token. `@=` must be one token though — see tkAtEq. }
        '@': begin
          if (P <= Length(Source)) and (Source[P] = '=') then
          begin Inc(P); PyEmitToken(tkAtEq, 0, SrcLine, ''); end
          else PyEmitToken(tkAt, 0, SrcLine, '');
        end;
        ':':
        begin
          walrus := (P <= Length(Source)) and (Source[P] = '=');
          if (parenDepth = 0) and (not lineSawColon) then
            if walrus then
            begin
              { `while c := f():` -- a bare walrus is the whole condition; as
                `while (c := f()):` the header has one colon of its own }
              if (not headWalrus) and (TokCount > 0) and (Tokens[TokCount - 1].Kind = tkIdent) then
              begin
                PyEmitToken(tkLParen, 0, SrcLine, '');
                swapTok := Tokens[TokCount - 1];
                Tokens[TokCount - 1] := Tokens[TokCount - 2];
                Tokens[TokCount - 2] := swapTok;
                headWalrus := True;
              end;
            end
            else if headWalrus then
            begin
              PyEmitToken(tkRParen, 0, SrcLine, '');
              headWalrus := False;
            end;
          PyEmitToken(tkColon, 0, SrcLine, '');
          { a header colon with anything but a comment or the line end after it
            opens an inline suite }
          if lineIsDefClass and (not walrus) and (parenDepth = 0) and (not lineSawColon) then
          begin
            lineSawColon := True;
            peekP := P;
            while (peekP <= Length(Source)) and
                  ((Source[peekP] = ' ') or (Source[peekP] = #9)) do Inc(peekP);
            if (peekP <= Length(Source)) and (Source[peekP] <> #10) and
               (Source[peekP] <> #13) and (Source[peekP] <> '#') then
            begin
              PyEmitToken(tkNewline, 0, SrcLine, '');
              PyEmitToken(tkIndent, 0, SrcLine, '');
              inlineSuite := True;
            end;
          end;
        end;
        ',': PyEmitToken(tkComma, 0, SrcLine, '');
        '.': PyEmitToken(tkDot, 0, SrcLine, '');
        ';': PyEmitToken(tkSemicolon, 0, SrcLine, '');
        '=': begin
          if (P <= Length(Source)) and (Source[P] = '=') then
          begin
            Inc(P);
            PyEmitToken(tkEq, 0, SrcLine, '');
          end
          else
            PyEmitToken(tkAssign, 0, SrcLine, '');
        end;
        '!': begin
          if (P <= Length(Source)) and (Source[P] = '=') then
          begin
            Inc(P);
            PyEmitToken(tkNeq, 0, SrcLine, '');
          end
          else
          begin
            CurTok.Line := SrcLine;
            Error('unexpected character !');
          end;
        end;
        '<': begin
          if (P <= Length(Source)) and (Source[P] = '=') then
          begin
            Inc(P);
            PyEmitToken(tkLe, 0, SrcLine, '');
          end
          else if (P <= Length(Source)) and (Source[P] = '<') then
          begin
            Inc(P);
            if (P <= Length(Source)) and (Source[P] = '=') then
            begin Inc(P); PyEmitToken(tkShlEq, 0, SrcLine, ''); end
            else PyEmitToken(tkShl, 0, SrcLine, '');
          end
          else
            PyEmitToken(tkLt, 0, SrcLine, '');
        end;
        '>': begin
          if (P <= Length(Source)) and (Source[P] = '=') then
          begin
            Inc(P);
            PyEmitToken(tkGe, 0, SrcLine, '');
          end
          else if (P <= Length(Source)) and (Source[P] = '>') then
          begin
            Inc(P);
            if (P <= Length(Source)) and (Source[P] = '=') then
            begin Inc(P); PyEmitToken(tkShrEq, 0, SrcLine, ''); end
            else PyEmitToken(tkShr, 0, SrcLine, '');
          end
          else
            PyEmitToken(tkGt, 0, SrcLine, '');
        end;
        '\':
        begin
          { LINE CONTINUATION. A backslash may only be the last thing on the
            line; anything else after it (bar trailing blanks and the CR of a
            CRLF) is a syntax error in Python too, and saying so beats lexing
            the rest of the line as if the backslash were not there.

            The continuation is then handled exactly as an open parenthesis is:
            no tkNewline here, and no indentation processing on the next
            physical line. Both suppressions already exist for parenDepth; this
            reuses them rather than adding a second notion of "still the same
            logical line".

            6 of html5lib's 33 files use this, all in the same shape — a long
            `if a and \` condition split across lines
            (feature-nilpy-thirdparty-libraries-as-targets). }
          while (P <= Length(Source)) and
                ((Source[P] = ' ') or (Source[P] = #9) or (Source[P] = #13)) do
            Inc(P);
          if (P <= Length(Source)) and (Source[P] <> #10) then
          begin
            CurTok.Line := SrcLine;
            Error('a backslash must be the last character on its line');
          end;
          contLine := True;
        end;
        else
        begin
          CurTok.Line := SrcLine;
          Error('unexpected character: ' + c);
        end;
      end;
    end;
    if pyTokPending then
    begin
      if TokCount = pyTokBase + 1 then RecordTokSpan(pyTokBase, pyTokStart, P);
      pyTokPending := False;
    end;

    { 4. End of physical line: emit tkNewline if logical line and paren depth is 0 }
    if IsLogicalLine and (parenDepth = 0) and (not contLine) then
    begin
      { `x = 1;` at the end of a line says no more than `x = 1` }
      if (TokCount > lineStartTok + 1) and (Tokens[TokCount - 1].Kind = tkSemicolon) then Dec(TokCount);
      { a USER decorator line is held back rather than emitted, and the def it
        decorates is bound by name -- PyDecBindDef }
      decKind := 0;
      if (TokCount > lineStartTok) and (Tokens[lineStartTok].Kind = tkAt) then
      begin
        decKind := PyLexDecoratorKind(lineStartTok, TokCount);
        if (decKind = 1) and blockIsClass[IndentStackTop] then decKind := 0;
        if (decKind <> 0) and not PyLexNextCodeIsDef(P) then decKind := 0;
      end;
      if decKind <> 0 then
      begin
        if decKind = 1 then PyDecHold(lineStartTok, TokCount);
        TokCount := lineStartTok;
      end
      else
      begin
        if (PyDecPendCount > 0) and (TokCount > lineStartTok + 1) and
           (Tokens[lineStartTok].Kind = tkFunction) and
           (Tokens[lineStartTok + 1].Kind = tkIdent) then
          PyDecBindDef(lineStartTok + 1, IndentStackTop)
        else if (PyDecPendCount > 0) and (TokCount > lineStartTok + 2) and
                (Tokens[lineStartTok].Kind = tkIdent) and (Tokens[lineStartTok + 1].Kind = tkFunction) and
                (Tokens[lineStartTok + 2].Kind = tkIdent) then
          PyDecBindDef(lineStartTok + 2, IndentStackTop);      { `async def` }
        if TokCount > lineStartTok then lastLineFirstKind := Tokens[lineStartTok].Kind;
        PyEmitToken(tkNewline, 0, SrcLine, '');
      end;
    end;
    { close a synthesised inline suite: the multi-line form's DEDENT comes from
      the NEXT line's indent measurement, so it sits after that newline too }
    if inlineSuite and (parenDepth = 0) and not contLine then
    begin
      PyEmitToken(tkDedent, 0, SrcLine, '');
      inlineSuite := False;
      PyDecFlush(IndentStackTop);
    end;

    { Consume physical newline }
    if P <= Length(Source) then
    begin
      if Source[P] = #13 then
      begin
        Inc(P);
        if (P <= Length(Source)) and (Source[P] = #10) then Inc(P);
        Inc(SrcLine);
      end
      else if Source[P] = #10 then
      begin
        Inc(P);
        Inc(SrcLine);
      end;
    end;
  end;

  { EOF Validation }
  if parenDepth > 0 then
  begin
    CurTok.Line := SrcLine;
    Error('unmatched opening parenthesis/bracket/brace at end of file');
  end;

  { 5. EOF: emit tkDedent down to baseline, and then emit tkEOF }
  while IndentStackTop > 0 do
  begin
    Dec(IndentStackTop);
    PyEmitToken(tkDedent, 0, SrcLine, '');
    PyDecFlush(IndentStackTop);
  end;

  PyEmitToken(tkEOF, 0, SrcLine, '');
  PyNoteStreamsMove(streamBase);
  PySlashMarkers(streamBase);
  savedTbLo := PyTbLo;         { a snippet of a pass comes past here, too }
  PyTbLo := streamBase;
  PySubLower(streamBase);
  PyTbLo := savedTbLo;
  PyMatchStatements(streamBase);
  PyNestedClassHoist(streamBase);
  PyTypingLinesUp(streamBase);
  PyClassRebind(streamBase);
  PyParamOverClass(streamBase);
  PyClassBodySemicolons(streamBase, TokCount);
  PyClassReceiverSelf(streamBase, TokCount);
  PyCondDefRebind(streamBase, TokCount);
  PyForTargets(streamBase);
  PyShimValues(streamBase);
  PyDcFuncNames(streamBase);
end;

{ Lex a `.py` MODULE into the token stream, after whatever is already there,
  and return the index of its first token. The importer parses from there and
  restores its own position afterwards — the same shape LexAppend gives a
  Pascal unit and CLexAppend a C one (feature-nilpy-py-module-loader). }
function PyLexAppend(const src, path: AnsiString): Integer;
var savedSource: AnsiString; savedLine: Integer;
begin
  savedSource := Source;
  savedLine := SrcLine;
  Source := src;
  PyExpandFStrings;            { operates on Source, like the main program's }
  Result := TokCount;
  { See the CLexAppend twin: end any open Pascal source range so a NilPy token
    is never attributed to a Pascal unit's file by Error's `in:` line.

    IT USED TO PASS '' HERE, WHICH ENDED THE RANGE AND STARTED NO CORRECT ONE,
    so an error inside an imported module printed a line number and NO `in:`
    line -- and the reader has exactly one filename in hand, the one they
    invoked, so the coordinate was not merely unattributed but actively
    WRONG. Measured on lekkerzeilen: `platform/__init__.py` reported a wall at
    line 181 of a 150-line file, and the only thing that contradicted the wrong
    reading was 181 > 150. Had the imported module been the shorter one,
    nothing in the output would have.
    The same omission is what made two unrelated modules "fail at the identical
    line 31" read as one shared dependency (CLAUDE.md, 2026-09-10) -- one
    mechanism, a false LOCATION in one file and a false SHARED CAUSE across two.
    Passing the real path ends the Pascal range exactly as '' did AND attributes
    the tokens, so it is strictly the stronger form of the same guard.
    The slug this comment carried until 2026-09-11 named no ticket and never
    did. It is not repeated here on purpose: a dead citation left in prose is
    still a dead citation to any checker scanning for them, so a CORRECT repair
    would otherwise grow that population by one every time. The real ticket is
    bug-n-an-error-inside-an-imported-module-is-reported-with-that-modules-line-number-and-no-file-name,
    which sat OPEN in backlog-nilpy while this fix was already landed, and was
    re-measured as reproducing by a seat holding a pre-pull binary. A citation
    that resolves to nothing cannot be checked off, so the ticket it fixes stays
    open and gets worked twice. }
  PasMarkTokFile(TokCount, path);
  PyLexAppending := True;
  PyLexAll(False);
  PyLexAppending := False;
  Source := savedSource;
  SrcLine := savedLine;
end;
