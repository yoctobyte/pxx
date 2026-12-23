---
track: A
prio: 40
type: bug
blocked-by: []
summary: "pxx refuses a parameter whose name is a builtin type identifier: `function f(v: Double; single: Boolean)` fails with `untyped parameter requires var, const, or out`. fpc 3.2.2 accepts it, because Single is an identifier that the parameter shadows, not a reserved word. Found writing cxx_abi_bridge.inc (the parameter was renamed isFloat there)."
status: backlog
owner: unassigned
created: 2026-12-09
---

# A parameter named like a builtin type is refused

    program t;
    function f(v: Double; single: Boolean): Integer;
    begin if single then f := 1 else f := 0; end;
    begin WriteLn(f(1.0, True)); end.

fpc 3.2.2 compiles and prints 1. pxx stops at line 2:

    error: untyped parameter requires var, const, or out
      near: f ( v : Double ; >>> single : Boolean

The parameter-list parser seems to take `single` as the start of a type and the declaration as untyped. `Single`, `Double`, `Integer` and the rest are predeclared identifiers in the system unit, not reserved words, so a local or a parameter may shadow them.

Not checked: other builtin type names (`integer`, `real`, `string` is reserved anyway) and whether locals have the same problem.

## 2026-12-23 (pxx2): where it comes from

The builtin type names lex as type-keyword tokens (empty SVal), not tkIdent,
so IsDeclNameTok (pasparser_name.inc) refuses them in a parameter list. Only
widening IsDeclNameTok is not enough: inside the body `single` would still
lex as the type, so `if single then` parses as a type. The fix is in the
lexer (these names as tkIdent, the type resolved by lookup, as Read/Write
and the sys* spellings already went), which touches every type-name site of
the Pascal parser. Not taken in a quick pass.
