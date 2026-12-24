---
slug: bug-p-the-choice-between-two-overloads-differs-from-fpc
track: P
prio: 60
type: bug
status: done
created: 2026-12-24
owner: claude-dupwt
summary: "which overload a call binds, compared with fpc over pairs of parameter types"
---

# The choice between two overloads differs from fpc

A differential matrix (every pair of 24 parameter types, about 70 kinds of
argument, free routines, methods, constructors) found calls that silently bound
the wrong routine: an integer went to an enumeration's overload and the other
way round, `P(-1)` and `P(by + 1)` went to a dynamic ARRAY's, `nil` to an
integer's. `P(x: Pointer)`/`P(x: PChar)` and two enumerations of one width were
ONE signature, the later body replacing the first.

- RankPascalCall and friends (symtab.inc) rank the candidates as fpc does
  (counts per conversion level), for Pascal only. Integer widths keep the
  documented signedness-first choice; `--strict-overload-width` is fpc's.
- An enumeration and `Pointer` are part of a parameter's identity
  (ProcParamAliasIdx, ALIAS_ENUM / ALIAS_UNTYPED_PTR), recorded by class,
  record and interface declarations as well (ParamSigAlias), as are distinct
  types. An interface slot looks for the very same types first.
- `P([])` finds an array parameter.
- A PChar argument is converted for a string parameter of a method too, and for
  a `string[N]` one, which used to receive the raw pointer.

Left: Single against Double for constants and `sg * 2`, `[]` against a set.

Tests: test_overload_choice_matrix, test_method_overload_param_identity,
test_pchar_argument_to_string_params; the published compiler fails all three.
