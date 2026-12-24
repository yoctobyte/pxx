{$mode delphi}
uses SysUtils, Generics.Defaults, Generics.Collections;
type
  TObj = class N: Integer; constructor Create(A: Integer); destructor Destroy; override; end;
  TRec = record S: string; I: Integer; end;
  TLog = class
    Sum: Integer;
    procedure Key(ASender: TObject; constref AItem: string; AAction: TCollectionNotification);
    procedure Val(ASender: TObject; constref AItem: Integer; AAction: TCollectionNotification);
  end;
var Live: Integer;
constructor TObj.Create(A: Integer); begin N := A; Inc(Live); end;
destructor TObj.Destroy; begin Dec(Live); inherited; end;
procedure TLog.Key(ASender: TObject; constref AItem: string; AAction: TCollectionNotification);
begin Sum := Sum * 3 + Length(AItem) + Ord(AAction); Sum := Sum and $FFFFFF; end;
procedure TLog.Val(ASender: TObject; constref AItem: Integer; AAction: TCollectionNotification);
begin Sum := Sum * 5 + AItem + Ord(AAction); Sum := Sum and $FFFFFF; end;

var Seed: LongWord;
function Rnd(N: Integer): Integer;
begin Seed := LongWord(QWord(Seed) * 1103515245 + 12345); Result := (Seed shr 16) mod LongWord(N); end;

procedure Lists;
var l: TList<string>; m: array of string; i, j, k: Integer; s: string; h: Cardinal; r: TList<TRec>; rec: TRec;
begin
  l := TList<string>.Create; m := nil;
  for i := 1 to 4000 do
  begin
    s := 's' + IntToStr(Rnd(50));
    case Rnd(7) of
      0, 1: begin l.Add(s); SetLength(m, Length(m) + 1); m[High(m)] := s; end;
      2: begin j := Rnd(Length(m) + 1); l.Insert(j, s); SetLength(m, Length(m) + 1);
           for k := High(m) downto j + 1 do m[k] := m[k - 1]; m[j] := s; end;
      3: if Length(m) > 0 then begin j := Rnd(Length(m)); l.Delete(j);
           for k := j to High(m) - 1 do m[k] := m[k + 1]; SetLength(m, Length(m) - 1); end;
      4: if Length(m) > 0 then begin j := Rnd(Length(m)); l[j] := s; m[j] := s; end;
      5: if Length(m) > 1 then begin j := Rnd(Length(m)); k := Rnd(Length(m)); l.Exchange(j, k); s := m[j]; m[j] := m[k]; m[k] := s; end;
      6: begin j := -1; for k := 0 to High(m) do if m[k] = s then begin j := k; break; end; if l.IndexOf(s) <> j then WriteLn('BAD index'); end;
    end;
    if l.Count <> Length(m) then WriteLn('BAD count');
  end;
  h := 0; for i := 0 to High(m) do begin if l[i] <> m[i] then WriteLn('BAD item ', i); h := h * 31 + Length(m[i]); end;
  WriteLn(l.Count, ' ', h); l.Sort; for i := 1 to l.Count - 1 do if CompareStr(l[i - 1], l[i]) > 0 then WriteLn('BAD sort');
  l.InsertRange(1, ['x', 'y']); l.DeleteRange(0, 2); WriteLn(l[0], l.Count); l.Free;
  r := TList<TRec>.Create; for i := 1 to 20 do begin rec.S := 'r' + IntToStr(i); rec.I := i; r.Add(rec); end;
  r.Move(3, 10); r.Reverse; for rec in r do Write(rec.S, ' '); WriteLn; r.Free;
end;

procedure Dicts;
var d: TDictionary<string, Integer>; m: array[0..99] of Integer; i, k, v, n: Integer; g: TLog; p: TPair<string, Integer>; s: string; t: Int64;
begin
  d := TDictionary<string, Integer>.Create; g := TLog.Create; d.OnKeyNotify := g.Key; d.OnValueNotify := g.Val;
  for i := 0 to 99 do m[i] := -1; n := 0;
  for i := 1 to 20000 do
  begin
    k := Rnd(100); s := 'key' + IntToStr(k);
    case Rnd(4) of
      0, 1: begin if m[k] < 0 then Inc(n); d.AddOrSetValue(s, i); m[k] := i; end;
      2: begin if m[k] >= 0 then Dec(n); d.Remove(s); m[k] := -1; end;
      3: if d.TryGetValue(s, v) <> (m[k] >= 0) then WriteLn('BAD has') else if (m[k] >= 0) and (v <> m[k]) then WriteLn('BAD val');
    end;
    if d.Count <> n then WriteLn('BAD n');
  end;
  t := 0; for p in d do t := t + p.Value * Length(p.Key); WriteLn(n, ' ', t, ' ', g.Sum);
  t := 0; for s in d.Keys do t := t + Length(s); for v in d.Values do t := t + v; WriteLn(t, ' ', Length(d.ToArray));
  d.OnKeyNotify := nil; d.OnValueNotify := nil; d.Free; g.Free;
end;

procedure Owned;
var ol: TObjectList<TObj>; od: TObjectDictionary<Integer, TObj>; q: TQueue<TObj>; oq: TObjectQueue<TObj>; o: TObj; i: Integer; hs: THashSet<Integer>;
begin
  ol := TObjectList<TObj>.Create; for i := 1 to 10 do ol.Add(TObj.Create(i)); ol.Delete(3); ol[0] := TObj.Create(50); o := ol.Extract(ol[1]); WriteLn(Live, ' ', o.N); o.Free; ol.Free; WriteLn(Live);
  od := TObjectDictionary<Integer, TObj>.Create([doOwnsValues]); for i := 1 to 10 do od.Add(i, TObj.Create(i)); od.Remove(4); od.AddOrSetValue(5, TObj.Create(55)); WriteLn(Live, ' ', od[5].N); od.Clear; WriteLn(Live, ' ', od.Count); od.Free;
  q := TQueue<TObj>.Create; for i := 1 to 5 do q.Enqueue(TObj.Create(i)); while q.Count > 0 do begin o := q.Dequeue; Write(o.N); o.Free; end; WriteLn(' ', Live); q.Free;
  oq := TObjectQueue<TObj>.Create; for i := 1 to 5 do oq.Enqueue(TObj.Create(i)); oq.Dequeue; WriteLn(Live, oq.Peek.N); oq.Free; WriteLn(Live);
  hs := THashSet<Integer>.Create; for i := 1 to 1000 do hs.Add(i * 7 mod 300); WriteLn(hs.Count, hs.Contains(299), hs.Contains(300)); for i := 0 to 149 do hs.Remove(i); WriteLn(hs.Count); hs.Free;
end;

begin
  Seed := 42; Lists; Dicts; Owned;
end.
