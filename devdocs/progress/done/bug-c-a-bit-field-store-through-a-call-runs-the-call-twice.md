---
title: "C: a bit-field store through a call ran the call twice; a compound one cleared its neighbours"
status: done
owner: claude-dupwt
area: c-frontend
created: 2026-12-12
summary: "FIXED 2026-12-12. A bit-field store is a read-modify-write of its storage unit, and the IR re-walks a shared node per use, so `pop ()->a = 0` called pop() for the load, again for the store (and a third time for the value). The plain assignment arm now lowers the unit address once through IRLowerDestAddress (a call parked in a temp) and passes it to IRLowerBitFieldStore. Separately, IRLowerCompoundAssign (side-effecting `lv OP= rhs`, and ++/-- on such an lvalue) loaded and stored a bit-field as its whole declared type, clearing the neighbouring fields; it now reads and stores through the bit-field helpers. Found by stage 2: every pxx-built gcc ICEd in pass_expand on any function with a by-value aggregate parameter (haifa-sched.cc cond_clobbered_p(rtx_insn *, HARD_REG_SET), config/i386/i386.cc), from cfgexpand.cc:7120 `TREE_ADDRESSABLE (marked_parms.pop ()) = 0`. Test test/c_bit_field_store_through_a_call_runs_it_once.c (gcc and new: calls=7 n=1; frozen: calls=11 n=-3 and wrong fields)."
---

# A bit-field store through a call ran the call twice

```c
struct B { unsigned a : 1; unsigned b : 1; unsigned c : 30; };
pop ()->a = 0;      /* pop() ran twice: the load and the store */
pop ()->c += 3;     /* the whole 32-bit unit stored: a and b cleared */
```

In gcc, `cfgexpand.cc:7120` pops each by-value aggregate parameter it marked
addressable and clears the flag. Popping twice per element ran off the vector
and crashed pass_expand. cc1 and cc1plus were both affected, because
cfgexpand is shared. Repro:

```c
typedef struct { unsigned long elts[2]; } HS;
_Bool f (struct I *insn, HS set_regs);   /* any loop that reads set_regs */
```
