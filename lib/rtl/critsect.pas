{ SPDX-License-Identifier: Zlib }
unit critsect;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ Critical sections, which FPC keeps in System: a program that names
  TRTLCriticalSection gets this unit without asking. Built on palsync's mutex;
  without threads nothing ever waits. }

interface

uses palsync;

type
  { FPC's critical-section API. As in FPC, the thread that holds a section may
    enter it again and leaves it as many times.
    bug-p-entering-a-critical-section-twice-hangs }
  TRTLCriticalSection = record
    M: TMutex;
    Owner: Pointer;   { @PalSelf of the holder; nil = free }
    Depth: Integer;
  end;
  PRTLCriticalSection = ^TRTLCriticalSection;

procedure InitCriticalSection(var cs: TRTLCriticalSection);
procedure DoneCriticalSection(var cs: TRTLCriticalSection);      { futex needs no teardown }
procedure EnterCriticalSection(var cs: TRTLCriticalSection);
procedure LeaveCriticalSection(var cs: TRTLCriticalSection);
function  TryEnterCriticalSection(var cs: TRTLCriticalSection): Boolean;

implementation

{ one per thread: its address names the thread, with no system call }
{$ifdef PXX_THREADSAFE}
threadvar
{$else}
var
{$endif}
  PalSelf: Integer;

procedure InitCriticalSection(var cs: TRTLCriticalSection);
begin
  MutexInit(cs.M);
  cs.Owner := nil;
  cs.Depth := 0;
end;

procedure DoneCriticalSection(var cs: TRTLCriticalSection);
begin
  { nothing to release — a futex word owns no kernel resource }
end;

procedure EnterCriticalSection(var cs: TRTLCriticalSection);
begin
  { only this thread ever stores its own address, so a stale read is harmless }
  if cs.Owner <> @PalSelf then
  begin
    MutexLock(cs.M);
    cs.Owner := @PalSelf;
  end;
  cs.Depth := cs.Depth + 1;
end;

procedure LeaveCriticalSection(var cs: TRTLCriticalSection);
begin
  cs.Depth := cs.Depth - 1;
  if cs.Depth > 0 then Exit;
  cs.Depth := 0;
  cs.Owner := nil;
  MutexUnlock(cs.M);
end;

function TryEnterCriticalSection(var cs: TRTLCriticalSection): Boolean;
begin
  Result := True;
  if cs.Owner <> @PalSelf then
  begin
    Result := MutexTryLock(cs.M);
    if not Result then Exit;
    cs.Owner := @PalSelf;
  end;
  cs.Depth := cs.Depth + 1;
end;

end.
