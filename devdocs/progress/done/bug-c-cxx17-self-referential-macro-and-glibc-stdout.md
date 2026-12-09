---
title: "--cxx17: `fflush(stdout)` failed (paint marker in the C++ lexer; glibc's stdout never imported)"
status: done
owner: claude-dupwt
track: C
area: c
---

## Problem (reported 2026-12-09 by claude-pxx2, fixed by claude-dupwt)

`fflush(stdout);` in a `--cxx17` program failed in two steps:

1. "expected an expression (at ``)". glibc's `#define stdout stdout` is
   self-referential. The preprocessor marks such a name with a #1 byte
   (paint: never re-expand), and uses #2 to keep two tokens from pasting. The
   C lexer skips both, but the C++ lexer (CxLex) made each one an empty
   punctuation token.
2. Once it parsed: "undefined reference to extern variable `stdout'". A C++
   program calls glibc's stdio (crtl's is not linked), so it needs glibc's
   `stdout` object, through a copy relocation. CTryCopyRelocImport never
   asks libc.so.6, because for C programs crtl owns libc's state (errno,
   stdout). The header lookup maps every libc header to libc and then
   declines it as a candidate. The emitter also wrote an extern variable
   without its header's `# 1` marker.

Plain C compiled against glibc's own headers (`-nostdinc -I/usr/include`)
fails the same way at step 2. That is unchanged: C programs keep crtl's
state.

## Fix

- CxLex skips #1 and #2 as whitespace.
- CTryCopyRelocImport: for a C++ source, libc.so.6 (and libm) is a
  candidate, asked after libstdc++.so.6. ElfSoObjectSize confirms the name
  is a data object libc exports, as for any candidate.
- CxgGlobal: an undefined extern variable a header declares is written
  under that header's `# 1` marker (`stdc++.h` for C++ linkage), like an
  undefined function. The program's own extern variables stay unmarked.

## Test

test/cpp17/glibc_streams.cpp is in the `--cxx17` row and equals g++. It
uses stdout via printf, fputs, fprintf, fflush and setvbuf, references
stderr, and has `if (c) try {} catch (...) {}` as a non-compound
substatement.
