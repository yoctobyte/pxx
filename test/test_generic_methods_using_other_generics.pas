{ Filter<T>, Map<T, R> and Any<T> over TList<T> and TArray<R>. }
{$mode delphi}
uses SysUtils, Classes, Generics.Collections, Generics.Defaults, Math;
type
  TPriority = (pLow, pNormal, pHigh);
  TTask = record Id: Integer; Title: string; Pri: TPriority; Tags: TArray<string>; Due: TDateTime; class function New(id: Integer; const t: string; p: TPriority; const tags: TArray<string>): TTask; static; function HasTag(const s: string): Boolean; end;
  TPredicate<T> = function(const x: T): Boolean;
  TMapper<T, R> = function(const x: T): R;
  TListHelper = class
    class function Filter<T>(l: TList<T>; p: TPredicate<T>): TList<T>; static;
    class function Map<T, R>(l: TList<T>; m: TMapper<T, R>): TArray<R>; static;
    class function Any<T>(l: TList<T>; p: TPredicate<T>): Boolean; static;
  end;
  TBoard = class private FTasks: TList<TTask>; FNext: Integer; FIndex: TDictionary<Integer, Integer>; function GetTask(id: Integer): TTask; public constructor Create; destructor Destroy; override; function Add(const t: string; p: TPriority; const tags: TArray<string> = nil): Integer; procedure Reindex; property Task[id: Integer]: TTask read GetTask; default; property All: TList<TTask> read FTasks; end;
class function TTask.New(id: Integer; const t: string; p: TPriority; const tags: TArray<string>): TTask; begin Result.Id := id; Result.Title := t; Result.Pri := p; Result.Tags := tags; Result.Due := 0; end;
function TTask.HasTag(const s: string): Boolean; var x: string; begin for x in Tags do if SameText(x, s) then Exit(True); Result := False; end;
class function TListHelper.Filter<T>(l: TList<T>; p: TPredicate<T>): TList<T>; var x: T; begin Result := TList<T>.Create; for x in l do if p(x) then Result.Add(x); end;
class function TListHelper.Map<T, R>(l: TList<T>; m: TMapper<T, R>): TArray<R>; var i: Integer; begin SetLength(Result, l.Count); for i := 0 to l.Count - 1 do Result[i] := m(l[i]); end;
class function TListHelper.Any<T>(l: TList<T>; p: TPredicate<T>): Boolean; var x: T; begin Result := False; for x in l do if p(x) then Exit(True); end;
constructor TBoard.Create; begin FTasks := TList<TTask>.Create; FIndex := TDictionary<Integer, Integer>.Create; FNext := 1; end; destructor TBoard.Destroy; begin FIndex.Free; FTasks.Free; inherited; end;
function TBoard.Add(const t: string; p: TPriority; const tags: TArray<string>): Integer; begin Result := FNext; Inc(FNext); FIndex.Add(Result, FTasks.Add(TTask.New(Result, t, p, tags))); end;
procedure TBoard.Reindex; var i: Integer; begin FIndex.Clear; for i := 0 to FTasks.Count - 1 do FIndex.Add(FTasks[i].Id, i); end;
function TBoard.GetTask(id: Integer): TTask; var i: Integer; begin if not FIndex.TryGetValue(id, i) then raise EListError.CreateFmt('no task %d', [id]); Result := FTasks[i]; end;
function IsHigh(const t: TTask): Boolean; begin Result := t.Pri = pHigh; end; function TitleOf(const t: TTask): string; begin Result := t.Title; end; function CmpPri(constref a, b: TTask): Integer; begin Result := Ord(b.Pri) - Ord(a.Pri); if Result = 0 then Result := CompareStr(a.Title, b.Title); end;
var b: TBoard; h: TList<TTask>; s: string; t: TTask;
begin
  b := TBoard.Create; b.Add('write', pNormal, TArray<string>.Create('doc', 'text')); b.Add('fix', pHigh, TArray<string>.Create('bug')); b.Add('rest', pLow); b.Add('alarm', pHigh);
  h := TListHelper.Filter<TTask>(b.All, IsHigh); for t in h do Write(t.Title, ' '); WriteLn(h.Count, TListHelper.Any<TTask>(b.All, IsHigh)); h.Free;
  for s in TListHelper.Map<TTask, string>(b.All, TitleOf) do Write(s, ','); WriteLn; WriteLn(b[2].Title, b.Task[1].HasTag('DOC'), b[3].HasTag('x'), Length(b[1].Tags));
  b.All.Sort(TComparer<TTask>.Construct(CmpPri)); b.Reindex; for t in b.All do Write(t.Id, ':', t.Title, ' '); WriteLn(b[1].Title); try b[99]; except on e: EListError do WriteLn(e.Message); end; b.Free;
end.
