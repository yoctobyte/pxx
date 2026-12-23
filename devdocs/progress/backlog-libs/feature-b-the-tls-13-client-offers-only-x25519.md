---
track: B
prio: 45
type: feature
blocked-by: []
summary: "https to a server whose only key-exchange group is P-256 fails with a handshake alert: the TLS 1.3 client offers one X25519 share and knows no HelloRetryRequest."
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
