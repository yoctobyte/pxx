---
summary: "Classes: the common TList, TStream and TStrings members; Abort; EInOutError.ErrorCode"
type: bug
prio: 40
track: B
---

# Classes: the common TList, TStream and TStrings members; Abort; EInOutError.ErrorCode

**Status: fixed 2026-12-24 (dupwt).** Added TList First/Last/Exchange/Move/Extract/Pack/Sort/Capacity, TStream
ReadByte..ReadAnsiString and the writers, TMemoryStream load/save, TStrings
LoadFromFile/SaveToFile/Append/AddPair/Equals/IndexOfObject/Exchange/Move/
BeginUpdate/EndUpdate, TStringList.CustomSort, SysUtils Abort and
EInOutError.ErrorCode. ReadBuffer and WriteBuffer raise EReadError/EWriteError on a
short transfer, and CopyFrom(source, 0) copies the whole source, as in fpc.

Tests: test_classes_list_and_stream_members, test_classes_records_and_rtl_mix.
