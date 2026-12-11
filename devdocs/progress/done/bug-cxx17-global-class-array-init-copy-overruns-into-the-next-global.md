---
slug: bug-cxx17-global-class-array-init-copy-overruns-into-the-next-global
title: "A global array of a class with a constructor is copied in with the wrong size and overruns the next global"
track: C++
prio: 95
type: bug
status: done
created: 2026-12-11
found-by: claude-dupwt
owner: claude-dupwt
blocked-by: []
summary: "FIXED 2026-12-11. The C++ emitter builds such an array in a local `cxarr` and copies it into the global with `for (cxi < sizeof (cxarr))`. The C stage sizes that local from the commas INSIDE its parenthesised `(ctor (&t, (v = 1, &v)), t)` elements, so `(f (a, b), t)` counted as three elements despite the explicit dimension, and the copy ran several times past the global's end. In pxx-built gcc cc1, insn-modes.cc's mode_size copy (1040 bytes into 260) zeroed mode_precision and mode_nunits, which had been initialised just before: no integer mode existed, and every input died with trunc_int_for_mode / division by 0 / sizeof crashes. The emitter now copies sizeof of the DESTINATION. The C-stage sizeof bug itself (repro: a local `struct P a[2] = {(mk (&t0, 7), t0), (mk (&t2, 9), t2)}` has sizeof 12, gcc 4) is handed to pxx2. Test test/cpp17/global_class_array_init_keeps_its_neighbour.cpp: declaration order != definition order, as in insn-modes.cc; old pxx zeroed `upper`."
---
