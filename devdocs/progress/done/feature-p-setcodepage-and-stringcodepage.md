---
slug: feature-p-setcodepage-and-stringcodepage
title: "SetCodePage / StringCodePage do not exist (FPC cmsgs.pas:459)"
track: P
prio: 50
type: feature
blocked-by: []
status: done
owner: ""
found-by: claude-pxx
created: 2026-12-05
tags: [strings, codepage, fpc-corpus]
summary: "`SetCodePage(RawByteString(s), cp, convert)` and `StringCodePage(s)` are undefined. Since 2026-12-05 (fixed-array-of-dyn fields) cmsgs.pas:459 is the first failure of 109 of the FPC-compiler corpus units. NOT a no-op: fpc reports the stamped page back (`SetCodePage(s,1252,False); StringCodePage(s)` = 1252) and recodes when convert is True, and this RTL has no per-string codepage -- a stub would answer CP_UTF8 where fpc answers 1252. Needs the header encoding field, which is blocked on a decision."
---

# SetCodePage / StringCodePage

Measured 2026-12-05 with fpc 3.2.2 as the oracle:

```pascal
s := 'abc';
SetCodePage(RawByteString(s), 1252, False);
writeln(StringCodePage(s));                    { fpc 1252 }
r := 'xy'; SetCodePage(r, CP_UTF8, True);
writeln(StringCodePage(r), ' ', r);            { fpc 65001 xy }
SetCodePage(RawByteString(s), CP_ACP, True);
writeln(StringCodePage(s) = DefaultSystemCodePage, ' ', s);   { fpc TRUE abc }
```

pxx: `undefined variable (SetCodePage)`, `(StringCodePage)`.

The RTL is byte-transparent by design (sysutils.pas, CP_* block):
DefaultSystemCodePage = CP_UTF8 and no string carries a page. A faithful
SetCodePage needs a per-string field; the managed header reserves one (meta
bits 16-23, PXX_ENC_*) but that is an ENCODING enum, not a codepage number,
and its ticket feature-a-stamp-and-read-the-managed-string-encoding-field is
blocked on decide-the-utf16-payload-fact-is-spelled-twice-kind-widestr-and-enc-ucs2.
Whether SetCodePage should exist with a narrower contract (accept CP_UTF8 /
CP_ACP / CP_NONE, refuse others by name) is an owner call.

FPC use: cmsgs.pas:459-460, converting message text from the message file's
page to CP_ACP.

## Done, 2026-12-10: option (b), owner's call

`SetCodePage(var s: RawByteString; CodePage: Word; Convert: Boolean = True)`
and `StringCodePage(const s: RawByteString): Word` are in
compiler/builtin/builtinwide.pas, beside DefaultSystemCodePage. Both are
system-unit names, pulled by name from a program or a unit.
- CP_UTF8 (65001), CP_ACP (0) and CP_NONE ($FFFF) are accepted and leave the
  bytes unchanged.
- Any other page is refused at run time, by number ("Runtime error:
  SetCodePage: code page 1252 is not supported ..."), exit status 1.
- StringCodePage is CP_UTF8 for every string.

The per-string page (the encoding-field ticket) is not needed for this
contract. Tests: setcodepage_accepts_utf8_acp_and_none (fpc 3.2.2) and
setcodepage_refuses_other_pages.
