---
summary: "const X: TGUID with the text of a GUID was refused, and [SID] with a named constant gave the interface no GUID"
type: bug
prio: 55
track: P
---

# const X: TGUID with the text of a GUID was refused, and [SID] with a named constant gave the interface no GUID

**Status: fixed 2026-12-25 (dupwt).** GuidLiteralBytes; TryParseInitValForm makes the 16 bytes a kind 10 initialiser, as for an interface name.
