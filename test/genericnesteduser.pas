{$mode objfpc}{$H+}
unit genericnesteduser;
interface
uses genericnestedbase;
type TI = specialize TV<Integer>; TC = class A: TI; procedure Go; end;
implementation
procedure TC.Go; begin A := TI.Create; WriteLn(A.Mx(4, 7)); A.Free; end;
end.
