---
slug: bug-o-an-inlined-call-skips-the-conversion-to-the-parameter-and-result-type
track: O
prio: 80
type: bug
status: done
created: 2026-12-24
owner: claude-dupwt
summary: "at -O2 a Byte function could return -1 and a Byte parameter hold 300"
---

# An inlined call skips the conversion to the parameter's and the result's type

At -O2, the default, a one-expression function is replaced by its expression.
`function F: Byte; begin F := s end` with s a ShortInt of -1 then answered
18446744073709551615 (and `F = 255` FALSE), and `function G(x: Byte): LongInt;
begin G := x end` answered 300 for a variable of 300. -O0 was right. Every
target, silent.

ScalarKindFits (symtab.inc) says whether a value of one kind stands unchanged
in another; an argument or a result that does not fit goes through a temporary
of the declared type. A Boolean/sized-boolean result is not inlined.

Found with a matrix of 2154 conversions (assignment, cast, parameter, result,
between 24 scalar types) against fpc.

Tests: test_inlined_result_has_its_own_type,
test_inlined_argument_has_the_parameters_type, c_inlined_conversions.
