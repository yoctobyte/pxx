{ OnException, StopOnException }
{$mode objfpc}{$H+}
uses Classes, SysUtils, CustApp;
type TA = class(TCustomApplication) protected procedure DoRun; override; procedure H(Sender: TObject; E: Exception); end;
var n: Integer;
procedure TA.H(Sender: TObject; E: Exception); begin WriteLn('H ', E.Message, Sender = Self); if n = 2 then begin OnException := nil; StopOnException := True; ExceptionExitCode := 7; end; end;
procedure TA.DoRun; begin Inc(n); WriteLn('run', n); raise Exception.Create('bad' + IntToStr(n)); end;
var A: TA;
begin A := TA.Create(nil); A.OnException := @A.H; A.Run; WriteLn(n, ExitCode); A.Terminate(3); WriteLn(ExitCode); ExitCode := 0; A.Free; end.
