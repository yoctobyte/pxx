{ syncobjs API shape, and that the lock really excludes.

  The lock is recursive, as in fpc 3.2.2: TryEnter by the thread that holds it
  answers True (bug-p-entering-a-critical-section-twice-hangs). That another
  thread is kept out is tested in test_sync_objects_between_threads. }
program test_syncobjs;

uses syncobjs;

var
  cs: TCriticalSection;
begin
  cs := TCriticalSection.Create;
  cs.Enter;
  writeln(1);
  cs.Leave;
  cs.Acquire;
  if cs.TryEnter then writeln(2)
  else writeln('BUG: the holder cannot enter again');
  cs.Release;
  cs.Release;
  if cs.TryEnter then writeln(3) else writeln('BUG: TryEnter failed on a free lock');
  cs.Release;
  writeln(4);
end.
