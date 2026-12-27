---
summary: "a plain routine or a method assigned to a `reference to` variable is refused"
type: feature
prio: 30
track: P
---

    type TP = reference to procedure;
    p := Plain;  p := Obj.Go;  Run(Plain);  x := f;   { f: reference to function }

The first three need an object that holds the address (Delphi wraps them), the
last a call without parentheses inside an expression. The type of a captured
variable may not be local to the routine either. fpc 3.2.2 has none of it.
