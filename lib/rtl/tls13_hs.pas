{ SPDX-License-Identifier: Zlib }
unit tls13_hs;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ TLS 1.3 handshake messages (RFC 8446 §4) — the ClientHello builder and the
  ServerHello parser, plus small framing helpers and the transcript hash.
  Milestone M6 of feature-tls13-from-scratch. Library-free (on sha256).

  X25519 and P-256 key exchange, AES-128-GCM + ChaCha20-Poly1305 ciphersuites,
  signature_algorithms covering the M4 verifiers. }

interface

uses sha256;

const
  HS_CLIENT_HELLO = 1;
  HS_SERVER_HELLO = 2;
  HS_ENCRYPTED_EXTENSIONS = 8;
  HS_CERTIFICATE = 11;
  HS_CERTIFICATE_VERIFY = 15;
  HS_FINISHED = 20;

  CS_AES_128_GCM_SHA256   = $1301;
  CS_CHACHA20_POLY1305    = $1303;

  GROUP_P256   = $0017;
  GROUP_X25519 = $001d;

type
  TServerHello = record
    Retry:   Boolean;       { a HelloRetryRequest (4.1.4) }
    Cipher:  Integer;
    Version: Integer;       { of supported_versions; 0 without it }
    Group:   Integer;       { 0 without a key_share }
    Share:   AnsiString;    { '' in a HelloRetryRequest }
    Cookie:  AnsiString;    { to be sent back as it is }
  end;

{ Wrap a handshake message body: type(1) || length(3) || body. }
function HsWrap(msgType: Byte; const body: AnsiString): AnsiString;

{ Read a handshake message at 1-based `pos`: type, body, and next position. }
procedure HsRead(const buf: AnsiString; pos: Integer;
                 var msgType: Byte; var body: AnsiString; var nextpos: Integer);

{ Build a ClientHello handshake message. random/x25519pub are raw bytes (32
  each); serverName is the SNI host (may be ''). }
function BuildClientHello(const random32, x25519pub: AnsiString;
                          const serverName: AnsiString): AnsiString;
{ The same with the share of any group, and the cookie of a HelloRetryRequest. }
function BuildClientHelloFor(const random32: AnsiString; group: Integer;
                             const share, cookie, serverName: AnsiString): AnsiString;

{ Read a ServerHello body, every length checked against what there is. False if
  it is malformed. }
function ReadServerHello(const body: AnsiString; var sh: TServerHello): Boolean;

{ Parse a ServerHello body. Returns False if malformed. Extracts the chosen
  cipher suite and the server's X25519 key_share. }
function ParseServerHello(const body: AnsiString;
                          var cipherSuite: Integer; var serverKeyShare: AnsiString): Boolean;

{ Transcript-Hash over the concatenated handshake messages (SHA-256). }
function TranscriptHash(const messages: AnsiString): AnsiString;

implementation

function U16(v: Integer): AnsiString;
begin Result := Chr((v shr 8) and $FF) + Chr(v and $FF); end;

function U24(v: Integer): AnsiString;
begin Result := Chr((v shr 16) and $FF) + Chr((v shr 8) and $FF) + Chr(v and $FF); end;

function HsWrap(msgType: Byte; const body: AnsiString): AnsiString;
begin Result := Chr(msgType) + U24(Length(body)) + body; end;

procedure HsRead(const buf: AnsiString; pos: Integer;
                 var msgType: Byte; var body: AnsiString; var nextpos: Integer);
var len: Integer;
begin
  msgType := Ord(buf[pos]);
  len := (Ord(buf[pos+1]) shl 16) or (Ord(buf[pos+2]) shl 8) or Ord(buf[pos+3]);
  body := Copy(buf, pos + 4, len);
  nextpos := pos + 4 + len;
end;

{ length-prefixed helpers }
function Vec8(const s: AnsiString): AnsiString;
begin Result := Chr(Length(s)) + s; end;

function Vec16(const s: AnsiString): AnsiString;
begin Result := U16(Length(s)) + s; end;

function Ext(extType: Integer; const data: AnsiString): AnsiString;
begin Result := U16(extType) + Vec16(data); end;

function BuildClientHello(const random32, x25519pub: AnsiString;
                          const serverName: AnsiString): AnsiString;
begin
  Result := BuildClientHelloFor(random32, GROUP_X25519, x25519pub, '', serverName);
end;

function BuildClientHelloFor(const random32: AnsiString; group: Integer;
                             const share, cookie, serverName: AnsiString): AnsiString;
var exts, body, ks, sni: AnsiString;
begin
  exts := '';

  { server_name (0) }
  if serverName <> '' then
  begin
    sni := Chr(0) + Vec16(serverName);        { name_type=host_name(0) + HostName }
    exts := exts + Ext(0, Vec16(sni));
  end;

  { supported_versions (43): list of one, TLS 1.3 (0304) }
  exts := exts + Ext(43, Vec8(U16($0304)));

  { supported_groups (10). The share below is one of X25519, which nearly every
    server takes; one that wants P-256 asks for it with a HelloRetryRequest. }
  exts := exts + Ext(10, Vec16(U16(GROUP_X25519) + U16(GROUP_P256)));

  { signature_algorithms (13): ed25519, ecdsa_p256_sha256, ecdsa_p384_sha384,
    rsa_pss_sha256, rsa_pkcs1_sha256/384/512. With no
    signature_algorithms_cert this list also says which CERTIFICATE signatures
    are acceptable, which is why the two PKCS#1 codepoints are here although a
    CertificateVerify in them is refused (RFC 8446 4.2.3). }
  exts := exts + Ext(13, Vec16(U16($0807) + U16($0403) + U16($0503) + U16($0804) +
                               U16($0401) + U16($0501) + U16($0601)));

  { cookie (44) }
  if cookie <> '' then exts := exts + Ext(44, Vec16(cookie));

  { key_share (51): one entry }
  ks := U16(group) + Vec16(share);            { group + key_exchange }
  exts := exts + Ext(51, Vec16(ks));

  body := U16($0303)                          { legacy_version }
        + random32                            { random (32) }
        + Vec8('')                            { legacy_session_id (empty) }
        + Vec16(U16(CS_AES_128_GCM_SHA256) + U16(CS_CHACHA20_POLY1305))  { cipher_suites }
        + Vec8(Chr(0))                        { legacy_compression_methods = null }
        + Vec16(exts);

  Result := HsWrap(HS_CLIENT_HELLO, body);
end;

function ReadServerHello(const body: AnsiString; var sh: TServerHello): Boolean;
const
  { SHA-256 of "HelloRetryRequest", the random of one }
  RETRY: array[0..31] of Byte = (
    $CF, $21, $AD, $74, $E5, $9A, $61, $11, $BE, $1D, $8C, $02, $1E, $65, $B8, $91,
    $C2, $A2, $11, $16, $7A, $BB, $8C, $5E, $07, $9E, $09, $E2, $C8, $A8, $33, $9C);
var p, i, n, stop, kind, len: Integer;

  function At16(k: Integer): Integer;
  begin At16 := (Ord(body[k]) shl 8) or Ord(body[k + 1]); end;

begin
  Result := False;
  sh.Cipher := 0; sh.Version := 0; sh.Group := 0; sh.Share := ''; sh.Cookie := '';
  sh.Retry := False;
  n := Length(body);
  if n < 38 then Exit;
  sh.Retry := True;
  for i := 0 to 31 do
    if Ord(body[3 + i]) <> RETRY[i] then sh.Retry := False;
  p := 36 + Ord(body[35]);                    { behind the legacy_session_id }
  if p + 2 > n then Exit;
  sh.Cipher := At16(p);
  p := p + 3;                                 { and legacy_compression_method }
  if p + 1 > n then Exit;
  stop := p + 2 + At16(p);                    { just behind the extensions }
  p := p + 2;
  if stop <> n + 1 then Exit;
  while p < stop do
  begin
    if p + 4 > stop then Exit;
    kind := At16(p);
    len := At16(p + 2);
    p := p + 4;
    if p + len > stop then Exit;
    if kind = 43 then
    begin
      if len <> 2 then Exit;
      sh.Version := At16(p);
    end
    else if kind = 51 then
    begin
      if len < 2 then Exit;
      sh.Group := At16(p);
      if sh.Retry then begin if len <> 2 then Exit; end
      else
      begin
        if len < 4 then Exit;
        if At16(p + 2) <> len - 4 then Exit;
        sh.Share := Copy(body, p + 4, len - 4);
      end;
    end
    else if kind = 44 then
    begin
      if len < 3 then Exit;
      if At16(p) <> len - 2 then Exit;
      sh.Cookie := Copy(body, p + 2, len - 2);
    end;
    p := p + len;
  end;
  Result := sh.Cipher <> 0;
end;

function ParseServerHello(const body: AnsiString;
                          var cipherSuite: Integer; var serverKeyShare: AnsiString): Boolean;
var sh: TServerHello;
begin
  Result := ReadServerHello(body, sh) and not sh.Retry and (sh.Group = GROUP_X25519) and (Length(sh.Share) = 32);
  cipherSuite := sh.Cipher;
  serverKeyShare := sh.Share;
end;

function TranscriptHash(const messages: AnsiString): AnsiString;
begin Result := Sha256(messages); end;

end.
