---
summary: "SetSize, Seek(Longint), GetTextStr, InsertItem, TList.Clear, Loaded and others were not virtual or missing"
type: bug
prio: 60
track: P
---

# SetSize, Seek(Longint), GetTextStr, InsertItem, TList.Clear, Loaded and others were not virtual or missing

**Status: fixed 2026-12-25 (dupwt).** lib/rtl/classes.pas now has them with the signatures of FPC. Exception.ToString is ClassName: Message.
