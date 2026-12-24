---
summary: "THandle, HResult, TDate, TTime, TThreadID, ValSInt, PDateTime, PWideString, PString and others were unknown types"
type: bug
prio: 35
track: P
---

# THandle, HResult, TDate, TTime, TThreadID, ValSInt, PDateTime, PWideString, PString and others were unknown types

**Status: fixed 2026-12-24 (dupwt).** Added to the builtin tables: THandle, HResult (without Classes), TDate, TTime,
TThreadID, ValSInt, ValUInt, ALUSInt, ALUUInt; PDate, PDateTime, PCurrency,
PUTF8String, PRawByteString, PString, PWideString, PUnicodeString, POleVariant,
PCodePointer, PUCS4Char.

With PXX_WIDE_PAYLOAD, `PWStr(p)^` read the characters as bytes, also for a
declared `^WideString`: ASTStrElemTkOf had no arm for a cast.

Left, all rare: pointers to the sized booleans (`p^` would lose that it is a
boolean), PText, PGuid, PVarRec, PMethod, PClass, PInterface, UCS4String,
TBoundArray, TVarData, TMemoryManager. `var p: TInterfacedObject` alone, with
nothing else that needs the heap unit, is an unknown type.

Test: test_system_handle_date_and_pointer_type_names.
