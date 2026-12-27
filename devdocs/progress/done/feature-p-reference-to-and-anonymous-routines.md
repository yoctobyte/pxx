---
summary: "Delphi's `reference to` types and anonymous routines"
type: feature
prio: 40
track: P
---

# Delphi's `reference to` types and anonymous routines

**Status: fixed 2026-12-27 (dupwt).** Rewritten in the token stream before parsing (pasparser_anon.inc): the type
becomes an interface with Invoke, the routine a class, the variables it names
fields of a counted object that the routine around it uses too. SysUtils has
TProc, TFunc and TPredicate, Generics.Defaults takes TComparison.
Open, in feature-p-a-routine-as-a-reference-to-value: a plain routine or method
assigned to such a variable, and `f` without parentheses as a call inside an
expression. Refused by name: a var parameter, a captured variable of a type
local to the routine. A name inside `with` that is also a captured variable is
taken for the variable.
