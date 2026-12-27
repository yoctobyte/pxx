---
summary: "TRTLCriticalSection, InitCriticalSection and TTextRec are known only with SyncObjs or not at all; in fpc they are in System"
type: feature
prio: 35
track: P
---

Stops advancedipc and streamio of fcl-base. Critical sections need no
--threadsafe to compile; without threads they may do nothing.
