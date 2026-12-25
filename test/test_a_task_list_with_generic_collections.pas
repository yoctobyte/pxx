{ Everyday program. }
{$mode delphi}
uses SysUtils, Classes, Generics.Collections, Generics.Defaults, StrUtils;
type
  TPrio = (pLow, pMid, pHigh);
  TTask = record Id: Integer; Name: string; Prio: TPrio; Tags: TArray<string>; class function Make(AId: Integer; const AName: string; APrio: TPrio; const ATags: array of string): TTask; static; function HasTag(const t: string): Boolean; class operator Equal(const a, b: TTask): Boolean; end;
  TPredF<T> = function(const x: T): Boolean;
  TQuery = class class function Where<T>(const src: TList<T>; p: TPredF<T>): TArray<T>; static; end;
class function TTask.Make(AId: Integer; const AName: string; APrio: TPrio; const ATags: array of string): TTask; var i: Integer; begin Result.Id := AId; Result.Name := AName; Result.Prio := APrio; SetLength(Result.Tags, Length(ATags)); for i := 0 to High(ATags) do Result.Tags[i] := ATags[i]; end;
function TTask.HasTag(const t: string): Boolean; var s: string; begin for s in Tags do if SameText(s, t) then Exit(True); Result := False; end;
class operator TTask.Equal(const a, b: TTask): Boolean; begin Result := a.Id = b.Id; end;
class function TQuery.Where<T>(const src: TList<T>; p: TPredF<T>): TArray<T>; var x: T; begin Result := nil; for x in src do if p(x) then begin SetLength(Result, Length(Result) + 1); Result[High(Result)] := x; end; end;
function IsHigh(const x: TTask): Boolean; begin Result := x.Prio = pHigh; end;
function CmpTask(constref a, b: TTask): Integer; begin Result := Ord(b.Prio) - Ord(a.Prio); if Result = 0 then Result := CompareText(a.Name, b.Name); end;
var l: TList<TTask>; t: TTask; q: TQueue<TTask>; st: TStack<string>; a: TArray<TTask>;
begin
  l := TList<TTask>.Create(TComparer<TTask>.Construct(CmpTask)); l.Add(TTask.Make(1, 'wash', pLow, [])); l.Add(TTask.Make(2, 'cook', pHigh, ['home', 'food'])); l.Add(TTask.Make(3, 'Buy', pHigh, ['food'])); l.Add(TTask.Make(4, 'nap', pMid, ['HOME']));
  l.Sort; for t in l do Write(t.Id, t.Name, Length(t.Tags), ' '); WriteLn;
  a := TQuery.Where<TTask>(l, IsHigh); WriteLn(Length(a), a[0].Name, a[1] = l[1], a[0].HasTag('FOOD'));
  q := TQueue<TTask>.Create; for t in l do q.Enqueue(t); while q.Count > 0 do Write(q.Dequeue.Name, IfThen(q.Count > 0, '>', '.')); WriteLn;
  st := TStack<string>.Create; for t in l do if t.HasTag('home') then st.Push(t.Name); while st.Count > 0 do Write(st.Pop, ' '); WriteLn; l.Delete(0); l.Reverse; WriteLn(l.First.Name, l.Last.Name, l.Count); l.Free; q.Free; st.Free;
end.
