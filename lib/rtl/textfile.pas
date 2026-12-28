{ SPDX-License-Identifier: Zlib }
unit textfile;
{$I-}         { a failure in here is reported to the caller: IOResult, or its own check }
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ Classic text-file primitives on top of PAL byte handles.

  The compiler still treats ReadLn/WriteLn as keywords, so file-handle keyword
  forms need a small compiler hook. This unit provides the underlying RTL
  surface with explicit TextReadLn/TextWriteLn entry points. }

interface

uses platform;

const
  { One page. Big enough that a line-at-a-time read of an ordinary file costs
    one syscall per few dozen lines instead of one per character; small enough
    that `var f: Text` stays a reasonable local. }
{$ifdef PXX_PLATFORM_ESP}
  { 128 on ESP, where RAM is the scarce resource and flash is not. Every Text
    carries its buffer INLINE, and the unit declares five of them (Input,
    Output, ErrOutput, StdOut, StdErr): at 4096 that was 20.6 KB of .bss --
    77% of museum_landkaart's -- on firmware that logs with esp_rom_printf
    and never writes through them. The size is not load-bearing: every read
    and write goes by BufSize, which SetTextBuf already sets to anything (a
    16-byte buffer writes and reads byte-identically to 4096); a smaller one
    only costs more read calls.

    32, not 128, since 2026-10-13: writes never touch the buffer (TextWrite
    goes straight to PalWrite), and the five standard files are unbuffered, so
    they read one byte at a time into it. Only a Reset file on a seekable
    handle reads ahead, and SetTextBuf gives that one a bigger buffer when it
    matters. 5 x 96 B = 480 B of .bss back on every ESP program. }
  TF_BUFSIZE = 32;
{$else}
  TF_BUFSIZE = 4096;
  {$define TF_DEVICES}
{$endif}
  TF_CLOSED = $D7B0; TF_INPUT = $D7B1; TF_OUTPUT = $D7B2; TF_INOUT = $D7B3; TF_APPEND = $D7B4;

type
  Text = record
    Handle: Integer;
    Name: AnsiString;
    HitEof: Boolean;
    { Read-ahead buffer. BufPos is the next byte to hand out, BufEnd the number
      of valid bytes behind it.

      There is deliberately NO separate one-byte peek slot any more: pushback is
      `Dec(BufPos)`, because the only byte anyone ever pushes back is the one
      TFNextByte just handed over, and it is still sitting right there. The slot
      this replaced was a SECOND lookahead mechanism for the same concept, which
      every reader then had to keep in sync with the first.

      Buffered is False for handles we must not read ahead on — see TFOpened.

      BufPtr POINTS AT Buffer UNLESS SetTextBuf REDIRECTED IT. The indirection
      is the whole reason SetTextBuf can exist: FPC's is four assignments over a
      pointer, and an inline array has nothing to assign. Buffer stays inline so
      the common case still allocates nothing and `var f: Text` remains a
      self-contained local — the record is a page plus change either way.

      A Text that was never Assign'd has BufPtr = nil, and every read path goes
      through TFEnsureBuf rather than trusting it. That is not defensive
      padding: `var f: Text` is legal to declare and the zero-initialised record
      is what a caller who forgot Assign hands us, and dereferencing nil there
      would turn a diagnosable "file not open" into a segfault. }
    Buffered: Boolean;
    BufPos: Integer;
    BufEnd: Integer;
    BufSize: Integer;
    BufPtr: PByte;
    { Set only by SetTextBuf, and it is what lets an explicit call override
      TFOpened's non-seekable refusal. Kept separate from `Buffered` because the
      two answer different questions: Buffered is "are we reading ahead right
      now", BufForced is "did the caller ask us to". Folding them would mean
      TFOpened could not tell a caller's instruction from its own last verdict. }
    BufForced: Boolean;
    { fmClosed and so on, for TextRec(f).Mode; feature-p-textrec-and-filerec }
    Mode: Integer;
{$ifdef TF_DEVICES}
    { A text device: functions of the program that open, fill or empty the
      buffer, flush and close, as FPC's text device drivers. nil for a file.
      feature-p-text-device-drivers }
    OpenFunc, InOutFunc, FlushFunc, CloseFunc: Pointer;
    UserData: array[1..32] of Byte;
    LineEnd: string[3];          { '' is a line feed }
{$endif}
    Buffer: array[0..TF_BUFSIZE - 1] of Byte;
  end;

  { THE UNTYPED HALF OF THE FILE SURFACE — what `file of T` and a bare `file`
    both resolve to. ONE record for every element type, exactly as `Text` is one
    record for every text file: what the element type contributes is a WIDTH,
    and a width is a value, not a layout. The compiler stamps it into RecSize at
    the Assign call (the only moment the frontend has to know it) and every
    operation after that reads the record.

    NO BUFFER, deliberately. Text reads a line at a time and pays one syscall
    per few dozen lines only because it reads ahead; a record file reads exactly
    SizeOf(T) bytes at a position the program chose, and a read-ahead buffer
    would have to be invalidated by every Seek — which is every other statement
    in the idiom this exists for. One syscall per record is also what FPC does.

    feature-pascal-typed-and-untyped-files }
  FileRec = record
    Handle: Integer;
    Name: AnsiString;
    { Bytes per record. 128 for an untyped `file` unless `Reset(f, n)` /
      `Rewrite(f, n)` says otherwise — FPC's default block size. NEVER 0: every
      position query divides by it, so Assign floors it. }
    RecSize: Integer;
    Mode: Integer;
  end;

  { FPC's views of a file variable; here they are the variable itself }
  TextRec = Text;
  TTextRec = Text;
  TFileRec = FileRec;

procedure Assign(var f: Text; const path: AnsiString);
procedure AssignFile(var f: Text; const path: AnsiString);
procedure Reset(var f: Text);
procedure Rewrite(var f: Text);
procedure Append(var f: Text);
procedure Close(var f: Text);
procedure CloseFile(var f: Text);
procedure Erase(var f: Text);
{ Eof, Eoln, SeekEof and SeekEoln that name no file }
function __pxxEofInput: Boolean;
function __pxxEolnInput: Boolean;
function __pxxSeekEofInput: Boolean;
function __pxxSeekEolnInput: Boolean;
function Eof(var f: Text): Boolean;

{ True when the next character is a line terminator, or at end of file — FPC's
  Eoln, the companion to reading a character at a time. Measured against FPC:

    'ab'#10'c'#10   ->  a b EOLN c EOLN, and EOLN again at end of file
    'a'#13#10'b'#10 ->  a EOLN b EOLN        { CR counts, and Readln eats both }
    'xy'            ->  x y, then EOLN because the file ended

  So CR answers True here even though TextReadChar hands it back as an ordinary
  character — both of those are FPC's behaviour, measured, not inferred from
  each other. Non-destructive: it uses the same one-byte lookahead Eof does, so
  the cursor does not move. }
function Eoln(var f: Text): Boolean;

{ Skip whitespace, then answer "is there nothing left but whitespace?" — the
  loop condition for reading a whitespace-separated table without tripping on
  the blank tail of the last line:

    while not SeekEof(f) do begin Read(f, n); Sum := Sum + n; end;

  Eof is still False while a trailing newline remains, so that same loop
  written with Eof reads one junk value at the end. SeekEof CONSUMES the
  whitespace it skips but never the token after it: the byte that stops the
  scan goes back into the one-slot lookahead, so the next Read sees it. }
function SeekEof(var f: Text): Boolean;

{ Skip blanks, then answer "is the rest of this LINE empty?" — SeekEof's
  companion, and identical to it except that line terminators STOP the scan
  instead of being skipped. So it answers True at the end of a line as well as
  at the end of the file, and leaves the terminator unconsumed for Readln. }
function SeekEoln(var f: Text): Boolean;

{ Rename the assigned file and carry the handle over to the new name, FPC's
  Rename(f, newname). The file must be CLOSED — FPC refuses on an open handle
  and leaves the file alone, and that restriction is copied rather than
  relaxed. After a successful call, Reset(f) opens the NEW name. }
procedure Rename(var f: Text; const NewName: AnsiString);

function IOResult: Integer;

{ System's three directory routines. They live HERE rather than in SysUtils
  because they report through IOResult and nothing else -- they raise nothing,
  return nothing, and are the only reason most callers pull this unit at all.
  fpc's own compiler is the caller that matters: cfileutl.pas:709 wraps
  `rmdir(d)` in `{$push}{$I-}` and reads `RemoveDir:=(ioresult=0)`.

  THE EMPTY PATH IS A NO-OP RETURNING 0, IN ALL THREE. Measured against fpc
  3.2.2 -- `RmDir('')` does nothing and leaves IOResult at 0, it does not
  attempt the syscall and it does not report an error. Anything else would make
  an unset path name the current directory.

  SysUtils.CreateDir / RemoveDir / SetCurrentDir are the EXCEPTION-free Boolean
  spellings of the same three operations and are unaffected; these are the
  Pascal-statement spellings a `{$I-}` region uses. }
procedure MkDir(const Path: AnsiString);
procedure RmDir(const Path: AnsiString);
procedure ChDir(const Path: AnsiString);
{ the working directory, whatever the drive number }
procedure GetDir(DriveNr: Byte; var Dir: AnsiString); overload;
procedure GetDir(DriveNr: Byte; var Dir: ShortString); overload;

procedure TextWrite(var f: Text; const s: AnsiString);
procedure TextWriteLn(var f: Text; const s: AnsiString);
procedure TextReadLn(var f: Text; var s: AnsiString);

{ One character, FPC's `read(f, c)`. Consumes exactly one byte and leaves the
  cursor on the next, so it interleaves with TextReadLn: `read(f, c)` then
  `readln(f, s)` gives the REST of the line in s. Line endings are characters
  like any other — a character loop over "ab\ncd\n" yields a b #10 c d #10, and
  CR is not swallowed (TextReadLn strips it; this does not, matching FPC on both
  counts). At and past end of file it yields #26, FPC's EOF marker, without
  setting an I/O error. }
procedure TextReadChar(var f: Text; var c: Char);

{ A whitespace-delimited TOKEN, the raw material of FPC's `read(f, number)`.
  Skips leading whitespace INCLUDING line breaks, collects everything up to the
  next whitespace byte or end of file, and pushes that delimiter back so the
  cursor sits immediately after the token — which is what makes `read(t, n)`
  then `readln(t, s)` hand the REST of the line over, and what lets a caller
  ask Eoln afterwards. Measured against FPC 3.2.2, cursor position included
  (the remainder of the file drained character by character after the read):

    '42'#10        -> '42', rest #10          { the terminator is NOT eaten }
    '42 3'#10      -> '42', rest ' 3'#10      { nor is the delimiting space }
    '   42 3'#10   -> '42', rest ' 3'#10
    #10#10'42'#10  -> '42', rest #10          { blank lines are whitespace }
    '42'#13#10     -> '42', rest #13#10       { CR is a delimiter, not eaten }
    '   '#10'  '   -> '',   rest ''           { only whitespace: empty token }

  The caller Vals the token. FPC scans to whitespace too, not to the first
  character a number cannot use: '42,3' is a *runtime error 106* there, not the
  42 a stop-at-any-non-digit reader would give. Ours Vals '42,3', fails, and
  leaves the destination at 0 — a divergence in the ERROR path only, and by the
  project's "language compliance, not error-handling compliance" rule the
  silent 0 stays until I/O checking covers it. Every VALID numeric input agrees. }
procedure TextReadNumTok(var f: Text; var s: AnsiString);
{ after the conversion of s, code being what Val said: 106 for no number }
procedure TextReadNumDone(const s: AnsiString; code: Integer);

{ Everything up to but NOT over the line terminator — FPC's `read(f, s)` for a
  string, which is a different procedure from `readln(f, s)` however much the
  two spellings look alike. At an end-of-line it returns the empty string and
  does not advance, so repeating it yields '' forever until a `readln` steps
  over the terminator; that is exactly what makes the classic
  `read(f, s); readln(f)` idiom read every line instead of every other one.
  Measured against FPC on the same files as above:

    'L1'#10'L2'#10  -> 'L1', rest #10'L2'#10, and a second read gives ''
    'L1'#13#10      -> 'L1', rest #13#10      { stops AT the CR, keeps it }
    #10'L2'#10      -> '',   rest #10'L2'#10
    'L1'  (no eol)  -> 'L1', rest ''

  TextReadLn keeps its own meaning — read the line AND step over its terminator
  — and stays what `readln(f, s)` lowers to. }
procedure TextReadStrTo(var f: Text; var s: AnsiString);
{ Open `f` for READING FROM A STRING, which is what ReadStr is: the string is
  the whole buffer and the file ends where it ends. Every reader above then
  applies Read's own rules to it unchanged, so ReadStr cannot drift from Read.
  feature-b-writestr-and-readstr-are-missing-from-system }
procedure TextOpenString(var f: Text; const s: AnsiString);

{ FPC System surface: the standard Input/Output text files and Flush.
  PXX text writes go straight to the fd (no RTL-side buffer), so Flush only
  has to exist and accept the file — there is nothing to drain. }
procedure Flush(var f: Text);

{ FPC's SetTextBuf, and FPC's is four assignments with no copy and no seek --
  measured (fpc 3.2.2) rather than inferred, because all three of its observable
  side effects are the contract and not accidents:

    1. READ-AHEAD LEAVES THE fd AHEAD of the logical position, by up to one
       buffer, and we do not seek back. Anything touching the raw descriptor --
       dup, handing it to a child, mixing Text with untyped-file calls -- sees
       that. FPC: after a ReadLn returned a 2-byte line with a 64-byte buffer,
       lseek(handle, 0, SEEK_CUR) reported 64.
    2. A MID-STREAM CALL DISCARDS PENDING BYTES. FPC accepts it after Reset and
       the next ReadLn skips whatever was already buffered; the four-assignment
       body is the entire explanation. We do the same rather than seeking back,
       because a caller swapping buffers mid-file is telling us where it wants
       to be reading from.
    3. THE BUFFER IS THE CALLER'S AND IS RETAINED. No copy, no tracking. A local
       array going out of scope while the file is open leaves us writing into a
       dead frame -- FPC's behaviour exactly, and the reason `Size` is trusted.

  ONE DELIBERATE DIVERGENCE: an explicit SetTextBuf turns read-ahead ON even for
  a non-seekable handle, which TFOpened's default refuses (see there). A caller
  naming a buffer is a different signal from us choosing to buffer one. }
procedure SetTextBuf(var f: Text; var Buf; Size: Integer);

{ ---- typed and untyped files (`file of T`, `file`) ----------------------
  The classic record-file idiom: Assign, Rewrite/Reset, Write/Read, Seek,
  FilePos, FileSize, Truncate, BlockRead/BlockWrite, Close. Positions and
  counts are in RECORDS, never bytes — that is the whole difference between
  this surface and a raw PAL handle, and getting it wrong is silent.

  __recsize is written by the COMPILER, not by the programmer: it is the
  element width of the declared `file of T`, injected at the Assign call as the
  omitted trailing argument. A hand-written third argument works, and is how an
  untyped file gets a block size without a `Reset(f, n)`. }
procedure Assign(var f: FileRec; const path: AnsiString; __recsize: Integer = 128); overload;
procedure AssignFile(var f: FileRec; const path: AnsiString; __recsize: Integer = 128); overload;
procedure Reset(var f: FileRec); overload;
procedure Reset(var f: FileRec; recSize: Integer); overload;
procedure Rewrite(var f: FileRec); overload;
procedure Rewrite(var f: FileRec; recSize: Integer); overload;
procedure Close(var f: FileRec); overload;
procedure CloseFile(var f: FileRec); overload;
procedure Erase(var f: FileRec); overload;
procedure Rename(var f: FileRec; const NewName: AnsiString); overload;
function Eof(var f: FileRec): Boolean; overload;
procedure Seek(var f: FileRec; n: Int64);
function FilePos(var f: FileRec): Int64;
function FileSize(var f: FileRec): Int64;
procedure Truncate(var f: FileRec);
{ THE NARROW OVERLOADS ARE NOT CONVENIENCE -- WITHOUT THEM THE IDIOMATIC CALL
  SILENTLY CORRUPTS THE CALLER'S STACK. fpc declares this count-out parameter at
  four widths (Int64, Longint, Cardinal, Word; its fifth row differs only in the
  COUNT type, since Integer = Longint) and real code overwhelmingly passes a
  plain Integer -- fpc's own charset.pp does. We shipped only the Int64 row, and
  a `var` parameter whose actual is narrower than its declared type is written
  at the DECLARED width: eight bytes into a four-byte local, four of them
  landing on whatever the frame put next to it.

  Measured 2026-09-16 against fpc 3.2.2. `BlockRead(f, b[0], n, c)` with
  `n, c: LongInt` reported c=10 correctly and left n = 0 -- the count came back
  right, so nothing in the result says anything went wrong, and the caller then
  indexes the buffer with a zeroed length. fpc refuses the same call outright:
  "Call by var for arg no. 4 has to match exactly". That refusal is the real
  fix and it belongs in the compiler
  (bug-p-a-var-parameter-accepts-a-narrower-actual-and-writes-past-it); these
  rows are the surface fpc actually publishes, not a workaround for it -- they
  are what makes the ordinary spelling correct rather than merely accepted.

  THE DECLARATION ORDER BELOW IS LOAD-BEARING, AND THE REASON IS THAT DECLARING
  THE EXACT ROW IS NOT ENOUGH. Measured the same day by varying the CALL with
  all five rows declared: the `var` parameter's exact-type match is honoured
  only when EVERY OTHER argument binds with NO conversion at all. One by-value
  argument needing ANY conversion -- widening or narrowing, from a variable or
  from a literal -- masks it, and the declaration order then decides which row
  is taken. `count` is Int64 in every row, so the ordinary spelling
  `BlockRead(f, buf, SizeOf(buf), c)` hands it a literal or an Integer length
  and is precisely that shape: the masking case is the COMMON call, not an
  exotic one. Narrowest-first scores 36/36 in test/lib_blockio.pas (fpc 3.2.2:
  36/36); the same five rows with Int64 hoisted to the front score 34/36, and
  fully reversed 33/36. Which rows die moves with the arrangement -- the damage
  lands on whatever the frame put next -- but the exact-length rows survive
  every arrangement, which is what says the effect is the CONVERSION and not
  the order alone. That control is why this order is written this way -- do not
  tidy these into width order. }
procedure BlockRead(var f: FileRec; var Buf; count: Int64); overload;
procedure BlockRead(var f: FileRec; var Buf; count: Int64; var numRead: Word); overload;
procedure BlockRead(var f: FileRec; var Buf; count: Int64; var numRead: LongInt); overload;
procedure BlockRead(var f: FileRec; var Buf; count: Int64; var numRead: Cardinal); overload;
procedure BlockRead(var f: FileRec; var Buf; count: Int64; var numRead: Int64); overload;
procedure BlockWrite(var f: FileRec; var Buf; count: Int64); overload;
procedure BlockWrite(var f: FileRec; var Buf; count: Int64; var numWritten: Word); overload;
procedure BlockWrite(var f: FileRec; var Buf; count: Int64; var numWritten: LongInt); overload;
procedure BlockWrite(var f: FileRec; var Buf; count: Int64; var numWritten: Cardinal); overload;
procedure BlockWrite(var f: FileRec; var Buf; count: Int64; var numWritten: Int64); overload;
{ The lowering targets for `Read(f, v)` / `Write(f, v)` over a file handle. One
  record each, at the current position — the statement hook emits one call per
  argument, which is what makes `Read(f, a, b)` two records and not one. }
procedure FileReadRec(var f: FileRec; var Buf; sz: Integer);
procedure FileWriteRec(var f: FileRec; var Buf; sz: Integer);

procedure PXXIoCheck;

var
  Input: Text;
  Output: Text;

  { FPC's OTHER FOUR STANDARD TEXT FILES, and they are not decoration: real
    Pascal PASSES them, which a compiler special case cannot serve.

    `StdErr` already existed here as an INTEGER CONSTANT (the fd) that the
    parser special-cases in the Write/WriteLn file-target position -- see
    pasparser_stmt.inc, `Syms[vidx].Kind = skConst ... Name = 'StdErr'`. That
    makes `WriteLn(StdErr, s)` work and nothing else: an fd is not a Text, so
    `SomeProc(StdErr)` where the parameter is `var f: Text` cannot bind, and
    neither can `Flush(StdErr)`. FPC's own compiler does both, three lines
    apart, which is the corpus wall at comphook.pas:397 and :399:

        WriteMsgTypeColored(StdErr, MsgTypeStr);
        flush(StdErr);

    `Output` is the control that shows the mechanism was never the problem:
    passing it to a `var f: Text` parameter has always worked. The gap was
    only that three of FPC's five standard files did not exist as Text.

    THE INTEGER CONSTANT IS DELIBERATELY LEFT ALONE. A program that does not
    use this unit still sees it and still takes the parser's fd path, so
    nothing that compiles today stops compiling; a program that DOES use this
    unit gets the Text, which shadows it, and the ordinary Text path handles
    the same spellings -- measured, including `WriteLn(StdErr, s)` landing on
    fd 2 with stdout untouched. Two doors to one concept is the smell
    normalise-dont-special-case names, and retiring the parser arm is a
    COMPILER change that would be inert until the next pin; this is the RTL
    half, which is live immediately. Left as a deliberate seam, not an
    oversight.

    ErrOutput is FPC's name for stderr-as-Text and StdOut for stdout-as-Text;
    FPC declares all of Input, Output, ErrOutput, StdOut and StdErr. }
  ErrOutput: Text;
  StdOut: Text;
  StdErr: Text;

  { FPC's System.FileMode: the access mode `Reset` opens a TYPED or UNTYPED file
    with. 0 = read-only, 1 = write-only, anything else = read/write, and 2 is the
    default -- which is what makes the read-modify-write idiom (Reset, Seek,
    Read, Seek, Write) work with no reopen.

    A real variable rather than the constant it used to be, because real code
    SETS it: FPC's own cstreams.pas saves it, forces `$40 or Mode`, opens, and
    restores it, which is the standard way to open a file read-only in Pascal
    when you do not control the Reset call. Reset used to hardcode the mode-2
    behaviour and merely NAME FileMode in a comment; a caller that set it got no
    error and no effect.

    The high bits FPC uses for share modes ($40 = fmShareDenyNone and friends)
    are accepted and IGNORED -- we do not lock, so denying nothing is what we
    already do, and masking them off is what lets `filemode := $40 or 0` mean
    read-only here as it does there. }
  FileMode: Integer = 2;
  { FPC's name for the result of the last operation; IOResult reads and clears it }
  InOutRes: Integer;

implementation

const
  TF_OK = 0;


{ {$I+} call-site check: raise (via the sysutils hook) or halt with the IO
  code when the LAST Text operation failed. The compiler sequences a call to
  this after each Text-I/O statement inside a {$I+} region
  (feature-pascal-io-checks-i-plus). Reading clears, like IOResult. }
procedure PXXIoCheck;
var code: Integer;
begin
  code := InOutRes;
  if code = 0 then Exit;
  InOutRes := 0;
  PXXIoErrorCode := code;
  if PXXIoErrorHook <> nil then PXXIoErrorHook();
  writeln('Runtime error ', code, ' (I/O error)');
  Halt(code);
end;

const
  { FPC's codes for the two states that are not errnos at all. Measured:
    renaming an OPEN handle answers 102 on fpc 3.2.2. }
  TF_ERR_NOT_ASSIGNED = 102;
  TF_ERR_WRITE = 101;
  TF_ERR_NUMBER = 106;
  TF_ERR_NOT_OPEN     = 103;
  TF_ERR_NOT_INPUT    = 104;
  TF_ERR_NOT_OUTPUT   = 105;

{ A POSITIVE errno -> the code FPC's IOResult reports. MEASURED against fpc
  3.2.2 by producing each condition and reading IOResult back, because FPC does
  NOT simply translate: it maps a known set and passes everything else through
  as the positive errno.

    errno                     FPC IOResult
    2  ENOENT                 2
    36 ENAMETOOLONG           2      <- mapped, not passthrough (36 <> 2)
    13 EACCES                 5
    20 ENOTDIR                5
    21 EISDIR                 5
    40 ELOOP                  40     <- PASSTHROUGH: FPC leaves it alone

  ELOOP is the row that settles the design. Had FPC translated everything, an
  unmapped errno would need a code invented for it, and an invented code is a
  plausible wrong answer with no failure mode that reveals it. It does not, so
  the `else` here is FPC's own behaviour rather than a fallback of ours.

  The mapped rows are exactly the ones measured. Others that look like they
  belong (EPERM, EROFS) are deliberately NOT listed: they could not be produced
  on this box without root, so listing them would be transcription. They take
  the passthrough path, which may differ from FPC -- an unverified guess in the
  table would be worse, because it would look measured. }
function ErrnoToIOResult(e: Integer): Integer;
begin
  case e of
    2, 36: Result := 2;
    13, 20, 21: Result := 5;
    28: Result := 101;      { the disk is full }
  else
    Result := e;
  end;
end;

{ The one place a raw errno becomes a public IOResult. Negative in, FPC's
  numbering out -- so no caller has to know, and no call site can forget.
  Non-negative values are already final codes (TF_OK, TF_ERR_NOT_OPEN...) and
  pass straight through. }
procedure SetIO(code: Integer);
begin
  if code < 0 then
    InOutRes := ErrnoToIOResult(-code)
  else
    InOutRes := code;
end;

{ Every reader in this unit goes through the buffer below — there is no second
  place a byte can be hiding, which is the property the old one-byte peek slot
  cost us: it was a parked lookahead that each reader had to remember to drain
  before touching the fd, or they would disagree about where the cursor was.

  TextReadLn still carries its own copy of the loop, and still for its original
  reason: it is the one reader that must NOT set InOutRes when it succeeds,
  because folding it in would clear a stale I/O code a {$I+} region's
  PXXIoCheck can still see. That distinction now lives in TFFillEx's `quiet`
  flag rather than in a duplicated read — same contract, one mechanism. }
{ Drop whatever is buffered. Called wherever the cursor moves for a reason the
  buffer cannot see (a fresh Assign, a Reset, a Close). }
procedure TFResetBuf(var f: Text);
begin
  f.BufPos := 0;
  f.BufEnd := 0;
end;

{ Point an un-Assign'd (or zero-initialised) Text at its own inline buffer.
  Called from every path that is about to read through BufPtr. Idempotent, and
  it must NOT overwrite a pointer SetTextBuf installed -- hence the nil test
  rather than an unconditional assignment. }
procedure TFEnsureBuf(var f: Text);
begin
  if f.BufPtr = nil then
  begin
    f.BufPtr := @f.Buffer[0];
    f.BufSize := TF_BUFSIZE;
  end;
end;

{$ifdef TF_DEVICES}
type
  TTextIOFunc = procedure(var f: Text);

procedure TFCallDevice(var f: Text; p: Pointer);
var fn: TTextIOFunc;
begin
  if p = nil then Exit;
  fn := TTextIOFunc(p);
  fn(f);
end;

function TFOpenDevice(var f: Text; aMode: Integer): Boolean;
{ True: f is a device, opened now }
begin
  Result := f.OpenFunc <> nil;
  if not Result then Exit;
  f.Mode := aMode;
  f.HitEof := False;
  f.Buffered := True;
  f.BufPos := 0;
  f.BufEnd := 0;
  TFEnsureBuf(f);
  InOutRes := TF_OK;
  TFCallDevice(f, f.OpenFunc);
  if InOutRes <> TF_OK then f.Mode := TF_CLOSED;
end;

procedure TFPutDevice(var f: Text; const s: AnsiString);
{ s through the buffer of a device; InOutFunc empties a full one }
var i: Integer;
begin
  if (f.Mode <> TF_OUTPUT) and (f.Mode <> TF_INOUT) then
  begin
    SetIO(TF_ERR_NOT_OPEN);
    Exit;
  end;
  TFEnsureBuf(f);
  InOutRes := TF_OK;
  for i := 1 to Length(s) do
  begin
    if f.BufPos >= f.BufSize then TFCallDevice(f, f.InOutFunc);
    if InOutRes <> TF_OK then Exit;
    f.BufPtr[f.BufPos] := Byte(s[i]);
    Inc(f.BufPos);
  end;
end;
{$endif}

{ Decide whether this handle may be read ahead on, and start it empty. Only a
  SEEKABLE handle qualifies, for two reasons that happen to coincide: a pipe or
  a terminal cannot be rewound, so Close could not hand the descriptor back
  where the caller left it; and reading ahead on an interactive handle would
  swallow input the program has not asked for yet. PalSeek's own failure on a
  non-seekable fd is the test — no separate isatty is needed. }
procedure TFOpened(var f: Text);
begin
  TFResetBuf(f);
  TFEnsureBuf(f);
  f.Buffered := (f.Handle >= 0) and
                (f.BufForced or (PalSeek(f.Handle, 0, PAL_SEEK_CUR) >= 0));
end;

{$ifdef TF_DEVICES}
procedure TFDrain(var f: Text);
{ what a Rewrite or Append file still holds, to its handle }
var n, done: Int64;
begin
  if (f.Mode <> TF_OUTPUT) or (f.InOutFunc <> nil) then Exit;
  done := 0;
  while done < f.BufPos do
  begin
    n := PalWrite(f.Handle, @f.BufPtr[done], f.BufPos - done);
    if n <= 0 then
    begin
      f.BufPos := 0;
      if n < 0 then SetIO(Integer(n)) else SetIO(TF_ERR_WRITE);
      Exit;
    end;
    done := done + n;
  end;
  f.BufPos := 0;
end;

function TFHeld(var f: Text; const s: AnsiString; nl: Boolean): Boolean;
{ s, and a line feed, into the buffer of a file; False when it writes at once }
var i, k: Integer; p: PByte;
begin
  k := Length(s);
  Result := f.Buffered and (f.Mode = TF_OUTPUT) and (f.BufPtr <> nil) and (k < f.BufSize);
  if not Result then
  begin
    if f.Buffered and (f.Mode = TF_OUTPUT) and (f.BufPos > 0) then TFDrain(f);
    Exit;
  end;
  SetIO(TF_OK);
  if f.BufPos + k + 1 > f.BufSize then TFDrain(f);
  p := f.BufPtr;
  for i := 1 to k do p[f.BufPos + i - 1] := Byte(s[i]);
  f.BufPos := f.BufPos + k;
  if nl then
  begin
    p[f.BufPos] := 10;
    Inc(f.BufPos);
    { an unhandled exception ends the program without a finalization }
    if @f = @Output then TFDrain(f);
  end;
end;
{$endif}

{ Make at least one byte available at f.BufPtr[f.BufPos]. False at end of file or
  on an I/O error, with the code in InOutRes.

  `quiet` suppresses the success-path SetIO. TextReadLn needs that and is the
  only caller that does: it must not clear a stale I/O code that a {$I+}
  region's PXXIoCheck can still see. FAILURE always records, quiet or not. }
function TFFillEx(var f: Text; quiet: Boolean): Boolean;
var n: Int64; want: Integer;
begin
  if f.BufPos < f.BufEnd then
  begin
    Result := True;
    Exit;
  end;
  if f.HitEof then
  begin
    if not quiet then SetIO(TF_OK);
    Result := False;
    Exit;
  end;
  if (f.Mode = TF_OUTPUT) and (f.Handle >= 0) then
  begin
    SetIO(TF_ERR_NOT_INPUT);
    Result := False;
    Exit;
  end;
{$ifdef TF_DEVICES}
  if f.InOutFunc <> nil then
  begin
    TFResetBuf(f);
    TFEnsureBuf(f);
    if f.Mode <> TF_INPUT then SetIO(TF_ERR_NOT_OPEN)
    else
    begin
      if not quiet then InOutRes := TF_OK;
      TFCallDevice(f, f.InOutFunc);
    end;
    Result := f.BufPos < f.BufEnd;
    f.HitEof := not Result;
    Exit;
  end;
{$endif}
  if f.Handle < 0 then
  begin
    SetIO(TF_ERR_NOT_OPEN);
    f.HitEof := True;
    Result := False;
    Exit;
  end;
  TFResetBuf(f);
  TFEnsureBuf(f);
  { The SIZE comes from BufSize, not from TF_BUFSIZE, and that is the whole
    behavioural payload of SetTextBuf: FPC's syscall count moves exactly with
    it (measured, 8893-byte file: size 16 -> 557 reads, 128 -> 71, default 256
    -> 36, 4096 -> 4). A read that kept using the constant would accept the
    caller's buffer and quietly ignore its size -- accepted-and-ignored being
    the exact shape this work exists to remove from setvbuf. }
  if f.Buffered then want := f.BufSize else want := 1;
  if want < 1 then want := 1;
  { Unbuffered stdin shares fd 0 with the console reader: take the byte it
    holds before reading past it (PXXStdinTakeHook in builtinheap is the other
    half). bug-p-eof-of-input-on-a-pipe-loses-the-first-line-and-never-ends }
  n := -1;
  {$ifdef PXX_BUILTIN_STDIN_CHUNK}
  {$ifndef PXX_ESP}
  if (f.Handle = 0) and (not f.Buffered) then n := PXXStdinNextByte;
  {$endif}
  {$else}
  {$ifdef PXX_BUILTIN_STDIN_HOOK}
  if (f.Handle = 0) and (not f.Buffered) then n := PXXStdinTakeConsole;
  {$endif}
  {$endif}
  if n >= 0 then
  begin
    f.BufPtr[0] := Byte(n);
    n := 1;
  end
  else if n = -2 then
    n := 0
  else
    n := PalRead(f.Handle, f.BufPtr, want);
  if n > 0 then
  begin
    f.BufEnd := Integer(n);
    if not quiet then SetIO(TF_OK);
    Result := True;
  end
  else
  begin
    if n < 0 then SetIO(Integer(n)) else SetIO(TF_OK);
    f.HitEof := True;
    Result := False;
  end;
end;

{ The console reader's half of the fd-0 handshake: the byte Input holds,
  consumed, or -1. Installed as PXXStdinTakeHook below. }
function TFStdinTake: Int64;
begin
  if (Input.Handle = 0) and (Input.BufPos < Input.BufEnd) then
  begin
    Result := Input.BufPtr[Input.BufPos];
    Inc(Input.BufPos);
  end
  else
    Result := -1;
end;

function TFFill(var f: Text): Boolean;
begin
  Result := TFFillEx(f, False);
end;

procedure TextOpenString(var f: Text; const s: AnsiString);
{ The string is held in f.Name, which keeps it alive for as long as f is, and
  the buffer points at its characters. HitEof is set from the start, so when
  the buffer is drained TFFillEx answers end-of-file with TF_OK -- the path an
  ordinary file takes at its end -- and never reaches the Handle < 0
  "not open" refusal below it. Nothing writes through BufPtr on a read. }
begin
  f.Handle := -1;
  f.Mode := TF_INPUT;
  f.Name := s;
  f.HitEof := True;
  f.Buffered := True;
  f.BufForced := False;
  f.BufPos := 0;
  f.BufEnd := Length(f.Name);
  f.BufSize := f.BufEnd;
  if f.BufEnd > 0 then f.BufPtr := PByte(@f.Name[1])
  else f.BufPtr := @f.Buffer[0];
end;

{ One byte from the cursor, False at end of file (or on an I/O error, with the
  code in InOutRes). }
function TFNextByte(var f: Text; var c: Byte): Boolean;
begin
  if not TFFill(f) then
  begin
    Result := False;
    Exit;
  end;
  c := f.BufPtr[f.BufPos];
  Inc(f.BufPos);
  SetIO(TF_OK);
  Result := True;
end;

{ Un-read the byte TFNextByte just handed over. That byte is still in the
  buffer at BufPos-1, so stepping the cursor back IS the whole operation — there
  is nothing to store and nothing to keep in sync.

  `c` is therefore ignored in the normal case, and that is deliberate rather
  than sloppy: the parameter documents the contract (you may only push back what
  you just took) and keeps every call site readable. The else-branch below is
  the defensive path for a caller that broke it — park the byte rather than lose
  it, so a bug upstream costs a wrong cursor and not a vanished character. }
procedure TFPushBack(var f: Text; c: Byte);
begin
  if f.BufPos > 0 then
    Dec(f.BufPos)
  else
  begin
    TFEnsureBuf(f);
    f.BufPtr[0] := c;
    f.BufPos := 0;
    f.BufEnd := 1;
  end;
end;

{ The delimiter set FPC's numeric reader uses: blank, tab, and both halves of a
  line ending. Line breaks count, which is why `readln(t, n, m)` over a file
  with one number per line still fills both. }
function TFIsSpace(c: Byte): Boolean;
begin
  Result := (c = 32) or (c = 9) or (c = 10) or (c = 13);
end;

procedure Assign(var f: Text; const path: AnsiString);
begin
  f.Handle := -1;
  f.Mode := TF_CLOSED;
  f.Name := path;
  f.HitEof := False;
  f.Buffered := False;
  { Assign RESETS the buffer to the record's own, discarding any SetTextBuf --
    FPC does exactly this (its Assign writes BufPtr:=@Buffer; BufSize:=
    TextBufSize), which is why the documented order is Assign, SetTextBuf,
    Reset and not the other way round. Copying the order matters more than it
    looks: a caller that gets it backwards under FPC silently reads with the
    default buffer, and if we kept the pointer here that same program would
    behave DIFFERENTLY on pxx while looking correct on both. }
  f.BufPtr := @f.Buffer[0];
  f.BufSize := TF_BUFSIZE;
  f.BufForced := False;
{$ifdef TF_DEVICES}
  f.OpenFunc := nil;
  f.InOutFunc := nil;
  f.FlushFunc := nil;
  f.CloseFunc := nil;
  f.LineEnd := '';
{$endif}
  TFResetBuf(f);
  SetIO(TF_OK);
end;

procedure AssignFile(var f: Text; const path: AnsiString);
begin
  Assign(f, path);
end;

procedure Reset(var f: Text);
begin
{$ifdef TF_DEVICES}
  if TFOpenDevice(f, TF_INPUT) then Exit;
{$endif}
  if f.Name = '' then f.Handle := 0
  else f.Handle := PalOpen(PChar(f.Name), PAL_OPEN_READ, 0);
  f.HitEof := False;
  TFOpened(f);
  if f.Handle < 0 then SetIO(f.Handle) else begin f.Mode := TF_INPUT; SetIO(TF_OK); end;
end;

procedure Rewrite(var f: Text);
begin
{$ifdef TF_DEVICES}
  if TFOpenDevice(f, TF_OUTPUT) then Exit;
{$endif}
  if f.Name = '' then f.Handle := 1    { the empty name is the console }
  else f.Handle := PalOpen(PChar(f.Name),
    PAL_OPEN_WRITE or PAL_OPEN_CREATE or PAL_OPEN_TRUNC, 438);
  f.HitEof := False;
  TFOpened(f);
  if f.Handle < 0 then SetIO(f.Handle) else begin f.Mode := TF_OUTPUT; SetIO(TF_OK); end;
end;

procedure Append(var f: Text);
begin
{$ifdef TF_DEVICES}
  if TFOpenDevice(f, TF_APPEND) then Exit;
{$endif}
  if f.Name = '' then f.Handle := 1    { the empty name is the console }
  else f.Handle := PalOpen(PChar(f.Name),
    PAL_OPEN_WRITE or PAL_OPEN_CREATE or PAL_OPEN_APPEND, 438);
  f.HitEof := False;
  TFOpened(f);
  if f.Handle < 0 then SetIO(f.Handle) else begin f.Mode := TF_OUTPUT; SetIO(TF_OK); end;
end;

procedure Close(var f: Text);
var rc, unread: Integer;
begin
{$ifdef TF_DEVICES}
  if (f.InOutFunc <> nil) or (f.CloseFunc <> nil) then
  begin
    InOutRes := TF_OK;
    if f.Mode = TF_CLOSED then begin SetIO(TF_ERR_NOT_OPEN); Exit; end;
    if (f.Mode = TF_OUTPUT) and (f.BufPos > 0) then TFCallDevice(f, f.InOutFunc);
    f.Mode := TF_CLOSED;
    TFCallDevice(f, f.CloseFunc);
    TFResetBuf(f);
    Exit;
  end;
{$endif}
  if f.Handle >= 0 then
  begin
    InOutRes := TF_OK;
{$ifdef TF_DEVICES}
    if f.Buffered and (f.Mode = TF_OUTPUT) then TFDrain(f);
{$endif}
    { THE trap of buffering, and the reason Buffered is gated on seekability:
      read-ahead leaves the descriptor past what the caller actually consumed.
      Anything that inherits or shares this fd — a child process, a dup — would
      then start from a position nobody asked for. Rewind by whatever is still
      sitting in the buffer before the handle goes away. }
    unread := f.BufEnd - f.BufPos;
    if f.Buffered and (unread > 0) then
      PalSeek(f.Handle, -Int64(unread), PAL_SEEK_CUR);
    rc := 0;
    if f.Name <> '' then rc := PalClose(f.Handle);
    if rc < 0 then SetIO(rc);      { or what writing the rest gave }
  end
  else
    SetIO(TF_ERR_NOT_OPEN);
  f.Handle := -1;
  f.Mode := TF_CLOSED;
  f.Buffered := False;
  TFResetBuf(f);
end;

procedure CloseFile(var f: Text);
begin
  Close(f);
end;

procedure Erase(var f: Text);
var rc: Integer;
begin
  { Classic Erase: delete the assigned (closed) file by name. }
  if f.Name = '' then
  begin
    SetIO(TF_ERR_NOT_ASSIGNED);
    Exit;
  end;
  rc := PalDelete(PChar(f.Name));
  if rc < 0 then SetIO(rc) else SetIO(TF_OK);
end;

function __pxxEofInput: Boolean;
begin
  Result := Eof(Input);
end;

function __pxxEolnInput: Boolean;
begin
  Result := Eoln(Input);
end;

function __pxxSeekEofInput: Boolean;
begin
  Result := SeekEof(Input);
end;

function __pxxSeekEolnInput: Boolean;
begin
  Result := SeekEoln(Input);
end;

function Eof(var f: Text): Boolean;
begin
  { "Is there a byte" is exactly "can the buffer produce one", and asking does
    not move the cursor — the byte stays where it is instead of being parked in
    a slot every other reader then has to remember to drain. }
  Result := not TFFill(f);
end;

function Eoln(var f: Text): Boolean;
begin
  if not TFFill(f) then
    Result := True
  else
    Result := (f.BufPtr[f.BufPos] = 10) or (f.BufPtr[f.BufPos] = 13);
end;

{ The bytes SeekEof and SeekEoln step over. MEASURED against FPC 3.2.2 rather
  than inferred — each of #1..#40 was written in front of an 'x' and the
  cursor's landing place read back:

    skipped:      #9 TAB, #26 SUB, #32 SPACE  (SeekEof also skips #10 and #13)
    NOT skipped:  #1..#8, #11, #12, #14..#25, #27..#31, #33 and up

  So the intuitive rule `c <= 32` is WRONG: it would swallow every other
  control byte. #26 is in the set because it is the DOS end-of-file marker and
  FPC steps over it exactly like blank space — a file holding only #26 is
  SeekEof-empty, while 'x'#26 still yields its 'x'.

  Deliberately NOT unified with TFIsSpace above. That one is the numeric
  tokeniser's DELIMITER set (blank, tab, and both halves of a line ending);
  this one is the seek routines' SKIP set. They overlap without being the same
  concept — #26 belongs only here, and #10/#13 delimit a token but must stop
  SeekEoln — so folding them together would make one of the two wrong. }
function TFIsSeekSpace(c: Byte): Boolean;
begin
  Result := (c = 9) or (c = 26) or (c = 32);
end;

function SeekEof(var f: Text): Boolean;
var c: Byte;
begin
  while TFNextByte(f, c) do
    if not (TFIsSeekSpace(c) or (c = 10) or (c = 13)) then
    begin
      TFPushBack(f, c);
      Result := False;
      Exit;
    end;
  { TFNextByte answers False at end of file AND on an I/O error, leaving the
    code in InOutRes — the same conflation Eof makes, on purpose. }
  Result := True;
end;

function SeekEoln(var f: Text): Boolean;
var c: Byte;
begin
  while TFNextByte(f, c) do
    if not TFIsSeekSpace(c) then
    begin
      { The terminator is not ours to eat: push it back so Readln still sees a
        complete line. Measured — FPC leaves the cursor ON the #10 (or the #13
        of a CRLF) and answers True. }
      TFPushBack(f, c);
      Result := (c = 10) or (c = 13);
      Exit;
    end;
  Result := True;
end;

procedure Rename(var f: Text; const NewName: AnsiString);
var rc: Integer;
begin
  { An open handle is refused and the file left alone (FPC answers IOResult
    102 here; the code is ours, the refusal is FPC's). Same shape as Erase: a
    name-level operation on a closed, assigned handle. }
  if f.Handle >= 0 then
  begin
    SetIO(TF_ERR_NOT_ASSIGNED);
    Exit;
  end;
  if (f.Name = '') or (NewName = '') then
  begin
    SetIO(TF_ERR_NOT_ASSIGNED);
    Exit;
  end;
  rc := PalRename(PChar(f.Name), PChar(NewName));
  if rc < 0 then
  begin
    SetIO(rc);
    Exit;
  end;
  { The handle follows the file — measured: Reset(f) straight after a Rename
    opens the NEW name and reads its contents. }
  f.Name := NewName;
  SetIO(TF_OK);
end;

function IOResult: Integer;
begin
  Result := InOutRes;
  InOutRes := TF_OK;
end;

{ errno -> IOResult FOR THE DIRECTORY ROUTINES, which is NOT the same table the
  file routines use and that is why it is a second function rather than a reuse.
  Measured against fpc 3.2.2, every row produced by making the condition happen
  and reading IOResult back -- fpc does not document these:

    condition                     errno            RmDir  MkDir  ChDir
    does not exist                ENOENT   2         2      2      3
    name too long                 ENAMETOOLONG 36    3      3      3
    permission denied             EACCES  13         5      5      5
    already exists                EEXIST  17         -      5      -
    a plain file, not a directory ENOTDIR 20         5      5      5
    directory not empty           ENOTEMPTY 39       5      -      -

  TWO ROWS DISAGREE WITH THE FILE TABLE ABOVE AND THEY ARE THE WHOLE REASON THIS
  EXISTS. ENOENT is 2 for RmDir/MkDir but 3 for ChDir -- fpc distinguishes "file
  not found" from "path not found" by the OPERATION, not by the errno, so a
  single errno->code map cannot express it. And ENAMETOOLONG is 3 here where
  ErrnoToIOResult answers 2. Do not merge the two tables. }
function DirErrnoToIO(e, enoentCode: Integer): Integer;
begin
  case e of
    2: Result := enoentCode;
    36: Result := 3;
    13, 17, 20, 21, 39: Result := 5;
  else
    Result := e;
  end;
end;

{ Shared by all three: an empty path is fpc's documented no-op, and a negative
  PAL result is a negated errno. `p` is a local rather than a cast of the
  parameter on purpose -- see bug-p-pchar-of-an-ansistring-cast-of-a-literal-
  yields-one-garbage-byte for why a PChar of a cast is not a spelling to reach
  for in this RTL. }
procedure DirSetIO(rc, enoentCode: Integer);
begin
  if rc < 0 then InOutRes := DirErrnoToIO(-rc, enoentCode)
  else InOutRes := TF_OK;
end;

procedure MkDir(const Path: AnsiString);
var p: AnsiString;
begin
  if Length(Path) = 0 then begin InOutRes := TF_OK; Exit; end;
  p := Path;
  { 0o777; the process umask narrows it, which is what fpc's do_mkdir does. }
  DirSetIO(PalMkdir(PChar(p), 511), 2);
end;

procedure RmDir(const Path: AnsiString);
var p: AnsiString;
begin
  if Length(Path) = 0 then begin InOutRes := TF_OK; Exit; end;
  p := Path;
  DirSetIO(PalRmdir(PChar(p)), 2);
end;

procedure ChDir(const Path: AnsiString);
var p: AnsiString;
begin
  if Length(Path) = 0 then begin InOutRes := TF_OK; Exit; end;
  p := Path;
  { 3, not 2: fpc answers "path not found" for a missing directory here and
    "file not found" for the other two. Measured, not inferred. }
  DirSetIO(PalChdir(PChar(p)), 3);
end;

procedure GetDir(DriveNr: Byte; var Dir: AnsiString);
var buf: array[0..4095] of Char; n, i: Integer;
begin
  Dir := '';
  n := PalGetcwd(@buf[0], SizeOf(buf));
  for i := 0 to n - 2 do Dir := Dir + buf[i];   { the count has the #0 }
  if n < 0 then DirSetIO(n, 3) else DirSetIO(0, 3);
end;

procedure GetDir(DriveNr: Byte; var Dir: ShortString);
var s: AnsiString;
begin
  GetDir(DriveNr, s);
  Dir := s;
end;

procedure TextWrite(var f: Text; const s: AnsiString);
var n: Int64;
begin
{$ifdef TF_DEVICES}
  if f.InOutFunc <> nil then
  begin
    TFPutDevice(f, s);
    if InOutRes = TF_OK then TFCallDevice(f, f.FlushFunc);
    Exit;
  end;
{$endif}
  if f.Handle < 0 then
  begin
    SetIO(TF_ERR_NOT_OPEN);
    Exit;
  end;
  if f.Mode = TF_INPUT then
  begin
    SetIO(TF_ERR_NOT_OUTPUT);
    Exit;
  end;
{$ifdef TF_DEVICES}
  if TFHeld(f, s, False) then Exit;
{$endif}
  n := PalWrite(f.Handle, PChar(s), Length(s));
  if n < 0 then SetIO(Integer(n)) else SetIO(TF_OK);
end;

procedure TextWriteLn(var f: Text; const s: AnsiString);
var nl: array[0..0] of Byte; n: Int64;
begin
{$ifdef TF_DEVICES}
  if (f.InOutFunc <> nil) or (f.LineEnd <> '') then
  begin
    if f.LineEnd <> '' then TextWrite(f, s + f.LineEnd) else TextWrite(f, s + #10);
    Exit;
  end;
{$endif}
{$ifdef TF_DEVICES}
  if (f.Handle >= 0) and TFHeld(f, s, True) then Exit;
{$endif}
  TextWrite(f, s);
  if InOutRes <> TF_OK then Exit;
  nl[0] := 10;
  n := PalWrite(f.Handle, @nl[0], 1);
  if n < 0 then SetIO(Integer(n)) else SetIO(TF_OK);
end;

procedure TextReadLn(var f: Text; var s: AnsiString);
var n: Int64; c: Byte; done: Boolean;
begin
  s := '';
  if InOutRes = TF_ERR_NUMBER then Exit;
  done := False;
  while not done do
  begin
    { The quiet fill: on SUCCESS this must not touch InOutRes, or a stale
      code a {$I+} region can still see would be cleared here. That is the whole
      reason this loop is not just TFNextByte. }
    if TFFillEx(f, True) then
    begin
      c := f.BufPtr[f.BufPos];
      Inc(f.BufPos);
      n := 1;
    end
    else
      n := 0;

    if n = 1 then
    begin
      if c = 10 then
        done := True
      else if c <> 13 then
        s := s + Chr(c);
    end
    else
    begin
      { TFFillEx has already recorded the reason (end of file, bad handle, or a
        read error) — do not overwrite it with TF_OK. }
      f.HitEof := True;
      done := True;
    end;
  end;
end;

procedure TextReadChar(var f: Text; var c: Char);
{ Reads through TFNextByte like every other reader, which is what makes them all
  agree about where the cursor is — the whole point, since a Char arm that read a
  LINE and took [1] would be right for the first read and silently wrong for
  every one after it. This procedure is exactly TFNextByte plus the
  end-of-file substitution. }
const
  TF_EOF_CHAR = 26;   { FPC yields ^Z at and past end of file, with no I/O error }
var b: Byte;
begin
  c := #0;
  if InOutRes = TF_ERR_NUMBER then Exit;
  if TFNextByte(f, b) then
    c := Chr(b)
  else
    c := Chr(TF_EOF_CHAR);
end;

procedure TextReadNumDone(const s: AnsiString; code: Integer);
{ Nothing is read any more until IOResult has been asked, as in fpc: the four
  readers here leave at once while the error stands. }
begin
  if (code <> 0) and (s <> '') then InOutRes := TF_ERR_NUMBER;
end;

procedure TextReadNumTok(var f: Text; var s: AnsiString);
var c: Byte; done: Boolean;
begin
  s := '';
  if InOutRes = TF_ERR_NUMBER then Exit;
  { Whitespace first, line breaks included, to end of file. Running out here is
    FPC's `read(t, n)` on a file with nothing left in it: the token is empty,
    the caller's Val fails, and the destination stays 0 — which is what FPC
    yields for that case too. }
  done := False;
  while not done do
  begin
    if not TFNextByte(f, c) then Exit;
    done := not TFIsSpace(c);
  end;
  { Then to the next whitespace byte, which is put back rather than eaten. }
  done := False;
  while not done do
  begin
    s := s + Chr(c);
    if not TFNextByte(f, c) then
      done := True
    else if TFIsSpace(c) then
    begin
      TFPushBack(f, c);
      done := True;
    end;
  end;
end;

procedure TextReadStrTo(var f: Text; var s: AnsiString);
var c: Byte; done: Boolean;
begin
  s := '';
  if InOutRes = TF_ERR_NUMBER then Exit;
  done := False;
  while not done do
  begin
    if not TFNextByte(f, c) then
      done := True
    else if (c = 10) or (c = 13) then
    begin
      { Stop BEFORE the terminator and keep it — including a bare CR, which
        FPC's read(f, s) also stops at and leaves for readln to strip. }
      TFPushBack(f, c);
      done := True;
    end
    else
      s := s + Chr(c);
  end;
end;

procedure Flush(var f: Text);
begin
{$ifdef TF_DEVICES}
  if f.Buffered and (f.Mode = TF_OUTPUT) then TFDrain(f);
{$endif}
{$ifdef TF_DEVICES}
  if f.FlushFunc <> nil then
  begin
    InOutRes := TF_OK;
    TFCallDevice(f, f.FlushFunc);
  end;
{$endif}
end;

procedure SetTextBuf(var f: Text; var Buf; Size: Integer);
begin
  { FPC's four assignments, plus the two fields FPC does not have because its
    Text is always buffered. NO COPY AND NO SEEK: pending bytes are dropped, by
    design and measured against FPC (see the interface comment). }
{$ifdef TF_DEVICES}
  if f.Buffered and (f.Mode = TF_OUTPUT) then TFDrain(f);
{$endif}
  f.BufPtr := PByte(@Buf);
  f.BufSize := Size;
  f.BufPos := 0;
  f.BufEnd := 0;
  f.BufForced := True;
  { An OPEN file gets the decision applied now; a not-yet-opened one gets it at
    Reset, through TFOpened. Without this line, SetTextBuf between Reset and the
    first ReadLn would set the size and leave Buffered alone -- accepted and
    half-ignored, which is the shape this whole piece of work exists to remove. }
  if f.Handle >= 0 then f.Buffered := True;
end;


{ ---- typed and untyped files -------------------------------------------
  Positions are converted BY THIS UNIT and nowhere else: every public routine
  below takes or returns a RECORD index and multiplies by RecSize on the way to
  PAL. A caller that computes a byte offset itself is the bug this containment
  is meant to make impossible.

  FPC's IOResult codes for the two failures a record file has that a text file
  does not: 100 is "disk read error", which FPC reports for a Read past the end
  of a typed file (measured on fpc 3.2.2 — a Read at Eof answers 100, not 0 and
  not a short read), and 101 is "disk write error". }
const
  TF_ERR_READ  = 100;

{ RecSize is a divisor in three routines below and a multiplier in four. A zero
  would be a hardware trap in the first group and a silent zero-length I/O in
  the second — two different wrong answers for one unset field — so it is read
  through here and never directly. Assign floors it; this covers the record that
  was never Assign'd at all, which is a legal thing to declare. }
function FRecSize(var f: FileRec): Integer;
begin
  if f.RecSize > 0 then Result := f.RecSize else Result := 128;
end;

function FROpened(var f: FileRec): Boolean;
begin
  Result := f.Handle >= 0;
  if not Result then SetIO(TF_ERR_NOT_OPEN);
end;

procedure Assign(var f: FileRec; const path: AnsiString; __recsize: Integer);
begin
  f.Handle := -1;
  f.Mode := TF_CLOSED;
  f.Name := path;
  if __recsize > 0 then f.RecSize := __recsize else f.RecSize := 128;
  SetIO(TF_OK);
end;

procedure AssignFile(var f: FileRec; const path: AnsiString; __recsize: Integer);
begin
  Assign(f, path, __recsize);
end;

procedure Reset(var f: FileRec);
var mode: Integer;
begin
  { Opened according to FileMode, as FPC does. The share bits are masked off:
    they select LOCKING, which we do not do, and leaving them in would turn the
    common `filemode := $40 or 0` (read-only, deny nothing) into an unrecognised
    mode. }
  mode := FileMode and $0F;
  if mode = 0 then
    f.Handle := PalOpen(PChar(f.Name), PAL_OPEN_READ, 0)
  else if mode = 1 then
    f.Handle := PalOpen(PChar(f.Name), PAL_OPEN_WRITE, 0)
  else
    f.Handle := PalOpen(PChar(f.Name), PAL_OPEN_RDWR, 0);
  { Fall back to read-only rather than failing, so a file the process may only
    read still opens under the default mode; the failure then lands on the
    Write, where it names the real problem. Only for the read/write default --
    an EXPLICIT FileMode is a request, and silently downgrading it would hide
    exactly the error the caller set it to surface. }
  if (f.Handle < 0) and (mode <> 0) and (mode <> 1) then
    f.Handle := PalOpen(PChar(f.Name), PAL_OPEN_READ, 0);
  if f.Handle < 0 then begin SetIO(f.Handle); Exit; end;
  if mode = 0 then f.Mode := TF_INPUT
  else if mode = 1 then f.Mode := TF_OUTPUT
  else f.Mode := TF_INOUT;
  SetIO(TF_OK);
end;

procedure Reset(var f: FileRec; recSize: Integer);
begin
  { The untyped-file form: the block size is the caller's, not the type's. }
  if recSize > 0 then f.RecSize := recSize;
  Reset(f);
end;

procedure Rewrite(var f: FileRec);
begin
  f.Handle := PalOpen(PChar(f.Name),
    PAL_OPEN_RDWR or PAL_OPEN_CREATE or PAL_OPEN_TRUNC, 438);
  if f.Handle < 0 then SetIO(f.Handle) else begin f.Mode := TF_INOUT; SetIO(TF_OK); end;
end;

procedure Rewrite(var f: FileRec; recSize: Integer);
begin
  if recSize > 0 then f.RecSize := recSize;
  Rewrite(f);
end;

procedure Close(var f: FileRec);
var rc: Integer;
begin
  if f.Handle >= 0 then
  begin
    rc := PalClose(f.Handle);
    if rc < 0 then SetIO(rc) else SetIO(TF_OK);
  end
  else
    SetIO(TF_OK);
  f.Handle := -1;
  f.Mode := TF_CLOSED;
end;

procedure CloseFile(var f: FileRec);
begin
  Close(f);
end;

procedure Erase(var f: FileRec);
var rc: Integer;
begin
  if f.Name = '' then
  begin
    SetIO(TF_ERR_NOT_ASSIGNED);
    Exit;
  end;
  rc := PalDelete(PChar(f.Name));
  if rc < 0 then SetIO(rc) else SetIO(TF_OK);
end;

procedure Rename(var f: FileRec; const NewName: AnsiString);
var rc: Integer;
begin
  if f.Name = '' then
  begin
    SetIO(TF_ERR_NOT_ASSIGNED);
    Exit;
  end;
  if f.Handle >= 0 then
  begin
    { FPC answers 102 for a rename of an OPEN handle — the same code, and the
      same reason, as the Text twin above. }
    SetIO(TF_ERR_NOT_ASSIGNED);
    Exit;
  end;
  rc := PalRename(PChar(f.Name), PChar(NewName));
  if rc < 0 then SetIO(rc)
  else
  begin
    f.Name := NewName;
    SetIO(TF_OK);
  end;
end;

function FilePos(var f: FileRec): Int64;
begin
  Result := 0;
  if not FROpened(f) then Exit;
  Result := PalTell(f.Handle);
  if Result < 0 then begin SetIO(Integer(Result)); Result := 0; Exit; end;
  Result := Result div FRecSize(f);
  SetIO(TF_OK);
end;

function FileSize(var f: FileRec): Int64;
var cur, endPos: Int64;
begin
  Result := 0;
  if not FROpened(f) then Exit;
  cur := PalSeek(f.Handle, 0, PAL_SEEK_CUR);
  endPos := PalSeek(f.Handle, 0, PAL_SEEK_END);
  { Put the cursor back before answering. A size query that MOVES the position
    would make `if FileSize(f) > 0 then Read(f, r)` read the wrong record — the
    kind of divergence that only shows up when the query is in the condition. }
  if cur >= 0 then PalSeek(f.Handle, cur, PAL_SEEK_SET);
  if endPos < 0 then begin SetIO(Integer(endPos)); Exit; end;
  Result := endPos div FRecSize(f);
  SetIO(TF_OK);
end;

procedure Seek(var f: FileRec; n: Int64);
var rc: Int64;
begin
  if not FROpened(f) then Exit;
  rc := PalSeek(f.Handle, n * FRecSize(f), PAL_SEEK_SET);
  if rc < 0 then SetIO(Integer(rc)) else SetIO(TF_OK);
end;

procedure Truncate(var f: FileRec);
var rc: Integer;
begin
  if not FROpened(f) then Exit;
  rc := PalFtruncate(f.Handle, PalTell(f.Handle));
  if rc < 0 then SetIO(rc) else SetIO(TF_OK);
end;

function Eof(var f: FileRec): Boolean;
var cur, endPos: Int64;
begin
  Result := True;
  if not FROpened(f) then Exit;
  cur := PalSeek(f.Handle, 0, PAL_SEEK_CUR);
  endPos := PalSeek(f.Handle, 0, PAL_SEEK_END);
  if cur >= 0 then PalSeek(f.Handle, cur, PAL_SEEK_SET);
  if (cur < 0) or (endPos < 0) then Exit;
  Result := cur >= endPos;
  SetIO(TF_OK);
end;

procedure FileReadRec(var f: FileRec; var Buf; sz: Integer);
var n: Int64;
begin
  if not FROpened(f) then Exit;
  n := PalRead(f.Handle, @Buf, sz);
  if n < 0 then SetIO(Integer(n))
  else if n < sz then SetIO(TF_ERR_READ)   { past the end, or a torn record }
  else SetIO(TF_OK);
end;

procedure FileWriteRec(var f: FileRec; var Buf; sz: Integer);
var n: Int64;
begin
  if not FROpened(f) then Exit;
  n := PalWrite(f.Handle, @Buf, sz);
  if n < 0 then SetIO(Integer(n))
  else if n < sz then SetIO(TF_ERR_WRITE)
  else SetIO(TF_OK);
end;

procedure BlockRead(var f: FileRec; var Buf; count: Int64; var numRead: Int64);
var n: Int64; rs: Integer;
begin
  numRead := 0;
  if not FROpened(f) then Exit;
  rs := FRecSize(f);
  n := PalRead(f.Handle, @Buf, count * rs);
  if n < 0 then begin SetIO(Integer(n)); Exit; end;
  { RECORDS, not bytes — and a partial trailing record is not a record. }
  numRead := n div rs;
  SetIO(TF_OK);
end;

{ Each narrow row goes through the Int64 one and narrows on the way OUT, so
  there is exactly one implementation of the semantics and the widths cannot
  drift apart. }
procedure BlockRead(var f: FileRec; var Buf; count: Int64; var numRead: LongInt);
var got: Int64;
begin
  BlockRead(f, Buf, count, got);
  numRead := LongInt(got);
end;

procedure BlockRead(var f: FileRec; var Buf; count: Int64; var numRead: Cardinal);
var got: Int64;
begin
  BlockRead(f, Buf, count, got);
  numRead := Cardinal(got);
end;

procedure BlockRead(var f: FileRec; var Buf; count: Int64; var numRead: Word);
var got: Int64;
begin
  BlockRead(f, Buf, count, got);
  numRead := Word(got);
end;

procedure BlockRead(var f: FileRec; var Buf; count: Int64);
var got: Int64;
begin
  { The three-argument form has no way to report a short read, so FPC makes one
    an ERROR here where the four-argument form makes it a count. Same call, two
    contracts, chosen by arity. }
  BlockRead(f, Buf, count, got);
  if (InOutRes = TF_OK) and (got < count) then SetIO(TF_ERR_READ);
end;

procedure BlockWrite(var f: FileRec; var Buf; count: Int64; var numWritten: Int64);
var n: Int64; rs: Integer;
begin
  numWritten := 0;
  if not FROpened(f) then Exit;
  rs := FRecSize(f);
  n := PalWrite(f.Handle, @Buf, count * rs);
  if n < 0 then begin SetIO(Integer(n)); Exit; end;
  numWritten := n div rs;
  SetIO(TF_OK);
end;

procedure BlockWrite(var f: FileRec; var Buf; count: Int64; var numWritten: LongInt);
var put: Int64;
begin
  BlockWrite(f, Buf, count, put);
  numWritten := LongInt(put);
end;

procedure BlockWrite(var f: FileRec; var Buf; count: Int64; var numWritten: Cardinal);
var put: Int64;
begin
  BlockWrite(f, Buf, count, put);
  numWritten := Cardinal(put);
end;

procedure BlockWrite(var f: FileRec; var Buf; count: Int64; var numWritten: Word);
var put: Int64;
begin
  BlockWrite(f, Buf, count, put);
  numWritten := Word(put);
end;

procedure BlockWrite(var f: FileRec; var Buf; count: Int64);
var put: Int64;
begin
  BlockWrite(f, Buf, count, put);
  if (InOutRes = TF_OK) and (put < count) then SetIO(TF_ERR_WRITE);
end;

initialization
  { Input is not buffered HERE: every reader of fd 0 in the program (the console
    reader, crt, C's stdio) shares the chunk in builtinheap (PXXStdinNextByte).
    A child that inherits fd 0 does not see what the chunk holds, as with FPC. }
  Input.Handle := 0;
  Input.Mode := TF_INPUT;
  Input.Name := '';
  Input.HitEof := False;
  Input.Buffered := False;
  TFEnsureBuf(Input);
  TFResetBuf(Input);
  {$ifdef PXX_BUILTIN_STDIN_HOOK}
  PXXStdinTakeHook := @TFStdinTake;   { see PXX_BUILTIN_STDIN_HOOK in paslexer.inc }
  {$endif}
  Output.Handle := 1;
  Output.Mode := TF_OUTPUT;
  Output.Name := '';
  Output.HitEof := False;
  Output.Buffered := False;
  TFEnsureBuf(Output);
  TFResetBuf(Output);
  { Same treatment for the other three, and unbuffered for the same reason:
    these are shared descriptors and read-ahead on them is not ours to do.
    StdOut and Output are two names for fd 1, ErrOutput and StdErr for fd 2 --
    FPC's own arrangement, and they are separate Text records rather than
    aliases because FPC's are separate too, so a program that redirects one by
    assigning its Handle must not silently move the other. }
  ErrOutput.Handle := 2;
  ErrOutput.Mode := TF_OUTPUT;
  ErrOutput.Name := '';
  ErrOutput.HitEof := False;
  ErrOutput.Buffered := False;
  TFEnsureBuf(ErrOutput);
  TFResetBuf(ErrOutput);
  StdOut.Handle := 1;
  StdOut.Mode := TF_OUTPUT;
  StdOut.Name := '';
  StdOut.HitEof := False;
  StdOut.Buffered := False;
  TFEnsureBuf(StdOut);
  TFResetBuf(StdOut);
  StdErr.Handle := 2;
  StdErr.Mode := TF_OUTPUT;
  StdErr.Name := '';
  StdErr.HitEof := False;
  StdErr.Buffered := False;
  TFEnsureBuf(StdErr);
  TFResetBuf(StdErr);

{$ifdef TF_DEVICES}
finalization
  { a redirected Output nobody closed }
  if Output.Buffered then Flush(Output);
{$endif}
end.
