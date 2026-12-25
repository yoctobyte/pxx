{ Everyday program. }
{$mode delphi}
uses SysUtils, Classes, Generics.Collections;
type
  TSI = TPair<string, Integer>; TAct = procedure; TPriority = (prLow, prNormal, prHigh);
  TEvent = record When: Integer; Pri: TPriority; Name: string; Action: TAct; class function Make(aWhen: Integer; aPri: TPriority; const aName: string; const aAct: TAct): TEvent; static; class operator LessThan(const a, b: TEvent): Boolean; end;
  THeap<T> = class
  type TLess = function(const a, b: T): Boolean; TItems = array of T;
  private FItems: TItems; FCount: Integer; FLess: TLess; procedure Up(i: Integer); procedure Down(i: Integer);
  public constructor Create(const aLess: TLess); procedure Push(const v: T); function Pop: T; function Peek: T; property Count: Integer read FCount; end;
  TSim = class private FQ: THeap<TEvent>; FNow: Integer; FLog: TStringList; public constructor Create; destructor Destroy; override; procedure At(dt: Integer; const n: string; p: TPriority = prNormal; const a: TAct = nil); procedure Run(until_: Integer = MaxInt); property Now: Integer read FNow; property Log: TStringList read FLog; end;
class function TEvent.Make(aWhen: Integer; aPri: TPriority; const aName: string; const aAct: TAct): TEvent; begin Result.When := aWhen; Result.Pri := aPri; Result.Name := aName; Result.Action := aAct; end;
class operator TEvent.LessThan(const a, b: TEvent): Boolean; begin if a.When <> b.When then Result := a.When < b.When else Result := a.Pri > b.Pri; end;
constructor THeap<T>.Create(const aLess: TLess); begin inherited Create; FLess := aLess; SetLength(FItems, 1); end;
procedure THeap<T>.Up(i: Integer); var t0: T; begin while (i > 0) and FLess(FItems[i], FItems[(i - 1) div 2]) do begin t0 := FItems[i]; FItems[i] := FItems[(i - 1) div 2]; FItems[(i - 1) div 2] := t0; i := (i - 1) div 2; end; end;
procedure THeap<T>.Down(i: Integer); var c: Integer; t0: T; begin while True do begin c := 2 * i + 1; if c >= FCount then Break; if (c + 1 < FCount) and FLess(FItems[c + 1], FItems[c]) then Inc(c); if not FLess(FItems[c], FItems[i]) then Break; t0 := FItems[i]; FItems[i] := FItems[c]; FItems[c] := t0; i := c; end; end;
procedure THeap<T>.Push(const v: T); begin if FCount = Length(FItems) then SetLength(FItems, FCount * 2); FItems[FCount] := v; Inc(FCount); Up(FCount - 1); end;
function THeap<T>.Peek: T; begin if FCount = 0 then raise EListError.Create('empty heap'); Result := FItems[0]; end;
function THeap<T>.Pop: T; begin Result := Peek; Dec(FCount); FItems[0] := FItems[FCount]; FItems[FCount] := Default(T); Down(0); end;
function EvLess(const a, b: TEvent): Boolean; begin Result := a < b; end; function StrLess(const a, b: string): Boolean; begin Result := CompareStr(a, b) < 0; end;
constructor TSim.Create; begin FQ := THeap<TEvent>.Create(EvLess); FLog := TStringList.Create; end; destructor TSim.Destroy; begin FQ.Free; FLog.Free; inherited; end;
procedure TSim.At(dt: Integer; const n: string; p: TPriority; const a: TAct); begin FQ.Push(TEvent.Make(FNow + dt, p, n, a)); end;
procedure TSim.Run(until_: Integer); var e: TEvent; begin while (FQ.Count > 0) and (FQ.Peek.When <= until_) do begin e := FQ.Pop; FNow := e.When; FLog.Add(Format('%3d %s %s', [e.When, Copy('lnh', Ord(e.Pri) + 1, 1), e.Name])); if Assigned(e.Action) then e.Action(); end; end;
var Sim: TSim; Ticks: Integer; Names: THeap<string>; s: string; Cnt: TDictionary<string, Integer>; k: TSI; L: TList<TSI>;
procedure Tick; begin Inc(Ticks); if Ticks < 4 then Sim.At(5, 'tick' + IntToStr(Ticks), prNormal, Tick); end; procedure Alarm; begin Sim.At(0, 'handler', prHigh); Sim.At(1, 'cleanup', prLow); end;
begin Sim := TSim.Create; Sim.At(5, 'tick', prNormal, Tick); Sim.At(10, 'alarm', prHigh, Alarm); Sim.At(10, 'idle', prLow); Sim.At(3, 'start'); Sim.Run(12); WriteLn(Sim.Log.Text, '-- ', Sim.Now); Sim.Run; WriteLn(Sim.Log.Count, ' ', Sim.Log[Sim.Log.Count - 1], ' ', Ticks);
  Names := THeap<string>.Create(StrLess); for s in 'the quick brown fox jumps over the lazy dog'.Split([' ']) do Names.Push(s); while Names.Count > 0 do Write(Names.Pop, ' '); WriteLn; try Names.Pop; except on E: EListError do WriteLn(E.Message); end; Names.Free;
  Cnt := TDictionary<string, Integer>.Create; for s in Sim.Log do if Cnt.ContainsKey(s.Substring(4, 1)) then Cnt[s.Substring(4, 1)] := Cnt[s.Substring(4, 1)] + 1 else Cnt.Add(s.Substring(4, 1), 1); L := TList<TSI>.Create; for k in Cnt do L.Add(k); WriteLn(L.Count, ' ', Cnt['n'], Cnt['h'], Cnt['l']); L.Free; Cnt.Free; Sim.Free; end.
