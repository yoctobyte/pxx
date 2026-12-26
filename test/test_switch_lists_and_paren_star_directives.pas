{ (*$ifdef*), {$R-,I-}, {$Q+,R+}. }
(*$mode objfpc*)(*$H+*)
{$R-,I-,Q-}
(*$define FOO*)
(*$ifdef BAR*) this is not Pascal (*$endif*)
var f: file; t: Text; i, n: Integer; b: Byte; s: string;
begin
  Assign(f, 'nosuch.f'); Reset(f, 1); WriteLn(IOResult);
  Assign(t, 'nosuch.f'); Reset(t); WriteLn(IOResult);
  {$ifdef FOO} WriteLn('foo'); (*$else*) WriteLn('no foo'); {$endif}
  s := '(*$ifdef X*)'; WriteLn(s); (* plain {$ifdef X} *) (*$ifndef FOO*) WriteLn('bad'); (*$endif*)
  i := 300; b := i; WriteLn(b);
  {$ifopt I-} WriteLn('I off'); {$endif}
  {$Q+,R+} {$ifopt R+} WriteLn('R on'); {$endif} {$ifopt Q+} WriteLn('Q on'); {$endif}
  {$R-,Q-,I+} {$ifopt R+} WriteLn('R on'); {$endif} {$ifopt I+} WriteLn('I on'); {$endif}
  n := 0; for i := 1 TO 3 do Inc(n, i SHL 1); WriteLn(n);
end.
