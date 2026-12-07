{ FPC's RTLEvent family: an auto-reset event a worker thread sets and the
  creating thread waits for. A set before the wait is latched, a reset clears
  it, one wait consumes one set, and the timed wait returns when its timeout
  passes without a set. Output is fpc 3.2.2's.
  feature-b-the-rtlevent-family-is-absent-from-the-threading-rtl }
program rtlevent_signals_across_threads;
{$mode objfpc}
uses {$ifdef unix}cthreads,{$endif} sysutils;
var ev, back: PRTLEvent; shared, i: longint; t0: QWord; id: TThreadID;

function Worker(p: pointer): ptrint;
var k: longint;
begin
  for k := 1 to 5 do
  begin
    RTLEventWaitFor(ev);           { wait for the main thread's go }
    shared := shared * 2;
    RTLEventSetEvent(back);        { hand it back }
  end;
  Result := 0;
end;

begin
  ev := RTLEventCreate;
  back := RTLEventCreate;
  shared := 1;
  id := BeginThread(@Worker, nil);
  for i := 1 to 5 do
  begin
    RTLEventSetEvent(ev);
    RTLEventWaitFor(back);
    writeln('round ', i, ': ', shared);
  end;
  WaitForThreadTerminate(id, 0);

  RTLEventSetEvent(ev);            { latched: the wait returns at once }
  t0 := GetTickCount64;
  RTLEventWaitFor(ev, 2000);
  writeln('latched wait fast: ', GetTickCount64 - t0 < 1000);

  RTLEventSetEvent(ev);
  RTLEventResetEvent(ev);          { cleared: the timed wait times out }
  t0 := GetTickCount64;
  RTLEventWaitFor(ev, 200);
  writeln('reset wait timed out: ', GetTickCount64 - t0 >= 150);

  RTLEventSetEvent(ev);
  RTLEventWaitFor(ev, 2000);       { consumes the set }
  t0 := GetTickCount64;
  RTLEventWaitFor(ev, 200);        { auto-reset: nothing left }
  writeln('auto reset: ', GetTickCount64 - t0 >= 150);

  RTLEventDestroy(back);
  RTLEventDestroy(ev);
  writeln('done');
end.
