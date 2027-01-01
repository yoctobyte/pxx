---
summary: "i * (w div 2), (w mod 7) > -3, (w shr 1) - 5 < 0 with w a Byte, Word or LongWord: the result counted as a QWord and never was negative"
type: bug
prio: 90
track: P
status: done
---
# div, mod and shr of unsigned operands stay unsigned

With `w: Word; i: Integer`, silently, on every target:

    writeln(i * (w div 2));            { 18446744073709551610 for -6 }
    if (w mod 7) > -3 then             { False }
    while (w shr 1) - 5 < 0 do         { never entered }
    writeln(i * (w and w2));           { a huge number }

Stored in an Integer the value was right, so only comparisons, prints, floats and calls of an
overload showed it. In fpc `div` and `mod` of operands narrower than QWord give Int64, a shift
of one gives a LongWord and so do `and`, `or` and `xor` of two; here all were QWord. Shifts are
still done at 64 bits.

`i := not (w or v)` even stored a wrong value, -65240 for 296: `not` has the width of its operand.

The other way round, `q > (i and w)` with q a QWord above 2^63 was False: `and` of a signed and
an unsigned operand was an Int64, not an Integer or LongWord.

On xtensa any comparison, `div` and `mod` of a QWord and an Int64 was unsigned; the other
targets are signed there, as fpc.

In v458 and before. Found by random expressions compared with fpc, 2027-01-01. Tests:
`test_signs_of_div_mod_and_shr`, `test_signs_of_narrow_bit_operations`,
`test_qword_against_mixed_operands`, `test_not_of_narrow_expressions`.
