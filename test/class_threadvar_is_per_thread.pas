{ `class threadvar` in a class and in a record: one slot per type, per
  thread. A child thread writes its own values and the main thread's stay
  put; a method reads the slot bare and through the type name; a plain
  `class var` beside it is still shared. Output is fpc 3.2.2's.
  feature-p-class-threadvar-in-a-class-or-record-body }
program class_threadvar_is_per_thread;
{$mode objfpc}
{$modeswitch advancedrecords}
uses {$ifdef unix}cthreads,{$endif} sysutils;

type
  TCounter = class
  public class threadvar
    Hits, Depth: LongInt;
  public class var
    Shared: LongInt;
    class procedure Bump; static;
  end;

  TRecTls = record
  public class threadvar
    Tag: Int64;
  end;

class procedure TCounter.Bump;
begin
  Inc(Hits);
  Depth := Hits * 10;
  Inc(TCounter.Shared);
end;

var
  done: PRTLEvent;
  childHits, childDepth: LongInt;
  childTag: Int64;

function Worker(p: Pointer): PtrInt;
begin
  { a new thread starts from zero, whatever main wrote }
  writeln('child start: ', TCounter.Hits, ' ', TRecTls.Tag);
  TCounter.Bump; TCounter.Bump; TCounter.Bump;
  TRecTls.Tag := -7;
  childHits := TCounter.Hits;
  childDepth := TCounter.Depth;
  childTag := TRecTls.Tag;
  RTLEventSetEvent(done);
  Result := 0;
end;

var id: TThreadID;
begin
  TCounter.Hits := 100;
  TRecTls.Tag := 1 shl 40;
  TCounter.Bump;
  done := RTLEventCreate;
  id := BeginThread(@Worker, nil);
  RTLEventWaitFor(done);
  WaitForThreadTerminate(id, 0);
  writeln('child: ', childHits, ' ', childDepth, ' ', childTag);
  writeln('main: ', TCounter.Hits, ' ', TCounter.Depth, ' ', TRecTls.Tag);
  writeln('shared: ', TCounter.Shared);
  RTLEventDestroy(done);
end.
