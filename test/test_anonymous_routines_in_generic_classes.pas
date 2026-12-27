{ and in collections, records and comparers; fpc 3.2.2 has none of it }
{$mode delphi}
uses SysUtils, Classes, Generics.Collections, Generics.Defaults;
type TProc = reference to procedure; TProc<T> = reference to procedure(a: T); TFunc<R> = reference to function: R; TFunc<A, R> = reference to function(x: A): R;
 TPipe<T> = class private FL: TList<TFunc<T, T>>; public constructor Create; destructor Destroy; override; function Add(f: TFunc<T, T>): TPipe<T>; function Run(v: T): T; function Twice: TPipe<T>; end;
 TEv = record Name: string; Act: TProc; end;
constructor TPipe<T>.Create; begin FL := TList<TFunc<T, T>>.Create; end; destructor TPipe<T>.Destroy; begin FL.Free; inherited; end;
function TPipe<T>.Add(f: TFunc<T, T>): TPipe<T>; begin FL.Add(f); Result := Self; end;
function TPipe<T>.Run(v: T): T; var f: TFunc<T, T>; begin Result := v; for f in FL do Result := f(Result); end;
function TPipe<T>.Twice: TPipe<T>; var old: TPipe<T>; begin old := Self; Result := TPipe<T>.Create; Result.Add(function(x: T): T begin Result := old.Run(old.Run(x)); end); end;
procedure Main;
var p, q: TPipe<Integer>; d: TDictionary<string, TProc<Integer>>; evs: array of TEv; l: TList<Integer>; i, k: Integer; pr: TProc<Integer>; mk: TFunc<Integer, TFunc<Integer, Integer>>;
begin
  k := 3; p := TPipe<Integer>.Create; p.Add(function(x: Integer): Integer begin Result := x + k; end).Add(function(x: Integer): Integer begin Result := x * 2; end);
  WriteLn(p.Run(1)); k := 0; WriteLn(p.Run(1)); q := p.Twice; WriteLn(q.Run(5)); q.Free; p.Free;
  d := TDictionary<string, TProc<Integer>>.Create; d.Add('inc', procedure(a: Integer) begin Inc(k, a); end); d.Add('dec', procedure(a: Integer) begin Dec(k, a); end);
  d['inc'](10); d['dec'](4); WriteLn(k); if d.TryGetValue('inc', pr) then pr(1); WriteLn(k); d.Free;
  SetLength(evs, 2); evs[0].Name := 'a'; evs[0].Act := procedure begin WriteLn('ev ', evs[0].Name); end; evs[0].Act(); evs[1] := evs[0]; evs[1].Act; evs[0].Act := nil; evs[1].Act := nil;
  mk := function(x: Integer): TFunc<Integer, Integer> begin Result := function(y: Integer): Integer begin Result := x * 100 + y; end; end; WriteLn(mk(3)(7));
  l := TList<Integer>.Create; for i := 1 to 5 do l.Add(i * 7 mod 5);
  l.Sort(TComparer<Integer>.Construct(function(const a, b: Integer): Integer begin Result := b - a; end)); for i in l do Write(i, ' '); WriteLn; l.Free;
  with TStringList.Create do try Add('w'); pr := procedure(a: Integer) begin WriteLn(a); end; pr(Count); finally Free; end;
end;
begin Main; end.
