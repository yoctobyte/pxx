{ type TP = TD<K, V> inside TC<K, V>; TD needs instances of its own. }
{$mode delphi}
type
  TFn<T> = function(const a, b: T): Boolean;
  TCmp<T> = class F: TFn<T>; constructor Create(const e: TFn<T>); function Eq(const a, b: T): Boolean; virtual; end;
  TD<K, V> = class FV: V; FK: K; function Has(const x: V): Boolean; end;
  TC<K, V> = class type TP = TD<K, V>; private FD: TP; end;
constructor TCmp<T>.Create(const e: TFn<T>); begin F := e; end;
function TCmp<T>.Eq(const a, b: T): Boolean; begin Result := F(a, b); end;
function TD<K, V>.Has(const x: V): Boolean; var c: TCmp<V>; begin c := TCmp<V>.Create(nil); Result := c <> nil; end;
var c: TC<string, Integer>;
begin c := TC<string, Integer>.Create; WriteLn(c.FD = nil); end.
