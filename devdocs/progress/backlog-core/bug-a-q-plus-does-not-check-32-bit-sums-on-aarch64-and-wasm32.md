---
slug: bug-a-q-plus-does-not-check-32-bit-sums-on-aarch64-and-wasm32
title: "{$Q+} does not check Integer := Integer + Integer on aarch64 and wasm32"
track: A
type: bug
prio: 45
status: backlog
owner: ""
created: 2027-01-01
found-by: pxx nilpy
tags: [aarch64, wasm32, overflow-checks, silent-wrong-answer]
blocked-by: []
summary: "With {$Q+}, c := c + d of two Integers past 2147483647 gives -2147483648 on aarch64 and wasm32. x86-64, i386, arm32, riscv32 and xtensa raise."
---

```pascal
{$Q+}
var c, d: Integer;
begin c := High(Integer); d := 1; c := c + d; writeln(c); end.
```

aarch64 and wasm32 print -2147483648. The sum is widened to Int64, so the
64-bit check behind the addition does not fire; the other backends check again
where the value goes into the narrower variable ("a Q-tagged binop feeding a
NARROWER slot", e.g. ir_codegen_xtensa.inc). Those two have no such check.
