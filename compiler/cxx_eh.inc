{ ============================================================================
  cxx_eh.inc -- exceptions for the C++17 frontend (workstream C)

  The emitter (cxx_emit.inc) calls these hooks; this file lowers them onto
  lib/cxxrt (setjmp-based, contract in lib/cxxrt/pxx_cxxrt.h).

  Hooks, as the emitter uses them:
    CxgEhEnabled          false: no registration, destructors stay direct calls
    CxgEhRegister(d)      a local d with a destructor was just constructed
    CxgEhPopLine(d)       its cleanup line at scope exit ('' = direct dtor call)
    CxgEhLeaveTo(mark)    an early exit (return/break/continue) to cleanup depth
                          mark: the try_leave lines ('' = none)
    CxgEhTry(n)           a cnkTry statement (B = body, kids = cnkHandler)
    CxgEhThrow(n)         a cnkThrow expression (A = operand, -1 = rethrow)
    CxgEhFuncEnter/Leave  per-function state

  Useful emitter pieces: CxgLine, CxgExpr, CxgStmt, CxgNewTemp, CxgDtorCall
  (cls, addr), CxgTypeinfo(cls) (writes a class's type_info, returns its
  symbol), CxbTypeinfoSymbol(t) + CxgStdExtern for non-class types.

  Until C lands it: stubs.  EH is off, try runs its body, throw crashes.
  ============================================================================ }

procedure CxgEhRegister(d: Integer);
begin
end;

function CxgEhPopLine(d: Integer): AnsiString;
begin
  Result := '';
end;

function CxgEhLeaveTo(mark: Integer): AnsiString;
begin
  Result := '';
end;

procedure CxgEhTry(n: Integer);
begin
  CxgStmt(CtNB[n]);
end;

function CxgEhThrow(n: Integer): AnsiString;
begin
  Result := '(*(volatile int *)0 = 0)';   { no runtime yet: stop hard }
end;

procedure CxgEhFuncEnter(f: Integer);
begin
end;

procedure CxgEhFuncLeave(f: Integer);
begin
end;
