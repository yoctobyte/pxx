{ eventlog to a file }
{$mode objfpc}{$H+}
uses Classes, SysUtils, eventlog;
type TH = class procedure M(Sender: TObject; EventType: TEventType; const Msg: string); procedure C(Sender: TObject; var Code: DWord); end;
procedure TH.M(Sender: TObject; EventType: TEventType; const Msg: string); begin WriteLn('ev ', Ord(EventType), ' ', Msg); end;
procedure TH.C(Sender: TObject; var Code: DWord); begin Code := 7; end;
var l: TEventLog; h: TH; sl: TStringList; e: TEventType;
begin
  h := TH.Create; l := TEventLog.Create(nil); WriteLn(l.TimeStampFormat, '|', l.Identification, '|', l.FileName, '|', Ord(l.LogType), l.Active, l.RaiseExceptionOnError, Ord(l.DefaultEventType), l.AppendContent, l.CustomLogType);
  l.LogType := ltFile; l.FileName := 'test_eventlog.tmp'; l.TimeStampFormat := '"T"'; l.Identification := 'myapp'; l.OnLogMessage := @h.M; l.Info('hello'); l.Error('bad %d', [5]); l.Warning('w'); l.Debug('d %s', ['x']); l.Log('plain'); l.Log(etCustom, 'cust'); l.Log(etError, 'f%d', [1]); l.Pause; l.Info('hidden'); l.Resume; l.CustomLogType := 3; l.Log(etCustom, 'c3'); WriteLn(l.Active);
  try l.FileName := 'other'; WriteLn('changed'); except on x: Exception do WriteLn(x.ClassName, ' ', x.Message); end;
  for e in TEventType do Write(l.EventTypeToString(e), ' '); WriteLn; l.Active := False; WriteLn(l.FileName);
  sl := TStringList.Create; sl.LoadFromFile(l.FileName); Write(sl.Text); l.AppendContent := True; l.Info('more'); l.Active := False; sl.LoadFromFile(l.FileName); WriteLn(sl.Count); l.AppendContent := False; l.Info('again'); l.Active := False; sl.LoadFromFile(l.FileName); WriteLn(sl.Count, l.RegisterMessageFile('x')); DeleteFile('test_eventlog.tmp'); DeleteFile('other');
  l.Free;
end.
