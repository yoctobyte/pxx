{ SPDX-License-Identifier: Zlib }
unit mimic_struct;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ Python's `struct` module — fixed-width binary packing and unpacking.

  `import struct` RESOLVES here through the NilPy import resolver's `mimic_`
  fallback, so no file in the tree carries the stdlib's name and `--no-shims`
  can turn the substitution into an error. See devdocs/dev/python-compat-tiers.md.

  WHY A PASCAL SHIM AND NOT A `.py` ONE. The resolver is indifferent — it looks
  for `lib/rtl/mimic_struct.{pas,py}` and does not care which it finds; that
  indifference is what makes this module cheap, and `mimic_bisect` and
  `mimic_copy` next door really are Python. This one cannot be. The entire job
  is reinterpreting bytes as fixed-width numbers, and pure Python can only do
  that by hand-rolling IEEE-754 in the one language that has no way to look at
  a float's bits — which is a numerically delicate 200 lines that would then
  need its own oracle. Pascal does it with a pointer cast.

  The whole of struct is here: every prefix and code, native sizes and alignment
  for `@` and no prefix, range checks, struct.error with CPython's messages.
  Formats are parsed at run time, since `"<%df" % n` is an ordinary one.

  ## `=` IS NOT `<`, AND THAT IS THE WHOLE POINT OF THIS MODULE IN world.py

  world.py's only use of struct is to ask whether the host is little-endian:

      _LE = struct.pack("<h", 1) == struct.pack("=h", 1)

  A shim that treated `=` as `<` would make that comparison a tautology and
  answer "little-endian, never swap" on a big-endian host — then decode every
  terrain file backwards, silently, and only there. So `=`/`@`/no-prefix are
  resolved against the ACTUAL host order, probed at run time by looking at the
  bytes of a Word, and not against an assumption. On x86-64 the two agree and
  this costs nothing; on the aarch64-BE and the s390-shaped targets in the
  cross matrix it is the difference between working and quietly wrong. }

interface

uses sysutils, pylib;     { Exception is pylib's: `raise e` takes no other }

type
  { struct.error. CPython raises it for a bad format and for a length mismatch,
    and real code catches it by name -- so it is a distinct class rather than a
    bare Exception, even though the corpus never catches one. }
  error = class(Exception);

  { Reinterpretation pointers, declared here rather than assumed from the RTL
    so this unit states its own requirements. }
  PS_U8  = ^Byte;
  PS_I16 = ^SmallInt;   PS_U16 = ^Word;
  PS_I32 = ^LongInt;    PS_U32 = ^LongWord;
  PS_I64 = ^Int64;      PS_U64 = ^QWord;
  PS_F32 = ^Single;     PS_F64 = ^Double;

function calcsize(const fmt: AnsiString): Integer;

{ pack(fmt, *args). ONE implementation over a TPyList, plus thin arity
  overloads, because Pascal has no *args and NilPy does not synthesise one.

  Arity is the only thing separating these, which is the safe discriminator —
  bug-n-an-overloaded-constructor-is-picked-by-name-ignoring-argument-type says
  a CONSTRUCTOR overload set is chosen by name and first match; ordinary
  function overloads resolve correctly, and these differ in count anyway. }
function pack(const fmt: AnsiString; const a1: Variant): TPyBytes; overload;
function pack(const fmt: AnsiString; const a1, a2: Variant): TPyBytes; overload;
function pack(const fmt: AnsiString; const a1, a2, a3: Variant): TPyBytes; overload;
function pack(const fmt: AnsiString; const a1, a2, a3, a4: Variant): TPyBytes; overload;
function pack(const fmt: AnsiString;
              const a1, a2, a3, a4, a5: Variant): TPyBytes; overload;
function pack(const fmt: AnsiString;
              const a1, a2, a3, a4, a5, a6: Variant): TPyBytes; overload;
function pack(const fmt: AnsiString;
              const a1, a2, a3, a4, a5, a6, a7: Variant): TPyBytes; overload;
{ 8 to 24: file headers run to about twenty values }
function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8:
              Variant): TPyBytes; overload;
function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9:
              Variant): TPyBytes; overload;
function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10: Variant): TPyBytes; overload;
function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11: Variant): TPyBytes; overload;
function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12: Variant): TPyBytes; overload;
function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13: Variant): TPyBytes; overload;
function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13, a14: Variant): TPyBytes; overload;
function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13, a14, a15: Variant): TPyBytes; overload;
function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13, a14, a15, a16: Variant): TPyBytes; overload;
function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13, a14, a15, a16, a17: Variant): TPyBytes;
              overload;
function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13, a14, a15, a16, a17, a18: Variant): TPyBytes;
              overload;
function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13, a14, a15, a16, a17, a18, a19: Variant):
              TPyBytes; overload;
function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20: Variant):
              TPyBytes; overload;
function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21:
              Variant): TPyBytes; overload;
function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22:
              Variant): TPyBytes; overload;
function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22,
              a23: Variant): TPyBytes; overload;
function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22,
              a23, a24: Variant): TPyBytes; overload;
{ ...and the list form, which is what every overload above funnels into. Public
  because a NilPy program with a run-time-sized argument list can also reach it
  directly, and because `pack` below delegates to it. }
function pack_list(const fmt: AnsiString; args: TPyList): TPyBytes;

{ THE *args ARM, and the reason the ladder above is no longer the whole story.
  `{$PYSTAR}` says: the LAST parameter of the declaration that follows is the
  Python `*args` collector, so `pack(fmt, *values)` packs the starred run into
  it — one call, any length — instead of dispatching on len(values) against one
  rung of the ladder.

  THE LADDER CANNOT DO THIS AT ANY WIDTH, which is why the marker exists rather
  than an eighth overload. lekkerzeilen's gfx.py does
  `struct.pack("<%df" % len(values), *values)` over a whole VERTEX BUFFER, so
  the count is unbounded and a `got 3000 arguments, expected 2 to 2` is the same
  failure however far the rungs go.

  The ladder STAYS and keeps its callers: the promotion to this overload is
  gated on a star element being present, so `pack(fmt, 1.0, 2.0)` resolves
  exactly as before. It also stays because the PINNED compiler ignores
  `{$PYSTAR}` (with a warning) and knows nothing about the promotion — under the
  pin this is just another overload nobody calls, and the ladder is still what
  serves every written-out call. }
{ the format is a str or bytes }
{$PYSTAR}
function pack(const fmt: Variant; args: TPyList): TPyBytes; overload;
{ last: `f = struct.pack` takes the first }
function pack(const fmt: AnsiString): TPyBytes; overload;

{ unpack(fmt, buf) -> tuple. A TPyList tagged PYSEQ_TUPLE: list, tuple and set
  are one class here and the Python type is a runtime tag, so this really is a
  tuple to repr(), type() and isinstance(). }
function unpack(const fmt: AnsiString; b: TPyBytes): TPyList;

{ unpack_from(fmt, buf, offset=0) -> tuple: the format's bytes read AT `offset`,
  and the buffer may be longer than that. A negative offset counts from the end,
  as CPython's does. That Space Program's SPK ephemeris reader is built on it: it
  walks a 32 MB file of fixed-width records with one call per record and never
  slices. The buffer is what `mmap.mmap` hands back, which is a TPyBytes here
  (mimic_mmap), so the one signature serves both. }
function unpack_from(const fmt: AnsiString; buffer: TPyBytes; offset: Integer = 0): TPyList;

{ iter_unpack(fmt, buf): one tuple per record }
function iter_unpack(const fmt: AnsiString; b: TPyBytes): TPyIter;

{ pack_into(fmt, buffer, offset, v1, ...) -- pack() written INTO a bytearray at
  `offset` instead of returned. Same ladder-plus-*args shape as pack, for the
  same reason; each funnels into pack_into_list. A negative offset counts from
  the end, and the three range errors are CPython's words. }
procedure pack_into_list(const fmt: AnsiString; buf: TPyBytes; offset: Integer; args: TPyList);
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1: Variant); overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2: Variant); overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3: Variant); overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4: Variant); overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5: Variant); overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6: Variant); overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7: Variant); overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8: Variant); overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9: Variant);
                    overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10: Variant);
                    overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11:
                    Variant); overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12:
                    Variant); overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13: Variant); overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13, a14: Variant); overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13, a14, a15: Variant); overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13, a14, a15, a16: Variant); overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13, a14, a15, a16, a17: Variant); overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13, a14, a15, a16, a17, a18: Variant); overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13, a14, a15, a16, a17, a18, a19: Variant); overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13, a14, a15, a16, a17, a18, a19, a20: Variant);
                    overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13, a14, a15, a16, a17, a18, a19, a20, a21: Variant);
                    overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13, a14, a15, a16, a17, a18, a19, a20, a21, a22:
                    Variant); overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13, a14, a15, a16, a17, a18, a19, a20, a21, a22, a23:
                    Variant); overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13, a14, a15, a16, a17, a18, a19, a20, a21, a22, a23,
                    a24: Variant); overload;
{$PYSTAR}
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    args: TPyList); overload;
procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer); overload;

type
  { struct.Struct(fmt) -- one format, parsed once and reused.

    CPython's Struct exists for speed: the format is compiled at construction
    instead of at every call. Here it is a convenience with the same SURFACE,
    because the parse is a walk over a five-character string either way -- so
    what a caller can observe is identical, and that is the whole contract.

    `size` is a plain field rather than a re-walk, which is the one place the
    caching is visible: facades.py reads `HEADER.size` twice per file it
    opens, once to size the read and once to check it came back whole.
 }
  Struct = class
  public
    format: AnsiString;
    size: Integer;
    constructor Create(const fmt: AnsiString);
    { The same arity ladder the module-level `pack` carries, and for the same
      reason: this dialect has no *args. Each one funnels into pack_list. }
    function pack(const a1: Variant): TPyBytes; overload;
    function pack(const a1, a2: Variant): TPyBytes; overload;
    function pack(const a1, a2, a3: Variant): TPyBytes; overload;
    function pack(const a1, a2, a3, a4: Variant): TPyBytes; overload;
    function pack(const a1, a2, a3, a4, a5: Variant): TPyBytes; overload;
    function pack(const a1, a2, a3, a4, a5, a6: Variant): TPyBytes; overload;
    function pack(const a1, a2, a3, a4, a5, a6, a7: Variant): TPyBytes; overload;
    function pack(const a1, a2, a3, a4, a5, a6, a7, a8: Variant): TPyBytes;
                  overload;
    function pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9: Variant): TPyBytes;
                  overload;
    function pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10: Variant):
                  TPyBytes; overload;
    function pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11: Variant):
                  TPyBytes; overload;
    function pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12:
                  Variant): TPyBytes; overload;
    function pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13:
                  Variant): TPyBytes; overload;
    function pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13,
                  a14: Variant): TPyBytes; overload;
    function pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13,
                  a14, a15: Variant): TPyBytes; overload;
    function pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13,
                  a14, a15, a16: Variant): TPyBytes; overload;
    function pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13,
                  a14, a15, a16, a17: Variant): TPyBytes; overload;
    function pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13,
                  a14, a15, a16, a17, a18: Variant): TPyBytes; overload;
    function pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13,
                  a14, a15, a16, a17, a18, a19: Variant): TPyBytes; overload;
    function pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13,
                  a14, a15, a16, a17, a18, a19, a20: Variant): TPyBytes;
                  overload;
    function pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13,
                  a14, a15, a16, a17, a18, a19, a20, a21: Variant): TPyBytes;
                  overload;
    function pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13,
                  a14, a15, a16, a17, a18, a19, a20, a21, a22: Variant):
                  TPyBytes; overload;
    function pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13,
                  a14, a15, a16, a17, a18, a19, a20, a21, a22, a23: Variant):
                  TPyBytes; overload;
    function pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13,
                  a14, a15, a16, a17, a18, a19, a20, a21, a22, a23, a24:
                  Variant): TPyBytes; overload;
    { ...and the *args arm, the class twin of the module-level one. See the
      `{$PYSTAR}` note above `pack` in the interface for why the marker exists
      and why the ladder stays beside it. }
    {$PYSTAR}
    function pack(args: TPyList): TPyBytes; overload;
    function pack: TPyBytes; overload;
    function pack_list(args: TPyList): TPyBytes;
    function unpack(b: TPyBytes): TPyList;
    function unpack_from(b: TPyBytes; offset: Integer = 0): TPyList;
    function iter_unpack(b: TPyBytes): TPyIter;
    {$PYSTAR}
    procedure pack_into(buf: TPyBytes; offset: Integer; args: TPyList);
  end;

implementation

{ Host byte order, probed rather than assumed. A `{$IFDEF ENDIAN_LITTLE}` would
  be resolved by the compiler building this unit, which is right for a native
  build and wrong the moment lib/rtl is compiled once and used for a
  cross-target — and this module's whole job is to be correct about byte order. }
function HostIsLE: Boolean;
var w: Word;
begin
  w := 1;
  HostIsLE := PS_U8(@w)^ = 1;
end;

{ What a format code means. K_PAD takes no value; K_STR and K_PSTR take one,
  their count being its length. }
const
  K_PAD = 0; K_INT = 1; K_UINT = 2; K_FLOAT = 3; K_BOOL = 4; K_CHAR = 5;
  K_STR = 6; K_PSTR = 7;

{ Split the prefix off a format: the index of the first code, whether bytes are
  laid down reversed, and whether sizes and alignment are the machine's. }
procedure FmtPrefix(const fmt: AnsiString; var i: Integer; var swap, native: Boolean);
begin
  i := 1;
  swap := False;
  native := True;
  if Length(fmt) = 0 then Exit;
  case fmt[1] of
    '<': begin swap := not HostIsLE; native := False; i := 2; end;
    '>', '!': begin swap := HostIsLE; native := False; i := 2; end;
    '=': begin native := False; i := 2; end;
    '@': i := 2;
  end;
end;

{ The size and kind of a code; False for one that struct does not have. }
function CodeInfo(c: Char; native: Boolean; var size, kind: Integer): Boolean;
begin
  CodeInfo := True;
  size := 1;
  kind := K_INT;
  case c of
    'x': kind := K_PAD;
    'c': kind := K_CHAR;
    's': kind := K_STR;
    'p': kind := K_PSTR;
    '?': kind := K_BOOL;
    'b': ;
    'B': kind := K_UINT;
    'h': size := 2;
    'H': begin size := 2; kind := K_UINT; end;
    'i': size := 4;
    'I': begin size := 4; kind := K_UINT; end;
    'l': if native then size := SizeOf(Pointer) else size := 4;
    'L': begin if native then size := SizeOf(Pointer) else size := 4; kind := K_UINT; end;
    'q': size := 8;
    'Q': begin size := 8; kind := K_UINT; end;
    'n': begin size := SizeOf(Pointer); CodeInfo := native; end;
    'N', 'P': begin size := SizeOf(Pointer); kind := K_UINT; CodeInfo := native; end;
    'e': begin size := 2; kind := K_FLOAT; end;
    'f': begin size := 4; kind := K_FLOAT; end;
    'd': begin size := 8; kind := K_FLOAT; end;
  else
    CodeInfo := False;
  end;
end;

{ The next item of a format: its code, count (1 when none is written), size and
  kind; off moves to where it starts. False at the end. }
function NextItem(const fmt: AnsiString; native: Boolean; var i, off: Integer;
                  var code: Char; var count, size, kind: Integer): Boolean;
var d: Int64; al: Integer;
begin
  NextItem := False;
  while (i <= Length(fmt)) and ((fmt[i] = ' ') or ((fmt[i] >= #9) and (fmt[i] <= #13))) do Inc(i);
  if i > Length(fmt) then Exit;
  count := 1;
  if (fmt[i] >= '0') and (fmt[i] <= '9') then
  begin
    d := 0;
    while (i <= Length(fmt)) and (fmt[i] >= '0') and (fmt[i] <= '9') do
    begin
      d := d * 10 + (Ord(fmt[i]) - Ord('0'));
      if d > MaxInt then raise error.Create('total struct size too long');
      Inc(i);
    end;
    if i > Length(fmt) then
      raise error.Create('repeat count given without format specifier');
    count := d;
  end;
  code := fmt[i];
  Inc(i);
  if not CodeInfo(code, native, size, kind) then
    raise error.Create('bad char in struct format');
  if native and (size > 1) then
  begin
    al := size;
    {$ifdef CPUI386} if al > 4 then al := 4; {$endif}
    off := (off + al - 1) div al * al;
  end;
  if Int64(off) + Int64(count) * size > MaxInt then
    raise error.Create('total struct size too long');
  NextItem := True;
end;

{ The bytes a format takes, and how many values. }
function Measure(const fmt: AnsiString; var items: Integer): Integer;
var i, off, cnt, sz, kind: Integer; swap, native: Boolean; c: Char;
begin
  FmtPrefix(fmt, i, swap, native);
  off := 0;
  items := 0;
  c := ' '; cnt := 0; sz := 0; kind := 0;
  while NextItem(fmt, native, i, off, c, cnt, sz, kind) do
  begin
    off := off + sz * cnt;
    if (kind = K_STR) or (kind = K_PSTR) then Inc(items)
    else if kind <> K_PAD then items := items + cnt;
  end;
  Measure := off;
end;

function calcsize(const fmt: AnsiString): Integer;
var n: Integer;
begin
  calcsize := Measure(fmt, n);
end;

{ Copy sz bytes, reversed when the format's byte order is not the host's. }
procedure CopyBytes(dst, src: PS_U8; sz: Integer; swap: Boolean);
var k: Integer;
begin
  if swap then
    for k := 0 to sz - 1 do
      PS_U8(NativeInt(dst) + k)^ := PS_U8(NativeInt(src) + (sz - 1 - k))^
  else
    for k := 0 to sz - 1 do
      PS_U8(NativeInt(dst) + k)^ := PS_U8(NativeInt(src) + k)^;
end;

function TwoTo64: Variant;
begin
  TwoTo64 := pyint_parse_v('18446744073709551616', 10);
end;

procedure IntRange(c: Char; sz: Integer; sgn: Boolean);
var lo, hi: AnsiString;
begin
  lo := '0';
  case sz of
    1: if sgn then begin lo := '-128'; hi := '127'; end else hi := '255';
    2: if sgn then begin lo := '-32768'; hi := '32767'; end else hi := '65535';
    4: if sgn then begin lo := '-2147483648'; hi := '2147483647'; end else hi := '4294967295';
  else
    if sgn then begin lo := '-9223372036854775808'; hi := '9223372036854775807'; end
    else hi := '18446744073709551615';
  end;
  raise error.Create('''' + c + ''' format requires ' + lo + ' <= number <= ' + hi);
end;

{ The bits of v as an integer of sz bytes. }
function IntBits(const v: Variant; c: Char; sz: Integer; sgn: Boolean): Int64;
var iv, lim: Int64; t: Variant;
begin
  if pyvartag(v) = 8193 then
  begin
    if sgn or (sz < 8) or not pygt_v(v, pyvar_of_int(0)) then IntRange(c, sz, sgn);
    t := pysub_v(v, TwoTo64);
    if not pygt_v(pyvar_of_int(0), t) then IntRange(c, sz, sgn);
    IntBits := pyvar_to_int(t);
    Exit;
  end;
  if pyvartag(v) = 7 then
  begin
    if not PyUserObjNoArgDunder(TObject(pyvarobj(v)), '__index__', t) then
      raise error.Create('required argument is not an integer');
    IntBits := IntBits(t, c, sz, sgn);
    Exit;
  end;
  if not (pyvartag(v) in [1, 2, 4]) then
    raise error.Create('required argument is not an integer');
  iv := pyvar_to_int(v);
  if sz = 8 then
  begin
    if (iv < 0) and not sgn then IntRange(c, sz, sgn);
  end
  else if sgn then
  begin
    lim := Int64(1) shl (sz * 8 - 1);
    if (iv < -lim) or (iv >= lim) then IntRange(c, sz, sgn);
  end
  else if (iv < 0) or (iv >= Int64(1) shl (sz * 8)) then IntRange(c, sz, sgn);
  IntBits := iv;
end;

{ A double as a half float, rounded to even. }
function HalfBits(d: Double): Word;
var b, m, rest, half: Int64; e, sh, h, s: Integer;
begin
  b := PS_I64(@d)^;
  s := 0;
  if b < 0 then s := $8000;
  e := Integer((b shr 52) and $7FF);
  m := b and $FFFFFFFFFFFFF;
  if e = $7FF then
  begin
    if m <> 0 then HalfBits := s or $7E00 else HalfBits := s or $7C00;
    Exit;
  end;
  e := e - 1023;
  if e < -25 then begin HalfBits := s; Exit; end;
  if e < -14 then
  begin
    m := m or (Int64(1) shl 52);
    sh := 28 - e;
    h := 0;
  end
  else
  begin
    if e > 15 then raise OverflowError.Create('float too large to pack with e format');
    sh := 42;
    h := (e + 15) shl 10;
  end;
  h := h + Integer(m shr sh);
  rest := m and ((Int64(1) shl sh) - 1);
  half := Int64(1) shl (sh - 1);
  if (rest > half) or ((rest = half) and Odd(h)) then Inc(h);
  if h >= $7C00 then raise OverflowError.Create('float too large to pack with e format');
  HalfBits := s or h;
end;

function HalfValue(w: Word): Double;
var e, m: Integer; r: Double; b: Int64;
begin
  e := (w shr 10) and 31;
  m := w and 1023;
  if e = 31 then
  begin
    b := Int64($7FF) shl 52;
    if m <> 0 then b := b or (Int64(m) shl 42);
    r := PS_F64(@b)^;
  end
  else if e = 0 then r := m / 16777216.0
  else
  begin
    b := (Int64(e + 1008) shl 52) or (Int64(m) shl 42);
    r := PS_F64(@b)^;
  end;
  if w >= $8000 then r := -r;
  HalfValue := r;
end;

procedure PutFloat(p: PS_U8; const v: Variant; sz: Integer; swap: Boolean);
var d: Double; f: Single; w: Word;
begin
  if not (pyvartag(v) in [1, 2, 3, 4, 7]) and (pyvartag(v) <> 8193) then
    raise error.Create('required argument is not a float');
  d := pyvar_to_float(v);
  if sz = 8 then CopyBytes(p, PS_U8(@d), 8, swap)
  else if sz = 4 then
  begin
    { the first double that rounds past the largest single; infinity passes }
    if (Abs(d) >= 3.4028235677973366e38) and (Abs(d) <= 1.7976931348623157e308) then
      raise OverflowError.Create('float too large to pack with f format');
    f := d;
    CopyBytes(p, PS_U8(@f), 4, swap);
  end
  else
  begin
    w := HalfBits(d);
    CopyBytes(p, PS_U8(@w), 2, swap);
  end;
end;

{ The bytes object a value is, or nil. }
function BytesArg(const v: Variant): TPyBytes;
begin
  BytesArg := nil;
  if pyvartag(v) <> 7 then Exit;
  if (pyvarobj(v) <> nil) and (TObject(pyvarobj(v)) is TPyBytes) then
    BytesArg := TPyBytes(pyvarobj(v));
end;

function PackNamed(const who, fmt: AnsiString; args: TPyList): TPyBytes;
var i, off, cnt, sz, kind, k, ai, items, total: Integer;
    swap, native: Boolean;
    c: Char;
    iv: Int64; i16: SmallInt; i32: LongInt;
    outp, p: PS_U8;
    res, sb: TPyBytes;
begin
  total := Measure(fmt, items);
  if items <> len(args) then
    raise error.Create(who + ' expected ' + IntToStr(items) + ' items for packing (got '
                       + IntToStr(len(args)) + ')');
  res := TPyBytes.Create(total);
  outp := PS_U8(res.FData);
  FmtPrefix(fmt, i, swap, native);
  off := 0;
  ai := 0;
  c := ' '; cnt := 0; sz := 0; kind := 0;
  try
    while NextItem(fmt, native, i, off, c, cnt, sz, kind) do
    begin
      p := PS_U8(NativeInt(outp) + off);
      off := off + sz * cnt;
      if kind = K_PAD then Continue;
      if (kind = K_STR) or (kind = K_PSTR) then
      begin
        sb := BytesArg(args.at(ai));
        Inc(ai);
        if sb = nil then
          raise error.Create('argument for ''' + c + ''' must be a bytes object');
        k := sb.FLen;
        if kind = K_PSTR then
        begin
          if cnt = 0 then Continue;
          if k > cnt - 1 then k := cnt - 1;
          if k > 0 then Move(sb.FData^, PS_U8(NativeInt(p) + 1)^, k);
          if k > 255 then k := 255;
          p^ := Byte(k);
        end
        else
        begin
          if k > cnt then k := cnt;
          if k > 0 then Move(sb.FData^, p^, k);
        end;
        Continue;
      end;
      for k := 1 to cnt do
      begin
        case kind of
          K_FLOAT: PutFloat(p, args.at(ai), sz, swap);
          K_BOOL: p^ := Ord(pyvar_to_bool(args.at(ai)));
          K_CHAR:
            begin
              sb := BytesArg(args.at(ai));
              if (sb = nil) or (sb.FLen <> 1) then
                raise error.Create('char format requires a bytes object of length 1');
              p^ := PS_U8(sb.FData)^;
            end;
        else
          iv := IntBits(args.at(ai), c, sz, kind = K_INT);
          case sz of
            1: p^ := Byte(iv and $FF);
            2: begin i16 := SmallInt(iv); CopyBytes(p, PS_U8(@i16), 2, swap); end;
            4: begin i32 := LongInt(iv); CopyBytes(p, PS_U8(@i32), 4, swap); end;
          else CopyBytes(p, PS_U8(@iv), 8, swap);
          end;
        end;
        p := PS_U8(NativeInt(p) + sz);
        Inc(ai);
      end;
    end;
  except
    PXXObjRelease(Pointer(res));
    raise;
  end;
  PackNamed := res;
end;

function pack_list(const fmt: AnsiString; args: TPyList): TPyBytes;
begin
  pack_list := PackNamed('pack', fmt, args);
end;

function pack(const fmt: AnsiString): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  pack := pack_list(fmt, l);
  PXXObjRelease(Pointer(l));
end;

{ The `*args` arm — see the `{$PYSTAR}` note in the interface. A straight
  delegation: the collector IS the argument list pack_list already takes. }
function pack(const fmt: Variant; args: TPyList): TPyBytes;
begin
  if pyvartag(fmt) = 7 then
    if TObject(pyvarobj(fmt)) is TPyBytes then
    begin
      pack := pack_list(TPyBytes(pyvarobj(fmt)).decode, args);
      Exit;
    end;
  pack := pack_list(pystr_of(fmt), args);
end;

function pack(const fmt: AnsiString; const a1: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create; l.append(a1); pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));   { the ladder's own list }
end;

function pack(const fmt: AnsiString; const a1, a2: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create; l.append(a1); l.append(a2);
  pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));   { the ladder's own list }
end;

function pack(const fmt: AnsiString; const a1, a2, a3: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create; l.append(a1); l.append(a2); l.append(a3);
  pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));   { the ladder's own list }
end;

function pack(const fmt: AnsiString; const a1, a2, a3, a4: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create; l.append(a1); l.append(a2); l.append(a3); l.append(a4);
  pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));   { the ladder's own list }
end;

function pack(const fmt: AnsiString;
              const a1, a2, a3, a4, a5: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));   { the ladder's own list }
end;

function pack(const fmt: AnsiString;
              const a1, a2, a3, a4, a5, a6: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3);
  l.append(a4); l.append(a5); l.append(a6);
  pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));   { the ladder's own list }
end;

function pack(const fmt: AnsiString;
              const a1, a2, a3, a4, a5, a6, a7: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4);
  l.append(a5); l.append(a6); l.append(a7);
  pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));   { the ladder's own list }
end;

function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8:
              Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8);
  pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));
end;

function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9:
              Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9);
  pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));
end;

function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));
end;

function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11);
  pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));
end;

function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12);
  pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));
end;

function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13);
  pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));
end;

function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13, a14: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14);
  pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));
end;

function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13, a14, a15: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));
end;

function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13, a14, a15, a16: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16);
  pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));
end;

function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13, a14, a15, a16, a17: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17);
  pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));
end;

function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13, a14, a15, a16, a17, a18: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17); l.append(a18);
  pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));
end;

function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13, a14, a15, a16, a17, a18, a19: Variant):
              TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17); l.append(a18); l.append(a19);
  pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));
end;

function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20: Variant):
              TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17); l.append(a18); l.append(a19); l.append(a20);
  pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));
end;

function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21:
              Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17); l.append(a18); l.append(a19); l.append(a20);
  l.append(a21);
  pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));
end;

function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22:
              Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17); l.append(a18); l.append(a19); l.append(a20);
  l.append(a21); l.append(a22);
  pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));
end;

function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22,
              a23: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17); l.append(a18); l.append(a19); l.append(a20);
  l.append(a21); l.append(a22); l.append(a23);
  pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));
end;

function pack(const fmt: AnsiString; const a1, a2, a3, a4, a5, a6, a7, a8, a9,
              a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22,
              a23, a24: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17); l.append(a18); l.append(a19); l.append(a20);
  l.append(a21); l.append(a22); l.append(a23); l.append(a24);
  pack := pack_list(fmt, l); PXXObjRelease(Pointer(l));
end;

{ The items of fmt read from b at byte base, as a tuple. The caller has checked
  that they fit. }
function DecodeAt(const fmt: AnsiString; b: TPyBytes; base: Integer): TPyList;
var i, off, cnt, sz, kind, k: Integer;
    swap, native: Boolean;
    c: Char;
    f32: Single; f64: Double;
    i16: SmallInt; u16: Word;
    i32: LongInt; u32: LongWord;
    i64: Int64;
    p: PS_U8;
    res: TPyList;
    sb: TPyBytes;
    t: Variant;
begin
  res := TPyList.Create;
  res.FKind := PYSEQ_TUPLE;
  FmtPrefix(fmt, i, swap, native);
  off := 0;
  c := ' '; cnt := 0; sz := 0; kind := 0;
  while NextItem(fmt, native, i, off, c, cnt, sz, kind) do
  begin
    p := PS_U8(NativeInt(b.FData) + base + off);
    off := off + sz * cnt;
    if kind = K_PAD then Continue;
    if (kind = K_STR) or (kind = K_PSTR) then
    begin
      k := cnt;
      if (kind = K_PSTR) and (cnt > 0) then
      begin
        k := p^;
        if k >= cnt then k := cnt - 1;
        p := PS_U8(NativeInt(p) + 1);
      end;
      sb := TPyBytes.Create(k);
      if k > 0 then Move(p^, sb.FData^, k);
      sb.FLen := k;
      res.append(sb);
      PXXObjRelease(Pointer(sb));   { the list holds it now }
      Continue;
    end;
    for k := 1 to cnt do
    begin
      case kind of
        K_FLOAT:
          case sz of
            4: begin CopyBytes(PS_U8(@f32), p, 4, swap); res.append(Double(f32)); end;
            8: begin CopyBytes(PS_U8(@f64), p, 8, swap); res.append(f64); end;
          else CopyBytes(PS_U8(@u16), p, 2, swap); f64 := HalfValue(u16); res.append(f64);
          end;
        K_BOOL: res.append(pyvar_of_bool(p^ <> 0));
        K_CHAR:
          begin
            sb := TPyBytes.Create(1);
            PS_U8(sb.FData)^ := p^;
            res.append(sb);
            PXXObjRelease(Pointer(sb));
          end;
        K_INT:
          case sz of
            1: res.append(Int64(ShortInt(p^)));
            2: begin CopyBytes(PS_U8(@i16), p, 2, swap); res.append(Int64(i16)); end;
            4: begin CopyBytes(PS_U8(@i32), p, 4, swap); res.append(Int64(i32)); end;
          else CopyBytes(PS_U8(@i64), p, 8, swap); res.append(i64);
          end;
      else
        case sz of
          1: res.append(Int64(p^));
          2: begin CopyBytes(PS_U8(@u16), p, 2, swap); res.append(Int64(u16)); end;
          4: begin CopyBytes(PS_U8(@u32), p, 4, swap); res.append(Int64(u32)); end;
        else
          CopyBytes(PS_U8(@i64), p, 8, swap);
          if i64 >= 0 then res.append(i64)
          else
          begin
            t := pyadd_v(pyvar_of_int(i64), TwoTo64);
            res.append(t);
          end;
        end;
      end;
      p := PS_U8(NativeInt(p) + sz);
    end;
  end;
  DecodeAt := res;
end;

{ Every record of a buffer, as a list of tuples. }
function DecodeAll(const fmt: AnsiString; b: TPyBytes): TPyList;
var need, at: Integer; t, res: TPyList;
begin
  need := calcsize(fmt);
  if need = 0 then
    raise error.Create('cannot iteratively unpack with a struct of length 0');
  if b.FLen mod need <> 0 then
    raise error.Create('iterative unpacking requires a buffer of a multiple of '
                       + IntToStr(need) + ' bytes');
  res := TPyList.Create;
  at := 0;
  while at < b.FLen do
  begin
    t := DecodeAt(fmt, b, at);
    res.append(t);
    PXXObjRelease(Pointer(t));
    at := at + need;
  end;
  DecodeAll := res;
end;

function unpack(const fmt: AnsiString; b: TPyBytes): TPyList;
var need: Integer;
begin
  need := calcsize(fmt);
  if b.FLen <> need then
    raise error.Create('unpack requires a buffer of ' + IntToStr(need)
                       + ' bytes');
  unpack := DecodeAt(fmt, b, 0);
end;

procedure pack_into_list(const fmt: AnsiString; buf: TPyBytes; offset: Integer; args: TPyList);
var raw: TPyBytes; need, at: Integer;
begin
  need := calcsize(fmt);
  at := offset;
  if at < 0 then
  begin
    if at + buf.FLen < 0 then
      raise error.Create('offset ' + IntToStr(offset) + ' out of range for '
                         + IntToStr(buf.FLen) + '-byte buffer');
    at := at + buf.FLen;
    if at + need > buf.FLen then
      raise error.Create('no space to pack ' + IntToStr(need)
                         + ' bytes at offset ' + IntToStr(offset));
  end
  else if at + need > buf.FLen then
    raise error.Create('pack_into requires a buffer of at least '
                       + IntToStr(at + need) + ' bytes for packing '
                       + IntToStr(need) + ' bytes at offset ' + IntToStr(at)
                       + ' (actual buffer size is ' + IntToStr(buf.FLen) + ')');
  raw := PackNamed('pack_into', fmt, args);
  if need > 0 then Move(raw.FData^, (PByte(buf.FData) + at)^, need);
  PXXObjRelease(Pointer(raw));
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer);
var l: TPyList;
begin
  l := TPyList.Create;
  pack_into_list(fmt, buf, offset, l);
  PXXObjRelease(Pointer(l));
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1: Variant);
var l: TPyList;
begin
  l := TPyList.Create; l.append(a1);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));   { the ladder's own list }
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2: Variant);
var l: TPyList;
begin
  l := TPyList.Create; l.append(a1); l.append(a2);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));   { the ladder's own list }
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3: Variant);
var l: TPyList;
begin
  l := TPyList.Create; l.append(a1); l.append(a2); l.append(a3);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));   { the ladder's own list }
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4: Variant);
var l: TPyList;
begin
  l := TPyList.Create; l.append(a1); l.append(a2); l.append(a3); l.append(a4);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));   { the ladder's own list }
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5: Variant);
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6: Variant);
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7: Variant);
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8: Variant);
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9: Variant);
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10: Variant);
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11:
                    Variant);
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12:
                    Variant);
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13: Variant);
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13, a14: Variant);
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13, a14, a15: Variant);
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13, a14, a15, a16: Variant);
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13, a14, a15, a16, a17: Variant);
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13, a14, a15, a16, a17, a18: Variant);
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17); l.append(a18);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13, a14, a15, a16, a17, a18, a19: Variant);
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17); l.append(a18); l.append(a19);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13, a14, a15, a16, a17, a18, a19, a20: Variant);
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17); l.append(a18); l.append(a19); l.append(a20);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13, a14, a15, a16, a17, a18, a19, a20, a21: Variant);
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17); l.append(a18); l.append(a19); l.append(a20);
  l.append(a21);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13, a14, a15, a16, a17, a18, a19, a20, a21, a22:
                    Variant);
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17); l.append(a18); l.append(a19); l.append(a20);
  l.append(a21); l.append(a22);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13, a14, a15, a16, a17, a18, a19, a20, a21, a22, a23:
                    Variant);
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17); l.append(a18); l.append(a19); l.append(a20);
  l.append(a21); l.append(a22); l.append(a23);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                    a13, a14, a15, a16, a17, a18, a19, a20, a21, a22, a23,
                    a24: Variant);
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17); l.append(a18); l.append(a19); l.append(a20);
  l.append(a21); l.append(a22); l.append(a23); l.append(a24);
  pack_into_list(fmt, buf, offset, l); PXXObjRelease(Pointer(l));
end;

procedure pack_into(const fmt: AnsiString; buf: TPyBytes; offset: Integer;
                    args: TPyList);
begin
  pack_into_list(fmt, buf, offset, args);
end;

{ CPython's three messages, word for word: a negative offset past the start, a
  negative offset whose item runs off the end, and a non-negative one that does. }
function unpack_from(const fmt: AnsiString; buffer: TPyBytes; offset: Integer = 0): TPyList;
var need, at: Integer;
begin
  need := calcsize(fmt);
  at := offset;
  if at < 0 then
  begin
    if at + buffer.FLen < 0 then
      raise error.Create('offset ' + IntToStr(offset) + ' out of range for '
                         + IntToStr(buffer.FLen) + '-byte buffer');
    at := at + buffer.FLen;
    if at + need > buffer.FLen then
      raise error.Create('not enough data to unpack ' + IntToStr(need)
                         + ' bytes at offset ' + IntToStr(offset));
  end
  else if at + need > buffer.FLen then
    raise error.Create('unpack_from requires a buffer of at least '
                       + IntToStr(at + need) + ' bytes for unpacking '
                       + IntToStr(need) + ' bytes at offset ' + IntToStr(at)
                       + ' (actual buffer size is ' + IntToStr(buffer.FLen) + ')');
  unpack_from := DecodeAt(fmt, buffer, at);
end;

{ ------------------------------------------------------------- Struct ---- }

{ The class methods are named `pack`, `pack_list` and `unpack` -- the Python
  spelling -- and so are the unit-level functions they delegate to. A method
  name hides the unit-level one throughout the method body, so calling
  `pack_list(format, l)` from inside Struct.pack would be an arity error
  against the METHOD rather than a call to the function. These two aliases sit
  at unit level, where only the functions are in scope, and are the whole of
  the indirection. }
function iter_unpack(const fmt: AnsiString; b: TPyBytes): TPyIter;
var l: TPyList;
begin
  l := DecodeAll(fmt, b);
  iter_unpack := pyiter_of_list(l);
  PXXObjRelease(Pointer(l));
end;

function StructIter(const fmt: AnsiString; b: TPyBytes): TPyIter;
begin
  StructIter := iter_unpack(fmt, b);
end;

function StructPackList(const fmt: AnsiString; args: TPyList): TPyBytes;
begin
  StructPackList := pack_list(fmt, args);
end;

function StructUnpack(const fmt: AnsiString; b: TPyBytes): TPyList;
begin
  StructUnpack := unpack(fmt, b);
end;

function StructUnpackFrom(const fmt: AnsiString; b: TPyBytes; offset: Integer): TPyList;
begin
  StructUnpackFrom := unpack_from(fmt, b, offset);
end;

constructor Struct.Create(const fmt: AnsiString);
begin
  inherited Create;
  { calcsize RAISES on a bad code, which is what CPython does at construction
    too -- `struct.Struct("<z")` is an error there and then, not at the first
    pack. So the size computation doubles as the format check and there is no
    second validator to drift from this one. }
  format := fmt;
  size := calcsize(fmt);
end;

{ The *args arm — the collector IS the argument list pack_list already takes. }
function Struct.pack(args: TPyList): TPyBytes;
begin
  pack := pack_list(args);
end;

function Struct.pack_list(args: TPyList): TPyBytes;
begin
  Result := StructPackList(format, args);
end;

function Struct.unpack(b: TPyBytes): TPyList;
begin
  Result := StructUnpack(format, b);
end;

function Struct.unpack_from(b: TPyBytes; offset: Integer = 0): TPyList;
begin
  Result := StructUnpackFrom(format, b, offset);
end;

function Struct.iter_unpack(b: TPyBytes): TPyIter;
begin
  Result := StructIter(format, b);
end;

procedure Struct.pack_into(buf: TPyBytes; offset: Integer; args: TPyList);
begin
  pack_into_list(format, buf, offset, args);
end;

function Struct.pack: TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  Result := StructPackList(format, l);
  PXXObjRelease(Pointer(l));
end;

function Struct.pack(const a1: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create; l.append(a1); Result := StructPackList(format, l); PXXObjRelease(Pointer(l));   { the ladder's own list }
end;

function Struct.pack(const a1, a2: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create; l.append(a1); l.append(a2);
  Result := StructPackList(format, l); PXXObjRelease(Pointer(l));   { the ladder's own list }
end;

function Struct.pack(const a1, a2, a3: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create; l.append(a1); l.append(a2); l.append(a3);
  Result := StructPackList(format, l); PXXObjRelease(Pointer(l));   { the ladder's own list }
end;

function Struct.pack(const a1, a2, a3, a4: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create; l.append(a1); l.append(a2); l.append(a3); l.append(a4);
  Result := StructPackList(format, l); PXXObjRelease(Pointer(l));   { the ladder's own list }
end;

function Struct.pack(const a1, a2, a3, a4, a5: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  Result := StructPackList(format, l); PXXObjRelease(Pointer(l));   { the ladder's own list }
end;

function Struct.pack(const a1, a2, a3, a4, a5, a6: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3);
  l.append(a4); l.append(a5); l.append(a6);
  Result := StructPackList(format, l); PXXObjRelease(Pointer(l));   { the ladder's own list }
end;

function Struct.pack(const a1, a2, a3, a4, a5, a6, a7: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4);
  l.append(a5); l.append(a6); l.append(a7);
  Result := StructPackList(format, l); PXXObjRelease(Pointer(l));   { the ladder's own list }
end;

function Struct.pack(const a1, a2, a3, a4, a5, a6, a7, a8: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8);
  Result := StructPackList(format, l); PXXObjRelease(Pointer(l));
end;

function Struct.pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9: Variant):
                     TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9);
  Result := StructPackList(format, l); PXXObjRelease(Pointer(l));
end;

function Struct.pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10: Variant):
                     TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  Result := StructPackList(format, l); PXXObjRelease(Pointer(l));
end;

function Struct.pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11:
                     Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11);
  Result := StructPackList(format, l); PXXObjRelease(Pointer(l));
end;

function Struct.pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12:
                     Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12);
  Result := StructPackList(format, l); PXXObjRelease(Pointer(l));
end;

function Struct.pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                     a13: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13);
  Result := StructPackList(format, l); PXXObjRelease(Pointer(l));
end;

function Struct.pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                     a13, a14: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14);
  Result := StructPackList(format, l); PXXObjRelease(Pointer(l));
end;

function Struct.pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                     a13, a14, a15: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  Result := StructPackList(format, l); PXXObjRelease(Pointer(l));
end;

function Struct.pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                     a13, a14, a15, a16: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16);
  Result := StructPackList(format, l); PXXObjRelease(Pointer(l));
end;

function Struct.pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                     a13, a14, a15, a16, a17: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17);
  Result := StructPackList(format, l); PXXObjRelease(Pointer(l));
end;

function Struct.pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                     a13, a14, a15, a16, a17, a18: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17); l.append(a18);
  Result := StructPackList(format, l); PXXObjRelease(Pointer(l));
end;

function Struct.pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                     a13, a14, a15, a16, a17, a18, a19: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17); l.append(a18); l.append(a19);
  Result := StructPackList(format, l); PXXObjRelease(Pointer(l));
end;

function Struct.pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                     a13, a14, a15, a16, a17, a18, a19, a20: Variant):
                     TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17); l.append(a18); l.append(a19); l.append(a20);
  Result := StructPackList(format, l); PXXObjRelease(Pointer(l));
end;

function Struct.pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                     a13, a14, a15, a16, a17, a18, a19, a20, a21: Variant):
                     TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17); l.append(a18); l.append(a19); l.append(a20);
  l.append(a21);
  Result := StructPackList(format, l); PXXObjRelease(Pointer(l));
end;

function Struct.pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                     a13, a14, a15, a16, a17, a18, a19, a20, a21, a22:
                     Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17); l.append(a18); l.append(a19); l.append(a20);
  l.append(a21); l.append(a22);
  Result := StructPackList(format, l); PXXObjRelease(Pointer(l));
end;

function Struct.pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                     a13, a14, a15, a16, a17, a18, a19, a20, a21, a22, a23:
                     Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17); l.append(a18); l.append(a19); l.append(a20);
  l.append(a21); l.append(a22); l.append(a23);
  Result := StructPackList(format, l); PXXObjRelease(Pointer(l));
end;

function Struct.pack(const a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12,
                     a13, a14, a15, a16, a17, a18, a19, a20, a21, a22, a23,
                     a24: Variant): TPyBytes;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a1); l.append(a2); l.append(a3); l.append(a4); l.append(a5);
  l.append(a6); l.append(a7); l.append(a8); l.append(a9); l.append(a10);
  l.append(a11); l.append(a12); l.append(a13); l.append(a14); l.append(a15);
  l.append(a16); l.append(a17); l.append(a18); l.append(a19); l.append(a20);
  l.append(a21); l.append(a22); l.append(a23); l.append(a24);
  Result := StructPackList(format, l); PXXObjRelease(Pointer(l));
end;

end.
