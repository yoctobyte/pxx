unit builtinwide;
{ UTF-16 runtime: wide allocation, concatenation and both UTF-8 transcoders.

  WHY IT IS ITS OWN UNIT. These four functions lived in builtinheap, which has
  no dead-code elimination -- it arrives whole or not at all
  (bug-a-a-pascal-hello-world-is-63kb-after-emission-size-dce). So 278 lines of
  correct runtime became 13,232 bytes of every bare xtensa image and 15,724 of
  every bare riscv32 one, in programs that could not reach them: a third of the
  flash budget on the target family whose entire campaign is size. A bare-ESP
  {$ifndef} bought that back for ESP and left x86_64 paying 4 KB.

  A UNIT IS THE GRANULARITY THE COMPILER HAS, so make the unit match the
  feature. Pulled on demand by pasparser_prog.inc the way `math` is -- 35 KB of
  numerics that a program without `sqrt` never links -- rather than by an
  {$ifndef} per target, which cannot express "this program does not use
  UTF-16".

  THE SHAPE IS wasibackend.pas's, deliberately: a compiler builtin that `uses
  builtinheap` from its implementation and is pulled behind a needs* predicate.
  That unit is the proof a builtin can depend on another builtin; this one is
  the second instance.

  The block layout is builtinheap's and unchanged -- [kind][rc][len][data], len
  in BYTES for both widths -- which is why every existing retain/release/free
  path works on a wide string with no second arm. Only Length() halves it, and
  that is a frontend lowering off the string's ELEMENT type, not a runtime tag
  lookup. feature-unicodestring-model }

interface

function PXXWideAlloc(units: NativeInt): Pointer;
function PXXWideConcat(bytesA: NativeInt; srcA: Pointer; srcB: Pointer; bytesB: NativeInt): Pointer;
function PXXWideFromUtf8(src: Pointer; byteLen: NativeInt): Pointer;
function PXXUtf8FromWide(src: Pointer; byteLen: NativeInt): Pointer;

{ ---- HANDLE-taking wrappers: the three the COMPILER calls ----

  The four above take (src, byteLen) because that is what a transcoder wants.
  The frontend has neither: at IR-lowering time a managed string is ONE value,
  a handle, and the length is a load from handle-8 that the lowering would have
  to synthesise -- per operand, per site, in IR, for something the runtime can
  read in one instruction.

  So the compiler calls these instead. They exist to keep the width lowering in
  ir.inc a plain one-argument call that every backend already emits, which is
  the whole reason 7c costs no per-backend code: the seven backends lower
  IR_CALL and have never heard of UTF-16.

  nil in, nil out, in both directions -- an empty managed string IS the nil
  handle, and a transcode of nothing is nothing. Do NOT read the header of a
  nil handle to discover that; there isn't one. }
function PXXWideFromStr(h: Pointer): Pointer;
function PXXStrFromWide(h: Pointer): Pointer;
function PXXWideCat(a: Pointer; b: Pointer): Pointer;

{ A RAW `PWideChar` -> a managed wide string. The wide half of PCharToString,
  and it is a separate function from every transcoder above because its input
  has NO LENGTH: a raw pointer carries only a terminator, so the scan is the
  work and the copy is the easy part.

  IT SCANS FOR A ZERO UTF-16 UNIT, NOT A ZERO BYTE, AND THAT IS THE WHOLE
  POINT. UTF-16 'abcd' is `61 00 62 00 63 00 64 00`, so a narrow strlen stops
  at index 1 and answers 1 -- a plausible number where the defect this replaces
  answered an obviously-wild one. Routing a wide pointer into PCharToString
  compiles, is one character of diff, and makes the bug invisible instead of
  fixing it. bug-p-length-of-any-pwidechar-reads-a-managed-length-header }
function PXXWideFromPWChar(p: Pointer): UnicodeString;
{ The same without PXX_WIDE_PAYLOAD, where a UnicodeString holds one byte per
  unit. bug-p-a-pwidechar-reads-back-at-twice-its-length }
function PXXNarrowFromPWChar(p: Pointer): UnicodeString;

{ ---- UTF-8 <-> UTF-16 over raw buffers: FPC declares these in `system` ----
  So FPC source calls them with no `uses` line (FPC widestr.pas:229), and the
  pull predicate in pasparser_prog.inc brings this unit in on their names.
  The rules are fpc 3.2.2's, measured against it, and Utf8ToUnicode's are NOT
  trunk's -- see its body. Each returns the count of units/bytes PLUS ONE for a
  terminator; a nil Dest counts without writing.
  feature-b-utf8tounicode-and-unicodetoutf8-in-the-system-surface }
function Utf8ToUnicode(Dest: PUnicodeChar; MaxDestChars: SizeUInt; Source: PAnsiChar;
  SourceBytes: SizeUInt): SizeUInt; overload;
function Utf8ToUnicode(Dest: PUnicodeChar; Source: PAnsiChar; MaxChars: SizeInt): SizeInt; overload;
function UnicodeToUtf8(Dest: PAnsiChar; MaxDestBytes: SizeUInt; Source: PUnicodeChar;
  SourceChars: SizeUInt): SizeUInt; overload;
function UnicodeToUtf8(Dest: PAnsiChar; Source: PUnicodeChar; MaxBytes: SizeInt): SizeInt; overload;
function Utf8CodePointLen(P: PAnsiChar; MaxLookAhead: SizeInt;
  IncludeCombiningDiacriticalMarks: Boolean): SizeInt;

{ fpc declares DefaultSystemCodePage in `system`, and FPC widestr.pas:358
  reads it with no `uses`. It lived in sysutils, so a unit without sysutils
  could not see it. ONE variable, moved rather than copied: a second
  declaration would shadow this one wherever sysutils is used, and a store
  through one name would not be seen through the other. The VALUE is
  unchanged and is still the documented choice sysutils made (CP_UTF8: this
  RTL is byte-transparent and its bytes are UTF-8); fpc 3.2.2 on Linux without
  cwstring reports 0. Pulled by name like the transcoders above.
  feature-b-defaultsystemcodepage-and-utf8codepointlen-in-the-system-surface }
var
  DefaultSystemCodePage: Word = 65001;

{ fpc's system-unit SetCodePage / StringCodePage, narrowed (owner,
  2026-12-10, option b of feature-p-setcodepage-and-stringcodepage): this
  RTL is byte-transparent and its strings carry no page, so the pages that
  mean "these bytes, unchanged" are accepted -- CP_UTF8 (65001), CP_ACP (0)
  and CP_NONE ($FFFF) -- and any other page is refused at run time, by
  number, rather than answered with a page the string does not have.
  StringCodePage is CP_UTF8 for every string. }
procedure SetCodePage(var s: RawByteString; CodePage: Word; Convert: Boolean = True);
function StringCodePage(const s: RawByteString): Word;

implementation

uses builtinheap;

{ Pointer aliases, declared here exactly as builtinheap declares them in ITS
  implementation. Duplicating a type alias is not a second code path; getting the
  machine-word width wrong is.

  These are NOT private, whatever the section says. Measured 2026-09-02: pxx has
  no interface/implementation visibility boundary at all -- a unit's
  implementation-section types, consts AND routines are visible to every
  importer (FPC rejects all four; see
  bug-p-a-units-implementation-section-is-visible-to-its-importers). So this
  block lands in every program that reaches builtinwide, and the name it uses
  must be one no user program would spell. That is why the machine word is
  `PMachineWord` and not `PWord`: while it was spelled `PWord` it shadowed the
  builtin `PWord = ^UInt16` in USER code, and `PWord(p)^` silently read eight
  bytes instead of two -- and `PWord(p)^ := x` silently WROTE eight. }
type
  PMachineWord = ^NativeInt;  { pointer-sized machine word -- 8 bytes on 64-bit, 4 on
                         32-bit. MUST NOT be ^Int64: on i386 that writes 8
                         bytes into a 4-byte slot and corrupts its neighbour.
                         Matches builtinheap. }
  PByte = ^Byte;
  PU16  = ^Word;   { 2-byte access for UTF-16 code units. NOT PMachineWord -- that name
                     means ^NativeInt above, which is the single easiest mistake
                     to make in this file. }

{ A fresh wide block of `units` UTF-16 code units, zero-filled, 2-byte NUL
  terminated. Returns nil for an empty result, matching every other managed
  string constructor here (an empty managed string IS the nil handle). }
function PXXWideAlloc(units: NativeInt): Pointer;
var base, d, i, nbytes: Int64;
begin
  if units <= 0 then
  begin
    Result := nil;
    Exit;
  end;
  nbytes := Int64(units) * 2;
  base := Int64(PXXAlloc(nbytes + PXX_HDR_SIZE + 2, 8));   { +2 = wide NUL }
  PMachineWord(base + PXX_HDR_RC)^  := 1;
  PMachineWord(base + PXX_HDR_LEN)^ := nbytes;    { BYTES, as everywhere else }
  d := base + PXX_HDR_SIZE;
  i := 0;
  while i < nbytes do
  begin
    PByte(d + i)^ := 0;
    i := i + 1;
  end;
  PByte(d + nbytes)^ := 0;
  PByte(d + nbytes + 1)^ := 0;
  PMachineWord(base + PXX_HDR_META)^ := PXX_KIND_WIDESTR;
  Result := Pointer(d);
end;

{ Wide concatenation. Byte lengths in, byte lengths out -- this is
  PXXStrConcat with a wider terminator and no ASCII scan, and it is a separate
  function only because those two differ. }
function PXXWideConcat(bytesA: NativeInt; srcA: Pointer; srcB: Pointer; bytesB: NativeInt): Pointer;
var total, base, d: Int64;
begin
  total := Int64(bytesA) + Int64(bytesB);
  if total <= 0 then
  begin
    Result := nil;
    Exit;
  end;
  base := Int64(PXXAlloc(total + PXX_HDR_SIZE + 2, 8));
  PMachineWord(base + PXX_HDR_RC)^  := 1;
  PMachineWord(base + PXX_HDR_LEN)^ := total;
  d := base + PXX_HDR_SIZE;
  PXXBlockCopy(d, Int64(srcA), bytesA);
  PXXBlockCopy(d + bytesA, Int64(srcB), bytesB);
  PByte(d + total)^ := 0;
  PByte(d + total + 1)^ := 0;
  PMachineWord(base + PXX_HDR_META)^ := PXX_KIND_WIDESTR;
  Result := Pointer(d);
end;

{ UTF-8 bytes -> UTF-16 code units. A code point above the BMP becomes a
  SURROGATE PAIR, which is the whole reason this ticket exists: jsonscanner
  builds one by hand and needs the two halves to be a two-unit STRING.

  Malformed input is passed through as U+FFFD rather than rejected. This
  transcoder sits under Utf8Decode and under every wide assignment, so raising
  here would turn a bad byte in a JSON document into a crash in the parser.

  Allocation is worst-case (one unit per input BYTE, which ASCII actually
  reaches) and the length word is patched down afterwards. Two passes over the
  input would cost more than the slack. }
function PXXWideFromUtf8(src: Pointer; byteLen: NativeInt): Pointer;
var
  base, d, s, i, units, cp, b, need, k: Int64;
begin
  if (src = nil) or (byteLen <= 0) then
  begin
    Result := nil;
    Exit;
  end;
  base := Int64(PXXAlloc(Int64(byteLen) * 2 + PXX_HDR_SIZE + 2, 8));
  PMachineWord(base + PXX_HDR_RC)^ := 1;
  d := base + PXX_HDR_SIZE;
  s := Int64(src);
  i := 0;
  units := 0;
  while i < byteLen do
  begin
    b := PByte(s + i)^;
    if b < $80 then
    begin
      cp := b; need := 0;
    end
    else if (b and $E0) = $C0 then
    begin
      cp := b and $1F; need := 1;
    end
    else if (b and $F0) = $E0 then
    begin
      cp := b and $0F; need := 2;
    end
    else if (b and $F8) = $F0 then
    begin
      cp := b and $07; need := 3;
    end
    else
    begin
      cp := $FFFD; need := 0;    { stray continuation or 5/6-byte form }
    end;
    i := i + 1;
    k := 0;
    while k < need do
    begin
      if (i >= byteLen) or ((PByte(s + i)^ and $C0) <> $80) then
      begin
        cp := $FFFD;             { truncated -- stop, do not consume the next lead }
        k := need;
      end
      else
      begin
        cp := (cp shl 6) or (PByte(s + i)^ and $3F);
        i := i + 1;
        k := k + 1;
      end;
    end;
    if cp > $10FFFF then cp := $FFFD;
    if cp < $10000 then
    begin
      PU16(d + units * 2)^ := Word(cp);
      units := units + 1;
    end
    else
    begin
      cp := cp - $10000;
      PU16(d + units * 2)^ := Word($D800 + (cp shr 10));
      PU16(d + units * 2 + 2)^ := Word($DC00 + (cp and $3FF));
      units := units + 2;
    end;
  end;
  if units = 0 then
  begin
    PXXFree(Pointer(base));
    Result := nil;
    Exit;
  end;
  PMachineWord(base + PXX_HDR_LEN)^ := units * 2;
  PByte(d + units * 2)^ := 0;
  PByte(d + units * 2 + 1)^ := 0;
  PMachineWord(base + PXX_HDR_META)^ := PXX_KIND_WIDESTR;
  Result := Pointer(d);
end;

{ UTF-16 code units -> UTF-8 bytes. `byteLen` is the wide string's header
  length, i.e. units * 2. Result is an ordinary BYTESTR-shaped block with a
  1-byte NUL, because that is what every consumer of the result expects.

  An unpaired surrogate becomes U+FFFD, for the same reason as above: this runs
  under Utf8Encode on data that came from a file. Worst case is 3 bytes per
  unit (a BMP code point); a surrogate PAIR is 4 bytes for 2 units, so it is
  never the worst case. }
function PXXUtf8FromWide(src: Pointer; byteLen: NativeInt): Pointer;
var
  base, d, s, i, units, out_, cp, hi, lo: Int64;
begin
  units := Int64(byteLen) div 2;
  if (src = nil) or (units <= 0) then
  begin
    Result := nil;
    Exit;
  end;
  base := Int64(PXXAlloc(units * 3 + PXX_HDR_SIZE + 1, 8));
  PMachineWord(base + PXX_HDR_RC)^ := 1;
  d := base + PXX_HDR_SIZE;
  s := Int64(src);
  i := 0;
  out_ := 0;
  while i < units do
  begin
    hi := PU16(s + i * 2)^;
    i := i + 1;
    if (hi >= $D800) and (hi <= $DBFF) then
    begin
      if i < units then
      begin
        lo := PU16(s + i * 2)^;
        if (lo >= $DC00) and (lo <= $DFFF) then
        begin
          cp := $10000 + ((hi - $D800) shl 10) + (lo - $DC00);
          i := i + 1;
        end
        else
          cp := $FFFD;           { high surrogate not followed by a low one }
      end
      else
        cp := $FFFD;             { high surrogate at end of string }
    end
    else if (hi >= $DC00) and (hi <= $DFFF) then
      cp := $FFFD                { lone low surrogate }
    else
      cp := hi;
    if cp < $80 then
    begin
      PByte(d + out_)^ := Byte(cp);
      out_ := out_ + 1;
    end
    else if cp < $800 then
    begin
      PByte(d + out_)^ := Byte($C0 or (cp shr 6));
      PByte(d + out_ + 1)^ := Byte($80 or (cp and $3F));
      out_ := out_ + 2;
    end
    else if cp < $10000 then
    begin
      PByte(d + out_)^ := Byte($E0 or (cp shr 12));
      PByte(d + out_ + 1)^ := Byte($80 or ((cp shr 6) and $3F));
      PByte(d + out_ + 2)^ := Byte($80 or (cp and $3F));
      out_ := out_ + 3;
    end
    else
    begin
      PByte(d + out_)^ := Byte($F0 or (cp shr 18));
      PByte(d + out_ + 1)^ := Byte($80 or ((cp shr 12) and $3F));
      PByte(d + out_ + 2)^ := Byte($80 or ((cp shr 6) and $3F));
      PByte(d + out_ + 3)^ := Byte($80 or (cp and $3F));
      out_ := out_ + 4;
    end;
  end;
  if out_ = 0 then
  begin
    PXXFree(Pointer(base));
    Result := nil;
    Exit;
  end;
  PMachineWord(base + PXX_HDR_LEN)^ := out_;
  PByte(d + out_)^ := 0;
  PMachineWord(base + PXX_HDR_META)^ := PXX_KIND_BYTESTR;
  Result := Pointer(d);
end;

{ ===== The handle-taking wrappers ===== }

{ Byte length of a managed handle: the header's LEN word, which is a BYTE count
  for both widths (see the unit header). Factored out so the three wrappers
  below state `PXXHandleBytes(h)` rather than repeating a -8 that is easy to
  write as -16. }
function PXXHandleBytes(h: Pointer): Int64;
begin
  if h = nil then
    Result := 0
  else
    Result := PMachineWord(Int64(h) - 8)^;
end;

{ UTF-8 handle -> UTF-16 handle. Under the compiler's width lowering this is
  what `w := s` and `w := 'lit'` become when w is wide and the source is not. }
function PXXWideFromStr(h: Pointer): Pointer;
begin
  if h = nil then
  begin
    Result := nil;
    Exit;
  end;
  Result := PXXWideFromUtf8(h, PXXHandleBytes(h));
end;

{ UTF-16 handle -> UTF-8 handle. `s := w`, and every `Write(w)`: the write path
  emits bytes, so a wide string is transcoded back rather than taught to the
  seven backends' inline write blobs. }
function PXXStrFromWide(h: Pointer): Pointer;
begin
  if h = nil then
  begin
    Result := nil;
    Exit;
  end;
  Result := PXXUtf8FromWide(h, PXXHandleBytes(h));
end;

{ Wide + wide. Argument ORDER is the plain one, unlike PXXWideConcat's
  (bytesA, srcA, srcB, bytesB) -- that shape exists because the backends had
  those four values in registers already, and nothing outside them should
  inherit it. }
function PXXWideCat(a: Pointer; b: Pointer): Pointer;
begin
  Result := PXXWideConcat(PXXHandleBytes(a), a, b, PXXHandleBytes(b));
end;

{ Raw PWideChar -> managed wide handle. Header note above the declaration.

  DECLARED `: UnicodeString` where every other constructor in this file is
  declared `: Pointer`, and that is deliberate rather than inconsistent. Those
  four hand-build a block and hand back its handle, so `Pointer` is what they
  return. This one is the only routine here whose CALLER is the type system:
  `ASTStrElemTkOf`'s AN_CALL arm reads `ProcRetStrElemTk`, which the parser
  stamps from the declaration, and that row is what makes IRLowerAST's tkLength
  arm halve the byte length. Declared `: Pointer`, the wrap has to write that
  row by hand -- which works, and makes the row's value depend on whether a
  Length was ever seen. A declaration is the honest carrier for a fact about a
  routine. (frankH, who measured that this works while the argument against it
  was still only an argument.)

  TWO SHAPES THAT COMPILE AND ANSWER WRONG, both measured 2026-09-09, kept
  because both are the natural thing to reach for:
  - `Result := Result + c` over WideChars -- the exact shape of PCharToString --
    needs `__pxxWideCharToUTF8`, which lives in builtin.pas, a unit this one
    sits BELOW. It works in ordinary user code, which is what makes it the
    obvious move; here it is `WideChar->string conversion:
    __pxxWideCharToUTF8 helper not loaded`. A loud failure.
  - `PXXWideAlloc` + `PXXBlockCopy` + `Result := UnicodeString(h)` COMPILES AND
    RUNS. That cast is a CONVERSION, not a reinterpretation: it transcodes
    narrow to wide, so a correct 4-unit / 8-byte block comes back 16 bytes and
    Length answers 8. Contents right, length doubled.
  frankH separated them by putting an append-built function beside a
  handle-built one in ONE program: 8 and 4 side by side is a fact, 8 alone is a
  puzzle. This seat read its own 8 as handle-poking gone wrong and would have
  gone looking in the frontend.

  nil in, empty out; an empty run (`p^` is already the terminator) is empty too,
  and an empty managed string IS the nil handle here, exactly as every
  constructor above says.

  The scan is unbounded, like a strlen and like PCharToString: a raw pointer
  with no terminator is a caller error in both widths and there is no length
  to bound it with. PU16 and not PByte is the entire difference between this
  and the narrow strlen that would answer 1 for 'abcd'. }
function PXXNarrowFromPWChar(p: Pointer): UnicodeString;
var n, i, s: Int64;
begin
  Result := '';
  if p = nil then Exit;
  s := Int64(p);
  n := 0;
  while PU16(s + n * 2)^ <> 0 do n := n + 1;
  if n = 0 then Exit;
  SetLength(Result, n);
  for i := 0 to n - 1 do Result[i + 1] := WideChar(PU16(s + i * 2)^);
end;

function PXXWideFromPWChar(p: Pointer): UnicodeString;
{ Built on PXXWideAlloc, the one place that lays out a WIDE block (byte length
  in the header, two-byte NUL, PXX_KIND_WIDESTR), and the units copied as raw
  UTF-16. It used SetLength and string indexing, which in this unit are the
  NARROW operations: 'hi!' became three BYTES, and a wide reader saw
  Length 1 (`w := q` printed 1 where fpc prints 3). Still declared
  UnicodeString, because that declaration is what marks the call's result
  wide for ASTStrElemTkOf. bug-a-three-wide-payload-unicodestring-paths-are-wrong }
var n, i, s, d: Int64; h: Pointer;
begin
  Result := '';
  if p = nil then Exit;
  s := Int64(p);
  n := 0;
  while PU16(s + n * 2)^ <> 0 do n := n + 1;
  if n = 0 then Exit;   { an empty managed string IS the nil handle }
  h := PXXWideAlloc(n);
  d := Int64(h);
  i := 0;
  while i < n do
  begin
    PU16(d + i * 2)^ := PU16(s + i * 2)^;
    i := i + 1;
  end;
  Pointer(Result) := h;
end;


function Utf8ToUnicode(Dest: PUnicodeChar; MaxDestChars: SizeUInt; Source: PAnsiChar;
  SourceBytes: SizeUInt): SizeUInt; overload;
{ fpc 3.2.2's rules, which are not trunk's. The sequence length is the lead
  byte's count of leading ones; a sequence that would run past SourceBytes, or
  whose continuation bytes stop early, shortens to the bytes that are there; an
  invalid or overlong one is '?'. A supplementary code point is a surrogate
  pair, and one that does not fit is skipped, not stored -- the loop goes on
  and may still store a later, narrower character. No terminator is written;
  the result counts one anyway. The continuation check may read the byte AT
  SourceBytes, as fpc's does: Source is NUL-terminated in its contract. }
var ip, op, clen, k: SizeUInt; b0, t: Byte; uc: SizeUInt; pair: Boolean;
begin
  Result := 0;
  if Source = nil then Exit;
  ip := 0;
  op := 0;
  while ip < SourceBytes do
  begin
    if (Dest <> nil) and (op >= MaxDestChars) then Break;
    b0 := Byte(Source[ip]);
    if (b0 and $80) = 0 then
    begin
      if Dest <> nil then Dest[op] := UnicodeChar(b0);
      Inc(op);
      Inc(ip);
      Continue;
    end;
    t := b0;
    clen := 0;
    while (t and $80) <> 0 do
    begin
      t := (t shl 1) and $FE;
      Inc(clen);
    end;
    if SizeUInt(ip + clen - 1) > SourceBytes then clen := 1;
    k := 1;
    while k < clen do
    begin
      if (Byte(Source[ip + k]) and $C0) <> $80 then
      begin
        clen := k;
        Break;
      end;
      Inc(k);
    end;
    uc := $FFFF;
    pair := False;
    case clen of
      1: uc := 63;
      2: begin
           uc := ((b0 and $1F) shl 6) or (Byte(Source[ip + 1]) and $3F);
           if uc <= $7F then uc := 63;
         end;
      3: begin
           uc := ((b0 and $0F) shl 12) or ((Byte(Source[ip + 1]) and $3F) shl 6) or
                 (Byte(Source[ip + 2]) and $3F);
           if (uc <= $7FF) or (uc >= $FFFE) or ((uc >= $D800) and (uc <= $DFFF)) then
             uc := 63;
         end;
      4: begin
           uc := ((b0 and $07) shl 18) or ((Byte(Source[ip + 1]) and $3F) shl 12) or
                 ((Byte(Source[ip + 2]) and $3F) shl 6) or (Byte(Source[ip + 3]) and $3F);
           if (uc < $10000) or (uc > $10FFFF) then uc := 63
           else pair := True;
         end;
      5, 6, 7: uc := 63;
    end;
    if pair then
    begin
      uc := uc - $10000;
      if Dest = nil then
        Inc(op)
      else if op < MaxDestChars - 1 then
      begin
        Dest[op] := UnicodeChar((uc shr 10) + $D800);
        Inc(op);
        uc := (uc and $3FF) + $DC00;
      end
      else
      begin
        Inc(ip, clen);   { no room for both halves: store neither }
        Continue;
      end;
    end;
    if Dest <> nil then Dest[op] := UnicodeChar(uc);
    Inc(op);
    Inc(ip, clen);
  end;
  Result := op + 1;
end;

function Utf8ToUnicode(Dest: PUnicodeChar; Source: PAnsiChar; MaxChars: SizeInt): SizeInt; overload;
var n: SizeUInt;
begin
  Result := 0;
  if Source = nil then Exit;
  n := 0;
  while Source[n] <> #0 do Inc(n);
  Result := Utf8ToUnicode(Dest, MaxChars, Source, n);
end;

function UnicodeToUtf8(Dest: PAnsiChar; MaxDestBytes: SizeUInt; Source: PUnicodeChar;
  SourceChars: SizeUInt): SizeUInt; overload;
var i, j, w: SizeUInt; lw: LongWord;
begin
  Result := 0;
  if Source = nil then Exit;
  i := 0;
  j := 0;
  while i < SourceChars do
  begin
    lw := Ord(Source[i]);
    w := 0;
    if lw <= $7F then w := 1
    else if lw <= $7FF then w := 2
    else if (lw >= $D800) and (lw <= $DBFF) then
    begin
      { a high surrogate: four bytes with its low partner, nothing without one }
      if (i + 1 < SourceChars) and (Ord(Source[i + 1]) >= $DC00) and
         (Ord(Source[i + 1]) <= $DFFF) then
      begin
        w := 4;
        lw := ((lw - $D7C0) shl 10) + (Ord(Source[i + 1]) xor $DC00);
      end;
    end
    else if (lw <= $D7FF) or (lw >= $E000) then w := 3;
    { a lone low surrogate writes nothing, as fpc's does }
    if Dest <> nil then
    begin
      if j >= MaxDestBytes then Break;
      if (w > 1) and (j + w - 1 >= MaxDestBytes) then Break;
      { fpc asks a high surrogate for room for four bytes before it looks for
        the partner, so a lone one at the end of the room stops it too }
      if (lw >= $D800) and (lw <= $DBFF) and (j + 3 >= MaxDestBytes) then Break;
      case w of
        1: Dest[j] := AnsiChar(lw);
        2: begin
             Dest[j] := AnsiChar($C0 or (lw shr 6));
             Dest[j + 1] := AnsiChar($80 or (lw and $3F));
           end;
        3: begin
             Dest[j] := AnsiChar($E0 or (lw shr 12));
             Dest[j + 1] := AnsiChar($80 or ((lw shr 6) and $3F));
             Dest[j + 2] := AnsiChar($80 or (lw and $3F));
           end;
        4: begin
             Dest[j] := AnsiChar($F0 or (lw shr 18));
             Dest[j + 1] := AnsiChar($80 or ((lw shr 12) and $3F));
             Dest[j + 2] := AnsiChar($80 or ((lw shr 6) and $3F));
             Dest[j + 3] := AnsiChar($80 or (lw and $3F));
           end;
      end;
    end;
    Inc(j, w);
    if w = 4 then Inc(i);
    Inc(i);
  end;
  if Dest <> nil then
  begin
    { SizeUInt, as fpc writes it: on a 32-bit target Cardinal - 1 is a signed
      Int64, and MaxDestBytes = 0 would then store to Dest[-1] }
    if j > SizeUInt(MaxDestBytes - 1) then j := SizeUInt(MaxDestBytes - 1);
    Dest[j] := #0;
  end;
  Result := j + 1;
end;

function UnicodeToUtf8(Dest: PAnsiChar; Source: PUnicodeChar; MaxBytes: SizeInt): SizeInt; overload;
var n: SizeUInt;
begin
  Result := 0;
  if Source = nil then Exit;
  n := 0;
  while Ord(Source[n]) <> 0 do Inc(n);
  Result := UnicodeToUtf8(Dest, MaxBytes, Source, n);
end;

function Utf8CodePointLen(P: PAnsiChar; MaxLookAhead: SizeInt;
  IncludeCombiningDiacriticalMarks: Boolean): SizeInt;
{ fpc 3.2.2's rules (rtl/inc/generic.inc): the length in bytes of the code
  point at P, looking at no more than MaxLookAhead bytes; 0 when the
  look-ahead ends inside it, minus the bytes examined when it is invalid.
  With IncludeCombiningDiacriticalMarks the combining marks that follow are
  counted in, recognised by fpc's own byte tests -- the first of which,
  `b and $CC = $CC`, accepts more lead bytes than U+0300..U+036F, and is
  kept as it is. }
var bytes, zb, k: SizeInt; b, b1, b2: Byte; mark: Boolean;
begin
  if MaxLookAhead <= 0 then
  begin
    Result := 0;
    Exit;
  end;
  Result := 1;
  b := Byte(P[0]);
  if b > 127 then
  begin
    { the position of the highest ZERO bit of the lead byte }
    zb := -1;
    for k := 7 downto 0 do
      if (b and (1 shl k)) = 0 then
      begin
        zb := k;
        Break;
      end;
    if (zb <= 1) or (zb >= 6) then
    begin
      Result := -Result;
      Exit;
    end;
    bytes := 6 - zb;
    while (Result < MaxLookAhead) and (bytes > 0) and
          ((Byte(P[Result]) and $C0) = $80) do
    begin
      Inc(Result);
      Dec(bytes);
    end;
    if bytes <> 0 then
    begin
      if Result >= MaxLookAhead then Result := 0
      else Result := -Result;
      Exit;
    end;
  end;
  if IncludeCombiningDiacriticalMarks then
  begin
    repeat
      bytes := Result;
      if Result + 1 < MaxLookAhead then
      begin
        b := Byte(P[Result]);
        b1 := Byte(P[Result + 1]);
        if ((b and $CC) = $CC) and (b1 >= $80) and (b1 <= $AF) then
          Inc(Result, 2)
        else if (Result + 2 < MaxLookAhead) and (b >= $E1) then
        begin
          b2 := Byte(P[Result + 2]);
          mark := ((b = $E1) and (b1 = $AA) and (b2 >= $B0) and (b2 <= $BF)) or
                  ((b = $E1) and (b1 = $B7) and (b2 >= $80) and (b2 <= $BF)) or
                  ((b = $E2) and (b1 = $83) and (b2 >= $90) and (b2 <= $BF)) or
                  ((b = $EF) and (b1 = $B8) and (b2 >= $A0) and (b2 <= $AF));
          if mark then Inc(Result, 3);
        end;
      end;
    until bytes = Result;
    { a mark the look-ahead cuts short makes the whole answer incomplete }
    if Result < MaxLookAhead then
    begin
      b := Byte(P[Result]);
      mark := ((b and $CC) = $CC) and (Result + 1 >= MaxLookAhead);
      if not mark and (b = $E1) then
        mark := (Result + 1 >= MaxLookAhead) or
                (((Byte(P[Result + 1]) = $AA) or (Byte(P[Result + 1]) = $B7)) and
                 (Result + 2 >= MaxLookAhead));
      if not mark and (b = $E2) then
        mark := (Result + 1 >= MaxLookAhead) or
                ((Byte(P[Result + 1]) = $83) and (Result + 2 >= MaxLookAhead));
      if not mark and (b = $EF) then
        mark := (Result + 1 >= MaxLookAhead) or
                ((Byte(P[Result + 1]) = $B8) and (Result + 2 >= MaxLookAhead));
      if mark then Result := 0;
    end;
  end;
end;

procedure SetCodePage(var s: RawByteString; CodePage: Word; Convert: Boolean = True);
begin
  if (CodePage = 65001) or (CodePage = 0) or (CodePage = $FFFF) then Exit;
  writeln('Runtime error: SetCodePage: code page ', CodePage,
          ' is not supported -- pxx strings are UTF-8 bytes and carry no code page;',
          ' CP_UTF8, CP_ACP and CP_NONE are accepted');
  Halt(1);
end;

function StringCodePage(const s: RawByteString): Word;
begin
  Result := 65001;
end;

end.
