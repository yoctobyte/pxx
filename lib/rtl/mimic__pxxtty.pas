{ SPDX-License-Identifier: 0BSD }
unit mimic__pxxtty;
{$MODE PXX}
{ The terminal and descriptor calls under lib/rtl/mimic_termios.py and
  mimic_fcntl.py. Negative results are -errno. }

interface

uses pylib, platform;

{ [error or 0, iflag, oflag, cflag, lflag, line, cc bytes] }
function tio_get(fd: Int64): TPyList;
function tio_set(fd, cmd, iflag, oflag, cflag, lflag, line: Int64; cc: TPyBytes): Int64;
function tio_num(fd, cmd, arg: Int64): Int64;
{ the argument's bytes are the buffer: read and written in place }
function tio_buf(fd, cmd: Int64; buf: TPyBytes): Int64;
function fc_num(fd, cmd, arg: Int64): Int64;
function fc_buf(fd, cmd: Int64; buf: TPyBytes): Int64;
function fc_lock(fd, cmd, kind, whence, start, count: Int64): Int64;
function fl_lock(fd, operation: Int64): Int64;

implementation

type
  { the kernel's struct termios, the same on every Linux target here }
  KTermios = record
    f: array[0..3] of LongWord;
    line: Byte;
    cc: array[0..18] of Byte;
    room: array[0..63] of Byte;
  end;

function tio_get(fd: Int64): TPyList;
var t: KTermios; r, i: Integer; b: TPyBytes;
begin
  Result := TPyList.Create;
  r := PalIoctl(fd, $5401, @t);
  Result.append(Int64(r));
  if r < 0 then Exit;
  for i := 0 to 3 do Result.append(Int64(t.f[i]));
  Result.append(Int64(t.line));
  b := TPyBytes.Create(19);
  for i := 0 to 18 do PByte(NativeInt(b.FData) + i)^ := t.cc[i];
  Result.append(b);
  PXXObjRelease(Pointer(b));
end;

function tio_set(fd, cmd, iflag, oflag, cflag, lflag, line: Int64; cc: TPyBytes): Int64;
var t: KTermios; i: Integer;
begin
  t.f[0] := iflag and $FFFFFFFF;
  t.f[1] := oflag and $FFFFFFFF;
  t.f[2] := cflag and $FFFFFFFF;
  t.f[3] := lflag and $FFFFFFFF;
  t.line := line;
  for i := 0 to 18 do
    if i < cc.FLen then t.cc[i] := PByte(NativeInt(cc.FData) + i)^ else t.cc[i] := 0;
  Result := PalIoctl(fd, cmd, @t);
end;

function tio_num(fd, cmd, arg: Int64): Int64;
begin
  Result := PalIoctl(fd, cmd, Pointer(NativeInt(arg)));
end;

function tio_buf(fd, cmd: Int64; buf: TPyBytes): Int64;
begin
  Result := PalIoctl(fd, cmd, buf.FData);
end;

function fc_num(fd, cmd, arg: Int64): Int64;
begin
  Result := PalFcntl(fd, cmd, arg);
end;

function fc_buf(fd, cmd: Int64; buf: TPyBytes): Int64;
begin
  Result := PalFcntl(fd, cmd, Int64(NativeInt(buf.FData)));
end;

function fc_lock(fd, cmd, kind, whence, start, count: Int64): Int64;
var k: record                       { struct flock: off_t is a machine word }
      kind, whence: SmallInt;
      start, count: NativeInt;
      pid: Integer;
      room: array[0..3] of Int64;
    end;
begin
  k.kind := kind;
  k.whence := whence;
  k.start := start;
  k.count := count;
  k.pid := 0;
  Result := PalFcntl(fd, cmd, Int64(NativeInt(@k)));
end;

function fl_lock(fd, operation: Int64): Int64;
begin
  Result := PalFlock(fd, operation);
end;

end.
