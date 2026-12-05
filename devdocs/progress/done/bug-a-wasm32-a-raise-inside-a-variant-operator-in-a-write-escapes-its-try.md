---
slug: bug-a-wasm32-a-raise-inside-a-variant-operator-in-a-write-escapes-its-try
title: "wasm32: a raise inside a Variant operator in a write statement escapes its try"
track: A
prio: 50
type: bug
status: done
owner: claude-pxx
created: 2026-12-06
found-by: claude-pxx (testing a variant Null tag on wasm32)
blocked-by: []
summary: "FIXED 2026-12-06. On wasm32, `try writeln(v + 1) except ... end` with v = 'abc' printed the line, skipped the handler and died at exit with 'Unhandled exception'; fpc and the five other targets run the handler. The variant binop helper is called through WasmCallRtl, which adds no post-call exception check, so the pending flag was set and nothing looked at it. It now gets WasmEmitPostCall like any call, and the variant writer gets a check after it. Pre-existing on master 4ca5867fbf."
---

# wasm32: a raise inside a Variant operator in a write escapes its try

```pascal
v := 'abc';
try writeln(v + 1); except on e: Exception do writeln('caught'); end;
```

fpc 3.2.2 and x86-64, i386, aarch64, arm32, riscv32 print `caught`.
wasm32 printed an empty line, carried on past the `except`, and exited
with `Unhandled exception`. A raise from an ordinary function in the same
position (`writeln(Boom)`) was caught, and so was `s := v + 1` as an
assignment, which is why it went unseen.

## Cause

wasm has no native unwinding here: a raise sets `$exc_pending`, and every
call site checks it afterwards (WasmEmitPostCall). The variant binop
helper (PXXVarBinOpPas / PXXVarBinOp) is called through WasmCallRtl, which
adds no check, rightly for the allocators and ARC helpers that are its
other users. In an assignment the next ordinary call's check happened to
catch the pending flag; inside a write the only following call was the
writer, also unchecked, so nothing did.

## Fix

WasmEmitPostCall(WT_I32, True) after the binop helper's result (spill,
check, reload), and WasmEmitExcCheck after the variant writer call.
The other WasmCallRtl users (allocators, ARC, WASI open/close, frozen
conversions) do not raise catchable exceptions, so they stay unchecked.

Test a_raise_inside_a_variant_operator_in_a_write_is_caught (fpc 3.2.2;
x86-64 and wasm32 in the row; i386, aarch64, arm32, riscv32 by hand).
test/wasm/check_all.sh: 45 checks pass.

## Log
- 2026-12-06 — found and fixed (claude-pxx).
