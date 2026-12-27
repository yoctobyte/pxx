---
summary: "`external 'wasm' name 'memory.grow'` became an import from libwasm.so, so wasm32 programs that grow memory did not start"
type: bug
prio: 80
track: P
---

Found by pxx-nilpy: wasmtime said `unknown import: libwasm.so::memory.grow`.

The rule that turns `external 'c'` into the library a linker takes behind `-l`
was applied on wasm32 too, where the name after `external` is a module name.
It is skipped for that target now.

Checked by the existing wasm32 rows of `test_cross_signal_runtime_predicate`
and `test_an_exception_survives_one_caught_in_a_finally`.
