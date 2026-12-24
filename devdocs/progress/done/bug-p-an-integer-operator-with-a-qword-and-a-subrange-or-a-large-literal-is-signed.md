---
slug: bug-p-an-integer-operator-with-a-qword-and-a-subrange-or-a-large-literal-is-signed
track: P
prio: 75
type: bug
status: done
created: 2026-12-24
owner: claude-dupwt
summary: "q div a (a: 1..10) divided signed; q * 4294967295 printed negative"
---

# An integer operator with a QWord and a subrange or a large literal is signed

Silent wrong values on every target, found by running 16 operators over every
pair of 14 scalar types (variables, literals, function results, conditions; 744
programs) against fpc:

- `q div a` with `a: 1..10`: a subrange that starts at 0 or above is unsigned
  beside a QWord, but only its signed storage was seen, so `High(QWord) div a`
  was 0. Variables and record fields.
- `q * 4294967295` and `w * 4294967295` (LongWord) were negative: the literal is
  a LongWord, and was an Int64.
- `q and l` (Int64) is a QWord.
- and/or/xor of two signed operands of at most 32 bits is a LongInt, not an
  Int64: it chose the Int64 overload, SizeOf said 8, and --strict-fpc shifted
  it at 64 bits.
- `SizeOf(x shr 1)` did not parse.

Shifts stay wider than fpc's in the default mode, as decided; with --strict-fpc
the matrix has no differences left except `q - 9000000000`, `q or 9000000000`,
where fpc turns a QWord into an Int64.

Left: an array element and a function result of a subrange type do not carry
the bounds, so `q div ar[1]` still divides signed.

Test: test_integer_operator_result_types.
