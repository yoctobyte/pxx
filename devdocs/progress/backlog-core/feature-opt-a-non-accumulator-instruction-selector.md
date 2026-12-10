---
track: O
prio: 30
type: feature
blocked-by: []
status: backlog
owner: unassigned
found: 2026-12-05
found-by: claude-pxx, measuring --regalloc and --c-inline on the Rainyday pc kernel
summary: "Code size is now limited by the accumulator-shaped x86-64 code generator, not by register allocation. Two size levers were measured on the Rainyday pc kernel and both GREW it: whole-function register residency at -O2 (--regalloc=2/4/8: 1,343,087 / 1,325,159 / 1,294,437 text bytes vs 1,286,808 without) and inlining static one-return C helpers (+3 KB). In this generator every operation goes through rax, so a resident saves about one byte per access, and an int local stored in a register costs more than in its slot (movsxd). A real allocator first needs an instruction selector that can use operands other than rax. Owner decision 2026-12-10: an optimization, for later; filed here, not scheduled."
---

# A non-accumulator instruction selector

**Owner decision, 2026-12-10 (via poke):** "The non-accumulator backend
rewrite: optimization, later. File it as a ticket for track O, with your
findings." This is that ticket. Nobody is scheduled on it.

## Why

Rainyday wants a smaller kernel: the pc kernel's text was 1.6 MB against gcc's
0.83 MB when the register allocator was revived on 2026-12-04, and the ESP32-S3
has 64 KiB of IRAM. The batch of 2026-12-05 got -O3 below -O2 on the kernel
by fixing how the existing -O3 residents are used (dead slots, a resident
pointer as a load/store base, no entry load for a local whose first access is
a store). The two bigger levers it tried both lost.

## Findings (Rainyday pc kernel, text bytes)

    -O2                              1,286,808
    -O2 --regalloc=2 / 4 / 8         1,343,087 / 1,325,159 / 1,294,437
    -O3                              1,275,971
    -O3 --regalloc=8 / 16            1,274,614 / 1,272,607

`--regalloc` was a prototype. It ran -O3's GPR residency at -O2 too, ranking
each local by its accesses over the whole body, with loop accesses counted x4,
admitting locals at a threshold N, and with no float pool. It was measured and
dropped, not shipped: a flag that loses at -O2 is not worth having.

`--c-inline` was a prototype too. It applied the Pascal inliner's shape 1 to
static C helpers with a single return. It grew the kernel by about 3 KB and
was dropped.

Full measurements are in
[[feature-opt-o3-register-pressure]] (section "2026-12-05 — whole-function
allocation measured, and not built").

## The cause

The x86-64 code generator is accumulator-shaped: an expression is evaluated
into rax, and the next operation works on rax. With that shape:

- a register-resident local saves about one byte per access over its stack
  slot, so more residents is not a size lever;
- storing an int local costs more in a register than in its slot, because of
  the `movsxd` re-extension before the move;
- -O3 wins only where its in-place operand forms (W1/W2) avoid going through
  rax.

Neither allocation nor inlining can pay off until instructions can take their
operands from where the values already live.

## What the project is

An instruction selector that is not accumulator-shaped: it chooses
instructions over IR trees with operands in any register or in memory, and is
followed by a real register allocator. This is a backend rewrite of x86-64
first; the other targets share the same accumulator shape.

## Gate

The Rainyday pc kernel text size against the table above, plus a boot. The
self-compile fixedpoint, `tools/gate.sh quick`, and the full suite before the
new selector becomes the default.
