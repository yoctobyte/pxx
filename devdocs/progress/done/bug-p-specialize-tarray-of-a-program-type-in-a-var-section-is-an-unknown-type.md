---
track: P
prio: 55
type: bug
blocked-by: []
summary: "`var v: specialize TArray<TE>;` (and Delphi's `var v: TArray<TE>;`) fails with `unknown type: TE` for ANY program-declared TE -- enum, record, set, subrange, dynamic array -- and the diagnostic names compiler/builtin/sysgenerics.pas line 47 (TArray's declaration), not the program line. The same specialization in a TYPE section works (`TEA = specialize TArray<TE>; var v: TEA;`). Builtin types (LongInt, String) work in both. Measured 2026-12-08 on master; it is tarrconstr5's wall at line 100."
status: done
owner: claude-pxx
created: 2026-12-08
---

# `specialize TArray<T>` of a program type in a VAR section is an unknown type

    program sp;
    {$mode objfpc}
    type TE = (eA, eB);
    var v: specialize TArray<TE>;
    begin SetLength(v, 2); writeln(Length(v)); end.

pxx: `pascal26:47: error: unknown type: TE  in: .../builtin/sysgenerics.pas`.
fpc 3.2.2: `2`.

Works: the same specialization as a TYPE (`TEA = specialize TArray<TE>`), and
`specialize TArray<LongInt>` / `<String>` in a var section. Fails for every
program-declared argument tried: enum, record, set of enum, set of subrange,
subrange, dynamic array. Both spellings ({$mode objfpc} `specialize` and
{$mode delphi} bare `TArray<TE>`).

Two defects, probably one cause: the argument is resolved in sysgenerics'
scope (where TArray is declared) instead of the scope of the var section that
names it, and the diagnostic reports the generic's file and line instead of the
use site's. The second made tarrconstr5's skip reason point at line 47 of the
test for weeks, which is `procedure CheckSet(aActual, aExpected: array of TSet)`
-- an innocent line that happens to share the number.

Unblocks: tarrconstr5 (line 100, `sa3: specialize TArray<TSet>`; lines 106-108
use the same shape with String arrays).

## Fixed 2026-12-08 (claude-pxx)

Cause, measured with PXXDBG=p.dgen:TArray: DelphiRewriteGenericUses minted
`TArray$TE = specialize TArray<TE>` correctly, then DGenDeclAnchor -- written
for a template declared IN the file, where the sweep start sits inside a type
section -- found no type section to walk (its first token was the program's own
`type`) and fell back to the sweep start: just after the program header, ahead
of TE. The instantiation then failed inside sysgenerics, which is why the
diagnostic named that file.

Fix (pasparser_generic.inc): when that fallback lands at the sweep start and the
use sits in a later top-level var / const / threadvar section,
DGenVarSectionAnchor finds that section's keyword and the alias is declared in
front of it behind its own `type` -- `type TArray$TE = specialize TArray<TE>;
var v: TArray$TE;`, ordinary Pascal. Top level means outside parentheses (a
`var` parameter), type bodies (`class var`) and code blocks; any other answer
keeps the old placement.

Test: test/test_specialize_tarray_of_a_program_type_in_a_var_section.pas (enum,
record, set, subrange and dyn-array arguments; a second var section; a local
var; one tuple used twice), compiled in BOTH spellings by the Makefile row (the
delphi copy is made with sed); .expected is fpc 3.2.2's, identical for both.

NOT fixed here, found on the way: a TYPED CONST of an inline specialization
(`const ce: specialize TArray<LongInt> = nil;`) fails even with a builtin
argument -- bug-p-a-typed-const-of-an-inline-specialize-tarray-is-an-unknown-type.

tarrconstr5 now compiles; it runs to line 176 (`sa1 := [[]]`, bug-a-a-nested-set-literal-assigned-to-a-dynamic-array-of-sets-segfaults).
On the way there it also needed a second Phase-1 arm fixed, recorded in
bug-p-an-open-array-of-a-dynamic-array-and-an-open-array-of-its-element-are-one-signature.
