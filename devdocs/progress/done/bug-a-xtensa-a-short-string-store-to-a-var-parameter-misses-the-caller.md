---
slug: bug-a-xtensa-a-short-string-store-to-a-var-parameter-misses-the-caller
track: A
prio: 70
type: bug
status: done
created: 2026-12-30
summary: "xtensa: `s := 'abc'` on a `var s: string[N]` or ShortString parameter wrote over the pointer in the callee's frame; the caller's string did not change."
---

# xtensa: a short string stored to a var parameter

The store took the parameter's own slot as the destination instead of the address in it. riscv32
had the same fault and was repaired earlier. In pin v457 and all earlier ones.

Test: `test/test_var_short_string_parameters.pas`, six targets.
