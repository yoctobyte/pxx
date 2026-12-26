{ Everyday program. }
{$mode delphi}{$H+}
uses SysUtils, Classes, Generics.Collections;
type
  TPriority = (pLow, pNormal, pHigh);
  TJob = class
    Name: string; Pri: TPriority; Deps: TList<TJob>; Done: Boolean;
    constructor Create(const n: string; p: TPriority); destructor Destroy; override; function Ready: Boolean;
  end;
  TScheduler = class
  private FJobs: TObjectDictionary<string, TJob>; FQueue: TQueue<TJob>; FOrder: TStringList; FOnRun: TNotifyEvent;
    procedure RunJob(j: TJob);
  public constructor Create; destructor Destroy; override; function Add(const n: string; p: TPriority; const deps: array of string): TJob; procedure Run; property Order: TStringList read FOrder; property OnRun: TNotifyEvent read FOnRun write FOnRun;
  end;
  TWatch = class class var Count: Integer; class procedure Hit(Sender: TObject); end;
constructor TJob.Create(const n: string; p: TPriority); begin Name := n; Pri := p; Deps := TList<TJob>.Create; end;
destructor TJob.Destroy; begin Deps.Free; inherited; end;
function TJob.Ready: Boolean; var d: TJob; begin for d in Deps do if not d.Done then Exit(False); Result := True; end;
constructor TScheduler.Create; begin FJobs := TObjectDictionary<string, TJob>.Create([doOwnsValues]); FQueue := TQueue<TJob>.Create; FOrder := TStringList.Create; end;
destructor TScheduler.Destroy; begin FOrder.Free; FQueue.Free; FJobs.Free; inherited; end;
function TScheduler.Add(const n: string; p: TPriority; const deps: array of string): TJob; var d: string; begin Result := TJob.Create(n, p); for d in deps do Result.Deps.Add(FJobs[d]); FJobs.Add(n, Result); FQueue.Enqueue(Result); end;
procedure TScheduler.RunJob(j: TJob); begin j.Done := True; FOrder.Add(Format('%s/%d', [j.Name, Ord(j.Pri)])); if Assigned(FOnRun) then FOnRun(j); end;
procedure TScheduler.Run; var p: TPriority; j, best: TJob; n: Integer; begin
  while FQueue.Count > 0 do begin best := nil;
    for p := High(TPriority) downto Low(TPriority) do begin n := FQueue.Count; while (n > 0) and (best = nil) do begin j := FQueue.Dequeue; if (j.Pri = p) and j.Ready then best := j else FQueue.Enqueue(j); Dec(n); end; if best <> nil then Break; end;
    if best = nil then raise EInvalidOperation.Create('cycle'); RunJob(best); end; end;
class procedure TWatch.Hit(Sender: TObject); begin Inc(Count, Length((Sender as TJob).Name)); end;
var s: TScheduler; a: TJob;
begin
  s := TScheduler.Create; a := s.Add('fetch', pLow, []); s.Add('build', pHigh, ['fetch']); s.Add('lint', pNormal, []); s.Add('ship', pHigh, ['build', 'lint']); s.OnRun := TWatch.Hit;
  s.Run; WriteLn(s.Order.CommaText, ' ', TWatch.Count, ' ', a.Done); a.Done := False;
  a.Deps.Add(a); s.FQueue.Enqueue(a); try s.Run; except on e: Exception do WriteLn(e.ClassName, ' ', e.Message); end; s.Free;
end.
