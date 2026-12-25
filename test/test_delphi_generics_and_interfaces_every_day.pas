{ A cache over a dictionary, a list of interfaces, record operators. }
{$mode delphi}
uses SysUtils, Generics.Collections;
type
  TKind = (a, b, c);
  IShape = interface ['{0A0B0C0D-0000-0000-0000-000000000001}'] function Area: Double; property A: Double read Area; end;
  TSq = class(TInterfacedObject, IShape) S: Double; constructor Create(x: Double); destructor Destroy; override; function Area: Double; end;
  TCache<K, V> = class type TPairs = TDictionary<K, V>; private FD: TPairs; FHits: Integer; public constructor Create; destructor Destroy; override; function Get(const k: K; const d: V): V; procedure Put(const k: K; const v: V); property Hits: Integer read FHits; property Data: TPairs read FD; end;
  TNum = record V: Integer; class operator Implicit(x: Integer): TNum; class operator Add(const p, q: TNum): TNum; class operator Implicit(const x: TNum): string; function ToString: string; end;
constructor TSq.Create(x: Double); begin inherited Create; S := x; end; destructor TSq.Destroy; begin WriteLn('~sq ', S:0:0); inherited; end; function TSq.Area: Double; begin Result := S * S; end;
constructor TCache<K, V>.Create; begin FD := TPairs.Create; end; destructor TCache<K, V>.Destroy; begin FD.Free; inherited; end;
function TCache<K, V>.Get(const k: K; const d: V): V; begin if FD.TryGetValue(k, Result) then Inc(FHits) else Result := d; end; procedure TCache<K, V>.Put(const k: K; const v: V); begin FD.AddOrSetValue(k, v); end;
class operator TNum.Implicit(x: Integer): TNum; begin Result.V := x; end; class operator TNum.Add(const p, q: TNum): TNum; begin Result.V := p.V + q.V; end; class operator TNum.Implicit(const x: TNum): string; begin Result := x.ToString; end; function TNum.ToString: string; begin Result := '#' + IntToStr(V); end;
procedure Show(s: IShape); begin WriteLn(s.Area:0:1, s.A:0:1); end;
var ch: TCache<string, Integer>; l: TList<IShape>; s: IShape; n: TNum; st: string; q: TCache<Integer, string>; k: Integer; ks: TList<string>;
begin
  ch := TCache<string, Integer>.Create; ch.Put('x', 1); ch.Put('y', 2); WriteLn(ch.Get('x', 0), ch.Get('z', -1), ch.Hits, ch.Data.Count); ks := TList<string>.Create(ch.Data.Keys); ks.Sort; for st in ks do Write(st); WriteLn; ks.Free; ch.Free;
  q := TCache<Integer, string>.Create; for k := 1 to 3 do q.Put(k, StringOfChar('v', k)); WriteLn(q.Get(3, '')); q.Free;
  l := TList<IShape>.Create; l.Add(TSq.Create(2)); l.Add(TSq.Create(3)); for s in l do Show(s); l.Delete(0); WriteLn(l.Count); l.Free; s := nil; WriteLn('freed');
  Show(TSq.Create(4)); n := 4; n := n + 5; st := n; WriteLn(st, n.ToString); if Supports(TSq.Create(5) as IInterface, IShape, s) then WriteLn(s.Area:0:0); s := nil;
end.
