{ SPDX-License-Identifier: Zlib }
unit platform;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ Minimal Platform Abstraction Layer (PAL).

  This facade is platform-neutral. The implementation is selected by putting one
  backend directory (for example lib/rtl/platform/posix or lib/rtl/platform/esp)
  on the Pascal unit search path so `uses platform_backend` binds there. }

interface

uses platform_types, platform_backend;

const
  PAL_STDIN  = 0;
  PAL_STDOUT = 1;
  PAL_STDERR = 2;

  PAL_PLATFORM_POSIX = 1;
  PAL_PLATFORM_ESP_IDF = 2;
  { WASI (preview1). Distinct from POSIX and not a subset of it: no fork or
    exec, no users, no sockets, and no absolute paths — a program reaches only
    the directories its host preopened for it. A caller that branches on this
    value is asking exactly the question those differences answer, so a third
    backend needs a third id rather than borrowing POSIX's. }
  PAL_PLATFORM_WASI = 3;

  PAL_NET_AF_UNIX = 1;        { Linux AF_UNIX/AF_LOCAL — filesystem sockets }
  PAL_NET_AF_INET = 2;
  PAL_NET_AF_INET6 = 10;      { Linux AF_INET6 }
  PAL_NET_SOCK_STREAM = 1;
  PAL_NET_SOCK_DGRAM = 2;

  PAL_NET_IP_ANY = 0;
  PAL_NET_IP_LOOPBACK = $7F000001;

  { setsockopt level/name for IPV6_V6ONLY, for a caller that wants to pin
    whether a `::` listener also accepts v4. Linux values, taken from a gcc
    probe rather than from memory. }
  PAL_NET_IPPROTO_IPV6 = 41;
  PAL_NET_IPV6_V6ONLY = 26;

  PAL_NET_EAGAIN = -11;
  PAL_NET_EWOULDBLOCK = -11;
  PAL_NET_EINPROGRESS = -115;
  PAL_NET_ECONNREFUSED = -111;
  PAL_NET_ECONNRESET = -104;
  PAL_NET_ETIMEDOUT = -110;
  PAL_NET_ENOTSUP = -95;      { EOPNOTSUPP — the backend has no such facility }
  PAL_NET_ENAMETOOLONG = -36; { a socket path that does not fit sun_path }

  { Readiness poll event/result bits. Defined in platform_types, where the
    backends can see them (the ESP backend translates them to lwIP's). PalPoll
    returns the OR of the revents bits that fired. }
  PAL_POLL_IN  = platform_types.PAL_POLL_IN;
  PAL_POLL_OUT = platform_types.PAL_POLL_OUT;
  PAL_POLL_ERR = platform_types.PAL_POLL_ERR;
  PAL_POLL_HUP = platform_types.PAL_POLL_HUP;
  PAL_POLL_NVAL = platform_types.PAL_POLL_NVAL;

  PAL_SHUT_RD = 0;
  PAL_SHUT_WR = 1;
  PAL_SHUT_RDWR = 2;

  PAL_OPEN_READ   = 0;
  PAL_OPEN_WRITE  = 1;
  PAL_OPEN_RDWR   = 2;
  PAL_OPEN_CREATE = $40;
  PAL_OPEN_EXCL   = $80;
  PAL_OPEN_TRUNC  = $200;
  PAL_OPEN_APPEND = $400;
{ O_DIRECTORY is one of the few open() flags Linux does NOT define uniformly
  across architectures: it is 0200000 ($10000) on x86-64 / i386 / riscv32 but
  0100000... no -- 040000 ($4000) on arm and aarch64, which swap it with
  O_DIRECT. Measured on each target rather than taken from a header, including
  the negative control (opening a regular FILE with the correct flag must give
  ENOTDIR).

  Getting it wrong is wrong in BOTH directions, which is why it went unnoticed:
  on ARM the x86 value made PalOpen return EINVAL for a real directory, and it
  made opening a regular file SUCCEED where the flag should have rejected it.
  The whole directory-listing surface was dead on arm32 and aarch64.

  The other flags here (CREATE/EXCL/TRUNC/APPEND) are uniform on every Linux
  target we build for, and were checked rather than assumed. }
{$if defined(CPU_ARM32) or defined(CPU_AARCH64)}
  PAL_OPEN_DIRECTORY = $4000;
{$else}
  PAL_OPEN_DIRECTORY = $10000;
{$endif}

  PAL_DIRENT_UNKNOWN = 0;
  PAL_DIRENT_FILE    = 8;
  PAL_DIRENT_DIR     = 4;

  PAL_SEEK_SET = 0;
  PAL_SEEK_CUR = 1;
  PAL_SEEK_END = 2;

  PAL_ERR_UNSUPPORTED = -38; { Linux ENOSYS, used as the portable "not here" }

var
  { Set by textfile's PXXIoCheck, read by sysutils' hook: EInOutError.ErrorCode.
    Here and not in builtinheap, which a pinned compiler brings its own copy of. }
  PXXIoErrorCode: Integer;

function PalPlatform: Integer;
function PalHasFiles: Boolean;
function PalHasSockets: Boolean;
function PalHasThreads: Boolean;
function PalHasDynlib: Boolean;

{ Dynamic loader (policy: libc-free default -> honest nil/0 stubs; posix with
  -dPXX_DYNLIB_LIBC -> dlopen/dlsym/dlclose. PalHasDynlib reports which). }
function PalDlOpen(name: PChar): Pointer;
function PalDlSym(handle: Pointer; sym: PChar): Pointer;
function PalDlClose(handle: Pointer): Integer;

function PalUnsupported: Integer;

function PalOpen(path: PChar; flags, mode: Integer): Integer;
function PalRead(handle: Integer; buf: Pointer; len: Integer): Int64;
function PalWrite(handle: Integer; buf: Pointer; len: Integer): Int64;
function PalSeek(handle: Integer; offset: Int64; whence: Integer): Int64;
function PalTell(handle: Integer): Int64;
function PalFlush(handle: Integer): Integer;
function PalClose(handle: Integer): Integer;
function PalDelete(path: PChar): Integer;
function PalRename(oldPath, newPath: PChar): Integer;

const
  PAL_SIGINT  = 2;    { Ctrl-C }
  PAL_SIGPIPE = 13;   { write to a closed peer }
  PAL_SIGTERM = 15;   { kill / shutdown }

{ Set a signal to be ignored (SIG_IGN). This is the safe, restorer-free case —
  the kernel never invokes a handler, so no signal-return trampoline is needed.
  Returns 0 on success. No-op (0) on platforms without POSIX signals (ESP).

  This is NOT how a closed peer is survived. Networking code does not call this;
  PalSend/PalSendToIpv4/PalSendToIpv6 pass MSG_NOSIGNAL instead, so a dead peer
  yields EPIPE on that one call without changing process-wide signal disposition
  — which would also silence SIGPIPE for pipes, where dying is the correct
  behaviour for a program in a shell pipeline. This comment previously claimed
  the signal-disposition mechanism as fact; it was never implemented, and every
  send died: bug-b-fpsend-to-a-closed-peer-kills-the-process-msg-nosignal-is-never-passed. }
function PalIgnoreSignal(sig: Integer): Integer;
function PalSetSignalFlags(sig, flagsOn, flagsOff: Integer): Integer;
function PalMkdir(path: PChar; mode: Integer): Integer;
function PalRmdir(path: PChar): Integer;
{ Change the process working directory. Process-GLOBAL: it affects every
  subsequent relative path in the program, including other threads. }
function PalChdir(path: PChar): Integer;
{ Create a symbolic link at linkpath pointing at target, and a hard link
  respectively. ESP has neither and reports PAL_ERR_UNSUPPORTED. }
function PalSymlink(target, linkpath: PChar): Integer;
function PalLink(oldPath, newPath: PChar): Integer;
function PalGetDents64(handle: Integer; buf: Pointer; len: Integer): Int64;
function PalStat(path: PChar; var info: TPalFileStat): Integer;
function PalStatAt(dirHandle: Integer; path: PChar; var info: TPalFileStat): Integer;
function PalFstat(handle: Integer; var info: TPalFileStat): Integer;
function PalLstat(path: PChar; var info: TPalFileStat): Integer;
function PalFlock(handle, operation: Integer): Integer;
function PalFcntl(handle, cmd: Integer; arg: Int64): Integer;
function PalSync: Integer;
function PalSetsid: Integer;
function PalGetGroups(count: Integer; list: Pointer): Integer;
function PalGetPriority(which, who: Integer): Integer;
function PalSetPriority(which, who, prio: Integer): Integer;
function PalGetSid(pid: Integer): Integer;
function PalRawSyscall(num, a1, a2, a3, a4, a5, a6: NativeInt): NativeInt;
function PalSetPgid(pid, pgid: Integer): Integer;
function PalGetPgid(pid: Integer): Integer;
function PalAlarm(seconds: LongWord): Integer;
function PalSetHostname(name: PChar; len: Integer): Integer;
function PalSetGroups(count: Integer; list: Pointer): Integer;
function PalSigTimedWait(setPtr: Pointer; setSize, sec, nsec: Integer): Integer;
function PalSigProcMask(how: Integer; setPtr, oldSetPtr: Pointer; setSize: Integer): Integer;
function PalClockSetTime(clockId: Integer; sec, nsec: Int64): Integer;
{ The READ half of the pair above, and the general form PalRealtime is one fixed
  case of (clockId 0). It exists because three RTL bodies wanted an ARBITRARY
  clock -- CLOCK_PROCESS_CPUTIME_ID for C's clock(), whatever the caller asks for
  in clock_gettime(2) -- and had to spell __pxxrawsyscall themselves to get it,
  each behind its own per-CPU number table. A setter with no getter is what made
  that look like the only option. }
function PalClockGetTime(clockId: Integer; var sec, nsec: Int64): Integer;
{ Terminate the process with `code`, and DO NOT RETURN on a backend that can.
  A backend that cannot terminate returns PAL_ERR_UNSUPPORTED, so a caller can
  tell `it did not happen` from `it happened and control never came back`. }
function PalExit(code: Integer): Integer;
{ Fill buf[0..n-1] from the platform's CSPRNG. 0 on success, negative
  otherwise -- and a PARTIAL fill is a FAILURE, not a short read: the caller is
  seeding a CSPRNG, and n-1 good bytes plus one stale one is exactly the silent
  catastrophic case OSEntropyBytes' Boolean exists to prevent. Every backend
  therefore reports all-or-nothing. }
function PalRandomBytes(buf: Pointer; n: Integer): Integer;
function PalUtimensat(dirFd: Integer; path: PChar;
                      aSec, aNsec, mSec, mNsec: Int64;
                      flags: Integer): Integer;
function PalFsync(handle: Integer): Integer;
function PalFdatasync(handle: Integer): Integer;
function PalFchmod(handle, mode: Integer): Integer;
function PalChmod(path: PChar; mode: Integer): Integer;
function PalChown(path: PChar; owner, group: Integer): Integer;
function PalLchown(path: PChar; owner, group: Integer): Integer;
function PalPrlimit(resource: Integer; newLim, oldLim: Pointer): Integer;
function PalGetrusage(who: Integer; usage: Pointer): Integer;
function PalUname(buf: Pointer): Integer;
function PalTimes(buf: Pointer): Int64;
function PalTruncate(path: PChar; length: Int64): Integer;
function PalMknod(path: PChar; mode: Integer; dev: Int64): Integer;
function PalUmask(mask: Integer): Integer;
function PalFtruncate(handle: Integer; length: Int64): Integer;
function PalAccess(path: PChar; mode: Integer): Integer;
function PalFchown(handle, owner, group: Integer): Integer;
function PalGeteuid: Integer;
function PalGetuid: Integer;
function PalGetgid: Integer;
function PalGetegid: Integer;
function PalGetppid: Integer;
function PalReadlink(path: PChar; buf: Pointer; bufsz: Integer): Integer;
function PalGetpid: Integer;
function PalGetcwd(buf: PChar; size: Integer): Integer;
function PalNanosleep(sec, nsec: Int64): Integer;
function PalRealtime(var sec, nsec: Int64): Integer;
function PalUtimes(path: PChar; atimeSec, mtimeSec: Int64): Integer;
function PalMmapAnon(len: Int64): Pointer;
{ Anonymous mapping with an EXPLICIT protection, for callers that need
  executable pages (PROT_READ|WRITE|EXEC = 7). PalMmapAnon stays read/write. }
function PalMmapAnonProt(len: Int64; prot: Integer): Pointer;
function PalMprotect(addr: Pointer; len: Int64; prot: Integer): Integer;
function PalMunmap(addr: Pointer; len: Int64): Integer;
{ A PRIVATE (copy-on-write) mapping of an open file's first `len` bytes, or nil
  where the target has none (esp, wasi) or the kernel refuses. A write lands in
  this process's copy and never reaches the file. }
function PalMmapFile(fd: Integer; len: Int64; prot: Integer): Pointer;
{ The same from `offset` on (whole pages), or of no file at all (fd < 0), with
  one readable zero byte behind it whatever its length; `shared`: writes reach
  the file and other processes. Unmap it with len + 1. }
function PalMmapShared(fd: Integer; offset, len: Int64; prot: Integer; shared: Boolean): Pointer;
{ write a shared mapping out to its file: 0, or -errno }
function PalMsync(addr: Pointer; len: Int64): Integer;

function PalSocket(domain, kind, proto: Integer): Integer;
function PalSetSocketReuseAddr(handle, enabled: Integer): Integer;
function PalSetSockOpt(handle, level, optname: Integer; valPtr: Pointer; valLen: Integer): Integer;
function PalSetSocketNonBlocking(handle, enabled: Integer): Integer;
{ Bound every blocking send and recv on the socket (SO_SNDTIMEO/SO_RCVTIMEO):
  one that waits longer than timeoutMs fails with EAGAIN instead of blocking.
  timeoutMs must be >= 1 (the kernel reads 0 as "never"). Answers 0, or
  PAL_ERR_UNSUPPORTED where the backend has no socket timeouts (ESP, WASI). }
function PalSetSocketTimeoutMs(handle, timeoutMs: Integer): Integer;
function PalBindIpv4(handle: Integer; hostAddr: LongWord; port: Integer): Integer;
function PalConnectIpv4(handle: Integer; hostAddr: LongWord; port: Integer): Integer;

{ Connect an AF_UNIX stream socket to a filesystem path (a `sockaddr_un`).
  `path` is a pathname socket — the abstract namespace (a leading NUL) is not
  offered, because nothing here needs it and it would make the length rules
  subtler. Paths longer than 107 bytes do not fit sun_path and are refused
  rather than silently truncated to a DIFFERENT existing socket.

  POSIX only: the ESP backend has no AF_UNIX and returns PAL_NET_ENOTSUP. }
function PalConnectUnix(handle: Integer; const path: string): Integer;

{ IPv6 bind/connect. `addr` is the 16 address bytes in WIRE order — an IPv6
  address is already a byte string, so unlike the IPv4 LongWord there is nothing
  to byte-swap. `scopeId` is the interface index a link-local address (fe80::/10)
  needs to be routable; pass 0 for global and loopback addresses, where the
  kernel ignores it. }
function PalBindIpv6(handle: Integer; const addr: TPalIn6Addr;
                     port, scopeId: Integer): Integer;
function PalConnectIpv6(handle: Integer; const addr: TPalIn6Addr;
                        port, scopeId: Integer): Integer;

{ The IPv6 loopback, ::1 — the IPv6 counterpart of PAL_NET_IP_LOOPBACK. }
function PalIn6Loopback: TPalIn6Addr;

{ The unspecified address, :: — bind to it to accept on every interface. }
function PalIn6Any: TPalIn6Addr;
function PalListen(handle, backlog: Integer): Integer;
function PalAccept(handle: Integer): Integer;
{ POSIX/Linux MSG_* -> PAL_MSG_*, for the two PUBLIC surfaces that publish a
  flags argument: lib/rtl/sockets.pas (FPC's `Sockets') and crtl's
  <sys/socket.h>. Both publish LINUX's numbers, because that is the ABI their
  callers were written against -- so both need the same conversion, and it is
  written once here rather than twice. Returns False if any bit is not one the
  PAL carries.

  REFUSING AN UNKNOWN BIT IS THE POINT. Masking it off is how this whole family
  of bugs starts: fpRecv took a flags argument and dropped it, so MSG_PEEK
  looked accepted, consumed the data, and the caller's second peek blocked
  forever. A refusal is a wrong answer the caller can see; a silent drop is a
  wrong answer that looks like success.

  MSG_NOSIGNAL is ACCEPTED AND MAPS TO NOTHING. It is not ignored -- the posix
  backend ORs it into every send unconditionally, so a caller asking for it
  gets exactly what it asked for. Accepting it also matters for real C code:
  it is the one MSG_* flag ordinary programs pass on purpose. }
function PalMsgFromPosix(flags: Integer; var outFlags: Integer): Boolean;

{ flags defaults to 0 so the ~90 existing call sites keep their meaning
  unchanged. A second `*WithFlags' entry point was the alternative and is
  exactly the shape devdocs/dev/normalise-dont-special-case.md warns about --
  the second path is the one that stays broken. }
function PalRecv(handle: Integer; buf: Pointer; len: Integer; flags: Integer = 0): Int64;
function PalSend(handle: Integer; buf: Pointer; len: Integer; flags: Integer = 0): Int64;
function PalShutdown(handle, how: Integer): Integer;
function PalSocketClose(handle: Integer): Integer;
function PalSendToIpv4(handle: Integer; buf: Pointer; len: Integer; hostAddr: LongWord; port: Integer; flags: Integer = 0): Int64;
function PalRecvFromIpv4(handle: Integer; buf: Pointer; len: Integer; var outAddr: LongWord; var outPort: Integer; flags: Integer = 0): Int64;
function PalSendToIpv6(handle: Integer; buf: Pointer; len: Integer;
                       const addr: TPalIn6Addr; port, scopeId: Integer; flags: Integer = 0): Int64;
function PalRecvFromIpv6(handle: Integer; buf: Pointer; len: Integer;
                         var outAddr: TPalIn6Addr; var outPort, outScopeId: Integer; flags: Integer = 0): Int64;
function PalPoll(handle, events, timeoutMs: Integer): Integer;
{ Set-shaped readiness poll: fds points at nfds C `struct pollfd` records (int
  fd, short events, short revents — 8 bytes, the layout PalPoll already packs
  for its single entry), and revents are written back IN PLACE. Returns the
  number of ready descriptors, 0 on timeout, or -errno.

  This is not a loop over PalPoll and cannot be: the point of a set poll is to
  block on the WHOLE set at once, and calling the single-handle form per entry
  either blocks on the first one or busy-spins the rest. Backs C's poll(). }
function PalPollSet(fds: Pointer; nfds: Integer; timeoutMs: Integer): Integer;
function PalGetSockError(handle: Integer): Integer;
function PalGetSockNameIpv4(handle: Integer; var outAddr: LongWord; var outPort: Integer): Integer;
function PalGetPeerNameIpv4(handle: Integer; var outAddr: LongWord; var outPort: Integer): Integer;
function PalGetSockOpt(handle, level, optname: Integer; valPtr: Pointer; lenPtr: Pointer): Integer;
function PalIoctl(handle: Integer; cmd: NativeInt; argp: Pointer): Integer;
function PalAcceptIpv4(handle: Integer; var outAddr: LongWord; var outPort: Integer): Integer;
function PalAcceptIpv6(handle: Integer; var outAddr: TPalIn6Addr;
                       var outPort, outScopeId: Integer): Integer;

function PalMonotonicMillis: Int64;
procedure PalYield;

type
  { A hook the RTL's BLOCKING points call, so deferred work can be delivered on
    ordinary control flow instead of in the context that produced it. Declared
    here, in the layer that owns blocking, rather than in the unit that uses it.

    NIL BY DEFAULT AND THAT IS THE DESIGN, not laziness. The alternative --
    having mimic_time and friends `uses` the consumer directly -- roots that
    consumer in every program that imports `time`, including every program that
    never asked for it, which on ESP is SRAM somebody else pays for. A nil
    procedure variable costs one test per blocking call and lets DCE drop the
    consumer entirely when nothing installed it.

    The current installer is lib/rtl/interrupts.pas, which assigns this when the
    first handler is registered and clears it when the last one goes away
    (feature-s-interrupt-events-reach-python-outside-interrupt-context). Nothing
    here knows that, deliberately: a second consumer would chain rather than
    fight, and this declaration stays as it is.

    A HANDLER RUNS ON THE CALLER'S STACK, at a point where the caller was about
    to block. It must not assume it is at top level and it must not block
    indefinitely. It may be called with no work pending. }
  TPalDrainProc = procedure;

var
  { Zero-initialised: a program that installs nothing sees nil forever. }
  PalPendingDrain: TPalDrainProc;

{ Call the hook if one is installed. The RTL's blocking points use this rather
  than testing the variable themselves, so the nil convention lives in ONE
  place and a second caller cannot get it subtly different. }
procedure PalDrainPending;

function PalFork: Integer;
function PalExecve(path: PChar; argv, envp: Pointer): Integer;
function PalPipe2(var pipefd: array of Integer; flags: Integer): Integer;
function PalDup2(oldFd, newFd: Integer): Integer;
function PalWait4(pid: Integer; wstatus: Pointer; options: Integer; rusage: Pointer): Integer;
function PalKill(pid, sig: Integer): Integer;
function PalVforkAndExec(path: PChar; argv, envp: Pointer; stdinReadFd, stdinWriteFd, stdoutReadFd, stdoutWriteFd: Integer): Integer;
{ PalVforkAndExec with the child's stderr too: stderrWriteFd goes onto fd 2
  (its read end, if not -1, is closed in the child); -2 means stderr=STDOUT,
  fd 2 a copy of the child's fd 1; -1 inherits. Unsupported off POSIX. }
function PalVforkAndExec3(path: PChar; argv, envp: Pointer; stdinReadFd, stdinWriteFd, stdoutReadFd, stdoutWriteFd, stderrReadFd, stderrWriteFd: Integer): Integer;

implementation

function PalPlatform: Integer;
begin
  Result := PalBackendPlatform;
end;

function PalGetuid: Integer;
begin
  Result := PalBackendGetuid;
end;

function PalGetgid: Integer;
begin
  Result := PalBackendGetgid;
end;

function PalGetegid: Integer;
begin
  Result := PalBackendGetegid;
end;

function PalGetppid: Integer;
begin
  Result := PalBackendGetppid;
end;

function PalChdir(path: PChar): Integer;
begin
  Result := PalBackendChdir(path);
end;

function PalSymlink(target, linkpath: PChar): Integer;
begin
  Result := PalBackendSymlink(target, linkpath);
end;

function PalLink(oldPath, newPath: PChar): Integer;
begin
  Result := PalBackendLink(oldPath, newPath);
end;

function PalHasFiles: Boolean;
begin
  Result := PalBackendHasFiles;
end;

function PalHasSockets: Boolean;
begin
  Result := PalBackendHasSockets;
end;

function PalHasThreads: Boolean;
begin
  Result := PalBackendHasThreads;
end;

function PalHasDynlib: Boolean;
begin
  Result := PalBackendHasDynlib;
end;

function PalDlOpen(name: PChar): Pointer;
begin
  Result := PalBackendDlOpen(name);
end;

function PalDlSym(handle: Pointer; sym: PChar): Pointer;
begin
  Result := PalBackendDlSym(handle, sym);
end;

function PalDlClose(handle: Pointer): Integer;
begin
  Result := PalBackendDlClose(handle);
end;

function PalUnsupported: Integer;
begin
  Result := PAL_ERR_UNSUPPORTED;
end;

function PalOpen(path: PChar; flags, mode: Integer): Integer;
begin
  Result := PalBackendOpen(path, flags, mode);
end;

function PalRead(handle: Integer; buf: Pointer; len: Integer): Int64;
begin
  Result := PalBackendRead(handle, buf, len);
end;

function PalWrite(handle: Integer; buf: Pointer; len: Integer): Int64;
begin
  Result := PalBackendWrite(handle, buf, len);
end;

function PalSeek(handle: Integer; offset: Int64; whence: Integer): Int64;
begin
  Result := PalBackendSeek(handle, offset, whence);
end;

function PalTell(handle: Integer): Int64;
begin
  Result := PalSeek(handle, 0, PAL_SEEK_CUR);
end;

function PalFlush(handle: Integer): Integer;
begin
  Result := PalBackendFlush(handle);
end;

function PalClose(handle: Integer): Integer;
begin
  Result := PalBackendClose(handle);
end;

function PalIgnoreSignal(sig: Integer): Integer;
begin
  Result := PalBackendIgnoreSignal(sig);
end;

function PalSetSignalFlags(sig, flagsOn, flagsOff: Integer): Integer;
begin
  Result := PalBackendSetSignalFlags(sig, flagsOn, flagsOff);
end;

function PalDelete(path: PChar): Integer;
begin
  Result := PalBackendDelete(path);
end;

function PalRename(oldPath, newPath: PChar): Integer;
begin
  Result := PalBackendRename(oldPath, newPath);
end;

function PalMkdir(path: PChar; mode: Integer): Integer;
begin
  Result := PalBackendMkdir(path, mode);
end;

function PalRmdir(path: PChar): Integer;
begin
  Result := PalBackendRmdir(path);
end;

function PalGetDents64(handle: Integer; buf: Pointer; len: Integer): Int64;
begin
  Result := PalBackendGetDents64(handle, buf, len);
end;

function PalStat(path: PChar; var info: TPalFileStat): Integer;
begin
  Result := PalBackendStat(path, info);
end;

function PalStatAt(dirHandle: Integer; path: PChar; var info: TPalFileStat): Integer;
begin
  Result := PalBackendStatAt(dirHandle, path, info);
end;

function PalFstat(handle: Integer; var info: TPalFileStat): Integer;
begin
  Result := PalBackendFstat(handle, info);
end;

function PalLstat(path: PChar; var info: TPalFileStat): Integer;
begin
  Result := PalBackendLstat(path, info);
end;

function PalFlock(handle, operation: Integer): Integer;
begin
  Result := PalBackendFlock(handle, operation);
end;

function PalFcntl(handle, cmd: Integer; arg: Int64): Integer;
begin
  Result := PalBackendFcntl(handle, cmd, arg);
end;

function PalFsync(handle: Integer): Integer;
begin
  Result := PalBackendFsync(handle);
end;

function PalFdatasync(handle: Integer): Integer;
begin
  Result := PalBackendFdatasync(handle);
end;

function PalSync: Integer;
begin
  Result := PalBackendSync;
end;

function PalSetsid: Integer;
begin
  Result := PalBackendSetsid;
end;

function PalGetGroups(count: Integer; list: Pointer): Integer;
begin
  Result := PalBackendGetGroups(count, list);
end;

function PalGetPriority(which, who: Integer): Integer;
{ Passes the kernel's BIASED result through unchanged (20-nice); the crtl
  wrapper converts. See PalBackendGetPriority for why. }
begin
  Result := PalBackendGetPriority(which, who);
end;

function PalSetPriority(which, who, prio: Integer): Integer;
begin
  Result := PalBackendSetPriority(which, who, prio);
end;

function PalGetSid(pid: Integer): Integer;
begin
  Result := PalBackendGetSid(pid);
end;

function PalRawSyscall(num, a1, a2, a3, a4, a5, a6: NativeInt): NativeInt;
begin
  Result := PalBackendRawSyscall(num, a1, a2, a3, a4, a5, a6);
end;

function PalSetPgid(pid, pgid: Integer): Integer;
begin
  Result := PalBackendSetPgid(pid, pgid);
end;

function PalGetPgid(pid: Integer): Integer;
begin
  Result := PalBackendGetPgid(pid);
end;

function PalAlarm(seconds: LongWord): Integer;
begin
  Result := PalBackendAlarm(seconds);
end;

function PalSetHostname(name: PChar; len: Integer): Integer;
begin
  Result := PalBackendSetHostname(name, len);
end;

function PalSetGroups(count: Integer; list: Pointer): Integer;
begin
  Result := PalBackendSetGroups(count, list);
end;

function PalSigTimedWait(setPtr: Pointer; setSize, sec, nsec: Integer): Integer;
begin
  Result := PalBackendSigTimedWait(setPtr, setSize, sec, nsec);
end;

function PalSigProcMask(how: Integer; setPtr, oldSetPtr: Pointer; setSize: Integer): Integer;
begin
  Result := PalBackendSigProcMask(how, setPtr, oldSetPtr, setSize);
end;

function PalClockSetTime(clockId: Integer; sec, nsec: Int64): Integer;
begin
  Result := PalBackendClockSetTime(clockId, sec, nsec);
end;

function PalClockGetTime(clockId: Integer; var sec, nsec: Int64): Integer;
begin
  Result := PalBackendClockGetTime(clockId, sec, nsec);
end;

function PalExit(code: Integer): Integer;
begin
  Result := PalBackendExit(code);
end;

function PalRandomBytes(buf: Pointer; n: Integer): Integer;
begin
  Result := PalBackendRandomBytes(buf, n);
end;

function PalUtimensat(dirFd: Integer; path: PChar;
                      aSec, aNsec, mSec, mNsec: Int64;
                      flags: Integer): Integer;
begin
  Result := PalBackendUtimensat(dirFd, path, aSec, aNsec, mSec, mNsec, flags);
end;

function PalChmod(path: PChar; mode: Integer): Integer;
begin
  Result := PalBackendChmod(path, mode);
end;

function PalChown(path: PChar; owner, group: Integer): Integer;
begin
  Result := PalBackendChown(path, owner, group);
end;

function PalLchown(path: PChar; owner, group: Integer): Integer;
begin
  Result := PalBackendLchown(path, owner, group);
end;

function PalTruncate(path: PChar; length: Int64): Integer;
begin
  Result := PalBackendTruncate(path, length);
end;

function PalTimes(buf: Pointer): Int64;
begin
  Result := PalBackendTimes(buf);
end;

function PalUname(buf: Pointer): Integer;
begin
  Result := PalBackendUname(buf);
end;

function PalPrlimit(resource: Integer; newLim, oldLim: Pointer): Integer;
begin
  Result := PalBackendPrlimit(resource, newLim, oldLim);
end;

function PalGetrusage(who: Integer; usage: Pointer): Integer;
begin
  Result := PalBackendGetrusage(who, usage);
end;

function PalMknod(path: PChar; mode: Integer; dev: Int64): Integer;
begin
  Result := PalBackendMknod(path, mode, dev);
end;

function PalUmask(mask: Integer): Integer;
begin
  Result := PalBackendUmask(mask);
end;

function PalFchmod(handle, mode: Integer): Integer;
begin
  Result := PalBackendFchmod(handle, mode);
end;

function PalFtruncate(handle: Integer; length: Int64): Integer;
begin
  Result := PalBackendFtruncate(handle, length);
end;

function PalAccess(path: PChar; mode: Integer): Integer;
begin
  Result := PalBackendAccess(path, mode);
end;

function PalFchown(handle, owner, group: Integer): Integer;
begin
  Result := PalBackendFchown(handle, owner, group);
end;

function PalGeteuid: Integer;
begin
  Result := PalBackendGeteuid;
end;

function PalReadlink(path: PChar; buf: Pointer; bufsz: Integer): Integer;
begin
  Result := PalBackendReadlink(path, buf, bufsz);
end;

function PalGetpid: Integer;
begin
  Result := PalBackendGetpid;
end;

function PalGetcwd(buf: PChar; size: Integer): Integer;
begin
  Result := PalBackendGetcwd(buf, size);
end;

function PalNanosleep(sec, nsec: Int64): Integer;
begin
  Result := PalBackendNanosleep(sec, nsec);
end;

function PalRealtime(var sec, nsec: Int64): Integer;
begin
  Result := PalBackendRealtime(sec, nsec);
end;

function PalUtimes(path: PChar; atimeSec, mtimeSec: Int64): Integer;
begin
  Result := PalBackendUtimes(path, atimeSec, mtimeSec);
end;

function PalMmapAnonProt(len: Int64; prot: Integer): Pointer;
begin
  Result := PalBackendMmapAnonProt(len, prot);
end;

function PalMprotect(addr: Pointer; len: Int64; prot: Integer): Integer;
begin
  Result := PalBackendMprotect(addr, len, prot);
end;

function PalMmapAnon(len: Int64): Pointer;
begin
  Result := PalBackendMmapAnon(len);
end;

function PalMunmap(addr: Pointer; len: Int64): Integer;
begin
  Result := PalBackendMunmap(addr, len);
end;

function PalMmapFile(fd: Integer; len: Int64; prot: Integer): Pointer;
begin
  Result := PalBackendMmapFile(fd, len, prot);
end;

function PalMmapShared(fd: Integer; offset, len: Int64; prot: Integer; shared: Boolean): Pointer;
begin
  Result := PalBackendMmapShared(fd, offset, len, prot, shared);
end;

function PalMsync(addr: Pointer; len: Int64): Integer;
begin
  Result := PalBackendMsync(addr, len);
end;

function PalSocket(domain, kind, proto: Integer): Integer;
begin
  Result := PalBackendSocket(domain, kind, proto);
end;

function PalSetSocketReuseAddr(handle, enabled: Integer): Integer;
begin
  Result := PalBackendSetSocketReuseAddr(handle, enabled);
end;

function PalSetSockOpt(handle, level, optname: Integer; valPtr: Pointer; valLen: Integer): Integer;
begin
  Result := PalBackendSetSockOpt(handle, level, optname, valPtr, valLen);
end;

function PalSetSocketNonBlocking(handle, enabled: Integer): Integer;
begin
  Result := PalBackendSetSocketNonBlocking(handle, enabled);
end;

function PalSetSocketTimeoutMs(handle, timeoutMs: Integer): Integer;
begin
  Result := PalBackendSetSocketTimeoutMs(handle, timeoutMs);
end;

function PalBindIpv4(handle: Integer; hostAddr: LongWord; port: Integer): Integer;
begin
  Result := PalBackendBindIpv4(handle, hostAddr, port);
end;

function PalConnectIpv4(handle: Integer; hostAddr: LongWord; port: Integer): Integer;
begin
  Result := PalBackendConnectIpv4(handle, hostAddr, port);
end;

function PalConnectUnix(handle: Integer; const path: string): Integer;
begin
  Result := PalBackendConnectUnix(handle, path);
end;

function PalBindIpv6(handle: Integer; const addr: TPalIn6Addr;
                     port, scopeId: Integer): Integer;
begin
  Result := PalBackendBindIpv6(handle, addr, port, scopeId);
end;

function PalConnectIpv6(handle: Integer; const addr: TPalIn6Addr;
                        port, scopeId: Integer): Integer;
begin
  Result := PalBackendConnectIpv6(handle, addr, port, scopeId);
end;

function PalIn6Loopback: TPalIn6Addr;
var i: Integer;
begin
  for i := 0 to 15 do Result.Bytes[i] := 0;
  Result.Bytes[15] := 1;                      { ::1 }
end;

function PalIn6Any: TPalIn6Addr;
var i: Integer;
begin
  for i := 0 to 15 do Result.Bytes[i] := 0;   { :: }
end;

function PalListen(handle, backlog: Integer): Integer;
begin
  Result := PalBackendListen(handle, backlog);
end;

function PalAccept(handle: Integer): Integer;
begin
  Result := PalBackendAccept(handle);
end;

const
  { Linux's numbers, and the only place in the PAL facade that names them. }
  POSIX_MSG_OOB      = 1;
  POSIX_MSG_PEEK     = 2;
  POSIX_MSG_DONTWAIT = $40;
  POSIX_MSG_WAITALL  = $100;
  POSIX_MSG_NOSIGNAL = $4000;
  POSIX_MSG_KNOWN    = POSIX_MSG_OOB or POSIX_MSG_PEEK or POSIX_MSG_DONTWAIT or
                       POSIX_MSG_WAITALL or POSIX_MSG_NOSIGNAL;

function PalMsgFromPosix(flags: Integer; var outFlags: Integer): Boolean;
begin
  outFlags := 0;
  if (flags and not POSIX_MSG_KNOWN) <> 0 then begin PalMsgFromPosix := False; Exit; end;
  if (flags and POSIX_MSG_OOB) <> 0 then outFlags := outFlags or PAL_MSG_OOB;
  if (flags and POSIX_MSG_PEEK) <> 0 then outFlags := outFlags or PAL_MSG_PEEK;
  if (flags and POSIX_MSG_DONTWAIT) <> 0 then outFlags := outFlags or PAL_MSG_DONTWAIT;
  if (flags and POSIX_MSG_WAITALL) <> 0 then outFlags := outFlags or PAL_MSG_WAITALL;
  PalMsgFromPosix := True;
end;

function PalRecv(handle: Integer; buf: Pointer; len: Integer; flags: Integer): Int64;
begin
  Result := PalBackendRecv(handle, buf, len, flags);
end;

function PalSend(handle: Integer; buf: Pointer; len: Integer; flags: Integer): Int64;
begin
  Result := PalBackendSend(handle, buf, len, flags);
end;

function PalShutdown(handle, how: Integer): Integer;
begin
  Result := PalBackendShutdown(handle, how);
end;

function PalSocketClose(handle: Integer): Integer;
begin
  Result := PalBackendSocketClose(handle);
end;

function PalSendToIpv4(handle: Integer; buf: Pointer; len: Integer; hostAddr: LongWord; port: Integer; flags: Integer): Int64;
begin
  Result := PalBackendSendToIpv4(handle, buf, len, hostAddr, port, flags);
end;

function PalSendToIpv6(handle: Integer; buf: Pointer; len: Integer;
                       const addr: TPalIn6Addr; port, scopeId: Integer; flags: Integer): Int64;
begin
  Result := PalBackendSendToIpv6(handle, buf, len, addr, port, scopeId, flags);
end;

function PalRecvFromIpv6(handle: Integer; buf: Pointer; len: Integer;
                         var outAddr: TPalIn6Addr; var outPort, outScopeId: Integer; flags: Integer): Int64;
begin
  Result := PalBackendRecvFromIpv6(handle, buf, len, outAddr, outPort, outScopeId, flags);
end;

function PalAcceptIpv6(handle: Integer; var outAddr: TPalIn6Addr;
                       var outPort, outScopeId: Integer): Integer;
begin
  Result := PalBackendAcceptIpv6(handle, outAddr, outPort, outScopeId);
end;

function PalRecvFromIpv4(handle: Integer; buf: Pointer; len: Integer; var outAddr: LongWord; var outPort: Integer; flags: Integer): Int64;
begin
  Result := PalBackendRecvFromIpv4(handle, buf, len, outAddr, outPort, flags);
end;

function PalPoll(handle, events, timeoutMs: Integer): Integer;
begin
  Result := PalBackendPoll(handle, events, timeoutMs);
end;

function PalPollSet(fds: Pointer; nfds: Integer; timeoutMs: Integer): Integer;
begin
  Result := PalBackendPollSet(fds, nfds, timeoutMs);
end;

function PalGetSockError(handle: Integer): Integer;
begin
  Result := PalBackendGetSockError(handle);
end;

function PalGetSockNameIpv4(handle: Integer; var outAddr: LongWord; var outPort: Integer): Integer;
begin
  Result := PalBackendGetSockNameIpv4(handle, outAddr, outPort);
end;

function PalGetPeerNameIpv4(handle: Integer; var outAddr: LongWord; var outPort: Integer): Integer;
begin
  Result := PalBackendGetPeerNameIpv4(handle, outAddr, outPort);
end;

function PalGetSockOpt(handle, level, optname: Integer; valPtr: Pointer; lenPtr: Pointer): Integer;
begin
  Result := PalBackendGetSockOpt(handle, level, optname, valPtr, lenPtr);
end;

function PalIoctl(handle: Integer; cmd: NativeInt; argp: Pointer): Integer;
begin
  Result := PalBackendIoctl(handle, cmd, argp);
end;

function PalAcceptIpv4(handle: Integer; var outAddr: LongWord; var outPort: Integer): Integer;
begin
  Result := PalBackendAcceptIpv4(handle, outAddr, outPort);
end;

function PalMonotonicMillis: Int64;
begin
  Result := PalBackendMonotonicMillis;
end;

procedure PalDrainPending;
begin
  if PalPendingDrain <> nil then
    PalPendingDrain;
end;

procedure PalYield;
begin
  PalBackendYield;
end;

function PalFork: Integer;
begin
  Result := PalBackendFork;
end;

function PalExecve(path: PChar; argv, envp: Pointer): Integer;
begin
  Result := PalBackendExecve(path, argv, envp);
end;

function PalPipe2(var pipefd: array of Integer; flags: Integer): Integer;
begin
  Result := PalBackendPipe2(pipefd, flags);
end;

function PalDup2(oldFd, newFd: Integer): Integer;
begin
  Result := PalBackendDup2(oldFd, newFd);
end;

function PalWait4(pid: Integer; wstatus: Pointer; options: Integer; rusage: Pointer): Integer;
var pause: Int64; ignored: Integer;
begin
  { a wait goes on after a signal's handler, a sleep does not: a program whose
    handlers run at safe points asks and sleeps }
  if (PalPendingDrain <> nil) and ((options and 1) = 0) then
  begin
    pause := 500000;
    repeat
      PalDrainPending;
      Result := PalBackendWait4(pid, wstatus, options or 1, rusage);
      if Result <> 0 then Exit;
      ignored := PalNanosleep(0, pause);
      if pause < 16000000 then pause := pause * 2;
    until False;
  end;
  Result := PalBackendWait4(pid, wstatus, options, rusage);
end;

function PalKill(pid, sig: Integer): Integer;
begin
  Result := PalBackendKill(pid, sig);
end;

function PalVforkAndExec(path: PChar; argv, envp: Pointer; stdinReadFd, stdinWriteFd, stdoutReadFd, stdoutWriteFd: Integer): Integer;
begin
  Result := PalBackendVforkAndExec(path, argv, envp, stdinReadFd, stdinWriteFd, stdoutReadFd, stdoutWriteFd);
end;

function PalVforkAndExec3(path: PChar; argv, envp: Pointer; stdinReadFd, stdinWriteFd, stdoutReadFd, stdoutWriteFd, stderrReadFd, stderrWriteFd: Integer): Integer;
begin
  Result := PalBackendVforkAndExec3(path, argv, envp, stdinReadFd, stdinWriteFd,
                                    stdoutReadFd, stdoutWriteFd, stderrReadFd, stderrWriteFd);
end;

end.
