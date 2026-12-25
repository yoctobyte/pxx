{ Contnrs: object and class lists, stacks, queues, hash lists and tables. }
{$mode objfpc}{$H+}
uses SysUtils, Classes, Contnrs;
type TD = class N: Integer; constructor Create(a: Integer); destructor Destroy; override; end; TE = class(TD) end;
  TCB = class procedure M(d: TObject; arg: Pointer); end;
constructor TD.Create(a: Integer); begin N := a; end; destructor TD.Destroy; begin Write('~', N, ' '); inherited; end;
procedure TCB.M(d: TObject; arg: Pointer); begin Write('m', TD(d).N, PInteger(arg)^, ' '); end;
procedure St(d: TObject; arg: Pointer); begin Write('s', TD(d).N, ' '); end;
function Cmp(a, b: Pointer): Integer; begin Result := TD(b).N - TD(a).N; end;
procedure A; var l: TObjectList; f: TFPObjectList; x: TObject; i: Integer; cb: TCB; k: Integer;
begin
  l := TObjectList.Create; for i := 1 to 5 do l.Add(TD.Create(i)); l.Add(TE.Create(6)); l.Delete(1); l[0] := TD.Create(10); l.Remove(l[2]); x := l.Extract(l[1]); WriteLn('ex ', TD(x).N, l.Count, l.IndexOf(x)); x.Free;
  WriteLn(l.FindInstanceOf(TE, True, 0), l.FindInstanceOf(TD, False, 1), l.FindInstanceOf(TE, True, 3), TD(l.First).N, TD(l.Last).N, l.OwnsObjects); l.Insert(1, TD.Create(20)); l.Add(nil); l.Pack; l.Sort(@Cmp); for i := 0 to l.Count - 1 do Write(TD(l[i]).N, ' '); l.Exchange(0, 1); l.Move(0, 2); l.Count := 3; WriteLn; l.Free; WriteLn('.');
  f := TFPObjectList.Create(True); for i := 1 to 4 do f.Add(TD.Create(i)); f.Delete(0); f[0] := TD.Create(9); cb := TCB.Create; k := 7; f.ForEachCall(@cb.M, @k); f.ForEachCall(@St, nil); cb.Free; f.Move(0, 2); f.Exchange(0, 1); WriteLn(TD(f.First).N, TD(f.Last).N); f.Free; WriteLn('.');
  l := TObjectList.Create(False); x := TD.Create(1); l.Add(x); l.Free; x.Free; WriteLn;
  try l := TObjectList.Create; l[0] := nil; except on E: EListError do WriteLn(E.Message); end; l.Free;
end;
procedure B; var s: TStack; q: TQueue; os: TObjectStack; oq: TObjectQueue; i: PtrInt; cl: TClassList; c: TComponentList; co: TComponent;
begin
  s := TStack.Create; q := TQueue.Create; for i := 1 to 4 do begin s.Push(Pointer(i)); q.Push(Pointer(i)); end; WriteLn(s.Count, PtrInt(s.Peek), PtrInt(q.Peek), s.AtLeast(4), q.AtLeast(5)); while s.Count > 0 do Write(PtrInt(s.Pop)); while q.Count > 0 do Write(PtrInt(q.Pop)); WriteLn(s.Pop = nil, q.Peek = nil); s.Free; q.Free;
  os := TObjectStack.Create; os.Push(TD.Create(1)); os.Peek.Free; os.Pop; os.Free; oq := TObjectQueue.Create; oq.Push(TD.Create(2)); oq.Pop.Free; oq.Free; WriteLn;
  cl := TClassList.Create; cl.Add(TD); cl.Add(TE); WriteLn(cl[1].ClassName, cl.IndexOf(TE), cl.First.ClassName, cl.Last.ClassParent.ClassName, cl.Remove(TD), cl.Count); cl.Free;
  c := TComponentList.Create(False); co := TComponent.Create(nil); co.Name := 'one'; c.Add(co); c.Add(TComponent.Create(nil)); c.Last.Name := 'two'; WriteLn(c.Count, c[0].Name, c.Last.Name); co.Free; WriteLn(c.Count, c[0].Name); c[0].Free; WriteLn(c.Count); c.Free;
  c := TComponentList.Create(True); c.Add(TComponent.Create(nil)); c.Add(TComponent.Create(nil)); c.Delete(0); c[0].Free; WriteLn(c.Count); c.Free;
end;
begin A; B; end.
