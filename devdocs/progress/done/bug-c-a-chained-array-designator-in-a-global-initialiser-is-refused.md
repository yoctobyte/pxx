---
title: "C: a chained array designator `[i][j] = v` in a static initialiser was refused, and an unsized outer dimension was mis-sized"
status: done
owner: claude-dupwt
prio: 75
area: cfront
---

amdgpu's mmhub client-id tables (gmc_v9_0.c and the seven mmhub_v*.c files)
are `static const char *ids[][2] = { [0][0] = "MP0", ..., [30][1] = "..." }`.
Found in the GPU-driver census (feature-nodisx-linux-gpu-drivers-built-by-pxx).

Two defects, both in the GLOBAL initialiser path (locals already worked):

1. CInitWalkArray read one `[k] =` and no chain, so `[0][0] =` was
   "expected C expression". It now walks the designated sub-array. After the
   designated element it carries on positionally through the rest of that
   sub-array (C 6.7.9p17: `[2][0] = 9, 10` puts 10 in [2][1]), and it hands
   back at the sub-array's end or at the next designator or closing brace.
   `[i].field = v` reuses the record walker's chain descent.
2. The unsized outer dimension was the number of top-level groups:
   `{ [5][1] = "b" }` sized 2 rows where gcc has 6. The mmhub tables got 21
   rows instead of 31, so rows 21-30 were written PAST THE END. That was a
   silent out-of-bounds write hosted and a refusal under --freestanding.
   CBraceOuterDimCountAt now counts in leaf units: a scalar fills one leaf, a
   braced value one sub-aggregate, and a designator chain moves the cursor.
   The outer count is ceil(highest leaf / row size). A shape it does not
   understand (a `.field` designator, an index that does not fold) falls back
   to the old count. Seven sizing probes match gcc, including brace
   elision (`{"a"}, {"b","c"}, "d"` = 3 rows) and `{0}`.

Test row c_chaindes26 covers 2-D and 3-D chains, an unsized outer dimension,
positional continuation, `[i].field`, a chain inside a struct member, int and
pointer elements, and a --freestanding object build. Expected output is gcc's.
