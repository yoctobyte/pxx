unit lockinunit;
{$mode objfpc}
interface
type TLock = class private FL: TRTLCriticalSection; public N: Integer; constructor Create; destructor Destroy; override; procedure Bump; end;
implementation
constructor TLock.Create; begin InitCriticalSection(FL); end;
destructor TLock.Destroy; begin DoneCriticalSection(FL); inherited; end;
procedure TLock.Bump; begin EnterCriticalSection(FL); try Inc(N); finally LeaveCriticalSection(FL); end; end;
end.
