---
slug: feature-b-fileexists-and-directoryexists-take-followlink
title: "FileExists / DirectoryExists have no FollowLink parameter"
track: B
prio: 50
type: feature
status: done
owner: claude-pxx
found-by: claude-pxx
created: 2026-12-05
tags: [rtl, sysutils, fpc-corpus]
blocked-by: []
summary: "DONE 2026-12-05. fpc 3.2.2's FileExists and DirectoryExists take `FollowLink: Boolean = True`; FPC finput.pas calls FileExists(name, false), and cfileutl + options stopped there. Both now take it, with fpc's unix rule: when the name resolves to nothing, a symlink there still counts (so a dangling link is True for both with False), and FileExists('') is False."
---

# FileExists / DirectoryExists take FollowLink

fpc 3.2.2 (rtl/objpas/sysutils/filutilh.inc:200,
rtl/unix/sysutils.pp:659) declares both with `FollowLink: Boolean = True`.
pxx's took one argument, so FPC finput.pas's `fileexists(filename, false)`
was "no overload of fileexists" in cfileutl and options.

## Done

lib/rtl/sysutils.pas: both take the parameter with its default. False
follows fpc's unix rule exactly, quirk included: only when the name
resolves to nothing is an lstat asked whether a symlink is there, so a
dangling link is True for FileExists AND DirectoryExists, while a link to
a directory stays False for FileExists. An empty name is False, as fpc
checks before calling access().

Test fileexists_followlink (fpc 3.2.2) over a fixture the Makefile row
builds: file, directory, a link to each, a dangling link, an absent name,
''. -O2, i386, aarch64, arm32, riscv32 by hand. On wasm32 every answer is
False for the plain file too, because the run gets no preopened directory
for the fixture; that is the harness, not this.

## Log
- 2026-12-05 — resolved.
