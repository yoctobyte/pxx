---
summary: "Pascal: `const A = Word(1)` had the type of its value, so a call chose another overload; `not Byte(5)` was 250 where fpc gives -6"
type: bug
prio: 60
track: P
status: done
---
# A constant written as a cast loses its type

An untyped constant whose whole value is one cast (`Word(1)`, `Int64(1)`, `Single(0.1)`, `Char(65)`), or the name of
such a constant, has the type of the cast: for the choice of an overload, for SizeOf and for `array of const`. A
Single constant kept the Double's digits. `not` of a cast constant is the constant's complement. `Boolean(1)`,
`ByteBool(1)` and `WideChar(66)` were refused or a number as a constant.

Also in v458. Tests: `test_constants_written_as_casts`, `test_constants_written_as_casts_used`.
