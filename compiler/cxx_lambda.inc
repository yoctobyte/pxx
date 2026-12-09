{ cxx_lambda.inc -- C++17 lambdas for the --cxx17 frontend: closure classes,
  captures, and building the closure object (workstream C, claude-pxx2).
  The hooks are called from cxx_sema.inc and cxx_emit.inc (workstream A);
  these are their stubs until the lowering lands. }

{ sema's cnkLambda: the closure class's members from the captures, the
  operator() body analysed, CtNType[n] the closure type }
procedure CxsLambda(n: Integer);
begin
  CxsError(n, 'lambdas are not supported yet');
end;

{ an id in a closure's operator() body naming the enclosing function's local
  d: rewrite node n into the capture's member access }
procedure CxsLambdaCapture(n, d: Integer);
begin
end;

{ a `this` in a closure's operator() body: True when n was rewritten to the
  captured enclosing object (CtNIVal[n] = 1 marks the closure's own) }
function CxsLambdaThis(n: Integer): Boolean;
begin
  Result := False;
end;

{ an implicit member access inside a closure's operator() body: an analysed
  node of the enclosing object's this-pointer type (the captured this) }
function CxsLambdaOuterThis(tok: Integer): Integer;
begin
  CxsError(-1, 'lambdas are not supported yet');
  Result := -1;
end;

{ the closure object of cnkLambda n, built into a full-expression temp }
function CxgLambda(n: Integer): AnsiString;
begin
  Result := '0';
end;

{ an expression that builds the closure of cnkLambda n at addr, in place }
function CxgLambdaInto(n: Integer; const addr: AnsiString): AnsiString;
begin
  Result := '0';
end;
