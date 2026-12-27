{ SPDX-License-Identifier: Zlib }
unit unixtype;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ The C types of a Unix system under the names FPC's UnixType gives them. They
  are BaseUnix's own, so a value of one passes for the other. }

interface

uses ctypes, baseunix;

type
  cint    = baseunix.cint;     pCInt   = ^cint;     TcInt   = cint;
  cuint   = baseunix.cuint;    pCUInt  = ^cuint;    TcUInt  = cuint;
  clong   = baseunix.clong;    pCLong  = ^clong;    TcLong  = clong;
  culong  = baseunix.culong;   pCULong = ^culong;   TcULong = culong;
  cshort  = SmallInt;          pCShort = ^cshort;
  cushort = Word;              pCUShort = ^cushort;
  cchar   = ShortInt;          pCChar  = ^cchar;
  cuchar  = Byte;              pCUChar = ^cuchar;
  clonglong  = Int64;          pCLongLong  = ^clonglong;
  culonglong = QWord;          pCULongLong = ^culonglong;
  cfloat  = Single;            pCFloat  = ^cfloat;
  cdouble = Double;            pCDouble = ^cdouble;

  cint8   = ShortInt;          pcint8   = ^cint8;
  cuint8  = Byte;              pcuint8  = ^cuint8;
  cint16  = SmallInt;          pcint16  = ^cint16;
  cuint16 = Word;              pcuint16 = ^cuint16;
  cint32  = LongInt;           pcint32  = ^cint32;
  cuint32 = LongWord;          pcuint32 = ^cuint32;
  cint64  = Int64;             pcint64  = ^cint64;
  cuint64 = QWord;             pcuint64 = ^cuint64;
  cbool   = LongBool;          pcbool   = ^cbool;
  cschar  = ShortInt;          pcschar  = ^cschar;
  csint   = LongInt;           pcsint   = ^csint;
  cunsigned = LongWord;        pcunsigned = ^cunsigned;
  wchar_t = LongInt;           pwchar_t = ^wchar_t;
  wint_t  = LongInt;

  size_t  = baseunix.size_t;   TSize   = size_t;    pSize   = ^size_t;
  ssize_t = baseunix.ssize_t;  TSSize  = ssize_t;   pSSize  = ^ssize_t;
  off_t   = baseunix.off_t;    TOff    = off_t;     pOff    = ^off_t;
  mode_t  = baseunix.mode_t;   TMode   = mode_t;    pMode   = ^mode_t;
  pid_t   = baseunix.pid_t;    TPid    = pid_t;     pPid    = ^pid_t;
  uid_t   = baseunix.uid_t;    TUid    = uid_t;     pUid    = ^uid_t;
  gid_t   = baseunix.gid_t;    TGid    = gid_t;     pGid    = ^gid_t;
  dev_t   = baseunix.dev_t;    TDev    = dev_t;     pDev    = ^dev_t;
  ino_t   = baseunix.ino_t;    TIno    = ino_t;     pIno    = ^ino_t;
  nlink_t = baseunix.nlink_t;  TnLink  = nlink_t;   pnLink  = ^nlink_t;
  time_t  = baseunix.time_t;   TTime   = time_t;    pTime   = ^time_t;
  socklen_t = LongWord;        TSockLen = socklen_t; pSockLen = ^socklen_t;

  timeval  = baseunix.timeval;   TTimeVal  = timeval;   PTimeVal  = ^timeval;
  timespec = baseunix.timespec;  TTimeSpec = timespec;  PTimeSpec = ^timespec;

implementation

end.
