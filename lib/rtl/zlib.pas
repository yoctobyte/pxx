{ SPDX-License-Identifier: Zlib }
unit ZLIB;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ zlib/deflate inflate (RFC 1950 / RFC 1951).

  Supports all three deflate block types:
    btype=0  stored (uncompressed)
    btype=1  fixed Huffman codes
    btype=2  dynamic Huffman codes

  Entry points:
    InflateZlib(input, output, error) — unwrap zlib header, inflate all blocks,
      verify Adler32. Returns True on success.
    DeflateZlibStored(input, output) — wrap input in a zlib stream using only
      uncompressed deflate blocks (valid zlib, trivial compression). Still the
      level-0 path, and still what a caller wanting no compression should ask
      for by name.
    DeflateZlib(input, output, level) — the compressing encoder: LZ77, then
      whichever of stored / fixed / dynamic Huffman is smallest for that input.
      This is what `zlib.compress` and png.pas use.

  AND THIS UNIT IS ALSO PYTHON'S `zlib` MODULE, which is why it is named in
  PyRtlUnitServesPython (pasparser_proc.inc). That list asks whether a unit was
  WRITTEN TO BE the Python module of its name and says each unit's header answers
  it — so the answer is recorded here rather than left to be inferred from the
  Pascal prose above, which describes only half of what the unit is. base64.pas is
  the same arrangement. See the Python surface in the interface below. }

interface

{ pylib for the Python spellings below: `zlib.crc32(b)` takes BYTES, and reading a
  TPyBytes needs the NilPy runtime -- the same seam base64.pas opened, ruled in by
  decide-pcl-may-use-pylib. Pascal callers of InflateZlib never touch it.
  COST, since it is not free: png.pas `uses zlib`, so pylib enters png's closure
  too. That is the price of one unit carrying both surfaces, which is the house
  pattern (pxx-crash-course.md) rather than a mimic_zlib competing for the name. }
uses hashing, pylib, pymarshal;   { pymarshal: the shared bytes<->TByteArray pair }

function InflateZlib(const src: TByteArray; var dst: TByteArray;
                     var err: AnsiString): Boolean;

{ InflateGzip(input, output, error) — parse an RFC 1952 gzip member (magic,
  optional FEXTRA/FNAME/FCOMMENT/FHCRC fields), inflate the raw deflate body, and
  verify the CRC32 + ISIZE trailer. Returns True on success. }
function InflateGzip(const src: TByteArray; var dst: TByteArray;
                     var err: AnsiString): Boolean;

{ InflateRawBytes(input, output, error) — inflate a bare RFC 1951 deflate stream
  (no zlib/gzip wrapper, no trailing checksum). For HTTP `Content-Encoding:
  deflate` peers that send raw deflate rather than zlib-wrapped. }
function InflateRawBytes(const src: TByteArray; var dst: TByteArray;
                         var err: AnsiString): Boolean;

{ The deflate blocks that start at src[from]; what follows them is left alone.
  used: where they end. For streams: zstream. }
function InflateFrom(const src: TByteArray; from: Integer; var dst: TByteArray;
                     var used: Integer; var err: AnsiString): Boolean;

procedure DeflateZlibStored(const src: TByteArray; var dst: TByteArray);

{ DeflateZlib(input, output, level) -- a real compressing encoder: LZ77 with a
  hash-chain match finder, emitted as whichever of a stored, fixed-Huffman
  (btype=1) or dynamic-Huffman (btype=2) block comes out smallest. `level`
  is 0..9 or -1 for the default 6, and it SELECTS WORK rather than being
  accepted and dropped: 0 routes to the stored writer above (which is what level
  0 means to CPython), 1-3 match greedily, 4-9 add lazy matching, and the search
  bounds widen with the number. Every level emits a valid stream; higher ones
  spend longer looking for matches. }
procedure DeflateZlib(const src: TByteArray; var dst: TByteArray; level: Integer);

{ ---- Python's `zlib` module surface ------------------------------------------

  `import zlib` already resolved to this unit before these existed, so the wall a
  NilPy program hit was `no member crc32 came of the qualifier zlib` -- a MISSING
  MEMBER on a module that was otherwise found. Both checksums were already here in
  `hashing`; only the Python spelling was absent.

  RETURNS Int64, NOT LongWord, and that is the whole point of the signature.
  CPython's zlib.crc32 returns an UNSIGNED int, so every value above 2^31 has to
  survive the trip. An Int64 holds the unsigned 32-bit range exactly and cannot be
  printed as a negative number; a LongWord return would be right or wrong
  depending on how the frontend marshals an unsigned, and the failure would show
  up only for inputs whose checksum happens to set the top bit -- which a hello
  world test never produces.

  `value` is CPython's running-checksum argument, for callers that feed data in
  chunks. The defaults are CPython's own: 0 for crc32, 1 for adler32. A DEFAULT
  PARAMETER rather than two overloads, deliberately: NilPy resolves overloads by
  NAME and ignores argument type, so the two-overload spelling silently runs the
  wrong body (mimic_array.pas:89, bug-n-an-overloaded-constructor-is-picked-by-
  name-ignoring-argument-type).

  The incremental objects are TZCompress and TZDecompress, below. }

{ `zlib.ZLIB_VERSION`. CPython's names the libz it was BUILT AGAINST; there is no
  libz here, this unit is a from-scratch RFC 1950 / 1951 implementation, so any
  `1.2.x` answer would be a false claim about provenance.

  It reports US instead, and the program that asked settles the question rather
  than taste: lekkerzeilen/__main__.py:141 prints `"zlib %s" % zlib.ZLIB_VERSION`
  immediately above its own explanation that its `file` column "matches only where
  the same zlib is underneath -- deflate may encode the same bytes several valid
  ways, so a differing `file` column is not a fault." The line exists to say WHICH
  zlib produced the bytes. A spoofed libz version would not merely be untrue, it
  would defeat the one purpose the caller has for it, and send a reader comparing
  columns looking for a bug that is not there.

  THE COST, because it is real: a program doing version arithmetic
  (`tuple(map(int, zlib.ZLIB_VERSION.split('.')))`) raises here where CPython
  returns numbers. That is the better of the two failure directions — loudly wrong
  beats quietly misidentified — and it is the same call sys.version makes, which
  raises AttributeError rather than inventing a Python version. Revisit if a real
  program turns out to compare it. }
const
  ZLIB_VERSION = 'pxx-rtl';
  ZLIB_RUNTIME_VERSION = 'pxx-rtl';
function crc32(const data: Variant; const value: Variant = 0): Int64;

{ NAME COLLISION, DELIBERATE AND DOCUMENTED: `adler32` differs from
  hashing.Adler32 ONLY IN CASE, and PXX is case-insensitive. So in any unit whose
  uses clause names both, `Adler32(someByteArray)` binds to THIS one, converts the
  array to a Variant, and returns a checksum of its string rendering -- no
  diagnostic, a plausible wrong number. Inside this unit the shadowing is
  unconditional, which is why both internal call sites are spelled
  `hashing.Adler32`. The Python spelling cannot be renamed: `zlib.adler32` is the
  call an application writes. If you add a consumer that uses hashing AND zlib,
  qualify. }
function adler32(const data: Variant; const value: Variant = 1): Int64;

{ `zlib.compress(data, level=-1)` -> bytes, and `zlib.decompress(data)` -> bytes.

  COMPRESS NOW COMPRESSES. Until 2026-09-13 it wrapped the input in STORED
  deflate blocks -- valid RFC 1950, correct on the round trip, and simply larger
  than CPython's. It goes through DeflateZlib now: LZ77 with a hash-chain match
  finder in one fixed-Huffman block. The caller that paid for the old behaviour
  was lekkerzeilen's capture.py writing PNG screenshots (`zlib.compress(raw, 6)`
  for the IDAT, `zlib.crc32(tag + payload)` for the chunk CRC), whose six
  --conform PNGs came out 3-12x larger than CPython's. png.pas builds its IDAT
  through the same encoder, so both callers got it at once, which is what the
  old note here predicted would happen.

  A BYTE-DIFF AGAINST CPYTHON STILL DIFFERS BY DESIGN and is still not a defect
  to file, even though our sizes now match or beat CPython's on every case in
  test/lib_zlib_emit.pas. Deflate does not have one right answer: which matches
  an encoder finds is latitude, and two encoders that both compress well still
  emit different bytes. The test CLAUDE.md sets is the one that applies -- the
  VALUE round-trips, and the intermediate encoding is ours. What IS assertable,
  and is asserted, is that CPython's decompressor reads our stream.

  `level` SELECTS WORK rather than being accepted and dropped -- see the
  DeflateZlib comment above. It stopped being honest to ignore it the moment
  the levels could differ. }
type
  { CPython raises `zlib.error`. Spelled to match, so `except zlib.error:` in an
    application binds here. }
  error = class(Exception) end;

const
  Z_NO_FLUSH = 0; Z_PARTIAL_FLUSH = 1; Z_SYNC_FLUSH = 2; Z_FULL_FLUSH = 3;
  Z_FINISH = 4; Z_BLOCK = 5; Z_TREES = 6;
  Z_NO_COMPRESSION = 0; Z_BEST_SPEED = 1; Z_BEST_COMPRESSION = 9;
  Z_DEFAULT_COMPRESSION = -1;
  Z_DEFAULT_STRATEGY = 0; Z_FILTERED = 1; Z_HUFFMAN_ONLY = 2; Z_RLE = 3; Z_FIXED = 4;
  DEFLATED = 8; MAX_WBITS = 15; DEF_MEM_LEVEL = 8; DEF_BUF_SIZE = 16384;

type
  { One Huffman code: a table for codes of up to 10 bits, the counts per length
    and the symbols in code order for the longer ones. }
  TZCodes = record
    fast:  array[0..1023] of Integer;    { sym shl 4 or length; 0 = longer or none }
    count: array[0..15] of Integer;
    symb:  array[0..319] of Integer;
  end;

  { What zlib.decompressobj returns. All state is in the object, and every step
    either completes or leaves the state as it was, so input may arrive in
    pieces of any size. }
  TZDecompress = class
  private
    FIn: TByteArray; FPos: Integer;      { this call's input }
    FBits: QWord; FCnt: Integer;         { bits taken from it and not used yet }
    FShort: Boolean;                     { the last step needs more input }
    FState, FWrap, FWbits: Integer;
    FHdr, FHdrLeft, FFlags: Integer;     { gzip header }
    FLast: Boolean;                      { in the final block }
    FStored: Integer;                    { bytes left of a stored block }
    FNLit, FNDist, FNClc, FIdx: Integer; { a dynamic block's header }
    FLens: array[0..319] of Integer;
    FLit, FDst: TZCodes;
    FOut: TByteArray;                    { history, then what is not returned yet }
    FLen, FRet, FSummed: Integer;
    FSum, FTotal, FWant: LongWord;
    FDict: TByteArray;
    procedure Fill;
    function Take(n: Integer): Integer;
    function Decode(const h: TZCodes): Integer;
    procedure Put(b: Integer);
    procedure Header;
    procedure Block;
    procedure Lengths;
    procedure Codes(limit: Integer);
    procedure Trailer;
    procedure SumUp;
    procedure Run(limit: Integer);
    function Collect(limit: Integer): TPyBytes;
  public
    unused_data: TPyBytes;
    unconsumed_tail: TPyBytes;
    eof: Boolean;
    constructor Create(wbits: Integer; const zdict: Variant);
    destructor Destroy; override;
    function decompress(const data: Variant; const max_length: Variant = 0): TPyBytes;
    function flush(const length: Variant = 0): TPyBytes;
    function copy: TZDecompress;
  end;

  { What zlib.compressobj returns. Input is collected and compressed a quarter of
    a megabyte at a time. }
  TZCompress = class
  private
    FBuf: TByteArray; FLen: Integer;
    FLevel, FWrap, FWbits: Integer;
    FHead, FDone: Boolean;
    FFlushed: Boolean;                   { the last call was a flush: a second one adds nothing }
    FSum, FTotal: LongWord;
    FDictId: Int64;                      { -1 = no dictionary }
    procedure Head(b: TPyBytes);
    procedure Emit(b: TPyBytes; last: Boolean);
  public
    constructor Create(level, wbits: Integer; const zdict: Variant);
    function compress(const data: Variant): TPyBytes;
    function flush(const mode: Variant = 4): TPyBytes;
    function copy: TZCompress;
  end;

{ wbits: 9..15 a zlib stream, -9..-15 a bare deflate stream, 25..31 gzip, and for
  decompression 40..47 whichever of zlib and gzip it is, 0 the header's size. }
function compress(const data: Variant; const level: Variant = -1;
                  const wbits: Variant = 15): TPyBytes;
function decompress(const data: Variant; const wbits: Variant = 15;
                    const bufsize: Variant = 16384): TPyBytes;
function compressobj(const level: Variant = -1; const method: Variant = 8;
                     const wbits: Variant = 15; const memLevel: Variant = 8;
                     const strategy: Variant = 0; const zdict: Variant = 0.5): TZCompress;
function decompressobj(const wbits: Variant = 15; const zdict: Variant = 0.5): TZDecompress;

implementation

{ ---- global inflate state ---- }
{ The pinned stable compiler has trouble with dynamic arrays stored in records
  and with passing dynamic arrays through several parameter layers. We keep the
  input array and current bit position as module globals during inflate; the
  unit is not reentrant, which matches the single-threaded RTL usage. }

var
  gData:    TByteArray;
  gBitPos:  Integer;
  gOk:      Boolean;
  gDst:     TByteArray;
  gDLen:    Integer;
  gDefDst:  TByteArray;   { module-global deflate output buffer }
  gDefMore: Boolean;      { more blocks follow: none is final, and an empty stored
                            block brings the output to a byte boundary }
  { HOW MANY TRAILING BYTES OF gData ARE A CHECKSUM AND NOT DEFLATE DATA.
    InflateStored used the literal 4 for this, which is right for zlib, WRONG for
    a raw RFC 1951 stream (no trailer at all) and wrong for gzip (CRC32 + ISIZE =
    8). The raw case is the one that broke: a valid stored-block stream was
    rejected as `truncated stored data` because the reader believed its last four
    bytes were a checksum it must not consume. Each entry point now states its own
    trailer, so the bound is a fact about the stream rather than a constant that
    happens to suit one of three callers. }
  gTrailer: Integer;

function Avail(n: Integer): Boolean;
begin
  Result := gBitPos + n <= Length(gData) * 8;
end;

function ReadBits(n: Integer): Integer;
var i, bytePos, bit: Integer;
begin
  Result := 0;
  if not Avail(n) then
  begin
    gOk := False;
    Exit;
  end;
  for i := 0 to n - 1 do
  begin
    bytePos := (gBitPos + i) div 8;
    bit := (gData[bytePos] shr ((gBitPos + i) mod 8)) and 1;
    Result := Result or (bit shl i);
  end;
  gBitPos := gBitPos + n;
end;

procedure SkipBits(n: Integer);
begin
  gBitPos := gBitPos + n;
end;

procedure ByteAlign;
begin
  if (gBitPos mod 8) <> 0 then
    gBitPos := ((gBitPos div 8) + 1) * 8;
end;

function BytePos: Integer;
begin
  Result := gBitPos div 8;
end;

{ ---- dynamic array helpers ---- }

procedure DstAppend(b: Integer);
var newcap: Integer;
begin
  if gDLen >= Length(gDst) then
  begin
    newcap := Length(gDst) * 2;
    if newcap < 256 then newcap := 256;
    SetLength(gDst, newcap);
  end;
  gDst[gDLen] := Byte(b);
  gDLen := gDLen + 1;
end;

procedure DstTrim;
begin
  SetLength(gDst, gDLen);
end;

{ ---- Huffman decoder ---- }

const
  FAST_BITS = 9;    { first-level table width }
  FAST_SIZE = 512;  { 2^FAST_BITS }
  INVALID_SYM = -1;

type
  THuffTable = record
    { fast[i] = (sym shl 4) or codelen, for codes fitting in FAST_BITS bits.
      Unused entries are INVALID_SYM shl 4. }
    fast:  array[0..511] of Integer;
    { Slow path: sorted (code, codelen, sym) tuples for codes > FAST_BITS. }
    slowCode: array[0..319] of LongWord;
    slowLen:  array[0..319] of Integer;
    slowSym:  array[0..319] of Integer;
    nSlow:    Integer;
    maxLen:   Integer;
  end;

procedure HuffBuild(var ht: THuffTable; const lens: array of Integer;
                    base, nsym: Integer);
var i, j, bits, code, sym, codelen: Integer;
    count: array[0..15] of Integer;
    next:  array[0..15] of Integer;
    codes: array[0..319] of Integer;
    entry: Integer;
begin
  { clear }
  ht.maxLen := 0;
  ht.nSlow  := 0;
  for i := 0 to FAST_SIZE - 1 do
    ht.fast[i] := INVALID_SYM shl 4;

  { count codes per length }
  for i := 0 to 15 do count[i] := 0;
  for i := 0 to nsym - 1 do
    if lens[base + i] > 0 then
    begin
      count[lens[base + i]] := count[lens[base + i]] + 1;
      if lens[base + i] > ht.maxLen then ht.maxLen := lens[base + i];
    end;

  { compute first code at each length }
  code := 0;
  next[0] := 0;
  for i := 1 to 15 do
  begin
    code := (code + count[i - 1]) shl 1;
    next[i] := code;
  end;

  { assign codes }
  for i := 0 to nsym - 1 do codes[i] := -1;
  for i := 0 to nsym - 1 do
    if lens[base + i] > 0 then
    begin
      codes[i] := next[lens[base + i]];
      next[lens[base + i]] := next[lens[base + i]] + 1;
    end;

  { build lookup tables }
  for sym := 0 to nsym - 1 do
  begin
    codelen := lens[base + sym];
    if (codelen <= 0) or (codes[sym] < 0) then Continue;
    code := codes[sym];
    if codelen <= FAST_BITS then
    begin
      { reverse the code bits (deflate sends LSB first) }
      bits := 0;
      j := 0;
      while j < codelen do
      begin
        bits := (bits shl 1) or ((code shr j) and 1);
        j := j + 1;
      end;
      { fill all extensions in the fast table }
      i := bits;
      while i < FAST_SIZE do
      begin
        ht.fast[i] := (sym shl 4) or codelen;
        i := i + (1 shl codelen);
      end;
    end
    else
    begin
      { slow path entry }
      j := ht.nSlow;
      { reverse bits }
      bits := 0;
      i := 0;
      while i < codelen do
      begin
        bits := (bits shl 1) or ((code shr i) and 1);
        i := i + 1;
      end;
      ht.slowCode[j] := LongWord(bits);
      ht.slowLen[j]  := codelen;
      ht.slowSym[j]  := sym;
      ht.nSlow := j + 1;
    end;
  end;
end;

function HuffDecode(const ht: THuffTable): Integer;
var peek, entry, codelen, sym, code, bits, i: Integer;
    savedPos: Integer;
begin
  Result := INVALID_SYM;

  { fast path: peek FAST_BITS bits without consuming }
  if not Avail(FAST_BITS) then begin gOk := False; Exit; end;
  peek := 0;
  savedPos := gBitPos;
  for i := 0 to FAST_BITS - 1 do
  begin
    peek := peek or (((gData[savedPos div 8] shr (savedPos mod 8)) and 1) shl i);
    savedPos := savedPos + 1;
  end;
  entry := ht.fast[peek];
  if entry <> (INVALID_SYM shl 4) then
  begin
    codelen := entry and $F;
    sym     := entry shr 4;
    gBitPos := gBitPos + codelen;
    Result := sym;
    Exit;
  end;

  { slow path: the first FAST_BITS bits did not decode; try longer codes. }
  for codelen := FAST_BITS + 1 to ht.maxLen do
  begin
    if not Avail(codelen) then begin gOk := False; Exit; end;
    bits := 0;
    savedPos := gBitPos;
    for i := 0 to codelen - 1 do
    begin
      bits := bits or (((gData[savedPos div 8] shr (savedPos mod 8)) and 1) shl i);
      savedPos := savedPos + 1;
    end;
    for i := 0 to ht.nSlow - 1 do
      if (ht.slowLen[i] = codelen) and (ht.slowCode[i] = LongWord(bits)) then
      begin
        gBitPos := gBitPos + codelen;
        Result := ht.slowSym[i];
        Exit;
      end;
  end;
  gOk := False;
end;

{ ---- fixed Huffman tables ---- }
{ RFC 1951 §3.2.6: pre-defined code lengths. }

procedure BuildFixed(var litHT: THuffTable; var distHT: THuffTable);
var lens: array[0..287] of Integer; i: Integer;
    dlens: array[0..31] of Integer;
begin
  { literal/length: 0..143=8, 144..255=9, 256..279=7, 280..287=8 }
  for i := 0 to 143  do lens[i] := 8;
  for i := 144 to 255 do lens[i] := 9;
  for i := 256 to 279 do lens[i] := 7;
  for i := 280 to 287 do lens[i] := 8;
  HuffBuild(litHT, lens, 0, 288);

  { distance: all 5 bits }
  for i := 0 to 31 do dlens[i] := 5;
  HuffBuild(distHT, dlens, 0, 32);
end;

{ ---- length/distance tables ---- }

const
  LEN_BASE: array[0..28] of Integer = (
    3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
    35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258);
  LEN_EXTRA: array[0..28] of Integer = (
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
    3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0);
  DIST_BASE: array[0..29] of Integer = (
    1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
    257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193,
    12289, 16385, 24577);
  DIST_EXTRA: array[0..29] of Integer = (
    0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
    7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13);

{ ---- code-length alphabet order (RFC 1951 §3.2.7) ---- }

const
  CLCL_ORDER: array[0..18] of Integer = (
    16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15);

{ ---- inflate one block ---- }

function InflateBlock(const litHT, distHT: THuffTable;
                      var err: AnsiString): Boolean;
var sym, lenCode, distCode, copyLen, copyDist, extra, i, back: Integer;
begin
  Result := False;
  repeat
    sym := HuffDecode(litHT);
    if not gOk then begin err := 'truncated huffman data'; Exit; end;
    if sym = INVALID_SYM then begin err := 'bad huffman symbol'; Exit; end;
    if sym < 256 then
      DstAppend(sym)
    else if sym = 256 then
      Break  { end of block }
    else
    begin
      { length }
      lenCode := sym - 257;
      if (lenCode < 0) or (lenCode > 28) then
        begin err := 'bad length code'; Exit; end;
      copyLen := LEN_BASE[lenCode];
      extra   := LEN_EXTRA[lenCode];
      if extra > 0 then
        copyLen := copyLen + ReadBits(extra);
      if not gOk then begin err := 'truncated length extra'; Exit; end;

      { distance }
      distCode := HuffDecode(distHT);
      if not gOk then begin err := 'truncated distance'; Exit; end;
      if (distCode < 0) or (distCode > 29) then
        begin err := 'bad distance code'; Exit; end;
      copyDist := DIST_BASE[distCode];
      extra    := DIST_EXTRA[distCode];
      if extra > 0 then
        copyDist := copyDist + ReadBits(extra);
      if not gOk then begin err := 'truncated distance extra'; Exit; end;

      { copy from window }
      back := gDLen - copyDist;
      if back < 0 then begin err := 'distance beyond output'; Exit; end;
      for i := 0 to copyLen - 1 do
        DstAppend(gDst[back + i]);
    end;
  until False;
  Result := True;
end;

{ ---- dynamic block header ---- }

function InflateDynamic(var litHT, distHT: THuffTable;
                        var err: AnsiString): Boolean;
var hlit, hdist, hclen, i, sym, rep, prev, extra: Integer;
    clLens: array[0..18] of Integer;
    clHT:   THuffTable;
    allLens: array[0..319] of Integer;
    total:  Integer;
begin
  Result := False;
  hlit  := ReadBits(5) + 257;
  hdist := ReadBits(5) + 1;
  hclen := ReadBits(4) + 4;
  if not gOk then begin err := 'truncated dynamic header'; Exit; end;

  { code-length code lengths }
  for i := 0 to 18 do clLens[i] := 0;
  for i := 0 to hclen - 1 do
    clLens[CLCL_ORDER[i]] := ReadBits(3);
  if not gOk then begin err := 'truncated clcl'; Exit; end;
  HuffBuild(clHT, clLens, 0, 19);

  { decode literal/length + distance code lengths }
  total := hlit + hdist;
  for i := 0 to total - 1 do allLens[i] := 0;
  i := 0;
  prev := 0;
  while i < total do
  begin
    sym := HuffDecode(clHT);
    if not gOk then begin err := 'bad clcl symbol'; Exit; end;
    if sym < 16 then
    begin
      allLens[i] := sym;
      prev := sym;
      i := i + 1;
    end
    else if sym = 16 then
    begin
      extra := ReadBits(2) + 3;
      if not gOk then begin err := 'bad rep16'; Exit; end;
      rep := 0;
      while rep < extra do
      begin
        if i >= total then begin err := 'rep16 overflow'; Exit; end;
        allLens[i] := prev;
        i := i + 1;
        rep := rep + 1;
      end;
    end
    else if sym = 17 then
    begin
      extra := ReadBits(3) + 3;
      if not gOk then begin err := 'bad rep17'; Exit; end;
      rep := 0;
      while rep < extra do
      begin
        if i >= total then begin err := 'rep17 overflow'; Exit; end;
        allLens[i] := 0;
        i := i + 1;
        rep := rep + 1;
      end;
      prev := 0;
    end
    else if sym = 18 then
    begin
      extra := ReadBits(7) + 11;
      if not gOk then begin err := 'bad rep18'; Exit; end;
      rep := 0;
      while rep < extra do
      begin
        if i >= total then begin err := 'rep18 overflow'; Exit; end;
        allLens[i] := 0;
        i := i + 1;
        rep := rep + 1;
      end;
      prev := 0;
    end
    else
    begin
      err := 'bad clcl code';
      Exit;
    end;
  end;

  HuffBuild(litHT,  allLens, 0,   hlit);
  HuffBuild(distHT, allLens, hlit, hdist);
  Result := True;
end;

{ ---- stored block ---- }

function InflateStored(var err: AnsiString): Boolean;
var len, nlen, i: Integer;
begin
  Result := False;
  ByteAlign;

  if BytePos + 4 > Length(gData) - gTrailer then
    begin err := 'truncated stored header'; Exit; end;
  len  := ReadBits(16);
  nlen := ReadBits(16);
  if not gOk then begin err := 'truncated stored header'; Exit; end;
  if nlen <> (65535 - len) then
    begin err := 'bad stored block nlen'; Exit; end;

  if BytePos + len > Length(gData) - gTrailer then
    begin err := 'truncated stored data'; Exit; end;
  for i := 0 to len - 1 do
    DstAppend(ReadBits(8));
  Result := True;
end;

{ ---- top-level inflate ---- }

function InflateRaw(var err: AnsiString): Boolean;
var bfinal, btype: Integer;
    litHT, distHT: THuffTable;
begin
  Result := False;
  repeat
    bfinal := ReadBits(1);
    btype  := ReadBits(2);
    if not gOk then begin err := 'truncated deflate header'; Exit; end;

    if btype = 0 then
    begin
      if not InflateStored(err) then Exit;
    end
    else if btype = 1 then
    begin
      BuildFixed(litHT, distHT);
      if not InflateBlock(litHT, distHT, err) then Exit;
    end
    else if btype = 2 then
    begin
      if not InflateDynamic(litHT, distHT, err) then Exit;
      if not InflateBlock(litHT, distHT, err) then Exit;
    end
    else
    begin
      err := 'reserved deflate block type';
      Exit;
    end;
  until bfinal <> 0;
  Result := True;
end;

{ ---- public InflateZlib ---- }

function InflateZlib(const src: TByteArray; var dst: TByteArray;
                     var err: AnsiString): Boolean;
var endPos: Integer; wantAdler, gotAdler: LongWord;
    i: Integer;
begin
  Result := False;
  err    := '';
  SetLength(dst, 0);

  if Length(src) < 6 then begin err := 'zlib stream too short'; Exit; end;
  if ((Integer(src[0]) * 256 + Integer(src[1])) mod 31) <> 0 then
    begin err := 'bad zlib header checksum'; Exit; end;
  if (src[0] and $0F) <> 8 then
    begin err := 'unsupported zlib CM (not deflate)'; Exit; end;
  if (src[1] and $20) <> 0 then
    begin err := 'zlib preset dictionary not supported'; Exit; end;

  gData   := src;
  gBitPos := 16;
  gTrailer := 4;            { zlib: Adler32 }
  gOk     := True;
  gDLen   := 0;
  SetLength(gDst, 256);

  if not InflateRaw(err) then
  begin
    SetLength(gDst, 0);
    Exit;
  end;

  DstTrim;

  { Adler32 trailer: 4 bytes big-endian at the next byte boundary after the
    last deflate block. Discard any partial padding bits. }
  ByteAlign;
  endPos := BytePos;
  if endPos + 4 <> Length(src) then
    begin err := 'trailing zlib data'; SetLength(gDst, 0); Exit; end;

  wantAdler := (LongWord(src[endPos]) shl 24) or
               (LongWord(src[endPos + 1]) shl 16) or
               (LongWord(src[endPos + 2]) shl 8) or
               LongWord(src[endPos + 3]);
  { hashing.Adler32 QUALIFIED, and it must stay qualified. This unit now declares
    a Python-surface `adler32(Variant)` of its own, PXX is case-insensitive, and a
    unit's own declaration shadows an imported one -- so a bare `Adler32(gDst)`
    here silently called the Variant shim, marshalled a TByteArray through
    pystr_of, and produced a checksum of garbage. Measured: the writer and the
    reader both did it, disagreed, and the round trip failed with `bad adler32`
    while the decoded BYTES were provably correct. }
  gotAdler := hashing.Adler32(gDst);
  if wantAdler <> gotAdler then
    begin err := 'bad adler32'; SetLength(gDst, 0); Exit; end;

  { copy global buffer to caller's dst }
  SetLength(dst, gDLen);
  for i := 0 to gDLen - 1 do
    dst[i] := gDst[i];
  SetLength(gDst, 0);

  Result := True;
end;

function InflateFrom(const src: TByteArray; from: Integer; var dst: TByteArray;
                     var used: Integer; var err: AnsiString): Boolean;
begin
  err := '';
  gData := src;
  gBitPos := from * 8;
  gTrailer := 0;
  gOk := True;
  gDLen := 0;
  SetLength(gDst, 256);
  Result := InflateRaw(err);
  if Result then
  begin
    DstTrim;
    ByteAlign;
    used := BytePos;
    dst := gDst;
  end;
  SetLength(gDst, 0);
  SetLength(gData, 0);
end;

{ ---- public InflateGzip ---- }

function InflateGzip(const src: TByteArray; var dst: TByteArray;
                     var err: AnsiString): Boolean;
var flg, hdr, endPos, i: Integer; xlen: Integer;
    wantCrc, gotCrc, wantSize: LongWord;
begin
  Result := False;
  err    := '';
  SetLength(dst, 0);

  if Length(src) < 18 then begin err := 'gzip stream too short'; Exit; end;
  if (src[0] <> $1F) or (src[1] <> $8B) then
    begin err := 'bad gzip magic'; Exit; end;
  if src[2] <> 8 then
    begin err := 'unsupported gzip CM (not deflate)'; Exit; end;

  flg := Integer(src[3]);
  hdr := 10;                              { fixed header: magic..OS }

  if (flg and $04) <> 0 then              { FEXTRA: XLEN (LE) + that many bytes }
  begin
    if hdr + 2 > Length(src) then begin err := 'truncated gzip FEXTRA'; Exit; end;
    xlen := Integer(src[hdr]) or (Integer(src[hdr + 1]) shl 8);
    hdr := hdr + 2 + xlen;
  end;
  if (flg and $08) <> 0 then              { FNAME: zero-terminated }
  begin
    while (hdr < Length(src)) and (src[hdr] <> 0) do Inc(hdr);
    Inc(hdr);
  end;
  if (flg and $10) <> 0 then              { FCOMMENT: zero-terminated }
  begin
    while (hdr < Length(src)) and (src[hdr] <> 0) do Inc(hdr);
    Inc(hdr);
  end;
  if (flg and $02) <> 0 then hdr := hdr + 2;   { FHCRC: 2-byte header CRC }

  if hdr + 8 > Length(src) then begin err := 'truncated gzip header'; Exit; end;

  gData   := src;
  gBitPos := hdr * 8;
  gTrailer := 8;            { gzip: CRC32 + ISIZE, per RFC 1952 -- EIGHT, and the
                              literal this replaced said 4, so the gzip bound was
                              four bytes too permissive. A stored block could
                              claim part of its own trailer; the CRC check then
                              failed, which is why it never showed as truncation. }
  gOk     := True;
  gDLen   := 0;
  SetLength(gDst, 256);

  if not InflateRaw(err) then begin SetLength(gDst, 0); Exit; end;
  DstTrim;

  { trailer: CRC32 then ISIZE, each 4 bytes little-endian, byte-aligned. }
  ByteAlign;
  endPos := BytePos;
  if endPos + 8 <> Length(src) then
    begin err := 'trailing gzip data'; SetLength(gDst, 0); Exit; end;

  wantCrc := LongWord(src[endPos]) or (LongWord(src[endPos + 1]) shl 8) or
             (LongWord(src[endPos + 2]) shl 16) or (LongWord(src[endPos + 3]) shl 24);
  wantSize := LongWord(src[endPos + 4]) or (LongWord(src[endPos + 5]) shl 8) or
              (LongWord(src[endPos + 6]) shl 16) or (LongWord(src[endPos + 7]) shl 24);

  { copy global buffer to caller's dst }
  SetLength(dst, gDLen);
  for i := 0 to gDLen - 1 do
    dst[i] := gDst[i];
  SetLength(gDst, 0);

  gotCrc := CRC32Bytes(dst);
  if gotCrc <> wantCrc then
    begin err := 'bad gzip crc32'; SetLength(dst, 0); Exit; end;
  if wantSize <> LongWord(gDLen) then
    begin err := 'bad gzip isize'; SetLength(dst, 0); Exit; end;

  Result := True;
end;

{ ---- public InflateRawBytes ---- }

function InflateRawBytes(const src: TByteArray; var dst: TByteArray;
                         var err: AnsiString): Boolean;
var i: Integer;
begin
  Result := False;
  err    := '';
  SetLength(dst, 0);
  if Length(src) < 1 then begin err := 'empty deflate stream'; Exit; end;

  gData   := src;
  gBitPos := 0;
  gTrailer := 0;            { raw RFC 1951: no trailer }
  gOk     := True;
  gDLen   := 0;
  SetLength(gDst, 256);

  if not InflateRaw(err) then begin SetLength(gDst, 0); Exit; end;
  DstTrim;

  SetLength(dst, gDLen);
  for i := 0 to gDLen - 1 do
    dst[i] := gDst[i];
  SetLength(gDst, 0);
  Result := True;
end;

{ ---- DeflateZlibStored ---- }

procedure DeflateZlibStored(const src: TByteArray; var dst: TByteArray);
var srcLen, nBlocks, blockLen, pos, i, n: Integer;
    ad: LongWord;
begin
  srcLen  := Length(src);
  nBlocks := (srcLen + 65534) div 65535;
  if nBlocks = 0 then nBlocks := 1;
  { 2 header + nBlocks*(1+4) + srcLen + 4 adler }
  SetLength(gDefDst, 2 + nBlocks * 5 + srcLen + 5 + 4);
  n := 0;

  gDefDst[n] := $78; n := n + 1;  { CMF: deflate, window 32K }
  gDefDst[n] := $01; n := n + 1;  { FLG: no dict, level 0 }

  pos := 0;
  repeat
    blockLen := srcLen - pos;
    if blockLen > 65535 then blockLen := 65535;
    if (pos + blockLen >= srcLen) and not gDefMore then
      gDefDst[n] := 1
    else
      gDefDst[n] := 0;
    n := n + 1;

    gDefDst[n] := Byte(blockLen and $FF);         n := n + 1;
    gDefDst[n] := Byte((blockLen shr 8) and $FF); n := n + 1;
    gDefDst[n] := Byte((65535 - blockLen) and $FF);         n := n + 1;
    gDefDst[n] := Byte(((65535 - blockLen) shr 8) and $FF); n := n + 1;

    for i := 0 to blockLen - 1 do
    begin
      gDefDst[n] := src[pos + i];
      n := n + 1;
    end;
    pos := pos + blockLen;
  until pos >= srcLen;
  if gDefMore then
  begin
    gDefDst[n] := 0; gDefDst[n + 1] := 0; gDefDst[n + 2] := 0;
    gDefDst[n + 3] := 255; gDefDst[n + 4] := 255;
    n := n + 5;
  end;

  ad := hashing.Adler32(src);   { qualified -- see the note in InflateZlib }
  gDefDst[n] := Byte((ad shr 24) and $FF); n := n + 1;
  gDefDst[n] := Byte((ad shr 16) and $FF); n := n + 1;
  gDefDst[n] := Byte((ad shr 8) and $FF);  n := n + 1;
  gDefDst[n] := Byte(ad and $FF);          n := n + 1;
  SetLength(gDefDst, n);

  { copy global buffer to caller's dst }
  SetLength(dst, n);
  for i := 0 to n - 1 do
    dst[i] := gDefDst[i];
  SetLength(gDefDst, 0);
end;


{ ---- DeflateZlib: a real encoder ---------------------------------------------

  WHY THIS EXISTS AT ALL, since DeflateZlibStored above is valid zlib and was a
  deliberate choice: stored blocks never compress, and the cost stopped being
  theoretical. lekkerzeilen's capture.py writes PNG screenshots through
  `zlib.compress`, and every one of its six --conform PNGs came out 3-12x larger
  than CPython's (flat grey 8x8: 268 bytes against 72). 2000 identical bytes went
  out as 2011. The streams were always correct -- this was a capability gap, never
  a correctness bug, which is why it could sit here behind a comment.

  ALL THREE BLOCK TYPES, AND THE SMALLEST WINS. Stored, fixed (btype=1) and
  dynamic (btype=2) are each produced from one LZ77 pass and compared on their
  real byte counts. Fixed landed first and dynamic followed the same day, which
  is why the tokeniser is separate from the emitters: matching is the expensive
  half and is not redone.

  Dynamic is worth what it costs. Measured 2026-09-13, fixed-only against
  fixed-plus-dynamic, with CPython beside them: a 64x40 RGBA gradient 757 -> 460
  (CPython 488); 9000 bytes of repeated text 126 -> 90 (CPython 96); 70000 bytes
  of a three-value cycle 453 -> 93 (CPython 93), which was fixed Huffman's worst
  case because three symbols were paying 8 bits each when they deserve about 2.

  THE DECODER IN THIS UNIT IS THE ORACLE THAT KEEPS THIS HONEST. InflateBlock
  already reads fixed-Huffman blocks and predates this encoder, so a round trip
  through our own code exercises two independently-written halves. It is still
  not sufficient on its own -- a shared misreading of the RFC would pass both
  ways -- so test/lib_zlib.pas also asserts against streams CPython produced, and
  lib-test diffs our output through CPython's zlib.decompress when python3 is
  present. }

const
  DEF_HASH_SIZE = 32768;
  DEF_HASH_MASK = 32767;
  DEF_MIN_MATCH = 3;
  DEF_MAX_MATCH = 258;
  DEF_MAX_DIST  = 32768;

var
  { Module globals for the same reason the inflate state above is module-global:
    the note at gData explains that dynamic arrays through several parameter
    layers are a sore spot. Not reentrant, which matches the rest of the unit. }
  gDefN:      Integer;        { bytes written into gDefDst }
  gBitBuf:    LongWord;       { pending bits, LSB-first }
  gBitCnt:    Integer;        { how many bits are pending }
  gSrcB:      TByteArray;     { deflate input }
  gSrcLen:    Integer;
  gHashHead:  array of Integer;
  gHashPrev:  array of Integer;
  gMatchLen:  Integer;        { DefFindMatch results }
  gMatchDist: Integer;

procedure DefPutByte(b: Integer);
var newcap: Integer;
begin
  if gDefN >= Length(gDefDst) then
  begin
    newcap := Length(gDefDst) * 2;
    if newcap < 64 then newcap := 64;
    SetLength(gDefDst, newcap);
  end;
  gDefDst[gDefN] := Byte(b and $FF);
  gDefN := gDefN + 1;
end;

{ DEFLATE PACKS BITS LSB-FIRST WITHIN A BYTE, and that is not the order Huffman
  codes are written in -- RFC 1951 s3.1.1 spells out that Huffman codes go
  MSB-of-the-code first while everything else (the extra bits, LEN/NLEN) goes
  LSB-first. So PutBits is the LSB-first primitive and every Huffman code passes
  through RevBits on the way in. Getting this backwards produces a stream that
  decodes to plausible garbage rather than to an error, which is why the tests
  compare against CPython's bytes and not only against our own round trip. }
procedure PutBits(value, n: Integer);
begin
  if n <= 0 then Exit;
  gBitBuf := gBitBuf or (LongWord(value and ((1 shl n) - 1)) shl gBitCnt);
  gBitCnt := gBitCnt + n;
  while gBitCnt >= 8 do
  begin
    DefPutByte(Integer(gBitBuf and $FF));
    gBitBuf := gBitBuf shr 8;
    gBitCnt := gBitCnt - 8;
  end;
end;

{ Rewind the output to `pos` and drop any partial byte. Emitting a block is
  therefore repeatable, which is what lets the encoder try each block type on
  the same tokens and keep the smallest. }
procedure DefResetTo(pos: Integer);
begin
  gDefN := pos;
  gBitBuf := 0;
  gBitCnt := 0;
end;

procedure FlushBits;
begin
  if gBitCnt > 0 then
    DefPutByte(Integer(gBitBuf and $FF));
  gBitBuf := 0;
  gBitCnt := 0;
end;

function RevBits(code, n: Integer): Integer;
var i, r: Integer;
begin
  r := 0;
  for i := 0 to n - 1 do
    r := (r shl 1) or ((code shr i) and 1);
  Result := r;
end;


function DefHash(pos: Integer): Integer;
begin
  Result := ((gSrcB[pos] shl 10) xor (gSrcB[pos + 1] shl 5) xor gSrcB[pos + 2])
            and DEF_HASH_MASK;
end;

procedure DefInsert(pos: Integer);
var h: Integer;
begin
  if pos + DEF_MIN_MATCH > gSrcLen then Exit;
  h := DefHash(pos);
  gHashPrev[pos] := gHashHead[h];
  gHashHead[h] := pos;
end;

{ Longest match for the string at `pos`, walking the hash chain newest-first so
  the first acceptable match is also the nearest one (shorter distance code).
  `maxChain` bounds the work and `niceLen` stops early on a match good enough to
  not be worth improving -- those two are what `level` actually selects. }
procedure DefFindMatch(pos, maxChain, niceLen: Integer);
var cur, chain, len, maxLen, limit: Integer;
begin
  gMatchLen := 0;
  gMatchDist := 0;
  if pos + DEF_MIN_MATCH > gSrcLen then Exit;

  maxLen := gSrcLen - pos;
  if maxLen > DEF_MAX_MATCH then maxLen := DEF_MAX_MATCH;
  if maxLen < DEF_MIN_MATCH then Exit;

  limit := pos - DEF_MAX_DIST;
  if limit < 0 then limit := 0;

  cur := gHashHead[DefHash(pos)];
  chain := maxChain;
  while (cur >= limit) and (chain > 0) do
  begin
    { Check the byte that would EXTEND the current best before comparing from
      the start -- a candidate that cannot beat what we hold is rejected in one
      comparison instead of gMatchLen of them. }
    if (gMatchLen = 0) or (gSrcB[cur + gMatchLen] = gSrcB[pos + gMatchLen]) then
    begin
      len := 0;
      while (len < maxLen) and (gSrcB[cur + len] = gSrcB[pos + len]) do
        len := len + 1;
      if len > gMatchLen then
      begin
        gMatchLen := len;
        gMatchDist := pos - cur;
        if len >= niceLen then Break;
      end;
    end;
    cur := gHashPrev[cur];
    chain := chain - 1;
  end;

  if gMatchLen < DEF_MIN_MATCH then
  begin
    gMatchLen := 0;
    gMatchDist := 0;
  end;
end;

{ ---- dynamic Huffman (btype=2) ----------------------------------------------

  WHAT IT BUYS, measured on 2026-09-13 with fixed Huffman already in place:
  fixed spends a FIXED number of bits per symbol -- 8 for most literals, 9 for
  the high ones -- whatever the input actually contains. Fitting the code lengths
  to the real frequencies and shipping the table costs ~50-100 bytes of header
  and wins that back whenever the distribution is skewed. 70000 bytes of a
  3-value cycle was the worst case for fixed: 453 bytes against CPython's 93,
  because three symbols were paying 8 bits each when they deserve about 2.

  THE ENCODER KEEPS ALL THREE BLOCK TYPES AND MEASURES. Stored, fixed and dynamic
  are each emitted and the smallest is kept, so no input can come out worse than
  the best of the three. That is measured rather than predicted on purpose: a
  cost model would be a second description of this encoder's output, and the two
  would drift. Emission is cheap next to match-finding, which happens once. }

const
  { TWO SIZES, AND CONFLATING THEM WAS A REAL BUG. The dynamic block transmits at
    most 286 lit/len lengths (HLIT tops out there), but the FIXED alphabet is
    defined over 288 symbols: RFC 1951 s3.2.6 gives 280-287 eight bits each, and
    286/287 are unused-but-present. Canonical code assignment is a running count
    over ALL lengths, so dropping the last two moved blCount[8] from 152 to 150
    and every NINE-bit code -- literals 144..255 -- came out wrong.

    It survived the first landing because the round-trip corpus used repeated
    'A' (65) for its short cases and random bytes only at 4096, where the stored
    fallback takes over. Nothing in the suite pushed a byte above 143 through a
    Huffman block. test/lib_zlib.pas now walks n = 0..200 of pseudo-random bytes
    for exactly this reason. }
  DEF_LITLEN_SLOTS = 288;  { 0..287 -- the fixed alphabet's full width }
  DEF_MAX_LITLEN  = 286;   { 0..285 -- the most a dynamic block may transmit }
  DEF_MAX_DIST_SY = 30;    { 0..29 }
  DEF_MAX_CL      = 19;    { the code-length alphabet }
  DEF_MAX_BITS    = 15;    { RFC 1951 limit for lit/len and dist codes }
  DEF_MAX_CL_BITS = 7;     { and for the code-length code }

var
  { LZ77 token stream. gTokA is a literal byte or a match length; gTokB is 0 for
    a literal and the match distance otherwise. Tokenising ONCE and emitting
    several times is the whole reason the three block types can be compared on
    their real sizes. }
  gTokA:    array of Integer;
  gTokB:    array of Integer;
  gTokN:    Integer;

  gLitFreq: array[0..287] of Integer;
  gDstFreq: array[0..29] of Integer;
  gLitLen:  array[0..287] of Integer;
  gDstLen:  array[0..29] of Integer;
  gLitCode: array[0..287] of Integer;
  gDstCode: array[0..29] of Integer;
  gClFreq:  array[0..18] of Integer;
  gClLen:   array[0..18] of Integer;
  gClCode:  array[0..18] of Integer;

  { The run-length-encoded code-length sequence, RFC 1951 s3.2.7. Built once and
    then both counted and emitted from, so the counting pass and the writing
    pass cannot disagree about what they are describing -- which is the bug this
    shape exists to make impossible. }
  gRleSym:  array[0..399] of Integer;
  gRleXtra: array[0..399] of Integer;
  gRleBits: array[0..399] of Integer;
  gRleN:    Integer;

{ Huffman code lengths for `n` symbols, capped at maxBits.

  THE CAP IS ENFORCED BY RESCALING, NOT BY PACKAGE-MERGE. If the natural tree is
  deeper than maxBits, every frequency is halved (rounding up, so nothing that
  occurred drops to zero) and the tree is rebuilt. That flattens the
  distribution; the result can be a hair off optimal and is always LEGAL, which
  is the property that matters.

  IT TERMINATES BECAUSE OF A PRECONDITION, not because halving obviously
  converges: repeated halving drives every active frequency to 1, and a flat
  tree over `active` symbols has depth ceil(log2(active)). So the loop ends iff
  maxBits >= ceil(log2(active)). Both call sites satisfy it with room --
  15 >= 9 for 286 lit/len symbols, 7 >= 5 for the 19 code-length symbols -- and
  a future caller that does not would HANG here rather than emit anything wrong.
  If you add one, check that inequality first.

  AND THIS BRANCH IS NOT EXERCISED BY THE TEST CORPUS. Said plainly because the
  rows in test/lib_zlib.pas all pass whether it works or not, and a reader is
  entitled to know which parts of this file are actually covered. Measured
  2026-09-13: rebuilding with the cap at 10, and again at 9, produced
  BYTE-IDENTICAL output for every case in lib_zlib_emit -- so no tree the corpus
  produces is deeper than 9, and the shipped cap of 15 is never approached, let
  alone exceeded. Reaching it needs Fibonacci-like frequencies across ~17
  symbols that survive LZ77 as literals, which is not a shape any natural input
  here takes. What WOULD retire this note is an input that makes the rescale
  fire; a row asserting the output is still CPython-readable would then cover
  it, and the harness for that already exists in test/lib_zlib_cpython.py.

  O(n^2) two-minimum selection rather than a heap: n is at most 286, that is
  ~82k comparisons once per block, and a heap here would be a second data
  structure to get wrong for no measurable gain. }
procedure BuildHuffLengths(var freq: array of Integer; n, maxBits: Integer;
                           var lens: array of Integer);
var nodeFreq, nodeLeft, nodeRight, nodeDepth: array[0..600] of Integer;
    active: array[0..600] of Boolean;
    i, j, cnt, nNodes, m1, m2, deepest, root: Integer;
    again: Boolean;
begin
  for i := 0 to n - 1 do lens[i] := 0;

  repeat
    again := False;
    cnt := 0;
    nNodes := 0;
    for i := 0 to n - 1 do
      if freq[i] > 0 then
      begin
        nodeFreq[nNodes] := freq[i];
        nodeLeft[nNodes] := -1;
        nodeRight[nNodes] := -1;
        active[nNodes] := True;
        nNodes := nNodes + 1;
        cnt := cnt + 1;
      end;

    if cnt = 0 then Exit;
    if cnt = 1 then
    begin
      { A single symbol still needs a code, and a zero-length code is not one.
        One bit is the shortest legal answer. }
      for i := 0 to n - 1 do
        if freq[i] > 0 then lens[i] := 1;
      Exit;
    end;

    while cnt > 1 do
    begin
      m1 := -1; m2 := -1;
      for i := 0 to nNodes - 1 do
        if active[i] then
        begin
          if (m1 < 0) or (nodeFreq[i] < nodeFreq[m1]) then
          begin
            m2 := m1; m1 := i;
          end
          else if (m2 < 0) or (nodeFreq[i] < nodeFreq[m2]) then
            m2 := i;
        end;
      active[m1] := False;
      active[m2] := False;
      nodeFreq[nNodes]  := nodeFreq[m1] + nodeFreq[m2];
      nodeLeft[nNodes]  := m1;
      nodeRight[nNodes] := m2;
      active[nNodes]    := True;
      nNodes := nNodes + 1;
      cnt := cnt - 1;
    end;

    root := nNodes - 1;
    for i := 0 to nNodes - 1 do nodeDepth[i] := 0;
    { Children always have a LOWER index than their parent, so one descending
      sweep propagates depth correctly with no recursion and no work list. }
    for i := root downto 0 do
      if nodeLeft[i] >= 0 then
      begin
        nodeDepth[nodeLeft[i]]  := nodeDepth[i] + 1;
        nodeDepth[nodeRight[i]] := nodeDepth[i] + 1;
      end;

    deepest := 0;
    j := 0;
    for i := 0 to n - 1 do
      if freq[i] > 0 then
      begin
        lens[i] := nodeDepth[j];
        if nodeDepth[j] > deepest then deepest := nodeDepth[j];
        j := j + 1;
      end;

    if deepest > maxBits then
    begin
      for i := 0 to n - 1 do
        if freq[i] > 0 then freq[i] := (freq[i] + 1) div 2;
      again := True;
    end;
  until not again;
end;

{ Canonical codes from lengths, RFC 1951 s3.2.2: shorter codes numerically
  first, and equal lengths in symbol order. Both ends derive the same table
  from the lengths alone, which is why only the lengths are transmitted. }
procedure BuildHuffCodes(var lens: array of Integer; n, maxBits: Integer;
                         var codes: array of Integer);
var blCount, nextCode: array[0..15] of Integer;
    i, bits, code: Integer;
begin
  for i := 0 to maxBits do blCount[i] := 0;
  for i := 0 to n - 1 do
    if lens[i] > 0 then blCount[lens[i]] := blCount[lens[i]] + 1;
  code := 0;
  blCount[0] := 0;
  for bits := 1 to maxBits do
  begin
    code := (code + blCount[bits - 1]) shl 1;
    nextCode[bits] := code;
  end;
  for i := 0 to n - 1 do
  begin
    codes[i] := 0;
    if lens[i] > 0 then
    begin
      codes[i] := nextCode[lens[i]];
      nextCode[lens[i]] := nextCode[lens[i]] + 1;
    end;
  end;
end;

procedure PutRle(sym, extra, bits: Integer);
begin
  gRleSym[gRleN]  := sym;
  gRleXtra[gRleN] := extra;
  gRleBits[gRleN] := bits;
  gRleN := gRleN + 1;
end;

{ Run-length encode the concatenated lit/len and distance code lengths.
  16 repeats the PREVIOUS length 3-6 times, 17 runs 3-10 zeros, 18 runs 11-138.
  A run of zeros never uses 16, which is why the zero case is split out first. }
procedure BuildRleLengths(numLit, numDist: Integer);
var seq: array[0..399] of Integer;
    n, i, runStart, runLen, v: Integer;
begin
  n := 0;
  for i := 0 to numLit - 1 do  begin seq[n] := gLitLen[i]; n := n + 1; end;
  for i := 0 to numDist - 1 do begin seq[n] := gDstLen[i]; n := n + 1; end;

  gRleN := 0;
  i := 0;
  while i < n do
  begin
    v := seq[i];
    runStart := i;
    while (i < n) and (seq[i] = v) do i := i + 1;
    runLen := i - runStart;

    if v = 0 then
    begin
      while runLen >= 11 do
      begin
        if runLen > 138 then
        begin
          PutRle(18, 138 - 11, 7);
          runLen := runLen - 138;
        end
        else
        begin
          PutRle(18, runLen - 11, 7);
          runLen := 0;
        end;
      end;
      while runLen >= 3 do
      begin
        if runLen > 10 then
        begin
          PutRle(17, 10 - 3, 3);
          runLen := runLen - 10;
        end
        else
        begin
          PutRle(17, runLen - 3, 3);
          runLen := 0;
        end;
      end;
      while runLen > 0 do
      begin
        PutRle(0, 0, 0);
        runLen := runLen - 1;
      end;
    end
    else
    begin
      { The first instance is always written literally -- 16 copies "the
        previous length", so there must BE one. }
      PutRle(v, 0, 0);
      runLen := runLen - 1;
      while runLen >= 3 do
      begin
        if runLen > 6 then
        begin
          PutRle(16, 6 - 3, 2);
          runLen := runLen - 6;
        end
        else
        begin
          PutRle(16, runLen - 3, 2);
          runLen := 0;
        end;
      end;
      while runLen > 0 do
      begin
        PutRle(v, 0, 0);
        runLen := runLen - 1;
      end;
    end;
  end;
end;

{ Length and distance code indices. ONE definition each, used by the frequency
  count and by both emitters -- three call sites that must agree, which is
  exactly the shape that grows a second copy and then a divergence. }
function LenIdxOf(len: Integer): Integer;
var idx: Integer;
begin
  idx := 28;
  while (idx > 0) and (LEN_BASE[idx] > len) do idx := idx - 1;
  Result := idx;
end;

function DistIdxOf(dist: Integer): Integer;
var idx: Integer;
begin
  idx := 29;
  while (idx > 0) and (DIST_BASE[idx] > dist) do idx := idx - 1;
  Result := idx;
end;

procedure CountTokens;
var i, idx: Integer;
begin
  for i := 0 to DEF_LITLEN_SLOTS - 1 do gLitFreq[i] := 0;
  for i := 0 to DEF_MAX_DIST_SY - 1 do gDstFreq[i] := 0;
  for i := 0 to gTokN - 1 do
    if gTokB[i] = 0 then
      gLitFreq[gTokA[i]] := gLitFreq[gTokA[i]] + 1
    else
    begin
      idx := LenIdxOf(gTokA[i]);
      gLitFreq[257 + idx] := gLitFreq[257 + idx] + 1;
      idx := DistIdxOf(gTokB[i]);
      gDstFreq[idx] := gDstFreq[idx] + 1;
    end;
  gLitFreq[256] := gLitFreq[256] + 1;   { the end-of-block symbol }
end;

{ Emit the token stream with a code table already in gLitCode/gLitLen and
  gDstCode/gDstLen. The fixed and dynamic blocks differ ONLY in where that table
  came from, so they share this and cannot drift apart in how they write a
  match. }
procedure EmitTokens;
var i, idx, len, dist: Integer;
begin
  for i := 0 to gTokN - 1 do
  begin
    if gTokB[i] = 0 then
      PutBits(RevBits(gLitCode[gTokA[i]], gLitLen[gTokA[i]]), gLitLen[gTokA[i]])
    else
    begin
      len  := gTokA[i];
      dist := gTokB[i];
      idx  := LenIdxOf(len);
      PutBits(RevBits(gLitCode[257 + idx], gLitLen[257 + idx]), gLitLen[257 + idx]);
      PutBits(len - LEN_BASE[idx], LEN_EXTRA[idx]);
      idx := DistIdxOf(dist);
      PutBits(RevBits(gDstCode[idx], gDstLen[idx]), gDstLen[idx]);
      PutBits(dist - DIST_BASE[idx], DIST_EXTRA[idx]);
    end;
  end;
  PutBits(RevBits(gLitCode[256], gLitLen[256]), gLitLen[256]);
end;

{ The fixed alphabet expressed as a length table, so it goes out through
  EmitTokens like any other. RFC 1951 s3.2.6. }
procedure LoadFixedTables;
var i: Integer;
begin
  for i := 0 to 143 do gLitLen[i] := 8;
  for i := 144 to 255 do gLitLen[i] := 9;
  for i := 256 to 279 do gLitLen[i] := 7;
  for i := 280 to 287 do gLitLen[i] := 8;   { 287, not 285 -- see DEF_LITLEN_SLOTS }
  BuildHuffCodes(gLitLen, DEF_LITLEN_SLOTS, DEF_MAX_BITS, gLitCode);
  for i := 0 to DEF_MAX_DIST_SY - 1 do
  begin
    gDstLen[i] := 5;
    gDstCode[i] := i;     { 5-bit fixed distance codes ARE their own index }
  end;
end;

{ Build the fitted tables and write the btype=2 header: HLIT, HDIST, HCLEN, the
  code-length code's own lengths in CLCL_ORDER, then the RLE'd lengths. }
procedure EmitDynamicHeader(var numLit, numDist: Integer);
var i, n, sym: Integer;
begin
  BuildHuffLengths(gLitFreq, DEF_MAX_LITLEN, DEF_MAX_BITS, gLitLen);

  { A block of pure literals uses no distance code at all, and an empty distance
    alphabet is not representable -- HDIST counts at least one. Give symbol 0 a
    code nothing references rather than emitting a table a decoder may reject. }
  n := 0;
  for i := 0 to DEF_MAX_DIST_SY - 1 do n := n + gDstFreq[i];
  if n = 0 then gDstFreq[0] := 1;
  BuildHuffLengths(gDstFreq, DEF_MAX_DIST_SY, DEF_MAX_BITS, gDstLen);

  BuildHuffCodes(gLitLen, DEF_MAX_LITLEN, DEF_MAX_BITS, gLitCode);
  BuildHuffCodes(gDstLen, DEF_MAX_DIST_SY, DEF_MAX_BITS, gDstCode);

  numLit := DEF_MAX_LITLEN;
  while (numLit > 257) and (gLitLen[numLit - 1] = 0) do numLit := numLit - 1;
  numDist := DEF_MAX_DIST_SY;
  while (numDist > 1) and (gDstLen[numDist - 1] = 0) do numDist := numDist - 1;

  BuildRleLengths(numLit, numDist);

  for i := 0 to DEF_MAX_CL - 1 do gClFreq[i] := 0;
  for i := 0 to gRleN - 1 do
    gClFreq[gRleSym[i]] := gClFreq[gRleSym[i]] + 1;
  BuildHuffLengths(gClFreq, DEF_MAX_CL, DEF_MAX_CL_BITS, gClLen);
  BuildHuffCodes(gClLen, DEF_MAX_CL, DEF_MAX_CL_BITS, gClCode);

  { HCLEN counts from the END of CLCL_ORDER, so trailing unused entries cost
    nothing. Never below 4, which is the RFC's floor. }
  n := DEF_MAX_CL;
  while (n > 4) and (gClLen[CLCL_ORDER[n - 1]] = 0) do n := n - 1;

  PutBits(numLit - 257, 5);
  PutBits(numDist - 1, 5);
  PutBits(n - 4, 4);
  for i := 0 to n - 1 do
    PutBits(gClLen[CLCL_ORDER[i]], 3);

  for i := 0 to gRleN - 1 do
  begin
    sym := gRleSym[i];
    PutBits(RevBits(gClCode[sym], gClLen[sym]), gClLen[sym]);
    PutBits(gRleXtra[i], gRleBits[i]);
  end;
end;

{ Append one LZ77 token: a literal (dist = 0) or a <length, distance> match.
  Nothing is written to the bit stream here -- see DeflateTokenize for why the
  two are separate. }
procedure PutTok(a, b: Integer);
begin
  gTokA[gTokN] := a;
  gTokB[gTokN] := b;
  gTokN := gTokN + 1;
end;

{ LZ77 over the whole input, producing a TOKEN STREAM rather than bits.

  IT USED TO EMIT DIRECTLY, and separating the two is what lets the encoder
  compare block types: matching is the expensive half and happens once, while
  emitting the same tokens under a fixed table and under a fitted one costs
  almost nothing and answers which is actually smaller.

  LAZY MATCHING (`maxLazy` > 0): having found a match at `pos`, look again at
  pos+1 before committing. If the later match is longer, the byte at `pos` goes
  out as a literal and the longer match wins. It costs one extra search per
  position and is worth several percent on text.

  The `while ins < pos` line is the part that is easy to get wrong: every
  position strictly before `pos` must be in the chains, INCLUDING the ones a
  match jumped over, and they must go in ascending order or the chain stops
  being newest-first. }
procedure DeflateTokenize(maxChain, niceLen, maxLazy: Integer);
var pos, ins, curLen, curDist, prevLen, prevDist, prevPos: Integer;
    havePrev: Boolean;
begin
  pos := 0;
  ins := 0;
  gTokN := 0;
  havePrev := False;
  prevLen := 0; prevDist := 0; prevPos := 0;

  while pos < gSrcLen do
  begin
    while ins < pos do
    begin
      DefInsert(ins);
      ins := ins + 1;
    end;

    DefFindMatch(pos, maxChain, niceLen);
    curLen := gMatchLen;
    curDist := gMatchDist;

    if havePrev then
    begin
      if curLen > prevLen then
      begin
        PutTok(gSrcB[prevPos], 0);
        prevLen := curLen; prevDist := curDist; prevPos := pos;
        pos := pos + 1;
      end
      else
      begin
        PutTok(prevLen, prevDist);
        pos := prevPos + prevLen;
        havePrev := False;
      end;
    end
    else if (curLen >= DEF_MIN_MATCH) and (curLen < maxLazy) then
    begin
      prevLen := curLen; prevDist := curDist; prevPos := pos;
      havePrev := True;
      pos := pos + 1;
    end
    else if curLen >= DEF_MIN_MATCH then
    begin
      PutTok(curLen, curDist);
      pos := pos + curLen;
    end
    else
    begin
      PutTok(gSrcB[pos], 0);
      pos := pos + 1;
    end;
  end;

  { A deferred match with the input exhausted. Unreachable as the bounds stand
    -- deferring needs prevLen >= 3, which puts pos = prevPos + 1 at least two
    bytes short of the end -- but a future bound change must not turn that into
    silently dropped output. }
  if havePrev then
    PutTok(prevLen, prevDist);
end;

{ zlib's own level table, simplified to the three knobs this encoder has. Level
  0 is not here: it means STORED to CPython, and routing it to the stored writer
  is the honest reading rather than "the cheapest compression we do". }
procedure DefLevelConfig(level: Integer; var maxChain, niceLen, maxLazy: Integer);
begin
  case level of
    1: begin maxChain :=    4; niceLen :=   8; maxLazy :=   0; end;
    2: begin maxChain :=    8; niceLen :=  16; maxLazy :=   0; end;
    3: begin maxChain :=   32; niceLen :=  32; maxLazy :=   0; end;
    4: begin maxChain :=   16; niceLen :=  16; maxLazy :=   4; end;
    5: begin maxChain :=   32; niceLen :=  32; maxLazy :=   8; end;
    6: begin maxChain :=  128; niceLen := 128; maxLazy :=  16; end;
    7: begin maxChain :=  256; niceLen := 128; maxLazy :=  32; end;
    8: begin maxChain := 1024; niceLen := 258; maxLazy := 128; end;
  else
    begin maxChain := 4096; niceLen := 258; maxLazy := 258; end;
  end;
end;

{ The end of the block; with more to follow, an empty stored block after it }
procedure EndBlock;
begin
  if gDefMore then PutBits(0, 3);
  FlushBits;
  if gDefMore then
  begin
    DefPutByte(0); DefPutByte(0); DefPutByte(255); DefPutByte(255);
  end;
end;

procedure DeflateZlib(const src: TByteArray; var dst: TByteArray; level: Integer);
var i, cmf, flg, maxChain, niceLen, maxLazy: Integer;
    storedLen, nBlocks, headerEnd, fixedN, dynN, numLit, numDist: Integer;
    ad: LongWord;
begin
  if level < 0 then level := 6;          { -1 is CPython's "default" }
  if level > 9 then level := 9;
  if level = 0 then
  begin
    DeflateZlibStored(src, dst);
    Exit;
  end;

  { COPIED, not aliased. gSrcB is a module global whose storage this procedure
    frees on the way out; pointing it at the caller's array would make that
    cleanup a question about how the dialect refcounts dynamic arrays, and the
    answer would be invisible until it was wrong. One O(n) copy buys the
    question not being asked. }
  gSrcLen := Length(src);
  SetLength(gSrcB, gSrcLen);
  for i := 0 to gSrcLen - 1 do gSrcB[i] := src[i];
  SetLength(gHashHead, DEF_HASH_SIZE);
  for i := 0 to DEF_HASH_SIZE - 1 do gHashHead[i] := -1;
  SetLength(gHashPrev, gSrcLen);
  for i := 0 to gSrcLen - 1 do gHashPrev[i] := -1;

  nBlocks := (gSrcLen + 65534) div 65535;
  if nBlocks = 0 then nBlocks := 1;

  SetLength(gDefDst, 0);
  gDefN := 0; gBitBuf := 0; gBitCnt := 0;

  { CMF/FLG, RFC 1950 s2.2. FLEVEL carries the level band, and FCHECK is then
    chosen so the 16-bit header is a multiple of 31. Worth matching exactly:
    these are the two bytes a reader sees first, and ours now head `78 9c` at the
    default like CPython's rather than `78 01`. }
  cmf := $78;
  if level <= 1 then flg := 0
  else if level <= 5 then flg := 64
  else if level = 6 then flg := 128
  else flg := 192;
  flg := flg + (31 - ((cmf * 256 + flg) mod 31)) mod 31;
  DefPutByte(cmf);
  DefPutByte(flg);

  headerEnd := gDefN;

  SetLength(gTokA, gSrcLen + 1);
  SetLength(gTokB, gSrcLen + 1);
  DefLevelConfig(level, maxChain, niceLen, maxLazy);
  DeflateTokenize(maxChain, niceLen, maxLazy);
  CountTokens;

  { BOTH BLOCK TYPES ARE EMITTED AND THE SMALLER IS KEPT. Fixed wins on short
    input, where a fitted table costs more header than it saves; dynamic wins
    whenever the symbol distribution is skewed, which is most real data. Neither
    is reliably better, so this measures instead of guessing -- and measuring is
    affordable because the matching above already happened and is not redone.

    Fixed goes first so that, if it wins, the buffer only has to be rebuilt once
    rather than the dynamic bytes being stashed somewhere. }
  DefResetTo(headerEnd);
  PutBits(1 - Ord(gDefMore), 1);      { BFINAL = 1: one block for the whole input }
  PutBits(1, 2);      { BTYPE  = 01: fixed Huffman }
  LoadFixedTables;
  EmitTokens;
  EndBlock;
  fixedN := gDefN;

  DefResetTo(headerEnd);
  PutBits(1 - Ord(gDefMore), 1);
  PutBits(2, 2);      { BTYPE = 10: dynamic Huffman }
  EmitDynamicHeader(numLit, numDist);
  EmitTokens;
  EndBlock;
  dynN := gDefN;

  if fixedN <= dynN then
  begin
    DefResetTo(headerEnd);
    PutBits(1 - Ord(gDefMore), 1);
    PutBits(1, 2);
    LoadFixedTables;
    EmitTokens;
    EndBlock;
  end;

  SetLength(gTokA, 0);
  SetLength(gTokB, 0);

  ad := hashing.Adler32(src);   { qualified -- see the note in InflateZlib }
  DefPutByte(Integer((ad shr 24) and $FF));
  DefPutByte(Integer((ad shr 16) and $FF));
  DefPutByte(Integer((ad shr 8) and $FF));
  DefPutByte(Integer(ad and $FF));

  { STORED FALLBACK, and it is not an optimisation -- it is the bound that makes
    this function safe to call on anything. A Huffman block still spends at least
    a bit or so per literal plus a code table, so input with no matches in it
    (already-compressed data, a good PRNG) comes out LARGER than it went in:
    measured here under fixed Huffman, 4096 bytes of LCG output became 4331 and
    256 distinct bytes became 278; dynamic narrows that and does not close it.
    Stored
    blocks cost 5 bytes per 64KB plus the 6-byte wrapper and cannot expand
    beyond that, so taking whichever is smaller caps the worst case instead of
    leaving a caller to discover it. CPython does the same thing, which is why
    its output never blows up either.

    Compared AFTER emitting rather than predicted: the honest comparison is
    against the bytes we actually produced, and a prediction would be a second
    model of this encoder's output that could drift from it. THIS IS THE THIRD
    CANDIDATE, not a special case -- stored, fixed and dynamic are all emitted
    or costed and the smallest wins, so no input can come out worse than the
    best of the three. }
  storedLen := 2 + nBlocks * 5 + gSrcLen + 4;
  if gDefN >= storedLen then
  begin
    SetLength(gDefDst, 0);
    SetLength(gHashHead, 0);
    SetLength(gHashPrev, 0);
    SetLength(gSrcB, 0);
    DeflateZlibStored(src, dst);
    Exit;
  end;

  SetLength(dst, gDefN);
  for i := 0 to gDefN - 1 do
    dst[i] := gDefDst[i];

  SetLength(gDefDst, 0);
  SetLength(gHashHead, 0);
  SetLength(gHashPrev, 0);
  SetLength(gSrcB, 0);
end;


{ ---- Python `zlib` surface ---------------------------------------------------- }

{ bytes (TPyBytes) or a plain string -- an application may hand over either.
  CPython REFUSES a str here; accepting one is deliberate, because NilPy is
  upward compatible with CPython in one direction and accepting what CPython
  rejects is a feature (nilpy-semantics-divergences.md).
  `pyvar_is_objtag` rather than an open-coded `pyvartag(data) = 7`: pylib's own
  comment at the declaration says copying the tag ENCODING into a lib/rtl unit
  makes a second copy that stays wrong when the encoding moves. }
{ MOVED TO pymarshal 2026-09-14, kept as a name so the three call sites below
  read unchanged. The body -- the `is TPyBytes` test that makes
  `zlib.crc32(some_list)` safe, and the deliberate acceptance of a str that
  CPython refuses -- is pymarshal.PyToBytes now, because base64.pas had an
  open-coded second copy and pil.pas would have been the third. }
function PyBytesToArray(const data: Variant): TByteArray;
begin
  Result := PyToBytes(data);
end;

{ The absence test and the reason a default of 0 cannot see its own bug are in
  pymarshal.PyArgInt now -- crc32 below is the worked case and the comment there
  is the one to read. This wrapper stays because both callers want LongWord. }
function ChecksumSeed(const value: Variant; whenAbsent: LongWord): LongWord;
begin
  Result := LongWord(PyArgInt(value, Int64(whenAbsent)));
end;

function crc32(const data: Variant; const value: Variant = 0): Int64;
var crc: LongWord; b: TByteArray; i: Integer;
begin
  b := PyBytesToArray(data);
  { THE CONTINUATION HAS TO UNDO CRC32Final's XOR, and getting this backwards
    produces a checksum that is correct for every ONE-SHOT caller and wrong only
    for a chunked one -- so a `crc32(b'abc')` test cannot see the mistake.
    CRC32Init is $FFFFFFFF and CRC32Final xors with $FFFFFFFF, so the externally
    visible value v corresponds to the internal register v xor $FFFFFFFF. With
    CPython's default v=0 that is exactly CRC32Init, which is the check that the
    two conventions have been lined up rather than merely assumed. }
  crc := ChecksumSeed(value, 0) xor LongWord($FFFFFFFF);
  for i := 0 to Length(b) - 1 do
    crc := CRC32Update(crc, b[i]);
  Result := Int64(CRC32Final(crc));
end;

function adler32(const data: Variant; const value: Variant = 1): Int64;
var a, bsum, v: LongWord; b: TByteArray; i: Integer;
begin
  b := PyBytesToArray(data);
  { Adler32 keeps two accumulators packed as (b shl 16) or a, so a continuation
    unpacks the incoming value rather than reinitialising. CPython's default 1 is
    a=1, b=0 -- hashing.Adler32's own starting state. }
  v    := ChecksumSeed(value, 1);
  a    := v and $FFFF;
  bsum := (v shr 16) and $FFFF;
  for i := 0 to Length(b) - 1 do
  begin
    a    := (a + LongWord(b[i])) mod ADLER_MOD;
    bsum := (bsum + a) mod ADLER_MOD;
  end;
  Result := Int64((bsum shl 16) or a);
end;

{ THIS COMMENT USED TO CONTRAST WITH base64.pas, WHICH RETURNED AnsiString WITH
  A STATED DIVERGENCE. It does not any more -- b64encode/b64decode return
  TPyBytes as of 2026-09-14, for the reason this pair already gave: these values
  feed binary file writes and byte concatenation (`tag + payload`), where a
  string has to survive a round trip through text. Every Python surface in
  lib/rtl that hands back bytes now agrees. }
function ArrayToPyBytes(const a: TByteArray): TPyBytes;
begin
  Result := BytesToPy(a);
end;

{ ---- the incremental inflater ---- }

const
  zsHeader = 0; zsDictId = 1; zsBlock = 2; zsStoredLen = 3; zsStored = 4;
  zsClc = 5; zsLens = 6; zsCodes = 7; zsTrailer = 8; zsDone = 9;
  zwRaw = 0; zwZlib = 1; zwGzip = 2; zwAuto = 3;

procedure ZFail(const msg: AnsiString);
begin
  raise error.Create('Error -3 while decompressing data: ' + msg);
end;

{ False when the lengths describe no code. An incomplete code is only allowed
  as a single code of one bit, and not for the code lengths' own code. }
function ZBuild(var h: TZCodes; const lens: array of Integer; first, n: Integer;
                strict: Boolean): Boolean;
var i, k, l, left, code, idx, r, step, top: Integer;
    offs: array[0..16] of Integer;
begin
  ZBuild := False;
  for i := 0 to 15 do h.count[i] := 0;
  for i := 0 to 1023 do h.fast[i] := 0;
  for i := 0 to n - 1 do Inc(h.count[lens[first + i]]);
  h.count[0] := 0;
  left := 1; top := 0;
  for l := 1 to 15 do
  begin
    left := left * 2 - h.count[l];
    if left < 0 then Exit;
    if h.count[l] > 0 then top := l;
  end;
  if (left > 0) and (top > 0) and (strict or (top > 1)) then Exit;
  if strict and (top = 0) then Exit;
  offs[1] := 0;
  for l := 1 to 15 do offs[l + 1] := offs[l] + h.count[l];
  for i := 0 to n - 1 do
  begin
    l := lens[first + i];
    if l > 0 then begin h.symb[offs[l]] := i; Inc(offs[l]); end;
  end;
  code := 0; idx := 0;
  for l := 1 to 10 do
  begin
    for k := 1 to h.count[l] do
    begin
      r := RevBits(code, l);
      step := 1 shl l;
      while r < 1024 do begin h.fast[r] := (h.symb[idx] shl 4) or l; r := r + step; end;
      Inc(code); Inc(idx);
    end;
    code := code * 2;
  end;
  ZBuild := True;
end;

function ZClone(const a: TByteArray; n: Integer): TByteArray;
var i: Integer; r: TByteArray;
begin
  SetLength(r, n);
  for i := 0 to n - 1 do r[i] := a[i];
  ZClone := r;
end;

constructor TZDecompress.Create(wbits: Integer; const zdict: Variant);
begin
  FWbits := wbits;
  if (wbits <= -8) and (wbits >= -15) then begin FWrap := zwRaw; FState := zsBlock; end
  else if (wbits = 0) or ((wbits >= 8) and (wbits <= 15)) then FWrap := zwZlib
  else if (wbits >= 24) and (wbits <= 31) then FWrap := zwGzip
  else if (wbits >= 40) and (wbits <= 47) then FWrap := zwAuto
  else raise ValueError.Create('Invalid initialization option');
  if wbits > 15 then FWbits := wbits and 15;
  if pyvar_is_objtag(zdict) then
  begin
    FDict := PyBytesToArray(zdict);
    if FWrap = zwRaw then
    begin
      FLen := Length(FDict);
      FOut := ZClone(FDict, FLen);
      FRet := FLen; FSummed := FLen;
    end;
  end;
  unused_data := TPyBytes.Create;
  unconsumed_tail := TPyBytes.Create;
end;

destructor TZDecompress.Destroy;
begin
  PXXObjRelease(Pointer(unused_data));
  PXXObjRelease(Pointer(unconsumed_tail));
  inherited Destroy;
end;

procedure TZDecompress.Fill;
begin
  while (FCnt <= 48) and (FPos < Length(FIn)) do
  begin
    FBits := FBits or (QWord(FIn[FPos]) shl FCnt);
    FCnt := FCnt + 8;
    Inc(FPos);
  end;
end;

{ n bits, or FShort }
function TZDecompress.Take(n: Integer): Integer;
begin
  Take := 0;
  if n > FCnt then begin FShort := True; Exit; end;
  Take := Integer(FBits and ((QWord(1) shl n) - 1));
  FBits := FBits shr n;
  FCnt := FCnt - n;
end;

{ A symbol, or -1 for a code that is none. The bits above FCnt are 0. }
function TZDecompress.Decode(const h: TZCodes): Integer;
var e, l, code, first, index: Integer; b: QWord;
begin
  Decode := -1;
  e := h.fast[Integer(FBits and 1023)];
  l := e and 15;
  if l > 0 then
  begin
    if l > FCnt then begin FShort := True; Exit; end;
    FBits := FBits shr l;
    FCnt := FCnt - l;
    Decode := e shr 4;
    Exit;
  end;
  code := 0; first := 0; index := 0; b := FBits;
  for l := 1 to 15 do
  begin
    if l > FCnt then begin FShort := True; Exit; end;
    code := code or Integer(b and 1);
    b := b shr 1;
    if code - h.count[l] < first then
    begin
      FBits := FBits shr l;
      FCnt := FCnt - l;
      Decode := h.symb[index + code - first];
      Exit;
    end;
    index := index + h.count[l];
    first := (first + h.count[l]) * 2;
    code := code * 2;
  end;
end;

procedure TZDecompress.Put(b: Integer);
begin
  if FLen >= Length(FOut) then SetLength(FOut, FLen * 2 + 1024);
  FOut[FLen] := Byte(b);
  Inc(FLen);
end;

{ zlib: two bytes. gzip: a byte at a time, FHdr says where. }
procedure TZDecompress.Header;
var v, b: Integer;
begin
  if FWrap <> zwGzip then
  begin
    if FCnt < 16 then begin FShort := True; Exit; end;
    v := Integer(FBits and $FFFF);
    if (FWrap = zwAuto) and (v = $8B1F) then begin FWrap := zwGzip; Exit; end;
    FWrap := zwZlib;
    v := Take(16);
    if (((v and 255) * 256 + (v shr 8)) mod 31) <> 0 then ZFail('incorrect header check');
    if (v and 15) <> 8 then ZFail('unknown compression method');
    b := ((v shr 4) and 15) + 8;
    if (b > 15) or ((FWbits <> 0) and (b > FWbits)) then ZFail('invalid window size');
    FSum := 1;
    if (v and $2000) <> 0 then FState := zsDictId else FState := zsBlock;
    Exit;
  end;
  b := Take(8);
  if FShort then Exit;
  { FHdr: 0..9 the fixed part, 10/11 the extra field's length, 12 the field,
    13 the name, 14 the comment, 15/16 the header's checksum }
  if FHdr <= 9 then
  begin
    { the magic number is judged as a whole, and so are method and flags }
    if (FHdr = 0) or (FHdr = 2) then FHdrLeft := b;
    if (FHdr = 1) and ((FHdrLeft <> $1F) or (b <> $8B)) then ZFail('incorrect header check');
    if FHdr = 3 then
    begin
      if FHdrLeft <> 8 then ZFail('unknown compression method');
      if (b and $E0) <> 0 then ZFail('unknown header flags set');
      FFlags := b;
    end;
  end;
  if (FHdr <= 14) and ((FFlags and 2) <> 0) or (FHdr <= 3) then FWant := CRC32Update(FWant, Byte(b));
  case FHdr of
    10: FHdrLeft := b;
    11: FHdrLeft := FHdrLeft + b * 256;
    12: begin Dec(FHdrLeft); if FHdrLeft > 0 then Exit; end;
    13, 14: if b <> 0 then Exit;
    15: if b <> Integer((FWant xor LongWord($FFFFFFFF)) and 255) then ZFail('header crc mismatch');
    16: if b <> Integer(((FWant xor LongWord($FFFFFFFF)) shr 8) and 255) then ZFail('header crc mismatch');
  end;
  Inc(FHdr);
  if (FHdr = 10) and ((FFlags and 4) = 0) then FHdr := 13;
  if (FHdr = 12) and (FHdrLeft = 0) then FHdr := 13;
  if (FHdr = 13) and ((FFlags and 8) = 0) then FHdr := 14;
  if (FHdr = 14) and ((FFlags and 16) = 0) then FHdr := 15;
  if (FHdr = 15) and ((FFlags and 2) = 0) then FHdr := 17;
  if FHdr = 17 then begin FSum := 0; FState := zsBlock; end;
end;

{ A block's header, up to where its data or its codes start }
procedure TZDecompress.Block;
var v: Integer;
begin
  if FState = zsBlock then
  begin
    if FLast then
    begin
      Take(FCnt and 7);
      FHdr := 0; FWant := 0;
      if FWrap = zwRaw then FState := zsDone else FState := zsTrailer;
      Exit;
    end;
    v := Take(3);
    if FShort then Exit;
    FLast := (v and 1) <> 0;
    case v shr 1 of
      0: begin Take(FCnt and 7); FState := zsStoredLen; end;
      1: begin
           for v := 0 to 143 do FLens[v] := 8;
           for v := 144 to 255 do FLens[v] := 9;
           for v := 256 to 279 do FLens[v] := 7;
           for v := 280 to 287 do FLens[v] := 8;
           for v := 288 to 319 do FLens[v] := 5;
           ZBuild(FLit, FLens, 0, 288, False);
           ZBuild(FDst, FLens, 288, 32, False);
           FState := zsCodes;
         end;
      2: begin FIdx := -1; FState := zsClc; end;
    else
      ZFail('invalid block type');
    end;
  end
  else if FState = zsStoredLen then
  begin
    if FCnt < 32 then begin FShort := True; Exit; end;
    FStored := Take(16);
    if Take(16) <> 65535 - FStored then ZFail('invalid stored block lengths');
    FState := zsStored;
  end
  else if FIdx < 0 then
  begin
    v := Take(14);
    if FShort then Exit;
    FNLit := (v and 31) + 257;
    FNDist := ((v shr 5) and 31) + 1;
    FNClc := (v shr 10) + 4;
    if (FNLit > 286) or (FNDist > 30) then ZFail('too many length or distance symbols');
    for v := 0 to 18 do FLens[v] := 0;
    FIdx := 0;
  end
  else if FIdx < FNClc then
  begin
    v := Take(3);
    if FShort then Exit;
    FLens[CLCL_ORDER[FIdx]] := v;
    Inc(FIdx);
  end
  else
  begin
    if not ZBuild(FLit, FLens, 0, 19, True) then ZFail('invalid code lengths set');
    FIdx := 0;
    FState := zsLens;
  end;
end;

{ The code lengths of a dynamic block, a symbol at a time }
procedure TZDecompress.Lengths;
var sym, n, v, cnt: Integer; bits: QWord;
begin
  if FIdx >= FNLit + FNDist then
  begin
    if FLens[256] = 0 then ZFail('invalid code -- missing end-of-block');
    if not ZBuild(FDst, FLens, FNLit, FNDist, False) then ZFail('invalid distances set');
    if not ZBuild(FLit, FLens, 0, FNLit, False) then ZFail('invalid literal/lengths set');
    FState := zsCodes;
    Exit;
  end;
  bits := FBits; cnt := FCnt;
  sym := Decode(FLit);
  if FShort then Exit;
  if sym < 16 then begin FLens[FIdx] := sym; Inc(FIdx); Exit; end;
  v := 0;
  if sym = 16 then
  begin
    n := Take(2) + 3;
    if not FShort then
    begin
      if FIdx = 0 then ZFail('invalid bit length repeat');
      v := FLens[FIdx - 1];
    end;
  end
  else if sym = 17 then n := Take(3) + 3
  else n := Take(7) + 11;
  if FShort then begin FBits := bits; FCnt := cnt; Exit; end;
  if FIdx + n > FNLit + FNDist then ZFail('invalid bit length repeat');
  while n > 0 do begin FLens[FIdx] := v; Inc(FIdx); Dec(n); end;
end;

procedure TZDecompress.Codes(limit: Integer);
var sym, n, d, i, cnt: Integer; bits: QWord;
begin
  while FLen - FRet < limit do
  begin
    Fill;
    bits := FBits; cnt := FCnt;
    sym := Decode(FLit);
    if FShort then Exit;
    if sym < 0 then ZFail('invalid literal/length code');
    if sym < 256 then
    begin
      if FLen >= Length(FOut) then SetLength(FOut, FLen * 2 + 1024);
      FOut[FLen] := Byte(sym);
      Inc(FLen);
      Continue;
    end;
    if sym = 256 then begin FState := zsBlock; Exit; end;
    if sym > 285 then ZFail('invalid literal/length code');
    n := LEN_BASE[sym - 257] + Take(LEN_EXTRA[sym - 257]);
    d := 0;
    if not FShort then
    begin
      sym := Decode(FDst);
      if not FShort then
      begin
        if (sym < 0) or (sym > 29) then ZFail('invalid distance code');
        d := DIST_BASE[sym] + Take(DIST_EXTRA[sym]);
      end;
    end;
    if FShort then begin FBits := bits; FCnt := cnt; Exit; end;
    if d > FLen then ZFail('invalid distance too far back');
    if FLen + n > Length(FOut) then SetLength(FOut, (FLen + n) * 2 + 1024);
    for i := 1 to n do
    begin
      FOut[FLen] := FOut[FLen - d];
      Inc(FLen);
    end;
  end;
end;

{ The checksum and size of what came out since the last time }
procedure TZDecompress.SumUp;
var a, b, c: LongWord; i: Integer;
begin
  if FWrap = zwGzip then
  begin
    c := FSum xor LongWord($FFFFFFFF);
    for i := FSummed to FLen - 1 do c := CRC32Update(c, FOut[i]);
    FSum := c xor LongWord($FFFFFFFF);
  end
  else if FWrap = zwZlib then
  begin
    a := FSum and $FFFF; b := FSum shr 16;
    for i := FSummed to FLen - 1 do
    begin
      a := a + FOut[i];
      if a >= 65521 then a := a - 65521;
      b := b + a;
      if b >= 65521 then b := b - 65521;
    end;
    FSum := (b shl 16) or a;
  end;
  FTotal := FTotal + LongWord(FLen - FSummed);
  FSummed := FLen;
end;

procedure TZDecompress.Trailer;
var b: Integer;
begin
  b := Take(8);
  if FShort then Exit;
  if FWrap = zwZlib then FWant := (FWant shl 8) or LongWord(b)
  else FWant := FWant or (LongWord(b) shl ((FHdr and 3) * 8));
  Inc(FHdr);
  if FHdr = 4 then
  begin
    SumUp;
    if FWant <> FSum then ZFail('incorrect data check');
    FWant := 0;
    if FWrap = zwZlib then FState := zsDone;
  end
  else if FHdr = 8 then
  begin
    if FWant <> FTotal then ZFail('incorrect length check');
    FState := zsDone;
  end;
end;

{ Go on until the input is used up, the stream ends or `limit` bytes wait }
procedure TZDecompress.Run(limit: Integer);
var i: Integer; id: LongWord;
begin
  FShort := False;
  while not FShort and (FState <> zsDone) do
  begin
    { a full output still lets the end of the stream through, as zlib does }
    if (FLen - FRet >= limit) and (FState < zsTrailer) and
       not ((FState = zsBlock) and FLast) then Break;
    Fill;
    case FState of
      zsHeader:
        begin
          if (FHdr = 0) and (FWrap = zwGzip) and (FFlags = 0) then FWant := LongWord($FFFFFFFF);
          Header;
        end;
      zsDictId:
        begin
          if FCnt < 32 then begin FShort := True; Break; end;
          id := 0;
          for i := 1 to 4 do id := (id shl 8) or LongWord(Take(8));
          if Length(FDict) = 0 then
            raise error.Create('Error 2 while decompressing data');
          if id <> hashing.Adler32(FDict) then
            raise error.Create('Error -3 while setting zdict: incorrect data check');
          FLen := Length(FDict);
          FOut := ZClone(FDict, FLen);
          FRet := FLen; FSummed := FLen;
          FState := zsBlock;
        end;
      zsBlock, zsStoredLen, zsClc: Block;
      zsStored:
        begin
          while (FStored > 0) and (FLen - FRet < limit) and (FCnt >= 8) do
          begin
            Put(Take(8));
            Dec(FStored);
            if FCnt < 8 then Fill;
          end;
          if FStored = 0 then FState := zsBlock
          else if FCnt < 8 then FShort := True;
        end;
      zsLens: Lengths;
      zsCodes: Codes(limit);
      zsTrailer: Trailer;
    end;
  end;
end;

function TZDecompress.Collect(limit: Integer): TPyBytes;
var n, i, keep: Integer; part: TByteArray; b: Byte;
begin
  SumUp;
  n := FLen - FRet;
  if n > limit then n := limit;
  SetLength(part, n);
  for i := 0 to n - 1 do part[i] := FOut[FRet + i];
  FRet := FRet + n;
  { only the last 32 KiB can be copied from }
  keep := FRet - 32768;
  if keep > 65536 then
  begin
    for i := keep to FLen - 1 do begin b := FOut[i]; FOut[i - keep] := b; end;
    FLen := FLen - keep; FRet := FRet - keep; FSummed := FSummed - keep;
  end;
  Collect := BytesToPy(part);
end;

function ZRest(const a: TByteArray; from: Integer): TPyBytes;
var i: Integer; r: TByteArray;
begin
  SetLength(r, Length(a) - from);
  for i := from to Length(a) - 1 do r[i - from] := a[i];
  ZRest := BytesToPy(r);
end;

function TZDecompress.decompress(const data: Variant; const max_length: Variant): TPyBytes;
var limit: Integer; m: Int64; old: TPyBytes;
begin
  m := PyArgInt(max_length, 0);
  if m < 0 then raise ValueError.Create('max_length must be non-negative');
  if (m = 0) or (m > $7FFFFFFF) then limit := $7FFFFFFF else limit := Integer(m);
  FIn := PyBytesToArray(data);
  FPos := 0;
  if not Self.eof then Run(limit);
  { whole bytes that were taken and not used go back }
  if (FState = zsDone) or (FLen - FRet >= limit) then
    while (FCnt >= 8) and (FPos > 0) do
    begin
      Dec(FPos);
      FCnt := FCnt - 8;
      FBits := FBits and ((QWord(1) shl FCnt) - 1);
    end;
  Result := Collect(limit);
  old := unconsumed_tail;
  if FState = zsDone then
  begin
    Self.eof := True;
    unconsumed_tail := TPyBytes.Create;
    PXXObjRelease(Pointer(old));
    if FPos < Length(FIn) then
    begin
      old := unused_data;
      unused_data := TPyBytes.Create;
      unused_data.extend(old);
      PXXObjRelease(Pointer(old));
      old := ZRest(FIn, FPos);
      unused_data.extend(old);
      PXXObjRelease(Pointer(old));
    end;
  end
  else
  begin
    unconsumed_tail := ZRest(FIn, FPos);
    PXXObjRelease(Pointer(old));
  end;
  SetLength(FIn, 0);
end;

function TZDecompress.flush(const length: Variant): TPyBytes;
var tail: Variant;
begin
  if pyvartag(length) = 1 then
    if PyArgInt(length, 1) < 0 then raise ValueError.Create('length must be greater than zero');
  tail := unconsumed_tail;
  Result := decompress(tail, 0);
end;

function TZDecompress.copy: TZDecompress;
var r: TZDecompress; none: Variant;
begin
  none := 0;
  if FWrap = zwRaw then r := TZDecompress.Create(-15, none)
  else r := TZDecompress.Create(15, none);
  r.FBits := FBits; r.FCnt := FCnt;
  r.FState := FState; r.FWrap := FWrap; r.FWbits := FWbits;
  r.FHdr := FHdr; r.FHdrLeft := FHdrLeft; r.FFlags := FFlags;
  r.FLast := FLast; r.FStored := FStored;
  r.FNLit := FNLit; r.FNDist := FNDist; r.FNClc := FNClc; r.FIdx := FIdx;
  r.FLens := FLens; r.FLit := FLit; r.FDst := FDst;
  r.FOut := ZClone(FOut, FLen);
  r.FLen := FLen; r.FRet := FRet; r.FSummed := FSummed;
  r.FSum := FSum; r.FTotal := FTotal; r.FWant := FWant;
  r.FDict := FDict;
  r.eof := Self.eof;
  r.unused_data.extend(unused_data);
  r.unconsumed_tail.extend(unconsumed_tail);
  Result := r;
end;

{ ---- the incremental deflater ---- }

const
  ZCHUNK = 262144;

var
  gZLock: Integer;      { the encoder's state is in globals: one caller at a time }

{ src as deflate blocks, without a wrapper. When more follows, they end on a byte
  boundary with an empty stored block, 00 00 FF FF. }
procedure ZBody(const src: TByteArray; level: Integer; last: Boolean; b: TPyBytes);
var enc: TByteArray; i: Integer;
begin
  while __pxxatomic_xchg(@gZLock, 1) <> 0 do ;
  gDefMore := not last;
  DeflateZlib(src, enc, level);
  gDefMore := False;
  i := __pxxatomic_xchg(@gZLock, 0);
  for i := 2 to Length(enc) - 5 do b.append(enc[i]);
end;

constructor TZCompress.Create(level, wbits: Integer; const zdict: Variant);
begin
  if (level < -1) or (level > 9) then raise ValueError.Create('Invalid initialization option');
  FLevel := level;
  FWbits := wbits;
  FDictId := -1;
  if (wbits <= -9) and (wbits >= -15) then FWrap := zwRaw
  else if (wbits >= 8) and (wbits <= 15) then begin FWrap := zwZlib; FSum := 1; end
  else if (wbits >= 25) and (wbits <= 31) then FWrap := zwGzip
  else raise ValueError.Create('Invalid initialization option');
  { nothing is copied from a dictionary, which is allowed; a reader needs its id }
  if pyvar_is_objtag(zdict) then FDictId := hashing.Adler32(PyBytesToArray(zdict));
end;

procedure TZCompress.Head(b: TPyBytes);
var v, i, lv: Integer;
begin
  if FHead then Exit;
  FHead := True;
  lv := FLevel;
  if lv < 0 then lv := 6;
  if FWrap = zwZlib then
  begin
    if lv <= 1 then v := 0 else if lv <= 5 then v := 64 else if lv = 6 then v := 128 else v := 192;
    if FDictId >= 0 then v := v or 32;
    v := v + (31 - ($7800 + v) mod 31) mod 31;
    b.append($78); b.append(v);
    if FDictId >= 0 then
      for i := 3 downto 0 do b.append((FDictId shr (i * 8)) and 255);
  end
  else if FWrap = zwGzip then
  begin
    b.append($1F); b.append($8B); b.append(8);
    for i := 1 to 5 do b.append(0);
    if lv = 9 then b.append(2) else if lv <= 1 then b.append(4) else b.append(0);
    b.append(3);
  end;
end;

procedure TZCompress.Emit(b: TPyBytes; last: Boolean);
var i: Integer; x, y, c: LongWord;
begin
  SetLength(FBuf, FLen);
  if FWrap = zwGzip then
  begin
    c := FSum xor LongWord($FFFFFFFF);
    for i := 0 to FLen - 1 do c := CRC32Update(c, FBuf[i]);
    FSum := c xor LongWord($FFFFFFFF);
  end
  else if FWrap = zwZlib then
  begin
    x := FSum and $FFFF; y := FSum shr 16;
    for i := 0 to FLen - 1 do
    begin
      x := (x + FBuf[i]) mod 65521;
      y := (y + x) mod 65521;
    end;
    FSum := (y shl 16) or x;
  end;
  FTotal := FTotal + LongWord(FLen);
  ZBody(FBuf, FLevel, last, b);
  FLen := 0;
  SetLength(FBuf, 0);
end;

function TZCompress.compress(const data: Variant): TPyBytes;
var src: TByteArray; i: Integer;
begin
  if FDone then raise error.Create('Error -2 while compressing data: inconsistent stream state');
  src := PyBytesToArray(data);
  Result := TPyBytes.Create;
  Head(Result);
  FFlushed := False;
  for i := 0 to Length(src) - 1 do
  begin
    if FLen >= ZCHUNK then Emit(Result, False);
    if FLen >= Length(FBuf) then SetLength(FBuf, FLen * 2 + 256);
    FBuf[FLen] := src[i];
    Inc(FLen);
  end;
end;

function TZCompress.flush(const mode: Variant): TPyBytes;
var m: Int64; i: Integer;
begin
  m := PyArgInt(mode, 4);
  Result := TPyBytes.Create;
  if m = 0 then Exit;
  if (m < 0) or (m > 6) or FDone then
    raise error.Create('Error -2 while flushing: inconsistent stream state');
  Head(Result);
  if m <> 4 then
  begin
    if FLen > 0 then Emit(Result, False)
    else if not FFlushed then
    begin
      { an empty stored block: three bits, the rest of the byte, 00 00 FF FF }
      for i := 0 to 2 do Result.append(0);
      for i := 0 to 1 do Result.append(255);
    end;
    FFlushed := True;
    Exit;
  end;
  Emit(Result, True);
  FDone := True;
  if FWrap = zwZlib then
    for i := 3 downto 0 do Result.append((FSum shr (i * 8)) and 255)
  else if FWrap = zwGzip then
  begin
    for i := 0 to 3 do Result.append((FSum shr (i * 8)) and 255);
    for i := 0 to 3 do Result.append((FTotal shr (i * 8)) and 255);
  end;
end;

function TZCompress.copy: TZCompress;
var r: TZCompress; none: Variant;
begin
  if FDone then raise ValueError.Create('Inconsistent stream state');
  none := 0;
  r := TZCompress.Create(FLevel, FWbits, none);
  r.FBuf := ZClone(FBuf, FLen); r.FLen := FLen;
  r.FHead := FHead; r.FSum := FSum; r.FTotal := FTotal; r.FDictId := FDictId; r.FFlushed := FFlushed;
  Result := r;
end;

function compressobj(const level, method, wbits, memLevel, strategy, zdict: Variant): TZCompress;
begin
  if PyArgInt(method, 8) <> 8 then raise ValueError.Create('Invalid initialization option');
  Result := TZCompress.Create(Integer(PyArgInt(level, -1)), Integer(PyArgInt(wbits, 15)), zdict);
end;

function decompressobj(const wbits, zdict: Variant): TZDecompress;
begin
  Result := TZDecompress.Create(Integer(PyArgInt(wbits, 15)), zdict);
end;

function compress(const data, level, wbits: Variant): TPyBytes;
var c: TZCompress; tail: TPyBytes; lv: Int64; none: Variant;
begin
  lv := PyArgInt(level, -1);
  if (lv < -1) or (lv > 9) then raise error.Create('Bad compression level');
  none := 0;
  c := TZCompress.Create(Integer(lv), Integer(PyArgInt(wbits, 15)), none);
  Result := c.compress(data);
  tail := c.flush(4);
  Result.extend(tail);
  PXXObjRelease(Pointer(tail));
  PXXObjRelease(Pointer(c));
end;

function decompress(const data, wbits, bufsize: Variant): TPyBytes;
var d: TZDecompress; none: Variant; ended: Boolean;
begin
  if PyArgInt(bufsize, 1) <= 0 then raise ValueError.Create('bufsize must be non-zero');
  none := 0;
  d := TZDecompress.Create(Integer(PyArgInt(wbits, 15)), none);
  try
    Result := d.decompress(data, 0);
    ended := d.eof;
  finally
    PXXObjRelease(Pointer(d));
  end;
  if not ended then
  begin
    PXXObjRelease(Pointer(Result));
    raise error.Create('Error -5 while decompressing data: incomplete or truncated stream');
  end;
end;

end.
