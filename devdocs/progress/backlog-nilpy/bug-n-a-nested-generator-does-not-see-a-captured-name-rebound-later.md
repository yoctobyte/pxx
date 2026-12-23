---
track: N
prio: 30
type: bug
status: backlog
owner: ""
---

# A nested generator does not see a captured name rebound later

    def f():
        k = 5
        def g():
            while True: yield k
        it = g()
        k = 50
        return next(it)        # 50 in CPython, 5 here

A plain nested def reads such a name through a cell (`PyPromoteCellSym`); a
generator copies its captures when it is made (`PyMarkGeneratorProc`,
`ProcGenParamCnt`). The copy should be of the cell. A generator expression that
`PySubGenExprs` turned into a nested generator behaves the same.
