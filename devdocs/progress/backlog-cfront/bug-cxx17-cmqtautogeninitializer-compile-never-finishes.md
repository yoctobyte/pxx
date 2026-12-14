---
title: "C++17: cmake's cmQtAutoGenInitializer.cxx compiles without end"
status: open
owner: claude-dupwt
created: 2026-12-14
area: cxx17-frontend
summary: "Once the unit has no front-end error, pxx runs for an hour or more at 100% CPU, on the frozen compiler as well as dev. The cause is not found yet."
---

# Symptom

`Source/cmQtAutoGenInitializer.cxx`, the unit cut off after `GetMocVersion`
(line 2215), runs at 100% CPU for more than 20 minutes. The whole unit ran
for over an hour. The frozen `latest` compiler hangs the same way (killed
after 300 s) when line 2204's `RunSingleCommand ({ path, "--version" }, ...)`
is replaced by a plain test. So this is not the braced-list fix, which only
removed the ambiguity error that had been stopping the unit at 2204.

# What is known

- Each piece compiles in seconds with only its headers: `parseMocVersion`
  plus `GetMocVersion`, with `cmQtAutoGen.h`, `cmSystemTools.h` and `<sstream>`.
- Bisecting by top-level block, every prefix that ended in a front-end error
  finished in about 17 s. It hangs only when the unit compiles without
  errors, so the loop is in a later phase (deferred instantiation or the
  emitter), set off by something in lines 1-2174.
- gdb cannot attach (yama ptrace_scope); run pxx under gdb as a child. The
  backtrace has no symbols.

# Next

Prefixes of the unit, each with its last block fixed so it compiles cleanly,
with a timeout: find the first block that makes it hang. The repro files are
`$S/cmk/q3.cxx`, `q9.cxx` and `bis.py` in the dupwt scratchpad.
