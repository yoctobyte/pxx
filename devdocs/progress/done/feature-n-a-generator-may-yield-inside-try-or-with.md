---
slug: feature-n-a-generator-may-yield-inside-try-or-with
title: "yield inside try or with in a generator is refused"
track: N
type: feature
prio: 65
status: done
owner: ""
created: 2026-12-23
found-by: pxx-nilpy
tags: [nilpy, generator, exceptions, with]
blocked-by: []
summary: "`def lines(p): with open(p) as f: for l in f: yield l` stops with `stackless generator: yield only allowed at top level or inside for/while/if/case`. So does any yield in a try. contextlib.contextmanager needs it, and generator.close()/throw() running the finally blocks."
---

# `yield` inside `try` or `with`

The step function cannot jump into a protected region, so SLCheckEligible
refuses it. Plan: in SLLower, flatten an AN_TRY_* that holds a yield. Every
yield-free piece of its body gets a small try of its own that saves the exception
and leaves; the handlers and the finally run after it, on the re-raised one. A
return, break or continue out of the region runs the finally blocks first.
Closing a suspended generator resumes it with GeneratorExit.

## Fixed

SLLowerTry and its two halves in pasparser_stmt.inc. No finally suite is cloned:
a return, break or continue is a number the suite's tail jumps on.
generator.close(), .throw() and contextlib.contextmanager came with it.
Not done: a generator that yields while it is closed by its last reference
going away is dropped silently, where CPython prints "generator ignored
GeneratorExit".

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
