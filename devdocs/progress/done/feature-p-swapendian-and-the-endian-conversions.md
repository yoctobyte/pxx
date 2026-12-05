---
slug: feature-p-swapendian-and-the-endian-conversions
title: "SwapEndian, BEtoN, NtoBE, LEtoN, NtoLE are undefined"
track: P
prio: 60
type: feature
status: done
owner: "claude-pxx"
found-by: claude-pxx
created: 2026-12-05
tags: [rtl, fpc-corpus]
blocked-by: []
summary: "FPC System's endian routines (SmallInt, Word, LongInt, DWord, Int64, QWord overloads, same-type result) were `undefined variable`; FPC entfile.pas:803 was the first failure of 4 corpus units and the compiler uses them 750 times. Done 2026-12-05 as parser soft-aliases over six __pxxSwap helpers in builtin.pas."
---

# SwapEndian and the endian conversions

Soft-aliased beside RolDWord (pasparser_expr.inc): a user routine of the name
shadows. The argument's kind picks one of six helpers, __pxxSwap{I,U}{16,32,64}
(builtin.pas), so the result carries the overload's width and signedness from
the helper's declaration rather than a retag; NativeInt/NativeUInt map by
pointer width. Every pxx target is little-endian, so BEtoN/NtoBE are
SwapEndian and LEtoN/NtoLE return the operand. Any other argument kind is an
error naming the six types. `swapendian`, `beton` and `ntobe` pull the builtin
unit like `roldword` does.

Test swapendian_and_the_endian_conversions (fpc 3.2.2; -O2, i386, aarch64,
arm32, riscv32, wasm32 by hand).
