---
title: "C: `&(T){..}` followed by more members in a struct-array initialiser broke the parse, then the init"
status: done
owner: claude-dupwt
prio: 70
area: cfront
---

i915's power-well tables (intel_display_power_map.c) are struct arrays whose
elements start with `.instances = &I915_PW_INSTANCES(...)`, the address of a
compound literal, followed by `.ops = ...`. Found in the GPU-driver census
(feature-nodisx-linux-gpu-drivers-built-by-pxx).

1. CInitSkipScalar, which skips a value in the count pass, balanced
   parentheses and brackets but not braces. It stopped at the literal's
   closing brace, and `.ops` was then read as a new element: "expected C
   expression". A brace inside a scalar value (a compound literal or a
   statement expression) now nests.
2. With the parse fixed, the program crashed. CInitLocalAggregate, which
   builds the literal, restarts the shared init path at depth 0. It restored
   the depth afterwards but not the frames it had overwritten, so `.ops` was
   stored through a wrong path. The frames are now snapshotted and restored,
   as CInitPeekElemTk already did.

Test row c_clnext26 checks the members around the literal, against gcc. It
does not read the literal's CONTENTS: a hosted file-scope compound literal
still lives in main's frame, a separate open bug
(backlog-core/bug-c-a-file-scope-compound-literal-in-an-initialiser-lives-in-mains-frame).
