---
summary: "Pascal: a dynamic array of records that declare Initialize or Finalize is refused; fpc runs the operators in SetLength, for the elements that come and go"
type: feature
prio: 30
track: P
status: open
---
# Dynamic arrays of records with class operators

Loud. SetLength, `a := nil`, Copy, Insert, Delete and the release at scope end have to run them. BuildManagedPtrOps
(pasparser_proc.inc) does a run of elements.
