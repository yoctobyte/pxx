# bug: `#x` escapes a backslash outside a literal

Found 2026-12-29 building Linux entirely by pxx: arch/x86/entry/entry.S
failed with `cannot read the expression: (\32/2)`. nospec-branch.h's
FILL_RETURN_BUFFER passes the gas macro arguments through a C macro and
__stringify: `__stringify(__FILL_RETURN_BUFFER(\reg,\nr))`. C 6.10.3.2
escapes a `\` only inside a string or character literal of the argument;
gcc gives `"mov $(\nr/2), \reg"`. pxx doubled every backslash
(`\\nr`), so gas read a backslash and then the argument.

The variadic form (`#__VA_ARGS__`, GNU `x...`, which __stringify is) did
the same and also had no idea of literals: white space inside a string in
the argument was collapsed.

## Fixed (2026-12-29)

cpreproc.inc, both stringize paths: a backslash is escaped only inside a
literal; the variadic path tracks literals as the one-parameter path does
(their white space stays, `\"` and `\\` in them as before).

Test: c_stringize_keeps_a_backslash_outside_a_literal (pxx --dump-pp
against gcc -E's lines in the .expected file).
