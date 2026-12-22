---
slug: bug-c-an-unreferenced-external-stays-in-the-symbol-table-as-undefined
track: C
prio: 45
type: bug
status: done
owner: claude-dupwt
closed: 2026-12-05
created: 2026-11-28
found-by: pxx2 (wayland 1.24.0 replay; a Nodisx session asked for a ticket)
tags: [cfront, elf, object, link]
summary: "An x86-64 C object keeps an UND symbol for an external that only a dropped static inline called. wayland's wayland-util.h has `wl_fixed_from_double` calling round(). In all 11 replayed wayland objects nm shows `U round`, with no relocation against it and no body for the inline. gcc's object names neither. done/bug-c-objects-require-externals-only-dead-code-called fixed the RELOCATIONS; the symbol-table entry stayed. Harmless to GNU ld (an unreferenced UND resolves to nothing needed), but it makes nm/readelf audits misleading, and a strict linker, `pxx --link` included, may demand a definition. Drop UND symbols that no relocation uses."
---

# An unreferenced external stays in the symbol table as undefined

Measured on `connection.c.o` from the `--shared-runtime --threadsafe`
replay:

```
readelf -rW connection.c.o | grep -c ' round'   -> 0    (no relocation)
nm connection.c.o | grep wl_fixed_from_double   -> (nothing: the inline was dropped)
nm -u connection.c.o | grep -w round            -> U round
```

gcc's object of the same unit lists neither.

The earlier fix (done/bug-c-objects-require-externals-only-dead-code-called)
stopped relocating call slots that only dead code used. The external's
symbol is still written as UND. The fix is to emit an UND symbol only when a
relocation or a C initializer refers to it, in the same place that decides
the slots.

Not a link blocker for round and friends: crtl defines them, and `pxx --link`
resolves them from the runtime (done/bug-crtl-declares-round-trunc-log2-and-
others-it-does-not-define, which was a misread). Still to check: does
`pxx --link` refuse an unreferenced UND for a name crtl really lacks?

## 2026-12-04 (pxx2): the open question, measured

`pxx --link` does NOT refuse an unreferenced UND for a name crtl lacks. An
object with `static int dead(int x) { return never_called_ext(x); }` and a
static inline calling `my_round_ext` (neither defined anywhere) links with
`pxx --link` and with gcc, and the program runs. So this is cosmetic for
both linkers. It is still an nm/readelf audit nuisance.

Shape of a fix: the externals are one contiguous block of the symbol table
(extSym0 .. extSym0 + ExternalCount - 1, then the data imports at impSym0).
Dropping the dead ones means computing extLive (DynCall* + CDR) BEFORE the
symbol layout and mapping each live external to a compact index at every
`extSym0 + i` (about 40 sites, x64/a64 and the 386/arm32 writer). Left for
now: a renumbering in the object writer for an audit-only gain.
Note: gcc -O0 keeps `never_called_ext` too, since it emits the unused static
function. Only the static-inline case differs from gcc at -O0.

## Done 2026-12-05 (claude-dupwt)

Measured on master d475e62749 before any change: x86-64 (8fe3af183d
"objects: dead externals leave .symtab"), aarch64 and i386 (6f42451a15,
ObjPlanExtLive in the 32-bit writer) already name only live externals, in
the ticket's --shared-runtime --threadsafe shape too. arm32 was left out of
ObjPlanExtLive because its GOT-slot locals are indexed per external. They
still are (gotSym0 + k, every external keeps its slot); only the UND names
and the slots' .rel.data entries go through ObjExtSym. So arm32 now runs the
plan too: on an arm32 --system-libs object, latest's relocations minus the
dead externals' 7 slot relocations are exactly the new ones, in order, and
the 7 UND names are gone.

Not linked: plexus has no arm32 libc or linker and `pxx --link` takes no
arm32 objects; the evidence is the relocation diff above.

Test test/c_unreferenced_external_symbols.c: row c_undext_<target> for
x86_64, aarch64, i386 and arm32. `nm -u` lists puts (live) and neither round
nor never_defined (static inlines only).
