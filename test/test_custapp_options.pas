{ CheckOptions, GetOptionValue, log }
{$mode objfpc}{$H+}
uses Classes, SysUtils, CustApp;
type TA = class(TCustomApplication) protected procedure DoRun; override; procedure DoLog(E: TEventType; const M: string); override; end;
var P: TStringList; n: Integer = 0;
procedure TA.DoLog(E: TEventType; const M: string); begin WriteLn('log ', Ord(E), ' ', M); end;
procedure TA.DoRun; begin Inc(n); WriteLn('run ', n); if n = 2 then Terminate; end;
var A: TA;
var e: TStringList;
begin P := TStringList.Create; A := TA.Create(nil); A.Title := 'ti'; WriteLn(A.Title, A.Terminated, A.OptionChar, A.CaseSensitiveOptions, A.StopOnException, A.ConsoleApplication, A.ExceptionExitCode);
 A.CaseSensitiveOptions := False; 
 A.Log(etError, 'msg'); A.Log(etInfo, 'n %d', [5]); A.EventLogFilter := [etError]; A.Log(etInfo, 'no'); A.Log(etError, 'yes'); A.Initialize; A.Run; WriteLn(A.Terminated); e := TStringList.Create; A.GetEnvironmentList(e); WriteLn(e.Count > 0, e.Values['HOME'] = A.EnvironmentVariable['HOME']); A.GetEnvironmentList(e, True); WriteLn(e.IndexOf('HOME') >= 0); WriteLn(ExtractFileName(A.ExeName) <> '', A.Location = ExtractFilePath(A.ExeName), CustomApplication = nil); A.Free; end.
