{ SPDX-License-Identifier: Zlib }
unit baseunix;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ Minimal FPC-compatible BaseUnix shim (feature-synapse-compile-check).

  Files, directories, processes, users and time over the platform layer, so it
  runs wherever that does. A call answers -1 on failure and leaves the error
  number in fpgeterrno, as FPC's do. Not here: signal actions (unit Signals has
  fpSignal), resource limits, fpOpenDir. }

interface

type
  cint8 = ShortInt; cuint8 = Byte; cint16 = SmallInt; cuint16 = Word;
  cint32 = LongInt; cuint32 = LongWord; cint64 = Int64; cuint64 = QWord;
  cint    = LongInt;
  pcint   = ^cint;
  cuint   = LongWord;
  clong   = NativeInt;
  culong  = NativeUInt;
  size_t  = NativeUInt;
  ssize_t = NativeInt;
  TSize   = size_t;
  TSSize  = ssize_t;
  off_t   = Int64;      TOff  = off_t;
  mode_t  = cint;       TMode = mode_t;
  pid_t   = cint;       TPid  = pid_t;   pPid = ^TPid;
  uid_t   = LongWord;   TUid  = uid_t;
  gid_t   = LongWord;   TGid  = gid_t;
  dev_t   = QWord;      TDev  = dev_t;
  ino_t   = QWord;      TIno  = ino_t;
  nlink_t = QWord;      TNlink = nlink_t;
  time_t  = Int64;      TTime = time_t;  pTime = ^time_t;

  { The fields every target has; sizes and order are this unit's own }
  stat = record
    st_dev:     dev_t;
    st_ino:     ino_t;
    st_nlink:   nlink_t;
    st_mode:    mode_t;
    st_uid:     uid_t;
    st_gid:     gid_t;
    st_rdev:    dev_t;
    st_size:    off_t;
    st_blksize: clong;
    st_blocks:  Int64;
    st_atime:   time_t;
    st_atime_nsec: culong;
    st_mtime:   time_t;
    st_mtime_nsec: culong;
    st_ctime:   time_t;
    st_ctime_nsec: culong;
  end;
  TStat = stat;
  PStat = ^stat;

  timespec = record
    tv_sec:  time_t;
    tv_nsec: clong;
  end;
  TTimeSpec = timespec;
  PTimeSpec = ^timespec;

  utimbuf = record
    actime:  time_t;
    modtime: time_t;
  end;
  TUTimBuf = utimbuf;
  PUTimBuf = ^utimbuf;

  TFilDes = array[0..1] of cint;
  PFilDes = ^TFilDes;

  ptimeval  = ^timeval;
  ptimezone = ^timezone;

  timeval = record
    tv_sec:  Int64;   { seconds since the Unix epoch }
    tv_usec: Int64;   { microseconds }
  end;
  TTimeVal = timeval;
  PTimeVal = ptimeval;

  timezone = record
    tz_minuteswest: cint;
    tz_dsttime:     cint;
  end;
  TTimeZone = timezone;
  PTimeZone = ptimezone;

{ Fills tp with the current wall-clock time. tzp is accepted for signature
  compatibility and ignored (CLOCK_REALTIME carries no zone). Returns 0 on
  success, -1 on failure. }
function fpgettimeofday(tp: ptimeval; tzp: ptimezone): cint;
{ The value of an environment variable, nil when it is not set }
function fpgetenv(name: PChar): PChar;
function fpsettimeofday(tp: ptimeval; tzp: ptimezone): cint;

const
  O_RDONLY = 0;       O_WRONLY = 1;       O_RDWR   = 2;
  O_CREAT  = &100;    O_EXCL   = &200;    O_NOCTTY = &400;
  O_TRUNC  = &1000;   O_APPEND = &2000;   O_NONBLOCK = &4000;
  O_NDELAY = O_NONBLOCK;                  O_SYNC   = &10000;

  SEEK_SET = 0;  SEEK_CUR = 1;  SEEK_END = 2;

  S_IFMT  = &170000;
  S_IFSOCK = &140000;  S_IFLNK = &120000;  S_IFREG = &100000;  S_IFBLK = &60000;
  S_IFDIR = &40000;    S_IFCHR = &20000;   S_IFIFO = &10000;
  S_ISUID = &4000;     S_ISGID = &2000;    S_ISVTX = &1000;
  S_IRUSR = &400;      S_IWUSR = &200;     S_IXUSR = &100;     S_IRWXU = &700;
  S_IRGRP = &40;       S_IWGRP = &20;      S_IXGRP = &10;      S_IRWXG = &70;
  S_IROTH = &4;        S_IWOTH = &2;       S_IXOTH = &1;       S_IRWXO = &7;

  R_OK = 4;  W_OK = 2;  X_OK = 1;  F_OK = 0;

  F_DUPFD = 0;  F_GETFD = 1;  F_SETFD = 2;  F_GETFL = 3;  F_SETFL = 4;
  FD_CLOEXEC = 1;

  WNOHANG = 1;  WUNTRACED = 2;

  SIGHUP = 1;    SIGINT = 2;    SIGQUIT = 3;   SIGILL = 4;    SIGTRAP = 5;
  SIGABRT = 6;   SIGBUS = 7;    SIGFPE = 8;    SIGKILL = 9;   SIGUSR1 = 10;
  SIGSEGV = 11;  SIGUSR2 = 12;  SIGPIPE = 13;  SIGALRM = 14;  SIGTERM = 15;
  SIGCHLD = 17;  SIGCONT = 18;  SIGSTOP = 19;  SIGTSTP = 20;  SIGTTIN = 21;
  SIGTTOU = 22;  SIGWINCH = 28;

  ESysEPERM = 1;    ESysENOENT = 2;   ESysESRCH = 3;    ESysEIO = 5;
  ESysENXIO = 6;    ESysE2BIG = 7;    ESysENOEXEC = 8;  ESysECHILD = 10;
  ESysEAGAIN = 11;  ESysENOMEM = 12;  ESysEBUSY = 16;   ESysEEXIST = 17;
  ESysEXDEV = 18;   ESysENODEV = 19;  ESysENOTDIR = 20; ESysEISDIR = 21;
  ESysENFILE = 23;  ESysENOTTY = 25;  ESysEFBIG = 27;   ESysENOSPC = 28;
  ESysESPIPE = 29;  ESysEROFS = 30;   ESysEMLINK = 31;  ESysENOSYS = 38;

function fpgeterrno: LongInt;
procedure fpseterrno(err: LongInt);
function fpOpen(const path: RawByteString; flags: cint; mode: TMode): cint;
function fpOpen(const path: RawByteString; flags: cint): cint;
function fpClose(fd: cint): cint;
function fpRead(fd: cint; buf: PChar; nbytes: TSize): TSSize;
function fpRead(fd: cint; var buf; nbytes: TSize): TSSize;
function fpWrite(fd: cint; buf: PChar; nbytes: TSize): TSSize;
function fpWrite(fd: cint; const buf; nbytes: TSize): TSSize;
function fpLseek(fd: cint; offset: TOff; whence: cint): TOff;
function fpFtruncate(fd: cint; flength: TOff): cint;
function fpDup(fildes: cint): cint;
function fpDup2(fildes, fildes2: cint): cint;
function fpFcntl(fildes, cmd: cint): cint;
function fpFcntl(fildes, cmd, arg: cint): cint;
function fpIOCtl(handle: cint; ndx: culong; data: Pointer): cint;

const
  FD_MAXFDSET = 1024;
  BITSINWORD = 8 * SizeOf(culong);
  POLLIN = 1; POLLPRI = 2; POLLOUT = 4; POLLERR = 8; POLLHUP = 16; POLLNVAL = 32;

type
  TFDSetEl = culong;
  TFDSet = array[0..FD_MAXFDSET div BITSINWORD - 1] of TFDSetEl;
  PFDSet = ^TFDSet;
  pollfd = record
    fd: cint;
    events, revents: SmallInt;
  end;
  TPollFd = pollfd;
  PPollFd = ^pollfd;

function fpPoll(fds: PPollFd; nfds: cuint; timeout: clong): cint;
{ over poll: what is left of the time is not written back }
function fpSelect(N: cint; readfds, writefds, exceptfds: PFDSet; TimeOut: PTimeVal): cint; overload;
function fpSelect(N: cint; readfds, writefds, exceptfds: PFDSet; TimeOut: cint): cint; overload;
function fpFD_SET(fdno: cint; var nset: TFDSet): cint;
function fpFD_CLR(fdno: cint; var nset: TFDSet): cint;
function fpFD_ZERO(out nset: TFDSet): cint;
function fpFD_ISSET(fdno: cint; const nset: TFDSet): cint;
function fpfdFillSet(var nset: TFDSet): cint;
function fpPipe(var fildes: TFilDes): cint;
function fpPipe(var pipe_in, pipe_out: cint): cint;
function fpStat(const path: RawByteString; var info: stat): cint;
function fpLstat(const path: RawByteString; var info: stat): cint;
function fpFStat(fd: cint; var info: stat): cint;
function fpLstat(const path: RawByteString; info: PStat): cint;
function fpAccess(const path: RawByteString; aMode: cint): cint;
function fpChmod(const path: RawByteString; mode: TMode): cint;
function fpChown(const path: RawByteString; owner: TUid; group: TGid): cint;
function fpUtime(const path: RawByteString; times: PUTimBuf): cint;
function fpMkdir(const path: RawByteString; mode: TMode): cint;
function fpRmdir(const path: RawByteString): cint;
function fpChdir(const path: RawByteString): cint;
function fpUnlink(const path: RawByteString): cint;
function fpMkfifo(const path: RawByteString; mode: TMode): cint;
function fpRename(const old, newpath: RawByteString): cint;
function fpLink(const existing, newone: RawByteString): cint;
function fpSymlink(oldname, newname: PChar): cint;
function fpReadLink(name, linkname: PChar; maxlen: size_t): cint;
function fpReadLink(const name: RawByteString): RawByteString;
function fpGetcwd: RawByteString;
function fpUmask(cmask: TMode): TMode;
function fpGetpid: TPid;
function fpGetppid: TPid;
function fpGetuid: TUid;
function fpGeteuid: TUid;
function fpGetgid: TGid;
function fpGetegid: TGid;
function fpGetpgrp: TPid;
function fpSetPgid(pid, pgid: TPid): cint;
function fpGetPgid(pid: TPid): TPid;
function fpSetsid: TPid;
function fpGetsid(pid: TPid): TPid;
function fpFork: TPid;
function fpExecve(const path: RawByteString; argv, envp: PPChar): cint;
function fpWaitpid(pid: TPid; stat_loc: pcint; options: cint): TPid;
function fpWaitpid(pid: TPid; var status: cint; options: cint): TPid;
function fpWait(var stat_loc: cint): TPid;
function fpKill(pid: TPid; sig: cint): cint;
function fpAlarm(seconds: cuint): cuint;
function fpGetPriority(which, who: cint): cint;
function fpSetPriority(which, who, what: cint): cint;
procedure fpExit(status: cint);
function fpTime: TTime;
function fpTime(var tloc: TTime): TTime;
function fpNanoSleep(req, rem: PTimeSpec): cint;
function fpSleep(seconds: cuint): cuint;
function fpS_ISDIR(m: TMode): Boolean;
function fpS_ISCHR(m: TMode): Boolean;
function fpS_ISBLK(m: TMode): Boolean;
function fpS_ISREG(m: TMode): Boolean;
function fpS_ISFIFO(m: TMode): Boolean;
function fpS_ISLNK(m: TMode): Boolean;
function fpS_ISSOCK(m: TMode): Boolean;
function wIfExited(status: cint): Boolean;
function wExitStatus(status: cint): cint;
function wIfSignaled(status: cint): Boolean;
function wTermSig(status: cint): cint;
function wIfStopped(status: cint): Boolean;
function wStopSig(status: cint): cint;

const
  { Linux errno values under FPC BaseUnix's ESys* names — the set Synapse's
    ssfpc.inc/synsock reference (feature-synapse-compile-check). x86-64/
    generic-Linux numbering. }
  ESysEINTR           = 4;
  ESysEBADF           = 9;
  ESysEACCES          = 13;
  ESysEFAULT          = 14;
  ESysEINVAL          = 22;
  ESysEMFILE          = 24;
  ESysEPIPE           = 32;
  ESysEWOULDBLOCK     = 11;    { = EAGAIN on Linux }
  ESysEINPROGRESS     = 115;
  ESysEALREADY        = 114;
  ESysENOTSOCK        = 88;
  ESysEDESTADDRREQ    = 89;
  ESysEMSGSIZE        = 90;
  ESysEPROTOTYPE      = 91;
  ESysENOPROTOOPT     = 92;
  ESysEPROTONOSUPPORT = 93;
  ESysESOCKTNOSUPPORT = 94;
  ESysEOPNOTSUPP      = 95;
  ESysEPFNOSUPPORT    = 96;
  ESysEAFNOSUPPORT    = 97;
  ESysEADDRINUSE      = 98;
  ESysEADDRNOTAVAIL   = 99;
  ESysENETDOWN        = 100;
  ESysENETUNREACH     = 101;
  ESysENETRESET       = 102;
  ESysECONNABORTED    = 103;
  ESysECONNRESET      = 104;
  ESysENOBUFS         = 105;
  ESysEISCONN         = 106;
  ESysENOTCONN        = 107;
  ESysESHUTDOWN       = 108;
  ESysETOOMANYREFS    = 109;
  ESysETIMEDOUT       = 110;
  ESysECONNREFUSED    = 111;
  ESysELOOP           = 40;
  ESysENAMETOOLONG    = 36;
  ESysEHOSTDOWN       = 112;
  ESysEHOSTUNREACH    = 113;
  ESysENOTEMPTY       = 39;
  ESysEUSERS          = 87;
  ESysEDQUOT          = 122;
  ESysESTALE          = 116;
  ESysEREMOTE         = 66;

implementation

uses platform, platform_types, sysutils;   { PalClockGetTime / PalClockSetTime -- see the note below }

{ THE SEVENTH PRIVATE CLOCK TABLE, and it is gone. baseunix carried its own
  `SysClockGettime` for four targets and, for the SETTER, a bare
  `{$ifdef CPUX86_64} 227 {$else} -1` -- so `fpsettimeofday` reported failure on
  every other target with a comment saying "until a consumer needs it". Both are
  the same substitution: an ARCH standing in for a capability that belongs to the
  platform, and a number table private to the unit that uses it.

  platform.pas has both directions for all six targets, and had them before this
  edit. `PalClockSetTime` existed with no getter beside it for a while, which is
  part of why each caller grew its own reader
  (bug-b-palnanosleep-answers-enosys-on-riscv32-because-rv32-has-no-nanosleep-syscall
  records the family); PalClockGetTime landed 2026-09-04 and closes that.

  For wasm32 this was one of the 518 IR_SYSCALL refusals in the corpus census:
  `if n = -1 then Exit` is a RUNTIME test in front of an instruction that is
  still EMITTED, so the whole body was refused rather than answering -1. }
function fpsettimeofday(tp: ptimeval; tzp: ptimezone): cint;
begin
  Result := -1;
  if tp = nil then Exit;
  { clock_settime(CLOCK_REALTIME); build the timespec from the caller's timeval.
    Still fails with -1 (EPERM) for unprivileged callers, which is exactly what
    Synapse's SetUTTime expects on an ordinary box -- the difference is that it
    now fails for the RIGHT reason on the five non-x86-64 targets instead of
    because the number was missing. }
  if PalClockSetTime(0, tp^.tv_sec, Int64(tp^.tv_usec) * 1000) = 0 then
    Result := 0;
end;

function fpgettimeofday(tp: ptimeval; tzp: ptimezone): cint;
var sec, nsec: Int64;
begin
  Result := -1;
  if tp = nil then Exit;
  if PalClockGetTime(0, sec, nsec) <> 0 then Exit;   { 0 = CLOCK_REALTIME }
  tp^.tv_sec  := sec;
  tp^.tv_usec := nsec div 1000;
  Result := 0;
end;

var
  LastErr: LongInt;

{ The platform layer answers with minus the error number }
function SysRet(r: Int64): Int64;
begin
  Result := r;
  if r >= 0 then Exit;
  LastErr := -r;
  Result := -1;
end;

procedure StatFrom(const p: TPalFileStat; var info: stat);
begin
  info.st_dev := p.Dev;
  info.st_ino := p.Ino;
  info.st_nlink := p.Nlink;
  info.st_mode := p.Mode;
  info.st_uid := p.Uid;
  info.st_gid := p.Gid;
  info.st_rdev := p.Rdev;
  info.st_size := p.Size;
  info.st_blksize := p.BlkSize;
  info.st_blocks := p.Blocks;
  info.st_atime := p.ATimeSec;
  info.st_atime_nsec := p.ATimeNsec;
  info.st_mtime := p.MTimeSec;
  info.st_mtime_nsec := p.MTimeNsec;
  info.st_ctime := p.CTimeSec;
  info.st_ctime_nsec := p.CTimeNsec;
end;

function fpgeterrno: LongInt;
begin
  Result := LastErr;
end;

procedure fpseterrno(err: LongInt);
begin
  LastErr := err;
end;

function fpOpen(const path: RawByteString; flags: cint; mode: TMode): cint;
begin
  Result := SysRet(PalOpen(PChar(path), flags, mode));
end;

function fpOpen(const path: RawByteString; flags: cint): cint;
begin
  Result := SysRet(PalOpen(PChar(path), flags, 438));
end;

function fpClose(fd: cint): cint;
begin
  Result := SysRet(PalClose(fd));
end;

function fpRead(fd: cint; buf: PChar; nbytes: TSize): TSSize;
begin
  Result := SysRet(PalRead(fd, buf, nbytes));
end;

function fpRead(fd: cint; var buf; nbytes: TSize): TSSize;
begin
  Result := SysRet(PalRead(fd, @buf, nbytes));
end;

function fpWrite(fd: cint; buf: PChar; nbytes: TSize): TSSize;
begin
  Result := SysRet(PalWrite(fd, buf, nbytes));
end;

function fpWrite(fd: cint; const buf; nbytes: TSize): TSSize;
begin
  Result := SysRet(PalWrite(fd, @buf, nbytes));
end;

function fpLseek(fd: cint; offset: TOff; whence: cint): TOff;
begin
  Result := SysRet(PalSeek(fd, offset, whence));
end;

function fpFtruncate(fd: cint; flength: TOff): cint;
begin
  Result := SysRet(PalFtruncate(fd, flength));
end;

function fpDup(fildes: cint): cint;
begin
  Result := SysRet(PalFcntl(fildes, F_DUPFD, 0));
end;

function fpDup2(fildes, fildes2: cint): cint;
begin
  Result := SysRet(PalDup2(fildes, fildes2));
end;

function fpFcntl(fildes, cmd: cint): cint;
begin
  Result := SysRet(PalFcntl(fildes, cmd, 0));
end;

function fpFcntl(fildes, cmd, arg: cint): cint;
begin
  Result := SysRet(PalFcntl(fildes, cmd, arg));
end;

function fpIOCtl(handle: cint; ndx: culong; data: Pointer): cint;
begin
  Result := SysRet(PalIoctl(handle, ndx, data));
end;

function fpPoll(fds: PPollFd; nfds: cuint; timeout: clong): cint;
begin
  Result := SysRet(PalPollSet(fds, nfds, timeout));
end;

function fpFD_SET(fdno: cint; var nset: TFDSet): cint;
begin
  Result := -1;
  if (fdno < 0) or (fdno >= FD_MAXFDSET) then Exit;
  nset[fdno div BITSINWORD] := nset[fdno div BITSINWORD] or (TFDSetEl(1) shl (fdno mod BITSINWORD));
  Result := 0;
end;

function fpFD_CLR(fdno: cint; var nset: TFDSet): cint;
begin
  Result := -1;
  if (fdno < 0) or (fdno >= FD_MAXFDSET) then Exit;
  nset[fdno div BITSINWORD] := nset[fdno div BITSINWORD] and not (TFDSetEl(1) shl (fdno mod BITSINWORD));
  Result := 0;
end;

function fpFD_ZERO(out nset: TFDSet): cint;
var i: Integer;
begin
  for i := 0 to High(nset) do nset[i] := 0;
  Result := 0;
end;

function fpfdFillSet(var nset: TFDSet): cint;
var i: Integer;
begin
  for i := 0 to High(nset) do nset[i] := not TFDSetEl(0);
  Result := 0;
end;

function fpFD_ISSET(fdno: cint; const nset: TFDSet): cint;
begin
  Result := -1;
  if (fdno < 0) or (fdno >= FD_MAXFDSET) then Exit;
  if nset[fdno div BITSINWORD] and (TFDSetEl(1) shl (fdno mod BITSINWORD)) <> 0 then Result := 1
  else Result := 0;
end;

function fpSelect(N: cint; readfds, writefds, exceptfds: PFDSet; TimeOut: cint): cint;
var p: array of pollfd; i, cnt, ev, rc: Integer;
begin
  if N > FD_MAXFDSET then N := FD_MAXFDSET;
  if N < 0 then N := 0;
  SetLength(p, N + 1);
  cnt := 0;
  for i := 0 to N - 1 do
  begin
    ev := 0;
    if (readfds <> nil) and (fpFD_ISSET(i, readfds^) = 1) then ev := POLLIN;
    if (writefds <> nil) and (fpFD_ISSET(i, writefds^) = 1) then ev := ev or POLLOUT;
    if (exceptfds <> nil) and (fpFD_ISSET(i, exceptfds^) = 1) then ev := ev or POLLPRI;
    if ev <> 0 then
    begin
      p[cnt].fd := i;
      p[cnt].events := ev;
      p[cnt].revents := 0;
      Inc(cnt);
    end;
  end;
  rc := PalPollSet(@p[0], cnt, TimeOut);
  for i := 0 to cnt - 1 do
    if (rc > 0) and (p[i].revents and POLLNVAL <> 0) then rc := -9;   { EBADF }
  Result := SysRet(rc);
  if rc < 0 then Exit;
  Result := 0;
  for i := 0 to cnt - 1 do
  begin
    ev := p[i].revents;
    if p[i].events and POLLIN <> 0 then
      if ev and (POLLIN or POLLHUP or POLLERR) <> 0 then Inc(Result) else fpFD_CLR(p[i].fd, readfds^);
    if p[i].events and POLLOUT <> 0 then
      if ev and (POLLOUT or POLLERR) <> 0 then Inc(Result) else fpFD_CLR(p[i].fd, writefds^);
    if p[i].events and POLLPRI <> 0 then
      if ev and POLLPRI <> 0 then Inc(Result) else fpFD_CLR(p[i].fd, exceptfds^);
  end;
end;

function fpSelect(N: cint; readfds, writefds, exceptfds: PFDSet; TimeOut: PTimeVal): cint;
var ms: Int64;
begin
  if TimeOut = nil then ms := -1
  else
  begin
    ms := Int64(TimeOut^.tv_sec) * 1000 + (TimeOut^.tv_usec + 999) div 1000;
    if ms > $7FFFFFFF then ms := $7FFFFFFF;
  end;
  Result := fpSelect(N, readfds, writefds, exceptfds, cint(ms));
end;

function fpPipe(var fildes: TFilDes): cint;
var h: array[0..1] of Integer;
begin
  Result := SysRet(PalPipe2(h, 0));
  if Result < 0 then Exit;
  fildes[0] := h[0];
  fildes[1] := h[1];
end;

function fpPipe(var pipe_in, pipe_out: cint): cint;
var h: TFilDes;
begin
  Result := fpPipe(h);
  if Result < 0 then Exit;
  pipe_in := h[0];
  pipe_out := h[1];
end;

function fpStat(const path: RawByteString; var info: stat): cint;
var p: TPalFileStat;
begin
  Result := SysRet(PalStat(PChar(path), p));
  if Result >= 0 then begin StatFrom(p, info); Result := 0; end;
end;

function fpLstat(const path: RawByteString; var info: stat): cint;
var p: TPalFileStat;
begin
  Result := SysRet(PalLstat(PChar(path), p));
  if Result >= 0 then begin StatFrom(p, info); Result := 0; end;
end;

function fpFStat(fd: cint; var info: stat): cint;
var p: TPalFileStat;
begin
  Result := SysRet(PalFstat(fd, p));
  if Result >= 0 then begin StatFrom(p, info); Result := 0; end;
end;

function fpLstat(const path: RawByteString; info: PStat): cint;
begin
  Result := fpLstat(path, info^);
end;

function fpAccess(const path: RawByteString; aMode: cint): cint;
begin
  Result := SysRet(PalAccess(PChar(path), aMode));
end;

function fpChmod(const path: RawByteString; mode: TMode): cint;
begin
  Result := SysRet(PalChmod(PChar(path), mode));
end;

function fpChown(const path: RawByteString; owner: TUid; group: TGid): cint;
begin
  Result := SysRet(PalChown(PChar(path), owner, group));
end;

function fpUtime(const path: RawByteString; times: PUTimBuf): cint;
var sec, nsec: Int64;
begin
  if times = nil then
  begin
    PalClockGetTime(0, sec, nsec);
    Result := SysRet(PalUtimes(PChar(path), sec, sec));
    Exit;
  end;
  Result := SysRet(PalUtimes(PChar(path), times^.actime, times^.modtime));
end;

function fpMkdir(const path: RawByteString; mode: TMode): cint;
begin
  Result := SysRet(PalMkdir(PChar(path), mode));
end;

function fpRmdir(const path: RawByteString): cint;
begin
  Result := SysRet(PalRmdir(PChar(path)));
end;

function fpChdir(const path: RawByteString): cint;
begin
  Result := SysRet(PalChdir(PChar(path)));
end;

function fpUnlink(const path: RawByteString): cint;
begin
  Result := SysRet(PalDelete(PChar(path)));
end;

function fpMkfifo(const path: RawByteString; mode: TMode): cint;
begin
  Result := SysRet(PalMknod(PChar(path), S_IFIFO or mode, 0));
end;

function fpRename(const old, newpath: RawByteString): cint;
begin
  Result := SysRet(PalRename(PChar(old), PChar(newpath)));
end;

function fpLink(const existing, newone: RawByteString): cint;
begin
  Result := SysRet(PalLink(PChar(existing), PChar(newone)));
end;

function fpSymlink(oldname, newname: PChar): cint;
begin
  Result := SysRet(PalSymlink(oldname, newname));
end;

function fpReadLink(name, linkname: PChar; maxlen: size_t): cint;
begin
  Result := SysRet(PalReadlink(name, linkname, maxlen));
end;

function fpReadLink(const name: RawByteString): RawByteString;
var n: cint;
begin
  Result := '';
  SetLength(Result, 4096);
  n := SysRet(PalReadlink(PChar(name), @Result[1], 4096));
  if n < 0 then n := 0;
  SetLength(Result, n);
end;

function fpGetcwd: RawByteString;
var buf: array[0..4095] of Char;
begin
  if SysRet(PalGetcwd(@buf[0], 4096)) < 0 then Result := ''
  else Result := PChar(@buf[0]);
end;

function fpUmask(cmask: TMode): TMode;
begin
  Result := PalUmask(cmask);
end;

function fpGetpid: TPid;
begin
  Result := PalGetpid;
end;

function fpGetppid: TPid;
begin
  Result := PalGetppid;
end;

function fpGetuid: TUid;
begin
  Result := PalGetuid;
end;

function fpGeteuid: TUid;
begin
  Result := PalGeteuid;
end;

function fpGetgid: TGid;
begin
  Result := PalGetgid;
end;

function fpGetegid: TGid;
begin
  Result := PalGetegid;
end;

function fpGetpgrp: TPid;
begin
  Result := SysRet(PalGetPgid(0));
end;

function fpSetPgid(pid, pgid: TPid): cint;
begin
  Result := SysRet(PalSetPgid(pid, pgid));
end;

function fpGetPgid(pid: TPid): TPid;
begin
  Result := SysRet(PalGetPgid(pid));
end;

function fpSetsid: TPid;
begin
  Result := SysRet(PalSetsid);
end;

function fpGetsid(pid: TPid): TPid;
begin
  Result := SysRet(PalGetSid(pid));
end;

function fpFork: TPid;
begin
  Result := SysRet(PalFork);
end;

function fpExecve(const path: RawByteString; argv, envp: PPChar): cint;
begin
  Result := SysRet(PalExecve(PChar(path), argv, envp));
end;

function fpWaitpid(pid: TPid; stat_loc: pcint; options: cint): TPid;
begin
  Result := SysRet(PalWait4(pid, stat_loc, options, nil));
end;

function fpWaitpid(pid: TPid; var status: cint; options: cint): TPid;
begin
  Result := SysRet(PalWait4(pid, @status, options, nil));
end;

function fpWait(var stat_loc: cint): TPid;
begin
  Result := SysRet(PalWait4(-1, @stat_loc, 0, nil));
end;

function fpKill(pid: TPid; sig: cint): cint;
begin
  Result := SysRet(PalKill(pid, sig));
end;

function fpAlarm(seconds: cuint): cuint;
begin
  Result := SysRet(PalAlarm(seconds));
end;

function fpGetPriority(which, who: cint): cint;
begin
  Result := SysRet(PalGetPriority(which, who));
end;

function fpSetPriority(which, who, what: cint): cint;
begin
  Result := SysRet(PalSetPriority(which, who, what));
end;

procedure fpExit(status: cint);
begin
  PalExit(status);
end;

function fpTime: TTime;
var sec, nsec: Int64;
begin
  Result := -1;
  if PalClockGetTime(0, sec, nsec) = 0 then Result := sec;
end;

function fpTime(var tloc: TTime): TTime;
begin
  Result := fpTime;
  tloc := Result;
end;

function fpNanoSleep(req, rem: PTimeSpec): cint;
begin
  if rem <> nil then begin rem^.tv_sec := 0; rem^.tv_nsec := 0; end;
  Result := SysRet(PalNanosleep(req^.tv_sec, req^.tv_nsec));
end;

function fpSleep(seconds: cuint): cuint;
begin
  PalNanosleep(seconds, 0);
  Result := 0;
end;

function fpS_ISDIR(m: TMode): Boolean;
begin
  Result := (m and S_IFMT) = S_IFDIR;
end;

function fpS_ISCHR(m: TMode): Boolean;
begin
  Result := (m and S_IFMT) = S_IFCHR;
end;

function fpS_ISBLK(m: TMode): Boolean;
begin
  Result := (m and S_IFMT) = S_IFBLK;
end;

function fpS_ISREG(m: TMode): Boolean;
begin
  Result := (m and S_IFMT) = S_IFREG;
end;

function fpS_ISFIFO(m: TMode): Boolean;
begin
  Result := (m and S_IFMT) = S_IFIFO;
end;

function fpS_ISLNK(m: TMode): Boolean;
begin
  Result := (m and S_IFMT) = S_IFLNK;
end;

function fpS_ISSOCK(m: TMode): Boolean;
begin
  Result := (m and S_IFMT) = S_IFSOCK;
end;

function wIfExited(status: cint): Boolean;
begin
  Result := (status and $7F) = 0;
end;

function wExitStatus(status: cint): cint;
begin
  Result := (status shr 8) and $FF;
end;

function wIfSignaled(status: cint): Boolean;
begin
  Result := ((status and $FF) <> $7F) and ((status and $7F) <> 0);
end;

function wTermSig(status: cint): cint;
begin
  Result := status and $7F;
end;

function wIfStopped(status: cint): Boolean;
begin
  Result := (status and $FF) = $7F;
end;

function wStopSig(status: cint): cint;
begin
  Result := (status shr 8) and $FF;
end;


function fpgetenv(name: PChar): PChar;
var e: ^PChar; i: Integer;
begin
  Result := nil;
  if name = nil then Exit;
  e := EnvironmentBlock;
  while e^ <> nil do
  begin
    i := 0;
    while (name[i] <> #0) and (name[i] = e^[i]) do Inc(i);
    if (name[i] = #0) and (e^[i] = '=') then Exit(e^ + i + 1);
    Inc(e);
  end;
end;

end.
