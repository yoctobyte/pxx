---
summary: "TRec<T> = record Next: TArray<TRec<T>>; end is refused: unknown type TRec$Integer; `array of TRec<T>` works"
type: bug
prio: 25
track: P
---

Found while fixing bug-p-a-generic-class-cannot-hold-a-generic-of-itself. A class
is declared ahead of the specialization that takes it; a record has no forward
declaration. TArray<X> of the record being declared could become `array of X`.
