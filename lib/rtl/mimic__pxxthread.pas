{ SPDX-License-Identifier: Zlib }
unit mimic__pxxthread;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ What Python's `threading` module stands on: threads, locks and events, bound
  onto the RTL's own clone-based thread PAL. mimic_threading.py is the module a
  program imports; it adds names, the list of running threads, Condition,
  Barrier, Timer and local.

  `import threading` RESOLVES here through the NilPy import resolver's `mimic_`
  fallback, so no file in the tree carries the stdlib's name and `--no-shims`
  can turn the substitution into an error. See devdocs/dev/python-compat-tiers.md.

  ## This is a BINDING job, and that is why it is a ticket rather than a wish

  Everything underneath already exists and is tested:

    palthread   PalThreadCreate / PalThreadJoin / PalThreadSelf  (clone, mmap'd
                stack, CLONE_PARENT_SETTID|CHILD_CLEARTID join handshake)
    palfutex    PalFutexWait / PalFutexWake / PalFutexWaitTimeout
    palsync     TMutex, TEvent, TCondVar — futex-backed, no libc

  What was missing was the Python SHAPE: a Thread that takes a callable rather
  than a subclass override, an Event whose `wait` takes a timeout and RETURNS
  the flag, and a `join(timeout=)` that can give up. Each of those is a real
  gap in the layer below, and each is filled here rather than pushed down,
  because they are Python's semantics and not the PAL's.

  ## --threadsafe is REQUIRED and the error says so before you get here

  `__pxxclone` refuses to compile without `--threadsafe` / `{$threadsafe on}`:
  the default heap, ARC and console-I/O runtime is not thread-safe, and a
  Python thread allocates on its first statement. So a program that imports
  this unit and is built without the flag fails at COMPILE time, in
  palthread.pas, with a message that names the flag. That is the right failure
  and it is not silent — but it names a Pascal file for a Python program, which
  is why the NilPy driver should imply the flag from the import. Until it does,
  build with --threadsafe.

  ## `daemon=True` is FREE, and that was measured rather than assumed

  2026-09-10, compiler `69c84acb1501`: a program that spawns a thread and
  returns from main WITHOUT joining exits immediately, rc=0, and the child's
  output never appears. The process teardown is exit_group, which takes every
  thread with it — which is precisely CPython's daemon semantics. So a daemon
  thread needs no bookkeeping at all, and all four Thread sites in the corpus
  this was written for are `daemon=True`.

  **A non-daemon thread is the one that needs work**, because CPython joins it
  at interpreter exit and we would otherwise kill it silently mid-flight —
  losing whatever it was doing, with no diagnostic. That is the worst shape a
  divergence can take, so non-daemon threads are registered here and joined in
  `finalization`. Untested against a corpus, because no corpus writes one; the
  test in test/test_nilpy_the_threading_module.npy is the only coverage. }

interface

uses pylib, sysutils, platform, palfutex, palthread, palsync, pythreadlive;

const
  { Python spells "no timeout" as None, and a Pascal parameter default must be
    a constant EXPRESSION -- a bare `-1.0` is not accepted as one here, so the
    sentinel is named. Negative because 0.0 is a legal Python timeout meaning
    "poll and return immediately", and a default that collides with a real
    value is a default that cannot be distinguished from one. }
  PY_NO_TIMEOUT = -1.0;

type
  { threading.Event — a manual-reset flag with a timed wait.

    `wait(timeout)` RETURNING the flag is load-bearing, not decoration: the
    corpus uses it as a poll interval (`if self._stop.wait(self.period): break`),
    so a wait that ignored the timeout would spin the CPU and one that returned
    nothing would never break. palsync's own EventWait has neither property —
    it blocks forever and returns nothing — which is why this is a wrapper and
    not an alias. }
  Event = class
  public
    { The futex word lives in the OBJECT, so its address is stable for the
      instance's life. palsync's contract asks exactly that. }
    FEv: TEvent;
    constructor Create;
    { `set` is not a reserved word in a method position in this dialect —
      verified before relying on it, because `array_` in mimic_array exists for
      exactly that reason and the two cases look alike. }
    procedure set;
    procedure clear;
    function is_set: Boolean;
    { timeout < 0 (the default) waits forever. Returns the flag AS OF the
      return, which is what CPython documents: True means signalled, False
      means the timeout ran out. }
    function wait(const timeout: Variant = nil): Boolean;
    function __repr__: AnsiString;
  end;

  { threading.Lock — a plain futex mutex. `acquire`/`release`, and the two
    names CPython's context-manager protocol uses so `with lock:` works if the
    frontend grows it. }
  Lock = class
  public
    FM: TMutex;
    constructor Create;
    function acquire(blocking: Boolean = True; timeout: Double = PY_NO_TIMEOUT): Boolean;
    procedure release;
    function locked: Boolean;
    function __enter__: Boolean;
    procedure __exit__(const a, b, c: Variant);
    function __repr__: AnsiString;
  end;

  { threading.RLock: the thread that holds it may take it again, and gives it
    up with as many releases. FM guards the two words below; a waiter sleeps on
    FC. }
  RLock = class
  public
    FM: TMutex;
    FC: TCondVar;
    FOwner: Int64;      { PalThreadSelf of the holder, while FCount > 0 }
    FCount: Integer;
    constructor Create;
    function acquire(blocking: Boolean = True; timeout: Double = PY_NO_TIMEOUT): Boolean;
    procedure release;
    function locked: Boolean;
    function __enter__: Boolean;
    procedure __exit__(const a, b, c: Variant);
    { what Condition.wait needs: give the lock up whatever its count, and take
      it back with that count }
    function _is_owned: Boolean;
    function _release_save: Int64;
    procedure _acquire_restore(n: Int64);
    function __repr__: AnsiString;
  end;

  { threading.Semaphore: acquire takes one of `value` and waits for a release
    when there is none. }
  Semaphore = class
  public
    FM: TMutex;
    FC: TCondVar;
    FValue: Integer;
    FLimit: Integer;    { BoundedSemaphore's initial value; -1 unbounded }
    constructor Create(value: Integer = 1);
    function acquire(blocking: Boolean = True; timeout: Double = PY_NO_TIMEOUT): Boolean;
    procedure release(n: Integer = 1);
    function __enter__: Boolean;
    procedure __exit__(const a, b, c: Variant);
    function __repr__: AnsiString;
  end;

  { ...and one that refuses a release too many. }
  BoundedSemaphore = class(Semaphore)
  public
    constructor Create(value: Integer = 1);
  end;

  { The thread itself. The class threading.Thread derives from it: `start` runs
    the function given to set_boot with the object, on the new thread. }
  NativeThread = class
  public
    FDaemon: Boolean;
    FTid: Int64;          { the kernel's id of the running thread }
    { The handle is on the HEAP and not inline: the kernel futex-writes TidWord
      at thread exit (CLONE_CHILD_CLEARTID), so its address must outlive the
      thread even if the instance does not. palthread.pas states this contract
      on TThreadHandle and palthreadobj obeys it the same way. }
    FHandlePtr: PThreadHandle;
    FStarted: Boolean;
    FJoined: Boolean;
    { WHO FREES FHandlePtr. It used to be nobody: one block per thread
      started, measured 2026-09-25 at pin v425, 100 vs 1000 threads, +1.2 live
      blocks per thread for every started shape (plain, args=, bound method,
      daemon), and flat for Threads never started. A destructor cannot do it,
      because a Pascal class freed by the NilPy refcount never has its
      destructor run (PyObjFinalize releases managed fields only). So:
      - a JOINER frees the handle it joined;
      - a body that finishes holding the LAST reference to its Thread hands
        its handle to the PAL (PalThreadRelease, which frees it once the
        kernel reports the thread dead) and leaves the non-daemon registry.
        With no other reference, nobody can join it later.
      A body that finishes while someone else still holds the Thread keeps
      the handle, so a join stays synchronous: CPython's join returns after
      the thread has exited, and the stack-reclaim fixture measures exactly
      that. An earlier cut released on "no join in progress" instead, and a
      join arriving after the body returned then came back before the kernel
      had finished the thread. That was 1 run in 10 at load 23, and the
      fixture caught it. A Thread held,
      never joined, then dropped gives its handle back through _native_drop,
      called by threading.Thread's __del__. }
    procedure _native_start(daemon: Boolean);
    function _native_id: Int64;
    procedure _native_drop;
    { timeout < 0 (the default) waits forever, which is CPython's `join()`.
      A join that TIMES OUT is not an error in Python — it returns and the
      caller is expected to ask `is_alive()`. The corpus joins with
      `timeout=2.0` at shutdown and never asks, which is the whole point of
      giving up. }
    procedure _native_join(timeout: Double);
    function _native_alive: Boolean;
  end;

  { threading.local derives from it: a number of its own for every object,
    given on first use, so a subclass need not call an __init__. }
  LocalBase = class
  public
    FNumber: Int64;
    function _local_number: Int64;
  end;

{ The function every thread runs, with its object. }
procedure set_boot(const f: Variant);
function get_ident: Int64;

implementation

const
  NS_PER_S = 1000 * 1000 * 1000;

{ ---- the non-daemon registry ------------------------------------------------

  Only non-daemon threads land here. A daemon thread is deliberately absent:
  the process exit that kills it IS its semantics, and registering one would
  turn `daemon=True` into a join at exit, i.e. into `daemon=False`. }

var
  gLive: array[0..63] of NativeThread;
  gLiveCount: Integer;
  gFinalCount: Integer;   { finalization's own cursor -- see the note there }
  gLiveLock: TMutex;
  gLiveInit: Boolean;

procedure LiveEnsureInit;
begin
  if gLiveInit then Exit;
  MutexInit(gLiveLock);
  gLiveInit := True;
end;

procedure LiveAdd(t: NativeThread);
begin
  LiveEnsureInit;
  MutexLock(gLiveLock);
  { A fixed 64 is a cap and not a policy. Overflowing it means a program
    spawned more than 64 NON-DAEMON threads and never joined them, which the
    corpus does not do and which CPython would also make you pay for. The
    thread still RUNS; it simply is not joined at exit, so say so rather than
    dropping it silently. }
  if gLiveCount < 64 then
  begin
    gLive[gLiveCount] := t;
    gLiveCount := gLiveCount + 1;
  end
  else
    WriteLn(StdErr, 'threading: more than 64 unjoined non-daemon threads; ' +
                    'the surplus will not be joined at exit');
  MutexUnlock(gLiveLock);
end;

{ ...and its counterpart, which did not exist. Without it gLiveCount counted
  THREAD CREATIONS rather than live unjoined threads: it only ever went up, so
  a program that started and joined 64 non-daemon threads in a loop filled the
  registry with corpses, and every Thread constructed after that printed the
  surplus warning -- once per construction. The diagnostic that exists to flag
  a real overflow became noise that would hide one.

  Measured 2026-09-15: 100 threads started and joined in a loop printed 36
  warnings and left gLiveCount pinned at 64 with every registered entry already
  dead. With this, the same program prints none.

  WHAT THIS DOES NOT FIX, BECAUSE THE CONTROL REFUTED IT. The obvious reading
  is that a live non-daemon thread past the full registry is never joined at
  exit and dies mid-flight. That was tested -- 80 start/join cycles to exhaust
  the registry, then one live thread holding a bounded 0.5 s wait, so the
  assertion is a clock and not a race -- and it printed its completion line on
  the PRE-FIX build as well as the fixed one and on CPython. Whatever keeps it
  alive, it is not this registry, and the severity here is a false diagnostic
  and a miscount, not a lost thread. Recorded so the next reader does not
  promote the plausible story back into the ticket. }
{ Swap-with-last rather than a shift: the registry is a SET with no meaningful
  order -- finalization joins all of it -- so an O(1) removal is correct and an
  O(n) memmove would only be slower. }
procedure LiveRemove(t: NativeThread);
var i: Integer;
begin
  if not gLiveInit then Exit;
  MutexLock(gLiveLock);
  i := 0;
  while i < gLiveCount do
  begin
    if gLive[i] = t then
    begin
      gLive[i] := gLive[gLiveCount - 1];
      gLive[gLiveCount - 1] := nil;
      gLiveCount := gLiveCount - 1;
      Break;
    end;
    i := i + 1;
  end;
  MutexUnlock(gLiveLock);
end;

var
  gBoot: Variant;
  gLocals: Int64;

{ the caller holds threading's lock }
function LocalBase._local_number: Int64;
begin
  if FNumber = 0 then
  begin
    Inc(gLocals);
    FNumber := gLocals;
  end;
  _local_number := FNumber;
end;

procedure set_boot(const f: Variant);
begin
  gBoot := f;
end;

function get_ident: Int64;
begin
  get_ident := PalThreadSelf;
end;

{ ---- the launcher ----------------------------------------------------------

  Runs ON the spawned thread. `arg` is the NativeThread instance. Everything
  this touches allocates, which is why --threadsafe is not optional. }
{ The body is over. See FHandlePtr's note for the rule. The refcount is read
  straight from the object header (PXXHdrRC, builtinheap): 1 means the only
  reference left is ThreadLauncher's own, taken in Thread.start, so no joiner
  exists or can appear. Anything else keeps the handle for the joiner. A plain
  read is enough: a stale 2 only leaks one handle, and 1 can only fall. }
procedure ThreadBodyDone(t: NativeThread);
type PRC = ^NativeInt;
begin
  if PRC(PXXHdrRC(Pointer(t)))^ <> 1 then Exit;
  PalThreadRelease(t.FHandlePtr);
  t.FHandlePtr := nil;
  LiveRemove(t);    { nothing left to join at exit }
end;

procedure ThreadLauncher(arg: Pointer);
var
  t: NativeThread;
  me, ignored: Variant;
begin
  t := NativeThread(arg);
  t.FTid := PalThreadSelf;
  me := pynone;
  PXXObjRetain(arg);
  PPyVarRec(@me)^.VType := 7;
  PPyVarRec(@me)^.Payload := Int64(arg);
  try
    ignored := pybound_callv1(gBoot, me);
  except
    { sys.exit ends the thread it runs in, silently, as in CPython }
    on SystemExit do ignored := pynone;
  end;
  me := pynone;
  ThreadBodyDone(t);
  { The DEC is paired with an INC in _native_start: the parent counts up before
    the thread exists, the thread counts down. See pythreadlive.pas. }
  PyThreadLiveDec;
  { The retain taken in _native_start, given back: the LAST use of `t` here. }
  PXXObjRelease(Pointer(t));
  PyThreadEnd;
end;

{ ---- the thread ------------------------------------------------------------- }

{ Nobody holds the object any more and nobody joined it. }
procedure NativeThread._native_drop;
begin
  if FHandlePtr = nil then Exit;
  PalThreadRelease(FHandlePtr);
  FHandlePtr := nil;
  LiveRemove(Self);
end;

function NativeThread._native_id: Int64;
begin
  _native_id := FTid;
end;

{ For pylib's list and dict locks }
function PyLockId: Int64;
begin
  Result := PalThreadSelf;
end;

procedure PyLockYield;
var w: Integer;
begin
  w := 0;
  PalFutexWaitTimeout(@w, 0, 20000);
end;

procedure NativeThread._native_start(daemon: Boolean);
begin
  FDaemon := daemon;
  GetMem(FHandlePtr, SizeOf(TThreadHandle));
  { THE INC GOES BEFORE THE CREATE, AND IT USED TO GO AFTER IT. That ordering
    is the bigger half of the intermittent `queue.Queue.get() would block
    forever: no other thread is alive`, and it needs no interleaving of a
    read-modify-write to go wrong -- a SHORT BODY is enough. The child can be
    scheduled, run to the end of ThreadLauncher and call PyThreadLiveDec before
    the parent reaches its own Inc, and that decrement then comes off whatever
    OTHER thread's count was standing. With one loader already alive the
    counter reads 0 for as long as the child body takes, which is milliseconds,
    not a word-tearing window -- and any wait that samples the predicate in
    that window raises on a process that is demonstrably alive.

    Incrementing first cannot produce the mirror error: the count is high for
    the instant between here and a create that fails, and the failure path
    below puts it back. High is the direction the unit header calls safe.

    ThreadLauncher's own comment argues for counting in the PARENT and it is
    right about that; it reasons entirely about what the parent can see and
    never asks what the CHILD can do before the parent's next instruction.
    Both halves of that asymmetry are kept -- parent counts up, child counts
    down -- and the up now happens before the child exists. }
  PyThreadIdHook := @PyLockId;
  PyThreadYieldHook := @PyLockYield;
  PyThreadsBegin;     { from here on lists and dicts lock: pylib.PyListEnter }
  PyThreadLiveInc;
  { THE RUNNING THREAD OWNS A REFERENCE TO THE OBJECT IT DEREFERENCES, and
    until 2026-09-16 nothing did. ThreadLauncher receives `Self` as a RAW
    pointer and uses it for the whole of the body, while the
    only thing keeping the object alive was whatever the Python side happened
    to still hold. `threading.Thread(target=f).start()` without binding the
    result is ordinary CPython -- there the bootstrap and threading._active
    hold it -- and here it freed the object out from under the child.

    MEASURED 2026-09-16, 30 threads, target increments a counter under a lock:
      refs kept      30/30 on 12 cpus, 30/30 on 1 cpu
      refs dropped    0/30 on 12 cpus, 10/30 on 1 cpu
    It is a RACE between the child reaching FTarget and the parent's release,
    which is why it reads as load-dependent and why the same program passes
    alone and fails under a full tier.

    NOT A DAEMON-ONLY BUG, though that is where it was found. `LiveAdd` stores
    the reference for non-daemon threads but a plain array store does not
    retain, so the non-daemon path measured 1/30 and 9/30 with references
    dropped -- the registry keeps a POINTER for the join at exit, never an
    owning reference. Both paths need this, so the retain is here and not
    inside the `if not daemon` below.

    Given back in ThreadLauncher. }
  PXXObjRetain(Pointer(Self));
  { Registered and marked started BEFORE the create: a short body can finish,
    and ThreadBodyDone take it out of the registry, before PalThreadCreate
    returns. Added after, it would sit there finished, and possibly freed, for
    finalization to join. }
  FStarted := True;
  if not daemon then LiveAdd(Self);
  if PalThreadCreate(FHandlePtr^, @ThreadLauncher, Pointer(Self), 0) <> 0 then
  begin
    LiveRemove(Self);
    FStarted := False;
    PXXObjRelease(Pointer(Self));   { no child will run, so give it back here }
    PyThreadLiveDec;
    FreeMem(FHandlePtr);
    FHandlePtr := nil;
    raise RuntimeError.Create('can''t start new thread');
  end;
end;

function NativeThread._native_alive: Boolean;
begin
  _native_alive := False;
  if (not FStarted) or FJoined or (FHandlePtr = nil) then Exit;
  { TidWord is the kernel's own liveness bit: set at clone time
    (CLONE_PARENT_SETTID), cleared as the thread's last act
    (CLONE_CHILD_CLEARTID). Reading it is the cheapest true answer there is,
    and it needs no bookkeeping of ours to stay correct. A caller asking holds
    a reference, so the body never gives this handle away under it. }
  _native_alive := FHandlePtr^.TidWord <> 0;
end;

{ Join completed: the handle is this joiner's to free. }
procedure ThreadJoinDone(t: NativeThread);
begin
  PalThreadJoin(t.FHandlePtr^);
  FreeMem(t.FHandlePtr);
  t.FHandlePtr := nil;
  t.FJoined := True;
  LiveRemove(t);
end;

procedure NativeThread._native_join(timeout: Double);
var
  t: Integer;
  left, slice: Int64;
begin
  if (not FStarted) or FJoined or (FHandlePtr = nil) then Exit;
  if timeout < 0.0 then
  begin
    ThreadJoinDone(Self);
    Exit;
  end;
  { A TIMED join, which PalThreadJoin does not offer. Same handshake, waiting
    on the same word, with a deadline: PalFutexWaitTimeout returns early on a
    wake, a timeout, or EAGAIN (the word already moved), so the loop re-reads
    the word every time rather than trusting the return. }
  left := Round(timeout * NS_PER_S);
  while left > 0 do
  begin
    t := FHandlePtr^.TidWord;
    if t = 0 then Break;
    slice := left;
    { Cap a single wait at 50ms so a spurious wake cannot turn a 2-second
      timeout into a 2-second BUSY loop, and so the deadline is re-derived
      often enough to stay honest without a clock syscall per iteration. }
    if slice > 50 * 1000 * 1000 then slice := 50 * 1000 * 1000;
    PalFutexWaitTimeout(@FHandlePtr^.TidWord, t, slice);
    left := left - slice;
  end;
  { Only a thread that actually EXITED may have its stack freed -- freeing the
    stack of a live thread is the one way this can corrupt a running program,
    and a timed-out join is precisely the case where it has not exited. }
  if FHandlePtr^.TidWord = 0 then
  begin
    ThreadJoinDone(Self);
  end;
end;

{ ---- Event ----------------------------------------------------------------- }

constructor Event.Create;
begin
  { Manual reset: Python's Event stays signalled until clear() and releases
    EVERY waiter. An auto-reset event would hand the flag to one waiter and
    clear itself, which is a different object (a semaphore of one). }
  EventInit(FEv, True);
end;

procedure Event.set;
begin
  EventSet(FEv);
end;

procedure Event.clear;
begin
  EventReset(FEv);
end;

function Event.is_set: Boolean;
begin
  is_set := FEv.State <> 0;
end;

function Event.__repr__: AnsiString;
var r: AnsiString;
begin
  if FEv.State <> 0 then r := 'set' else r := 'unset';
  r := '<threading.Event at 0x' + LowerCase(IntToHex(Int64(Pointer(Self)), 1)) + ': ' + r + '>';
  __repr__ := r;
end;

function Event.wait(const timeout: Variant = nil): Boolean;
var
  left, slice: Int64;
begin
  if FEv.State <> 0 then
  begin
    wait := True;
    Exit;
  end;
  if pyvartag(timeout) = 0 then
  begin
    EventWait(FEv);
    wait := True;
    Exit;
  end;
  left := Round(pyvar_to_float(timeout) * NS_PER_S);
  while (left > 0) and (FEv.State = 0) do
  begin
    slice := left;
    if slice > 50 * 1000 * 1000 then slice := 50 * 1000 * 1000;
    PalFutexWaitTimeout(@FEv.State, 0, slice);
    left := left - slice;
  end;
  { The RETURN is re-read from the word, never inferred from which arm of the
    loop ended it: a wake and a timeout can race, and answering False for an
    event that is now set would make the corpus's `if stop.wait(period): break`
    miss its own shutdown. }
  wait := FEv.State <> 0;
end;

{ ---- RLock, Semaphore ------------------------------------------------------- }

{ The wait both acquires share, on a condition whose mutex is held: False when
  the time is up. `until` is a PalMonotonicMillis stamp, negative for none. A
  wake may be spurious, so the caller asks its own question again. }
function WaitUntil(var c: TCondVar; var m: TMutex; until_: Int64): Boolean;
var left: Int64;
begin
  WaitUntil := True;
  if until_ < 0 then begin CondWait(c, m); Exit; end;
  left := until_ - PalMonotonicMillis;
  if left <= 0 then begin WaitUntil := False; Exit; end;
  CondWaitTimeout(c, m, left * 1000000);
end;

{ The deadline of an acquire's arguments, refused as CPython refuses them. }
function DeadlineOf(blocking: Boolean; timeout: Double): Int64;
begin
  DeadlineOf := -1;
  if timeout = PY_NO_TIMEOUT then Exit;
  if not blocking then
    raise ValueError.Create('can''t specify a timeout for a non-blocking call');
  if timeout < 0.0 then
    raise ValueError.Create('timeout value must be a non-negative number');
  { rounded up: a wait may be long by a millisecond, never short }
  DeadlineOf := PalMonotonicMillis + Trunc(timeout * 1000.0) + 1;
end;

constructor RLock.Create;
begin
  MutexInit(FM);
  CondInit(FC);
end;

function RLock.acquire(blocking: Boolean = True; timeout: Double = PY_NO_TIMEOUT): Boolean;
var me, t: Int64;
begin
  t := DeadlineOf(blocking, timeout);
  me := PalThreadSelf;
  acquire := True;
  MutexLock(FM);
  while (FCount > 0) and (FOwner <> me) do
    if (not blocking) or (not WaitUntil(FC, FM, t)) then
    begin
      acquire := False;
      MutexUnlock(FM);
      Exit;
    end;
  FOwner := me;
  FCount := FCount + 1;
  MutexUnlock(FM);
end;

procedure RLock.release;
var mine: Boolean;
begin
  MutexLock(FM);
  mine := (FCount > 0) and (FOwner = PalThreadSelf);
  if mine then
  begin
    FCount := FCount - 1;
    if FCount = 0 then CondSignal(FC);
  end;
  MutexUnlock(FM);
  if not mine then raise RuntimeError.Create('cannot release un-acquired lock');
end;

function RLock.locked: Boolean;
begin
  MutexLock(FM);
  locked := FCount > 0;
  MutexUnlock(FM);
end;

function RLock._is_owned: Boolean;
begin
  MutexLock(FM);
  _is_owned := (FCount > 0) and (FOwner = PalThreadSelf);
  MutexUnlock(FM);
end;

function RLock._release_save: Int64;
begin
  MutexLock(FM);
  _release_save := FCount;
  FCount := 0;
  CondSignal(FC);
  MutexUnlock(FM);
end;

procedure RLock._acquire_restore(n: Int64);
begin
  acquire;
  FCount := n;
end;

function RLock.__repr__: AnsiString;
var o: Int64; r: AnsiString;
begin
  o := 0;
  if FCount > 0 then o := FOwner;
  if FCount > 0 then r := 'locked' else r := 'unlocked';
  r := '<' + r + ' _thread.RLock object owner=' + IntToStr(o) + ' count=' + IntToStr(FCount) +
              ' at 0x' + LowerCase(IntToHex(Int64(Pointer(Self)), 1)) + '>';
  __repr__ := r;
end;

function RLock.__enter__: Boolean;
begin
  __enter__ := acquire;
end;

procedure RLock.__exit__(const a, b, c: Variant);
begin
  release;
end;

constructor Semaphore.Create(value: Integer = 1);
begin
  if value < 0 then raise ValueError.Create('semaphore initial value must be >= 0');
  MutexInit(FM);
  CondInit(FC);
  FValue := value;
  FLimit := -1;
end;

function Semaphore.acquire(blocking: Boolean = True; timeout: Double = PY_NO_TIMEOUT): Boolean;
var t: Int64;
begin
  t := DeadlineOf(blocking, timeout);
  acquire := True;
  MutexLock(FM);
  while FValue = 0 do
    if (not blocking) or (not WaitUntil(FC, FM, t)) then
    begin
      acquire := False;
      MutexUnlock(FM);
      Exit;
    end;
  FValue := FValue - 1;
  MutexUnlock(FM);
end;

procedure Semaphore.release(n: Integer = 1);
var i: Integer; over: Boolean;
begin
  if n < 1 then raise ValueError.Create('n must be one or more');
  MutexLock(FM);
  over := (FLimit >= 0) and (FValue + n > FLimit);
  if not over then
  begin
    FValue := FValue + n;
    for i := 1 to n do CondSignal(FC);
  end;
  MutexUnlock(FM);
  if over then raise ValueError.Create('Semaphore released too many times');
end;

function Semaphore.__repr__: AnsiString;
var r: AnsiString;
begin
  if FLimit >= 0 then r := '<threading.BoundedSemaphore at 0x' else r := '<threading.Semaphore at 0x';
  r := r + LowerCase(IntToHex(Int64(Pointer(Self)), 1)) + ': value=' + IntToStr(FValue);
  if FLimit >= 0 then r := r + '/' + IntToStr(FLimit);
  r := r + '>';
  __repr__ := r;
end;

function Semaphore.__enter__: Boolean;
begin
  __enter__ := acquire;
end;

procedure Semaphore.__exit__(const a, b, c: Variant);
begin
  release;
end;

constructor BoundedSemaphore.Create(value: Integer = 1);
begin
  inherited Create(value);
  FLimit := value;
end;

{ ---- Lock ------------------------------------------------------------------ }

constructor Lock.Create;
begin
  MutexInit(FM);
end;

{ The word is palsync's: 0 free, 1 held, 2 held with somebody waiting. }
function Lock.acquire(blocking: Boolean = True; timeout: Double = PY_NO_TIMEOUT): Boolean;
var until_, left: Int64;
begin
  until_ := DeadlineOf(blocking, timeout);
  acquire := True;
  if MutexTryLock(FM) then Exit;
  if not blocking then begin acquire := False; Exit; end;
  if until_ < 0 then begin MutexLock(FM); Exit; end;
  while Integer(__pxxatomic_xchg(@FM.State, 2)) <> 0 do
  begin
    left := until_ - PalMonotonicMillis;
    if left <= 0 then begin acquire := False; Exit; end;
    PalFutexWaitTimeout(@FM.State, 2, left * 1000000);
  end;
end;

function Lock.__enter__: Boolean;
begin
  MutexLock(FM);
  __enter__ := True;
end;

procedure Lock.__exit__(const a, b, c: Variant);
begin
  release;
end;

procedure Lock.release;
var was: Integer;
begin
  was := Integer(__pxxatomic_xchg(@FM.State, 0));
  if was = 2 then PalFutexWake(@FM.State, 1);
  if was = 0 then raise RuntimeError.Create('release unlocked lock');
end;

function Lock.__repr__: AnsiString;
var r: AnsiString;
begin
  if locked then r := 'locked' else r := 'unlocked';
  r := '<' + r + ' _thread.lock object at 0x' + LowerCase(IntToHex(Int64(Pointer(Self)), 1)) + '>';
  __repr__ := r;
end;

function Lock.locked: Boolean;
begin
  locked := FM.State <> 0;
end;

finalization
  { CPython joins every non-daemon thread before the interpreter exits. Without
    this the process teardown (exit_group) kills them mid-flight and whatever
    they were doing is lost with no diagnostic -- a silent wrong answer, which
    is the shape this project ranks worst. Daemon threads are NOT here on
    purpose: being killed at exit is what daemon MEANS. }
  { SNAPSHOT AND ZERO FIRST, then join. `join` now calls LiveRemove, which
    mutates gLiveCount and swaps the tail entry into the removed slot -- so
    walking the live registry while joining from it would skip entries. Taking
    the count to zero up front makes every LiveRemove below a no-op and leaves
    this loop reading a list nothing can move. }
  gFinalCount := gLiveCount;
  gLiveCount := 0;
  while gFinalCount > 0 do
  begin
    gFinalCount := gFinalCount - 1;
    if gLive[gFinalCount] <> nil then gLive[gFinalCount]._native_join(-1.0);
  end;
end.
