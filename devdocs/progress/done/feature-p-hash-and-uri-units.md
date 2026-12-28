---
summary: "Units md5, sha1, crc, uriparser"
type: bug
prio: 45
track: P
---

# Units md5, sha1, crc, uriparser

**Status: fixed 2026-12-28 (dupwt).** Without CRC-128. ResolveRelativeURI of a name against http://a gives http://a/name (RFC 3986 5.2.3); fpc 3.2.2 gives http://aname.
