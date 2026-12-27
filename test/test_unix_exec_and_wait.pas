{ FpExecLP, WaitProcess }
{$mode objfpc}{$H+}
uses SysUtils, BaseUnix, Unix;
var a, b, p: cint; s: string; n: Integer; av: array[0..3] of PChar;
begin WriteLn(AssignPipe(a, b)); p := fpFork; if p = 0 then begin fpDup2(b, 1); fpClose(a); fpClose(b); FpExecLP('echo', ['one', 'two words']); fpExit(9); end;
fpClose(b); WriteLn(WaitProcess(p)); SetLength(s, 50); n := fpRead(a, s[1], 50); SetLength(s, n); Write(s); fpClose(a);
WriteLn(wExitStatus(fpSystem('exit 3')), ' ', fpSystem('true')); p := fpFork; if p = 0 then begin av[0] := 'sh'; av[1] := '-c'; av[2] := 'exit 5'; av[3] := nil; FpExecVP('sh', @av[0]); fpExit(9); end; WriteLn(WaitProcess(p));
p := fpFork; if p = 0 then begin fpKill(fpGetpid, 9); end; WriteLn(WaitProcess(p)); WriteLn(FSearch('sh', '/nope:/bin/:/usr/bin'), ' ', FSearch('nosuch', '/bin'), W_EXITCODE(2, 1), ' ', W_STOPCODE(3), WIFSTOPPED($137F)); end.
