{$mode delphi}
type TP<K, V> = record A: K; B: V; end;
 TE<T> = class function G: Integer; end;
 TD<K, V> = class(TE<TP<K, V>>) X: K; end;
function TE<T>.G: Integer; begin Result := SizeOf(T); end;
var d: TD<Integer, Byte>;
begin d := TD<Integer, Byte>.Create; WriteLn(d.G); end.
