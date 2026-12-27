---
slug: bug-cxx17-fpc-built-and-self-built-pxx-disagree-on-attributorattributes
track: C
prio: 40
type: bug
status: done
created: 2026-12-27
owner: unassigned
summary: "pxx built by FPC alone and pxx built by itself, same source (6fb9dc9da1), stop at different first errors on llvm AttributorAttributes.cpp"
---

# FPC-built and self-built pxx disagree on AttributorAttributes.cpp

Same compiler source, master 6fb9dc9da1, two binaries:

- `fpc -O1 -Tlinux -Px86_64 compiler/compiler.pas` (FPC only):
  AttributorAttributes.cpp:3308: no viable function for a call to
  `getLoopsInPreorder`.
- the usual bootstrap (FPC, then pascal26 twice, fixedpoint):
  SmallVector.h:1026: no viable function for a call to `set_size`.

Each binary gives the same answer every run, so the source means
something different under the two compilers: an evaluation-order
difference (see the memory note on `Arr[f()]` where f grows Arr: FPC and
pascal26 take the array address at different times), an uninitialised
local or global read, or a pascal26 miscompile of itself. The fixedpoint
cannot see it: both later stages are pascal26.

Neither answer is g++'s (g++ compiles the unit), so both are bugs in the
C++ front end; the point of this ticket is the divergence. Found with the
claude-cxx one.py unit runner over llvm-gxx; the bootstrap answer is the
one every corpus run sees.

Next: build both with the same debug prints at CxoResolve0's "no
viable function" and at the first CxtInstantiateClass0 calls, and diff
the traces to find the first decision that differs; then a Pascal
reduction of that function.

Found and fixed 12-27 (claude-cxx): CxsPrepClass did `CtBType[CtListAt(bl, i)] := CxsResolveT(CtBType[CtListAt(bl, i)])`. Resolving a base instantiates classes and grows CtBType; with a call in the index FPC computes the element address before the right side runs, so the store went into the freed old array and LoopInfo kept its base a template-id (CxoIsBaseOf false: getLoopsInPreorder no viable). pascal26 stores into the new array. Found by logging every CxoResolve in both builds: the first 8712 agreed, the 8713th differed. Through locals now; the FPC-only build then stops where the self-built one does. The only such site in the compiler (grep for an index with a call assigned a call). The language difference itself: ticket bug-pascal-a-store-whose-index-is-a-call-lands-in-the-array-before-the-right-side-grows-it.
