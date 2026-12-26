---
summary: "q^[1].K through a pointer to an array of record pointers needs a caret"
type: bug
prio: 30
track: P
---

# `q^[1].K` with `q: ^TL`, `TL = array of PRec`, needs the caret written

`q^[1]^.K` works, and so does `a[1].K` for an array variable or field. Through
a pointer to an array type the element's own pointee record is not recorded
(`DerefPtrArrayElemPtr` gives depth 1 and no record), so the implicit
dereference has nothing to go by and the compiler refuses. `q[1].K` and
`q[1]^.K` (mode delphi) are refused for the same reason.

Also open in TypInfo: `PPropInfo^.PropType`.

Done 2026-12-26: test_implicit_dereference_of_array_elements.
