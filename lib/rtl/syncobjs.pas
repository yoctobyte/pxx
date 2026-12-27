{ SPDX-License-Identifier: Zlib }
unit syncobjs;

{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ FPC's SyncObjs surface. TCriticalSection is a real lock.

  It was a NO-OP STUB until 2026-08-05 — every method an empty body, TryEnter
  always True — from back when generated code had no preemptive threads. The
  thread runtime landed since (palthread/palsync/palthreadobj), so threaded code
  was locking with nothing and losing updates in silence: four threads doing
  2000 guarded increments each summed to 7403 instead of 8000
  (tools/fpc_diff_probe.sh, thread-critical-section).

  It was a SPINLOCK until 2026-08-09, because palsync's futex mutex was only
  reachable through palthread, and palthread contains __pxxclone — so `uses
  syncobjs` would have started demanding --threadsafe, breaking callers that do
  no threading at all (Synapse's ssfpc.inc). Splitting the futex wrappers into a
  dependency-free `palfutex` removed that wall
  (bug-b-futex-helpers-are-trapped-behind-pxxclone), so this is now Drepper's
  3-state futex mutex: uncontended lock/unlock is still a single atomic with no
  syscall, but a waiter now SLEEPS in the kernel instead of burning its
  timeslice while the holder runs.

  The thread that holds it may enter it again, as in FPC, which creates its
  mutex PTHREAD_MUTEX_RECURSIVE. This header said the opposite until 2026-12-26
  and Acquire inside Acquire hung. }

interface

uses SysUtils, palfutex, palsync, critsect;

const
  INFINITE = Cardinal($FFFFFFFF);

type
  PSecurityAttributes = Pointer;
  TEventHandle = Pointer;

  ESyncObjectException = class(Exception);
  ELockException = class(ESyncObjectException);
  ELockRecursionException = class(ESyncObjectException);

  TWaitResult = (wrSignaled, wrTimeout, wrAbandoned, wrError);

  TSynchroObject = class(TObject)
    procedure Acquire; virtual;
    procedure Release; virtual;
  end;

  TCriticalSection = class(TSynchroObject)
  private
    FLock: TRTLCriticalSection;
  public
    constructor Create;
    procedure Acquire; override;
    procedure Release; override;
    procedure Enter;
    procedure Leave;
    function TryEnter: Boolean;
  end;

  THandleObject = class(TSynchroObject)
  protected
    FHandle: TEventHandle;
    FLastError: Integer;
  public
    property Handle: TEventHandle read FHandle;
    property LastError: Integer read FLastError;
  end;

  TEventObject = class(THandleObject)
  private
    FEvent: palsync.TEvent;
    FManualReset: Boolean;
  public
    constructor Create(EventAttributes: PSecurityAttributes;
      AManualReset, InitialState: Boolean; const Name: string);
    procedure ResetEvent;
    procedure SetEvent;
    { Timeout in milliseconds, or INFINITE }
    function WaitFor(Timeout: Cardinal): TWaitResult;
    property ManualReset: Boolean read FManualReset;
  end;

  TEvent = TEventObject;

  TSimpleEvent = class(TEventObject)
    constructor Create;
  end;

implementation

procedure TSynchroObject.Acquire;
begin
end;

procedure TSynchroObject.Release;
begin
end;

constructor TCriticalSection.Create;
begin
  InitCriticalSection(FLock);
end;

procedure TCriticalSection.Acquire;
begin
  EnterCriticalSection(FLock);
end;

procedure TCriticalSection.Release;
begin
  LeaveCriticalSection(FLock);
end;

procedure TCriticalSection.Enter;
begin
  Acquire;
end;

procedure TCriticalSection.Leave;
begin
  Release;
end;

function TCriticalSection.TryEnter: Boolean;
begin
  Result := TryEnterCriticalSection(FLock);
end;

constructor TEventObject.Create(EventAttributes: PSecurityAttributes;
  AManualReset, InitialState: Boolean; const Name: string);
begin
  EventInit(FEvent, AManualReset);
  FManualReset := AManualReset;
  FHandle := @FEvent;
  if InitialState then EventSet(FEvent);
end;

procedure TEventObject.ResetEvent;
begin
  EventReset(FEvent);
end;

procedure TEventObject.SetEvent;
begin
  EventSet(FEvent);
end;

function TEventObject.WaitFor(Timeout: Cardinal): TWaitResult;
var last, now: QWord; got: Boolean;
begin
  Result := wrSignaled;
  if Timeout = INFINITE then
  begin
    EventWait(FEvent);
    Exit;
  end;
  last := GetTickCount64 + Timeout;
  repeat
    if FManualReset then got := FEvent.State <> 0
    else got := Integer(__pxxatomic_cas(@FEvent.State, 1, 0)) = 1;
    if got then Exit;
    now := GetTickCount64;
    if now >= last then Break;
    PalFutexWaitTimeout(@FEvent.State, 0, Int64(last - now) * 1000000);
  until False;
  Result := wrTimeout;
end;

constructor TSimpleEvent.Create;
begin
  inherited Create(nil, True, False, '');
end;

end.
