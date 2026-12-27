{ SPDX-License-Identifier: Zlib }
unit ctypes;
{ The C types under FPC's names, for declarations of C functions. A `long` and a
  size_t have the width of a pointer, which holds on every target but 64-bit
  Windows. clongdouble is not here: Extended is Double in this compiler, so a C
  function would read another layout. }

{$mode objfpc}

interface

type
  cint8 = ShortInt;  pcint8 = ^cint8;
  cchar = ShortInt;  pcchar = ^cchar;
  cschar = ShortInt;  pcschar = ^cschar;
  cuint8 = Byte;  pcuint8 = ^cuint8;
  cuchar = Byte;  pcuchar = ^cuchar;
  cint16 = SmallInt;  pcint16 = ^cint16;
  cshort = SmallInt;  pcshort = ^cshort;
  csshort = SmallInt;  pcsshort = ^csshort;
  cuint16 = Word;  pcuint16 = ^cuint16;
  cushort = Word;  pcushort = ^cushort;
  cint32 = LongInt;  pcint32 = ^cint32;
  cint = LongInt;  pcint = ^cint;
  csint = LongInt;  pcsint = ^csint;
  csigned = LongInt;  pcsigned = ^csigned;
  cuint32 = LongWord;  pcuint32 = ^cuint32;
  cuint = LongWord;  pcuint = ^cuint;
  cunsigned = LongWord;  pcunsigned = ^cunsigned;
  cint64 = Int64;  pcint64 = ^cint64;
  clonglong = Int64;  pclonglong = ^clonglong;
  cslonglong = Int64;  pcslonglong = ^cslonglong;
  cuint64 = QWord;  pcuint64 = ^cuint64;
  culonglong = QWord;  pculonglong = ^culonglong;
  clong = NativeInt;  pclong = ^clong;
  cslong = NativeInt;  pcslong = ^cslong;
  culong = NativeUInt;  pculong = ^culong;
  csize_t = NativeUInt;  pcsize_t = ^csize_t;
  coff_t = Int64;  pcoff_t = ^coff_t;
  cbool = LongBool;  pcbool = ^cbool;
  cfloat = Single;  pcfloat = ^cfloat;
  cdouble = Double;  pcdouble = ^cdouble;

implementation

end.
