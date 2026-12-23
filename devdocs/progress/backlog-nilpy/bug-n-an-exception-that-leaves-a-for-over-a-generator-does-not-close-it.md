---
slug: bug-n-an-exception-that-leaves-a-for-over-a-generator-does-not-close-it
title: "An exception that leaves a for over a generator does not close it"
track: N
type: bug
prio: 40
status: backlog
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
