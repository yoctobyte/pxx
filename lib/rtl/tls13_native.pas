{ SPDX-License-Identifier: Zlib }
unit tls13_native;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ The NATIVE TLS 1.3 backend behind the tls.pas seam — syscall-only, no libssl,
  no libc (feature-tls-provider-abstraction slice 2, over
  feature-tls13-from-scratch).

  Until this unit existed the from-scratch client worked but could not be
  CALLED: its handshake lived in test/devtest_tls13_handshake.pas, so an
  https:// caller's only option was the OpenSSL backend and its dlopen. This is
  the same handshake, behind TTlsBackend.

  WHAT IT DOES
    ClientHello -> ServerHello -> X25519 ECDHE -> handshake key schedule ->
    decrypt the server flight -> verify CertificateVerify -> verify the server
    Finished -> verify the certificate chain against the SYSTEM TRUST STORE ->
    send client Finished -> application keys -> record I/O.

  Two properties are load-bearing and are stated here because they are the kind
  a later refactor quietly drops:

  1. CertificateVerify FAILS CLOSED. Every signature scheme the ClientHello
     offers must be verifiable, and a scheme we cannot check is a hard error.
     It is not a warning: until 2026-08-01 the devtest skipped verification for
     three of the four schemes it advertised, which let a server complete the
     handshake without ever proving it held its certificate's private key.
  2. The chain is verified against the system trust store via
     truststore.VerifyServerChain — leaf plus intermediates in any order,
     walked to a root the store holds — not against a CA handed in by the
     caller. A client that validates a chain but anchors it nowhere establishes
     nothing.

  LIMITS, stated rather than discovered
    * The handshake is BLOCKING. The seam permits this ("a backend over a
      blocking fd simply returns tlsOk/tlsError and never wants"), and
      HandshakeResume is correspondingly a no-op. Driving it from the async
      reactor needs a real state machine; that is a separate slice, and faking
      want-read/want-write here would be a lie the reactor would trip over.
    * Client role only. TlsServer returns tlsError.
    * X25519 or P-256 + AES-128-GCM / ChaCha20-Poly1305, matching what
      BuildClientHello offers. No session resumption.
    * kTLS TX offload is used when available (AES-GCM only), exactly as the
      devtest does; RX always runs the Pascal record layer, so the server's
      NewSessionTicket control records need no recvmsg. }

interface

uses tls;

type
  TTls13Native = class(TTlsBackend)
    function  Name: string; override;
    function  Handshake(fd: Integer; role: TTlsRole; const host: string;
                        var c: TTlsConn): TTlsResult; override;
    function  HandshakeResume(c: TTlsConn): TTlsResult; override;
    function  Read (c: TTlsConn; buf: Pointer; len: Integer; var got: Integer): TTlsResult; override;
    function  Write(c: TTlsConn; buf: Pointer; len: Integer; var put: Integer): TTlsResult; override;
    procedure Close(c: TTlsConn); override;
  end;

{ Why the last handshake failed, for callers and tests. The seam reports only
  tlsError; a TLS failure has many distinct causes and "it didn't work" is not
  a diagnosis. Empty when the last handshake succeeded. }
function Tls13NativeLastError: AnsiString;

{ Install this backend as the process-global default.

  EXPLICIT on purpose, and NOT called from this unit's initialization. Merely
  linking a unit must not change which TLS stack a program trusts: that is a
  process-global, and a link-order artifact is the wrong way to decide it. It
  also matches the only other backend — tls_openssl registers only when
  OpenSslTlsRegisterEx is called — so "who is the backend" is always something
  a caller decided, and calling one after the other is a deterministic override
  rather than a race between two initialization sections. }
procedure Tls13NativeRegister;

{ Close for a connection whose fd is no longer the caller's: nothing is sent. }
procedure Tls13NativeForget(c: TTlsConn);
{ Say that nothing more follows, and read until the peer says so. }
procedure Tls13NativeShutdown(c: TTlsConn);

{ The same client without a socket. The caller carries the bytes: what the peer
  sent goes in with Tls13MemFeed, what is to be sent comes out of Tls13MemTake
  (after every call here, a failed one too). A call that needs more of the
  peer's bytes answers tlsWantRead and is made again after a feed. TlsRead,
  TlsWrite and TlsClose take these connections as well. }
function Tls13MemNew(const host: AnsiString): TTlsConn;
procedure Tls13MemFeed(c: TTlsConn; p: Pointer; len: Integer);
procedure Tls13MemEof(c: TTlsConn);               { the peer's bytes end here }
function Tls13MemHandshake(c: TTlsConn): TTlsResult;
function Tls13MemRead(c: TTlsConn; buf: Pointer; len: Integer; var got: Integer): TTlsResult;
function Tls13MemWrite(c: TTlsConn; buf: Pointer; len: Integer): TTlsResult;
{ close_notify, once; tlsWantRead until the peer's own has come }
function Tls13MemShutdown(c: TTlsConn): TTlsResult;
function Tls13MemTake(c: TTlsConn): AnsiString;
{ The peer ended the stream without saying so: what came may be cut off. }
function Tls13Truncated(c: TTlsConn): Boolean;
{ The server's certificate as DER, '' before the handshake is done. }
function Tls13PeerCert(c: TTlsConn): AnsiString;

{$if defined(CPUX86_64) or defined(CPUI386) or defined(CPUAARCH64) or defined(CPUARM)}
threadvar
{$else}
var
{$endif}
  { Where a failure's reason goes, instead of the one variable of the process
    that Tls13NativeLastError reads: threads would overwrite each other's. }
  Tls13ErrorTo: ^AnsiString;

implementation

uses sysutils, net, platform, random, x25519, sha256, tls13_keys, tls13_record,
     tls13_hs, x509, truststore, ed25519, ecdsa_p256, ecdsa_p384, rsa, tls13_ktls,
     scheduler;   { InCoroutine / WaitReadable — see the socket-helper note }

const
  MAX_CERTS = 10;         { matches truststore.MAX_CHAIN }

type
  TNativeConn = class
    Fd:       Integer;
    Suite:    Integer;
    CKey, CIv: AnsiString;    { client application traffic }
    SKey, SIv: AnsiString;    { server application traffic }
    SeqC, SeqS: Int64;
    RxPlain:  AnsiString;     { decrypted application bytes not yet delivered }
    KtlsTx:   Boolean;
    Dead:     Boolean;        { peer closed or a fatal record error }
    Broken:   Boolean;        { ...an error: no close_notify goes out }
    Cut:      Boolean;        { the stream ended without a close_notify }
    SApp, CApp: AnsiString;   { the secrets that the traffic keys come from }
    HsRest:   AnsiString;     { a post-handshake message that is not whole yet }
    PeerCert: AnsiString;
    { a connection without a socket: Fd is -1 }
    Mem:      Boolean;
    InBuf:    AnsiString;     { the peer's bytes, read up to InAt }
    InAt:     Integer;
    InEof:    Boolean;
    Starved:  Boolean;        { the last record was not whole, and more may come }
    Foreign:  Boolean;        { what came is not a TLS record }
    OutBuf:   AnsiString;
    Host:     AnsiString;
    Priv, Random, Hello: AnsiString;   { this handshake's own, over its steps }
    Priv2, Hello2: AnsiString;         { the same after a HelloRetryRequest }
    Tried:    Integer;        { the whole records there were at the last step }
    Ready:    Boolean;
  end;

var
  gLastError: AnsiString;
  gBackend: TTls13Native;

function Tls13NativeLastError: AnsiString;
begin
  Tls13NativeLastError := gLastError;
end;

procedure SetError(const why: AnsiString);
begin
  if Tls13ErrorTo <> nil then Tls13ErrorTo^ := why else gLastError := why;
end;

function Fail(const why: AnsiString): TTlsResult;
begin
  SetError(why);
  Fail := tlsError;
end;

function TTls13Native.Name: string;
begin
  Name := 'native-tls13';
end;

{ ---- socket helpers -------------------------------------------------------
  ONE pair of helpers serves the handshake AND the record layer, and both are
  EAGAIN-aware. That is not tidiness: a NON-BLOCKING fd is the normal case on
  the async path (TcpConnectAddr calls PalSetSocketNonBlocking), and the
  previous version read EAGAIN as end-of-stream, so every https request made
  through the reactor failed -- reporting `no ServerHello (connection closed)`
  about a connection that was open and healthy.

  WaitForFd is what makes one code path correct under both transports:

    * inside a coroutine  -> park on the scheduler's epoll and YIELD, so the
      thread is free for other work. This is what makes the handshake async in
      the sense that matters, and it works WITHOUT a state machine because the
      scheduler is STACKFUL -- __pxxcoswitch saves the whole stack, so a yield
      from six frames down inside the flight parser resumes exactly where it
      left off, with every local intact.
    * outside one -> block in poll. There is no reactor to stall, and the
      caller asked for a blocking transport.

  It asks scheduler.InCoroutine rather than taking an `async` flag through
  Handshake/Read/Write because the seam's signatures do not carry one and
  widening them would push the transport choice onto every caller of a
  backend-neutral API. }

{ Wait until `fd` is readable, by whichever mechanism is correct here.
  False = the wait itself failed (poll error); the caller then gives up. }
function WaitForFd(fd: Integer; forRead: Boolean): Boolean;
var pr, ms: Integer;
begin
  if InCoroutine then
  begin
    if forRead then WaitReadable(fd) else WaitWritable(fd);
    WaitForFd := True;
    Exit;
  end;
  ms := -1;
  if TlsTimeoutMs > 0 then ms := TlsTimeoutMs;
  repeat
    if forRead then pr := PalPoll(fd, PAL_POLL_IN, ms)
    else pr := PalPoll(fd, PAL_POLL_OUT, ms);
  until pr <> -4;                                    { EINTR }
  if pr = 0 then TlsTimedOut := True;
  WaitForFd := pr > 0;
end;

function RecvN(fd: Integer; n: Integer; var out_: AnsiString): Boolean;
var got: Int64; buf: array[0..4095] of Byte; need, chunk, k: Integer;
begin
  out_ := ''; need := n;
  while need > 0 do
  begin
    chunk := need; if chunk > 4096 then chunk := 4096;
    { a blocking socket does not say EAGAIN before its own time is over }
    if (TlsTimeoutMs > 0) and not InCoroutine then
      if not WaitForFd(fd, True) then begin RecvN := False; Exit; end;
    got := NetRecv(fd, @buf[0], chunk);
    if got = PAL_NET_EAGAIN then
    begin
      { would-block is NOT end-of-stream. Distinguishing the two is the whole
        fix: they were the same branch, and `got <= 0` swallowed EAGAIN. }
      if not WaitForFd(fd, True) then begin RecvN := False; Exit; end;
      Continue;
    end;
    if got <= 0 then begin RecvN := False; Exit; end;
    k := Length(out_);
    SetLength(out_, k + Integer(got));
    Move(buf[0], out_[k + 1], Integer(got));
    need := need - Integer(got);
  end;
  RecvN := True;
end;

{ The length of the record that starts at `at`, header included; 0 when its
  header is not whole. }
function RecordAt(const s: AnsiString; at: Integer): Integer;
begin
  if Length(s) - at + 1 < 5 then RecordAt := 0
  else RecordAt := 5 + (Ord(s[at + 3]) shl 8) + Ord(s[at + 4]);
end;

{ The five bytes at `at` can start a record: one of its four types, version 3.x,
  and no longer than a sealed record may be (RFC 8446 5.2). }
function HeaderFits(const s: AnsiString; at: Integer): Boolean;
begin
  HeaderFits := (Ord(s[at]) >= 20) and (Ord(s[at]) <= 23) and (Ord(s[at + 1]) = 3) and
                ((Ord(s[at + 3]) shl 8) + Ord(s[at + 4]) <= 16384 + 256);
end;

function ReadRecord(conn: TNativeConn; var ctype: Byte; var payload: AnsiString): Boolean;
var hdr: AnsiString; len, fd: Integer;
begin
  ReadRecord := False;
  if conn.Mem then
  begin
    len := RecordAt(conn.InBuf, conn.InAt);
    conn.Starved := False;
    if len > 0 then
      if not HeaderFits(conn.InBuf, conn.InAt) then begin conn.Foreign := True; Exit; end;
    conn.Starved := (len = 0) or (Length(conn.InBuf) - conn.InAt + 1 < len);
    if conn.Starved then
    begin
      if conn.InEof then conn.Starved := False;
      Exit;
    end;
    ctype := Ord(conn.InBuf[conn.InAt]);
    payload := Copy(conn.InBuf, conn.InAt + 5, len - 5);
    conn.InAt := conn.InAt + len;
    { keep what is read already for a handshake's next step; else let it go }
    if conn.Ready and ((conn.InAt > Length(conn.InBuf)) or (conn.InAt > 65536)) then
    begin
      conn.InBuf := Copy(conn.InBuf, conn.InAt, Length(conn.InBuf));
      conn.InAt := 1;
    end;
    ReadRecord := True;
    Exit;
  end;
  fd := conn.Fd;
  if not RecvN(fd, 5, hdr) then Exit;
  if Length(hdr) <> 5 then Exit;
  if not HeaderFits(hdr, 1) then begin conn.Foreign := True; Exit; end;
  ctype := Ord(hdr[1]);
  len := (Ord(hdr[4]) shl 8) or Ord(hdr[5]);
  if len = 0 then begin payload := ''; ReadRecord := True; Exit; end;
  if not RecvN(fd, len, payload) then Exit;
  ReadRecord := Length(payload) = len;
end;

{ Send ALL of `s`, waiting out EAGAIN and SHORT WRITES.

  The previous version issued one NetSend and ignored the result, which is two
  bugs on a non-blocking fd: EAGAIN sent nothing at all, and a partial write
  sent a truncated record. Both corrupt the stream silently rather than
  failing -- the peer sees a malformed handshake message and the error surfaces
  as something else entirely. False = the peer is gone. }
function SendAll(fd: Integer; const s: AnsiString): Boolean;
var off, n: Integer; sent: Int64;
begin
  SendAll := True;
  if s = '' then Exit;
  off := 0; n := Length(s);
  while off < n do
  begin
    sent := NetSend(fd, @s[off + 1], n - off);
    if sent = PAL_NET_EAGAIN then
    begin
      if not WaitForFd(fd, False) then begin SendAll := False; Exit; end;
      Continue;
    end;
    if sent <= 0 then begin SendAll := False; Exit; end;
    off := off + Integer(sent);
  end;
end;

procedure SendBytes(conn: TNativeConn; const s: AnsiString);
begin
  if conn.Mem then conn.OutBuf := conn.OutBuf + s
  else if not SendAll(conn.Fd, s) then { the caller's next read reports the closed peer };
end;

function RecHdr(ctype, len: Integer): AnsiString;
begin
  RecHdr := Chr(ctype) + Chr($03) + Chr($03) +
            Chr((len shr 8) and $ff) + Chr(len and $ff);
end;

function FinishedKey(const secret: AnsiString): AnsiString;
begin
  FinishedKey := HkdfExpandLabel(secret, 'finished', '', 32);
end;

function HexOf(const r: AnsiString): AnsiString;
const HEX = '0123456789abcdef';
var i, b: Integer;
begin
  HexOf := '';
  for i := 1 to Length(r) do
  begin b := Ord(r[i]); HexOf := HexOf + HEX[(b shr 4)+1] + HEX[(b and $F)+1]; end;
end;

{ Current UTC as X.509's YYYYMMDDHHMMSS. Now is built on PalRealtime, which is
  UTC, so no timezone adjustment applies. }
function UtcNowStr: AnsiString;
begin
  UtcNowStr := FormatDateTime('yyyymmddhhnnss', Now);
end;

{ ---- handshake ------------------------------------------------------------ }

function AlertName(n: Integer): AnsiString; forward;

{ One attempt over what there is. Over a socket that is all of it: a read waits.
  Without one it answers tlsWantRead, and the next attempt goes through the
  server's flight again from its first record. }
function RunHandshake(conn: TNativeConn; const host: AnsiString): TTlsResult;
var
  priv, pub, clientRandom, chMsg, transcript: AnsiString;
  ctype: Byte; payload, shBody: AnsiString;
  cipher, suite, i: Integer; got: TTlsResult;
  ecdhe: AnsiString; sh: TServerHello; group: Integer;
  es, hsSec, ms, hsHash: AnsiString;
  sHs, cHs, sKey, sIv, cKey, cIv: AnsiString;
  srvBuf: AnsiString; parsePos: Integer;
  mt: Byte; body: AnsiString; np: Integer; sawFinished: Boolean;
  seqS, seqC: Int64;
  rec, ptext: AnsiString; rct: Byte;
  sFinKey, cFinKey, expectFin, cFinData, cFinMsg, cFinRec: AnsiString;
  cApp, sApp, cAppKey, cAppIv, sAppKey, sAppIv: AnsiString;
  leaf: TCert; certVerifyHash, signedContent, cvScheme, cvSig: AnsiString;
  cvRS, cvN, cvE: AnsiString; cvOk: Boolean;
  cp, ctxLen, certLen, sl, listEnd: Integer;
  certList: array[0..MAX_CERTS - 1] of AnsiString;
  certCount: Integer;
  store: TTrustStore;
  rndBuf: array[0..63] of Byte;

  function Gone(const why: AnsiString): TTlsResult;
  begin
    if conn.Starved then Gone := tlsWantRead
    else if conn.Foreign then Gone := Fail('wrong version number: the peer does not speak TLS')
    else Gone := Fail(why);
  end;

  function AeadSuite: Integer;
  begin
    if suite = CS_CHACHA20_POLY1305 then AeadSuite := TLS_CHACHA20_POLY1305
    else AeadSuite := TLS_AES_128_GCM;
  end;

  { the next ServerHello or HelloRetryRequest, into sh (and payload) }
  function NextHello: TTlsResult;
  begin
    NextHello := tlsError;
    { a middlebox-compat change_cipher_spec may precede it }
    repeat
      if not ReadRecord(conn, ctype, payload) then
      begin NextHello := Gone('no ServerHello (connection closed)'); Exit; end;
    until ctype <> 20;
    if (ctype = 21) and (Length(payload) >= 2) then
    begin SetError('the peer sent an alert: ' + AlertName(Ord(payload[2]))); Exit; end;
    if ctype <> 22 then
    begin SetError('expected a handshake record, got type ' + IntToStr(ctype)); Exit; end;
    if Length(payload) < 4 then begin SetError('malformed ServerHello'); Exit; end;
    HsRead(payload, 1, mt, shBody, np);
    if mt <> HS_SERVER_HELLO then
    begin SetError('expected ServerHello, got handshake type ' + IntToStr(mt)); Exit; end;
    { the keys change behind it: nothing else is in its record }
    if (np <> Length(payload) + 1) or not ReadServerHello(shBody, sh) then
    begin SetError('malformed ServerHello'); Exit; end;
    if sh.Version <> $0304 then begin SetError('the server does not speak TLS 1.3'); Exit; end;
    if (sh.Cipher <> CS_AES_128_GCM_SHA256) and (sh.Cipher <> CS_CHACHA20_POLY1305) then
    begin SetError('the server chose a cipher suite that was not offered'); Exit; end;
    NextHello := tlsOk;
  end;

  procedure DeriveTraffic(const secret: AnsiString; var key, iv: AnsiString);
  begin
    if suite = CS_CHACHA20_POLY1305 then key := TrafficKey(secret, 32)
    else key := TrafficKey(secret, 16);
    iv := TrafficIv(secret);
  end;

begin
  SetError('');

  if conn.Hello = '' then
  begin
  { The ephemeral X25519 private key and the client random. Both MUST be
    unpredictable: the devtest used FIXED bytes (1..32 and 101..132), which is
    fine for a loopback test and would be a catastrophe here — a predictable
    private key hands the session to anyone who guesses it.

    From the OS CSPRNG (getrandom(2), /dev/urandom fallback), and a failure to
    get entropy is FATAL rather than silently falling back to a PRNG: a
    handshake with guessable key material is worse than no handshake. }
  if not OSEntropyBytes(@rndBuf[0], 64) then
  begin
    RunHandshake := Fail('no OS entropy available for the ephemeral key');
    Exit;
  end;
  priv := '';
  for i := 0 to 31 do priv := priv + Chr(rndBuf[i]);
  clientRandom := '';
  for i := 32 to 63 do clientRandom := clientRandom + Chr(rndBuf[i]);
  pub := X25519Base(priv);

  chMsg := BuildClientHello(clientRandom, pub, host);
  SendBytes(conn, RecHdr(22, Length(chMsg)) + chMsg);
  conn.Priv := priv;
  conn.Random := clientRandom;
  conn.Hello := chMsg;
  end;
  priv := conn.Priv;
  chMsg := conn.Hello;
  transcript := chMsg;

  got := NextHello;
  if got <> tlsOk then begin RunHandshake := got; Exit; end;
  group := GROUP_X25519;
  if sh.Retry then
  begin
    { another group is wanted, or the cookie back (RFC 8446 4.1.4) }
    if (sh.Group = GROUP_X25519) or (sh.Group = 0) and (sh.Cookie = '') or
       (sh.Group <> 0) and (sh.Group <> GROUP_P256) then
    begin RunHandshake := Fail('a HelloRetryRequest for a key exchange that was not offered'); Exit; end;
    if sh.Group <> 0 then group := sh.Group;
    if conn.Hello2 = '' then
    begin
      if group = GROUP_P256 then
      begin
        if not EcdsaP256GenKey(conn.Priv2, pub) then
        begin RunHandshake := Fail('no OS entropy available for the ephemeral key'); Exit; end;
        pub := Chr(4) + pub;
      end
      else
      begin
        conn.Priv2 := priv;
        pub := X25519Base(priv);
      end;
      conn.Hello2 := BuildClientHelloFor(conn.Random, group, pub, sh.Cookie, host);
      SendBytes(conn, RecHdr(22, Length(conn.Hello2)) + conn.Hello2);
    end;
    priv := conn.Priv2;
    { 4.4.1: a hash stands for the first ClientHello }
    transcript := HsWrap(254, TranscriptHash(chMsg)) + payload + conn.Hello2;
    cipher := sh.Cipher;
    got := NextHello;
    if got <> tlsOk then begin RunHandshake := got; Exit; end;
    if sh.Retry or (sh.Cipher <> cipher) then
    begin RunHandshake := Fail('a second HelloRetryRequest, or another cipher suite than in the first'); Exit; end;
  end;
  suite := sh.Cipher;
  transcript := transcript + payload;

  { ECDHE + the handshake key schedule }
  ecdhe := '';
  if sh.Group = group then
    if group = GROUP_P256 then ecdhe := EcdhP256(priv, sh.Share)
    else if Length(sh.Share) = 32 then
    begin
      ecdhe := X25519(priv, sh.Share);
      { all zeros: a point of small order, and a secret that anybody knows }
      i := 1;
      while (i <= 32) and (Ord(ecdhe[i]) = 0) do i := i + 1;
      if i > 32 then ecdhe := '';
    end;
  if ecdhe = '' then
  begin RunHandshake := Fail('the key share of the server is not valid'); Exit; end;
  es := EarlySecret('');
  hsSec := HandshakeSecret(es, ecdhe);
  hsHash := TranscriptHash(transcript);              { CH..SH }
  sHs := DeriveSecret(hsSec, 's hs traffic', hsHash);
  cHs := DeriveSecret(hsSec, 'c hs traffic', hsHash);
  DeriveTraffic(sHs, sKey, sIv);
  DeriveTraffic(cHs, cKey, cIv);

  { the server flight, decrypted with the handshake keys, until Finished }
  srvBuf := ''; parsePos := 1; sawFinished := False; seqS := 0;
  certCount := 0;
  sFinKey := FinishedKey(sHs);
  while not sawFinished do
  begin
    if not ReadRecord(conn, ctype, payload) then
    begin RunHandshake := Gone('connection closed during the server flight'); Exit; end;
    if ctype = 20 then Continue;                     { CCS }
    if ctype <> 23 then
    begin RunHandshake := Fail('unexpected record type in the server flight'); Exit; end;
    rec := RecHdr(23, Length(payload)) + payload;
    if not Tls13Open(AeadSuite, sKey, sIv, seqS, rec, ptext, rct) then
    begin RunHandshake := Fail('failed to decrypt the server flight'); Exit; end;
    seqS := seqS + 1;
    if (rct = 21) and (Length(ptext) >= 2) then
    begin RunHandshake := Fail('the peer sent an alert: ' + AlertName(Ord(ptext[2]))); Exit; end;
    if rct <> 22 then Continue;
    srvBuf := srvBuf + ptext;
    while parsePos + 4 <= Length(srvBuf) + 1 do
    begin
      np := (Ord(srvBuf[parsePos+1]) shl 16) or (Ord(srvBuf[parsePos+2]) shl 8)
            or Ord(srvBuf[parsePos+3]);
      if parsePos + 4 + np > Length(srvBuf) + 1 then Break;   { incomplete }
      mt := Ord(srvBuf[parsePos]);
      body := Copy(srvBuf, parsePos, 4 + np);
      if mt = HS_FINISHED then
      begin
        expectFin := HmacSha256(sFinKey, TranscriptHash(transcript));
        if Copy(srvBuf, parsePos + 4, np) <> expectFin then
        begin RunHandshake := Fail('server Finished MAC mismatch'); Exit; end;
        transcript := transcript + body;
        sawFinished := True;
        Break;
      end
      else
      begin
        if mt = HS_CERTIFICATE then
        begin
          { Certificate = ctx(1+len) || cert_list(3) || [ cert(3+DER) ext(2) ]...
            The devtest read only the LEAF; the whole list is collected here so
            the chain can be walked to a root through any intermediates. }
          cp := 5;
          ctxLen := Ord(body[cp]); cp := cp + 1 + ctxLen;
          listEnd := cp + 3 +
                     ((Ord(body[cp]) shl 16) or (Ord(body[cp+1]) shl 8) or Ord(body[cp+2]));
          cp := cp + 3;
          while (cp + 2 <= Length(body)) and (cp < listEnd) and (certCount < MAX_CERTS) do
          begin
            certLen := (Ord(body[cp]) shl 16) or (Ord(body[cp+1]) shl 8) or Ord(body[cp+2]);
            cp := cp + 3;
            if (certLen <= 0) or (cp + certLen - 1 > Length(body)) then Break;
            certList[certCount] := Copy(body, cp, certLen);
            certCount := certCount + 1;
            cp := cp + certLen;
            if cp + 1 > Length(body) then Break;
            cp := cp + 2 + ((Ord(body[cp]) shl 8) or Ord(body[cp+1]));  { extensions }
          end;
          if certCount = 0 then
          begin RunHandshake := Fail('server sent an empty certificate_list'); Exit; end;
          leaf := X509Parse(certList[0]);
          if not leaf.Ok then
          begin RunHandshake := Fail('leaf certificate did not parse'); Exit; end;
        end;
        transcript := transcript + body;
        if mt = HS_CERTIFICATE then certVerifyHash := TranscriptHash(transcript);
        if mt = HS_CERTIFICATE_VERIFY then
        begin
          { body: type(1)+len(3) then scheme(2) + sig(2-byte len + sig) }
          cvScheme := Copy(body, 5, 2);
          sl := (Ord(body[7]) shl 8) or Ord(body[8]);
          cvSig := Copy(body, 9, sl);
          signedContent := '';
          for cp := 1 to 64 do signedContent := signedContent + Chr($20);
          signedContent := signedContent + 'TLS 1.3, server CertificateVerify' +
                           Chr(0) + certVerifyHash;
          { FAIL CLOSED. See the unit header: a scheme we cannot verify is an
            error, never a skip. rsa_pkcs1_sha256 (0401) is rejected on purpose
            — RFC 8446 4.4.3 allows the codepoint in signature_algorithms
            (it describes CERTIFICATE signatures) but forbids it here. }
          cvOk := False;
          if (Ord(cvScheme[1]) = $08) and (Ord(cvScheme[2]) = $07) then       { ed25519 }
            cvOk := Ed25519Verify(leaf.PubBits, signedContent, cvSig)
          else if (Ord(cvScheme[1]) = $04) and (Ord(cvScheme[2]) = $03) then  { ecdsa_p256 }
          begin
            EcdsaRS(cvSig, cvRS);
            cvOk := EcdsaP256Verify(Copy(leaf.PubBits, 2, 64), signedContent, cvRS);
          end
          else if (Ord(cvScheme[1]) = $05) and (Ord(cvScheme[2]) = $03) then  { ecdsa_p384_sha384 }
          begin
            { the scheme names the curve: a leaf key that is not a 97-byte
              uncompressed P-384 point cannot have made this signature }
            cvOk := False;
            if (Length(leaf.PubBits) = 97) and (Ord(leaf.PubBits[1]) = 4) then
            begin
              EcdsaRSn(cvSig, 48, cvRS);
              if cvRS <> '' then
                cvOk := EcdsaP384Verify(Copy(leaf.PubBits, 2, 96), signedContent, cvRS);
            end;
          end
          else if (Ord(cvScheme[1]) = $08) and (Ord(cvScheme[2]) = $04) then  { rsa_pss }
          begin
            RsaKey(leaf.PubBits, cvN, cvE);
            cvOk := RsaVerifyPssSha256(cvN, cvE, signedContent, cvSig);
          end
          else
          begin
            RunHandshake := Fail('CertificateVerify scheme ' + HexOf(cvScheme) +
                              ' is not one this client can verify');
            Exit;
          end;
          if not cvOk then
          begin RunHandshake := Fail('CertificateVerify signature is invalid'); Exit; end;
        end;
      end;
      parsePos := parsePos + 4 + np;
    end;
  end;

  { The chain, anchored in the SYSTEM trust store. CertificateVerify proved the
    peer holds the leaf's key; this proves the leaf is one we should trust. }
  if not LoadSystemTrust(store) then
  begin RunHandshake := Fail('no system trust store could be read'); Exit; end;
  if store.Count = 0 then
  begin RunHandshake := Fail('system trust store is empty (trusts nothing)'); Exit; end;
  if not VerifyServerChain(store, certList, certCount, UtcNowStr, host) then
  begin
    RunHandshake := Fail('certificate chain does not verify to a trusted root ' +
                      '(store ' + store.Source + ', ' + IntToStr(store.Count) + ' roots)');
    Exit;
  end;

  { client Finished over CH..server-Finished, then the application keys }
  cFinKey := FinishedKey(cHs);
  cFinData := HmacSha256(cFinKey, TranscriptHash(transcript));
  cFinMsg := HsWrap(HS_FINISHED, cFinData);

  ms := MasterSecret(hsSec);
  hsHash := TranscriptHash(transcript);
  cApp := DeriveSecret(ms, 'c ap traffic', hsHash);
  sApp := DeriveSecret(ms, 's ap traffic', hsHash);
  DeriveTraffic(cApp, cAppKey, cAppIv);
  DeriveTraffic(sApp, sAppKey, sAppIv);

  SendBytes(conn, RecHdr(20, 1) + Chr(1));             { middlebox-compat CCS }
  seqC := 0;
  cFinRec := Tls13Seal(AeadSuite, cKey, cIv, seqC, CT_HANDSHAKE, cFinMsg);
  SendBytes(conn, cFinRec);

  conn.Suite := suite;
  conn.CKey := cAppKey; conn.CIv := cAppIv;
  conn.SKey := sAppKey; conn.SIv := sAppIv;
  conn.SApp := sApp; conn.CApp := cApp;
  conn.SeqC := 0; conn.SeqS := 0;
  conn.PeerCert := certList[0];
  conn.Priv := '';
  conn.Priv2 := '';

  { kTLS TX offload: the kernel seals our application writes. AES-GCM only, and
    TX only -- RX stays on the Pascal record layer so the server's
    NewSessionTicket control records need no recvmsg. }
  conn.KtlsTx := (suite = CS_AES_128_GCM_SHA256) and not conn.Mem
                 and KtlsEnable(conn.Fd)
                 and KtlsSetAesGcm128(conn.Fd, True, cAppKey, cAppIv);
  conn.Ready := True;
  RunHandshake := tlsOk;
end;

function TTls13Native.Handshake(fd: Integer; role: TTlsRole; const host: string;
                                var c: TTlsConn): TTlsResult;
var conn: TNativeConn; r: TTlsResult;
begin
  c := nil;
  if role <> tlsClient then
  begin
    Handshake := Fail('native TLS 1.3: server role is not implemented');
    Exit;
  end;
  conn := TNativeConn.Create;
  conn.Fd := fd;
  r := RunHandshake(conn, host);
  if r = tlsOk then c := TTlsConn(conn) else conn.Free;
  Handshake := r;
end;

function TTls13Native.HandshakeResume(c: TTlsConn): TTlsResult;
begin
  { The handshake above is blocking and completes in one call, so there is
    nothing to resume. The seam explicitly allows this; a caller written to the
    want-read/want-write contract still works, it simply never sees a want. }
  if c = nil then HandshakeResume := tlsError else HandshakeResume := tlsOk;
end;

{ ---- record I/O ----------------------------------------------------------- }

function NextSecret(const secret: AnsiString): AnsiString;
begin
  NextSecret := HkdfExpandLabel(secret, 'traffic upd', '', 32);
end;

function KeyLen(suite: Integer): Integer;
begin
  if suite = CS_CHACHA20_POLY1305 then KeyLen := 32 else KeyLen := 16;
end;

function AeadOf(suite: Integer): Integer;
begin
  if suite = CS_CHACHA20_POLY1305 then AeadOf := TLS_CHACHA20_POLY1305
  else AeadOf := TLS_AES_128_GCM;
end;

{ What a server sends between the application data: tickets, which are not used
  here, and KeyUpdate (RFC 8446 4.6.3): its records have another key from here
  on, and it may ask for the same of this side. The kernel's record layer keeps
  its key: that request goes unanswered. False = the message is not right. }
function PostHandshake(conn: TNativeConn; const part: AnsiString): Boolean;
var n: Integer; rec: AnsiString;
begin
  PostHandshake := False;
  conn.HsRest := conn.HsRest + part;
  while Length(conn.HsRest) >= 4 do
  begin
    n := (Ord(conn.HsRest[2]) shl 16) or (Ord(conn.HsRest[3]) shl 8) or Ord(conn.HsRest[4]);
    if n > 131072 then Exit;
    if Length(conn.HsRest) < 4 + n then Break;
    if Ord(conn.HsRest[1]) = 24 then
    begin
      if (n <> 1) or (Length(conn.HsRest) <> 5) or (Ord(conn.HsRest[5]) > 1) then Exit;
      conn.SApp := NextSecret(conn.SApp);
      conn.SKey := TrafficKey(conn.SApp, KeyLen(conn.Suite));
      conn.SIv := TrafficIv(conn.SApp);
      conn.SeqS := 0;
      if (Ord(conn.HsRest[5]) = 1) and not conn.KtlsTx then
      begin
        rec := Tls13Seal(AeadOf(conn.Suite), conn.CKey, conn.CIv, conn.SeqC, CT_HANDSHAKE,
                         Chr(24) + Chr(0) + Chr(0) + Chr(1) + Chr(0));
        SendBytes(conn, rec);
        conn.CApp := NextSecret(conn.CApp);
        conn.CKey := TrafficKey(conn.CApp, KeyLen(conn.Suite));
        conn.CIv := TrafficIv(conn.CApp);
        conn.SeqC := 0;
      end;
    end;
    conn.HsRest := Copy(conn.HsRest, 5 + n, Length(conn.HsRest));
  end;
  PostHandshake := True;
end;

function AlertName(n: Integer): AnsiString;
begin
  case n of
    10: AlertName := 'unexpected_message';
    20: AlertName := 'bad_record_mac';
    22: AlertName := 'record_overflow';
    40: AlertName := 'handshake_failure';
    42: AlertName := 'bad_certificate';
    43: AlertName := 'unsupported_certificate';
    44: AlertName := 'certificate_revoked';
    45: AlertName := 'certificate_expired';
    46: AlertName := 'certificate_unknown';
    47: AlertName := 'illegal_parameter';
    48: AlertName := 'unknown_ca';
    49: AlertName := 'access_denied';
    50: AlertName := 'decode_error';
    51: AlertName := 'decrypt_error';
    70: AlertName := 'protocol_version';
    71: AlertName := 'insufficient_security';
    80: AlertName := 'internal_error';
    109: AlertName := 'missing_extension';
    112: AlertName := 'unrecognized_name';
    116: AlertName := 'certificate_required';
    120: AlertName := 'no_application_protocol';
  else
    AlertName := 'number ' + IntToStr(n);
  end;
end;

function TTls13Native.Read(c: TTlsConn; buf: Pointer; len: Integer;
                           var got: Integer): TTlsResult;
var
  conn: TNativeConn;
  ctype: Byte; payload, rec, ptext: AnsiString; rct: Byte;
  n: Integer;
  aead: Integer;
begin
  got := 0;
  if (c = nil) or (buf = nil) or (len <= 0) then begin Read := tlsError; Exit; end;
  conn := TNativeConn(c);

  { Serve from the leftover plaintext first: one TLS record can carry more than
    the caller's buffer, and dropping the remainder would silently lose data. }
  while conn.RxPlain = '' do
  begin
    if conn.Dead then begin Read := tlsClosed; Exit; end;
    if not ReadRecord(conn, ctype, payload) then
    begin
      if conn.Starved then begin Read := tlsWantRead; Exit; end;
      conn.Dead := True;
      if conn.Foreign then
      begin
        conn.Broken := True;
        Read := Fail('a record with a wrong header');
        Exit;
      end;
      conn.Cut := True;
      Read := tlsClosed;
      if TlsTimedOut then
      begin
        conn.Broken := True;
        SetError('timed out');
        Read := tlsError;
      end;
      Exit;
    end;
    if ctype = 20 then Continue;                     { CCS: ignore }
    if ctype <> 23 then begin
      conn.Dead := True;
      conn.Broken := True;
      SetError('unexpected record type ' + IntToStr(ctype));
      Read := tlsError;
      Exit;
    end;
    rec := RecHdr(23, Length(payload)) + payload;
    if conn.Suite = CS_CHACHA20_POLY1305 then aead := TLS_CHACHA20_POLY1305
    else aead := TLS_AES_128_GCM;
    if not Tls13Open(aead, conn.SKey, conn.SIv, conn.SeqS, rec, ptext, rct) then
    begin
      { A record we cannot open is fatal: it may be a post-handshake message we
        do not implement, but continuing would desynchronise the sequence
        number and every later record would fail too. }
      conn.Dead := True;
      conn.Broken := True;
      SetError('could not decrypt an application record');
      Read := tlsError;
      Exit;
    end;
    conn.SeqS := conn.SeqS + 1;
    if rct = 21 then
    begin
      { an alert: level, description. 0 is close_notify, 90 (user_canceled)
        comes ahead of one }
      if (Length(ptext) >= 2) and (Ord(ptext[2]) = 90) then Continue;
      conn.Dead := True;
      Read := tlsClosed;
      if (Length(ptext) < 2) or (Ord(ptext[2]) <> 0) then
      begin
        conn.Broken := True;
        SetError('the peer sent an alert');
        if Length(ptext) >= 2 then SetError('the peer sent an alert: ' + AlertName(Ord(ptext[2])));
        Read := tlsError;
      end;
      Exit;
    end;
    if rct = 23 then conn.RxPlain := conn.RxPlain + ptext;
    if rct = 22 then
      if not PostHandshake(conn, ptext) then
      begin
        conn.Dead := True;
        conn.Broken := True;
        Read := Fail('a post-handshake message is not well formed');
        Exit;
      end;
  end;

  n := Length(conn.RxPlain);
  if n > len then n := len;
  Move(conn.RxPlain[1], buf^, n);
  conn.RxPlain := Copy(conn.RxPlain, n + 1, Length(conn.RxPlain) - n);
  got := n;
  Read := tlsOk;
end;

function TTls13Native.Write(c: TTlsConn; buf: Pointer; len: Integer;
                            var put: Integer): TTlsResult;
var
  conn: TNativeConn;
  s, rec: AnsiString;
  aead: Integer;
begin
  put := 0;
  if (c = nil) or (buf = nil) or (len <= 0) then begin Write := tlsError; Exit; end;
  conn := TNativeConn(c);
  if conn.Dead then begin Write := tlsClosed; Exit; end;

  SetLength(s, len);
  Move(buf^, s[1], len);

  if conn.KtlsTx then
    SendBytes(conn, s)                               { the kernel seals it }
  else
  begin
    if conn.Suite = CS_CHACHA20_POLY1305 then aead := TLS_CHACHA20_POLY1305
    else aead := TLS_AES_128_GCM;
    rec := Tls13Seal(aead, conn.CKey, conn.CIv, conn.SeqC, CT_APPLICATION_DATA, s);
    conn.SeqC := conn.SeqC + 1;
    SendBytes(conn, rec);
  end;
  put := len;
  Write := tlsOk;
end;

{ close_notify, once, without waiting for room. The kernel's record layer would
  want it as a control message, and goes without. }
procedure Farewell(conn: TNativeConn);
var aead: Integer; rec: AnsiString;
begin
  if conn.Broken or conn.KtlsTx then Exit;
  conn.Broken := True;
  if not conn.Mem then
    if PalPoll(conn.Fd, PAL_POLL_OUT, 0) <= 0 then Exit;
  if conn.Suite = CS_CHACHA20_POLY1305 then aead := TLS_CHACHA20_POLY1305
  else aead := TLS_AES_128_GCM;
  rec := Tls13Seal(aead, conn.CKey, conn.CIv, conn.SeqC, CT_ALERT, Chr(1) + Chr(0));
  conn.SeqC := conn.SeqC + 1;
  if conn.Mem then conn.OutBuf := conn.OutBuf + rec
  else if NetSend(conn.Fd, @rec[1], Length(rec)) < 0 then { it has gone already };
end;

procedure TTls13Native.Close(c: TTlsConn);
var conn: TNativeConn;
begin
  { Releases the TLS layer, not the fd — the seam's contract. }
  if c = nil then Exit;
  conn := TNativeConn(c);
  Farewell(conn);
  conn.Dead := True;
  conn.Free;
end;

procedure Tls13NativeForget(c: TTlsConn);
begin
  if c <> nil then TNativeConn(c).Free;
end;

procedure Tls13NativeShutdown(c: TTlsConn);
var conn: TNativeConn; buf: array[0..4095] of Byte; got: Integer; r: TTlsResult;
begin
  if c = nil then Exit;
  conn := TNativeConn(c);
  Farewell(conn);
  repeat
    got := 0;
    r := gBackend.Read(c, @buf[0], 4096, got);
  until r <> tlsOk;
end;

{ ---- without a socket ------------------------------------------------------ }

function Tls13MemNew(const host: AnsiString): TTlsConn;
var conn: TNativeConn;
begin
  conn := TNativeConn.Create;
  conn.Fd := -1;
  conn.Mem := True;
  conn.InAt := 1;
  conn.Host := host;
  Tls13MemNew := TTlsConn(conn);
end;

procedure Tls13MemFeed(c: TTlsConn; p: Pointer; len: Integer);
var conn: TNativeConn; n: Integer;
begin
  if (len <= 0) or (p = nil) then Exit;
  conn := TNativeConn(c);
  n := Length(conn.InBuf);
  SetLength(conn.InBuf, n + len);
  Move(p^, conn.InBuf[n + 1], len);
end;

procedure Tls13MemEof(c: TTlsConn);
begin
  TNativeConn(c).InEof := True;
end;

function Tls13MemHandshake(c: TTlsConn): TTlsResult;
var conn: TNativeConn; at, n, len: Integer; r: TTlsResult;
begin
  conn := TNativeConn(c);
  if conn.Ready then begin Tls13MemHandshake := tlsOk; Exit; end;
  if conn.Dead then begin Tls13MemHandshake := Fail('the handshake has failed already'); Exit; end;
  { another attempt only when there is another whole record }
  at := 1; n := 0;
  len := RecordAt(conn.InBuf, at);
  while (len > 0) and (at + len - 1 <= Length(conn.InBuf)) do
  begin
    n := n + 1;
    at := at + len;
    len := RecordAt(conn.InBuf, at);
  end;
  if (conn.Hello <> '') and (n = conn.Tried) and not conn.InEof and
     ((len = 0) or HeaderFits(conn.InBuf, at)) then
  begin
    { a flight is some kilobytes: no peer makes this grow without an end }
    if Length(conn.InBuf) <= 262144 then begin Tls13MemHandshake := tlsWantRead; Exit; end;
    r := Fail('the server flight is too long');
  end
  else
  begin
    conn.InAt := 1;
    if (conn.Tried > 0) and ((n > 128) or (Length(conn.InBuf) > 262144)) then
      r := Fail('the server flight is too long')
    else r := RunHandshake(conn, conn.Host);
    conn.Tried := n;
  end;
  if r = tlsOk then
  begin
    conn.InBuf := Copy(conn.InBuf, conn.InAt, Length(conn.InBuf));
    conn.InAt := 1;
  end
  else if r <> tlsWantRead then
  begin
    conn.Dead := True;
    conn.Broken := True;
  end;
  Tls13MemHandshake := r;
end;

function Tls13MemRead(c: TTlsConn; buf: Pointer; len: Integer; var got: Integer): TTlsResult;
begin
  got := 0;
  if not TNativeConn(c).Ready then begin Tls13MemRead := Fail('the handshake is not done'); Exit; end;
  if gBackend = nil then gBackend := TTls13Native.Create;
  Tls13MemRead := gBackend.Read(c, buf, len, got);
end;

function Tls13MemWrite(c: TTlsConn; buf: Pointer; len: Integer): TTlsResult;
var put: Integer; conn: TNativeConn;
begin
  conn := TNativeConn(c);
  if not conn.Ready then begin Tls13MemWrite := Fail('the handshake is not done'); Exit; end;
  if conn.Broken then begin Tls13MemWrite := Fail('protocol is shutdown'); Exit; end;
  if gBackend = nil then gBackend := TTls13Native.Create;
  put := 0;
  Tls13MemWrite := gBackend.Write(c, buf, len, put);
end;

function Tls13MemShutdown(c: TTlsConn): TTlsResult;
var conn: TNativeConn; buf: array[0..4095] of Byte; got: Integer; r: TTlsResult;
begin
  conn := TNativeConn(c);
  if not conn.Ready then begin Tls13MemShutdown := Fail('the handshake is not done'); Exit; end;
  Farewell(conn);
  repeat
    got := 0;
    r := Tls13MemRead(c, @buf[0], 4096, got);
  until r <> tlsOk;
  if r = tlsClosed then r := tlsOk;
  Tls13MemShutdown := r;
end;

function Tls13MemTake(c: TTlsConn): AnsiString;
begin
  Tls13MemTake := TNativeConn(c).OutBuf;
  TNativeConn(c).OutBuf := '';
end;

function Tls13Truncated(c: TTlsConn): Boolean;
begin
  Tls13Truncated := TNativeConn(c).Cut;
end;

function Tls13PeerCert(c: TTlsConn): AnsiString;
begin
  Tls13PeerCert := TNativeConn(c).PeerCert;
end;

procedure Tls13NativeRegister;
begin
  if gBackend = nil then gBackend := TTls13Native.Create;
  TlsRegisterBackend(gBackend);
end;

initialization
  gLastError := '';
  gBackend := nil;
  { deliberately NOT registering here — see Tls13NativeRegister }
end.
