---
summary: TPropInfo has no Default, Index or StoredProc field, so a streaming loop that skips default values does not compile
type: feature
prio: 25
track: P
---

`GetPropInfo(a, 'Kind')^.Default` is refused: the record in lib/rtl/typinfo.pas
has no such field and rtti_emit.inc does not write one. fpc gives the value of
the `default` clause, and Low(LongInt) for `nodefault`.

Done: StoredProc, Index, Default and PropProcs, as fpc fills them.
