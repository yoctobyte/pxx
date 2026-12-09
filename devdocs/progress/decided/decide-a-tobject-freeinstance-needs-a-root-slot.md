---
slug: decide-a-tobject-freeinstance-needs-a-root-slot
title: "Decide: how an override of TObject.FreeInstance dispatches (36 FPC-corpus units)"
track: U
prio: 60
type: decide
status: decided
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

## Decided and built, 2026-12-10 (owner, via poke)

None of A/B/C as written. The owner's design is **extended class data**:
- **No fifth root VMT slot.** A class that overrides FreeInstance, and every
  descendant of it, carries a small block BELOW its VMT's two backlinks. Ext
  slot i sits at VMT-24-8*i, so the block grows downward and an assigned
  slot never moves.
- **Ext slot 0** holds the block's slot count. Sizing is on demand with no
  reserved slots: today it is 2 words.
- **Ext slot 1** (EXT_SLOT_FREEINSTANCE) is the effective FreeInstance, the
  class's own or the nearest ancestor's.
- **One flag:** RTTI flatCount bit 25 (RTTI_FLAT_HAS_EXT) says the block is
  there. Bits 26..31 stay free for unrelated uses.
- **Free and Destroy tails** call PXXFreeInstance (builtinheap). It reads
  [VMT-8] for the RTTI and tests bit 25. If set, it calls ext slot 1 with
  the instance; if not, it runs TObject's default (PXXFreeInstanceDefault:
  PXXClassFinalize, then FreeMem). `inherited FreeInstance` with no ancestor
  override calls that default.
- **Byte-identical without an override.** pxx generates code while parsing,
  and the runtime units come before the program, so the decision cannot be
  made by a pre-scan. Instead, meeting an override in a compile without
  dispatch sets FreeInstRestart, and the compiler runs itself once more with
  `--free-instance-dispatch`. That flag defines PXX_FREEINSTANCE, which is
  the only time builtinheap builds the two routines. A program without an
  override is unchanged byte for byte. Checked on x86-64, i386, aarch64,
  arm32, riscv32, wasm32 and xtensa posix.
- **--compact-classes and ESP:** independent of the root slots, so it works
  under --compact-classes. Only overriding classes pay (2 words each).

Test: test/freeinstance_override_dispatches_on_the_runtime_class matches
fpc 3.2.2 on x86-64, -O2, i386, aarch64, arm32, riscv32 and wasm32. Under
--compact-classes it has its own .compact.expected: Destroy through a TObject
reference is not dispatched there, and has never been, because there are no
root slots. xtensa posix under qemu could not be run: even a trivial program
dies with SIGILL there, with master's compiler too.

Not done: NewInstance (no corpus need).

Side note: pxx's `x.Free` also sets the variable to nil; FPC's does not.
