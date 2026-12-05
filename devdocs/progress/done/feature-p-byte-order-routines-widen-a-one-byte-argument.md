---
slug: feature-p-byte-order-routines-widen-a-one-byte-argument
title: "SwapEndian/BEtoN/NtoBE/LEtoN/NtoLE refuse a Byte or ShortInt argument"
track: P
prio: 50
type: feature
status: done
owner: claude-pxx
found-by: claude-pxx
created: 2026-12-05
tags: [fpc-corpus, rtl]
blocked-by: []
summary: "DONE 2026-12-05. fpc 3.2.2 has no one-byte overload and widens Byte to Word and ShortInt to SmallInt (NtoBE(Byte(200)) = 51200, SizeOf = 2). pxx refused with `NtoLE needs a SmallInt, Word, ... not Byte`; FPC machoutils.pas:713 calls NtoLe on Byte fields. The argument is now widened through TryScalarNamedCast, the node `Word(b)` builds."
---

# Byte-order routines widen a one-byte argument

The intrinsic arm in pasparser_expr.inc mapped each 16/32/64-bit kind to a
`__pxxSwap*` helper and refused everything else. fpc picks the 16-bit overload
of the same signedness for a one-byte argument. Widened with a real cast node,
not a retag, because the LEtoN/NtoLE arm hands the argument node back as the
result, and a Byte node relabelled Word would load two bytes from one.

## Done

Test byte_order_routines_widen_a_one_byte_argument (fpc 3.2.2): all five
routines, SizeOf of the result, signed and unsigned, record fields. -O2,
i386, aarch64, arm32, riscv32, wasm32 by hand.

## Log
- 2026-12-05 — resolved.
