---
track: P
prio: 55
type: bug
blocked-by: []
summary: "`var v: specialize TArray<TE>;` (and Delphi's `var v: TArray<TE>;`) fails with `unknown type: TE` for ANY program-declared TE -- enum, record, set, subrange, dynamic array -- and the diagnostic names compiler/builtin/sysgenerics.pas line 47 (TArray's declaration), not the program line. The same specialization in a TYPE section works (`TEA = specialize TArray<TE>; var v: TEA;`). Builtin types (LongInt, String) work in both. Measured 2026-12-08 on master; it is tarrconstr5's wall at line 100."
status: backlog
owner: ""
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
