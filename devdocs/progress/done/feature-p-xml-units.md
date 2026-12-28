---
summary: "Units DOM, XMLRead, XMLWrite, XMLConf, jsonConf, csvreadwrite, csvdocument, fpTemplate and hmac"
type: feature
prio: 45
track: P
---

# Units DOM, XMLRead, XMLWrite, XMLConf, jsonConf, csvreadwrite, csvdocument, fpTemplate and hmac

**Status: done 2026-12-28 (dupwt).** Own implementations by the interfaces of fcl-xml, fcl-json, fcl-base and hash, compared with fpc: trees, messages, positions of errors and layout are the same. DOMString is UTF-8. The reader does not validate and does not fetch an external DTD. Where fpc 3.2.2 crashes there is an error instead: RemoveChild(nil), an XMLConf path without a name, a JSON value put over an object, HMAC keys of more than 64 bytes. With IgnoreOuterWhitespace the CSV parser drops all trailing blanks; fpc leaves one. Not there: SAX, XPath, XMLReader, the DTD node types.
