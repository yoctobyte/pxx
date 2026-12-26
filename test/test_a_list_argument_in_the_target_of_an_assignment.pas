{ a.Id.Dep([b]).N := text: the list in the call is a list. }
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
uses SysUtils, Classes, Contnrs, fgl;
type
  TPriority = (pLow, pMid, pHigh);
  TJob = class; TJobEvent = procedure(Job: TJob; var Cancel: Boolean) of object; TJobProc = procedure(Job: TJob);
  TJobList = specialize TFPGObjectList<TJob>; TStrMap = specialize TFPGMap<string, Integer>;
  TJob = class private FDeps: TJobList; FName: string; FPri: TPriority; FDone: Boolean; public OnRun: TJobEvent; Proc: TJobProc; constructor Create(const N: string; P: TPriority = pMid); destructor Destroy; override; function DependsOn(const J: array of TJob): TJob; property Name: string read FName; property Pri: TPriority read FPri; property Done: Boolean read FDone; end;
  TSched = class private FJobs: TObjectList; FTrace: TStrings; FOrder: TStrMap; procedure DoRun(Job: TJob; var Cancel: Boolean); function GetJob(const N: string): TJob; public constructor Create(T: TStrings); destructor Destroy; override; function Add(J: TJob): TJob; procedure RunAll; property Jobs[const N: string]: TJob read GetJob; default; property Order: TStrMap read FOrder; end;
constructor TJob.Create(const N: string; P: TPriority); begin FName := N; FPri := P; FDeps := TJobList.Create(False); end; destructor TJob.Destroy; begin FDeps.Free; inherited Destroy; end;
function TJob.DependsOn(const J: array of TJob): TJob; var X: TJob; begin for X in J do FDeps.Add(X); Result := Self; end;
constructor TSched.Create(T: TStrings); begin FTrace := T; FJobs := TObjectList.Create(True); FOrder := TStrMap.Create; FOrder.Sorted := True; end; destructor TSched.Destroy; begin FOrder.Free; FJobs.Free; inherited; end;
function TSched.Add(J: TJob): TJob; begin J.OnRun := @DoRun; FJobs.Add(J); Result := J; end; function TSched.GetJob(const N: string): TJob; var I: Integer; begin for I := 0 to FJobs.Count - 1 do if TJob(FJobs[I]).Name = N then Exit(TJob(FJobs[I])); raise EListError.CreateFmt('job %s?', [N]); end;
procedure TSched.DoRun(Job: TJob; var Cancel: Boolean); begin FTrace.Add(Format('%s(%d)', [Job.Name, Ord(Job.Pri)])); Cancel := Job.Name[1] = 'x'; end;
function CmpJob(A, B: Pointer): Integer; begin Result := Ord(TJob(B).Pri) - Ord(TJob(A).Pri); if Result = 0 then Result := CompareStr(TJob(A).Name, TJob(B).Name); end;
procedure TSched.RunAll; var Busy: TFPObjectList; I: Integer;
  procedure Visit(J: TJob); var K: Integer; C: Boolean; begin if J.FDone then Exit; if Busy.IndexOf(J) >= 0 then raise Exception.Create('cycle at ' + J.Name); Busy.Add(J); for K := 0 to J.FDeps.Count - 1 do Visit(J.FDeps[K]); C := False; if Assigned(J.OnRun) then J.OnRun(J, C); if not C then begin if J.Proc <> nil then J.Proc(J); J.FDone := True; FOrder[J.Name] := FOrder.Count; end; Busy.Remove(J); end;
begin FJobs.Sort(@CmpJob); Busy := TFPObjectList.Create(False); try for I := 0 to FJobs.Count - 1 do Visit(TJob(FJobs[I])); finally Busy.Free; end; end;
procedure Hello(Job: TJob); begin WriteLn('hello from ', Job.Name, ' ', Job.ClassName); end;
var S: TSched; L: TStringList; I: Integer; Q: TQueue; St: TStack; B: TBits;
begin L := TStringList.Create; S := TSched.Create(L); S.Add(TJob.Create('link', pHigh)).DependsOn([S.Add(TJob.Create('cc')), S.Add(TJob.Create('as', pLow))]); S.Add(TJob.Create('xtra', pHigh)); S['cc'].DependsOn([S.Add(TJob.Create('cpp'))]).Proc := @Hello; S.RunAll; WriteLn(L.CommaText); for I := 0 to S.Order.Count - 1 do Write(S.Order.Keys[I], '=', S.Order.Data[I], ' '); WriteLn(S['xtra'].Done);
S.Add(TJob.Create('a')).DependsOn([S['xtra']]); S['xtra'].DependsOn([S['a']]); try S.RunAll; except on E: Exception do WriteLn(E.Message); end; try S['nope'].Free; except on E: EListError do WriteLn(E.Message); end;
Q := TQueue.Create; St := TStack.Create; for I := 1 to 3 do begin Q.Push(Pointer(PtrInt(I))); St.Push(Pointer(PtrInt(I))); end; while Q.AtLeast(1) do Write(PtrInt(Q.Pop), PtrInt(St.Pop), ' '); WriteLn; Q.Free; St.Free; B := TBits.Create(20); B[3] := True; B[17] := True; WriteLn(B.Size, ' ', B.FindFirstBit(True), ' ', B.OpenBit, ' ', B[17]); B.Free; S.Free; L.Free; end.
