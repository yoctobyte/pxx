---
summary: "RolByte/RorByte/RolWord/RorWord, PopCnt, IndexChar, GetMemory/FreeMemory, StrPas, ExitProc and separators without SysUtils"
type: feature
prio: 40
track: P
---

# System names that were missing

**Status: done 2026-12-25 (dupwt).** Added to the ambient builtin unit:
RolByte, RorByte, RolWord, RorWord, PopCnt, IndexChar, GetMemory, FreeMemory,
StrPas, DirectorySeparator, PathSeparator, StdInputHandle and its two siblings,
UnusedHandle. RolDWord(v) and its siblings take one argument too. PathDelim,
DriveDelim and PathSep are in SysUtils. IncMonth's count defaults to 1.

ExitProc works as in fpc: the chain runs on a normal end and on Halt, before
the units' finalizations, each procedure taken off before it is called.

Still missing in System: IsMultiThread, GetHeapStatus without SysUtils,
GetCurrentThreadId, TextRec, FileMode and the other file names without a unit,
InitProc, ErrorProc, argc/argv/envp, HInstance, IsLibrary, IsConsole.
SwapEndian of an untyped constant swaps 32 bits; fpc takes the smallest type.
