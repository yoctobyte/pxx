program test_class_threadvar_in_a_record;
{ `class threadvar` in a record has one copy per thread, as in fpc: the thread
  starts with 0 and its 9 does not reach the main thread's 5. }
{$mode objfpc}{$modeswitch advancedrecords}
uses cthreads, classes;
type
  TRec = record public class threadvar F: LongInt; end;
  TWork = class(TThread) procedure Execute; override; end;
var
  seen: LongInt;
  t: TWork;
procedure TWork.Execute;
begin
  seen := TRec.F;
  TRec.F := 9;
end;
begin
  TRec.F := 5;
  seen := -1;
  t := TWork.Create(false);
  t.WaitFor;
  t.Free;
  writeln(seen, ' ', TRec.F);
end.
