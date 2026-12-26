---
summary: "The thread that holds a TCriticalSection or a TRTLCriticalSection waited for itself for ever when it entered again; TThreadList.LockList inside LockList too"
type: bug
prio: 80
track: P
---

# The thread that holds a TCriticalSection or a TRTLCriticalSection waited for itself for ever when it entered again; TThreadList.LockList inside LockList too

**Status: fixed 2026-12-25 (dupwt).** TRTLCriticalSection has an owner and a depth, as the recursive mutex of fpc. test_syncobjs and test_criticalsection had recorded the opposite; fpc 3.2.2 answers TRUE for the second TryEnter.
