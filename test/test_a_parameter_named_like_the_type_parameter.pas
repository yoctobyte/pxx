{ const k: K, next to TDictionary<K, V> in the same class. }
{$mode delphi}
uses Generics.Collections;
type
  TBox<T> = class FV: T; constructor Create(const v: T); end;
  TReg<K, V> = class
  type TP = TDictionary<K, V>; TL = TList<K>;
  private FD: TP; FL: TL;
  public
    constructor Create; destructor Destroy; override;
    procedure Put(const k: K; const v: V);
    function Get(const k: K; const d: V): V;
    function Boxed(const x: V): TBox<V>;
    function Less(a, k: Integer): Boolean;
    function Keys: string;
  end;
constructor TBox<T>.Create(const v: T); begin FV := v; end;
constructor TReg<K, V>.Create; begin FD := TP.Create; FL := TL.Create; end;
destructor TReg<K, V>.Destroy; begin FL.Free; FD.Free; inherited; end;
procedure TReg<K, V>.Put(const k: K; const v: V); begin if not FD.ContainsKey(k) then FL.Add(k); FD.AddOrSetValue(k, v); end;
function TReg<K, V>.Get(const k: K; const d: V): V; begin if not FD.TryGetValue(k, Result) then Result := d; end;
function TReg<K, V>.Boxed(const x: V): TBox<V>; begin Result := TBox<V>.Create(x); end;
function TReg<K, V>.Less(a, k: Integer): Boolean; begin Result := (a - k < 0) and (k > a); end;
function TReg<K, V>.Keys: string; var l: TList<K>; begin l := TList<K>.Create; l.AddRange(FL); WriteStr(Result, l.Count); l.Free; end;
var r: TReg<string, Integer>; q: TReg<Integer, string>; b: TBox<Integer>;
begin
  r := TReg<string, Integer>.Create; r.Put('a', 1); r.Put('b', 2); r.Put('a', 5);
  WriteLn(r.Get('a', 0), ' ', r.Get('b', 0), ' ', r.Get('z', -1), ' ', r.Keys, ' ', r.Less(1, 2), r.Less(2, 1));
  b := r.Boxed(42); WriteLn(b.FV); b.Free; r.Free;
  q := TReg<Integer, string>.Create; q.Put(3, 'drie'); WriteLn(q.Get(3, ''), ' ', q.Get(4, 'geen'), ' ', q.Keys); q.Free;
end.
