---
track: B
prio: 45
type: feature
blocked-by: []
summary: "https to a server whose only key-exchange group is P-256 fails with a handshake alert: the TLS 1.3 client offers one X25519 share and knows no HelloRetryRequest."
status: done
---

# The TLS 1.3 client offers only X25519

    import urllib.request
    urllib.request.urlopen("https://waterinfo.rws.nl/")
    # URLError: TLS: expected a handshake record, got type 21

Measured 2026-12-23: CPython connects, and `openssl s_client -tls1_3` reports
`Peer Temp Key: ECDH, prime256v1`. `lib/rtl/tls13_hs.pas` BuildClientHello sends
supported_groups and key_share with 001d alone. RFC 8446 9.1 makes secp256r1 the
MUST group and X25519 a SHOULD.

Wanted: a P-256 share (0017) next to the X25519 one, ECDH over the field code
ecdsa_p256.pas / p256field.pas already have, and the group taken from the
ServerHello. Two shares in the first hello make HelloRetryRequest unnecessary for
both groups. Also worth it: the message for an alert record should name the alert
rather than "expected a handshake record".

## Done 2027-01-01

Both groups are offered with a share for X25519 only, and a HelloRetryRequest is
answered: another group, a cookie, or both. So the usual server costs no P-256
work (about 15 ms). ServerHello is read with every length checked; a server
share that is off the curve, or an all-zero X25519 secret, ends the handshake.
waterinfo.rws.nl answers 200. An alert was named already (64ba91d196).
Tests: lib_tls13_hs, lib_ecdsa_p256, and tools/aio_tls_devtest.sh against
`openssl s_server -groups P-256` and `-stateless`. commit PENDING-COMMIT.

## Log
- 2027-01-01 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
