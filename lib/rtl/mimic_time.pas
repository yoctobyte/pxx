{ SPDX-License-Identifier: Zlib }
unit mimic_time;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ Python's `time` — the three clock entry points real code reaches for.

  `import time` RESOLVES here through the NilPy import resolver's `mimic_`
  fallback, so no file in the tree carries the stdlib's name and `--no-shims`
  can turn the substitution into an error. See
  devdocs/dev/python-compat-tiers.md.

  A PASCAL unit, for the same reason as [[mimic_shutil]]: these are syscalls.
  The PAL already has them at FULL RESOLUTION — PalClockGetTime hands back
  separate seconds and NANOseconds, and PalNanosleep takes the same pair — so
  this shim is a unit conversion and nothing more. There is no approximation
  here to apologise for.

  WHY NOT GetTickCount64, which was the obvious candidate: it is
  PalMonotonicMillis, so it is correctly monotonic and it is MILLISECONDS.
  lekkerzeilen calls `time.monotonic()` eighteen times and they are frame
  timing; at 60 fps a frame is 16.7 ms, so a 1 ms quantum is 6% of a frame and
  it lands in a dt that drives physics. CPython's `monotonic()` is
  nanosecond-sourced, and so is this. Resolution is part of this function's
  contract, not a quality-of-implementation detail.

  THE SUBSET: `monotonic`, `time`, `sleep`, `perf_counter`, and since
  2026-09-19 the calendar half That Space Program reaches for: `struct_time`,
  `gmtime`, `localtime`, `mktime`, `strptime`, `strftime`, `asctime` and
  `ctime`. The directives are C's, with the C locale's names; one that does not
  exist is printed as it stands by strftime and refused by strptime, as CPython
  on Linux does. `perf_counter` is `monotonic`: both read the nanosecond-sourced
  CLOCK_MONOTONIC here. `datetime` formats and parses through this unit
  (`_format`, `_parse`), so there is one table of directives.

  `struct_time` is a class with the nine `tm_*` fields, not CPython's tuple
  subclass. It INDEXES as the tuple does -- `gmtime(0)[0]` is the year, a
  negative index counts from the end, len() is 9 -- because MicroPython's
  gmtime returns a plain tuple and its libraries read it that way (ntptime's
  `EPOCH_YEAR = gmtime(0)[0]`). It iterates, unpacks,
  slices and prints as one.

  `tzname`, `timezone`, `altzone`, `daylight` and `tzset` are in mimic__pxxtz.py;
  the compiler takes them from there.

  THE CLOCK IDS ARE LINUX NUMBERS AND THAT IS A REAL LIMIT. 0 is CLOCK_REALTIME
  (platform.pas's own comment for PalClockGetTime says so: "PalRealtime is one
  fixed case of (clockId 0)") and 1 is CLOCK_MONOTONIC. Those two happen to
  agree across Linux, the BSDs and Minix. They are NOT universal — a backend
  that numbers its clocks differently needs the ids moved behind the PAL, which
  is where they belong and where PalClockGetTime's own comment already points.
  Whoever ports this: the fix is a PAL constant, not a table here. }

interface

uses platform, pylib, sysutils;

type
  { `time.struct_time`, fields only -- see the unit header. tm_wday counts from
    Monday = 0 and tm_yday from 1, as CPython's do. }
  struct_time = class
  public
    tm_year, tm_mon, tm_mday, tm_hour, tm_min, tm_sec: Integer;
    tm_wday, tm_yday, tm_isdst: Integer;
    tm_zone, tm_gmtoff: Variant;
    constructor Create; overload;
    { struct_time((y, m, d, h, mi, s, wday, yday, isdst)) }
    constructor Create(const seq: Variant); overload;
    function __getitem__(const k: Variant): Variant;
    function __len__: Integer;
    function __iter__: TPyIter;
    function __repr__: AnsiString;
    function __eq__(const o: Variant): Boolean;
    function __hash__: Int64;
  end;

{ Seconds from an arbitrary origin, never going backwards. CPython leaves the
  origin undefined for exactly this reason, so CLOCK_MONOTONIC's boot-relative
  origin is conforming and callers may only subtract two readings. }
function monotonic: Double;

{ Seconds since the Unix epoch, as a float. Can jump, in both directions --
  it is the wall clock. }
function time: Double;

{ The same clocks as whole nanoseconds. }
function time_ns: Int64;
function monotonic_ns: Int64;
function perf_counter_ns: Int64;

{ Processor time this process has used. }
function process_time: Double;
function process_time_ns: Int64;
{ ...this thread. }
function thread_time: Double;
function thread_time_ns: Int64;

{ The clocks of the system by their numbers; a clock that is not there, or one
  that may not be set, is the OSError of its errno. }
const
  CLOCK_REALTIME = 0;
  CLOCK_MONOTONIC = 1;
  CLOCK_PROCESS_CPUTIME_ID = 2;
  CLOCK_THREAD_CPUTIME_ID = 3;
  CLOCK_MONOTONIC_RAW = 4;
  CLOCK_BOOTTIME = 7;
  CLOCK_TAI = 11;
function clock_gettime(clk_id: Integer): Double;
function clock_gettime_ns(clk_id: Integer): Int64;
{ Every clock above counts in nanoseconds. }
function clock_getres(clk_id: Integer): Double;
procedure clock_settime(clk_id: Integer; time: Double);
procedure clock_settime_ns(clk_id: Integer; time: Int64);

type
  { what get_clock_info answers }
  clock_info = class
  public
    &implementation: AnsiString;
    monotonic, adjustable: Boolean;
    resolution: Double;
    function __repr__: AnsiString;
  end;
function get_clock_info(const name: AnsiString): clock_info;

{ Suspend for `seconds`, which may be fractional. }
procedure sleep(seconds: Double);

{ CLOCK_MONOTONIC, as `monotonic` -- see the unit header. }
function perf_counter: Double;

{ Seconds since the epoch to a UTC struct_time. A fractional or negative time
  rounds toward minus infinity, as CPython's does, so -0.5 is 23:59:59 the
  day before. The no-argument form is the current time. }
function gmtime(secs: Double): struct_time; overload;
function gmtime: struct_time; overload;
function gmtime(const secs: Variant): struct_time; overload;
function localtime(const secs: Variant): struct_time; overload;

{ Seconds since the epoch to LOCAL time: the zone TZ names, else
  /etc/localtime (a TZif file, footer rule included), with tm_isdst set. No
  zone to read -- a board, a container without one -- is UTC, which is also
  MicroPython's own localtime. The no-argument form is the current time. }
function localtime(secs: Double): struct_time; overload;
function localtime: struct_time; overload;

{ Local time to seconds since the epoch; a field out of range carries, and
  tm_isdst picks the pass through a repeated hour. }
function mktime(const t: Variant): Double;

{ `Thu Jan  1 00:00:00 1970`: of a tuple, or of seconds since the epoch. }
function asctime(const t: Variant = 0): AnsiString;
function ctime(secs: Double): AnsiString; overload;
function ctime: AnsiString; overload;

{ What strftime and strptime of this module and of datetime are made of. z and
  zc are the offset as +0530 and +05:30, zone its name. }
function _format(const fmt: AnsiString; y, m, d, h, mi, sec, us, wd, yd: Int64;
                 const z, zc, zone: AnsiString): AnsiString;
{ [y, m, d, h, mi, s, us, offset in seconds or None, its microseconds, zone or None] }
function _parse(const s, fmt: AnsiString): TPyList;
{ What local time adds to UTC at that instant. }
function _utc_offset(secs: Int64): Int64;
{ tzset: from now on the zone TZ names, None when it is not set. }
procedure _tz_set(const zone: Variant);

{ Parse `s` against `fmt`. Fields the format does not name default to
  CPython's 1900-01-01 00:00:00, and tm_isdst is -1. A mismatch, an
  out-of-range field or unconverted trailing text raises ValueError. }
function strptime(const s, fmt: AnsiString): struct_time;

{ Format `t`, or the current LOCAL time when it is omitted, as CPython does. }
{ t = 0: not given, now }
function strftime(const fmt: AnsiString; const t: Variant = 0): AnsiString;

{ MicroPython's extensions to `time` (and all of `utime`, which is this module
  under its old name -- lib/rtl/mimic_utime.py). A MicroPython program and its
  device drivers write `time.sleep_ms(10)` and `time.ticks_diff(...)`; NilPy is
  upward compatible with CPython, so carrying the extra names costs a CPython
  program nothing. The ticks are MicroPython's: they wrap at 2**30
  (TICKS_PERIOD), so ticks_diff and ticks_add are the ONLY correct arithmetic
  on them, exactly as its docs require. }
procedure sleep_ms(ms: Int64);
procedure sleep_us(us: Int64);
function ticks_ms: Int64;
function ticks_us: Int64;
function ticks_cpu: Int64;
function ticks_diff(ticks1, ticks2: Int64): Int64;
function ticks_add(ticks, delta: Int64): Int64;

{ Pascal surface: days from 1970-01-01 to a proleptic Gregorian date, and
  back. For Pascal programs. }
function DaysFromCivil(y, m, d: Int64): Int64;
procedure CivilFromDays(z: Int64; out y, m, d: Int64);

implementation

const
  { See the unit header on why these live here and why that is a limit. }
  PY_CLOCK_REALTIME  = 0;
  PY_CLOCK_MONOTONIC = 1;
  PY_CLOCK_PROCESS   = 2;
  NSEC_PER_SEC       = 1000000000;

{ Seconds and nanoseconds to one Double.

  The nanoseconds are divided BEFORE the addition, not after, so the sum is
  formed at the scale of the result. CLOCK_REALTIME's seconds are ~1.7e9 today,
  which needs 31 bits, and a Double's 53-bit mantissa leaves 22 bits for the
  fraction -- about 240 ns. That is the real floor on `time()` and it is
  CPython's floor too, for the same reason: a float carrying an absolute epoch
  has spent most of its precision on the integer part. `monotonic()` does not
  have this problem, its seconds being a small boot-relative number. }
function SecNsecToSeconds(sec, nsec: Int64): Double;
begin
  Result := Double(sec) + Double(nsec) / Double(NSEC_PER_SEC);
end;

function ReadClock(clockId: Integer): Double;
var sec, nsec: Int64;
begin
  sec := 0;
  nsec := 0;
  { A failing clock read returns 0.0 rather than raising. CPython would raise
    OSError, and matching that would be better -- but a clock this program
    cannot read is not a condition any caller here handles, and a frame loop
    that suddenly raises out of its timing call is a worse failure than one
    whose dt comes out zero. Revisit when something actually wants the error. }
  if PalClockGetTime(clockId, sec, nsec) <> 0 then
    Result := 0.0
  else
    Result := SecNsecToSeconds(sec, nsec);
end;

function monotonic: Double;
begin
  Result := ReadClock(PY_CLOCK_MONOTONIC);
end;

function time: Double;
begin
  Result := ReadClock(PY_CLOCK_REALTIME);
end;

function ReadClockNs(clockId: Integer): Int64;
var sec, nsec: Int64;
begin
  sec := 0;
  nsec := 0;
  if PalClockGetTime(clockId, sec, nsec) <> 0 then Result := 0
  else Result := sec * NSEC_PER_SEC + nsec;
end;

function time_ns: Int64;
begin
  Result := ReadClockNs(PY_CLOCK_REALTIME);
end;

function monotonic_ns: Int64;
begin
  Result := ReadClockNs(PY_CLOCK_MONOTONIC);
end;

function perf_counter_ns: Int64;
begin
  Result := ReadClockNs(PY_CLOCK_MONOTONIC);
end;

function process_time: Double;
begin
  Result := ReadClock(PY_CLOCK_PROCESS);
end;

function process_time_ns: Int64;
begin
  Result := ReadClockNs(PY_CLOCK_PROCESS);
end;

function thread_time: Double;
begin
  Result := ReadClock(3);
end;

function thread_time_ns: Int64;
begin
  Result := ReadClockNs(3);
end;

function clock_gettime_ns(clk_id: Integer): Int64;
var sec, nsec: Int64; r: Integer;
begin
  sec := 0;
  nsec := 0;
  r := PalClockGetTime(clk_id, sec, nsec);
  if r <> 0 then pyos_raise_oserror(-r);
  Result := sec * NSEC_PER_SEC + nsec;
end;

function clock_gettime(clk_id: Integer): Double;
begin
  Result := clock_gettime_ns(clk_id) / 1000000000.0;
end;

function clock_getres(clk_id: Integer): Double;
begin
  clock_gettime_ns(clk_id);               { is it there? }
  Result := 0.000000001;
end;

procedure clock_settime_ns(clk_id: Integer; time: Int64);
var r: Integer;
begin
  r := PalClockSetTime(clk_id, time div NSEC_PER_SEC, time mod NSEC_PER_SEC);
  if r <> 0 then pyos_raise_oserror(-r);
end;

procedure clock_settime(clk_id: Integer; time: Double);
begin
  clock_settime_ns(clk_id, Round(time * 1000000000.0));
end;

function clock_info.__repr__: AnsiString;
const TF: array[Boolean] of AnsiString = ('False', 'True');
begin
  Result := 'namespace(implementation=' + Chr(39) + &implementation + Chr(39) + ', monotonic=' + TF[monotonic] +
            ', adjustable=' + TF[adjustable] + ', resolution=1e-09)';
end;

function get_clock_info(const name: AnsiString): clock_info;
var id: AnsiString;
begin
  if name = 'time' then id := 'REALTIME'
  else if (name = 'monotonic') or (name = 'perf_counter') then id := 'MONOTONIC'
  else if name = 'process_time' then id := 'PROCESS_CPUTIME_ID'
  else if name = 'thread_time' then id := 'THREAD_CPUTIME_ID'
  else raise ValueError.Create('unknown clock');
  Result := clock_info.Create;
  Result.&implementation := 'clock_gettime(CLOCK_' + id + ')';
  Result.monotonic := id <> 'REALTIME';
  Result.adjustable := id = 'REALTIME';
  Result.resolution := 0.000000001;
end;

procedure sleep(seconds: Double);
var sec, nsec: Int64;
    whole: Double;
    till, left: Int64;
begin
  { A DELIBERATE, MEASURED DIVERGENCE, and in the permitted direction.
    `sleep(0)` returns at once in CPython too. `sleep(-1)` does NOT: CPython
    raises `ValueError: sleep length must be non-negative` (verified, 3.14).
    This accepts it and returns.

    NilPy is UPWARD compatible with CPython -- accepting what CPython rejects is
    a feature, one direction (CLAUDE.md; nilpy-semantics-divergences.md). The
    reason to take that latitude here rather than matching: the idiom this
    protects is `sleep(deadline - now())`, which goes negative exactly when the
    loop is already behind, and raising there converts a missed frame into a
    crash. Feeding a negative tv_nsec to nanosleep(2) is EINVAL besides.

    So code written for CPython behaves identically, and code written against
    this will not port back unchanged. That asymmetry is the point of the rule,
    not an oversight -- and it is why the differential fixture does NOT include
    a negative row: it would be a row the oracle cannot run. }
  { A BLOCKING POINT IS A PUMP POINT. Deferred work registered through
    platform.PalPendingDrain is delivered here, AFTER the wait rather than
    before it, because the events worth delivering are the ones that arrived
    DURING the window we just spent not looking. Draining first would run the
    callbacks on the queue as it was before the sleep and leave everything the
    sleep covered sitting until the next one.

    `sleep(0)` drains too and is the deliberate yield spelling: it returns at
    once, so a program that wants to service pending work without waiting has a
    spelling that costs nothing. It is also why the drain is on BOTH exits from
    this routine and not only the tail.

    Nil unless something installed it -- see platform.PalDrainPending. A program
    that registers no handler pays one pointer test.
    feature-s-interrupt-events-reach-python-outside-interrupt-context }
  if seconds <= 0.0 then
  begin
    PalDrainPending;
    Exit;
  end;
  whole := Int(seconds);
  sec := Trunc(whole);
  nsec := Trunc((seconds - whole) * Double(NSEC_PER_SEC));
  { Rounding can land exactly on a full second; nanosleep(2) requires
    tv_nsec < 1e9. }
  if nsec >= NSEC_PER_SEC then
  begin
    nsec := nsec - NSEC_PER_SEC;
    sec := sec + 1;
  end;
  if nsec < 0 then
    nsec := 0;
  { A signal ends the wait early; its handler runs in the drain, and unless that
    raised, the rest of the time follows, as in CPython }
  till := PalMonotonicMillis + Trunc(seconds * 1000.0);
  while (PalNanosleep(sec, nsec) = -4) and (PalPendingDrain <> nil) do
  begin
    PalDrainPending;
    left := till - PalMonotonicMillis;
    if left <= 0 then Exit;
    sec := left div 1000;
    nsec := (left mod 1000) * 1000000;
  end;
  PalDrainPending;
end;

const
  TICKS_PERIOD = Int64(1) shl 30;

procedure sleep_ms(ms: Int64);
begin
  if ms > 0 then sleep(ms / 1000.0);
end;

procedure sleep_us(us: Int64);
begin
  if us > 0 then sleep(us / 1000000.0);
end;

function ticks_ms: Int64;
begin
  Result := Trunc(monotonic * 1000.0) and (TICKS_PERIOD - 1);
end;

function ticks_us: Int64;
begin
  Result := Trunc(monotonic * 1000000.0) and (TICKS_PERIOD - 1);
end;

function ticks_cpu: Int64;
begin
  Result := ticks_us;
end;

{ MicroPython's definition: the signed distance in (-PERIOD/2, PERIOD/2]. }
function ticks_diff(ticks1, ticks2: Int64): Int64;
begin
  Result := ((ticks1 - ticks2 + (TICKS_PERIOD div 2)) and (TICKS_PERIOD - 1))
            - (TICKS_PERIOD div 2);
end;

function ticks_add(ticks, delta: Int64): Int64;
begin
  Result := (ticks + delta) and (TICKS_PERIOD - 1);
end;

function perf_counter: Double;
begin
  Result := ReadClock(PY_CLOCK_MONOTONIC);
end;

{ Howard Hinnant's days_from_civil / civil_from_days: exact over the whole
  proleptic Gregorian calendar with no table, and one algorithm in both
  directions, so a round trip cannot drift. }
function FloorDiv(a, b: Int64): Int64;
begin
  Result := a div b;
  if ((a mod b) <> 0) and ((a < 0) <> (b < 0)) then Result := Result - 1;
end;

function DaysFromCivil(y, m, d: Int64): Int64;
var era, yoe, doy, doe, mp: Int64;
begin
  if m <= 2 then y := y - 1;
  era := FloorDiv(y, 400);
  yoe := y - era * 400;
  if m > 2 then mp := m - 3 else mp := m + 9;
  doy := (153 * mp + 2) div 5 + d - 1;
  doe := yoe * 365 + yoe div 4 - yoe div 100 + doy;
  Result := era * 146097 + doe - 719468;
end;

procedure CivilFromDays(z: Int64; out y, m, d: Int64);
var era, doe, yoe, doy, mp: Int64;
begin
  z := z + 719468;
  era := FloorDiv(z, 146097);
  doe := z - era * 146097;
  yoe := (doe - doe div 1460 + doe div 36524 - doe div 146096) div 365;
  y := yoe + era * 400;
  doy := doe - (365 * yoe + yoe div 4 - yoe div 100);
  mp := (5 * doy + 2) div 153;
  d := doy - (153 * mp + 2) div 5 + 1;
  if mp < 10 then m := mp + 3 else m := mp - 9;
  if m <= 2 then y := y + 1;
end;

function IsLeap(y: Int64): Boolean;
begin
  Result := ((y mod 4) = 0) and (((y mod 100) <> 0) or ((y mod 400) = 0));
end;

function DaysInMonth(y, m: Int64): Int64;
begin
  case m of
    2: if IsLeap(y) then Result := 29 else Result := 28;
    4, 6, 9, 11: Result := 30;
  else
    Result := 31;
  end;
end;

{ The two derived fields, from the date. 1970-01-01 was a Thursday, which is 3
  counting from Monday = 0. }
constructor struct_time.Create;
begin
  tm_zone := pynone;
  tm_gmtoff := pynone;
end;

constructor struct_time.Create(const seq: Variant);
var l: TPyList;
begin
  tm_zone := pynone;
  tm_gmtoff := pynone;
  l := list(seq);
  if l.count < 9 then
    raise TypeError.Create('time.struct_time() takes an at least 9-sequence (' + IntToStr(l.count) + '-sequence given)');
  tm_year := pyvar_to_int(l.at(0));
  tm_mon := pyvar_to_int(l.at(1));
  tm_mday := pyvar_to_int(l.at(2));
  tm_hour := pyvar_to_int(l.at(3));
  tm_min := pyvar_to_int(l.at(4));
  tm_sec := pyvar_to_int(l.at(5));
  tm_wday := pyvar_to_int(l.at(6));
  tm_yday := pyvar_to_int(l.at(7));
  tm_isdst := pyvar_to_int(l.at(8));
  PXXObjRelease(Pointer(l));
end;

function StTuple(st: struct_time): TPyList;
begin
  Result := TPyList.Create;
  Result.append(st.tm_year);
  Result.append(st.tm_mon);
  Result.append(st.tm_mday);
  Result.append(st.tm_hour);
  Result.append(st.tm_min);
  Result.append(st.tm_sec);
  Result.append(st.tm_wday);
  Result.append(st.tm_yday);
  Result.append(st.tm_isdst);
  Result.FKind := PYSEQ_TUPLE;
end;

function struct_time.__getitem__(const k: Variant): Variant;
var i: Integer; l: TPyList; whole: Variant;
begin
  l := StTuple(Self);
  if pyvartag(k) = 7 then             { a slice }
  begin
    whole := TObject(l);
    Result := pyvar_getitem(whole, k);
    PXXObjRelease(Pointer(l));
    Exit;
  end;
  i := Integer(pyvar_to_int(k));
  if i < 0 then i := i + 9;
  if (i < 0) or (i > 8) then begin PXXObjRelease(Pointer(l)); raise IndexError.Create('tuple index out of range'); end;
  Result := l.at(i);
  PXXObjRelease(Pointer(l));
end;

function struct_time.__len__: Integer;
begin
  Result := 9;
end;

function struct_time.__iter__: TPyIter;
var l: TPyList;
begin
  l := StTuple(Self);
  Result := pyiter_of_list(l);
  PXXObjRelease(Pointer(l));
end;

function struct_time.__repr__: AnsiString;
begin
  Result := 'time.struct_time(tm_year=' + IntToStr(tm_year) + ', tm_mon=' + IntToStr(tm_mon) +
            ', tm_mday=' + IntToStr(tm_mday) + ', tm_hour=' + IntToStr(tm_hour) +
            ', tm_min=' + IntToStr(tm_min) + ', tm_sec=' + IntToStr(tm_sec) +
            ', tm_wday=' + IntToStr(tm_wday) + ', tm_yday=' + IntToStr(tm_yday) +
            ', tm_isdst=' + IntToStr(tm_isdst) + ')';
end;

function struct_time.__eq__(const o: Variant): Boolean;
var a, b: TPyList; i: Integer; ob: TObject;
begin
  Result := False;
  if pyvartag(o) <> 7 then Exit;
  ob := TObject(pyvarobj(o));
  if ob is struct_time then b := StTuple(struct_time(ob))
  else if (ob is TPyList) and (TPyList(ob).FKind = PYSEQ_TUPLE) then b := list(o)
  else Exit;
  a := StTuple(Self);
  Result := b.count = 9;
  for i := 0 to 8 do
    if Result and not (a.at(i) = b.at(i)) then Result := False;
  PXXObjRelease(Pointer(a));
  PXXObjRelease(Pointer(b));
end;

function struct_time.__hash__: Int64;
begin
  Result := ((((tm_year * 13 + tm_mon) * 32 + tm_mday) * 24 + tm_hour) * 60 + tm_min) * 61 + tm_sec;
end;

procedure FillDerived(st: struct_time);
var days: Int64;
begin
  days := DaysFromCivil(st.tm_year, st.tm_mon, st.tm_mday);
  st.tm_wday := Integer(days + 3 - FloorDiv(days + 3, 7) * 7);
  st.tm_yday := Integer(days - DaysFromCivil(st.tm_year, 1, 1) + 1);
end;

function gmtime(secs: Double): struct_time;
var whole, days, rem, y, m, d: Int64;
begin
  whole := Trunc(secs);
  if Double(whole) > secs then whole := whole - 1;
  days := FloorDiv(whole, 86400);
  rem := whole - days * 86400;
  CivilFromDays(days, y, m, d);
  Result := struct_time.Create;
  Result.tm_year := Integer(y);
  Result.tm_mon := Integer(m);
  Result.tm_mday := Integer(d);
  Result.tm_hour := Integer(rem div 3600);
  Result.tm_min := Integer((rem mod 3600) div 60);
  Result.tm_sec := Integer(rem mod 60);
  Result.tm_isdst := 0;
  Result.tm_zone := 'UTC';
  Result.tm_gmtoff := 0;
  FillDerived(Result);
end;

{ ---- local time ------------------------------------------------------------
  The zone is loaded ONCE, on the first localtime: TZ if set (a zone name under
  /usr/share/zoneinfo, an absolute path, or a POSIX rule such as
  `CET-1CEST,M3.5.0,M10.5.0/3`), else /etc/localtime. A TZif file supplies its
  transitions (the 64-bit v2 block when there is one) and, past the last of
  them, its footer rule -- which is ALL a "slim" zone file carries. }
var
  TzGiven, TzUnset: Boolean;     { tzset has been called; with no TZ in the environment }
  TzNamed: AnsiString;           { and with this in it }
  TzLoaded: Boolean;             { globals start zeroed }
  TzTrans: array of Int64;       { transition instants, UTC seconds }
  TzTransType: array of Integer; { the ttinfo each one switches to }
  TzOff: array of Int64;         { ttinfo: seconds EAST of UTC }
  TzDst: array of Integer;       { ttinfo: is_dst }
  TzAbbr: array of AnsiString;   { ttinfo: CET, CEST }
  TzRule: AnsiString;            { POSIX footer, '' when absent }

function TzBE(const b: AnsiString; at, n: Integer): Int64;
var i: Integer;
begin
  Result := 0;
  for i := 0 to n - 1 do Result := (Result shl 8) or Ord(b[at + i]);
  { sign-extend a 4-byte field }
  if (n = 4) and (Result >= $80000000) then Result := Result - $100000000;
end;

function TzReadFile(const path: AnsiString; out data: AnsiString): Boolean;
var fd: Integer; got: Int64; buf: array[0..4095] of Char; i: Integer;
begin
  data := '';
  Result := False;
  fd := PalOpen(PChar(path), 0, 0);
  if fd < 0 then Exit;
  repeat
    got := PalRead(fd, @buf[0], 4096);
    for i := 0 to Integer(got) - 1 do data := data + buf[i];
  until (got <= 0) or (Length(data) > 1048576);
  PalClose(fd);
  Result := (Length(data) >= 44) and (Copy(data, 1, 4) = 'TZif');
end;

procedure TzParseFile(const b: AnsiString);
var p, isut, isstd, leap, tcnt, ycnt, ccnt, tsz, i, e: Integer;
begin
  p := 1;                                          { 1-based header start }
  tsz := 4;
  if (b[5] >= '2') then
  begin
    { skip the v1 block to the v2 header, whose times are 8 bytes }
    isut := TzBE(b, p + 20, 4); isstd := TzBE(b, p + 24, 4);
    leap := TzBE(b, p + 28, 4); tcnt := TzBE(b, p + 32, 4);
    ycnt := TzBE(b, p + 36, 4); ccnt := TzBE(b, p + 40, 4);
    p := p + 44 + tcnt * 4 + tcnt + ycnt * 6 + ccnt + leap * 8 + isstd + isut;
    if (p + 44 > Length(b) + 1) or (Copy(b, p, 4) <> 'TZif') then Exit;
    tsz := 8;
  end;
  isut := TzBE(b, p + 20, 4); isstd := TzBE(b, p + 24, 4);
  leap := TzBE(b, p + 28, 4); tcnt := TzBE(b, p + 32, 4);
  ycnt := TzBE(b, p + 36, 4); ccnt := TzBE(b, p + 40, 4);
  p := p + 44;
  if p + tcnt * (tsz + 1) + ycnt * 6 > Length(b) + 1 then Exit;
  SetLength(TzTrans, tcnt); SetLength(TzTransType, tcnt);
  for i := 0 to tcnt - 1 do TzTrans[i] := TzBE(b, p + i * tsz, tsz);
  p := p + tcnt * tsz;
  for i := 0 to tcnt - 1 do TzTransType[i] := Ord(b[p + i]);
  p := p + tcnt;
  SetLength(TzOff, ycnt); SetLength(TzDst, ycnt); SetLength(TzAbbr, ycnt);
  for i := 0 to ycnt - 1 do
  begin
    TzOff[i] := TzBE(b, p + i * 6, 4);
    TzDst[i] := Ord(b[p + i * 6 + 4]);
    e := p + ycnt * 6 + Ord(b[p + i * 6 + 5]);
    while (e <= Length(b)) and (b[e] <> #0) do begin TzAbbr[i] := TzAbbr[i] + b[e]; Inc(e); end;
  end;
  p := p + ycnt * 6 + ccnt + leap * (tsz + 4) + isstd + isut;
  { the footer: "\n<rule>\n", v2+ only }
  if (tsz = 8) and (p <= Length(b)) and (b[p] = #10) then
  begin
    e := p + 1;
    while (e <= Length(b)) and (b[e] <> #10) do Inc(e);
    TzRule := Copy(b, p + 1, e - p - 1);
  end;
end;

procedure TzLoad;
var tz, data: AnsiString; i: Integer;
begin
  TzRule := '';
  if TzGiven then tz := TzNamed else tz := GetEnvironmentVariable('TZ');
  { SET but EMPTY is UTC (glibc, and so CPython) -- not the same as unset }
  if TzGiven then
  begin
    if not TzUnset and (tz = '') then Exit;
  end
  else if tz = '' then
    for i := 1 to GetEnvironmentVariableCount do
      if GetEnvironmentString(i) = 'TZ=' then Exit;
  if (tz <> '') and (tz[1] = ':') then tz := Copy(tz, 2, Length(tz));
  if tz = '' then
  begin
    if TzReadFile('/etc/localtime', data) then TzParseFile(data);
    Exit;
  end;
  if (tz[1] = '/') and TzReadFile(tz, data) then begin TzParseFile(data); Exit; end;
  if TzReadFile('/usr/share/zoneinfo/' + tz, data) then begin TzParseFile(data); Exit; end;
  TzRule := tz;                                    { a bare POSIX rule }
end;

{ POSIX rule pieces. A name is letters, or <...> with anything inside. }
procedure TzSkipName(const r: AnsiString; var i: Integer);
begin
  if (i <= Length(r)) and (r[i] = '<') then
  begin
    while (i <= Length(r)) and (r[i] <> '>') do Inc(i);
    Inc(i);
  end
  else
    while (i <= Length(r)) and (((r[i] >= 'A') and (r[i] <= 'Z')) or
                                ((r[i] >= 'a') and (r[i] <= 'z'))) do Inc(i);
end;

function TzRuleName(const r: AnsiString; i: Integer): AnsiString;
var e: Integer;
begin
  e := i;
  TzSkipName(r, e);
  if (i <= Length(r)) and (r[i] = '<') then Result := Copy(r, i + 1, e - i - 2)
  else Result := Copy(r, i, e - i);
end;

function TzNum(const r: AnsiString; var i: Integer): Int64;
begin
  Result := 0;
  while (i <= Length(r)) and (r[i] >= '0') and (r[i] <= '9') do
  begin
    Result := Result * 10 + Ord(r[i]) - Ord('0');
    Inc(i);
  end;
end;

{ [+-]hh[:mm[:ss]] as seconds, sign as written }
function TzHms(const r: AnsiString; var i: Integer): Int64;
var neg: Boolean;
begin
  neg := False;
  if (i <= Length(r)) and ((r[i] = '+') or (r[i] = '-')) then
  begin
    neg := r[i] = '-';
    Inc(i);
  end;
  Result := TzNum(r, i) * 3600;
  if (i <= Length(r)) and (r[i] = ':') then
  begin
    Inc(i); Result := Result + TzNum(r, i) * 60;
    if (i <= Length(r)) and (r[i] = ':') then begin Inc(i); Result := Result + TzNum(r, i); end;
  end;
  if neg then Result := -Result;
end;

{ `Mm.w.d[/time]` -> the UTC instant in year y, given the offset in effect
  just before it. False for the Jn / n forms, which this does not read. }
function TzRuleInstant(const r: AnsiString; var i: Integer; y, offBefore: Int64;
                       out inst: Int64): Boolean;
var m, w, d, first, dow1, mday, secs: Int64;
begin
  Result := False;
  inst := 0;
  if (i > Length(r)) or (r[i] <> 'M') then Exit;
  Inc(i); m := TzNum(r, i);
  if (i > Length(r)) or (r[i] <> '.') then Exit;
  Inc(i); w := TzNum(r, i);
  if (i > Length(r)) or (r[i] <> '.') then Exit;
  Inc(i); d := TzNum(r, i);
  secs := 7200;                                    { 02:00 by default }
  if (i <= Length(r)) and (r[i] = '/') then begin Inc(i); secs := TzHms(r, i); end;
  if (m < 1) or (m > 12) then Exit;
  first := DaysFromCivil(y, m, 1);
  { weekday of the 1st, Sunday = 0; 1970-01-01 was a Thursday }
  dow1 := first + 4 - FloorDiv(first + 4, 7) * 7;
  mday := 1 + (d - dow1 + 7) mod 7 + (w - 1) * 7;
  while mday > DaysInMonth(y, m) do mday := mday - 7;
  inst := (DaysFromCivil(y, m, mday)) * 86400 + secs - offBefore;
  Result := True;
end;

{ The offset (seconds east) and dst flag a POSIX rule gives instant t. }
function TzRuleOffset(const r: AnsiString; t: Int64; out isdst: Integer; out name: AnsiString): Int64;
var i: Integer; dstName: AnsiString; stdOff, dstOff, y, mo, d, s1, s2: Int64; hasDst: Boolean;
begin
  isdst := 0;
  i := 1;
  name := TzRuleName(r, i);
  TzSkipName(r, i);
  stdOff := -TzHms(r, i);                          { POSIX offsets are WEST }
  Result := stdOff;
  if i > Length(r) then Exit;
  dstName := TzRuleName(r, i);
  TzSkipName(r, i);
  dstOff := stdOff + 3600;
  if (i <= Length(r)) and (r[i] <> ',') then dstOff := -TzHms(r, i);
  hasDst := (i <= Length(r)) and (r[i] = ',');
  if not hasDst then Exit;
  Inc(i);
  CivilFromDays(FloorDiv(t + stdOff, 86400), y, mo, d);
  if not TzRuleInstant(r, i, y, stdOff, s1) then Exit;
  if (i > Length(r)) or (r[i] <> ',') then Exit;
  Inc(i);
  if not TzRuleInstant(r, i, y, dstOff, s2) then Exit;
  if s1 < s2 then hasDst := (t >= s1) and (t < s2)     { northern }
  else hasDst := not ((t >= s2) and (t < s1));         { southern }
  if hasDst then begin Result := dstOff; isdst := 1; name := dstName; end;
end;

procedure _tz_set(const zone: Variant);
begin
  TzLoaded := False;
  TzGiven := True;
  TzUnset := pyvartag(zone) = 0;
  TzNamed := '';
  if not TzUnset then TzNamed := VariantToStr(zone);
  TzRule := '';
  SetLength(TzTrans, 0); SetLength(TzTransType, 0);
  SetLength(TzOff, 0); SetLength(TzDst, 0); SetLength(TzAbbr, 0);
end;

function TzOffsetAt(t: Int64; out isdst: Integer; out name: AnsiString): Int64;
var lo, hi, mid, k: Integer;
{$ifdef PXX_THREADSAFE}
  ours: Boolean;
{$endif}
begin
  if not TzLoaded then
  begin
    {$ifdef PXX_THREADSAFE}
    if PyThreadsOn then
    begin
      ours := PyCacheEnter;
      if not TzLoaded then TzLoad;
      TzLoaded := True;
      if ours then PyCacheLeave;
    end else
    {$endif}
    begin
      TzLoad;
      TzLoaded := True;
    end;
  end;
  name := 'UTC';
  isdst := 0;
  Result := 0;
  if Length(TzOff) = 0 then
  begin
    if TzRule <> '' then Result := TzRuleOffset(TzRule, t, isdst, name);
    Exit;
  end;
  if (Length(TzTrans) = 0) or (t < TzTrans[0]) then
  begin
    { before the first transition: the first standard-time type }
    k := 0;
    while (k < Length(TzDst)) and (TzDst[k] <> 0) do Inc(k);
    if k >= Length(TzDst) then k := 0;
    if (Length(TzTrans) = 0) and (TzRule <> '') then
    begin
      Result := TzRuleOffset(TzRule, t, isdst, name);
      Exit;
    end;
    Result := TzOff[k]; isdst := TzDst[k]; name := TzAbbr[k];
    Exit;
  end;
  if (t >= TzTrans[High(TzTrans)]) and (TzRule <> '') then
  begin
    Result := TzRuleOffset(TzRule, t, isdst, name);
    Exit;
  end;
  lo := 0; hi := High(TzTrans);
  while lo < hi do
  begin
    mid := (lo + hi + 1) div 2;
    if TzTrans[mid] <= t then lo := mid else hi := mid - 1;
  end;
  k := TzTransType[lo];
  if (k >= 0) and (k < Length(TzOff)) then
  begin
    Result := TzOff[k]; isdst := TzDst[k]; name := TzAbbr[k];
  end;
end;

function localtime(secs: Double): struct_time;
var whole, off: Int64; dst: Integer; nm: AnsiString;
begin
  whole := Trunc(secs);
  if Double(whole) > secs then whole := whole - 1;
  off := TzOffsetAt(whole, dst, nm);
  Result := gmtime(Double(whole + off));
  Result.tm_isdst := dst;
  Result.tm_zone := nm;
  Result.tm_gmtoff := off;
end;

{ an untyped argument, where None is the time now }
function gmtime(const secs: Variant): struct_time;
begin
  if pyvartag(secs) = 0 then Result := gmtime(time())
  else Result := gmtime(pyvar_to_float(secs));
end;

function localtime(const secs: Variant): struct_time;
begin
  if pyvartag(secs) = 0 then Result := localtime(time())
  else Result := localtime(pyvar_to_float(secs));
end;

function gmtime: struct_time;
begin
  Result := gmtime(time());
end;

function localtime: struct_time;
begin
  Result := localtime(time);
end;

function _utc_offset(secs: Int64): Int64;
var dst: Integer; nm: AnsiString;
begin
  Result := TzOffsetAt(secs, dst, nm);
end;

const
  MonthNames: array[1..12] of AnsiString = ('January', 'February', 'March', 'April', 'May',
    'June', 'July', 'August', 'September', 'October', 'November', 'December');
  DayNames: array[0..6] of AnsiString = ('Monday', 'Tuesday', 'Wednesday', 'Thursday',
    'Friday', 'Saturday', 'Sunday');

{ A struct_time, or a tuple of nine as the program wrote it. }
function StOf(const t: Variant; out owned: Boolean): struct_time;
var o: TObject;
begin
  owned := False;
  if pyvartag(t) = 7 then
  begin
    o := TObject(pyvarobj(t));
    if o is struct_time then begin Result := struct_time(o); Exit; end;
    if (o is TPyList) and (TPyList(o).FKind = PYSEQ_TUPLE) then
    begin
      owned := True;
      Result := struct_time.Create(t);
      Exit;
    end;
  end;
  raise TypeError.Create('Tuple or struct_time argument required');
end;

{ Seconds since the epoch of a local wall clock; isdst says which pass when the
  hour is there twice, and which side when it is not there at all. }
function LocalToEpoch(wall: Int64; isdst: Integer): Int64;
var a, b, o1, o2: Int64; d1, d2: Integer; nm: AnsiString;
begin
  o1 := TzOffsetAt(wall - 86400, d1, nm);
  o2 := TzOffsetAt(wall + 86400, d2, nm);
  a := wall - o1;
  b := wall - o2;
  if TzOffsetAt(a, d1, nm) = o1 then
  begin
    { unsaid is standard time, glibc's answer }
    if (o1 <> o2) and (TzOffsetAt(b, d2, nm) = o2) and ((d2 <> 0) = (isdst > 0)) and (d1 <> d2) then
      Result := b
    else
      Result := a;
  end
  else if TzOffsetAt(b, d2, nm) = o2 then Result := b
  else Result := a;
end;

function mktime(const t: Variant): Double;
var st: struct_time; owned: Boolean; y, m: Int64;
begin
  st := StOf(t, owned);
  { the month carries into the year, all else into the seconds }
  m := st.tm_mon - 1;
  y := st.tm_year + FloorDiv(m, 12);
  m := m - FloorDiv(m, 12) * 12 + 1;
  Result := LocalToEpoch((DaysFromCivil(y, m, 1) + st.tm_mday - 1) * 86400 +
                         Int64(st.tm_hour) * 3600 + Int64(st.tm_min) * 60 + st.tm_sec, st.tm_isdst);
  if owned then PXXObjRelease(Pointer(st));
end;

function Pad(v: Int64; width: Integer): AnsiString;
begin
  Result := IntToStr(v);
  while Length(Result) < width do Result := '0' + Result;
end;

function PadSp(v: Int64): AnsiString;
begin
  Result := IntToStr(v);
  if Length(Result) < 2 then Result := ' ' + Result;
end;

{ ISO 8601: week 1 holds the year's first Thursday. }
procedure IsoWeek(y, yd, wd: Int64; out iy, iw: Int64);
var len: Int64;
begin
  iy := y;
  iw := FloorDiv(yd - 1 - wd + 10, 7);
  if iw < 1 then
  begin
    iy := y - 1;
    len := 365;
    if IsLeap(iy) then len := 366;
    iw := FloorDiv(yd + len - 1 - wd + 10, 7);
  end
  else if iw = 53 then
  begin
    len := 365;
    if IsLeap(y) then len := 366;
    { that Thursday is in the next year }
    if yd - 1 - wd + 3 >= len then begin iy := y + 1; iw := 1; end;
  end;
end;

function _format(const fmt: AnsiString; y, m, d, h, mi, sec, us, wd, yd: Int64;
                 const z, zc, zone: AnsiString): AnsiString;
var j: Integer; c: Char; h12, iy, iw: Int64; ap, t: AnsiString;
begin
  Result := '';
  h12 := (h + 11) mod 12 + 1;
  if h < 12 then ap := 'AM' else ap := 'PM';
  j := 1;
  while j <= Length(fmt) do
  begin
    c := fmt[j];
    Inc(j);
    if (c <> '%') or (j > Length(fmt)) then begin Result := Result + c; Continue; end;
    c := fmt[j];
    Inc(j);
    case c of
      'Y': t := Pad(y, 4);
      'm': t := Pad(m, 2);
      'd': t := Pad(d, 2);
      'H': t := Pad(h, 2);
      'M': t := Pad(mi, 2);
      'S': t := Pad(sec, 2);
      'f': t := Pad(us, 6);
      'j': t := Pad(yd, 3);
      'y': t := Pad(y mod 100, 2);
      'C': t := Pad(y div 100, 2);
      'I': t := Pad(h12, 2);
      'p': t := ap;
      'P': t := LowerCase(ap);
      'a': t := Copy(DayNames[wd], 1, 3);
      'A': t := DayNames[wd];
      'b', 'h': t := Copy(MonthNames[m], 1, 3);
      'B': t := MonthNames[m];
      'e': t := PadSp(d);
      'k': t := PadSp(h);
      'l': t := PadSp(h12);
      'w': t := IntToStr((wd + 1) mod 7);
      'u': t := IntToStr(wd + 1);
      'U': t := Pad((yd + 6 - (wd + 1) mod 7) div 7, 2);
      'W': t := Pad((yd + 6 - wd) div 7, 2);
      'G', 'V':
        begin
          IsoWeek(y, yd, wd, iy, iw);
          if c = 'G' then t := Pad(iy, 4) else t := Pad(iw, 2);
        end;
      'z': t := z;
      'Z': t := zone;
      'D', 'x': t := Pad(m, 2) + '/' + Pad(d, 2) + '/' + Pad(y mod 100, 2);
      'F': t := Pad(y, 4) + '-' + Pad(m, 2) + '-' + Pad(d, 2);
      'T', 'X': t := Pad(h, 2) + ':' + Pad(mi, 2) + ':' + Pad(sec, 2);
      'R': t := Pad(h, 2) + ':' + Pad(mi, 2);
      'r': t := Pad(h12, 2) + ':' + Pad(mi, 2) + ':' + Pad(sec, 2) + ' ' + ap;
      'c': t := Copy(DayNames[wd], 1, 3) + ' ' + Copy(MonthNames[m], 1, 3) + ' ' + PadSp(d) + ' ' +
                Pad(h, 2) + ':' + Pad(mi, 2) + ':' + Pad(sec, 2) + ' ' + IntToStr(y);
      's': t := IntToStr(LocalToEpoch((DaysFromCivil(y, m, d) * 24 + h) * 3600 + mi * 60 + sec, -1));
      'n': t := #10;
      't': t := #9;
      '%': t := '%';
      ':':
        if (j <= Length(fmt)) and (fmt[j] = 'z') then begin t := zc; Inc(j); end
        else t := '%:';
    else
      t := '%' + c;
    end;
    Result := Result + t;
  end;
end;

function ZoneText(const st: struct_time; const sep: AnsiString): AnsiString;
var n: Int64;
begin
  Result := '';
  if pyvartag(st.tm_gmtoff) = 0 then n := 0 else n := pyvar_to_int(st.tm_gmtoff);
  if n < 0 then begin Result := '-'; n := -n; end else Result := '+';
  Result := Result + Pad(n div 3600, 2) + sep + Pad(n div 60 mod 60, 2);
end;

function AtLeast1(v: Integer): Integer;
begin
  if v < 1 then Result := 1 else Result := v;
end;

function strftime(const fmt: AnsiString; const t: Variant): AnsiString;
var st: struct_time; owned: Boolean; zone: AnsiString; dst: Integer; off: Int64;
begin
  if (pyvartag(t) = 0) or (pyvartag(t) in [1, 2]) and (pyvar_to_int(t) = 0) then
  begin
    st := localtime(time);
    Result := strftime(fmt, st);
    PXXObjRelease(Pointer(st));
    Exit;
  end;
  st := StOf(t, owned);
  if (st.tm_mon < 0) or (st.tm_mon > 12) then raise ValueError.Create('month out of range');
  if (st.tm_mday < 0) or (st.tm_mday > 31) then raise ValueError.Create('day of month out of range');
  if (st.tm_hour < 0) or (st.tm_hour > 23) then raise ValueError.Create('hour out of range');
  if (st.tm_min < 0) or (st.tm_min > 59) then raise ValueError.Create('minute out of range');
  if (st.tm_sec < 0) or (st.tm_sec > 61) then raise ValueError.Create('seconds out of range');
  if (st.tm_yday < 0) or (st.tm_yday > 366) then raise ValueError.Create('day of year out of range');
  if pyvartag(st.tm_zone) = 0 then
  begin
    { a tuple says nothing of its zone: the local one, by its own tm_isdst }
    off := TzOffsetAt(DaysFromCivil(st.tm_year, AtLeast1(st.tm_mon), AtLeast1(st.tm_mday)) * 86400, dst, zone);
  end
  else
  begin
    off := pyvar_to_int(st.tm_gmtoff);
    zone := VariantToStr(st.tm_zone);
  end;
  if owned then st.tm_gmtoff := off;
  Result := _format(fmt, st.tm_year, AtLeast1(st.tm_mon), AtLeast1(st.tm_mday), st.tm_hour, st.tm_min,
                    st.tm_sec, 0, (st.tm_wday mod 7 + 7) mod 7, AtLeast1(st.tm_yday),
                    ZoneText(st, ''), ZoneText(st, ':'), zone);
  if owned then PXXObjRelease(Pointer(st));
end;

function asctime(const t: Variant): AnsiString;
begin
  Result := strftime('%c', t);
end;

function ctime(secs: Double): AnsiString;
var st: struct_time;
begin
  st := localtime(secs);
  Result := strftime('%c', st);
  PXXObjRelease(Pointer(st));
end;

function ctime: AnsiString;
begin
  Result := strftime('%c');
end;

function StrptimeMismatch(const s, fmt: AnsiString): ValueError;
begin
  Result := ValueError.Create('time data ' + pyrepr_of(s) + ' does not match format ' + pyrepr_of(fmt));
end;

function IsSpace(c: Char): Boolean;
begin
  Result := (c = ' ') or ((c >= #9) and (c <= #13));
end;

{ The longest run of at most w digits at i whose value is lo..hi, as CPython's
  patterns take it (`%m` of "13" is 1 and leaves the 3); -1 when there is none. }
function TakeNum(const s: AnsiString; var i: Integer; w, lo, hi: Integer): Int64;
var n, k: Integer; v: Int64;
begin
  Result := -1;
  n := 0;
  while (n < w) and (i + n <= Length(s)) and (s[i + n] >= '0') and (s[i + n] <= '9') do Inc(n);
  while n > 0 do
  begin
    v := 0;
    for k := 0 to n - 1 do v := v * 10 + Ord(s[i + k]) - 48;
    if (v >= lo) and (v <= hi) then begin Result := v; i := i + n; Exit; end;
    Dec(n);
  end;
end;

{ Does `name`, or its first three letters, stand in s at i in any case? }
function TakeName(const s: AnsiString; var i: Integer; const name: AnsiString; short: Boolean): Boolean;
var n: Integer;
begin
  n := Length(name);
  if short then n := 3;
  Result := LowerCase(Copy(s, i, n)) = LowerCase(Copy(name, 1, n));
  if Result then i := i + n;
end;

{ +hh:mm[:ss[.ffffff]], +hhmm[ss], Z. }
function TakeOffset(const s: AnsiString; var i: Integer; out secs, us: Int64): Boolean;
var neg, colon: Boolean; h, m, x, k: Integer;
begin
  Result := False;
  secs := 0; us := 0;
  if i > Length(s) then Exit;
  if (s[i] = 'Z') or (s[i] = 'z') then begin Inc(i); Result := True; Exit; end;
  if (s[i] <> '+') and (s[i] <> '-') then Exit;
  neg := s[i] = '-';
  k := i + 1;
  if (k + 1 > Length(s)) or not ((s[k + 1] >= '0') and (s[k + 1] <= '9')) then Exit;
  h := TakeNum(s, k, 2, 0, 99);
  colon := (k <= Length(s)) and (s[k] = ':');
  if colon then Inc(k);
  if (h < 0) or (k + 1 > Length(s)) then Exit;
  m := TakeNum(s, k, 2, 0, 59);
  if m < 0 then Exit;
  secs := h * 3600 + m * 60;
  x := k;
  if colon and (x <= Length(s)) and (s[x] = ':') then Inc(x);
  if (x > k) or not colon then
  begin
    h := x;
    m := TakeNum(s, x, 2, 0, 59);
    if (m >= 0) and (x = h + 2) then
    begin
      secs := secs + m;
      k := x;
      if (x < Length(s)) and (s[x] = '.') and (s[x + 1] >= '0') and (s[x + 1] <= '9') then
      begin
        Inc(x);
        h := 0;
        while (h < 6) and (x <= Length(s)) and (s[x] >= '0') and (s[x] <= '9') do
        begin
          us := us * 10 + Ord(s[x]) - 48;
          Inc(x); Inc(h);
        end;
        while h < 6 do begin us := us * 10; Inc(h); end;
        k := x;
      end;
    end;
  end;
  if neg then begin secs := -secs; us := -us; end;
  i := k;
  Result := True;
end;

function _parse(const s, fmt: AnsiString): TPyList;
var i, j, k, n: Integer; c: Char; f, zone: AnsiString; ok, haveOff: Boolean;
    tzn: AnsiString;
    y, m, d, h, mi, sec, us, h12, ap, yday, wd, wkU, wkW, iy, iw, v, off, offUs, first: Int64;
begin
  { the composite directives, written out }
  f := '';
  j := 1;
  while j <= Length(fmt) do
  begin
    if (fmt[j] = '%') and (j < Length(fmt)) then
    begin
      case fmt[j + 1] of
        'T', 'X': f := f + '%H:%M:%S';
        'D', 'x': f := f + '%m/%d/%y';
        'F': f := f + '%Y-%m-%d';
        'R': f := f + '%H:%M';
        'r': f := f + '%I:%M:%S %p';
        'c': f := f + '%a %b %d %H:%M:%S %Y';
      else
        f := f + '%' + fmt[j + 1];
      end;
      j := j + 2;
    end
    else begin f := f + fmt[j]; Inc(j); end;
  end;
  y := -1; m := 1; d := 1; h := 0; mi := 0; sec := 0; us := 0; h12 := -1; ap := -1;
  yday := -1; wd := -1; wkU := -1; wkW := -1; iy := -1; iw := -1;
  off := 0; offUs := 0; haveOff := False; zone := '';
  i := 1;
  j := 1;
  while j <= Length(f) do
  begin
    c := f[j];
    Inc(j);
    if IsSpace(c) then
    begin
      { format whitespace is one or more of any }
      while (j <= Length(f)) and IsSpace(f[j]) do Inc(j);
      if (i > Length(s)) or not IsSpace(s[i]) then raise StrptimeMismatch(s, fmt);
      while (i <= Length(s)) and IsSpace(s[i]) do Inc(i);
      Continue;
    end;
    if c <> '%' then
    begin
      if (i > Length(s)) or (LowerCase(s[i]) <> LowerCase(c)) then raise StrptimeMismatch(s, fmt);
      Inc(i);
      Continue;
    end;
    if j > Length(f) then raise ValueError.Create('stray % in format ' + pyrepr_of(fmt));
    c := f[j];
    Inc(j);
    ok := True;
    v := 0;
    case c of
      'Y': begin n := i; y := TakeNum(s, i, 4, 0, 9999); ok := i = n + 4; end;
      'G': begin n := i; iy := TakeNum(s, i, 4, 0, 9999); ok := i = n + 4; end;
      'm': begin v := TakeNum(s, i, 2, 1, 12); m := v; end;
      'd', 'e':
        begin
          if (i <= Length(s)) and (s[i] = ' ') then Inc(i);
          v := TakeNum(s, i, 2, 1, 31);
          d := v;
        end;
      'H': begin v := TakeNum(s, i, 2, 0, 23); h := v; end;
      'I': begin v := TakeNum(s, i, 2, 1, 12); h12 := v; end;
      'M': begin v := TakeNum(s, i, 2, 0, 59); mi := v; end;
      'S': begin v := TakeNum(s, i, 2, 0, 61); sec := v; end;
      'f':
        begin
          n := i;
          v := TakeNum(s, i, 6, 0, 999999);
          us := v;
          for k := i - n to 5 do us := us * 10;
        end;
      'y':
        begin
          n := i;
          v := TakeNum(s, i, 2, 0, 99);
          ok := i = n + 2;
          if v < 69 then y := v + 2000 else y := v + 1900;
        end;
      'j': begin v := TakeNum(s, i, 3, 1, 366); yday := v; end;
      'U': begin v := TakeNum(s, i, 2, 0, 53); wkU := v; end;
      'W': begin v := TakeNum(s, i, 2, 0, 53); wkW := v; end;
      'V': begin v := TakeNum(s, i, 2, 1, 53); iw := v; end;
      'w': begin v := TakeNum(s, i, 1, 0, 6); wd := (v + 6) mod 7; end;
      'u': begin v := TakeNum(s, i, 1, 1, 7); wd := v - 1; end;
      'b', 'h', 'B':
        begin
          ok := False;
          for k := 1 to 12 do
            if (not ok) and TakeName(s, i, MonthNames[k], c <> 'B') then begin ok := True; m := k; end;
        end;
      'a', 'A':
        begin
          ok := False;
          for k := 0 to 6 do
            if (not ok) and TakeName(s, i, DayNames[k], c = 'a') then begin ok := True; wd := k; end;
        end;
      'p':
        begin
          if LowerCase(Copy(s, i, 2)) = 'am' then ap := 0
          else if LowerCase(Copy(s, i, 2)) = 'pm' then ap := 1
          else ok := False;
          i := i + 2;
        end;
      'z': begin ok := TakeOffset(s, i, off, offUs); haveOff := True; end;
      'Z':
        begin
          n := i;
          while (i <= Length(s)) and (((s[i] >= 'A') and (s[i] <= 'Z')) or ((s[i] >= 'a') and (s[i] <= 'z'))) do Inc(i);
          zone := Copy(s, n, i - n);
          ok := (LowerCase(zone) = 'utc') or (LowerCase(zone) = 'gmt');
          if not ok then
          begin
            { this zone's own two names }
            TzOffsetAt(ReadClockNs(PY_CLOCK_REALTIME) div NSEC_PER_SEC, k, tzn);
            ok := LowerCase(zone) = LowerCase(tzn);
            if not ok then
            begin
              TzOffsetAt(ReadClockNs(PY_CLOCK_REALTIME) div NSEC_PER_SEC + 182 * 86400, k, tzn);
              ok := LowerCase(zone) = LowerCase(tzn);
            end;
          end;
        end;
      '%':
        begin
          ok := (i <= Length(s)) and (s[i] = '%');
          Inc(i);
        end;
    else
      raise ValueError.Create(pyrepr_of(AnsiString(c)) + ' is a bad directive in format ' + pyrepr_of(fmt));
    end;
    if (not ok) or (v < 0) then raise StrptimeMismatch(s, fmt);
  end;
  if i <= Length(s) then
    raise ValueError.Create('unconverted data remains: ' + Copy(s, i, Length(s) - i + 1));
  if h12 >= 0 then
  begin
    h := h12 mod 12;
    if ap = 1 then h := h + 12;
  end;
  if (iy >= 0) and (iw >= 0) and (wd >= 0) then
  begin
    { the Monday of ISO week 1, then on }
    first := DaysFromCivil(iy, 1, 4);
    first := first - (first + 3 - FloorDiv(first + 3, 7) * 7);
    CivilFromDays(first + (iw - 1) * 7 + wd, y, m, d);
  end;
  if y < 0 then y := 1900;
  if ((wkU >= 0) or (wkW >= 0)) and (wd >= 0) and (yday < 0) then
  begin
    first := DaysFromCivil(y, 1, 1);
    v := first + 3 - FloorDiv(first + 3, 7) * 7;           { its weekday, Monday 0 }
    if wkW >= 0 then yday := (wkW - 1) * 7 + (7 - v) mod 7 + wd + 1
    else yday := (wkU - 1) * 7 + (6 - v + 7) mod 7 + (wd + 1) mod 7 + 1;
  end;
  if yday > -1 then CivilFromDays(DaysFromCivil(y, 1, 1) + yday - 1, y, m, d);
  if d > DaysInMonth(y, m) then
    raise ValueError.Create('day ' + IntToStr(d) + ' must be in range 1..' + IntToStr(DaysInMonth(y, m)) +
      ' for month ' + IntToStr(m) + ' in year ' + IntToStr(y));
  Result := TPyList.Create;
  Result.append(y); Result.append(m); Result.append(d);
  Result.append(h); Result.append(mi); Result.append(sec); Result.append(us);
  if haveOff then Result.append(off) else Result.append(pynone);
  Result.append(offUs);
  if zone <> '' then Result.append(zone) else Result.append(pynone);
end;

function strptime(const s, fmt: AnsiString): struct_time;
var l: TPyList;
begin
  l := _parse(s, fmt);
  Result := struct_time.Create;
  Result.tm_year := pyvar_to_int(l.at(0));
  Result.tm_mon := pyvar_to_int(l.at(1));
  Result.tm_mday := pyvar_to_int(l.at(2));
  Result.tm_hour := pyvar_to_int(l.at(3));
  Result.tm_min := pyvar_to_int(l.at(4));
  Result.tm_sec := pyvar_to_int(l.at(5));
  Result.tm_isdst := -1;
  if pyvartag(l.at(7)) <> 0 then Result.tm_gmtoff := l.at(7);
  if pyvartag(l.at(9)) <> 0 then
  begin
    Result.tm_zone := l.at(9);
    { a zone named is standard or summer time }
    if (LowerCase(VariantToStr(l.at(9))) = 'utc') or (LowerCase(VariantToStr(l.at(9))) = 'gmt') then
      Result.tm_isdst := 0;
  end;
  PXXObjRelease(Pointer(l));
  FillDerived(Result);
end;

end.
