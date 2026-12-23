---
slug: bug-n-an-exception-that-leaves-a-for-over-a-generator-does-not-close-it
title: "An exception that leaves a for over a generator does not close it"
track: N
type: bug
prio: 40
status: done
owner: ""
created: 2026-12-23
found-by: pxx-nilpy
tags: [nilpy, generator, exceptions, leak]
blocked-by: []
summary: "`for v in g(): raise X` in an ordinary def leaves g's instance alone: its finally never runs and the instance leaks. The same when g itself raises outside any try (about 2 objects per pass). Inside a generator's own try it is closed (SLCloseLoops)."
---

# An exception that leaves a `for` over a generator does not close it

The for-in desugar tears the instance down after the loop, by falling out of it
or by `break` or `return`. An exception skips that. The routine's cleanup pad
(PyTakeCleanupPad) releases the locals; it could close the `$slgen.` instances
too, with GenSlCloseAndFree, guarded by nil as SLCloseInner does. A handler in
the same routine needs it at its entry.

## Fixed

The description above was wrong: the for-in desugar does wrap the loop in a
try/finally. What went wrong was inside it.

- `finally` re-raised whatever the global exception slots held. A suite that
  raised and caught something of its own (closing a generator raises
  GeneratorExit) left them empty, and the program died with "Unhandled
  exception". Pascal had the same fault, and so had a bare `raise;` after a
  nested try in a handler. The exception is now kept in two locals and put back
  with the new op IR_EXC_PARK, on every target.
- An exception that the finally suite replaced or swallowed was never released
  (Nil Python only fixed; Pascal still leaks the object when a finally suite
  raises a new one).
- A generator that an exception leaves saves its locals again, so its teardown
  releases what it holds instead of what it held at the last yield.
- An exception raised by a finally suite during `close()` now reaches the caller.
- A cursor finalized while an exception passes keeps that exception in flight.

Commit: PENDING-COMMIT

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
