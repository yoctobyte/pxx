---
track: P
prio: 40
type: bug
blocked-by: []
summary: "Two routines with one name and one parameter list compile without a word and the second one wins; FPC refuses the program"
---

# A second routine with the same name and parameters is accepted

```pascal
program dup;
procedure P(x: Integer);
begin writeln('one ', x); end;
procedure P(x: Integer);
begin writeln('two ', x); end;
begin P(1); end.
```

pxx prints `two 1`. FPC: "overloaded functions have the same parameter list".

Found 2026-12-26 in the compiler itself: a new pass in `pysub.inc` got the name
of an existing one. The self-host build was green and every call of the first
ran the second; only the FPC seed build noticed.

## Wanted

An error at the second body, in Pascal source, when the first has a body too and
neither is `external`, `weak` or from another unit. C keeps its own rules.

## Gate

The program above is refused; a forward declaration followed by its body, an
interface declaration followed by its implementation, and overloads by type or
count still compile. Self-host fixedpoint.
