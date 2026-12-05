---
slug: bug-p-pchar-of-a-zero-based-char-array-is-refused-as-a-char
title: "`PChar(a)` over a zero-based array of Char is refused as \"Char to PChar\""
track: P
prio: 60
type: bug
status: done
owner: "claude-pxx"
found-by: claude-pxx
created: 2026-12-05
tags: [pchar, casts, fpc-corpus]
blocked-by: []
summary: "FPC fpchash.pas:146 `b64chars := pChar(Base64Chars)` (a typed `array[0..63] of char` constant) was refused with the one-character-literal message: the array node reports its ELEMENT kind, Char. fpc gives the first element's address for a zero-based char array and refuses any other low bound. First failure of fpcp/pcp/ppu after SwapEndian. Fixed 2026-12-05."
---

# PChar of a zero-based char array

The PChar adapter (pasparser_expr.inc) now asks ASTCharArrayCap first: a
whole static Char array becomes AN_ADDR of itself when ASTCharArrayLow is 0,
and is refused otherwise ("needs a zero-based array"), matching fpc 3.2.2,
which says `Illegal type conversion: "Array[1..6] Of Char" to "PChar"`.

Test pchar_of_a_char_array (fpc 3.2.2; -O2, i386, aarch64, arm32, riscv32,
wasm32 by hand); test_pchar_of_a_one_character_literal unchanged.
