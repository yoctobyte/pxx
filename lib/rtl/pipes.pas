{ SPDX-License-Identifier: Zlib }
unit pipes;
{ The two ends of a pipe as streams, FPC's unit. feature-p-process-and-pipes }
{$mode objfpc}{$H+}
interface

uses SysUtils, Classes, BaseUnix;

type
  EPipeError = class(EStreamError);
  EPipeSeek = class(EPipeError);
  EPipeCreation = class(EPipeError);

  TInputPipeStream = class(THandleStream)
  private
    FPos: Int64;
    function GetNumBytesAvailable: DWord;
  protected
    function GetPosition: Int64; override;
  public
    destructor Destroy; override;
    function Write(const Buffer; Count: LongInt): LongInt; override;
    function Seek(const Offset: Int64; Origin: TSeekOrigin): Int64; override;
    function Read(var Buffer; Count: LongInt): LongInt; override;
    property NumBytesAvailable: DWord read GetNumBytesAvailable;
  end;

  TOutputPipeStream = class(THandleStream)
  public
    destructor Destroy; override;
    function Seek(const Offset: Int64; Origin: TSeekOrigin): Int64; override;
    function Read(var Buffer; Count: LongInt): LongInt; override;
  end;

function CreatePipeHandles(var InHandle, OutHandle: THandle; APipeBufferSize: Cardinal = 1024): Boolean;
procedure CreatePipeStreams(var InPipe: TInputPipeStream; var OutPipe: TOutputPipeStream);

implementation

const
  FIONREAD = $541B;
  SNoSeek = 'Cannot seek on pipes';

function CreatePipeHandles(var InHandle, OutHandle: THandle; APipeBufferSize: Cardinal): Boolean;
var p: TFilDes;
begin
  Result := fpPipe(p) = 0;
  if not Result then Exit;
  InHandle := p[0];
  OutHandle := p[1];
  { a child gets the ends it is meant to have, by fpDup2 }
  fpFcntl(p[0], F_SETFD, FD_CLOEXEC);
  fpFcntl(p[1], F_SETFD, FD_CLOEXEC);
end;

procedure CreatePipeStreams(var InPipe: TInputPipeStream; var OutPipe: TOutputPipeStream);
var i, o: THandle;
begin
  if not CreatePipeHandles(i, o) then raise EPipeCreation.Create('Can not create pipe stream');
  InPipe := TInputPipeStream.Create(i);
  OutPipe := TOutputPipeStream.Create(o);
end;

destructor TInputPipeStream.Destroy;
begin
  if Handle >= 0 then fpClose(Handle);
  inherited Destroy;
end;

function TInputPipeStream.GetNumBytesAvailable: DWord;
var n: cint;
begin
  n := 0;
  if fpIOCtl(Handle, FIONREAD, @n) < 0 then n := 0;
  Result := n;
end;

function TInputPipeStream.GetPosition: Int64;
begin
  Result := FPos;
end;

function TInputPipeStream.Write(const Buffer; Count: LongInt): LongInt;
begin
  raise EStreamError.Create('Writing to ' + ClassName + ' is not supported');
  Result := 0;
end;

function TInputPipeStream.Read(var Buffer; Count: LongInt): LongInt;
begin
  Result := inherited Read(Buffer, Count);
  if Result > 0 then FPos := FPos + Result;
end;

function TInputPipeStream.Seek(const Offset: Int64; Origin: TSeekOrigin): Int64;
{ forward only: what is skipped is read }
var left: Int64; n: LongInt; b: array[0..255] of Byte;
begin
  left := Offset;
  if Origin = soBeginning then left := left - FPos
  else if Origin <> soCurrent then raise EPipeSeek.Create(SNoSeek);
  if left < 0 then raise EPipeSeek.Create(SNoSeek);
  while left > 0 do
  begin
    n := SizeOf(b);
    if left < n then n := left;
    n := Read(b, n);
    if n <= 0 then raise EPipeSeek.Create(SNoSeek);
    left := left - n;
  end;
  Result := FPos;
end;

destructor TOutputPipeStream.Destroy;
begin
  if Handle >= 0 then fpClose(Handle);
  inherited Destroy;
end;

function TOutputPipeStream.Seek(const Offset: Int64; Origin: TSeekOrigin): Int64;
begin
  raise EStreamError.Create('Invalid stream operation ' + ClassName + '.Seek');
  Result := 0;
end;

function TOutputPipeStream.Read(var Buffer; Count: LongInt): LongInt;
begin
  raise EStreamError.Create('Reading from ' + ClassName + ' is not supported');
  Result := 0;
end;

end.
