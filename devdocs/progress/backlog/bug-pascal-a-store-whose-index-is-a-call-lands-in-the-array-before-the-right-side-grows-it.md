---
slug: bug-pascal-a-store-whose-index-is-a-call-lands-in-the-array-before-the-right-side-grows-it
track: P
prio: 50
type: bug
status: backlog
created: 2026-12-27
owner: unassigned
summary: "A[Idx(2)] := Grow(...), Grow reallocating A: FPC 3.2.2 stores into the old array (the value is lost), pascal26 into the new one"
---

# A store whose index is a call, the right side growing the array

    var A, B: array of Integer;
    function Idx(i: Integer): Integer; begin Result := i; end;
    function Grow(v: Integer): Integer;
    var C: array of Integer;
    begin
      SetLength(C, 1000); SetLength(A, Length(A) * 64); SetLength(B, 1000);
      C[0] := 1; Result := v;
    end;
    ...
    SetLength(A, 4); SetLength(B, 4); A[2] := 0;
    A[Idx(2)] := Grow(A[Idx(2)] + 7);
    writeln(A[2]);   { fpc -O1: 0 (the store went to the freed array); pascal26: 7 }

With a constant index both print 7 (FPC then takes the address after the
call). FPC 3.2.2 is the oracle, but its answer here is a use-after-free,
so matching it is no improvement; the question is whether pascal26 should
keep its order (an owner/Pascal-lane call). Whatever is decided, the
compiler's own source must not depend on it: the one such site in the
C++ front end (CxsPrepClass, base types) went through locals on
2026-12-27, which made an FPC-built pxx disagree with the self-built one on
llvm AttributorAttributes.cpp (ticket
bug-cxx17-fpc-built-and-self-built-pxx-disagree-on-attributorattributes, done).
A forwardlint-style check for `X[f(...)] := g(...)` with X a growable
global would keep it out.
