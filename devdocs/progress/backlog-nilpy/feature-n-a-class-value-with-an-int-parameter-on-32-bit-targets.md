---
summary: "On 32-bit targets, constructing through a class VALUE refuses a constructor with a parameter annotated int"
type: feature
track: N
blocked-by: []
prio: 20
status: backlog
---

# A class value whose constructor takes `n: int`, on 32-bit targets

    class W:
        def __init__(self, f, n: int = 5): ...
    d = {"k": W}
    d["k"]("a")

works on x86-64 and aarch64. On i386, arm32 and riscv32 it raises
"cannot construct W through a class VALUE: its constructor takes 13 at
position 2, which this path cannot marshal". Without the annotation it works.

PyClassRefNewV (pyeval.pas) hands such arguments over as machine words
(PyCtorCallP); an Int64 takes two words there, and how they are placed differs
per target. A wrapper made by the compiler, as for methods called on an untyped
receiver, would need no such knowledge. Loud, so not urgent.
