{ SPDX-License-Identifier: Zlib }
unit sysnames;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ Names FPC keeps in System and few programs use. A program or unit that names
  one gets this unit without asking: PasSysNameTok in the compiler has the list.
  feature-p-more-of-the-system-unit-without-uses }

interface

const
  CP_ACP   = 0;
  CP_UTF16 = 1200;
  CP_UTF8  = 65001;
  CP_NONE  = $FFFF;
  fmClosed = $D7B0; fmInput = $D7B1; fmOutput = $D7B2; fmInOut = $D7B3; fmAppend = $D7B4;
  varEmpty     = 0;
  varNull      = 1;
  varSmallint  = 2;
  varInteger   = 3;
  varSingle    = 4;
  varDouble    = 5;
  varCurrency  = 6;
  varDate      = 7;
  varOleStr    = 8;
  varDispatch  = 9;
  varError     = 10;
  varBoolean   = 11;
  varVariant   = 12;
  varUnknown   = 13;
  varShortInt  = 16;
  varByte      = 17;
  varWord      = 18;
  varLongWord  = 19;
  varInt64     = 20;
  varQWord     = 21;
  varString    = 256;
  varUString   = 258;
  varTypeMask  = 4095;
  varArray     = 8192;
  varByRef     = 16384;
  LFNSupport = True;
  FileNameCaseSensitive = True;
  IsLibrary = False;

type
  UCS2Char = WideChar;
  PUCS2Char = ^UCS2Char;
  UCS4String = array of UCS4Char;
  PGuid = ^TGuid;
  PMethod = ^TMethod;
  PVarRec = ^TVarRec;
  Boolean8 = Boolean;

var
  IsConsole: Boolean = True;
  { a --threadsafe program may start threads at any time }
  IsMultiThread: Boolean = {$ifdef PXX_THREADSAFE}True{$else}False{$endif};

procedure ReadBarrier;
procedure WriteBarrier;
procedure ReadWriteBarrier;
function SarShortint(const v: ShortInt; const n: Byte = 1): ShortInt;
function SarSmallint(const v: SmallInt; const n: Byte = 1): SmallInt;
function SarLongint(const v: LongInt; const n: Byte = 1): LongInt;
function SarInt64(const v: Int64; const n: Byte = 1): Int64;
function StringElementSize(const s: RawByteString): Word;
function UTF8ToAnsi(const s: RawByteString): RawByteString;
function AnsiToUtf8(const s: RawByteString): RawByteString;

implementation

{ an atomic add is a full barrier; the ESP chips run one core here }
procedure ReadWriteBarrier;
var x: LongInt;
begin
  x := 0;
{$if not defined(CPUXTENSA) and not defined(CPURISCV32)}
  InterlockedExchangeAdd(x, 1);
{$endif}
end;

procedure ReadBarrier;
begin
  ReadWriteBarrier;
end;

procedure WriteBarrier;
begin
  ReadWriteBarrier;
end;

function SarInt64(const v: Int64; const n: Byte): Int64;
var k: Integer;
begin
  k := n and 63;
  if v < 0 then Result := not ((not v) shr k) else Result := v shr k;
end;

{ the count is taken modulo the width of the value, or of 32 bits below that }
function SarLongint(const v: LongInt; const n: Byte): LongInt;
begin
  Result := LongInt(SarInt64(v, n and 31));
end;

function SarSmallint(const v: SmallInt; const n: Byte): SmallInt;
begin
  Result := SmallInt(SarInt64(v, n and 15));
end;

function SarShortint(const v: ShortInt; const n: Byte): ShortInt;
begin
  Result := ShortInt(SarInt64(v, n and 7));
end;

function StringElementSize(const s: RawByteString): Word;
begin
  Result := 1;
end;

{ the system code page is UTF-8 }
function UTF8ToAnsi(const s: RawByteString): RawByteString;
begin
  Result := s;
end;

function AnsiToUtf8(const s: RawByteString): RawByteString;
begin
  Result := s;
end;

end.
