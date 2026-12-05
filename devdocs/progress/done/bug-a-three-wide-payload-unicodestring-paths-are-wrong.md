---
slug: bug-a-three-wide-payload-unicodestring-paths-are-wrong
title: "Under PXX_WIDE_PAYLOAD: `w := pwc` has Length 0, `AnsiString(w)` does not narrow, and a UnicodeString assignment traps on wasm32"
track: A
prio: 55
type: bug
status: done
owner: ""
found-by: claude-pxx
created: 2026-12-05
tags: [unicodestring, wide-payload, wasm32]
blocked-by: []
summary: "DONE 2026-12-06, all three. (1) PXXWideFromPWChar built its result with the unit's NARROW SetLength and indexing, so Length read 1 (not 0 as filed, once the assignment reached it): now PXXWideAlloc plus a raw UTF-16 copy, and the assignment wraps a PWideChar source as it already wrapped a PChar. (2) A string cast between widths now converts through IRStrWidthConv, the assignment's own conversion. (3) The wasm32 managed-string store refused a Pointer-typed handle (every runtime width helper is declared `: Pointer`); it joins the managed arm under the same move/retain rule."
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

## Done 2026-12-06

1. **`w := q`.** The assignment arm in ir.inc now wraps a PWideChar source with
   WrapPWideCharToWideStr, the wide twin of the PChar wrap beside it. That
   alone gave Length 1, which exposed the helper: PXXWideFromPWChar used
   SetLength and string indexing, which in builtinwide are the NARROW
   operations, so 'hi!' became three bytes. It now allocates with
   PXXWideAlloc and copies the UTF-16 units raw.
2. **`AnsiString(w)`.** The AN_PTR_CAST string arm converts when the cast's
   width differs from its operand's, through IRStrWidthConv, the conversion
   `s := w` already uses. A PWideChar operand is made a wide string first.
3. **wasm32 trap.** The gap report named it: `value of type Pointer assigned
   to a managed string`, in main and in PXXWideFromPWChar, UTF8Decode and
   UTF8Encode. Every runtime width helper returns `: Pointer`, and the wasm
   managed store had arms only for char, frozen and managed values. A
   Pointer value now joins the managed arm: a call result is moved, anything
   else retained, as on the register backends (IRNodeOwnsManagedStr).

Test wide_payload_pwidechar_and_narrowing_cast (fpc 3.2.2), on x86-64 and
wasm32 in the row; -O2, i386, aarch64, arm32 and riscv32 by hand. Valgrind
clean. RSS flat over a million `w := q; s := AnsiString(w)` on x86-64
(392 kB) and on wasm32 (+0.6 MB against a 1-iteration run under wasmtime).

## Log
- 2026-12-05 — filed (claude-pxx).
- 2026-12-06 — all three fixed; resolved (claude-pxx).
