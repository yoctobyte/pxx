---
summary: "Delphi's `reference to function(...)` types and anonymous function values are not implemented: unknown type (reference)"
type: feature
prio: 40
track: P
---

    type TPred<T> = reference to function(const x: T): Boolean;
    f := function(const x: Integer): Boolean begin Result := x > n; end;

Neither the type nor the expression parses. fpc 3.2.2 has neither, so tests need
a hand-made expectation. A value is a counted closure: the captured variables
move to a heap frame that the enclosing routine and all its anonymous routines
share. A plain routine or method assigned to such a variable is wrapped.
TFunc<T>, TProc<T>, TPredicate<T> of SysUtils depend on this.
