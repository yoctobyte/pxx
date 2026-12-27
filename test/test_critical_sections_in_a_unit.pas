{ and SyncObjs }
{$mode objfpc}
uses lockinunit, SyncObjs, Classes;
var l: TLock; c: SyncObjs.TCriticalSection; begin l := TLock.Create; l.Bump; l.Bump; WriteLn(l.N); l.Free; c := TCriticalSection.Create; c.Enter; c.Enter; c.Leave; c.Leave; c.Free; WriteLn('done'); end.
