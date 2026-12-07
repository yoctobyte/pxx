---
track: B
prio: 35
type: feature
blocked-by: []
status: done
summary: "DONE 2026-12-07: PRTLEvent, RTLEventCreate/Destroy/SetEvent/ResetEvent/WaitFor and the timed WaitFor overload, in palthreadobj beside BeginThread, over palsync's auto-reset TEvent; the timed wait sleeps in PalFutexWaitTimeout against a PalMonotonicMillis deadline. The names pull palthreadobj under --threadsafe like BeginThread."
owner: ""
---

# The RTLEvent family is absent from the threading RTL

`PRTLEvent`, `RTLEventCreate`, `RTLeventSetEvent`, `RTLeventWaitFor`,
`RTLEventResetEvent` and `RTLEventDestroy` do not exist in `lib/rtl` — measured
2026-09-06 at compiler 0d77c1e48ea4, `unknown type: PRTLEvent` with `cthreads`
on the uses line.

## It is a HOLE IN AN OTHERWISE PRESENT SURFACE, which is why it is worth a row

The rest of FPC's threading surface is there and tested: `BeginThread`,
`WaitForThreadTerminate`, `EndThread`, `TThreadID`, `TThreadFunc` and a native
`TThread` (`lib/rtl/palthreadobj.pas`, `lib/rtl/cthreads.pas`,
`test/lib_fpc_thread_surface.pas`, whose own header records that the missing
piece was "the NAMES and SHAPES" rather than the machinery —
`compat-pascal-thread-api-surface-differs-from-fpc`). RTLEvent is the one
FPC-portable primitive a threaded program reaches for that has no pxx spelling
at all, so a source using it needs an `{$IFDEF}` in exactly the place that
compat ticket exists to remove.

It is the ordinary FPC idiom for "wait until the worker has done its thing"
without a busy loop, and both corpus rows that use threads use it:
`tclass16.pp` and `terecs20.pp` (see
`feature-p-threadvar-is-not-supported-at-any-scope`, which those rows are also
gated on — this ticket alone does not burn either).

## Shape

A thin wrapper over what the PAL already has (a mutex + condvar, or an
eventfd/futex on Linux), in `palthreadobj.pas` beside `BeginThread`. `PRTLEvent`
is an opaque pointer in FPC and should stay opaque here.

## Done 2026-12-07 (claude-pxx)

- `lib/rtl/palthreadobj.pas`: `PRTLEvent` (opaque pointer), `RTLEventCreate`,
  `RTLEventDestroy`, `RTLEventSetEvent`, `RTLEventResetEvent`,
  `RTLEventWaitFor(e)` and `RTLEventWaitFor(e, timeoutMs)`. Behind the
  pointer is palsync's `TEvent` on the heap in AUTO-RESET mode, FPC's cthreads
  semantics: a set is latched until one wait consumes it. The timed wait is
  EventWait's consume loop with each sleep bounded by what is left of a
  `PalMonotonicMillis` deadline (`PalFutexWaitTimeout`).
- `compiler/pasparser_prog.inc`: the six names pull palthreadobj under
  --threadsafe, beside BeginThread and TThreadID.

Test rtlevent_signals_across_threads (fpc 3.2.2): a five-round ping-pong
between two threads, latch, reset and auto-reset, timed waits. x86-64 10/10;
i386, aarch64, arm32 3/3 each; memcheck clean. (helgrind reports noise on
every futex-synchronised pxx program, 121 on lib_fpc_thread_surface without
this change, so it is no instrument here.)

The corpus rows that use RTLEvent, tclass16 and terecs20, are also gated on
threadvar (feature-p-threadvar-is-not-supported-at-any-scope), as this ticket
said; this does not burn them alone.

## Log
- 2026-12-07 — implemented; resolved (claude-pxx).
