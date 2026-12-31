{ SPDX-License-Identifier: 0BSD }
unit mimic__pxxtls;
{$MODE PXX}
{ The sockets of lib/rtl/platform/posix/mimic_ssl.py: socket.socket with its
  bytes encrypted by the TLS 1.3 client of this library (tls13_native), or by
  the backend that the program registered. An ESP32 has its own ssl module.

  The client checks the server's certificates always. There is no switch for
  that here, and mimic_ssl.py refuses a context that asks for one. }

interface

uses sysutils, tls, tls13_native, truststore, mimic_socket, pylib;

type
  SSLSocket = class(socket)
  protected
    FTls: TTlsConn;
    FHave: AnsiString;     { decrypted and not read yet }
    FAt: Integer;
    procedure Bound;
    procedure Wait(events: Integer); override;
    function RawRecv(p: PByte; len: Integer): Int64; override;
    function RawSend(p: PByte; len: Integer): Int64; override;
  public
    context: Variant;
    server_hostname: Variant;
    server_side: Boolean;
    session: Variant;
    session_reused: Boolean;
    procedure close; override;
    procedure do_handshake;
    function pending: Integer;
    function version: Variant;
    function cipher: Variant;
    function compression: Variant;
    function selected_alpn_protocol: Variant;
    function selected_npn_protocol: Variant;
    function unwrap: Variant;
    destructor Destroy; override;
  end;

  { one connection of ssl.SSLObject: the caller carries the bytes }
  TlsState = class
  private
    FConn: TTlsConn;
    FChoice: TTrustChoice;
    FWhy: AnsiString;
    FGot: AnsiString;        { what `read` got }
    function Said(r: TTlsResult): Integer;
  public
    constructor Create(const host, cafiles: AnsiString; system: Boolean);
    destructor Destroy; override;
    procedure feed(b: TPyBytes);
    procedure eof;
    { each answers 0 = done, 1 = more of the peer's bytes, 2 = the peer has said
      that it is done, 3 = the peer's bytes ended without that }
    function handshake: Integer;
    function read(len: Integer): Integer;
    function got: TPyBytes;
    function write(b: TPyBytes): Integer;
    function shutdown: Integer;
    function take: TPyBytes;
    function cert: TPyBytes;
  end;

{ cafiles: the files to trust, '' between them; also the system's when system }
{ raises SSLError(1, its argument): set by mimic_ssl.py, which has the classes }
procedure tls_on_error(const fn: Variant);
function tls_wrap(sock: socket; const host, cafiles: AnsiString; system: Boolean): SSLSocket;

implementation

uses platform, pyeval;

var OnError: Variant;

function BytesOf(const s: AnsiString): TPyBytes;
var r: TPyBytes;
begin
  r := TPyBytes.Create(Length(s));
  if s <> '' then Move(s[1], PByte(r.FData)^, Length(s));
  BytesOf := r;
end;

procedure tls_on_error(const fn: Variant);
begin
  OnError := fn;
end;

procedure Bad(const why: AnsiString);
var v, answer: Variant;
begin
  v := why;
  answer := pyvar_callv1(OnError, v);
  raise OSError.Create(why);
end;

procedure Failed(const what: AnsiString);
begin
  if TlsTimedOut then raise TimeoutError.Create('The ' + what + ' operation timed out');
  Bad(Tls13NativeLastError);
end;

procedure SSLSocket.Bound;
begin
  TlsTimedOut := False;
  if FTimeoutMs > 0 then TlsTimeoutMs := FTimeoutMs else TlsTimeoutMs := 0;
end;

procedure SSLSocket.Wait(events: Integer);
begin
  { RawRecv and RawSend wait: a poll here would not see what is decrypted }
end;

function SSLSocket.RawRecv(p: PByte; len: Integer): Int64;
var n: Integer; r: TTlsResult; buf: array[0..16639] of Byte;
begin
  if FTls = nil then begin RawRecv := -9; Exit; end;
  if len <= 0 then begin RawRecv := 0; Exit; end;
  if FAt >= Length(FHave) then
  begin
    { a whole record at a time, so that the backend never holds a rest that a
      poll of the socket does not show }
    inherited Wait(PAL_POLL_IN);
    n := 0;
    Bound;
    r := TlsRead(FTls, @buf[0], 16640, n);
    TlsTimeoutMs := 0;
    if r = tlsClosed then begin RawRecv := 0; Exit; end;
    if r <> tlsOk then Failed('read');
    SetLength(FHave, n);
    if n > 0 then Move(buf[0], FHave[1], n);
    FAt := 0;
  end;
  n := Length(FHave) - FAt;
  if n > len then n := len;
  if n > 0 then Move(FHave[FAt + 1], p^, n);
  FAt := FAt + n;
  if FAt >= Length(FHave) then begin FHave := ''; FAt := 0; end;
  RawRecv := n;
end;

function SSLSocket.RawSend(p: PByte; len: Integer): Int64;
var n: Integer; r: TTlsResult;
begin
  if FTls = nil then begin RawSend := -9; Exit; end;
  if len <= 0 then begin RawSend := 0; Exit; end;
  if len > 16384 then len := 16384;        { what one record holds }
  inherited Wait(PAL_POLL_OUT);
  n := 0;
  Bound;
  r := TlsWrite(FTls, p, len, n);
  TlsTimeoutMs := 0;
  if r = tlsClosed then begin RawSend := -32; Exit; end;
  if r <> tlsOk then Failed('write');
  RawSend := n;
end;

procedure SSLSocket.close;
begin
  { a file made by makefile goes on reading: the last one closes }
  if (FTls <> nil) and (FFiles <= 0) then
  begin
    TlsClose(FTls);
    FTls := nil;
  end;
  inherited close;
end;

destructor SSLSocket.Destroy;
begin
  if FHandle < 0 then Tls13NativeForget(FTls)
  else TlsClose(FTls);
  FTls := nil;
  inherited Destroy;
end;

procedure SSLSocket.do_handshake;
begin
end;

function SSLSocket.pending: Integer;
begin
  pending := Length(FHave) - FAt;
end;

function SSLSocket.version: Variant;
begin
  if FTls = nil then version := pynone else version := 'TLSv1.3';
end;

function SSLSocket.cipher: Variant;
begin
  cipher := pynone;
end;

function SSLSocket.compression: Variant;
begin
  compression := pynone;
end;

function SSLSocket.selected_alpn_protocol: Variant;
begin
  selected_alpn_protocol := pynone;
end;

function SSLSocket.selected_npn_protocol: Variant;
begin
  selected_npn_protocol := pynone;
end;

function SSLSocket.unwrap: Variant;
var s: socket; me: TObject;
begin
  if FTls = nil then raise ValueError.Create('No SSL wrapper around ' + pystr_of(TObject(Self)));
  Bound;
  Tls13NativeShutdown(FTls);
  TlsTimeoutMs := 0;
  Tls13NativeForget(FTls);
  FTls := nil;
  s := socket.Adopt(detach, FTimeoutMs);
  s.family := family;
  me := s;
  unwrap := me;
end;

constructor TlsState.Create(const host, cafiles: AnsiString; system: Boolean);
begin
  FChoice.Files := cafiles;
  FChoice.System := system;
  FConn := Tls13MemNew(host);
end;

destructor TlsState.Destroy;
begin
  Tls13NativeForget(FConn);
  FConn := nil;
  inherited Destroy;
end;

function TlsState.Said(r: TTlsResult): Integer;
begin
  Said := 0;
  if r = tlsWantRead then Said := 1
  else if r = tlsClosed then
  begin
    if Tls13Truncated(FConn) then Said := 3 else Said := 2;
  end
  else if r <> tlsOk then Bad(FWhy);
end;

procedure TlsState.feed(b: TPyBytes);
begin
  if b.FLen > 0 then Tls13MemFeed(FConn, b.FData, b.FLen);
end;

procedure TlsState.eof;
begin
  Tls13MemEof(FConn);
end;

function TlsState.handshake: Integer;
var r: TTlsResult;
begin
  TrustChoice := @FChoice;
  Tls13ErrorTo := @FWhy;
  try
    r := Tls13MemHandshake(FConn);
  finally
    TrustChoice := nil;
    Tls13ErrorTo := nil;
  end;
  handshake := Said(r);
end;

function TlsState.read(len: Integer): Integer;
var r: TTlsResult; n: Integer; buf: array[0..16639] of Byte;
begin
  if len > 16640 then len := 16640;         { no record holds more }
  n := 0;
  Tls13ErrorTo := @FWhy;
  if len > 0 then r := Tls13MemRead(FConn, @buf[0], len, n) else r := tlsOk;
  Tls13ErrorTo := nil;
  SetLength(FGot, n);
  if n > 0 then Move(buf[0], FGot[1], n);
  read := Said(r);
end;

function TlsState.got: TPyBytes;
begin
  got := BytesOf(FGot);
  FGot := '';
end;

function TlsState.write(b: TPyBytes): Integer;
var r: TTlsResult; at, n: Integer;
begin
  r := tlsOk;
  at := 0;
  Tls13ErrorTo := @FWhy;
  while (at < b.FLen) and (r = tlsOk) do
  begin
    n := b.FLen - at;
    if n > 16384 then n := 16384;           { what one record holds }
    r := Tls13MemWrite(FConn, PByte(b.FData) + at, n);
    at := at + n;
  end;
  Tls13ErrorTo := nil;
  write := Said(r);
end;

function TlsState.shutdown: Integer;
var r: TTlsResult;
begin
  Tls13ErrorTo := @FWhy;
  r := Tls13MemShutdown(FConn);
  Tls13ErrorTo := nil;
  shutdown := Said(r);
end;

function TlsState.take: TPyBytes;
begin
  take := BytesOf(Tls13MemTake(FConn));
end;

function TlsState.cert: TPyBytes;
begin
  cert := BytesOf(Tls13PeerCert(FConn));
end;

function tls_wrap(sock: socket; const host, cafiles: AnsiString; system: Boolean): SSLSocket;
var fd, tmo: Integer; tv: Variant; secs: Double; h: TTlsConn; r: TTlsResult; s: SSLSocket;
    choice: TTrustChoice; why: AnsiString;
begin
  if not TlsAvailable then Tls13NativeRegister;
  tmo := -1;
  tv := sock.gettimeout;
  if pyvartag(tv) <> 0 then
  begin
    secs := tv;
    tmo := Round(secs * 1000);
    if (tmo = 0) and (secs > 0) then tmo := 1;
  end;
  if tmo = 0 then raise NotImplementedError.Create('ssl: a non-blocking socket');
  fd := sock.fileno;
  TlsTimedOut := False;
  if tmo > 0 then TlsTimeoutMs := tmo else TlsTimeoutMs := 0;
  choice.Files := cafiles;
  choice.System := system;
  TrustChoice := @choice;
  Tls13ErrorTo := @why;
  h := nil;
  try
    r := TlsHandshake(fd, tlsClient, host, h);
  finally
    TrustChoice := nil;
    Tls13ErrorTo := nil;
  end;
  TlsTimeoutMs := 0;
  if r <> tlsOk then
  begin
    if why = '' then why := Tls13NativeLastError;     { another backend's }
    if TlsTimedOut then raise TimeoutError.Create('The handshake operation timed out');
    Bad(why);
  end;
  s := SSLSocket.Adopt(sock.detach, tmo);
  s.FTls := h;
  s.session := pynone;
  s.family := sock.family;
  tls_wrap := s;
end;

end.
