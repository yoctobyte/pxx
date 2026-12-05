---
slug: bug-a-three-wide-payload-unicodestring-paths-are-wrong
title: "Under PXX_WIDE_PAYLOAD: `w := pwc` has Length 0, `AnsiString(w)` does not narrow, and a UnicodeString assignment traps on wasm32"
track: A
prio: 55
type: bug
status: backlog
owner: ""
found-by: claude-pxx
created: 2026-12-05
tags: [unicodestring, wide-payload, wasm32]
blocked-by: []
summary: "Three silent or fatal wrongs found while testing PUnicodeChar, all with plain PWideChar too, all pre-existing on master f9fc3c3477, x86-64 unless noted: (1) `w := q` with q: PWideChar over 'hi!' gives Length(w) = 0 while w[1]/w[3] read correctly (fpc 3); (2) `AnsiString(w)` copies the UTF-16 bytes (`6 a#0b#0c#0` for 'abc', fpc `3 abc`); (3) on wasm32, `w := 'ab'` traps (`unreachable`) before any output -- a program that only declares the UnicodeString runs."
---

# Three wide-payload UnicodeString paths are wrong

Found 2026-12-05 while testing PUnicodeChar (which now IS PWideChar). Every
case below behaves the same with plain `PWideChar`, so none comes from that
change. fpc 3.2.2 is the oracle.

```pascal
program ws;
{$mode objfpc}{$H+}
{$define PXX_WIDE_PAYLOAD}
var a: array[0..3] of WideChar; q: PWideChar; w: UnicodeString; s: AnsiString;
begin
  a[0] := 'h'; a[1] := 'i'; a[2] := '!'; a[3] := #0;
  q := @a[0];
  w := q;
  writeln(Length(w));                  { fpc 3      pxx 0 }
  writeln(Ord(w[1]), ' ', Ord(w[3]));  { fpc 104 33 pxx 104 33 }
  s := AnsiString(w);
  writeln(Length(s), ' ', s);          { fpc 3 hi!  pxx 0 }
  w := 'abc';
  s := AnsiString(w);
  writeln(Length(s), ' ', s);          { fpc 3 abc  pxx 6 a#0b#0c#0 }
end.
```

1. **PWideChar -> UnicodeString leaves the length header at 0.** The
   characters are copied (indexing reads them), and Length says 0.
2. **`AnsiString(w)` reinterprets instead of narrowing.** The cast keeps the
   UTF-16 payload and only relabels it, so every second byte is #0. The
   implicit direction (`s := w`) was not measured.
3. **wasm32: a UnicodeString assignment traps.**
   `{$define PXX_WIDE_PAYLOAD} var w: UnicodeString; begin writeln(1);
   w := 'ab'; writeln(Length(w)) end.` dies with `wasm trap: unreachable`
   and prints nothing (not even the `1`); without the assignment it runs.
   x86-64, i386, aarch64, arm32 and riscv32 run the same program.

Not covered by chore-a-decide-whether-widestring-can-come-out-from-behind-pxx-wide-payload,
which is about the define's default, not these paths. (1) and (2) are what a
caller hits first when bridging fpc widestr.pas-style code.
