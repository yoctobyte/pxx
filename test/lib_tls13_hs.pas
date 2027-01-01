program lib_tls13_hs;
{ TLS 1.3 handshake messages: ClientHello builder framing + ServerHello parser. }
uses tls13_hs, sha256;

procedure SayBool(const tag: string; b: Boolean);
begin
  if b then writeln(tag, '=ok') else writeln(tag, '=FAIL');
end;

function U16(v: Integer): AnsiString;
begin U16 := Chr((v shr 8) and $ff) + Chr(v and $ff); end;

function V16(const s: AnsiString): AnsiString;
begin V16 := U16(Length(s)) + s; end;

function Rep(b, n: Integer): AnsiString;
var i: Integer;
begin Rep := ''; for i := 1 to n do Rep := Rep + Chr(b); end;

var
  ch, body, sh, shExts, sks, rnd, pub, srv: AnsiString;
  mt: Byte; np, cs, i, j, taken: Integer; h: TServerHello; hrr, t: AnsiString;
begin
  rnd := Rep(0, 32); pub := Rep($aa, 32); srv := Rep($bb, 32);

  { ClientHello frames correctly (type=1, declared length spans the message) }
  ch := BuildClientHello(rnd, pub, 'example.com');
  HsRead(ch, 1, mt, body, np);
  SayBool('clienthello-frame', (mt = HS_CLIENT_HELLO) and (np = Length(ch) + 1));
  SayBool('clienthello-nonempty', Length(body) > 60);

  { ServerHello parse: extract cipher suite + X25519 key_share }
  shExts := U16(51) + V16(U16($001d) + V16(srv))      { key_share X25519 }
          + U16(43) + V16(U16($0304));                { supported_versions = 1.3 }
  sh := U16($0303) + rnd + Chr(0) + U16($1301) + Chr(0) + V16(shExts);
  SayBool('serverhello-parse', ParseServerHello(sh, cs, sks));
  SayBool('serverhello-cipher', cs = CS_AES_128_GCM_SHA256);
  SayBool('serverhello-keyshare', sks = srv);

  { HelloRetryRequest: its random, a group without a share, a cookie }
  hrr := U16($0303) + Sha256('HelloRetryRequest') + Chr(0) + U16($1301) + Chr(0) +
         V16(U16(43) + V16(U16($0304)) + U16(44) + V16(V16('cookie!')) + U16(51) + V16(U16($0017)));
  SayBool('retry-parse', ReadServerHello(hrr, h) and h.Retry and (h.Group = GROUP_P256) and
                         (h.Cookie = 'cookie!') and (h.Share = '') and (h.Version = $0304));
  SayBool('retry-is-no-serverhello', not ParseServerHello(hrr, cs, sks));
  SayBool('serverhello-is-no-retry', ReadServerHello(sh, h) and not h.Retry and (h.Share = srv));
  { cut short anywhere, or with something behind it: refused }
  taken := 0;
  for i := 0 to Length(sh) - 1 do if ReadServerHello(Copy(sh, 1, i), h) then Inc(taken);
  for i := 0 to Length(hrr) - 1 do if ReadServerHello(Copy(hrr, 1, i), h) then Inc(taken);
  if ReadServerHello(sh + 'x', h) then Inc(taken);
  SayBool('cut-short', taken = 0);
  { any byte at any value: it answers, and a share is never longer than the message }
  taken := 0;
  for i := 1 to Length(sh) do
    for j := 0 to 255 do
    begin
      t := sh; t[i] := Chr(j);
      if ReadServerHello(t, h) and (Length(h.Share) + Length(h.Cookie) > Length(t)) then Inc(taken);
    end;
  SayBool('any-byte', taken = 0);

  { transcript hash = SHA-256 over the concatenated messages }
  SayBool('transcript-hash', TranscriptHash('abc') = Sha256('abc'));
end.
