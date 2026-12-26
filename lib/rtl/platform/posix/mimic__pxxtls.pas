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

{ cafiles: the files to trust, '' between them; also the system's when system }
{ raises SSLError(1, its argument): set by mimic_ssl.py, which has the classes }
procedure tls_on_error(const fn: Variant);
function tls_wrap(sock: socket; const host, cafiles: AnsiString; system: Boolean): SSLSocket;

implementation

uses platform, pyeval;

var OnError: Variant;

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

function tls_wrap(sock: socket; const host, cafiles: AnsiString; system: Boolean): SSLSocket;
var fd, tmo: Integer; tv: Variant; secs: Double; h: TTlsConn; r: TTlsResult; s: SSLSocket;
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
  TrustFiles := cafiles;
  TrustSystem := system;
  h := nil;
  try
    r := TlsHandshake(fd, tlsClient, host, h);
  finally
    TrustFiles := '';
    TrustSystem := True;
  end;
  TlsTimeoutMs := 0;
  if r <> tlsOk then Failed('handshake');
  s := SSLSocket.Adopt(sock.detach, tmo);
  s.FTls := h;
  s.session := pynone;
  s.family := sock.family;
  tls_wrap := s;
end;

end.
