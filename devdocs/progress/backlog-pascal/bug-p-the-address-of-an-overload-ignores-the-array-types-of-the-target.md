---
summary: "p := @F with two overloads F(TMatrix) and F(TVector) takes the first declared, whatever array type the parameter of p's type has"
type: bug
prio: 35
track: P
---

Found while fixing bug-p-overloads-over-two-array-types-of-one-element-are-one-routine.

    procedure F(a: T3); overload;  procedure F(a: TVec); overload;
    var p: procedure(a: TVec);
    p := @F; p(v);      { runs F(T3); fpc runs F(TVec) }

A procedural type's signature row has no ProcParamArrAi, and the choice behind @
compares element kinds only.
