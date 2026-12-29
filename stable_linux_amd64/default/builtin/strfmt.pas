{ SPDX-License-Identifier: Zlib }
unit strfmt;

{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ The NON-FLOAT Str formatters, in one place, so the bare ESP profile can have
  them without the rest of `builtin`.

  WHY THIS UNIT EXISTS. `Str(n, s)` is a language statement, not a library call
  -- the parser rewrites it to `s := StrInt(n, w)` and resolves the formatter by
  FindProc. The bare ESP profile links no `builtin`, so every arm failed and
  `Str` was refused for EVERY type on all four ESP targets, integers included.
  That made the profile's only debugging instrument unable to report a value:
  `Assert(n > 99, 'count too low')` compiles and prints, while the same
  assertion carrying the value that failed does not.
  feature-a-non-float-str-on-the-bare-esp-profile

  WHY A UNIT AND NOT AN INCLUDE, which is what the ticket prescribed. An include
  pulled by both `builtin` and a bare-only unit would keep two unit identities
  over one body; a shared unit is one home with no second path, and it needs
  neither a first-of-its-kind `{$i}` under compiler/builtin/ nor a change to the
  Makefile's COMPILER_INC glob -- which matches `builtin/*.pas` and would NOT
  have made a new `.inc` there a build dependency. That last part is the reason
  and not a preference: an include that is not a dependency is a silent
  stale-build source.

  WHY THE FLOAT ARM IS NOT HERE. `StrFloat` needs `PxxSciDigits17` and therefore
  softfloat, which the bare path deliberately skips so a float-free MCU program
  does not pay ~54-64 KB of flash. It stays in `builtin`. Measured marginal
  `code=` on esp32c3 over an AnsiString baseline: integer +23,724 B, float
  +89,116 B.

  EVERY CONSTRUCT BELOW WAS MEASURED ON BOTH CHIPS BEFORE THE SPLIT, not
  inferred from reading the closures. `builtin`'s own pull site says the unit
  uses "frozen-string concat, which the ESP backends cannot lower"; the literal-
  plus-managed concats these five bodies actually perform (`' ' + r`,
  `'-' + digits`, `Chr(...) + digits`), the indexed store `r[1] := c` and the
  QWord digit loop all compile AND boot under Espressif qemu on esp32c3 and
  esp32s3. Whatever that comment is true of, it is not true of these five. }

interface

function StrInt(v: Int64; width: Integer): AnsiString;
function StrQWord(v: QWord; width: Integer): AnsiString;
{ One Char as a string, right-justified to `width`. The Text-file write
  lowering needs it: a Char must NOT go through StrInt (that prints the
  ORDINAL — 120 for 'x'), which is why the ordinal arm there excludes
  tyChar. bug-p-writeln-text-rejects-char }
function StrChar(c: Char; width: Integer): AnsiString;
{ A STRING right-justified to `width`, and a Boolean as FPC's TRUE/FALSE right-
  justified the same way. The two formatters the write lowering was missing:
  writing either with a field width to a TEXT FILE silently DROPPED the width
  (TextStrArg handed the string straight through), and with a VARIABLE width to
  stdout it was refused outright — while the literal-width stdout path, which
  formats inline in codegen, had always handled both.
  bug-a-a-variable-field-width-is-refused-for-strings-and-needs-an-rtl-unit }
function StrStrW(const s: AnsiString; width: Integer): AnsiString;
function StrBool(b: Boolean; width: Integer): AnsiString;
{ An enum value as its member NAME, as console write prints it (IRLowerEnumWrite):
  LEFT-aligned in `width`, which is fpc's rule for an enum and the opposite of a
  string's, and the ordinal right-aligned when no member has that value. `table`
  is `ord:name;` per member, built by the parser from the enum's declaration.
  Str, Write to a Text file and WriteStr all printed the ordinal.
  feature-b-writestr-and-readstr-are-missing-from-system }
function StrEnum(v: Int64; width: Integer; const table: AnsiString): AnsiString;
{ The opposite: the ordinal of the member NAMED `s`, in either case and after
  leading spaces. Val's code on a miss is fpc's: one past the longest prefix
  some member shares with it, and v is then 0. }
procedure ValEnum(const s, table: AnsiString; var v: Int64; var code: Integer);
{ Read(e): the first word of `s`; runtime error 106 when it names no member }
function ReadEnumName(const s, table: AnsiString): Int64;

implementation

procedure ValEnum(const s, table: AnsiString; var v: Int64; var code: Integer);
var i, n, b, k, best, sl: Integer; o: Int64; neg: Boolean; c, d: Char;
begin
  v := 0;
  sl := Length(s);
  b := 1;
  while (b <= sl) and ((s[b] = ' ') or (s[b] = #9)) do Inc(b);
  best := b;
  i := 1;
  n := Length(table);
  while i <= n do
  begin
    neg := False;
    if table[i] = '-' then begin neg := True; Inc(i); end;
    o := 0;
    while (i <= n) and (table[i] <> ':') do
    begin
      o := o * 10 + (Ord(table[i]) - Ord('0'));
      Inc(i);
    end;
    Inc(i);
    k := b;
    while (k <= sl) and (i <= n) and (table[i] <> ';') do
    begin
      c := s[k];
      d := table[i];
      if (c >= 'a') and (c <= 'z') then c := Chr(Ord(c) - 32);
      if (d >= 'a') and (d <= 'z') then d := Chr(Ord(d) - 32);
      if c <> d then Break;
      Inc(k);
      Inc(i);
    end;
    if (k > sl) and (k > b) and (i <= n) and (table[i] = ';') then
    begin
      if neg then o := -o;
      v := o;
      code := 0;
      Exit;
    end;
    if k > best then best := k;
    while (i <= n) and (table[i] <> ';') do Inc(i);
    Inc(i);
  end;
  code := best;
end;

function ReadEnumName(const s, table: AnsiString): Int64;
var i, code: Integer; v: Int64; w: AnsiString;
begin
  i := 1;
  while (i <= Length(s)) and (s[i] <= ' ') do Inc(i);
  w := '';
  while (i <= Length(s)) and (s[i] > ' ') do
  begin
    w := w + s[i];
    Inc(i);
  end;
  ValEnum(w, table, v, code);
  if code <> 0 then
  begin
    writeln('Runtime error 106');
    Halt(106);
  end;
  ReadEnumName := v;
end;

function StrEnum(v: Int64; width: Integer; const table: AnsiString): AnsiString;
var i, n, st, j: Integer; o: Int64; neg: Boolean; r: AnsiString;
begin
  i := 1;
  n := Length(table);
  while i <= n do
  begin
    neg := False;
    if table[i] = '-' then begin neg := True; Inc(i); end;
    o := 0;
    while (i <= n) and (table[i] <> ':') do
    begin
      o := o * 10 + (Ord(table[i]) - Ord('0'));
      Inc(i);
    end;
    if neg then o := -o;
    Inc(i);
    st := i;
    while (i <= n) and (table[i] <> ';') do Inc(i);
    if o = v then
    begin
      { by concatenation: the bare ESP profile this unit serves has no
        string Copy }
      r := '';
      for j := st to i - 1 do r := r + table[j];
      while Length(r) < width do r := r + ' ';
      StrEnum := r;
      Exit;
    end;
    Inc(i);
  end;
  StrEnum := StrInt(v, width);
end;

function StrChar(c: Char; width: Integer): AnsiString;
{ One Char as a string, space-padded on the LEFT to `width` (width <= 1 = no
  padding), matching what StrInt/StrFloat do with their width argument.
  bug-p-writeln-text-rejects-char }
var r: AnsiString;
begin
  r := ' ';
  r[1] := c;
  while Length(r) < width do r := ' ' + r;
  StrChar := r;
end;

function StrStrW(const s: AnsiString; width: Integer): AnsiString;
{ see the interface comment. FPC pads on the LEFT and never truncates: a value
  wider than the field is written in full. }
var r: AnsiString;
begin
  r := s;
  while Length(r) < width do r := ' ' + r;
  StrStrW := r;
end;

function StrBool(b: Boolean; width: Integer): AnsiString;
begin
  if b then StrBool := StrStrW('TRUE', width)
  else StrBool := StrStrW('FALSE', width);
end;

function StrUDigits(n: QWord; neg: Boolean; width: Integer): AnsiString;
{ The magnitude n in decimal, '-' first when neg, right-justified to `width`.
  Digits go right to left into a stack buffer and the string is allocated
  ONCE. StrInt and StrQWord used to prepend a one-char string per digit -- a
  fresh allocation and a copy each time, ~250 us for ten digits on an
  ESP32-C3 -- and were two full copies of that loop. Once the value fits 32
  bits the loop runs in LongWord, which a 32-bit target divides in one
  instruction instead of two 64-bit divide calls per digit. }
var buf: array[0..23] of Char; p, len, pad: Integer; n32: LongWord; q: PChar;
begin
  p := 24;
  while n > $FFFFFFFF do
  begin
    Dec(p); buf[p] := Chr(Ord('0') + Integer(n mod 10));
    n := n div 10;
  end;
  n32 := LongWord(n);
  repeat
    Dec(p); buf[p] := Chr(Ord('0') + Integer(n32 mod 10));
    n32 := n32 div 10;
  until n32 = 0;
  if neg then
  begin
    Dec(p); buf[p] := '-';
  end;
  len := 24 - p;
  pad := 0;
  if width > len then pad := width - len;
  SetLength(Result, pad + len);
  q := PChar(Pointer(Result));
  while pad > 0 do
  begin
    q^ := ' '; Inc(q); Dec(pad);
  end;
  while p < 24 do
  begin
    q^ := buf[p]; Inc(q); Inc(p);
  end;
end;

function StrInt(v: Int64; width: Integer): AnsiString;
{ Low(Int64) has no positive counterpart, but its magnitude is a QWord:
  0 - QWord(v) wraps to exactly 2^63. }
begin
  if v < 0 then
    Result := StrUDigits(QWord(0) - QWord(v), True, width)
  else
    Result := StrUDigits(QWord(v), False, width);
end;

function StrQWord(v: QWord; width: Integer): AnsiString;
{ StrInt's UNSIGNED sibling: a QWord >= 2^63 must not print with a minus sign
  (write(Text, q) routes here; the console writeln path has its own unsigned
  emitter). }
begin
  Result := StrUDigits(v, False, width);
end;

end.
