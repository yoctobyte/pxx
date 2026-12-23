---
track: C
type: bug
prio: 70
status: done
found: 2026-12-23
found-by: claude-dupwt
summary: "`int h = 1e3;` at file scope was 0, silently: the integer folder read a float leaf as 0."
---

# A float constant initialises an integer to zero

`int b = 2.9;`, `int h = 1e3;`, `int k = 2 * 2.9;` and the same in integer
arrays gave 0 at file scope, without a message. The integer constant folder
handed an expression to the float folder only when it compared or tested
floats (CConstTestsFloat); now it does for any float outside an integer cast.

Fixed with it, all in constant expressions:
- `(int) -2.9` was 0: the operand test did not look past the sign.
- `(char) 300` stayed 300, and `(char) 65.5` was 0: a cast to plain char was
  not converted. Its signedness is the target's (CPlainCharSigned).
- `__builtin_sqrt`, floor, ceil, trunc, round, fmax and fmin (and their f
  forms) of constants were refused in an initialiser. They are folded now, the
  square root in integers and correctly rounded: 1500 random values, double
  and float, equal the sqrt instruction's.

Not done: the l forms of those; fabsl is folded as a double.

Tests: c_float_constants_into_integers, c_casts_in_constants,
c_math_builtins_in_constants, c_math_builtins_in_integer_constants.
