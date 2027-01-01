---
summary: "for c in s do s := s + 'x' ran over the appended characters too, without end if nothing stopped it; sets and dynamic arrays alike"
type: bug
prio: 65
track: P
status: done
---
# for-in sees what the loop does to its string or set

`for c in s do begin write(c); s := s + 'x'; end` read `s` and its length again in every round. In
fpc the loop runs over the string or set as it was at the start, and over as many elements of a
dynamic array as it had then. Silent, on every target, in v458 and before.

The loop now runs over a copy (a string: one more reference to it) when its body calls something
or names the container. A dynamic array keeps its elements in place, as in fpc; when it gets
shorter the loop ends, where fpc reads freed memory.

Found by random control flow compared with fpc (`gflow.py`), 2027-01-01. Test:
`test_for_in_while_its_container_changes`.
