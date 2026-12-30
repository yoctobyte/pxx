{ SPDX-License-Identifier: Zlib }
unit mimic_socket;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ Python's `socket`, the IPv4 TCP subset, over this RTL's PAL socket layer
  (lib/rtl/platform.pas). The same unit serves a desktop program (the POSIX
  backend) and an ESP one (the lwIP backend), which is the point: a NilPy HTTP
  server written against CPython's names runs on both.

  `import socket` RESOLVES here through the NilPy import resolver's `mimic_`
  fallback, as mimic_urllib_request does; `--no-shims` turns it into an error.

  WHAT WORKS: socket(AF_INET, SOCK_STREAM); bind((host, port)), listen,
  accept -> (conn, (ip, port)), connect((host, port)), recv, send, sendall,
  close, setsockopt(SOL_SOCKET, SO_REUSEADDR, 1), setblocking, getsockname,
  fileno, and `with`. A host is a dotted quad, '' / '0.0.0.0' (any) or
  'localhost'. settimeout / gettimeout in all three of CPython's modes: None
  blocks, 0 is non-blocking, and t > 0 makes connect, accept, recv and send
  each give up after t seconds with TimeoutError('timed out') -- done as
  CPython does it, a non-blocking socket plus a poll per call.

  UDP: socket(AF_INET, SOCK_DGRAM) with sendto, recvfrom -> (data, (ip,
  port)), and recv; settimeout works on it as on TCP. getaddrinfo(host, port)
  returns MicroPython's single entry. A host NAME resolves through dns.pas
  (lwIP's resolver on an ESP) and an unknown one raises gaierror; MicroPython's
  umqtt and ntptime asked for both (tools/mpy_driver_census.sh net).
  On a desktop also AF_UNIX and AF_INET6, socketpair, dup and socket(fileno=).
  An ESP takes AF_INET alone, and says so (OSError at construction).

  makefile gives a file over the socket, buffered here: a timeout holds for its
  reads too. The socket stays open until the files made of it are closed.

  ERRORS are raised as CPython raises them: the OSError SUBCLASS its errno
  selects (ConnectionRefusedError, ConnectionResetError, TimeoutError,
  BlockingIOError, ...) with the text CPython-on-Linux prints --
  `[Errno 111] Connection refused`. The PAL hands back -errno in Linux
  numbering on every backend (the ESP one translates lwIP's newlib errno), so
  the number means the same thing on a desktop and on an ESP32.
  `socket.error` is OSError, as in CPython 3.

  The constants are CPython-on-Linux's values, because they are what a
  program prints; they are mapped to the PAL's own at each call, never passed
  through, so the ESP backend's lwIP numbering is never exposed. }

interface

uses pylib, sysutils, platform, dns, dns_wire_core;   { TDnsIpv4Array }

const
  AF_UNSPEC    = 0;
  AF_UNIX      = 1;
  AF_INET      = 2;
  AF_INET6     = 10;
  SOCK_STREAM  = 1;
  SOCK_DGRAM   = 2;
  SOCK_RAW     = 3;
  SOCK_SEQPACKET = 5;
  SOCK_NONBLOCK = 2048;
  SOCK_CLOEXEC = 524288;
  SOMAXCONN    = 4096;
  IPPROTO_IP   = 0;
  IPPROTO_ICMP = 1;
  IPPROTO_IPV6 = 41;
  IPV6_V6ONLY  = 26;
  IP_TOS       = 1;
  IP_TTL       = 2;
  IP_MULTICAST_IF = 32;
  IP_MULTICAST_TTL = 33;
  IP_MULTICAST_LOOP = 34;
  IP_ADD_MEMBERSHIP = 35;
  IP_DROP_MEMBERSHIP = 36;
  TCP_KEEPIDLE = 4;
  TCP_KEEPINTVL = 5;
  TCP_KEEPCNT  = 6;
  TCP_USER_TIMEOUT = 18;
  TCP_QUICKACK = 12;
  TCP_FASTOPEN = 23;
  SO_TYPE      = 3;
  SO_ERROR     = 4;
  SO_DONTROUTE = 5;
  SO_OOBINLINE = 10;
  SO_LINGER    = 13;
  SO_RCVTIMEO  = 20;
  SO_SNDTIMEO  = 21;
  MSG_OOB      = 1;
  MSG_PEEK     = 2;
  MSG_DONTROUTE = 4;
  MSG_TRUNC    = 32;
  MSG_DONTWAIT = 64;
  MSG_WAITALL  = 256;
  MSG_NOSIGNAL = 16384;
  INADDR_ANY   = 0;
  INADDR_BROADCAST = 4294967295;
  INADDR_LOOPBACK = 2130706433;
  AI_PASSIVE   = 1;
  AI_CANONNAME = 2;
  AI_NUMERICHOST = 4;
  AI_NUMERICSERV = 1024;
  NI_NUMERICHOST = 1;
  NI_NUMERICSERV = 2;
  EAI_FAMILY   = -6;
  EAI_NONAME   = -2;
  EAI_SERVICE  = -8;
  has_ipv6     = True;
  IPPROTO_TCP  = 6;
  TCP_NODELAY = 1;
  IPPROTO_UDP  = 17;
  SOL_SOCKET   = 1;
  SO_REUSEADDR = 2;
  SO_BROADCAST = 6;
  SO_SNDBUF    = 7;
  SO_RCVBUF    = 8;
  SO_KEEPALIVE = 9;
  SO_REUSEPORT = 15;
  SHUT_RD      = 0;
  SHUT_WR      = 1;
  SHUT_RDWR    = 2;

type
  socket = class;
  SocketIO = class;
  error = OSError;
  gaierror = class(OSError) end;
  herror = class(OSError) end;
  timeout = TimeoutError;

  socket = class
  protected
    FHandle: Integer;
    FTimeoutMs: Integer;   { -1 blocking (None), 0 non-blocking, else the timeout }
    FType: Integer;        { SOCK_STREAM or SOCK_DGRAM }
    FFiles: Integer;       { made by makefile and not closed yet }
    FClosed: Boolean;      { close was called }
    procedure Release;     { the fd goes: closed, and no file is left }
    { The three stream primitives every stream method below is written over.
      Virtual so that ssl's SSLSocket (lib/rtl/platform/esp/mimic_ssl.pas) is
      this class with its bytes encrypted: recv, send, sendall, read, readinto,
      readline and write all work over TLS without a second copy of any of
      them. RawRecv/RawSend return the count or a -errno. }
    procedure Wait(events: Integer); virtual;
    function RawRecv(p: PByte; len: Integer): Int64; virtual;
    function RawSend(p: PByte; len: Integer): Int64; virtual;
    function RecvFull(p: PByte; want: Integer): Integer;
  public
    family: Integer;
    &type: Integer;
    proto: Integer;
    constructor Create(family: Integer = -1; &type: Integer = -1;
      proto: Integer = -1; const fileno: Variant = -1);
    destructor Destroy; override;
    { A socket object over an fd that is already open (ssl's SSLSocket takes
      the wrapped socket's fd this way). Not a Python-visible spelling. }
    constructor Adopt(handle, timeoutMs: Integer);
    { CPython's socket.detach(): this object goes to the closed state and
      the fd is returned, still open, for its new owner. }
    function detach: Integer;
    procedure bind(const address: Variant);
    procedure listen(backlog: Integer = 128);
    function accept: TPyList;
    procedure connect(const address: Variant);
    { the errno it would raise, 0 for none }
    function connect_ex(const address: Variant): Int64;
    function recv(bufsize: Integer; flags: Integer = 0): TPyBytes;
    function recv_into(buffer: TPyBytes; nbytes: Integer = 0; flags: Integer = 0): Integer;
    function send(data: TPyBytes; flags: Integer = 0): Integer;
    procedure sendall(data: TPyBytes; flags: Integer = 0);
    { (data, address) or (data, flags, address) }
    function sendto(data: TPyBytes; const address: Variant; const more: Variant = nil): Integer;
    function recvfrom(bufsize: Integer; flags: Integer = 0): TPyList;
    function recvfrom_into(buffer: TPyBytes; nbytes: Integer = 0; flags: Integer = 0): TPyList;
    { what is left of a file, from where it stands }
    function sendfile(const file_: Variant; offset: Int64 = 0; const count: Variant = nil): Int64;
    function makefile(const mode: AnsiString = 'r'; const buffering: Variant = nil;
      const encoding: Variant = nil; const errors: Variant = nil;
      const newline: Variant = nil): SocketIO;
    function dup: socket;
    { MicroPython's stream methods, which its socket carries and CPython's does
      not (py/stream.c, v1.26.1). read(n) loops until n bytes or EOF, as
      mp_stream_rw does; read() reads to EOF; readinto fills the buffer or up to
      nbytes; readline keeps the newline; write(buf[, max_len]) and
      write(buf, off, max_len) write everything they are given and return the
      count. umqtt is written against these. }
    function read(n: Integer = -1): TPyBytes;
    function readinto(buf: TPyBytes; nbytes: Integer = -1): Integer;
    function readline(size: Integer = -1): TPyBytes;
    function write(const data: Variant; a2: Integer = -1; a3: Integer = -1): Integer;
    procedure setsockopt(level, optname: Integer; const value: Variant);
    function getsockopt(level, optname: Integer; buflen: Integer = 0): Variant;
    procedure setblocking(flag: Boolean);
    function getblocking: Boolean;
    procedure settimeout(const value: Variant);
    function gettimeout: Variant;
    property timeout: Variant read gettimeout;
    function getsockname: Variant;
    function getpeername: Variant;
    procedure shutdown(how: Integer);
    procedure close; virtual;
    function fileno: Integer;
    function __enter__: socket;
    procedure __exit__(const a, b, c: Variant);
    function __repr__: AnsiString;
  end;

  { The file makefile answers with: bytes, or text over UTF-8 or another
    encoding of pylib's. }
  SocketIO = class
  protected
    FSock: Variant;
    FBuf: array of Byte;
    FPos, FEnd: Integer;
    FOut: TPyBytes;        { written and not sent yet; nil: unbuffered }
    FText, FKeep, FLate: Boolean;   { FKeep: line ends as they come }
    FEnc, FErr: AnsiString;
    FRead, FWrite: Boolean;
    function Sock: socket;
    function Fill: Boolean;
    procedure Check(reading: Boolean);
    function TakeLine(limit: Integer): TPyBytes;
    function TakeSome(n: Integer): TPyBytes;
    function Shown(b: TPyBytes): Variant;
  public
    closed: Boolean;
    name: Integer;
    mode: AnsiString;
    encoding, errors: Variant;       { None for bytes }
    constructor Create(const owner: Variant; const amode: AnsiString);
    destructor Destroy; override;
    function read(const size: Variant = nil): Variant;
    function read1(size: Integer = -1): Variant;
    function peek(size: Integer = 0): TPyBytes;
    function readline(size: Integer = -1): Variant;
    function readlines(hint: Integer = -1): TPyList;
    function readinto(buf: TPyBytes): Integer;
    function write(const data: Variant): Integer;
    procedure writelines(const lines: Variant);
    procedure flush;
    procedure close;
    function readable: Boolean;
    function writable: Boolean;
    function seekable: Boolean;
    function isatty: Boolean;
    function fileno: Integer;
    function __iter__: SocketIO;
    function __next__: Variant;
    function __enter__: SocketIO;
    procedure __exit__(const a, b, c: Variant);
  end;

{ getaddrinfo(host, port) -> [(family, type, proto, canonname, (ip, port))].
  ONE entry, as MicroPython returns, and every MicroPython caller reads
  [0][-1]; CPython lists one per socket type when `type_` is 0. A dotted quad,
  '' and 'localhost' need no lookup; any other name goes through dns.pas
  (lwIP's resolver on an ESP, whose nameservers come by DHCP). A name that
  does not resolve raises gaierror, an OSError, as CPython does. }
function getaddrinfo(const host: AnsiString; port: Integer; family: Integer = 0;
  &type: Integer = 0; proto: Integer = 0; flags: Integer = 0): TPyList;

{ gethostname() -> the kernel's node name, uname(2)'s second field, as CPython's
  reads it. An ESP has no uname, and MicroPython's socket has no gethostname,
  so it raises OSError there rather than inventing a name. }
function gethostname: AnsiString;

function gethostbyname(const hostname: AnsiString): AnsiString;
function gethostbyname_ex(const hostname: AnsiString): TPyList;
{ The name itself, or this machine's for none: there is no reverse look-up. }
function getfqdn(const name: AnsiString = ''): AnsiString;
function inet_aton(const ip_string: AnsiString): TPyBytes;
function inet_ntoa(packed_ip: TPyBytes): AnsiString;
function inet_pton(address_family: Integer; const ip_string: AnsiString): TPyBytes;
function inet_ntop(address_family: Integer; packed_ip: TPyBytes): AnsiString;
function htons(x: Int64): Int64;
function ntohs(x: Int64): Int64;
function htonl(x: Int64): Int64;
function ntohl(x: Int64): Int64;
procedure setdefaulttimeout(const timeout: Variant);
function getdefaulttimeout: Variant;
function has_dualstack_ipv6: Boolean;
function fromfd(fd: Int64; family, &type: Integer; proto: Integer = 0): socket;
function socketpair(family: Integer = AF_UNIX; &type: Integer = SOCK_STREAM;
  proto: Integer = 0): TPyList;
procedure close(fd: Integer);

{ A connected TCP socket. Without a timeout it blocks, as does CPython's. }
function create_connection(const address: TPyList; timeout: Variant = nil;
  source_address: Variant = nil): socket;
{ A listening one, address reusable, as CPython's. }
function create_server(const address: TPyList; family: Integer = AF_INET;
  backlog: Integer = 128; reuse_port: Boolean = False; dualstack_ipv6: Boolean = False): socket;

{ Raise what CPython raises for the -errno `rc` (below); exported for the ssl
  unit, whose socket errors must read exactly as a plain socket's do. }
procedure SocketFail(const what: AnsiString; rc: Int64);

implementation

{ PAL error codes are negative errnos in the Linux numbering on every backend. }
{ glibc's strerror text, which is what CPython on Linux prints, for the
  errnos a socket call can produce; anything else prints its number only. }
function SockStrError(e: Integer): AnsiString;
begin
  case e of
    1: SockStrError := 'Operation not permitted';
    4: SockStrError := 'Interrupted system call';
    5: SockStrError := 'Input/output error';
    9: SockStrError := 'Bad file descriptor';
    11: SockStrError := 'Resource temporarily unavailable';
    12: SockStrError := 'Cannot allocate memory';
    13: SockStrError := 'Permission denied';
    22: SockStrError := 'Invalid argument';
    23: SockStrError := 'Too many open files in system';
    24: SockStrError := 'Too many open files';
    32: SockStrError := 'Broken pipe';
    88: SockStrError := 'Socket operation on non-socket';
    89: SockStrError := 'Destination address required';
    90: SockStrError := 'Message too long';
    91: SockStrError := 'Protocol wrong type for socket';
    92: SockStrError := 'Protocol not available';
    93: SockStrError := 'Protocol not supported';
    95: SockStrError := 'Operation not supported';
    97: SockStrError := 'Address family not supported by protocol';
    98: SockStrError := 'Address already in use';
    99: SockStrError := 'Cannot assign requested address';
    100: SockStrError := 'Network is down';
    101: SockStrError := 'Network is unreachable';
    102: SockStrError := 'Network dropped connection on reset';
    103: SockStrError := 'Software caused connection abort';
    104: SockStrError := 'Connection reset by peer';
    105: SockStrError := 'No buffer space available';
    106: SockStrError := 'Transport endpoint is already connected';
    107: SockStrError := 'Transport endpoint is not connected';
    108: SockStrError := 'Cannot send after transport endpoint shutdown';
    110: SockStrError := 'Connection timed out';
    111: SockStrError := 'Connection refused';
    112: SockStrError := 'Host is down';
    113: SockStrError := 'No route to host';
    114: SockStrError := 'Operation already in progress';
    115: SockStrError := 'Operation now in progress';
  else
    SockStrError := 'Unknown error ' + IntToStr(e);
  end;
end;

procedure FailName;
{ gaierror(-2, ..), what getaddrinfo raises for a name that nobody knows }
var g: gaierror;
begin
  g := gaierror.Create('[Errno -2] Name or service not known');
{$if declared(pyos_raise_errno)}
  g.errno := -2;
  g.strerror := 'Name or service not known';
{$endif}
  raise g;
end;

{ Raise what CPython raises for -errno `rc`: the PEP 3151 subclass the errno
  selects, str() `[Errno N] <strerror>`. `what` names the call only when the
  backend reported no errno at all (a bare -1 with nothing behind it). }
procedure Fail(const what: AnsiString; rc: Int64);
var e: Integer; msg: AnsiString;
begin
  e := -rc;
  if e <= 0 then raise OSError.Create(what + ' failed (no errno)');
{$if declared(pyos_raise_errno)}
  { with .errno and .strerror }
  pyos_raise_errno(e, SockStrError(e));
{$endif}
  msg := '[Errno ' + IntToStr(e) + '] ' + SockStrError(e);
  case e of
    11, 114, 115: raise BlockingIOError.Create(msg);   { EAGAIN EALREADY EINPROGRESS }
    32, 108: raise BrokenPipeError.Create(msg);         { EPIPE ESHUTDOWN }
    103: raise ConnectionAbortedError.Create(msg);
    104: raise ConnectionResetError.Create(msg);
    111: raise ConnectionRefusedError.Create(msg);
    110: raise TimeoutError.Create(msg);
    4: raise InterruptedError.Create(msg);
  end;
  raise OSError.Create(msg);
end;

function gethostname: AnsiString;
var
  buf: array[0..6 * 65 - 1] of Byte;   { struct utsname: six 65-byte fields }
  i: Integer;
begin
  FillChar(buf[0], SizeOf(buf), 0);
  if PalUname(@buf[0]) < 0 then
    raise OSError.Create('gethostname: no uname on this target');
  Result := '';
  i := 65;                             { nodename is the second field }
  while (i < 130) and (buf[i] <> 0) do
  begin
    Result := Result + Chr(buf[i]);
    Inc(i);
  end;
end;

procedure SocketFail(const what: AnsiString; rc: Int64);
begin
  Fail(what, rc);
end;

function IpText(a: LongWord): AnsiString;
begin
  IpText := IntToStr((a shr 24) and 255) + '.' + IntToStr((a shr 16) and 255) + '.' +
            IntToStr((a shr 8) and 255) + '.' + IntToStr(a and 255);
end;

{ '' / '0.0.0.0' / 'localhost' / a dotted quad -> host-order address. }
function HostAddr(const host: AnsiString): LongWord;
var i, part, dots: Integer; acc: LongWord; ok: Boolean;
begin
  if (host = '') or (host = '0.0.0.0') then begin HostAddr := PAL_NET_IP_ANY; Exit; end;
  if host = 'localhost' then begin HostAddr := PAL_NET_IP_LOOPBACK; Exit; end;
  acc := 0; part := -1; dots := 0; ok := True;
  for i := 1 to Length(host) do
    if (host[i] >= '0') and (host[i] <= '9') then
    begin
      if part < 0 then part := 0;
      part := part * 10 + Ord(host[i]) - Ord('0');
      if part > 255 then ok := False;
    end
    else if (host[i] = '.') and (part >= 0) then
    begin
      acc := (acc shl 8) or LongWord(part);
      part := -1;
      dots := dots + 1;
    end
    else
      ok := False;
  if (not ok) or (dots <> 3) or (part < 0) then
    FailName;
  HostAddr := (acc shl 8) or LongWord(part);
end;

{ HostAddr, or a dns.pas lookup when the host is a name. }
function ResolveAddr(const host: AnsiString): LongWord;
var ips: TDnsIpv4Array; count, rc, i: Integer; numeric: Boolean;
begin
  numeric := (host = '') or (host = 'localhost');
  if not numeric then
  begin
    numeric := True;
    for i := 1 to Length(host) do
      if not (((host[i] >= '0') and (host[i] <= '9')) or (host[i] = '.')) then
        numeric := False;
  end;
  if numeric then begin ResolveAddr := HostAddr(host); Exit; end;
  count := 0;
  rc := DnsResolveHost(host, ips, count);
  if (rc < 0) or (count < 1) then
    FailName;
  ResolveAddr := ips[0];
end;

{ the elements of an address, which must be a tuple of `lo` to `hi` }
function AddrItems(const address: Variant; lo, hi: Integer; const fam, shape: AnsiString): TPyList;
begin
  if (pyvartag(address) <> 7) or not (TObject(pyvarobj(address)) is TPyList) then
    raise TypeError.Create('connect(): ' + fam + ' address must be tuple, not ' + pytype_name_v(address));
  Result := TPyList(pyvarobj(address));
  if (Result.count < lo) or (Result.count > hi) then
    raise TypeError.Create(fam + ' address must be a pair ' + shape);
end;

function PortOf(const v: Variant): Integer;
var n: Int64;
begin
  if not (pyvartag(v) in [1, 2, 4]) then
    raise TypeError.Create('''' + pytype_name_v(v) + ''' object cannot be interpreted as an integer');
  n := v;
  if (n < 0) or (n > 65535) then raise OverflowError.Create('bind(): port must be 0-65535.');
  Result := n;
end;

procedure SplitAddress(const address: Variant; var addr: LongWord; var port: Integer);
var h: AnsiString; l: TPyList;
begin
  l := AddrItems(address, 2, 2, 'AF_INET', '(host, port)');
  h := pystr_of(l.at(0));
  port := PortOf(l.at(1));
  addr := ResolveAddr(h);
end;

function AddrPair(addr: LongWord; port: Integer): TPyList;
var l: TPyList; v: Variant;
begin
  l := TPyList.Create;
  v := IpText(addr);
  l.append(v);
  v := port;
  l.append(v);
  AddrPair := pylist_mark_tuple(l);   { tuple(l) would COPY and strand l }
end;

type
  TSockAddr = array[0..127] of Byte;
  TIn6 = array[0..15] of Byte;

var
  DefTimeout: Integer = -1;

{ '::1', '1:2::3', '::ffff:1.2.3.4' }
function ParseV6(const t: AnsiString; var a: TIn6): Boolean;
var w: array[0..8] of Integer; n, gap, i, v, digits, dots: Integer; q: LongWord;
begin
  Result := False;
  n := 0; gap := -1; i := 1;
  if Length(t) < 2 then Exit;
  if t[1] = ':' then
  begin
    if t[2] <> ':' then Exit;
    gap := 0; i := 3;
  end;
  while i <= Length(t) do
  begin
    if n >= 8 then Exit;
    v := 0; digits := 0; dots := i;
    while (i <= Length(t)) and (t[i] in ['0'..'9', 'a'..'f', 'A'..'F']) do
    begin
      if t[i] <= '9' then v := v * 16 + Ord(t[i]) - 48 else v := v * 16 + (Ord(t[i]) and 15) + 9;
      Inc(digits);
      if digits > 4 then Exit;
      Inc(i);
    end;
    if digits = 0 then Exit;
    if (i <= Length(t)) and (t[i] = '.') then
    begin
      if n > 6 then Exit;
      try
        q := HostAddr(Copy(t, dots, Length(t)));
      except
        Exit;
      end;
      w[n] := q shr 16; w[n + 1] := q and $FFFF;
      Inc(n, 2);
      i := Length(t) + 1;
      Break;
    end;
    w[n] := v;
    Inc(n);
    if i > Length(t) then Break;
    if t[i] <> ':' then Exit;
    Inc(i);
    if i > Length(t) then Exit;
    if t[i] = ':' then
    begin
      if gap >= 0 then Exit;
      gap := n;
      Inc(i);
    end;
  end;
  if (gap < 0) and (n <> 8) or (n > 8) or (gap >= 0) and (n = 8) then Exit;
  if gap >= 0 then
  begin
    for i := n - 1 downto gap do w[i + 8 - n] := w[i];
    for i := gap to gap + 7 - n do w[i] := 0;
  end;
  for i := 0 to 7 do
  begin
    a[2 * i] := w[i] shr 8;
    a[2 * i + 1] := w[i] and 255;
  end;
  Result := True;
end;

function HexWord(v: Integer): AnsiString;
var i, d: Integer;
begin
  Result := '';
  for i := 3 downto 0 do
  begin
    d := (v shr (4 * i)) and 15;
    if (d <> 0) or (Result <> '') or (i = 0) then
      if d < 10 then Result := Result + Chr(48 + d) else Result := Result + Chr(87 + d);
  end;
end;

function TextV6(const a: TIn6): AnsiString;
var w: array[0..7] of Integer; i, j, at_, len: Integer;
begin
  for i := 0 to 7 do w[i] := a[2 * i] * 256 + a[2 * i + 1];
  at_ := -1; len := 1;
  i := 0;
  while i < 8 do
  begin
    j := i;
    while (j < 8) and (w[j] = 0) do Inc(j);
    if j - i > len then begin at_ := i; len := j - i; end;
    if j = i then Inc(i) else i := j;
  end;
  if (at_ = 0) and ((len = 6) or ((len = 5) and (w[5] = $FFFF))) then
  begin
    Result := '::';
    if len = 5 then Result := '::ffff:';
    Result := Result + IpText((LongWord(w[6]) shl 16) or LongWord(w[7]));
    Exit;
  end;
  Result := '';
  i := 0;
  while i < 8 do
    if i = at_ then
    begin
      Result := Result + '::';
      Inc(i, len);
    end
    else
    begin
      if (i > 0) and (i <> at_ + len) or (at_ < 0) and (i > 0) then Result := Result + ':';
      Result := Result + HexWord(w[i]);
      Inc(i);
    end;
end;

{$ifndef PXX_PLATFORM_ESP}
const
{$ifdef CPUX86_64}
  NR_socket = 41; NR_connect = 42; NR_accept4 = 288; NR_sendto = 44; NR_recvfrom = 45;
  NR_bind = 49; NR_getsockname = 51; NR_getpeername = 52; NR_socketpair = 53; NR_fcntl = 72;
  NR_getsockopt = 55; NR_setsockopt = 54;
{$else}{$ifdef CPU_I386}
  NR_socket = 359; NR_connect = 362; NR_accept4 = 364; NR_sendto = 369; NR_recvfrom = 371;
  NR_bind = 361; NR_getsockname = 367; NR_getpeername = 368; NR_socketpair = 360; NR_fcntl = 221;
  NR_getsockopt = 365; NR_setsockopt = 366;
{$else}{$ifdef CPU_ARM32}
  NR_socket = 281; NR_connect = 283; NR_accept4 = 366; NR_sendto = 290; NR_recvfrom = 292;
  NR_bind = 282; NR_getsockname = 286; NR_getpeername = 287; NR_socketpair = 288; NR_fcntl = 221;
  NR_getsockopt = 295; NR_setsockopt = 294;
{$else}   { the asm-generic table: aarch64, riscv32 }
  NR_socket = 198; NR_connect = 203; NR_accept4 = 242; NR_sendto = 206; NR_recvfrom = 207;
  NR_bind = 200; NR_getsockname = 204; NR_getpeername = 205; NR_socketpair = 199; NR_fcntl = 25;
  NR_getsockopt = 209; NR_setsockopt = 208;
{$endif}{$endif}{$endif}

procedure PutAddr(fam: Integer; const address: Variant; var sa: TSockAddr; var len: NativeInt);
var i, port: Integer; t: AnsiString; l: TPyList; a: TIn6; o: TObject; n: Int64; q: LongWord;
begin
  for i := 0 to 127 do sa[i] := 0;
  sa[0] := fam;                           { every target here is little-endian }
  if fam = AF_UNIX then
  begin
    o := nil;
    if pyvartag(address) = 7 then o := TObject(pyvarobj(address));
    if (o <> nil) and (o is TPyBytes) then
    begin
      SetLength(t, TPyBytes(o).FLen);
      if t <> '' then Move(PByte(TPyBytes(o).FData)^, t[1], Length(t));
    end
    else if o = nil then t := pystr_of(address)
    else t := pystr_of(address);
    if Length(t) > 108 - Ord((t = '') or (t[1] <> #0)) then raise OSError.Create('AF_UNIX path too long');
    if t <> '' then Move(t[1], sa[2], Length(t));
    len := 2 + Length(t);
    if (t <> '') and (t[1] <> #0) then Inc(len);
    Exit;
  end;
  if fam = AF_INET6 then
  begin
    l := AddrItems(address, 2, 4, 'AF_INET6', '(host, port[, flowinfo[, scopeid]])');
    port := PortOf(l.at(1));
    t := pystr_of(l.at(0));
    if t = 'localhost' then t := '::1';
    if t = '' then t := '::';
    i := Pos('%', t);
    if i > 0 then t := Copy(t, 1, i - 1);
    if not ParseV6(t, a) then FailName;
    Move(a[0], sa[8], 16);
    if l.count > 3 then
    begin
      n := l.at(3);
      for i := 0 to 3 do sa[24 + i] := (n shr (8 * i)) and 255;
    end;
    len := 28;
  end
  else
  begin
    SplitAddress(address, q, port);
    for i := 0 to 3 do sa[4 + i] := (q shr (24 - 8 * i)) and 255;
    len := 16;
  end;
  sa[2] := port shr 8;
  sa[3] := port and 255;
end;

function TakeAddr(const sa: TSockAddr; len: NativeInt): Variant;
var l: TPyList; a: TIn6; t: AnsiString; b: TPyBytes; n: Int64; i: Integer;
begin
  Result := pynone;
  if len < 2 then Exit;
  if sa[0] = AF_UNIX then
  begin
    len := len - 2;
    if (len > 0) and (sa[2] = 0) then
    begin
      b := TPyBytes.Create(len);
      Move(sa[2], PByte(b.FData)^, len);
      Result := TObject(b);
      PXXObjRelease(Pointer(b));
      Exit;
    end;
    t := '';
    i := 2;
    while (i < 2 + len) and (sa[i] <> 0) do begin t := t + Chr(sa[i]); Inc(i); end;
    Result := t;
    Exit;
  end;
  if sa[0] = AF_INET6 then
  begin
    Move(sa[8], a[0], 16);
    l := TPyList.Create;
    t := TextV6(a);
    l.append(t);
    l.append(Int64(sa[2] * 256 + sa[3]));
    n := 0;
    for i := 0 to 3 do n := n * 256 + sa[4 + i];
    l.append(n);
    n := 0;
    for i := 3 downto 0 do n := n * 256 + sa[24 + i];
    l.append(n);
    l := pylist_mark_tuple(l);
  end
  else
    l := AddrPair((LongWord(sa[4]) shl 24) or (LongWord(sa[5]) shl 16) or (LongWord(sa[6]) shl 8) or sa[7],
                  sa[2] * 256 + sa[3]);
  Result := TObject(l);
  PXXObjRelease(Pointer(l));
end;

function SockOpt(handle, level, optname: Integer; p, len: Pointer): Integer;
begin
  Result := PalRawSyscall(NR_getsockopt, handle, level, optname, NativeInt(p), NativeInt(len), 0);
end;

function AskName(nr, handle: Integer; const what: AnsiString): Variant;
var sa: TSockAddr; len: LongInt; rc: Int64;
begin
  len := 128;
  rc := PalRawSyscall(nr, handle, NativeInt(@sa[0]), NativeInt(@len), 0, 0, 0);
  if rc < 0 then Fail(what, rc);
  Result := TakeAddr(sa, len);
end;
{$else}
function SockOpt(handle, level, optname: Integer; p, len: Pointer): Integer;
begin
  Result := PalGetSockOpt(handle, level, optname, p, len);
end;
{$endif}

constructor socket.Create(family: Integer; &type: Integer; proto: Integer; const fileno: Variant);
var n, len, type_: Integer;
begin
  type_ := &type;
  FTimeoutMs := DefTimeout;
  FHandle := -1;
  if (pyvartag(fileno) <> 0) and (pystr_of(fileno) <> '-1') then
  begin
    FHandle := fileno;
    n := 0; len := 4;
    if type_ < 0 then
    begin
      n := SockOpt(FHandle, SOL_SOCKET, SO_TYPE, @type_, @len);
      if n < 0 then begin FHandle := -1; Fail('getsockopt', n); end;
    end;
    len := 4;
    if family < 0 then SockOpt(FHandle, SOL_SOCKET, 39 { SO_DOMAIN }, @family, @len);
    len := 4;
    if proto < 0 then SockOpt(FHandle, SOL_SOCKET, 38 { SO_PROTOCOL }, @proto, @len);
    Self.family := family;
    Self.&type := type_;
    Self.proto := proto;
    FType := type_ and 15;
    if FTimeoutMs >= 0 then settimeout(FTimeoutMs / 1000);
    Exit;
  end;
  if family < 0 then family := AF_INET;
  if type_ < 0 then type_ := SOCK_STREAM;
  if proto < 0 then proto := 0;
  FType := type_ and 15;
  Self.family := family;
  Self.&type := FType;
  Self.proto := proto;
{$ifdef PXX_PLATFORM_ESP}
  if family <> AF_INET then
    raise OSError.Create('socket: only AF_INET is supported');
  if (type_ <> SOCK_STREAM) and (type_ <> SOCK_DGRAM) then
    raise OSError.Create('socket: only SOCK_STREAM and SOCK_DGRAM are supported');
  if type_ = SOCK_DGRAM then
    FHandle := PalSocket(PAL_NET_AF_INET, PAL_NET_SOCK_DGRAM, 0)
  else
    FHandle := PalSocket(PAL_NET_AF_INET, PAL_NET_SOCK_STREAM, 0);
{$else}
  FHandle := PalRawSyscall(NR_socket, family, type_ or SOCK_CLOEXEC, proto, 0, 0, 0);
{$endif}
  if FHandle < 0 then begin n := FHandle; FHandle := -1; Fail('socket', n); end;
  if (type_ and SOCK_NONBLOCK) <> 0 then FTimeoutMs := 0
  else if FTimeoutMs >= 0 then settimeout(FTimeoutMs / 1000);
end;

destructor socket.Destroy;
begin
  if FHandle >= 0 then close;
  Release;
  inherited Destroy;
end;

procedure socket.Release;
begin
  if FHandle >= 0 then PalSocketClose(FHandle);
  FHandle := -1;
end;

procedure socket.bind(const address: Variant);
var addr: LongWord; port, rc: Integer;
{$ifndef PXX_PLATFORM_ESP}
    sa: TSockAddr; len: NativeInt;
{$endif}
begin
{$ifndef PXX_PLATFORM_ESP}
  if family <> AF_INET then
  begin
    PutAddr(family, address, sa, len);
    rc := PalRawSyscall(NR_bind, FHandle, NativeInt(@sa[0]), len, 0, 0, 0);
    if rc < 0 then Fail('bind', rc);
    Exit;
  end;
{$endif}
  SplitAddress(address, addr, port);
  rc := PalBindIpv4(FHandle, addr, port);
  if rc < 0 then Fail('bind', rc);
end;

procedure socket.listen(backlog: Integer);
var rc: Integer;
begin
  rc := PalListen(FHandle, backlog);
  if rc < 0 then Fail('listen', rc);
end;

{ Timeout mode only: block up to the timeout for `events`, else raise
  TimeoutError('timed out'), CPython's own words (socket.timeout is it). }
constructor socket.Adopt(handle, timeoutMs: Integer);
begin
  FHandle := handle;
  FTimeoutMs := timeoutMs;
  FType := SOCK_STREAM;
  family := AF_INET;
  &type := SOCK_STREAM;
end;

function socket.detach: Integer;
begin
  detach := FHandle;
  FHandle := -1;
end;

procedure socket.Wait(events: Integer);
var rc: Integer; till, left: Int64;
begin
  { blocking: the call itself waits, but in a program with signal handlers it
    would sleep through one }
  if (FTimeoutMs < 0) and (PalPendingDrain <> nil) then
  begin
    repeat
      PalDrainPending;
      rc := PalPoll(FHandle, events, 200);
    until (rc <> 0) and (rc <> -4);
    Exit;
  end;
  if FTimeoutMs <= 0 then Exit;
  till := PalMonotonicMillis + FTimeoutMs;
  left := FTimeoutMs;
  repeat
    rc := PalPoll(FHandle, events, left);
    if rc = -4 then
    begin
      PalDrainPending;
      left := till - PalMonotonicMillis;
      if left < 0 then left := 0;
    end;
  until rc <> -4;
  if rc < 0 then Fail('poll', rc);
  if rc = 0 then raise TimeoutError.Create('timed out');
end;

function socket.RawRecv(p: PByte; len: Integer): Int64;
begin
  RawRecv := PalRecv(FHandle, p, len);
end;

function socket.RawSend(p: PByte; len: Integer): Int64;
begin
  RawSend := PalSend(FHandle, p, len);
end;

function socket.accept: TPyList;
var h, port: Integer; addr: LongWord; conn: socket; l: TPyList;
{$ifndef PXX_PLATFORM_ESP}
    sa: TSockAddr; len: LongInt; v: Variant;
{$endif}
begin
  addr := 0; port := 0;
  Wait(PAL_POLL_IN);
{$ifndef PXX_PLATFORM_ESP}
  if family <> AF_INET then
  begin
    len := 128;
    h := PalRawSyscall(NR_accept4, FHandle, NativeInt(@sa[0]), NativeInt(@len), SOCK_CLOEXEC, 0, 0);
    if h < 0 then Fail('accept', h);
    v := h;
    conn := socket.Create(family, FType, proto, v);
    l := TPyList.Create;
    l.append(TObject(conn));
    PXXObjRelease(Pointer(conn));
    l.append(TakeAddr(sa, len));
    accept := pylist_mark_tuple(l);
    Exit;
  end;
{$endif}
  h := PalAcceptIpv4(FHandle, addr, port);
  if h < 0 then Fail('accept', h);
  conn := socket.Adopt(h, -1);
  if DefTimeout >= 0 then conn.settimeout(DefTimeout / 1000);
  l := TPyList.Create;
  l.append(TObject(conn));
  PXXObjRelease(Pointer(conn));   { the list holds it now }
  l.append(TObject(AddrPair(addr, port)));
  accept := pylist_mark_tuple(l);
end;

procedure socket.connect(const address: Variant);
var rc: Integer;
begin
  rc := connect_ex(address);
  if (rc = 11) and (FTimeoutMs > 0) then raise TimeoutError.Create('timed out');
  if rc <> 0 then Fail('connect', -rc);
end;

function socket.connect_ex(const address: Variant): Int64;
var addr: LongWord; port, rc: Integer;
{$ifndef PXX_PLATFORM_ESP}
    sa: TSockAddr; len: NativeInt;
{$endif}
begin
{$ifndef PXX_PLATFORM_ESP}
  if family <> AF_INET then
  begin
    PutAddr(family, address, sa, len);
    rc := PalRawSyscall(NR_connect, FHandle, NativeInt(@sa[0]), len, 0, 0, 0);
  end
  else
{$endif}
  begin
    SplitAddress(address, addr, port);
    rc := PalConnectIpv4(FHandle, addr, port);
  end;
  if (rc = PAL_NET_EINPROGRESS) and (FTimeoutMs > 0) then
  begin
    { the socket is non-blocking underneath: wait for the handshake, then
      ask it how it went }
    try
      Wait(PAL_POLL_OUT);
    except
      on e: TimeoutError do begin Result := 11; Exit; end;
    end;
    rc := PalGetSockError(FHandle);
    { a handshake answered by RST was REFUSED; lwIP's SO_ERROR says reset
      (the ESP backend's connect has the same note), Linux says refused }
    if rc = PAL_NET_ECONNRESET then rc := PAL_NET_ECONNREFUSED;
  end;
  Result := -rc;
end;

{ MSG_* as Linux numbers them -> the platform layer's }
function Msg(flags: Integer): Integer;
begin
  Result := 0;
  if flags <> 0 then
    if not PalMsgFromPosix(flags, Result) then Fail('flags', -95);
end;

function socket.recv(bufsize: Integer; flags: Integer): TPyBytes;
var r: TPyBytes; got: Int64; big: array[0..4095] of Byte;
begin
  if bufsize < 0 then raise ValueError.Create('negative buffersize in recv');
  if FHandle < 0 then Fail('recv', -9);
  got := 0;
  if bufsize > 0 then Wait(PAL_POLL_IN);
  if bufsize <= 4096 then r := TPyBytes.Create(bufsize)
  else if flags = 0 then
  begin
    { a short answer does not hold on to a buffer of the size asked for }
    got := RawRecv(@big[0], 4096);
    if got < 0 then Fail('recv', got);
    if got < 4096 then
    begin
      r := TPyBytes.Create(got);
      if got > 0 then Move(big[0], PByte(r.FData)^, got);
      recv := r;
      Exit;
    end;
    r := TPyBytes.Create(bufsize);
    Move(big[0], PByte(r.FData)^, got);
    { what else is there already }
    if PalPoll(FHandle, PAL_POLL_IN, 0) = 1 then
    begin
      bufsize := RawRecv(PByte(r.FData) + 4096, bufsize - 4096);
      if bufsize > 0 then got := got + bufsize;
    end;
    r.FLen := got;
    recv := r;
    Exit;
  end
  else r := TPyBytes.Create(bufsize);
  if bufsize > 0 then
    if flags = 0 then got := RawRecv(PByte(r.FData), bufsize)
    else got := PalRecv(FHandle, r.FData, bufsize, Msg(flags));
  if got < 0 then Fail('recv', got);
  r.FLen := got;
  recv := r;
end;

function RoomOf(buffer: TPyBytes; nbytes: Integer; const what: AnsiString): Integer;
begin
  if nbytes < 0 then raise ValueError.Create('negative buffersize in ' + what);
  if nbytes > buffer.FLen then raise ValueError.Create('buffer too small for requested bytes');
  if nbytes = 0 then nbytes := buffer.FLen;
  Result := nbytes;
end;

function socket.recv_into(buffer: TPyBytes; nbytes: Integer; flags: Integer): Integer;
var got: Int64;
begin
  nbytes := RoomOf(buffer, nbytes, 'recv_into');
  Result := 0;
  if nbytes = 0 then Exit;
  if FHandle < 0 then Fail('recv', -9);
  Wait(PAL_POLL_IN);
  if flags = 0 then got := RawRecv(PByte(buffer.FData), nbytes)
  else got := PalRecv(FHandle, buffer.FData, nbytes, Msg(flags));
  if got < 0 then Fail('recv_into', got);
  Result := got;
end;

function socket.send(data: TPyBytes; flags: Integer): Integer;
var sent: Int64;
begin
  if FHandle < 0 then Fail('send', -9);
  if data.FLen = 0 then begin send := 0; Exit; end;
  Wait(PAL_POLL_OUT);
  if flags = 0 then sent := RawSend(PByte(data.FData), data.FLen)
  else sent := PalSend(FHandle, data.FData, data.FLen, Msg(flags));
  if sent < 0 then Fail('send', sent);
  send := sent;
end;

procedure socket.sendall(data: TPyBytes; flags: Integer);
var done, sent: Int64;
begin
  if FHandle < 0 then Fail('send', -9);
  done := 0;
  while done < data.FLen do
  begin
    Wait(PAL_POLL_OUT);
    if flags = 0 then sent := RawSend(PByte(data.FData) + done, data.FLen - done)
    else sent := PalSend(FHandle, PByte(data.FData) + done, data.FLen - done, Msg(flags));
    if sent < 0 then Fail('sendall', sent);
    done := done + sent;
  end;
end;

function socket.sendto(data: TPyBytes; const address: Variant; const more: Variant): Integer;
var addr: LongWord; port, flags: Integer; sent: Int64; dest: Variant;
{$ifndef PXX_PLATFORM_ESP}
    sa: TSockAddr; len: NativeInt;
{$endif}
begin
  flags := 0;
  dest := address;
  if pyvartag(more) <> 0 then begin flags := address; dest := more; end;
{$ifndef PXX_PLATFORM_ESP}
  if family <> AF_INET then
  begin
    PutAddr(family, dest, sa, len);
    Wait(PAL_POLL_OUT);
    sent := PalRawSyscall(NR_sendto, FHandle, NativeInt(data.FData), data.FLen, flags, NativeInt(@sa[0]), len);
    if sent < 0 then Fail('sendto', sent);
    sendto := sent;
    Exit;
  end;
{$endif}
  SplitAddress(dest, addr, port);
  Wait(PAL_POLL_OUT);
  sent := PalSendToIpv4(FHandle, data.FData, data.FLen, addr, port, Msg(flags));
  if sent < 0 then Fail('sendto', sent);
  sendto := sent;
end;

{ one datagram into p, and whose it is }
function RecvFromAt(s: socket; h: Integer; p: Pointer; len: Integer; flags: Integer; var from: Variant): Int64;
var addr: LongWord; port: Integer; l: TPyList;
{$ifndef PXX_PLATFORM_ESP}
    sa: TSockAddr; sl: LongInt;
{$endif}
begin
{$ifndef PXX_PLATFORM_ESP}
  if s.family <> AF_INET then
  begin
    sl := 128;
    Result := PalRawSyscall(NR_recvfrom, h, NativeInt(p), len, flags, NativeInt(@sa[0]), NativeInt(@sl));
    if Result < 0 then Fail('recvfrom', Result);
    from := TakeAddr(sa, sl);
    Exit;
  end;
{$endif}
  addr := 0; port := 0;
  Result := PalRecvFromIpv4(h, p, len, addr, port, Msg(flags));
  if Result < 0 then Fail('recvfrom', Result);
  l := AddrPair(addr, port);
  from := TObject(l);
  PXXObjRelease(Pointer(l));
end;

function socket.recvfrom(bufsize: Integer; flags: Integer): TPyList;
var r: TPyBytes; l: TPyList; from: Variant;
begin
  if bufsize < 0 then raise ValueError.Create('negative buffersize in recvfrom');
  r := TPyBytes.Create(bufsize);
  Wait(PAL_POLL_IN);
  r.FLen := RecvFromAt(Self, FHandle, r.FData, bufsize, flags, from);
  l := TPyList.Create;
  l.append(TObject(r));
  PXXObjRelease(Pointer(r));   { the list holds it now }
  l.append(from);
  recvfrom := pylist_mark_tuple(l);
end;

function socket.recvfrom_into(buffer: TPyBytes; nbytes: Integer; flags: Integer): TPyList;
var l: TPyList; from: Variant; got: Int64;
begin
  nbytes := RoomOf(buffer, nbytes, 'recvfrom_into');
  Wait(PAL_POLL_IN);
  got := RecvFromAt(Self, FHandle, buffer.FData, nbytes, flags, from);
  l := TPyList.Create;
  l.append(got);
  l.append(from);
  recvfrom_into := pylist_mark_tuple(l);
end;

function socket.sendfile(const file_: Variant; offset: Int64; const count: Variant): Int64;
var left, n: Int64; args: TPyList; v: Variant;
begin
  Result := 0;
  left := -1;
  if pyvartag(count) <> 0 then
  begin
    left := count;
    if left <= 0 then raise ValueError.Create('count must be a positive integer (got ' + pystr_of(count) + ')');
  end;
  if offset > 0 then
  begin
    args := TPyList.Create;
    args.append(offset);
    PyMethCallHook(file_, 'seek', Pointer(args));
    PXXObjRelease(Pointer(args));
  end;
  while left <> 0 do
  begin
    n := 65536;
    if (left > 0) and (left < n) then n := left;
    args := TPyList.Create;
    args.append(n);
    v := PyMethCallHook(file_, 'read', Pointer(args));
    PXXObjRelease(Pointer(args));
    n := TPyBytes(pyvarobj(v)).FLen;
    if n = 0 then Break;
    sendall(TPyBytes(pyvarobj(v)));
    Result := Result + n;
    if left > 0 then left := left - n;
  end;
end;

function socket.dup: socket;
var v: Variant;
begin
  v := fromfd(FHandle, family, &type, proto);
  Result := socket(pyvarobj(v));
  PXXObjRetain(Pointer(Result));
  if FTimeoutMs >= 0 then Result.settimeout(FTimeoutMs / 1000);
end;

{ Recv into p until want bytes or EOF; the count actually read. }
function socket.RecvFull(p: PByte; want: Integer): Integer;
var done: Integer; got: Int64;
begin
  done := 0;
  while done < want do
  begin
    Wait(PAL_POLL_IN);
    got := RawRecv(p + done, want - done);
    if got < 0 then Fail('read', got);
    if got = 0 then Break;
    done := done + got;
  end;
  RecvFull := done;
end;

function socket.read(n: Integer): TPyBytes;
var r, buf: TPyBytes; chunk, got: Integer;
begin
  if n >= 0 then
  begin
    r := TPyBytes.Create(n);
    r.FLen := RecvFull(PByte(r.FData), n);
    read := r;
    Exit;
  end;
  { read(): to EOF, a chunk at a time, as stream_readall does }
  r := TPyBytes.Create(0);
  chunk := 256;
  buf := TPyBytes.Create(chunk);
  repeat
    got := RecvFull(PByte(buf.FData), chunk);
    buf.FLen := got;
    r.extend(buf);
    buf.FLen := chunk;
  until got < chunk;
  PXXObjRelease(Pointer(buf));
  read := r;
end;

function socket.readinto(buf: TPyBytes; nbytes: Integer): Integer;
begin
  if (nbytes < 0) or (nbytes > buf.FLen) then nbytes := buf.FLen;
  readinto := RecvFull(PByte(buf.FData), nbytes);
end;

function socket.readline(size: Integer): TPyBytes;
var r: TPyBytes; c: Byte;
begin
  r := TPyBytes.Create(0);
  while (size < 0) or (r.FLen < size) do
  begin
    if RecvFull(@c, 1) = 0 then Break;
    r.append(c);
    if c = 10 then Break;
  end;
  readline := r;
end;

function socket.write(const data: Variant; a2: Integer; a3: Integer): Integer;
var off, len, total, done: Integer; sent: Int64; o: TObject; p: PByte; text: AnsiString;
begin
  { a bytes-like object, or a str, whose UTF-8 bytes MicroPython writes }
  o := nil;
  if pyvar_is_objtag(data) then o := TObject(pyvarobj(data));
  if (o <> nil) and (o is TPyBytes) then
  begin
    p := PByte(TPyBytes(o).FData);
    total := TPyBytes(o).FLen;
  end
  else
  begin
    text := pystr_of(data);
    p := PByte(PAnsiChar(text));
    total := Length(text);
  end;
  off := 0; len := total;
  if a3 >= 0 then begin off := a2; len := a3; end
  else if a2 >= 0 then len := a2;
  if off > total then off := total;
  if len > total - off then len := total - off;
  done := 0;
  while done < len do
  begin
    Wait(PAL_POLL_OUT);
    sent := RawSend(p + off + done, len - done);
    if sent < 0 then Fail('write', sent);
    done := done + sent;
  end;
  write := done;
end;

procedure socket.setsockopt(level, optname: Integer; const value: Variant);
var rc, n: Integer; o: TObject;
begin
  o := nil;
  if pyvartag(value) = 7 then o := TObject(pyvarobj(value));
  if (o <> nil) and (o is TPyBytes) then
{$ifndef PXX_PLATFORM_ESP}
    rc := PalRawSyscall(NR_setsockopt, FHandle, level, optname, NativeInt(TPyBytes(o).FData), TPyBytes(o).FLen, 0)
{$else}
    rc := PalSetSockOpt(FHandle, level, optname, TPyBytes(o).FData, TPyBytes(o).FLen)
{$endif}
  else
  begin
    n := value;
{$ifndef PXX_PLATFORM_ESP}
    rc := PalRawSyscall(NR_setsockopt, FHandle, level, optname, NativeInt(@n), 4, 0);
{$else}
    if (level = SOL_SOCKET) and (optname = SO_REUSEADDR) then
      rc := PalSetSocketReuseAddr(FHandle, n)
    else
      rc := PalSetSockOpt(FHandle, level, optname, @n, 4);
{$endif}
  end;
  if rc < 0 then Fail('setsockopt', rc);
end;

function socket.getsockopt(level, optname: Integer; buflen: Integer): Variant;
var rc, n, len: Integer; b: TPyBytes;
begin
  if buflen = 0 then
  begin
    n := 0; len := 4;
    rc := SockOpt(FHandle, level, optname, @n, @len);
    if rc < 0 then Fail('getsockopt', rc);
    Result := n;
    Exit;
  end;
  b := TPyBytes.Create(buflen);
  len := buflen;
  rc := SockOpt(FHandle, level, optname, b.FData, @len);
  if rc < 0 then Fail('getsockopt', rc);
  b.FLen := len;
  Result := TObject(b);
  PXXObjRelease(Pointer(b));
end;

function socket.getblocking: Boolean;
begin
  Result := FTimeoutMs <> 0;
end;

procedure socket.setblocking(flag: Boolean);
begin
  if flag then settimeout(pynone) else settimeout(0);
end;

procedure socket.settimeout(const value: Variant);
var f: Double; rc, ms: Integer;
begin
  if pystr_of(value) = 'None' then ms := -1
  else
  begin
    f := value;
    if f < 0 then raise ValueError.Create('Timeout value out of range');
    ms := Round(f * 1000);
    if (ms = 0) and (f > 0) then ms := 1;   { a positive timeout never means non-blocking }
  end;
  { None is a blocking socket; 0 and a timeout are non-blocking underneath }
  if ms < 0 then rc := PalSetSocketNonBlocking(FHandle, 0)
  else rc := PalSetSocketNonBlocking(FHandle, 1);
  if rc < 0 then Fail('settimeout', rc);
  FTimeoutMs := ms;
end;

function socket.gettimeout: Variant;
begin
  if FTimeoutMs < 0 then gettimeout := pynone
  else gettimeout := FTimeoutMs / 1000.0;
end;

function socket.getsockname: Variant;
{$ifndef PXX_PLATFORM_ESP}
begin
  Result := AskName(NR_getsockname, FHandle, 'getsockname');
end;
{$else}
var addr: LongWord; port, rc: Integer;
begin
  addr := 0; port := 0;
  rc := PalGetSockNameIpv4(FHandle, addr, port);
  if rc < 0 then Fail('getsockname', rc);
  Result := TObject(AddrPair(addr, port));
end;
{$endif}

function socket.getpeername: Variant;
{$ifndef PXX_PLATFORM_ESP}
begin
  Result := AskName(NR_getpeername, FHandle, 'getpeername');
end;
{$else}
var addr: LongWord; port, rc: Integer;
begin
  addr := 0; port := 0;
  rc := PalGetPeerNameIpv4(FHandle, addr, port);
  if rc < 0 then Fail('getpeername', rc);
  Result := TObject(AddrPair(addr, port));
end;
{$endif}

procedure socket.shutdown(how: Integer);
var rc: Integer;
begin
  rc := PalShutdown(FHandle, how);
  if rc < 0 then Fail('shutdown', rc);
end;

procedure socket.close;
begin
  FClosed := True;
  if FFiles <= 0 then Release;
end;

function socket.fileno: Integer;
begin
  fileno := FHandle;
end;

function socket.__enter__: socket;
begin
  __enter__ := Self;
end;

procedure socket.__exit__(const a, b, c: Variant);
begin
  close;
end;

function socket.__repr__: AnsiString;
var t: AnsiString;
begin
  t := '<socket.socket ';
  if FHandle < 0 then t := t + '[closed] ';
  t := t + 'fd=' + IntToStr(FHandle) + ', family=' + IntToStr(family) + ', type=' + IntToStr(&type) +
       ', proto=' + IntToStr(proto);
  if FHandle >= 0 then
  begin
    try
      t := t + ', laddr=' + pyrepr_of(getsockname);
    except
    end;
    try
      t := t + ', raddr=' + pyrepr_of(getpeername);
    except
    end;
  end;
  Result := t + '>';
end;

{ ---- makefile }

function socket.makefile(const mode: AnsiString; const buffering, encoding, errors,
  newline: Variant): SocketIO;
var me: Variant; i, size: Integer; f: SocketIO; v: Variant;
begin
  for i := 1 to Length(mode) do
    if not (mode[i] in ['r', 'w', 'b']) then
      raise ValueError.Create('invalid mode ' + pyrepr_of(mode) + ' (only r, w, b allowed)');
  me := TObject(Self);
  f := SocketIO.Create(me, mode);
  size := -1;
  if pyvartag(buffering) <> 0 then size := buffering;
  if size = 0 then
  begin
    if f.FText then raise ValueError.Create('unbuffered streams must be binary');
    PXXObjRelease(Pointer(f.FOut));
    f.FOut := nil;
  end;
  if pyvartag(encoding) <> 0 then f.FEnc := pystr_of(encoding);
  if pyvartag(errors) <> 0 then f.FErr := pystr_of(errors);
  f.FKeep := pyvartag(newline) <> 0;
  if f.FText then begin f.encoding := f.FEnc; f.errors := f.FErr; end;
  Result := f;
end;

constructor SocketIO.Create(const owner: Variant; const amode: AnsiString);
var s: socket;
begin
  FSock := owner;
  s := Sock;
  Inc(s.FFiles);
  closed := False;
  name := s.FHandle;
  FText := Pos('b', amode) = 0;
  FWrite := Pos('w', amode) > 0;
  FRead := (Pos('r', amode) > 0) or not FWrite;
  FOut := nil;
  if FWrite then FOut := TPyBytes.Create(0);
  FEnc := 'utf-8';
  FErr := 'strict';
  mode := amode;
  if FRead then SetLength(FBuf, 8192);
end;

destructor SocketIO.Destroy;
begin
  try
    close;
  except
  end;
  if FOut <> nil then PXXObjRelease(Pointer(FOut));
  FOut := nil;
  inherited Destroy;
end;

function SocketIO.Sock: socket;
begin
  Result := socket(pyvarobj(FSock));
end;

procedure SocketIO.Check(reading: Boolean);
begin
  if closed then raise ValueError.Create('I/O operation on closed file.');
  if reading then
  begin
    if not FRead then raise OSError.Create('not readable');
    if FLate then raise OSError.Create('cannot read from timed out object');
    if (FOut <> nil) and (FOut.FLen > 0) then flush;
  end
  else if not FWrite then raise OSError.Create('not writable');
end;

{ some more; False at the end }
function SocketIO.Fill: Boolean;
var got: Int64;
begin
  try
    Sock.Wait(PAL_POLL_IN);
  except
    on e: TimeoutError do begin FLate := True; raise; end;
  end;
  got := Sock.RawRecv(@FBuf[0], Length(FBuf));
  if got < 0 then Fail('recv', got);
  FPos := 0;
  FEnd := got;
  Result := got > 0;
end;

procedure pybytes_put(r: TPyBytes; p: PByte; n: Integer);
var t: TPyBytes;
begin
  if n <= 0 then Exit;
  t := TPyBytes.Create(n);
  Move(p^, PByte(t.FData)^, n);
  r.extend(t);
  PXXObjRelease(Pointer(t));
end;

function SocketIO.TakeLine(limit: Integer): TPyBytes;
var r: TPyBytes; i, n, was: Integer;
begin
  r := TPyBytes.Create(0);
  while (limit < 0) or (r.FLen < limit) do
  begin
    if FPos >= FEnd then
      if not Fill then Break;
    n := FEnd - FPos;
    if (limit >= 0) and (n > limit - r.FLen) then n := limit - r.FLen;
    i := 0;
    while (i < n) and (FBuf[FPos + i] <> 10) do Inc(i);
    if i < n then n := i + 1;
    was := r.FLen;
    pybytes_put(r, @FBuf[FPos], n);
    FPos := FPos + n;
    if i < n then Break;
  end;
  Result := r;
end;

function SocketIO.TakeSome(n: Integer): TPyBytes;
var r: TPyBytes; k: Integer;
begin
  r := TPyBytes.Create(0);
  while (n < 0) or (r.FLen < n) do
  begin
    if FPos >= FEnd then
      if not Fill then Break;
    k := FEnd - FPos;
    if (n >= 0) and (k > n - r.FLen) then k := n - r.FLen;
    pybytes_put(r, @FBuf[FPos], k);
    FPos := FPos + k;
  end;
  Result := r;
end;

{ what read bytes are to the program; b is given up }
function SocketIO.Shown(b: TPyBytes): Variant;
var t, u: AnsiString; i, n: Integer;
begin
  if not FText then
  begin
    Result := TObject(b);
    PXXObjRelease(Pointer(b));
    Exit;
  end;
  try
    t := b.decode(FEnc, FErr);
  finally
    PXXObjRelease(Pointer(b));
  end;
  if (not FKeep) and (Pos(#13, t) > 0) then
  begin
    SetLength(u, Length(t));
    n := 0;
    for i := 1 to Length(t) do
      if t[i] <> #13 then begin Inc(n); u[n] := t[i]; end
      else if (i = Length(t)) or (t[i + 1] <> #10) then begin Inc(n); u[n] := #10; end;
    SetLength(u, n);
    t := u;
  end;
  Result := t;
end;

function SocketIO.read(const size: Variant): Variant;
var n, k: Integer; r, more: TPyBytes; c: Byte;
begin
  Check(True);
  n := -1;
  if pyvartag(size) <> 0 then n := size;
  if not FText or (n < 0) then
  begin
    if (n > 0) and (FOut = nil) and FWrite then Result := read1(n)
    else Result := Shown(TakeSome(n));
    Exit;
  end;
  { characters }
  r := TPyBytes.Create(0);
  for k := 1 to n do
  begin
    more := TakeSome(1);
    if more.FLen = 0 then begin PXXObjRelease(Pointer(more)); Break; end;
    r.extend(more);
    c := PByte(more.FData)^;
    PXXObjRelease(Pointer(more));
    if (c >= $C0) and ((FEnc = 'utf-8') or (FEnc = 'utf8') or (FEnc = 'UTF-8')) then
    begin
      if c >= $F0 then more := TakeSome(3)
      else if c >= $E0 then more := TakeSome(2)
      else more := TakeSome(1);
      r.extend(more);
      PXXObjRelease(Pointer(more));
    end;
  end;
  Result := Shown(r);
end;

function SocketIO.read1(size: Integer): Variant;
var n: Integer;
begin
  Check(True);
  if (size <> 0) and (FPos >= FEnd) then Fill;
  n := FEnd - FPos;
  if (size >= 0) and (n > size) then n := size;
  if n = 0 then Result := Shown(TPyBytes.Create(0)) else Result := Shown(TakeSome(n));
end;

function SocketIO.peek(size: Integer): TPyBytes;
begin
  Check(True);
  if FPos >= FEnd then Fill;
  Result := TPyBytes.Create(0);
  if FEnd > FPos then pybytes_put(Result, @FBuf[FPos], FEnd - FPos);
end;

function SocketIO.readline(size: Integer): Variant;
begin
  Check(True);
  Result := Shown(TakeLine(size));
end;

function SocketIO.readlines(hint: Integer): TPyList;
var v: Variant; n: Integer; b: TPyBytes;
begin
  Check(True);
  Result := TPyList.Create;
  n := 0;
  repeat
    b := TakeLine(-1);
    if b.FLen = 0 then begin PXXObjRelease(Pointer(b)); Break; end;
    n := n + b.FLen;
    v := Shown(b);
    Result.append(v);
  until (hint > 0) and (n >= hint);
end;

function SocketIO.readinto(buf: TPyBytes): Integer;
var n: Integer;
begin
  Check(True);
  Result := 0;
  while Result < buf.FLen do
  begin
    if FPos >= FEnd then
      if not Fill then Exit;
    n := FEnd - FPos;
    if n > buf.FLen - Result then n := buf.FLen - Result;
    Move(FBuf[FPos], (PByte(buf.FData) + Result)^, n);
    FPos := FPos + n;
    Result := Result + n;
    if (FOut = nil) and FWrite then Exit;
  end;
end;

function SocketIO.write(const data: Variant): Integer;
var b: TPyBytes; t: AnsiString; o: TObject;
begin
  Check(False);
  if FText then
  begin
    if not (pyvartag(data) in [5, 6]) then
      raise TypeError.Create('write() argument must be str, not ' + pytype_name_v(data));
    t := data;
    b := pystr_encode_enc_err(t, FEnc, FErr);
    try
      pybytes_put(FOut, PByte(b.FData), b.FLen);
    finally
      PXXObjRelease(Pointer(b));
    end;
    Result := pylen_v(data);
  end
  else
  begin
    o := nil;
    if pyvartag(data) = 7 then o := TObject(pyvarobj(data));
    if (o = nil) or not (o is TPyBytes) then
      raise TypeError.Create('a bytes-like object is required, not ''' + pytype_name_v(data) + '''');
    b := TPyBytes(o);
    Result := b.FLen;
    if FOut = nil then
    begin
      Result := Sock.send(b);
      Exit;
    end;
    if b.FLen >= 8192 then
    begin
      flush;
      Sock.sendall(b);
      Exit;
    end;
    pybytes_put(FOut, PByte(b.FData), b.FLen);
  end;
  if FOut.FLen >= 8192 then flush;
end;

procedure SocketIO.writelines(const lines: Variant);
var l: TPyList; i: Integer;
begin
  l := pystar_as_list(lines);
  for i := 0 to l.count - 1 do write(l.at(i));
end;

procedure SocketIO.flush;
var b: TPyBytes;
begin
  if closed then raise ValueError.Create('I/O operation on closed file.');
  if FOut = nil then Exit;
  if FOut.FLen = 0 then Exit;
  b := FOut;
  FOut := TPyBytes.Create(0);
  try
    Sock.sendall(b);
  finally
    PXXObjRelease(Pointer(b));
  end;
end;

procedure SocketIO.close;
var s: socket;
begin
  if closed or (pyvartag(FSock) <> 7) then Exit;
  try
    flush;
  finally
    closed := True;
    s := Sock;
    Dec(s.FFiles);
    if s.FClosed and (s.FFiles <= 0) then s.close;
    FSock := pynone;
  end;
end;

function SocketIO.readable: Boolean;
begin
  Result := FRead;
end;

function SocketIO.writable: Boolean;
begin
  Result := FWrite;
end;

function SocketIO.seekable: Boolean;
begin
  Result := False;
end;

function SocketIO.isatty: Boolean;
begin
  Result := False;
end;

function SocketIO.fileno: Integer;
begin
  if closed then raise ValueError.Create('I/O operation on closed file.');
  Result := Sock.FHandle;
end;

function SocketIO.__iter__: SocketIO;
begin
  Check(True);
  __iter__ := Self;
end;

function SocketIO.__next__: Variant;
var b: TPyBytes;
begin
  Check(True);
  b := TakeLine(-1);
  if b.FLen = 0 then
  begin
    PXXObjRelease(Pointer(b));
    raise StopIteration.Create('');
  end;
  Result := Shown(b);
end;

function SocketIO.__enter__: SocketIO;
begin
  if closed then raise ValueError.Create('I/O operation on closed file.');
  __enter__ := Self;
end;

procedure SocketIO.__exit__(const a, b, c: Variant);
begin
  close;
end;

{ ---- names, numbers and pairs }

function gethostbyname(const hostname: AnsiString): AnsiString;
begin
  Result := IpText(ResolveAddr(hostname));
end;

function gethostbyname_ex(const hostname: AnsiString): TPyList;
var l, ips: TPyList;
begin
  l := TPyList.Create;
  l.append(hostname);
  l.append(TObject(TPyList.Create));
  ips := TPyList.Create;
  ips.append(gethostbyname(hostname));
  l.append(TObject(ips));
  Result := pylist_mark_tuple(l);
end;

function getfqdn(const name: AnsiString): AnsiString;
begin
  Result := name;
  if (name = '') or (name = '0.0.0.0') or (name = '::') then Result := gethostname;
end;

function inet_aton(const ip_string: AnsiString): TPyBytes;
var q: LongWord; i: Integer;
begin
  if ip_string = '' then raise OSError.Create('illegal IP address string passed to inet_aton');
  try
    q := HostAddr(ip_string);
  except
    raise OSError.Create('illegal IP address string passed to inet_aton');
  end;
  Result := TPyBytes.Create(4);
  for i := 0 to 3 do (PByte(Result.FData) + i)^ := (q shr (24 - 8 * i)) and 255;
end;

function inet_ntoa(packed_ip: TPyBytes): AnsiString;
var p: PByte;
begin
  if packed_ip.FLen <> 4 then raise OSError.Create('packed IP wrong length for inet_ntoa');
  p := PByte(packed_ip.FData);
  Result := IntToStr(p^) + '.' + IntToStr((p + 1)^) + '.' + IntToStr((p + 2)^) + '.' + IntToStr((p + 3)^);
end;

function inet_pton(address_family: Integer; const ip_string: AnsiString): TPyBytes;
var a: TIn6; dots, i: Integer;
begin
  if address_family = AF_INET then
  begin
    dots := 0;
    for i := 1 to Length(ip_string) do if ip_string[i] = '.' then Inc(dots);
    if (dots <> 3) or not (ip_string[1] in ['0'..'9']) then
      raise OSError.Create('illegal IP address string passed to inet_pton');
    try
      Result := inet_aton(ip_string);
    except
      raise OSError.Create('illegal IP address string passed to inet_pton');
    end;
  end
  else if address_family = AF_INET6 then
  begin
    if not ParseV6(ip_string, a) then
      raise OSError.Create('illegal IP address string passed to inet_pton');
    Result := TPyBytes.Create(16);
    Move(a[0], PByte(Result.FData)^, 16);
  end
  else
    Fail('inet_pton', -97);
end;

function inet_ntop(address_family: Integer; packed_ip: TPyBytes): AnsiString;
var a: TIn6;
begin
  if address_family = AF_INET then
  begin
    if packed_ip.FLen <> 4 then raise ValueError.Create('invalid length of packed IP address string');
    Result := inet_ntoa(packed_ip);
  end
  else if address_family = AF_INET6 then
  begin
    if packed_ip.FLen <> 16 then raise ValueError.Create('invalid length of packed IP address string');
    Move(PByte(packed_ip.FData)^, a[0], 16);
    Result := TextV6(a);
  end
  else
    raise ValueError.Create('unknown address family ' + IntToStr(address_family));
end;

function Swapped(x: Int64; n: Integer; const who: AnsiString): Int64;
var i: Integer;
begin
  if x < 0 then raise ValueError.Create('Cannot convert negative int');
  if (n = 2) and (x > $FFFF) then raise OverflowError.Create('Python int too large for C uint16_t');
  if (n = 4) and (x > $FFFFFFFF) then raise OverflowError.Create('int larger than 32 bits');
  Result := 0;
  for i := 1 to n do
  begin
    Result := Result * 256 + (x and 255);
    x := x shr 8;
  end;
end;

function htons(x: Int64): Int64;
begin
  Result := Swapped(x, 2, 'htons');
end;

function ntohs(x: Int64): Int64;
begin
  Result := Swapped(x, 2, 'ntohs');
end;

function htonl(x: Int64): Int64;
begin
  Result := Swapped(x, 4, 'htonl');
end;

function ntohl(x: Int64): Int64;
begin
  Result := Swapped(x, 4, 'ntohl');
end;

procedure setdefaulttimeout(const timeout: Variant);
var f: Double;
begin
  if pyvartag(timeout) = 0 then begin DefTimeout := -1; Exit; end;
  f := timeout;
  if f < 0 then raise ValueError.Create('Timeout value out of range');
  DefTimeout := Round(f * 1000);
end;

function getdefaulttimeout: Variant;
begin
  Result := pynone;
  if DefTimeout >= 0 then Result := DefTimeout / 1000.0;
end;

function has_dualstack_ipv6: Boolean;
begin
  Result := False;
end;

procedure close(fd: Integer);
var rc: Integer;
begin
  rc := PalSocketClose(fd);
  if rc < 0 then Fail('close', rc);
end;

function fromfd(fd: Int64; family, &type: Integer; proto: Integer): socket;
{$ifndef PXX_PLATFORM_ESP}
var h: Int64; v: Variant;
begin
  h := PalRawSyscall(NR_fcntl, fd, 1030 { F_DUPFD_CLOEXEC }, 0, 0, 0, 0);
  if h < 0 then Fail('dup', h);
  v := h;
  Result := socket.Create(family, &type, proto, v);
end;
{$else}
begin
  Fail('dup', -95);
end;
{$endif}

function socketpair(family: Integer; &type: Integer; proto: Integer): TPyList;
{$ifndef PXX_PLATFORM_ESP}
var h: array[0..1] of LongInt; rc: Int64; l: TPyList; i: Integer; s: socket; v: Variant;
begin
  rc := PalRawSyscall(NR_socketpair, family, &type or SOCK_CLOEXEC, proto, NativeInt(@h[0]), 0, 0);
  if rc < 0 then Fail('socketpair', rc);
  l := TPyList.Create;
  for i := 0 to 1 do
  begin
    v := h[i];
    s := socket.Create(family, &type, proto, v);
    l.append(TObject(s));
    PXXObjRelease(Pointer(s));
  end;
  Result := pylist_mark_tuple(l);
end;
{$else}
begin
  Fail('socketpair', -95);
end;
{$endif}

function getaddrinfo(const host: AnsiString; port: Integer; family: Integer;
  &type: Integer; proto: Integer; flags: Integer): TPyList;
var e, l: TPyList; v: Variant; type_: Integer;
begin
  type_ := &type;
  if (family <> 0) and (family <> AF_INET) then
    raise gaierror.Create('[Errno -9] Address family for hostname not supported');
  if type_ = 0 then type_ := SOCK_STREAM;
  if proto = 0 then
    if type_ = SOCK_DGRAM then proto := IPPROTO_UDP else proto := IPPROTO_TCP;
  e := TPyList.Create;
  v := AF_INET; e.append(v);
  v := type_; e.append(v);
  v := proto; e.append(v);
  v := ''; e.append(v);
  e.append(TObject(AddrPair(ResolveAddr(host), port)));
  l := TPyList.Create;
  l.append(TObject(pylist_mark_tuple(e)));
  getaddrinfo := l;
end;

function create_connection(const address: TPyList; timeout: Variant;
  source_address: Variant): socket;
var s: socket;
begin
  s := socket.Create(AF_INET, SOCK_STREAM, 0);
  try
    if pyvartag(timeout) <> 0 then s.settimeout(timeout);
    if pyvartag(source_address) = 7 then s.bind(TPyList(pyvarobj(source_address)));
    s.connect(address);
  except
    s.close;
    raise;
  end;
  create_connection := s;
end;

function create_server(const address: TPyList; family: Integer; backlog: Integer;
  reuse_port, dualstack_ipv6: Boolean): socket;
var s: socket;
begin
  if dualstack_ipv6 and (family <> AF_INET6) then
    raise ValueError.Create('dualstack_ipv6 requires AF_INET6 family');
  s := socket.Create(family, SOCK_STREAM, 0);
  try
    s.setsockopt(SOL_SOCKET, SO_REUSEADDR, 1);
    if reuse_port then s.setsockopt(SOL_SOCKET, SO_REUSEPORT, 1);
    { without the first, a socket of ::  answers IPv4, too, as the system is set }
    if family = AF_INET6 then
      if dualstack_ipv6 then s.setsockopt(IPPROTO_IPV6, IPV6_V6ONLY, 0)
      else s.setsockopt(IPPROTO_IPV6, IPV6_V6ONLY, 1);
    s.bind(address);
    s.listen(backlog);
  except
    s.close;
    raise;
  end;
  create_server := s;
end;

end.
