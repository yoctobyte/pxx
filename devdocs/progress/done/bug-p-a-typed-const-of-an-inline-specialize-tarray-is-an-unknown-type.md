---
track: P
prio: 40
type: bug
blocked-by: []
summary: "`const ce: specialize TArray<LongInt> = nil;` fails with `unknown type: specialize` -- even with a BUILTIN argument, so it is not the program-type placement fixed in bug-p-specialize-tarray-of-a-program-type-in-a-var-section-is-an-unknown-type. The ambient desugar sweep over the program never runs when the file has such a const: PXXDBG=p.dgen:TArray shows only the template's own sweep. Measured 2026-12-08 on master. A typed const of an inline TArray in a program with a var-section use also kills the var-section use."
status: done
owner: claude-pxx
created: 2026-12-08
---

# A typed const of an inline `specialize TArray<...>` is an unknown type

    program tc2;
    {$mode objfpc}
    const ce: specialize TArray<LongInt> = nil;
    begin writeln(Length(ce)); end.

pxx: `pascal26:3: error: unknown type: specialize`. fpc 3.2.2: `0`.

With PXXDBG=p.dgen:TArray only ONE sweep line prints (the template's own, at
sysgenerics' token range); the second sweep, which DesugarImportedDelphiGenericUses
runs over the program for an ambient template, never happens. Adding such a const
to a program that ALSO has `var v: specialize TArray<TE>` makes the var use fail
the same way, so whatever suppresses the sweep is file-wide. Not investigated
further: found while writing the test for bug-p-specialize-tarray-of-a-program-type-in-a-var-section-is-an-unknown-type,
which leaves the const out.

## Fixed 2026-12-08 (claude-pxx) -- two defects

1. **pasparser_generic.inc, FileDeclaresTemplateAhead.** `ce: specialize
   TArray<LongInt> = nil` has the token shape of a template declaration
   (`TArray<...> =`), so the program was taken to declare its own TArray and
   the ambient sweep was skipped for the WHOLE file -- every TArray use became
   `unknown type: specialize`. A candidate preceded by `:` or `specialize` is
   a use, not a declaration.
2. **pasparser_decl.inc, ParseConstSection.** pxx had no typed constant of a
   dynamic array at all: the inline form failed `expected '[' before 'of'`,
   the TArray one typed as Integer. In fpc it is an initialised writable
   variable, which pxx already has, so a unit/program-level one is handed to
   the var section by token rewrite (`const a=1; ce: T = x; b=2;` reads as
   `const a=1; var ce: T = x; const b=2;`). Routine-local ones (static in fpc),
   class consts and resourcestrings keep today's behaviour.

Tests test_typed_const_of_a_dynamic_array(_delphi): nil, `(1, 2, 3)`, a named
dyn type, specialize TArray, Delphi `TArray<T> = [1, 2]`, write-through;
.expected is fpc 3.2.2's.
