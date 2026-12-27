{$mode objfpc}{$H+}
unit genericconstuser;
interface
uses genericconstbase;
type TI = specialize TV<Integer>; TC = class A: TI; procedure Go; end;
implementation
procedure TC.Go; begin A := TI.Create; A.FC := 4; WriteLn(A.NC); A.Free; end;
end.
