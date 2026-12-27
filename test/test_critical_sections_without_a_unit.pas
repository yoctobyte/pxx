{ System has them }
program cs1;
var c: TRTLCriticalSection; n: Integer;
begin InitCriticalSection(c); EnterCriticalSection(c); EnterCriticalSection(c); Inc(n); LeaveCriticalSection(c); LeaveCriticalSection(c);
if TryEnterCriticalSection(c) <> TryEnterCriticalSection(c) then WriteLn('diff') else WriteLn('ok ', n); DoneCriticalSection(c); end.
