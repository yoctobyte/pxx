---
summary: "two classes with a nested type of one name: bodies and constructor calls went to the wrong one"
type: bug
prio: 65
track: P
---

# Two classes with a nested type of one name

**Status: fixed 2026-12-25 (dupwt).** Found compiling fpc's fgl.pp, whose lists
all declare `type TFPGListEnumeratorSpec = specialize TFPGListEnumerator<T>;`.

- The method bodies of such a nested specialization were written `TSpec.M` and
  all went to the first class with a TSpec: `unresolved forward` for the
  others. QualifySpecBody writes `TOuter.TSpec.M`.
- An equal specialization that exists already is reused, and was looked up by
  its short name (ParseSpecialization): another class's type of that name could
  answer.
- **Wrong code, silently, in released compilers too:** `TSpec.Create(A)` in the
  body of a generic class from a unit created another class's TSpec when this
  class's was an alias, because aliases were asked only in the unit being
  compiled. A class's own nested types and aliases now come first
  (FindUClassImpl).
