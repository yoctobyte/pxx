{ An old-style object's constructor is a Boolean: True unless the body ran
  `Fail` (FPC cmsgs.pas:124). It was compiled as a procedure, so
  `ok := o.Init(4)` stored the RECEIVER (the Delphi record-constructor value)
  and `if o.Init(7)` read a leftover register -- FALSE where fpc says TRUE --
  and `fail` was an undefined variable. Output is fpc 3.2.2's, at -O0 and -O2.
  feature-p-legacy-value-object-types }
program object_constructor_result_and_fail;
type
  TObj = object
    v: longint;
    constructor Init(n: longint);
    constructor Plain;
    destructor Done;
  end;
constructor TObj.Init(n: longint);
begin
  v := n;
  if n < 0 then
    fail;
  v := n * 10;
end;
constructor TObj.Plain; begin v := 1; end;
destructor TObj.Done; begin end;
var o: TObj; ok: boolean;
begin
  ok := o.Init(4); writeln(ok, ' ', o.v);
  ok := o.Init(-1); writeln(ok, ' ', o.v);
  o.Init(3); writeln(o.v);
  if not o.Init(-9) then writeln('failed ', o.v);
  writeln(o.Plain, ' ', o.v);
  o.Done;
end.
