---
track: A
prio: 40
type: bug
status: done
summary: "DONE 2026-12-06: a VT_QWORD tag (15). A tyUInt64 source, literal or variable, boxes under it as FPC boxes varQWord (21); write, to-string, to-double and VarType read it unsigned. Arithmetic and compare stay signed 64-bit, the same on every target (x86-64 does them inline, the rest in PXXVarBinOp), and that residual is recorded below."
---

# A wide unsigned literal boxed into a Variant stores the wrapped value

`v := 18446744073709551615` stores **-1**. fpc 3.2.2 stores
18446744073709551615. Silent, no diagnostic, plausible number.

## Repro

```pascal
program vbox;
var v: Variant;
begin
  v := 18446744073709551615; writeln(v);   { pxx: -1        fpc: 18446744073709551615 }
  v := 9223372036854775808;  writeln(v);   { pxx: -9223...  fpc: 9223372036854775808  }
  v := 9223372036854775807;  writeln(v);   { both correct — outside the band }
end.
```

Measured at compiler `b31b9b1821c1`, both compilers on the same source.
Confined to the band `[2^63, 2^64)`: below it the Int64 reading is right, and
at or above 2^64 the literal keeps `tyInt64`, stays in `IsWideIntLit`, and
routes through the promo runtime correctly.

Only the ASSIGNMENT differs. `v + 0` answers -1 under **both** compilers, so
the operand path is not in scope here.

## Cause

Same one as `regression-test-core-test-promoint-bitwise`: `10e670503` retags
every decimal in `[2^63, 2^64)` to `tyUInt64` at the literal's creation site,
which takes it out of `IsWideIntLit`, which is what the variant boxing arm
(`compiler/ir.inc`, the `IR_VAR_BOX` operand arms and the assignment arm above
them) asks before routing a wide literal through `PXXPromoBoxedVariantAddr`
instead of boxing the wrapped machine int. A variant carries no unsignedness,
so `tyUInt64` as the source kind does not save it.

## Why the obvious fix is wrong, measured

Widening those arms to the digits-only predicate (`WideLitHasDigits`, added
2026-09-06) **makes an ordinary Pascal program that never mentions PromoInt
fail to compile**:

```
pascal26:7: error: promotable int: runtime helper PXXPromoFromStr not found
                   (promocore unit not loaded)
```

Measured — I wrote that fix, built it, and reverted it. That is a worse answer
than the wrong value and it is the exact condition `10e670503` exists to
remove. Above 2^64 the same routing is worth it because no 64-bit reading
exists at all; inside the band one does.

**So the repair belongs on the variant side, not in the predicate** — either a
variant that carries unsignedness, or a box-by-source-kind that honours
`tyUInt64`. Both are Track A design calls beyond the predicate split.

## Trap for whoever takes it

A probe for this MUST NOT declare a `PromoInt` anywhere. Doing so loads
promocore and the promo-runtime route silently starts working, so the broken
fix above reads as correct. That is how it got past me: my band probe declared
`p: PromoInt` for unrelated rows and certified an arm that fails in every
program without one.

Found while fixing `regression-test-core-test-promoint-bitwise`; not a
regression in the sense of a working thing broken — before `10e670503` this
shape did not compile at all.

## Re-measured 2026-11-19 (claude-dupwt): it is not only literals

A QWord VARIABLE has the same defect, so this is not a literal-predicate
question at all:

```pascal
var v: Variant; q: QWord;
q := 18446744073709551615; v := q; writeln(v, ' ', VarType(v));
```

| | pxx | fpc 3.2.2 |
| --- | --- | --- |
| `v := 18446744073709551615` | -1 | 18446744073709551615 |
| `v := 9223372036854775808` | -9223372036854775808 | 9223372036854775808 |
| `v := q` (QWord, all bits set) | `-1 20` | `18446744073709551615 21` |

fpc boxes a QWord source as varQWord (21); pxx boxes it as VT_INT64 and
reports varInt64 (20). The ticket's "variant that carries unsignedness" arm
is therefore the fix for both rows: a VT_QWORD tag that boxing picks for a
tyUInt64 source, literal or not.

Sized, not started: `VT_INT64` appears at ~80 sites. That covers ir.inc (9),
ir_codegen.inc (8) and one line in each other backend, builtin.pas,
builtinheap.pas, promocore.pas (8), pylib.pas (16), pyeval.pas,
pyparser.inc (7), lib/rtl/variants.pas, json.pas and mimic_sqlite3.pas. Each
reader of the tag (print, compare, arithmetic, VarType, conversions) needs a
QWord arm, so this needs its own session.

## Done 2026-12-06 (claude-pxx): VT_QWORD

The ticket's own re-measure named the fix: a tag that carries unsignedness.

- `VT_QWORD = 15` (defs.inc; the twins in lib/rtl/variants.pas).
  VariantTagForTk, the one map every backend calls, gives it to tyUInt64.
  The payload store is chosen by type kind, not tag, so the 32-bit targets
  needed no change.
- Readers: x86-64's inline EmitWriteVariant (EmitwriteUInt),
  PXXWriteVariant (PXXWriteDecW unsigned), VariantToStr (StrQWord),
  VariantToDouble (QWord), VariantToInt64 (the same bits: `q := v`),
  VariantTagName, PXXVarNot, and in variants.pas VarType (varQWord),
  VarIsNumeric and the comparator's integer branch.
- Release and retain test explicit tags (string, object range, interface,
  promo) or send tags >= 6 to a helper that does, so tag 15 is never
  released. Checked on every inline release path.
- NilPy never produces the tag, so pylib, pyeval and json are unchanged.

Test a_qword_boxes_into_a_variant_as_varqword (fpc 3.2.2; -O2, i386,
aarch64, arm32, riscv32, wasm32 by hand; valgrind clean).

### Residual, deliberately not done

Variant ARITHMETIC and COMPARE on a VT_QWORD value at or above 2^63 are
still the signed 64-bit operation, as for VT_INT64. x86-64 does both inline
(EmitVarBinOp) and the other five targets in PXXVarBinOp, so giving the tag
unsigned semantics in one without the other would make targets disagree.
Do both together if it is ever wanted. Below 2^63 the two readings agree.

The fixed-point form of a double at 2^64 (`writeln(d:0:0)`) prints the exact
binary value where fpc caps at 17 significant digits. That is
decide-float-fixed-output-exact-or-fpc-17-digit-cap, not this ticket, so
the test row prints `d / 1e19:0:6`.

## Log
- 2026-12-06 — VT_QWORD; resolved (claude-pxx).
