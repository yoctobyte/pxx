---
slug: feature-p-class-threadvar-in-a-class-or-record-body
title: "`class threadvar` in a class or record body is refused as if it were the plain form"
track: P
prio: 40
type: feature
blocked-by: []
status: done
owner: claude-pxx
created: 2026-12-07
summary: "DONE 2026-12-07: `class threadvar` is a class var whose slot is in the per-thread area -- ParseClassVarSection takes it beside `class var` and hands each slot to AssignThreadVarStorage, so it refuses exactly what a plain threadvar refuses. The plain form in a body stays refused, as in FPC. tclass16 and terecs20 leave pxx.skip; the conformance runner compiles FPC's `$nothread` rows with --threadsafe."
---

# The measurement

`tclass16.pp` and `terecs20.pp` (FPC's suite) compile and print `Ok` under
fpc 3.2.2. pxx refused both at the `class threadvar` line with the refusal
meant for the PLAIN form ("threadvar is not allowed in a class or record
body ... FPC rejects it here too"), which FPC does reject (tclass17,
terecs21, %FAIL rows) but only without `class`.

This was the remaining rung named in
`feature-p-threadvar-is-not-supported-at-any-scope` ("Remaining rungs: ...
`class threadvar`"); the RTLEvent rung landed in 9263821fd5.

# Done

- `compiler/pasparser_decl.inc`: ParseClassVarSection enters on `var` or
  `threadvar`; for `threadvar` each slot goes through
  `AssignThreadVarStorage`, so the per-thread area, its arch list and its
  type limits are the plain threadvar's. Both bodies' openers route
  `class threadvar` there; the class arm's allow-list after `class` names it.
  The plain-form refusals stay, at both sites.
- `tools/run_pascal_conformance.sh`: a test marked `%SKIPTARGET=$nothread`
  (FPC's mark for a test that starts threads; tclass16 and terecs20 are the
  only two) compiles with `--threadsafe`, which pxx needs to start a thread.
- `test/pascal-conformance/pxx.skip`: tclass16 and terecs20 removed; all
  four rows (tclass16, terecs20 pass; tclass17, terecs21 still refused)
  pass the runner.

Test `class_threadvar_is_per_thread` (fpc 3.2.2): a class with two class
threadvars and a class var, a record with one; a child thread starts at
zero, writes its own values, and the main thread's stay; a static class
method reads the slot bare. x86-64 5/5, i386, aarch64, arm32 match;
memcheck clean.

# Left

Managed and aggregate types (`class threadvar s: AnsiString`) are refused,
as the plain form's are: the same rung for both, in the threadvar ticket.

## Log
- 2026-12-07 -- measured, implemented, resolved (claude-pxx).
