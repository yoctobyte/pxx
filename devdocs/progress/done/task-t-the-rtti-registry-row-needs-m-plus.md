---
summary: "test-core's rgn_reader26 row expected GetClass to find a class without published members; since 3c0db8bb16 an unmarked class has those only under $M+, as in fpc"
type: task
prio: 20
track: T
status: done
---
# The registry row needs $M+

typinfo.GetClass (pxx's own) lists classes with published members. The row's class had none any more. It says {$M+} now.
