---
summary: "`rec + 5` with only a record + record operator used the 5 as if it were the record"
type: bug
prio: 65
track: P
---

# `rec + 5` with only a record + record operator used the 5 as if it were the record

**Status: fixed 2026-12-24 (dupwt).** With `operator +(a, b: TP)` and `operator :=(a: LongInt): TP` the 5 was handed
over raw: a wrong sum, no diagnostic. It is converted first, on either side and in
comparisons (OpConvertOperands).

Test: test_record_operator_converts_a_scalar_operand.
