---
slug: decide-a-tobject-freeinstance-needs-a-root-slot
title: "Decide: how an override of TObject.FreeInstance dispatches (36 FPC-corpus units)"
track: U
prio: 60
type: decide
status: backlog
owner: ""
found-by: claude-pxx
created: 2026-12-05
tags: [classes, vmt, fpc-corpus]
blocked-by: []
summary: "fpc's symbase.pas:111 overrides TObject.FreeInstance (a refcounted TSymtable frees its memory only when the count reaches 0); pxx's TObject has no FreeInstance, so 36 FPC-compiler corpus units stop at `cannot override: no virtual method found in parent chain: freeinstance`. Doing it right needs a slot fixed at the ROOT, which decide-tobject-root-methods-dispatch-model capped at N=4. Recommendation: a fifth root slot emitted ONLY when the program overrides FreeInstance somewhere (pxx sees the whole program), so ordinary programs and the ESP target pay nothing."
---

# Decide: how an override of TObject.FreeInstance dispatches

## The wall

```pascal
TSymtable = class
  refcount: smallint;
  destructor destroy; override;     { exits early while refcount > 1 }
  procedure freeinstance; override; { dec(refcount); if 0 then inherited }
  function getcopy: TSymtable;      { inc(refcount); result := self }
```

`x.Free` runs Destroy and then FreeInstance, dispatched on the RUNTIME class.
pxx lowers the tail of every Free/Destroy desugar as an inline FreeMem
(ir.inc, the tkFreeMem arm with PXXClassFinalize), and TObject has no
FreeInstance at all. Corpus 2026-12-05: 36 of 169 failing units stop here
(after the cmsgs wall's 109). Only one override exists in the reachable corpus
(symbase); rgobj only mentions NewInstance in a comment.

## Why it is a decision

decide-tobject-root-methods-dispatch-model (owner, 2026-08-21) fixed the root
virtuals at N = 4 (Destroy, Equals, GetHashCode, ToString) with a
`--compact-classes` opt-out, because "memory is precious on that target". It
also rejected materialising a root virtual on first override
(pasparser_decl.inc, the Destroy/Create path) for root methods: the slot then
differs per hierarchy, and a call through a static TObject has nothing to
dispatch through. For FreeInstance that is a silent wrong answer:
`TObject(sym).Free` would free a TSymtable whose refcount is still 2.

## Options

A. **Fifth root slot, always.** +8 bytes of .data per class declared (not per
   instance). Simple; contradicts the N=4 answer.
B. **Fifth root slot only in programs that override FreeInstance**
   (RECOMMENDED). pxx compiles the whole program, so whether any class
   overrides it is known before VMTs are emitted. No override: today's layout,
   byte for byte, and the Free tail stays the inline FreeMem. An override:
   every class gets the slot (TObject's entry is the default
   finalize-then-FreeMem) and the Free tail calls through it. Under
   `--compact-classes` an override is a compile error naming the flag, like
   the other root methods.
C. **Leave it refused**, and the 36 units wait.

NewInstance is not needed by the corpus and is not proposed.
